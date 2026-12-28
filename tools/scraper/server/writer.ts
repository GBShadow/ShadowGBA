import { promises as fs } from 'node:fs';
import path from 'node:path';
import jpeg from 'jpeg-js';
import { PNG } from 'pngjs';

export const COVER_BOX_W = 124;
export const COVER_BOX_H = 84;
export const COVER_MAX_BYTES = 2 * 1024 * 1024;

export interface GameMetadata {
  title: string;
  year: string;
  developer: string;
  publisher?: string;
  genre: string;
  players: string;
  rating: string;
  description: string;
}

export interface GamelistEntry {
  romFilename: string;
  coverRelativePath?: string;
  metadata: GameMetadata;
}

/**
 * Transliterates common accented/typographic Unicode characters into crisp ASCII
 * so the PSP bitmap font renders cleanly with zero broken glyphs.
 */
export function sanitizeAscii(input: string, maxLen = 256): string {
  const normalized = input
    .normalize('NFD')
    .replace(/[\u0300-\u036f]/g, '')
    .replace(/[\u2018\u2019]/g, "'")
    .replace(/[\u201c\u201d]/g, '"')
    .replace(/[\u2013\u2014]/g, '-')
    .replace(/\u2026/g, '...')
    .replace(/[\r\n\t]+/g, ' ')
    .replace(/[^\x20-\x7e]/g, '')
    .replace(/\s+/g, ' ')
    .trim();
  return normalized.length > maxLen ? normalized.slice(0, maxLen).trim() : normalized;
}

export function formatMetadataTxt(meta: GameMetadata): string {
  const lines: string[] = [];
  const push = (k: string, v: string | undefined, max: number) => {
    const clean = v ? sanitizeAscii(v, max) : '';
    if (clean) lines.push(`${k}=${clean}`);
  };
  push('title', meta.title, 63);
  push('year', meta.year, 7);
  push('developer', meta.developer, 39);
  push('publisher', meta.publisher, 39);
  push('genre', meta.genre, 31);
  push('players', meta.players, 11);
  push('rating', meta.rating, 7);
  push('description', meta.description, 191);
  return lines.join('\n') + '\n';
}

export function parseMetadataTxt(raw: string): GameMetadata | null {
  const cleaned = raw.replace(/^\uFEFF/, '');
  const meta: GameMetadata = {
    title: '',
    year: '',
    developer: '',
    publisher: '',
    genre: '',
    players: '',
    rating: '',
    description: ''
  };
  let any = false;
  for (const rawLine of cleaned.split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line || line.startsWith('#') || line.startsWith(';')) continue;
    const eq = line.indexOf('=');
    if (eq <= 0) continue;
    const key = line.slice(0, eq).trim();
    const val = line.slice(eq + 1).trim();
    if (!val) continue;
    switch (key) {
      case 'title': meta.title = val; any = true; break;
      case 'year': meta.year = val; any = true; break;
      case 'developer': meta.developer = val; any = true; break;
      case 'publisher': meta.publisher = val; any = true; break;
      case 'genre': meta.genre = val; any = true; break;
      case 'players': meta.players = val; any = true; break;
      case 'rating': meta.rating = val; any = true; break;
      case 'description': meta.description = val; any = true; break;
      default: break;
    }
  }
  return any ? meta : null;
}

export function escapeXml(value: string): string {
  return value
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&apos;');
}

export function formatGamelistXml(entries: GamelistEntry[]): string {
  const out: string[] = ['<?xml version="1.0" encoding="UTF-8"?>', '<gameList>'];
  for (const item of entries) {
    const m = item.metadata;
    out.push('  <game>');
    out.push(`    <path>./${escapeXml(item.romFilename)}</path>`);
    out.push(`    <name>${escapeXml(m.title)}</name>`);
    if (m.description) out.push(`    <desc>${escapeXml(m.description)}</desc>`);
    if (item.coverRelativePath) out.push(`    <image>${escapeXml(item.coverRelativePath)}</image>`);
    if (m.rating) {
      const n = Number.parseFloat(m.rating);
      if (Number.isFinite(n)) {
        const norm = n > 1 ? Math.min(1, Math.max(0, n / 10)) : Math.min(1, Math.max(0, n));
        out.push(`    <rating>${norm.toFixed(2)}</rating>`);
      }
    }
    if (m.year && /^\d{4}$/.test(m.year)) {
      out.push(`    <releasedate>${m.year}0101T000000</releasedate>`);
    }
    if (m.developer) out.push(`    <developer>${escapeXml(m.developer)}</developer>`);
    if (m.publisher) out.push(`    <publisher>${escapeXml(m.publisher)}</publisher>`);
    if (m.genre) out.push(`    <genre>${escapeXml(m.genre)}</genre>`);
    if (m.players) out.push(`    <players>${escapeXml(m.players)}</players>`);
    out.push('  </game>');
  }
  out.push('</gameList>');
  return out.join('\n') + '\n';
}

function decodeImageBuffer(buf: Buffer): { width: number; height: number; data: Uint8Array } {
  // PNG signature: 89 50 4E 47
  if (buf.length >= 8 && buf[0] === 0x89 && buf[1] === 0x50 && buf[2] === 0x4e && buf[3] === 0x47) {
    const parsed = PNG.sync.read(buf);
    return { width: parsed.width, height: parsed.height, data: parsed.data };
  }
  // JPEG signature: FF D8
  if (buf.length >= 2 && buf[0] === 0xff && buf[1] === 0xd8) {
    const decoded = jpeg.decode(buf, { useTArray: true });
    return { width: decoded.width, height: decoded.height, data: decoded.data };
  }
  throw new Error('Unsupported cover image format (expected PNG or JPEG)');
}

/**
 * Fits any PNG/JPEG cover into a crisp PSP-ready 124x84 PNG over #0a1828
 * with a 1px #1e3a55 border (matching source/src/cover.c).
 */
export function renderCoverPng(imageBuffer: Buffer, targetW = COVER_BOX_W, targetH = COVER_BOX_H): Buffer {
  const src = decodeImageBuffer(imageBuffer);
  if (src.width <= 0 || src.height <= 0) {
    throw new Error('Invalid image dimensions');
  }

  const out = new PNG({ width: targetW, height: targetH });
  // Background #0a1828
  for (let i = 0; i < targetW * targetH * 4; i += 4) {
    out.data[i] = 10;
    out.data[i + 1] = 24;
    out.data[i + 2] = 40;
    out.data[i + 3] = 255;
  }

  const innerW = targetW - 2;
  const innerH = targetH - 2;
  const scale = Math.min(innerW / src.width, innerH / src.height);
  const drawW = Math.max(1, Math.min(innerW, Math.round(src.width * scale)));
  const drawH = Math.max(1, Math.min(innerH, Math.round(src.height * scale)));
  const offX = Math.floor((targetW - drawW) / 2);
  const offY = Math.floor((targetH - drawH) / 2);

  for (let y = 0; y < drawH; y++) {
    const sy0 = (y * src.height) / drawH;
    const sy1 = Math.max(sy0 + 1, ((y + 1) * src.height) / drawH);
    for (let x = 0; x < drawW; x++) {
      const sx0 = (x * src.width) / drawW;
      const sx1 = Math.max(sx0 + 1, ((x + 1) * src.width) / drawW);

      let rSum = 0, gSum = 0, bSum = 0, aSum = 0, count = 0;
      const iy0 = Math.floor(sy0);
      const iy1 = Math.min(src.height, Math.ceil(sy1));
      const ix0 = Math.floor(sx0);
      const ix1 = Math.min(src.width, Math.ceil(sx1));
      for (let sy = iy0; sy < iy1; sy++) {
        for (let sx = ix0; sx < ix1; sx++) {
          const idx = (sy * src.width + sx) * 4;
          rSum += src.data[idx];
          gSum += src.data[idx + 1];
          bSum += src.data[idx + 2];
          aSum += src.data[idx + 3];
          count++;
        }
      }
      const r = rSum / count;
      const g = gSum / count;
      const b = bSum / count;
      const a = aSum / count / 255;
      const di = ((offY + y) * targetW + (offX + x)) * 4;
      out.data[di] = Math.round(r * a + 10 * (1 - a));
      out.data[di + 1] = Math.round(g * a + 24 * (1 - a));
      out.data[di + 2] = Math.round(b * a + 40 * (1 - a));
      out.data[di + 3] = 255;
    }
  }

  // Crisp 1px steel-blue border #1e3a55
  for (let x = 0; x < targetW; x++) {
    const top = x * 4;
    const bot = ((targetH - 1) * targetW + x) * 4;
    out.data[top] = 30; out.data[top + 1] = 58; out.data[top + 2] = 85; out.data[top + 3] = 255;
    out.data[bot] = 30; out.data[bot + 1] = 58; out.data[bot + 2] = 85; out.data[bot + 3] = 255;
  }
  for (let y = 0; y < targetH; y++) {
    const left = y * targetW * 4;
    const right = (y * targetW + (targetW - 1)) * 4;
    out.data[left] = 30; out.data[left + 1] = 58; out.data[left + 2] = 85; out.data[left + 3] = 255;
    out.data[right] = 30; out.data[right + 1] = 58; out.data[right + 2] = 85; out.data[right + 3] = 255;
  }

  const encoded = PNG.sync.write(out);
  if (encoded.length > COVER_MAX_BYTES) {
    throw new Error(`Encoded cover exceeds ${COVER_MAX_BYTES} bytes`);
  }
  return encoded;
}

export async function writeFileAtomic(targetPath: string, content: Buffer | string): Promise<void> {
  await fs.mkdir(path.dirname(targetPath), { recursive: true });
  const tmpPath = `${targetPath}.${process.pid}.${Date.now()}.tmp`;
  try {
    await fs.writeFile(tmpPath, content);
    await fs.rename(tmpPath, targetPath);
  } catch (err) {
    await fs.rm(tmpPath, { force: true }).catch(() => undefined);
    throw err;
  }
}
