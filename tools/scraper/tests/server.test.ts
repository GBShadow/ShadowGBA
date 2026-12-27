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
