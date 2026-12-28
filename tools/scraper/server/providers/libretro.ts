import type { ScannedRom } from '../scanner.js';
import {
  fetchWithRetry,
  type ProviderOptions,
  type RegionCode,
  type ScraperProvider,
  type ScrapeResult
} from './base.js';

const LIBRETRO_GBA_BASE =
  'https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance/master';
const LIBRETRO_FOLDERS = ['Named_Boxarts', 'Named_Titles', 'Named_Snaps'] as const;

/** Libretro replaces reserved filename characters with underscores. */
export function sanitizeLibretroName(basename: string): string {
  return basename.replace(/[&*/:`<>?\\|"]/g, '_').trim();
}

function candidateNames(rom: ScannedRom, region: RegionCode): string[] {
  const seen = new Set<string>();
  const add = (name: string) => {
    const clean = sanitizeLibretroName(name);
    if (clean && !seen.has(clean)) seen.add(clean);
  };

  add(rom.basename);
  const base = rom.cleanName || rom.basename;
  const order =
    region === 'jp'
      ? ['(Japan)', '(USA, Europe)', '(USA)', '(Europe)']
      : region === 'eu'
        ? ['(Europe)', '(USA, Europe)', '(USA)', '(Japan)']
        : ['(USA, Europe)', '(USA)', '(Europe)', '(Japan)'];

  for (const tag of order) {
    add(`${base} ${tag}`);
  }
  return Array.from(seen);
}

export class LibretroThumbnailsProvider implements ScraperProvider {
  readonly id = 'libretro' as const;
  readonly label = 'Libretro Thumbnails';

  async lookup(rom: ScannedRom, options: ProviderOptions): Promise<ScrapeResult | null> {
    const candidates = candidateNames(rom, options.region);
    for (const folder of LIBRETRO_FOLDERS) {
      for (const name of candidates) {
        const url = `${LIBRETRO_GBA_BASE}/${folder}/${encodeURIComponent(name)}.png`;
        const res = await fetchWithRetry(this.id, url, options);
        if (res.status === 404) continue;

        const coverBuffer = Buffer.from(await res.arrayBuffer());
        if (coverBuffer.length === 0) continue;

        return {
          provider: this.id,
          metadata: {
            title: rom.cleanName || rom.basename,
            year: '',
            developer: '',
            genre: '',
            players: '',
            rating: '',
            description: ''
          },
          coverBuffer
        };
      }
    }
    return null;
  }
}
