import path from 'node:path';
import { resolveRomDirectory, scanRomDirectory, type ScannedRom } from './scanner.js';
import {
  formatGamelistXml,
  formatMetadataTxt,
  renderCoverPng,
  writeFileAtomic,
  type GamelistEntry,
  type GameMetadata
} from './writer.js';
import type { ProviderId, RegionCode, ScraperProvider, ScrapeResult } from './providers/base.js';

export type ItemStatus = 'pending' | 'running' | 'downloaded' | 'skipped' | 'missing' | 'error';

export interface ScrapeItemReport {
  filename: string;
  basename: string;
  cleanName?: string;
  crc32: string;
  status: ItemStatus;
  provider?: ProviderId;
  reason?: string;
  metadata?: GameMetadata;
  hasCover: boolean;
  hasMetadata: boolean;
}

export interface ScrapeSummary {
  running: boolean;
  romDir: string;
  total: number;
  done: number;
  downloaded: number;
  skipped: number;
  missing: number;
  failed: number;
  items: ScrapeItemReport[];
  xmlExported: boolean;
}

export interface RunScrapeOptions {
  romDir: string;
  providers: ScraperProvider[];
  region: RegionCode;
  overwrite: boolean;
  exportXml: boolean;
  concurrency?: number;
  fetchImpl?: typeof fetch;
  timeoutMs?: number;
  maxRetries?: number;
  retryDelayMs?: number;
  onProgress?: (summary: ScrapeSummary) => void;
}

export function resolveConcurrency(providers: ScraperProvider[], requested?: number): number {
  const allLibretro = providers.length > 0 && providers.every((p) => p.id === 'libretro');
  const raw = requested ?? (allLibretro ? 4 : 1);
  if (!Number.isFinite(raw)) return 1;
  return Math.max(1, Math.min(4, Math.floor(raw)));
}

export function createInitialSummary(romDir: string, roms: ScannedRom[]): ScrapeSummary {
  return {
    running: true,
    romDir,
    total: roms.length,
    done: 0,
    downloaded: 0,
    skipped: 0,
    missing: 0,
    failed: 0,
    xmlExported: false,
    items: roms.map((r) => ({
      filename: r.filename,
      basename: r.basename,
      cleanName: r.cleanName,
      crc32: r.crc32,
      status: 'pending',
      hasCover: r.hasCover,
      hasMetadata: r.hasMetadata
    }))
  };
}

export async function runScrapeBatch(opts: RunScrapeOptions): Promise<ScrapeSummary> {
  const { romDir } = await resolveRomDirectory(opts.romDir);
  const coversDir = path.join(romDir, 'covers');
  const roms = await scanRomDirectory(romDir);
  const summary = createInitialSummary(romDir, roms);
  const xmlByIndex: Array<GamelistEntry | undefined> = new Array(roms.length);
  const concurrency = resolveConcurrency(opts.providers, opts.concurrency);
  let nextIdx = 0;

  opts.onProgress?.(structuredClone(summary));

  const processOne = async (i: number): Promise<void> => {
    const rom = roms[i];
    const item = summary.items[i];

    if (!opts.overwrite && rom.hasCover && rom.hasMetadata) {
      item.status = 'skipped';
      item.reason = 'cover and metadata already exist';
      summary.skipped++;
      summary.done++;
      opts.onProgress?.(structuredClone(summary));
      return;
    }

    item.status = 'running';
    opts.onProgress?.(structuredClone(summary));

    let matched: ScrapeResult | null = null;
    const errors: string[] = [];
    const needsCover = opts.overwrite || !rom.hasCover;
    for (const provider of opts.providers) {
      try {
        const res = await provider.lookup(rom, {
          region: opts.region,
          fetchImpl: opts.fetchImpl,
          timeoutMs: opts.timeoutMs,
          maxRetries: opts.maxRetries,
          retryDelayMs: opts.retryDelayMs
        });
        if (res) {
          if (!matched) {
            matched = res;
          } else {
            const prev: ScrapeResult = matched;
            const m = prev.metadata;
            const r = res.metadata;
            matched = {
              provider: prev.provider,
              coverBuffer: prev.coverBuffer ?? res.coverBuffer,
              metadata: {
                title: m.title || r.title,
                year: m.year || r.year,
                developer: m.developer || r.developer,
                publisher: m.publisher || r.publisher,
                genre: m.genre || r.genre,
                players: m.players || r.players,
                rating: m.rating || r.rating,
                description: m.description || r.description
              }
            };
          }
          if (matched.coverBuffer || !needsCover) {
            break;
          }
        }
      } catch (err) {
        const msg = err instanceof Error ? err.message : String(err);
        errors.push(`${provider.id}: ${msg}`);
      }
    }

    if (!matched) {
      if (errors.length > 0) {
        item.status = 'error';
        item.reason = errors.join(' | ');
        summary.failed++;
      } else {
        item.status = 'missing';
        item.reason = 'not found in enabled sources';
        summary.missing++;
      }
      summary.done++;
      opts.onProgress?.(structuredClone(summary));
      return;
    }

    try {
      let wroteCover = rom.hasCover;
      if (matched.coverBuffer && (opts.overwrite || !rom.hasCover)) {
        const pngBuf = renderCoverPng(matched.coverBuffer);
        await writeFileAtomic(path.join(coversDir, `${rom.basename}.png`), pngBuf);
        wroteCover = true;
      }

      const txt = formatMetadataTxt(matched.metadata);
      await writeFileAtomic(path.join(coversDir, `${rom.basename}.txt`), txt);

      item.status = 'downloaded';
      item.provider = matched.provider;
      item.metadata = matched.metadata;
      item.hasCover = wroteCover;
      item.hasMetadata = true;
      summary.downloaded++;

      xmlByIndex[i] = {
        romFilename: rom.filename,
        coverRelativePath: wroteCover ? `./covers/${rom.basename}.png` : undefined,
        metadata: matched.metadata
      };
    } catch (err) {
      item.status = 'error';
      item.reason = err instanceof Error ? err.message : String(err);
      summary.failed++;
    }

    summary.done++;
    opts.onProgress?.(structuredClone(summary));
  };

  const workerCount = Math.min(concurrency, roms.length);
  await Promise.all(
    Array.from({ length: workerCount }, async () => {
      while (true) {
        const idx = nextIdx++;
        if (idx >= roms.length) return;
        await processOne(idx);
      }
    })
  );

  const xmlEntries = xmlByIndex.filter((e): e is GamelistEntry => e !== undefined);
  if (opts.exportXml && xmlEntries.length > 0) {
    await writeFileAtomic(path.join(romDir, 'gamelist.xml'), formatGamelistXml(xmlEntries));
    summary.xmlExported = true;
  }

  summary.running = false;
  opts.onProgress?.(structuredClone(summary));
  return summary;
}

export interface RunScrapeSingleOptions {
  romDir: string;
  basename: string;
  query?: string;
  providers: ScraperProvider[];
  region: RegionCode;
  fetchImpl?: typeof fetch;
  timeoutMs?: number;
  maxRetries?: number;
  retryDelayMs?: number;
}

export async function runScrapeSingle(opts: RunScrapeSingleOptions): Promise<ScrapeItemReport | null> {
  const { romDir } = await resolveRomDirectory(opts.romDir);
  const coversDir = path.join(romDir, 'covers');
  const roms = await scanRomDirectory(romDir);
  const rom = roms.find((r) => r.basename === opts.basename);
  if (!rom) return null;

  const customQuery = opts.query?.trim() ?? '';
  const lookupRom: ScannedRom = customQuery
    ? { ...rom, basename: customQuery, cleanName: customQuery }
    : rom;

  const item: ScrapeItemReport = {
    filename: rom.filename,
    basename: rom.basename,
    cleanName: rom.cleanName,
    crc32: rom.crc32,
    status: 'running',
    hasCover: rom.hasCover,
    hasMetadata: rom.hasMetadata
  };

  let matched: ScrapeResult | null = null;
  const errors: string[] = [];
  for (const provider of opts.providers) {
    try {
      const res = await provider.lookup(lookupRom, {
        region: opts.region,
        fetchImpl: opts.fetchImpl,
        timeoutMs: opts.timeoutMs,
        maxRetries: opts.maxRetries,
        retryDelayMs: opts.retryDelayMs
      });
      if (res) {
        if (!matched) {
          matched = res;
        } else {
          const prev: ScrapeResult = matched;
          const m = prev.metadata;
          const r = res.metadata;
          matched = {
            provider: prev.provider,
            coverBuffer: prev.coverBuffer ?? res.coverBuffer,
            metadata: {
              title: m.title || r.title,
              year: m.year || r.year,
              developer: m.developer || r.developer,
              publisher: m.publisher || r.publisher,
              genre: m.genre || r.genre,
              players: m.players || r.players,
              rating: m.rating || r.rating,
              description: m.description || r.description
            }
          };
        }
        if (matched.coverBuffer) break;
      }
    } catch (err) {
      errors.push(`${provider.id}: ${err instanceof Error ? err.message : String(err)}`);
    }
  }

  if (!matched) {
    item.status = errors.length > 0 ? 'error' : 'missing';
    item.reason = errors.length > 0 ? errors.join(' | ') : 'not found in enabled sources';
    return item;
  }

  if (matched.coverBuffer) {
    const pngBuf = renderCoverPng(matched.coverBuffer);
    await writeFileAtomic(path.join(coversDir, `${rom.basename}.png`), pngBuf);
    item.hasCover = true;
  }
  await writeFileAtomic(path.join(coversDir, `${rom.basename}.txt`), formatMetadataTxt(matched.metadata));
  item.hasMetadata = true;
  item.status = 'downloaded';
  item.provider = matched.provider;
  item.metadata = matched.metadata;
  return item;
}
