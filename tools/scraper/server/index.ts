import { spawn } from 'node:child_process';
import { existsSync, promises as fs } from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  clearProviderCredentials,
  loadCredentials,
  saveCredentialsToFile,
  summarizeCredentials,
  type ScraperCredentials
} from './env.js';
import type { ProviderId, RegionCode, ScraperProvider } from './providers/base.js';
import { ScreenScraperProvider } from './providers/screenscraper.js';
import { TheGamesDbProvider } from './providers/thegamesdb.js';
import { LibretroThumbnailsProvider } from './providers/libretro.js';
import { runScrapeBatch, runScrapeSingle, type ScrapeSummary } from './runner.js';
import { resolveRomDirectory, scanRomDirectory } from './scanner.js';
import { parseMetadataTxt, renderCoverPng, writeFileAtomic } from './writer.js';

const MIME_TYPES: Record<string, string> = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.png': 'image/png',
  '.svg': 'image/svg+xml',
  '.ico': 'image/x-icon'
};

export interface ScraperServerOptions {
  port?: number;
  appRoot?: string;
  distDir?: string;
  creds?: ScraperCredentials;
  fetchImpl?: typeof fetch;
  providerFactory?: (id: ProviderId, creds: ScraperCredentials) => ScraperProvider;
  openFolder?: (targetDir: string) => Promise<void> | void;
}

function defaultOpenFolder(targetDir: string): Promise<void> {
  const cmd =
    process.platform === 'win32'
      ? { bin: 'explorer.exe', args: [targetDir] }
      : process.platform === 'darwin'
        ? { bin: 'open', args: [targetDir] }
        : { bin: 'xdg-open', args: [targetDir] };
  return new Promise((resolve, reject) => {
    let settled = false;
    try {
      const child = spawn(cmd.bin, cmd.args, { detached: true, stdio: 'ignore', shell: false });
      child.once('error', (err) => {
        if (settled) return;
        settled = true;
        reject(err);
      });
      child.once('spawn', () => {
        if (settled) return;
        settled = true;
        child.unref();
        resolve();
      });
    } catch (err) {
      if (settled) return;
      settled = true;
      reject(err);
    }
  });
}

function sendJson(res: http.ServerResponse, status: number, payload: unknown): void {
  const body = JSON.stringify(payload);
  res.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store'
  });
  res.end(body);
}

class BodyTooLargeError extends Error {
  constructor() {
    super('Request body too large');
    this.name = 'BodyTooLargeError';
  }
}

async function readJsonBody(req: http.IncomingMessage, maxBytes = 32 * 1024): Promise<Record<string, unknown>> {
  const chunks: Buffer[] = [];
  let total = 0;
  for await (const chunk of req) {
    const b = Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk);
    total += b.length;
    if (total > maxBytes) throw new BodyTooLargeError();
    chunks.push(b);
  }
  if (total === 0) return {};
  return JSON.parse(Buffer.concat(chunks).toString('utf8')) as Record<string, unknown>;
}

function isSafeBasename(name: string): boolean {
  return (
    name.length > 0 &&
    !name.includes('/') &&
    !name.includes('\\') &&
    !name.includes('\0') &&
    name !== '.' &&
    name !== '..' &&
    !name.includes('..')
  );
}

export function createScraperServer(opts: ScraperServerOptions = {}) {
  const appRoot = opts.appRoot ?? path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
  const distDir = path.resolve(opts.distDir ?? path.join(appRoot, 'dist'));
  let creds = opts.creds ?? loadCredentials(appRoot);
  const fetchFn = opts.fetchImpl ?? fetch;
  const openFolderFn = opts.openFolder ?? defaultOpenFolder;

  const buildConfigPayload = () => {
    const cs = summarizeCredentials(creds);
    return {
      providers: [
        {
          id: 'screenscraper',
          label: 'ScreenScraper',
          configured: cs.screenscraper,
          hasAccount: cs.screenscraperAccount,
          username: cs.screenscraperUsername,
          hint: 'SCREENSCRAPER_DEV_ID / SCREENSCRAPER_DEV_PASS (+ conta opcional)'
        },
        {
          id: 'thegamesdb',
          label: 'TheGamesDB',
          configured: cs.thegamesdb,
          hint: 'THEGAMESDB_API_KEY'
        },
        {
          id: 'libretro',
          label: 'Libretro Thumbnails',
          configured: true,
          hint: 'Sem conta / zero-config (capas No-Intro, sem metadados de texto)'
        }
      ]
    };
  };

  const makeProvider =
    opts.providerFactory ??
    ((id: ProviderId, c: ScraperCredentials) => {
      if (id === 'screenscraper') return new ScreenScraperProvider(c);
      if (id === 'thegamesdb') return new TheGamesDbProvider(c);
      return new LibretroThumbnailsProvider();
    });

  let currentSummary: ScrapeSummary = {
    running: false,
    romDir: '',
    total: 0,
    done: 0,
    downloaded: 0,
    skipped: 0,
    missing: 0,
    failed: 0,
    xmlExported: false,
    items: []
  };

  const server = http.createServer(async (req, res) => {
    try {
      const urlObj = new URL(req.url ?? '/', 'http://127.0.0.1');
      const pathname = urlObj.pathname;

      if (pathname === '/api/config' && req.method === 'GET') {
        sendJson(res, 200, buildConfigPayload());
        return;
      }

      if (pathname === '/api/auth/login' && req.method === 'POST') {
        const body = await readJsonBody(req);
        const provider = body.provider;

        if (provider === 'thegamesdb') {
          const apiKey = typeof body.apiKey === 'string' ? body.apiKey.trim() : '';
          if (!apiKey) {
            sendJson(res, 400, { error: 'Informe a API Key do TheGamesDB.' });
            return;
          }
          try {
            const checkUrl = `https://api.thegamesdb.net/v1/Platforms?apikey=${encodeURIComponent(apiKey)}`;
            const vRes = await fetchFn(checkUrl);
            if (!vRes.ok) {
              sendJson(res, 401, { error: `TheGamesDB recusou a chave (HTTP ${vRes.status}).` });
              return;
            }
          } catch (err) {
            sendJson(res, 502, {
              error: `Falha ao validar no TheGamesDB: ${err instanceof Error ? err.message : String(err)}`
            });
            return;
          }
          creds = await saveCredentialsToFile(appRoot, { thegamesdbApiKey: apiKey });
          sendJson(res, 200, { ok: true, provider, message: 'TheGamesDB conectado e salvo em .env.local.', ...buildConfigPayload() });
          return;
        }

        if (provider === 'screenscraper') {
          const user = typeof body.user === 'string' ? body.user.trim() : creds.screenscraperUser;
          const pass = typeof body.pass === 'string' && body.pass.length > 0 ? body.pass.trim() : creds.screenscraperPass;
          const devId = typeof body.devId === 'string' && body.devId.length > 0 ? body.devId.trim() : creds.screenscraperDevId;
          const devPass = typeof body.devPass === 'string' && body.devPass.length > 0 ? body.devPass.trim() : creds.screenscraperDevPass;

          if (!user && !devId) {
            sendJson(res, 400, { error: 'Informe usuario/senha ou devId/devPass do ScreenScraper.' });
            return;
          }

          let warning = '';
          if (devId && devPass) {
            try {
              const params = new URLSearchParams({
                devid: devId,
                devpassword: devPass,
                softname: 'ShadowGBA',
                output: 'json'
              });
              if (user && pass) {
                params.set('ssid', user);
                params.set('sspassword', pass);
              }
              const vRes = await fetchFn(`https://www.screenscraper.fr/api2/ssuserInfos.php?${params.toString()}`);
              if (!vRes.ok) {
                sendJson(res, 401, { error: `ScreenScraper recusou o login (HTTP ${vRes.status}).` });
                return;
              }
            } catch (err) {
              sendJson(res, 502, {
                error: `Falha ao validar no ScreenScraper: ${err instanceof Error ? err.message : String(err)}`
              });
              return;
            }
          } else {
            warning = 'Conta salva em .env.local. Para consultar a API, informe tambem devId/devPassword de desenvolvedor.';
          }

          creds = await saveCredentialsToFile(appRoot, {
            screenscraperUser: user,
            screenscraperPass: pass,
            screenscraperDevId: devId,
            screenscraperDevPass: devPass
          });
          sendJson(res, 200, {
            ok: true,
            provider,
            message: warning || 'ScreenScraper conectado e salvo em .env.local.',
            warning: Boolean(warning),
            ...buildConfigPayload()
          });
          return;
        }

        sendJson(res, 400, { error: 'Provedor invalido para login.' });
        return;
      }

      if (pathname === '/api/auth/logout' && req.method === 'POST') {
        const body = await readJsonBody(req);
        const provider = body.provider;
        if (provider !== 'screenscraper' && provider !== 'thegamesdb') {
          sendJson(res, 400, { error: 'Provedor invalido.' });
          return;
        }
        creds = await clearProviderCredentials(appRoot, provider);
        sendJson(res, 200, { ok: true, provider, ...buildConfigPayload() });
        return;
      }

      if (pathname === '/api/status' && req.method === 'GET') {
        sendJson(res, 200, currentSummary);
        return;
      }

      if (pathname === '/api/scan' && req.method === 'POST') {
        const body = await readJsonBody(req);
        const romDir = typeof body.romDir === 'string' ? body.romDir.trim() : '';
        if (!romDir) {
          sendJson(res, 400, { error: 'Informe a pasta de ROMs.' });
          return;
        }
        const { romDir: resolved, autoResolved } = await resolveRomDirectory(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida ou inacessivel.' });
          return;
        }
        const roms = await scanRomDirectory(resolved);
        sendJson(res, 200, { romDir: resolved, autoResolved, total: roms.length, roms });
        return;
      }

      if (pathname === '/api/scrape' && req.method === 'POST') {
        if (currentSummary.running) {
          sendJson(res, 409, { error: 'Ja existe uma busca em andamento.' });
          return;
        }
        const body = await readJsonBody(req);
        const romDir = typeof body.romDir === 'string' ? body.romDir.trim() : '';
        if (!romDir) {
          sendJson(res, 400, { error: 'Informe a pasta de ROMs.' });
          return;
        }
        const { romDir: resolved } = await resolveRomDirectory(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida ou inacessivel.' });
          return;
        }

        const rawSources = Array.isArray(body.sources) ? body.sources : ['screenscraper', 'thegamesdb', 'libretro'];
        const sourceIds = rawSources.filter(
          (s): s is ProviderId => s === 'screenscraper' || s === 'thegamesdb' || s === 'libretro'
        );
        if (sourceIds.length === 0) {
          sendJson(res, 400, { error: 'Selecione ao menos uma fonte.' });
          return;
        }

        const rawRegion = typeof body.region === 'string' ? body.region.toLowerCase() : 'us';
        const region: RegionCode =
          rawRegion === 'eu' || rawRegion === 'jp' || rawRegion === 'br' ? rawRegion : 'us';
        const overwrite = Boolean(body.overwrite);
        const exportXml = Boolean(body.exportXml);

        const providers = sourceIds.map((id) => makeProvider(id, creds));
        currentSummary = {
          running: true,
          romDir: resolved,
          total: 0,
          done: 0,
          downloaded: 0,
          skipped: 0,
          missing: 0,
          failed: 0,
          xmlExported: false,
          items: []
        };

        void runScrapeBatch({
          romDir: resolved,
          providers,
          region,
          overwrite,
          exportXml,
          onProgress: (snap) => {
            currentSummary = snap;
          }
        }).catch((err) => {
          currentSummary = {
            ...currentSummary,
            running: false,
            failed: currentSummary.failed + 1,
            items: [
              ...currentSummary.items,
              {
                filename: '(batch)',
                basename: '(batch)',
                crc32: '',
                status: 'error',
                reason: err instanceof Error ? err.message : String(err),
                hasCover: false,
                hasMetadata: false
              }
            ]
          };
        });

        sendJson(res, 202, { started: true, romDir: resolved });
        return;
      }

      if (pathname === '/api/metadata' && req.method === 'GET') {
        const romDir = urlObj.searchParams.get('romDir') ?? '';
        const basename = urlObj.searchParams.get('basename') ?? '';
        if (!romDir || !isSafeBasename(basename)) {
          sendJson(res, 400, { error: 'Parametros invalidos.' });
          return;
        }
        const coversDir = path.resolve(romDir, 'covers');
        const candidates = [path.join(coversDir, `${basename}.txt`), path.join(coversDir, `${basename}.TXT`)];
        for (const cand of candidates) {
          const normCand = path.resolve(cand);
          if (!normCand.startsWith(coversDir + path.sep)) {
            sendJson(res, 403, { error: 'Acesso negado.' });
            return;
          }
          if (existsSync(normCand)) {
            const raw = await fs.readFile(normCand, 'utf8');
            const metadata = parseMetadataTxt(raw);
            if (!metadata) {
              sendJson(res, 404, { error: 'Metadados vazios.' });
              return;
            }
            sendJson(res, 200, { basename, metadata });
            return;
          }
        }
        sendJson(res, 404, { error: 'Metadados nao encontrados.' });
        return;
      }

      if (pathname === '/api/scrape-one' && req.method === 'POST') {
        if (currentSummary.running) {
          sendJson(res, 409, { error: 'Ja existe uma busca em andamento.' });
          return;
        }
        const body = await readJsonBody(req);
        const romDir = typeof body.romDir === 'string' ? body.romDir.trim() : '';
        const basename = typeof body.basename === 'string' ? body.basename.trim() : '';
        if (!romDir || !isSafeBasename(basename)) {
          sendJson(res, 400, { error: 'Parametros invalidos.' });
          return;
        }
        const { romDir: resolved } = await resolveRomDirectory(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida ou inacessivel.' });
          return;
        }
        const rawSources = Array.isArray(body.sources) ? body.sources : ['screenscraper', 'thegamesdb', 'libretro'];
        const sourceIds = rawSources.filter(
          (s): s is ProviderId => s === 'screenscraper' || s === 'thegamesdb' || s === 'libretro'
        );
        if (sourceIds.length === 0) {
          sendJson(res, 400, { error: 'Selecione ao menos uma fonte.' });
          return;
        }
        const rawRegion = typeof body.region === 'string' ? body.region.toLowerCase() : 'us';
        const region: RegionCode =
          rawRegion === 'eu' || rawRegion === 'jp' || rawRegion === 'br' ? rawRegion : 'us';

        const providers = sourceIds.map((id) => makeProvider(id, creds));
        const item = await runScrapeSingle({
          romDir: resolved,
          basename,
          providers,
          region
        });
        if (!item) {
          sendJson(res, 404, { error: 'ROM nao encontrada nessa pasta.' });
          return;
        }
        sendJson(res, 200, { ok: true, item });
        return;
      }

      if (pathname === '/api/cover/upload' && req.method === 'POST') {
        let body: Record<string, unknown>;
        try {
          body = await readJsonBody(req, 6 * 1024 * 1024);
        } catch (err) {
          if (err instanceof BodyTooLargeError) {
            sendJson(res, 400, { error: 'Imagem maior que 4 MB.' });
            return;
          }
          throw err;
        }
        const romDir = typeof body.romDir === 'string' ? body.romDir.trim() : '';
        const basename = typeof body.basename === 'string' ? body.basename.trim() : '';
        const rawData = typeof body.dataBase64 === 'string' ? body.dataBase64.trim() : '';
        if (!romDir || !isSafeBasename(basename) || !rawData) {
          sendJson(res, 400, { error: 'Parametros invalidos para upload de capa.' });
          return;
        }
        const { romDir: resolved } = await resolveRomDirectory(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida.' });
          return;
        }
        const b64 = rawData.replace(/^data:image\/[a-zA-Z0-9+.-]+;base64,/, '');
        const decoded = Buffer.from(b64, 'base64');
        if (decoded.length === 0 || decoded.length > 4 * 1024 * 1024) {
          sendJson(res, 400, { error: 'Imagem invalida ou maior que 4 MB.' });
          return;
        }
        const coversDir = path.resolve(resolved, 'covers');
        const targetPath = path.resolve(coversDir, `${basename}.png`);
        if (!targetPath.startsWith(coversDir + path.sep)) {
          sendJson(res, 403, { error: 'Acesso negado.' });
          return;
        }
        let pngBuf: Buffer;
        try {
          pngBuf = renderCoverPng(decoded);
        } catch (err) {
          sendJson(res, 400, {
            error: `Imagem nao suportada: ${err instanceof Error ? err.message : String(err)}`
          });
          return;
        }
        await writeFileAtomic(targetPath, pngBuf);
        sendJson(res, 200, { ok: true, hasCover: true, bytes: pngBuf.length });
        return;
      }

      if (pathname === '/api/open-covers' && req.method === 'POST') {
        const body = await readJsonBody(req);
        const romDir = typeof body.romDir === 'string' ? body.romDir.trim() : '';
        if (!romDir) {
          sendJson(res, 400, { error: 'Informe a pasta de ROMs.' });
          return;
        }
        const { romDir: resolved } = await resolveRomDirectory(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida ou inacessivel.' });
          return;
        }
        const coversDir = path.resolve(resolved, 'covers');
        if (!coversDir.startsWith(path.resolve(resolved) + path.sep)) {
          sendJson(res, 400, { error: 'Caminho de capas invalido.' });
          return;
        }
        await fs.mkdir(coversDir, { recursive: true });
        try {
          await openFolderFn(coversDir);
        } catch (err) {
          sendJson(res, 500, {
            error: `Nao foi possivel abrir a pasta covers: ${err instanceof Error ? err.message : String(err)}`
          });
          return;
        }
        sendJson(res, 200, { ok: true, coversDir });
        return;
      }

      if (pathname === '/api/cover' && req.method === 'GET') {
        const romDir = urlObj.searchParams.get('romDir') ?? '';
        const basename = urlObj.searchParams.get('basename') ?? '';
        if (!romDir || !isSafeBasename(basename)) {
          sendJson(res, 400, { error: 'Parametros invalidos.' });
          return;
        }
        const coversDir = path.resolve(romDir, 'covers');
        const candidates = [path.join(coversDir, `${basename}.png`), path.join(coversDir, `${basename}.PNG`)];
        for (const cand of candidates) {
          const normCand = path.resolve(cand);
          if (!normCand.startsWith(coversDir + path.sep)) {
            sendJson(res, 403, { error: 'Acesso negado.' });
            return;
          }
          if (existsSync(normCand)) {
            const data = await fs.readFile(normCand);
            res.writeHead(200, { 'Content-Type': 'image/png', 'Cache-Control': 'no-cache' });
            res.end(data);
            return;
          }
        }
        sendJson(res, 404, { error: 'Capa nao encontrada.' });
        return;
      }

      // Static Svelte SPA serving from dist/
      if (req.method === 'GET') {
        const reqRel = pathname === '/' ? 'index.html' : pathname.replace(/^\/+/, '');
        const resolved = path.resolve(distDir, reqRel);
        if (!resolved.startsWith(distDir + path.sep) && resolved !== path.join(distDir, 'index.html')) {
          sendJson(res, 403, { error: 'Forbidden' });
          return;
        }
        let target = resolved;
        if (!existsSync(target) || (await fs.stat(target)).isDirectory()) {
          target = path.join(distDir, 'index.html');
        }
        if (existsSync(target)) {
          const ext = path.extname(target).toLowerCase();
          const data = await fs.readFile(target);
          res.writeHead(200, { 'Content-Type': MIME_TYPES[ext] ?? 'application/octet-stream' });
          res.end(data);
          return;
        }
      }

      sendJson(res, 404, { error: 'Not found' });
    } catch (err) {
      sendJson(res, 500, { error: err instanceof Error ? err.message : 'Internal error' });
    }
  });

  return server;
}

function openBrowser(url: string): void {
  const cmd =
    process.platform === 'win32'
      ? { bin: 'cmd', args: ['/c', 'start', '', url] }
      : process.platform === 'darwin'
        ? { bin: 'open', args: [url] }
        : { bin: 'xdg-open', args: [url] };
  try {
    const child = spawn(cmd.bin, cmd.args, { detached: true, stdio: 'ignore' });
    child.unref();
  } catch {
    // Headless environment: URL is printed in stdout.
  }
}

const isMain = process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url);
if (isMain) {
  const port = Number.parseInt(process.env.PORT ?? '4321', 10) || 4321;
  const server = createScraperServer({ port });
  server.listen(port, '127.0.0.1', () => {
    const url = `http://127.0.0.1:${port}`;
    console.log(`ShadowGBA Scraper ativo em ${url}`);
    if (!process.argv.includes('--no-open') && process.env.NO_OPEN !== '1') {
      openBrowser(url);
    }
  });
}
