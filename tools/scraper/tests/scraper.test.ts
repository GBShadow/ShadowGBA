import assert from 'node:assert/strict';
import { promises as fs } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { PNG } from 'pngjs';
import {
  cleanNoIntroName,
  crc32Buffer,
  formatCrc32,
  resolveRomDirectory,
  scanRomDirectory
} from '../server/scanner.js';
import {
  formatGamelistXml,
  formatMetadataTxt,
  renderCoverPng,
  sanitizeAscii,
  writeFileAtomic
} from '../server/writer.js';
import { fetchWithRetry } from '../server/providers/base.js';
import { TheGamesDbProvider } from '../server/providers/thegamesdb.js';
import { LibretroThumbnailsProvider, sanitizeLibretroName } from '../server/providers/libretro.js';
import { runScrapeBatch, runScrapeSingle } from '../server/runner.js';

function makeTinyPng(w: number, h: number): Buffer {
  const png = new PNG({ width: w, height: h });
  for (let i = 0; i < w * h * 4; i += 4) {
    png.data[i] = 245;
    png.data[i + 1] = 166;
    png.data[i + 2] = 35;
    png.data[i + 3] = 255;
  }
  return PNG.sync.write(png);
}

/** Builds a minimal valid uncompressed ZIP with one inner file for testing inner CRC32. */
function makeStoredZip(entryName: string, content: Buffer): Buffer {
  const nameBuf = Buffer.from(entryName, 'utf8');
  const crc = crc32Buffer(content);
  const local = Buffer.alloc(30);
  local.writeUInt32LE(0x04034b50, 0);
  local.writeUInt16LE(20, 4);
  local.writeUInt32LE(crc, 14);
  local.writeUInt32LE(content.length, 18);
  local.writeUInt32LE(content.length, 22);
  local.writeUInt16LE(nameBuf.length, 26);

  const cd = Buffer.alloc(46);
  cd.writeUInt32LE(0x02014b50, 0);
  cd.writeUInt16LE(20, 4);
  cd.writeUInt16LE(20, 6);
  cd.writeUInt32LE(crc, 16);
  cd.writeUInt32LE(content.length, 20);
  cd.writeUInt32LE(content.length, 24);
  cd.writeUInt16LE(nameBuf.length, 28);
  cd.writeUInt32LE(0, 42);

  const cdOffset = local.length + nameBuf.length + content.length;
  const eocd = Buffer.alloc(22);
  eocd.writeUInt32LE(0x06054b50, 0);
  eocd.writeUInt16LE(1, 8);
  eocd.writeUInt16LE(1, 10);
  eocd.writeUInt32LE(cd.length + nameBuf.length, 12);
  eocd.writeUInt32LE(cdOffset, 16);

  return Buffer.concat([local, nameBuf, content, cd, nameBuf, eocd]);
}

test('scanner cleans No-Intro names, filters extensions, ignores covers/, and reads ZIP inner CRC32', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-scan-'));
  try {
    const rawRom = Buffer.from('SHADOWGBA-TEST-ROM-DATA');
    const expectedCrc = formatCrc32(crc32Buffer(rawRom));
    await fs.writeFile(path.join(dir, 'Zelda - Minish Cap (USA).gba'), rawRom);
    await fs.writeFile(path.join(dir, 'Metroid Fusion (Europe).zip'), makeStoredZip('Metroid Fusion.gba', rawRom));
    await fs.writeFile(path.join(dir, 'notes.txt'), 'ignore me');
    await fs.mkdir(path.join(dir, 'covers'), { recursive: true });
    await fs.writeFile(path.join(dir, 'covers', 'ignored.gba'), rawRom);

    assert.equal(cleanNoIntroName('Pokemon - Emerald Version (USA, Europe) [v1.1].gba'), 'Pokemon - Emerald Version');

    const roms = await scanRomDirectory(dir);
    assert.equal(roms.length, 2);
    assert.equal(roms[0].filename, 'Metroid Fusion (Europe).zip');
    assert.equal(roms[0].crc32, expectedCrc);
    assert.equal(roms[1].filename, 'Zelda - Minish Cap (USA).gba');
    assert.equal(roms[1].crc32, expectedCrc);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('writer renders 124x84 PNG, sanitizes ASCII metadata, writes atomically, and escapes XML', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-write-'));
  try {
    const png = renderCoverPng(makeTinyPng(240, 240));
    const parsed = PNG.sync.read(png);
    assert.equal(parsed.width, 124);
    assert.equal(parsed.height, 84);
    assert.ok(png.length <= 2 * 1024 * 1024);

    assert.equal(sanitizeAscii('Pokémon — Émerald! ★'), 'Pokemon - Emerald!');
    const txt = formatMetadataTxt({
      title: 'Pokémon Emerald',
      year: '2004',
      developer: 'Game Freak',
      genre: 'RPG',
      players: '1-4',
      rating: '9.0',
      description: 'Line 1\nLine 2 — Hoenn!'
    });
    assert.match(txt, /^title=Pokemon Emerald$/m);
    assert.match(txt, /^description=Line 1 Line 2 - Hoenn!$/m);

    const xml = formatGamelistXml([
      {
        romFilename: 'Tom & Jerry.gba',
        coverRelativePath: './covers/Tom & Jerry.png',
        metadata: {
          title: 'Tom & Jerry <GBA>',
          year: '2002',
          developer: 'Warthog',
          genre: 'Action',
          players: '1',
          rating: '7.5',
          description: 'Fast "chase" game.'
        }
      }
    ]);
    assert.ok(xml.includes('Tom &amp; Jerry &lt;GBA&gt;'));
    assert.ok(xml.includes('<rating>0.75</rating>'));
    assert.ok(xml.includes('<releasedate>20020101T000000</releasedate>'));

    const target = path.join(dir, 'covers', 'test.png');
    await writeFileAtomic(target, png);
    const saved = await fs.readFile(target);
    assert.equal(saved.length, png.length);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('fetchWithRetry retries on 429 and returns 404 without retrying', async () => {
  let calls = 0;
  const res = await fetchWithRetry('libretro', 'https://example.test/api', {
    region: 'us',
    maxRetries: 2,
    retryDelayMs: 5,
    fetchImpl: async () => {
      calls++;
      if (calls === 1) return new Response('rate limit', { status: 429 });
      return new Response('ok', { status: 200 });
    }
  });
  assert.equal(res.status, 200);
  assert.equal(calls, 2);

  let notFoundCalls = 0;
  const nf = await fetchWithRetry('thegamesdb', 'https://example.test/404', {
    region: 'us',
    maxRetries: 2,
    retryDelayMs: 5,
    fetchImpl: async () => {
      notFoundCalls++;
      return new Response('missing', { status: 404 });
    }
  });
  assert.equal(nf.status, 404);
  assert.equal(notFoundCalls, 1);
});

test('runner scrapes via TheGamesDB, skips existing files, and exports gamelist.xml', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-run-'));
  try {
    await fs.writeFile(path.join(dir, 'Golden Sun (USA).gba'), Buffer.from('GSUN'));
    const tinyPng = makeTinyPng(64, 64);

    const tgdb = new TheGamesDbProvider({
      thegamesdbApiKey: 'key'
    });

    const mockFetch: typeof fetch = async (input) => {
      const u = String(input);
      if (u.includes('api.thegamesdb.net')) {
        return new Response(
          JSON.stringify({
            data: {
              games: [
                {
                  id: 99,
                  game_title: 'Golden Sun',
                  release_date: '2001-11-11',
                  players: 1,
                  overview: 'Alchemy adventure.',
                  developers: [1],
                  genres: [2]
                }
              ]
            },
            include: {
              boxart: {
                base_url: { small: 'https://img.test/' },
                data: { '99': [{ filename: 'gs.png', type: 'boxart', side: 'front' }] }
              },
              developers: { data: { '1': { name: 'Camelot' } } },
              genres: { data: { '2': { name: 'RPG' } } }
            }
          }),
          { status: 200, headers: { 'Content-Type': 'application/json' } }
        );
      }
      if (u === 'https://img.test/gs.png') {
        return new Response(new Uint8Array(tinyPng), { status: 200, headers: { 'Content-Type': 'image/png' } });
      }
      return new Response('unexpected', { status: 500 });
    };

    const s1 = await runScrapeBatch({
      romDir: dir,
      providers: [tgdb],
      region: 'us',
      overwrite: false,
      exportXml: true,
      fetchImpl: mockFetch,
      retryDelayMs: 5
    });
    assert.equal(s1.downloaded, 1);
    assert.equal(s1.skipped, 0);
    assert.equal(s1.xmlExported, true);
    assert.equal(s1.items[0].provider, 'thegamesdb');

    const txt = await fs.readFile(path.join(dir, 'covers', 'Golden Sun (USA).txt'), 'utf8');
    assert.match(txt, /developer=Camelot/);
    assert.match(txt, /genre=RPG/);
    const xml = await fs.readFile(path.join(dir, 'gamelist.xml'), 'utf8');
    assert.ok(xml.includes('<name>Golden Sun</name>'));

    // Second pass without overwrite must skip
    const s2 = await runScrapeBatch({
      romDir: dir,
      providers: [tgdb],
      region: 'us',
      overwrite: false,
      exportXml: false,
      fetchImpl: mockFetch
    });
    assert.equal(s2.skipped, 1);
    assert.equal(s2.downloaded, 0);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('resolveRomDirectory redirects emulator root ShadowGBA/ to ShadowGBA/roms/gba/', async () => {
  const root = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-root-'));
  try {
    const nested = path.join(root, 'roms', 'gba');
    await fs.mkdir(nested, { recursive: true });
    await fs.writeFile(path.join(nested, 'Mario Kart (USA).gba'), Buffer.from('MKSC'));
    const res = await resolveRomDirectory(root);
    assert.equal(res.romDir, path.resolve(nested));
    assert.equal(res.autoResolved, true);
  } finally {
    await fs.rm(root, { recursive: true, force: true });
  }
});

test('runner fetches missing cover and blank metadata fields from fallback provider', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-cover-fb-'));
  try {
    await fs.writeFile(path.join(dir, 'Advance Wars (USA).gba'), Buffer.from('AWARS'));
    const tinyPng = makeTinyPng(80, 80);

    const primary = {
      id: 'thegamesdb' as const,
      label: 'TheGamesDB',
      async lookup() {
        return {
          provider: 'thegamesdb' as const,
          metadata: {
            title: 'Advance Wars',
            year: '2001',
            developer: 'Intelligent Systems',
            genre: '',
            players: '1-4',
            rating: '9.2',
            description: 'Turn-based tactical battles.'
          }
          // no coverBuffer!
        };
      }
    };

    const fallback = {
      id: 'libretro' as const,
      label: 'Libretro Thumbnails',
      async lookup() {
        return {
          provider: 'libretro' as const,
          metadata: {
            title: 'Advance Wars (Alt)',
            year: '2002',
            developer: 'IS',
            genre: 'Strategy',
            players: '1',
            rating: '8.0',
            description: 'Alt desc.'
          },
          coverBuffer: tinyPng
        };
      }
    };

    const summary = await runScrapeBatch({
      romDir: dir,
      providers: [primary, fallback],
      region: 'us',
      overwrite: false,
      exportXml: false
    });

    assert.equal(summary.downloaded, 1);
    assert.equal(summary.items[0].provider, 'thegamesdb');
    assert.equal(summary.items[0].hasCover, true);
    assert.equal(summary.items[0].hasMetadata, true);
    const savedPng = PNG.sync.read(await fs.readFile(path.join(dir, 'covers', 'Advance Wars (USA).png')));
    assert.equal(savedPng.width, 124);
    assert.equal(savedPng.height, 84);
    const txt = await fs.readFile(path.join(dir, 'covers', 'Advance Wars (USA).txt'), 'utf8');
    assert.match(txt, /^title=Advance Wars$/m);
    assert.match(txt, /^year=2001$/m);
    assert.match(txt, /^genre=Strategy$/m);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});

test('libretro provider sanitizes reserved chars and falls back across region tags', async () => {
  assert.equal(sanitizeLibretroName('Tom & Jerry: Infurnal Escape (USA)'), 'Tom _ Jerry_ Infurnal Escape (USA)');
  const tinyPng = makeTinyPng(64, 64);
  const seenUrls: string[] = [];
  const provider = new LibretroThumbnailsProvider();
  const res = await provider.lookup(
    {
      filename: 'Pokemon - Emerald Version (BR).gba',
      basename: 'Pokemon - Emerald Version (BR)',
      fullPath: '/tmp/x.gba',
      size: 16,
      crc32: '00000000',
      cleanName: 'Pokemon - Emerald Version',
      hasCover: false,
      hasMetadata: false
    },
    {
      region: 'us',
      retryDelayMs: 5,
      fetchImpl: async (input) => {
        const u = String(input);
        seenUrls.push(u);
        if (u.includes('USA%2C%20Europe')) {
          return new Response(new Uint8Array(tinyPng), { status: 200, headers: { 'Content-Type': 'image/png' } });
        }
        return new Response('missing', { status: 404 });
      }
    }
  );
  assert.ok(res && res.coverBuffer && res.coverBuffer.length > 0);
  assert.equal(res.provider, 'libretro');
  assert.ok(seenUrls.length >= 2);
});

test('runScrapeSingle uses custom query for lookup while preserving original ROM filename for saved files', async () => {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'sgba-query-'));
  try {
    await fs.writeFile(path.join(dir, 'pkmn_fr_hack.gba'), Buffer.from('HACK'));
    const tinyPng = makeTinyPng(64, 64);
    let lookedUpName = '';

    const item = await runScrapeSingle({
      romDir: dir,
      basename: 'pkmn_fr_hack',
      query: 'Pokemon - FireRed Version',
      region: 'us',
      providers: [
        {
          id: 'libretro',
          label: 'Libretro Thumbnails',
          async lookup(rom) {
            lookedUpName = rom.cleanName;
            return {
              provider: 'libretro',
              metadata: {
                title: rom.cleanName,
                year: '2004',
                developer: 'Game Freak',
                genre: 'RPG',
                players: '1-4',
                rating: '9',
                description: 'Custom search matched.'
              },
              coverBuffer: tinyPng
            };
          }
        }
      ]
    });

    assert.equal(lookedUpName, 'Pokemon - FireRed Version');
    assert.ok(item && item.status === 'downloaded');
    assert.equal(item.basename, 'pkmn_fr_hack');
    assert.equal(item.hasCover, true);
    assert.ok((await fs.readFile(path.join(dir, 'covers', 'pkmn_fr_hack.png'))).length > 0);
    const txt = await fs.readFile(path.join(dir, 'covers', 'pkmn_fr_hack.txt'), 'utf8');
    assert.match(txt, /^title=Pokemon - FireRed Version$/m);
  } finally {
    await fs.rm(dir, { recursive: true, force: true });
  }
});
