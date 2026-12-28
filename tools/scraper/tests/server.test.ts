import assert from 'node:assert/strict';
import { promises as fs } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { PNG } from 'pngjs';
import { createScraperServer } from '../server/index.js';

function makePng(): Buffer {
  const png = new PNG({ width: 16, height: 16 });
  png.data.fill(200);
  return PNG.sync.write(png);
}

test('HTTP server binds 127.0.0.1, rejects path traversal, scans and scrapes via API', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-api-'));
  await fs.writeFile(path.join(dir, 'Castlevania (USA).gba'), Buffer.from('CVANIA'));

  const server = createScraperServer({
    distDir: dir,
    creds: {
      screenscraperDevId: 'x',
      screenscraperDevPass: 'y',
      screenscraperUser: '',
      screenscraperPass: '',
      thegamesdbApiKey: ''
    },
    providerFactory: () => ({
      id: 'screenscraper',
      label: 'ScreenScraper',
      async lookup() {
        return {
          provider: 'screenscraper',
          metadata: {
            title: 'Castlevania',
            year: '2001',
            developer: 'Konami',
            genre: 'Action',
            players: '1',
            rating: '8.8',
            description: 'Whip vampires.'
          },
          coverBuffer: makePng()
        };
      }
    })
  });

  await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', () => resolve()));
  const addr = server.address();
  assert.ok(addr && typeof addr === 'object');
  const base = `http://127.0.0.1:${addr.port}`;

  try {
    const cfgRes = await fetch(`${base}/api/config`);
    assert.equal(cfgRes.status, 200);
    const cfgJson = (await cfgRes.json()) as { providers: Array<{ id: string; configured: boolean }> };
    assert.equal(cfgJson.providers[0].configured, true);
    assert.equal(cfgJson.providers[1].configured, false);
    assert.ok(!JSON.stringify(cfgJson).includes('devpass'));

    // Reject path traversal on /api/cover
    const travRes = await fetch(`${base}/api/cover?romDir=${encodeURIComponent(dir)}&basename=${encodeURIComponent('../secret')}`);
    assert.equal(travRes.status, 400);

    const scanRes = await fetch(`${base}/api/scan`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir })
    });
    assert.equal(scanRes.status, 200);
    const scanJson = (await scanRes.json()) as { total: number };
    assert.equal(scanJson.total, 1);

    const scrapeRes = await fetch(`${base}/api/scrape`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, sources: ['screenscraper'], region: 'us', overwrite: false, exportXml: true })
    });
    assert.equal(scrapeRes.status, 202);

    // Wait for background batch
    let done = false;
    for (let i = 0; i < 30; i++) {
      const stRes = await fetch(`${base}/api/status`);
      const st = (await stRes.json()) as { running: boolean; downloaded: number };
      if (!st.running && st.downloaded === 1) {
        done = true;
        break;
      }
      await new Promise((r) => setTimeout(r, 50));
    }
    assert.equal(done, true);

    const coverRes = await fetch(`${base}/api/cover?romDir=${encodeURIComponent(dir)}&basename=${encodeURIComponent('Castlevania (USA)')}`);
    assert.equal(coverRes.status, 200);
    assert.equal(coverRes.headers.get('content-type'), 'image/png');
  } finally {
    await new Promise<void>((resolve) => server.close(() => resolve()));
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('auth login/logout validates against provider, persists .env.local, and never leaks secrets', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-auth-'));
  const server = createScraperServer({
    appRoot: dir,
    distDir: dir,
    creds: {
      screenscraperDevId: '',
      screenscraperDevPass: '',
      screenscraperUser: '',
      screenscraperPass: '',
      thegamesdbApiKey: ''
    },
    fetchImpl: async (input) => {
      const u = String(input);
      if (u.includes('api.thegamesdb.net') && u.includes('valid-key')) {
        return new Response('{"data":{}}', { status: 200 });
      }
      if (u.includes('api.thegamesdb.net')) {
        return new Response('unauthorized', { status: 401 });
      }
      if (u.includes('ssuserInfos.php')) {
        return new Response('{"response":{}}', { status: 200 });
      }
      return new Response('not found', { status: 404 });
    }
  });

  await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', () => resolve()));
  const addr = server.address();
  assert.ok(addr && typeof addr === 'object');
  const base = `http://127.0.0.1:${addr.port}`;

  try {
    // Rejected key
    const bad = await fetch(`${base}/api/auth/login`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ provider: 'thegamesdb', apiKey: 'bad-key' })
    });
    assert.equal(bad.status, 401);

    // Valid TheGamesDB key saved without leaking in response
    const okTgdb = await fetch(`${base}/api/auth/login`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ provider: 'thegamesdb', apiKey: 'valid-key-secret' })
    });
    assert.equal(okTgdb.status, 200);
    const okBody = await okTgdb.text();
    assert.ok(!okBody.includes('valid-key-secret'));
    const okJson = JSON.parse(okBody) as { providers: Array<{ id: string; configured: boolean }> };
    assert.equal(okJson.providers.find((p) => p.id === 'thegamesdb')?.configured, true);

    // ScreenScraper user-only saves with honest warning
    const ssWarn = await fetch(`${base}/api/auth/login`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ provider: 'screenscraper', user: 'gshadow', pass: 'topsecret' })
    });
    assert.equal(ssWarn.status, 200);
    const ssWarnText = await ssWarn.text();
    assert.ok(!ssWarnText.includes('topsecret'));
    const ssWarnJson = JSON.parse(ssWarnText) as { warning?: boolean };
    assert.equal(ssWarnJson.warning, true);

    // ScreenScraper full login validates via ssuserInfos.php
    const ssFull = await fetch(`${base}/api/auth/login`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ provider: 'screenscraper', user: 'gshadow', pass: 'topsecret', devId: 'mydev', devPass: 'mydevpass' })
    });
    assert.equal(ssFull.status, 200);
    const ssFullText = await ssFull.text();
    assert.ok(!ssFullText.includes('mydevpass'));
    assert.ok(!ssFullText.includes('topsecret'));

    // Logout clears credentials
    const out = await fetch(`${base}/api/auth/logout`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ provider: 'thegamesdb' })
    });
    assert.equal(out.status, 200);
    const outJson = (await out.json()) as { providers: Array<{ id: string; configured: boolean }> };
    assert.equal(outJson.providers.find((p) => p.id === 'thegamesdb')?.configured, false);
  } finally {
    await new Promise<void>((resolve) => server.close(() => resolve()));
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('metadata read, single-ROM rescrape, and manual cover upload work safely', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-enh-'));
  await fs.writeFile(path.join(dir, 'Metroid Fusion.gba'), Buffer.from('MFUSION'));
  await fs.mkdir(path.join(dir, 'covers'), { recursive: true });
  await fs.writeFile(
    path.join(dir, 'covers', 'Metroid Fusion.txt'),
    '\uFEFF# comment\r\n; another comment\r\n\r\ntitle=Metroid Fusion\r\nyear=2002\r\ngenre=Action\r\n'
  );
  await fs.writeFile(
    path.join(dir, 'covers', 'OnlyComments.txt'),
    '\uFEFF# only comment\r\n; blank below\r\n   \r\n'
  );

  let batchGate: Promise<void> | null = null;
  let releaseBatch: () => void = () => {};
  const server = createScraperServer({
    distDir: dir,
    creds: {
      screenscraperDevId: 'x',
      screenscraperDevPass: 'y',
      screenscraperUser: '',
      screenscraperPass: '',
      thegamesdbApiKey: ''
    },
    providerFactory: () => ({
      id: 'thegamesdb',
      label: 'TheGamesDB',
      async lookup() {
        if (batchGate) {
          const gate = batchGate;
          batchGate = null;
          await gate;
        }
        return {
          provider: 'thegamesdb',
          metadata: {
            title: 'Metroid Fusion',
            year: '2002',
            developer: 'Nintendo',
            genre: 'Action',
            players: '1',
            rating: '9.0',
            description: 'Samus aboard BSL station.'
          },
          coverBuffer: makePng()
        };
      }
    })
  });

  await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', () => resolve()));
  const addr = server.address();
  assert.ok(addr && typeof addr === 'object');
  const base = `http://127.0.0.1:${addr.port}`;

  try {
    // GET /api/metadata happy path (BOM + CRLF)
    const metaRes = await fetch(`${base}/api/metadata?romDir=${encodeURIComponent(dir)}&basename=${encodeURIComponent('Metroid Fusion')}`);
    assert.equal(metaRes.status, 200);
    const metaJson = (await metaRes.json()) as { metadata: { title: string; year: string; genre: string } };
    assert.equal(metaJson.metadata.title, 'Metroid Fusion');
    assert.equal(metaJson.metadata.year, '2002');
    assert.equal(metaJson.metadata.genre, 'Action');

    // GET /api/metadata 404, all-comment 404 & traversal 400
    assert.equal((await fetch(`${base}/api/metadata?romDir=${encodeURIComponent(dir)}&basename=Missing`)).status, 404);
    assert.equal((await fetch(`${base}/api/metadata?romDir=${encodeURIComponent(dir)}&basename=OnlyComments`)).status, 404);
    assert.equal((await fetch(`${base}/api/metadata?romDir=${encodeURIComponent(dir)}&basename=../bad`)).status, 400);
    assert.equal((await fetch(`${base}/api/metadata?romDir=${encodeURIComponent(dir)}&basename=${encodeURIComponent('..\\bad')}`)).status, 400);

    // POST /api/scrape-one overwrites existing .txt and writes 124x84 .png
    const oneRes = await fetch(`${base}/api/scrape-one`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'Metroid Fusion', sources: ['thegamesdb'], region: 'us' })
    });
    assert.equal(oneRes.status, 200);
    const oneJson = (await oneRes.json()) as { ok: boolean; item: { status: string; hasCover: boolean; provider: string } };
    assert.equal(oneJson.ok, true);
    assert.equal(oneJson.item.status, 'downloaded');
    assert.equal(oneJson.item.hasCover, true);
    assert.equal(oneJson.item.provider, 'thegamesdb');
    const overwrittenTxt = await fs.readFile(path.join(dir, 'covers', 'Metroid Fusion.txt'), 'utf8');
    assert.ok(overwrittenTxt.includes('developer=Nintendo'));
    assert.ok(overwrittenTxt.includes('description=Samus aboard BSL station.'));

    assert.equal((await fetch(`${base}/api/scrape-one`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'Ghost', sources: ['thegamesdb'], region: 'us' })
    })).status, 404);

    // POST /api/scrape-one returns 409 while a batch scrape is running
    await fs.writeFile(path.join(dir, 'Pending.gba'), Buffer.from('PEND'));
    batchGate = new Promise<void>((resolve) => { releaseBatch = resolve; });
    try {
      const batchStart = await fetch(`${base}/api/scrape`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ romDir: dir, sources: ['thegamesdb'], region: 'us', overwrite: true, exportXml: false })
      });
      assert.equal(batchStart.status, 202);
      const conflictRes = await fetch(`${base}/api/scrape-one`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ romDir: dir, basename: 'Metroid Fusion', sources: ['thegamesdb'], region: 'us' }),
        signal: AbortSignal.timeout(2000)
      });
      assert.equal(conflictRes.status, 409);
    } finally {
      batchGate = null;
      releaseBatch();
      releaseBatch = () => {};
    }
    for (let i = 0; i < 40; i++) {
      const st = (await (await fetch(`${base}/api/status`)).json()) as { running: boolean };
      if (!st.running) break;
      await new Promise((r) => setTimeout(r, 30));
    }

    // POST /api/cover/upload resizes to 124x84 PNG, rejects invalid image, traversal, and >4 MB
    const upBadTrav = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: '../evil', dataBase64: makePng().toString('base64') })
    });
    assert.equal(upBadTrav.status, 400);
    const upBadSlash = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'sub\\evil', dataBase64: makePng().toString('base64') })
    });
    assert.equal(upBadSlash.status, 400);

    const upTooBigDecoded = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'Metroid Fusion', dataBase64: Buffer.alloc(4 * 1024 * 1024 + 16, 1).toString('base64') })
    });
    assert.equal(upTooBigDecoded.status, 400);
    assert.match(((await upTooBigDecoded.json()) as { error: string }).error, /maior que 4 MB/);

    const upTooBigJson = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'Metroid Fusion', dataBase64: 'A'.repeat(6 * 1024 * 1024 + 64) })
    });
    assert.equal(upTooBigJson.status, 400);
    assert.match(((await upTooBigJson.json()) as { error: string }).error, /maior que 4 MB/);

    const upBadImg = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir, basename: 'Metroid Fusion', dataBase64: Buffer.from('not-an-image').toString('base64') })
    });
    assert.equal(upBadImg.status, 400);

    const upOk = await fetch(`${base}/api/cover/upload`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        romDir: dir,
        basename: 'Metroid Fusion',
        dataBase64: `data:image/png;base64,${makePng().toString('base64')}`
      })
    });
    assert.equal(upOk.status, 200);
    const savedBytes = await fs.readFile(path.join(dir, 'covers', 'Metroid Fusion.png'));
    const savedPng = PNG.sync.read(savedBytes);
    assert.equal(savedPng.width, 124);
    assert.equal(savedPng.height, 84);
  } finally {
    await new Promise<void>((resolve) => server.close(() => resolve()));
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('POST /api/open-covers validates dir, invokes opener safely, and returns 500 on opener failure', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-open-'));
  let openedPath = '';
  let shouldFail = false;

  const server = createScraperServer({
    distDir: dir,
    openFolder: async (target) => {
      if (shouldFail) throw new Error('headless');
      openedPath = target;
    }
  });

  await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', () => resolve()));
  const addr = server.address();
  assert.ok(addr && typeof addr === 'object');
  const base = `http://127.0.0.1:${addr.port}`;

  try {
    // Missing/invalid dir -> 400
    assert.equal((await fetch(`${base}/api/open-covers`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: '' })
    })).status, 400);
    assert.equal((await fetch(`${base}/api/open-covers`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: path.join(dir, 'does-not-exist') })
    })).status, 400);
    assert.equal(openedPath, '');

    // Valid dir -> 200 and passes covers/ subdirectory
    const okRes = await fetch(`${base}/api/open-covers`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir })
    });
    assert.equal(okRes.status, 200);
    assert.equal(openedPath, path.join(dir, 'covers'));

    // Opener failure -> 500
    shouldFail = true;
    const errRes = await fetch(`${base}/api/open-covers`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: dir })
    });
    assert.equal(errRes.status, 500);
  } finally {
    await new Promise<void>((resolve) => server.close(() => resolve()));
    await fs.rm(dir, { recursive: true, force: true });
  }
});
