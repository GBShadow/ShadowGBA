import { createReadStream, promises as fs } from 'node:fs';
import path from 'node:path';

export const GBA_EXTENSIONS = new Set(['.gba', '.zip', '.bin', '.agb', '.gbz']);
const SKIP_DIRS = new Set(['covers', 'patches', 'save', 'state', 'cfg', 'snap', 'cheat']);

export interface ScannedRom {
  filename: string;
  basename: string;
  fullPath: string;
  size: number;
  crc32: string;
  cleanName: string;
  hasCover: boolean;
  hasMetadata: boolean;
}

const CRC32_TABLE = (() => {
  const table = new Uint32Array(256);
  for (let i = 0; i < 256; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) {
      c = (c & 1) !== 0 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    }
    table[i] = c >>> 0;
  }
  return table;
})();

export function crc32Buffer(buf: Uint8Array): number {
  let crc = 0xffffffff;
  for (let i = 0; i < buf.length; i++) {
    crc = CRC32_TABLE[(crc ^ buf[i]) & 0xff] ^ (crc >>> 8);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

export function formatCrc32(crc: number): string {
  return (crc >>> 0).toString(16).toUpperCase().padStart(8, '0');
}

export function stripRomExtension(filename: string): string {
  const ext = path.extname(filename);
  return ext.length > 0 && ext.length < filename.length ? filename.slice(0, -ext.length) : filename;
}

export function cleanNoIntroName(filename: string): string {
  const base = stripRomExtension(filename);
  return base
    .replace(/\([^)]*\)/g, ' ')
    .replace(/\[[^\]]*\]/g, ' ')
    .replace(/[_]+/g, ' ')
    .replace(/\s+/g, ' ')
    .trim();
}

export async function computeFileCrc32(filePath: string): Promise<string> {
  return new Promise((resolve, reject) => {
    let crc = 0xffffffff;
    const stream = createReadStream(filePath, { highWaterMark: 64 * 1024 });
    stream.on('data', (chunk: Buffer | string) => {
      const buf = typeof chunk === 'string' ? Buffer.from(chunk) : chunk;
      for (let i = 0; i < buf.length; i++) {
        crc = CRC32_TABLE[(crc ^ buf[i]) & 0xff] ^ (crc >>> 8);
      }
    });
    stream.on('error', reject);
    stream.on('end', () => resolve(formatCrc32((crc ^ 0xffffffff) >>> 0)));
  });
}

/**
 * Reads the central directory of a ZIP file and returns the CRC32 & uncompressed size
 * of the inner GBA ROM entry (fallback: first non-directory entry).
 */
export async function readZipInnerRomInfo(zipPath: string): Promise<{ crc32: string; size: number; name: string } | null> {
  const fh = await fs.open(zipPath, 'r');
  try {
    const stat = await fh.stat();
    const tailLen = Math.min(stat.size, 65557);
    const tail = Buffer.alloc(tailLen);
    await fh.read(tail, 0, tailLen, stat.size - tailLen);

    let eocdOffset = -1;
    for (let i = tailLen - 22; i >= 0; i--) {
      if (tail.readUInt32LE(i) === 0x06054b50) {
        eocdOffset = i;
        break;
      }
    }
    if (eocdOffset < 0) return null;

    const totalEntries = tail.readUInt16LE(eocdOffset + 10);
    const cdSize = tail.readUInt32LE(eocdOffset + 12);
    const cdOffset = tail.readUInt32LE(eocdOffset + 16);
    if (cdOffset + cdSize > stat.size) return null;

    const cd = Buffer.alloc(cdSize);
    await fh.read(cd, 0, cdSize, cdOffset);

    let pos = 0;
    let firstFile: { crc32: string; size: number; name: string } | null = null;
    for (let i = 0; i < totalEntries && pos + 46 <= cd.length; i++) {
      if (cd.readUInt32LE(pos) !== 0x02014b50) break;
      const crc = cd.readUInt32LE(pos + 16);
      const uncompSize = cd.readUInt32LE(pos + 24);
      const nameLen = cd.readUInt16LE(pos + 28);
      const extraLen = cd.readUInt16LE(pos + 30);
      const commentLen = cd.readUInt16LE(pos + 32);
      const name = cd.subarray(pos + 46, pos + 46 + nameLen).toString('utf8');
      pos += 46 + nameLen + extraLen + commentLen;

      if (name.endsWith('/')) continue;
      const entry = { crc32: formatCrc32(crc), size: uncompSize, name };
      if (!firstFile) firstFile = entry;
      const ext = path.extname(name).toLowerCase();
      if (ext === '.gba' || ext === '.agb' || ext === '.bin') {
        return entry;
      }
    }
    return firstFile;
  } finally {
    await fh.close();
  }
}

async function fileExistsNonEmpty(p: string): Promise<boolean> {
  try {
    const st = await fs.stat(p);
    return st.isFile() && st.size > 0;
  } catch {
    return false;
  }
}

/**
 * If the user selects the emulator root (ShadowGBA/) instead of ShadowGBA/roms/gba/,
 * resolve automatically to <dir>/roms/gba so covers and metadata always land in the
 * right folder read by the PSP emulator.
 */
export async function resolveRomDirectory(inputDir: string): Promise<{ romDir: string; autoResolved: boolean }> {
  const resolved = path.resolve(inputDir);
  const directEntries = await fs.readdir(resolved, { withFileTypes: true }).catch(() => []);
  const hasDirectRom = directEntries.some(
    (e) => e.isFile() && GBA_EXTENSIONS.has(path.extname(e.name).toLowerCase())
  );
  if (hasDirectRom) {
    return { romDir: resolved, autoResolved: false };
  }
  const nested = path.join(resolved, 'roms', 'gba');
  const nestedStat = await fs.stat(nested).catch(() => null);
  if (nestedStat?.isDirectory()) {
    return { romDir: nested, autoResolved: true };
  }
  return { romDir: resolved, autoResolved: false };
}

export async function scanRomDirectory(romDir: string): Promise<ScannedRom[]> {
  const resolved = path.resolve(romDir);
  const entries = await fs.readdir(resolved, { withFileTypes: true });
  const coversDir = path.join(resolved, 'covers');
  const results: ScannedRom[] = [];

  for (const entry of entries) {
    if (entry.isDirectory()) {
      if (SKIP_DIRS.has(entry.name.toLowerCase())) continue;
      continue;
    }
    if (!entry.isFile()) continue;

    const ext = path.extname(entry.name).toLowerCase();
    if (!GBA_EXTENSIONS.has(ext)) continue;

    const fullPath = path.join(resolved, entry.name);
    const stat = await fs.stat(fullPath);
    const basename = stripRomExtension(entry.name);

    let crc32: string;
    let size = stat.size;
    if (ext === '.zip') {
      const inner = await readZipInnerRomInfo(fullPath);
      if (inner) {
        crc32 = inner.crc32;
        size = inner.size;
      } else {
        crc32 = await computeFileCrc32(fullPath);
      }
    } else {
      crc32 = await computeFileCrc32(fullPath);
    }

    const hasCover =
      (await fileExistsNonEmpty(path.join(coversDir, `${basename}.png`))) ||
      (await fileExistsNonEmpty(path.join(coversDir, `${basename}.PNG`)));
    const hasMetadata = await fileExistsNonEmpty(path.join(coversDir, `${basename}.txt`));

    results.push({
      filename: entry.name,
      basename,
      fullPath,
      size,
      crc32,
      cleanName: cleanNoIntroName(entry.name),
      hasCover,
      hasMetadata
    });
  }

  results.sort((a, b) => a.filename.localeCompare(b.filename, 'en', { sensitivity: 'base' }));
  return results;
}
