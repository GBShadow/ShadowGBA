import type { ScraperCredentials } from '../env.js';
import type { ScannedRom } from '../scanner.js';
import {
  fetchWithRetry,
  type ProviderOptions,
  type ScraperProvider,
  type ScrapeResult
} from './base.js';

interface TgdbGame {
  id: number;
  game_title?: string;
  release_date?: string;
  players?: number;
  overview?: string;
  rating?: string;
  developers?: number[];
  publishers?: number[];
  genres?: number[];
}

interface TgdbBoxart {
  filename: string;
  type: string;
  side?: string;
}

interface TgdbResponse {
  data?: {
    games?: TgdbGame[];
  };
  include?: {
    boxart?: {
      base_url?: { thumb?: string; small?: string; original?: string };
      data?: Record<string, TgdbBoxart[]>;
    };
    genres?: { data?: Record<string, { name?: string }> };
    developers?: { data?: Record<string, { name?: string }> };
    publishers?: { data?: Record<string, { name?: string }> };
  };
}

export class TheGamesDbProvider implements ScraperProvider {
  readonly id = 'thegamesdb' as const;
  readonly label = 'TheGamesDB';

  constructor(private readonly creds: ScraperCredentials) {}

  async lookup(rom: ScannedRom, options: ProviderOptions): Promise<ScrapeResult | null> {
    if (!this.creds.thegamesdbApiKey) {
      throw new Error('TheGamesDB requer THEGAMESDB_API_KEY em .env.local');
    }

    const params = new URLSearchParams({
      apikey: this.creds.thegamesdbApiKey,
      name: rom.cleanName || rom.basename,
      'filter[platform]': '12', // Nintendo Game Boy Advance
      fields: 'players,rating,overview,genres,developers,publishers',
      include: 'boxart,genres,developers,publishers'
    });

    const url = `https://api.thegamesdb.net/v1/Games/ByGameName?${params.toString()}`;
    const res = await fetchWithRetry(this.id, url, options);
    if (res.status === 404) return null;

    const payload = (await res.json()) as TgdbResponse;
    const games = payload?.data?.games ?? [];
    if (games.length === 0) return null;

    const targetLower = (rom.cleanName || rom.basename).toLowerCase();
    const game =
      games.find((g) => (g.game_title ?? '').toLowerCase() === targetLower) ?? games[0];

    const idKey = String(game.id);
    const devId = game.developers?.[0] !== undefined ? String(game.developers[0]) : '';
    const pubId = game.publishers?.[0] !== undefined ? String(game.publishers[0]) : '';
    const genreId = game.genres?.[0] !== undefined ? String(game.genres[0]) : '';

    const developer = devId ? payload.include?.developers?.data?.[devId]?.name ?? '' : '';
    const publisher = pubId ? payload.include?.publishers?.data?.[pubId]?.name ?? '' : '';
    const genre = genreId ? payload.include?.genres?.data?.[genreId]?.name ?? '' : '';
    const yearMatch = (game.release_date ?? '').match(/\d{4}/);

    let coverBuffer: Buffer | undefined;
    const boxartBase =
      payload.include?.boxart?.base_url?.small ??
      payload.include?.boxart?.base_url?.thumb ??
      payload.include?.boxart?.base_url?.original ??
      '';
    const artList = payload.include?.boxart?.data?.[idKey] ?? [];
    const front =
      artList.find((a) => a.type === 'boxart' && a.side === 'front') ??
      artList.find((a) => a.type === 'boxart') ??
      artList[0];

    if (boxartBase && front?.filename) {
      const imgRes = await fetchWithRetry(this.id, `${boxartBase}${front.filename}`, options);
      if (imgRes.ok) {
        coverBuffer = Buffer.from(await imgRes.arrayBuffer());
      }
    }

    return {
      provider: this.id,
      metadata: {
        title: game.game_title ?? rom.cleanName,
        year: yearMatch ? yearMatch[0] : '',
        developer,
        publisher,
        genre,
        players: game.players ? String(game.players) : '',
        rating: game.rating ?? '',
        description: game.overview ?? ''
      },
      coverBuffer
    };
  }
}
