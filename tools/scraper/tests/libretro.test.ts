import assert from 'node:assert/strict';
import test from 'node:test';
import { LibretroThumbnailsProvider } from '../server/providers/libretro.js';
import type { ScannedRom } from '../server/scanner.js';

const sampleRom: ScannedRom = {
  filename: 'My Hack.gba',
  basename: 'My Hack',
  fullPath: '/roms/My Hack.gba',
  cleanName: 'My Hack',
  crc32: '12345678',
  size: 1024,
  hasCover: false,
  hasMetadata: false
};

test('Libretro falls back from Named_Boxarts to Named_Titles when Boxarts return 404', async () => {
  const seen: string[] = [];
  const fakePng = Buffer.from([0x89, 0x50, 0x4e, 0x47, 1, 2, 3, 4]);
  const fetchImpl: typeof fetch = async (input) => {
    const url = String(input);
    seen.push(url);
    if (url.includes('/Named_Titles/')) {
      return new Response(fakePng, { status: 200 });
    }
    return new Response('missing', { status: 404 });
  };

  const provider = new LibretroThumbnailsProvider();
  const res = await provider.lookup(sampleRom, {
    region: 'us',
    fetchImpl,
    maxRetries: 0
  });

  assert.ok(res);
  assert.equal(res.provider, 'libretro');
  assert.deepEqual(res.coverBuffer, fakePng);
  const firstTitleIdx = seen.findIndex((u) => u.includes('/Named_Titles/'));
  const lastBoxartIdx = seen.reduce((acc, u, idx) => (u.includes('/Named_Boxarts/') ? idx : acc), -1);
  assert.ok(lastBoxartIdx >= 0);
  assert.ok(firstTitleIdx > lastBoxartIdx);
  assert.ok(!seen.some((u) => u.includes('/Named_Snaps/')));
});

test('Libretro short-circuits on Named_Boxarts without probing Titles or Snaps', async () => {
  const seen: string[] = [];
  const fakePng = Buffer.from([0x89, 0x50, 0x4e, 0x47, 5, 4, 3, 2]);
  const fetchImpl: typeof fetch = async (input) => {
    const url = String(input);
    seen.push(url);
    if (url.includes('/Named_Boxarts/') && url.includes('My%20Hack.png')) {
      return new Response(fakePng, { status: 200 });
    }
    return new Response('missing', { status: 404 });
  };

  const provider = new LibretroThumbnailsProvider();
  const res = await provider.lookup(sampleRom, { region: 'us', fetchImpl, maxRetries: 0 });
  assert.ok(res);
  assert.deepEqual(res.coverBuffer, fakePng);
  assert.equal(seen.length, 1);
  assert.ok(seen[0].includes('/Named_Boxarts/'));
});

test('Libretro falls back to Named_Snaps when Boxarts and Titles return 404', async () => {
  const fakePng = Buffer.from([0x89, 0x50, 0x4e, 0x47, 9, 8, 7, 6]);
  const fetchImpl: typeof fetch = async (input) => {
    const url = String(input);
    if (url.includes('/Named_Snaps/') && url.includes('My%20Hack.png')) {
      return new Response(fakePng, { status: 200 });
    }
    return new Response('missing', { status: 404 });
  };

  const provider = new LibretroThumbnailsProvider();
  const res = await provider.lookup(sampleRom, { region: 'us', fetchImpl, maxRetries: 0 });
  assert.ok(res);
  assert.deepEqual(res.coverBuffer, fakePng);
});

test('Libretro returns null when all three folders return 404', async () => {
  const fetchImpl: typeof fetch = async () => new Response('missing', { status: 404 });
  const provider = new LibretroThumbnailsProvider();
  const res = await provider.lookup(sampleRom, { region: 'us', fetchImpl, maxRetries: 0 });
  assert.equal(res, null);
});
