import assert from 'node:assert/strict';
import { promises as fs } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { PNG } from 'pngjs';
import type { ScraperProvider } from '../server/providers/base.js';
import { resolveConcurrency, runScrapeBatch } from '../server/runner.js';

function makePng(): Buffer {
  const p = new PNG({ width: 8, height: 8 });
  p.data.fill(180);
  return PNG.sync.write(p);
}

function fakeProvider(id: 'libretro' | 'thegamesdb', fn: ScraperProvider['lookup']): ScraperProvider {
  return { id, label: id, lookup: fn };
}

test('resolveConcurrency defaults to 4 for libretro-only, 1 otherwise, and clamps 1..4', () => {
  const lib = fakeProvider('libretro', async () => null);
  const tgdb = fakeProvider('thegamesdb', async () => null);
  assert.equal(resolveConcurrency([lib]), 4);
  assert.equal(resolveConcurrency([tgdb]), 1);
  assert.equal(resolveConcurrency([tgdb, lib]), 1);
  assert.equal(resolveConcurrency([lib], 0), 1);
  assert.equal(resolveConcurrency([lib], 99), 4);
  assert.equal(resolveConcurrency([tgdb], 3), 3);
});

test('runScrapeBatch runs libretro pool concurrently (<=4), preserves order, and isolates errors', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-pool-'));
  try {
    const names = ['A.gba', 'B.gba', 'C.gba', 'D.gba', 'E.gba', 'F.gba'];
    for (const n of names) {
      await fs.writeFile(path.join(dir, n), Buffer.from(n));
    }

    let inFlight = 0;
    let maxInFlight = 0;
    const provider = fakeProvider('libretro', async (rom) => {
      inFlight++;
      if (inFlight > maxInFlight) maxInFlight = inFlight;
      await new Promise((r) => setTimeout(r, 40));
      inFlight--;

      if (rom.basename === 'C') throw new Error('boom');
      return {
        provider: 'libretro',
        metadata: {
          title: rom.basename,
          year: '2004',
          developer: 'Dev',
          genre: 'RPG',
          players: '1',
          rating: '8',
          description: 'Desc'
        },
        coverBuffer: makePng()
      };
    });

    const summary = await runScrapeBatch({
      romDir: dir,
      providers: [provider],
      region: 'us',
      overwrite: true,
      exportXml: true
    });

    assert.ok(maxInFlight >= 2, `Expected parallelism, got maxInFlight=${maxInFlight}`);
    assert.ok(maxInFlight <= 4, `Expected cap <=4, got maxInFlight=${maxInFlight}`);
    assert.equal(summary.total, 6);
    assert.equal(summary.done, 6);
    assert.equal(summary.downloaded, 5);
    assert.equal(summary.failed, 1);
    assert.equal(summary.skipped, 0);
    assert.equal(summary.missing, 0);
    assert.deepEqual(summary.items.map((i) => i.basename), ['A', 'B', 'C', 'D', 'E', 'F']);
    assert.equal(summary.items[2].status, 'error');
    const xml = await fs.readFile(path.join(dir, 'gamelist.xml'), 'utf8');
    assert.ok(xml.indexOf('A.gba') < xml.indexOf('B.gba'));
    assert.ok(xml.indexOf('B.gba') < xml.indexOf('D.gba'));
    assert.ok(!xml.includes('C.gba'));

    // End-to-end clamp through runScrapeBatch: concurrency=0 behaves sequentially (maxInFlight === 1)
    let seqInFlight = 0;
    let seqMax = 0;
    const seqProvider = fakeProvider('libretro', async (rom) => {
      seqInFlight++;
      if (seqInFlight > seqMax) seqMax = seqInFlight;
      await new Promise((r) => setTimeout(r, 20));
      seqInFlight--;
      return {
        provider: 'libretro',
        metadata: { title: rom.basename, year: '2004', developer: 'Dev', genre: 'RPG', players: '1', rating: '8', description: 'Desc' },
        coverBuffer: makePng()
      };
    });
    const seqSummary = await runScrapeBatch({
      romDir: dir,
      providers: [seqProvider],
      region: 'us',
      overwrite: true,
      exportXml: false,
      concurrency: 0
    });
    assert.equal(seqMax, 1);
    assert.equal(seqSummary.downloaded, 6);

    // concurrency=99 clamps to <=4
    let highInFlight = 0;
    let highMax = 0;
    const highProvider = fakeProvider('libretro', async (rom) => {
      highInFlight++;
      if (highInFlight > highMax) highMax = highInFlight;
      await new Promise((r) => setTimeout(r, 30));
      highInFlight--;
      return {
        provider: 'libretro',
        metadata: { title: rom.basename, year: '2004', developer: 'Dev', genre: 'RPG', players: '1', rating: '8', description: 'Desc' },
        coverBuffer: makePng()
      };
    });
    const highSummary = await runScrapeBatch({
      romDir: dir,
      providers: [highProvider],
      region: 'us',
      overwrite: true,
      exportXml: false,
      concurrency: 99
    });
    assert.ok(highMax >= 2 && highMax <= 4, `Expected clamped 2..4, got ${highMax}`);
    assert.equal(highSummary.downloaded, 6);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});
