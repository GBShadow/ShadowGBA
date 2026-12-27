import type { ScraperCredentials } from '../env.js';
import type { ScannedRom } from '../scanner.js';
import {
  fetchWithRetry,
  regionPriority,
  type ProviderOptions,
  type ScraperProvider,
  type ScrapeResult
} from './base.js';

interface LocalizedText {
  region?: string;
  langue?: string;
  text?: string;
}

interface ScreenScraperMedia {
  type?: string;
  region?: string;
  url?: string;
}

interface ScreenScraperPayload {
  response?: {
    jeu?: {
      noms?: LocalizedText[];
      synopsis?: LocalizedText[];
      genres?: Array<{ noms?: LocalizedText[] }>;
      dates?: LocalizedText[];
      developpeur?: { text?: string };
      editeur?: { text?: string };
      joueurs?: { text?: string };
      note?: { text?: string };
      medias?: ScreenScraperMedia[];
    };
  };
}

function pickLocalized(items: LocalizedText[] | undefined, prefs: string[], field: 'region' | 'langue'): string {
  if (!items || items.length === 0) return '';
  for (const p of prefs) {
    const hit = items.find((item) => (item[field] ?? '').toLowerCase() === p && item.text);
    if (hit?.text) return hit.text;
  }
  return items.find((item) => item.text)?.text ?? '';
}

function pickBox2dUrl(medias: ScreenScraperMedia[] | undefined, prefs: string[]): string | null {
  if (!medias || medias.length === 0) return null;
  const preferredTypes = ['box-2D', 'box-2D-front', 'box-3D', 'ss'];
  for (const type of preferredTypes) {
    for (const p of prefs) {
      const hit = medias.find(
        (m) => m.type === type && (m.region ?? '').toLowerCase() === p && m.url
      );
      if (hit?.url) return hit.url;
    }
    const anyHit = medias.find((m) => m.type === type && m.url);
    if (anyHit?.url) return anyHit.url;
  }
  return null;
}

export class ScreenScraperProvider implements ScraperProvider {
  readonly id = 'screenscraper' as const;
  readonly label = 'ScreenScraper';

  constructor(private readonly creds: ScraperCredentials) {}

  async lookup(rom: ScannedRom, options: ProviderOptions): Promise<ScrapeResult | null> {
    if (!this.creds.screenscraperDevId || !this.creds.screenscraperDevPass) {
      throw new Error('ScreenScraper requer SCREENSCRAPER_DEV_ID e SCREENSCRAPER_DEV_PASS em .env.local');
    }

    const params = new URLSearchParams({
      devid: this.creds.screenscraperDevId,
      devpassword: this.creds.screenscraperDevPass,
      softname: 'ShadowGBA',
      output: 'json',
      systemeid: '12', // Game Boy Advance
      crc: rom.crc32,
      romnom: rom.filename,
      romtaille: String(rom.size)
    });
    if (this.creds.screenscraperUser && this.creds.screenscraperPass) {
      params.set('ssid', this.creds.screenscraperUser);
      params.set('sspassword', this.creds.screenscraperPass);
    }

    const url = `https://www.screenscraper.fr/api2/jeuInfos.php?${params.toString()}`;
    const res = await fetchWithRetry(this.id, url, options);
    if (res.status === 404) return null;

    const payload = (await res.json()) as ScreenScraperPayload;
    const jeu = payload?.response?.jeu;
    if (!jeu) return null;

    const rPrefs = regionPriority(options.region);
    const lPrefs = options.region === 'br' ? ['pt', 'en', 'es'] : options.region === 'jp' ? ['jp', 'en'] : ['en', 'pt', 'es'];

    const title = pickLocalized(jeu.noms, rPrefs, 'region') || rom.cleanName;
    const rawDate = pickLocalized(jeu.dates, rPrefs, 'region');
    const yearMatch = rawDate.match(/\d{4}/);
    const genre = jeu.genres?.[0] ? pickLocalized(jeu.genres[0].noms, lPrefs, 'langue') : '';
    const noteRaw = Number.parseFloat(jeu.note?.text ?? '');
    const rating = Number.isFinite(noteRaw) ? (noteRaw / 2).toFixed(1) : '';
    const description = pickLocalized(jeu.synopsis, lPrefs, 'langue');

    let coverBuffer: Buffer | undefined;
    const mediaUrl = pickBox2dUrl(jeu.medias, rPrefs);
    if (mediaUrl) {
      const imgRes = await fetchWithRetry(this.id, mediaUrl, options);
      if (imgRes.ok) {
        coverBuffer = Buffer.from(await imgRes.arrayBuffer());
      }
    }

    return {
      provider: this.id,
      metadata: {
        title,
        year: yearMatch ? yearMatch[0] : '',
        developer: jeu.developpeur?.text ?? '',
        publisher: jeu.editeur?.text ?? '',
        genre,
        players: jeu.joueurs?.text ?? '',
        rating,
        description
      },
      coverBuffer
    };
  }
}
