import { spawn } from 'node:child_process';
import { existsSync, promises as fs } from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCredentials, summarizeCredentials, type ScraperCredentials } from './env.js';
import type { ProviderId, RegionCode, ScraperProvider } from './providers/base.js';
import { ScreenScraperProvider } from './providers/screenscraper.js';
import { TheGamesDbProvider } from './providers/thegamesdb.js';
import { LibretroThumbnailsProvider } from './providers/libretro.js';
import { runScrapeBatch, type ScrapeSummary } from './runner.js';
import { scanRomDirectory } from './scanner.js';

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
  providerFactory?: (id: ProviderId, creds: ScraperCredentials) => ScraperProvider;
}

function sendJson(res: http.ServerResponse, status: number, payload: unknown): void {
  const body = JSON.stringify(payload);
  res.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store'
  });
  res.end(body);
}

async function readJsonBody(req: http.IncomingMessage, maxBytes = 32 * 1024): Promise<Record<string, unknown>> {
  const chunks: Buffer[] = [];
  let total = 0;
  for await (const chunk of req) {
    const b = Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk);
    total += b.length;
    if (total > maxBytes) throw new Error('Request body too large');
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
  const creds = opts.creds ?? loadCredentials(appRoot);
  const credStatus = summarizeCredentials(creds);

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
        sendJson(res, 200, {
          providers: [
            {
              id: 'screenscraper',
              label: 'ScreenScraper',
              configured: credStatus.screenscraper,
              hasAccount: credStatus.screenscraperAccount,
              hint: 'SCREENSCRAPER_DEV_ID / SCREENSCRAPER_DEV_PASS (+ conta opcional)'
            },
            {
              id: 'thegamesdb',
              label: 'TheGamesDB',
              configured: credStatus.thegamesdb,
              hint: 'THEGAMESDB_API_KEY'
            },
            {
              id: 'libretro',
              label: 'Libretro Thumbnails',
              configured: true,
              hint: 'Sem conta / zero-config (capas No-Intro, sem metadados de texto)'
            }
          ]
        });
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
        const resolved = path.resolve(romDir);
        const st = await fs.stat(resolved).catch(() => null);
        if (!st || !st.isDirectory()) {
          sendJson(res, 400, { error: 'Pasta de ROMs invalida ou inacessivel.' });
          return;
        }
        const roms = await scanRomDirectory(resolved);
        sendJson(res, 200, { romDir: resolved, total: roms.length, roms });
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
        const resolved = path.resolve(romDir);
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
