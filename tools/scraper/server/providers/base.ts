import type { ScannedRom } from '../scanner.js';
import type { GameMetadata } from '../writer.js';

export type ProviderId = 'screenscraper' | 'thegamesdb' | 'libretro';
export type RegionCode = 'us' | 'eu' | 'jp' | 'br';

export interface ScrapeResult {
  provider: ProviderId;
  metadata: GameMetadata;
  coverBuffer?: Buffer;
}

export interface ProviderOptions {
  region: RegionCode;
  fetchImpl?: typeof fetch;
  timeoutMs?: number;
  maxRetries?: number;
  retryDelayMs?: number;
}

export interface ScraperProvider {
  readonly id: ProviderId;
  readonly label: string;
  lookup(rom: ScannedRom, options: ProviderOptions): Promise<ScrapeResult | null>;
}

export class ProviderHttpError extends Error {
  constructor(
    public readonly provider: ProviderId,
    public readonly status: number,
    message: string
  ) {
    super(message);
    this.name = 'ProviderHttpError';
  }
}

export async function fetchWithRetry(
  provider: ProviderId,
  url: string,
  options: ProviderOptions
): Promise<Response> {
  const fetchFn = options.fetchImpl ?? fetch;
  const timeoutMs = options.timeoutMs ?? 12000;
  const maxRetries = options.maxRetries ?? 2;
  const baseDelay = options.retryDelayMs ?? 350;

  let lastErr: unknown;
  for (let attempt = 0; attempt <= maxRetries; attempt++) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeoutMs);
    try {
      const res = await fetchFn(url, { signal: controller.signal });
      if (res.status === 404) {
        return res;
      }
      if (res.status === 429 || res.status >= 500) {
        lastErr = new ProviderHttpError(provider, res.status, `HTTP ${res.status}`);
        if (attempt < maxRetries) {
          await new Promise((r) => setTimeout(r, baseDelay * Math.pow(2, attempt)));
          continue;
        }
        throw lastErr;
      }
      if (!res.ok) {
        throw new ProviderHttpError(provider, res.status, `HTTP ${res.status}`);
      }
      return res;
    } catch (err) {
      if (err instanceof ProviderHttpError && err.status !== 429 && err.status < 500) {
        throw err;
      }
      lastErr = err;
      if (attempt < maxRetries) {
        await new Promise((r) => setTimeout(r, baseDelay * Math.pow(2, attempt)));
        continue;
      }
    } finally {
      clearTimeout(timer);
    }
  }
  throw lastErr instanceof Error ? lastErr : new Error(`${provider}: network failure`);
}

export function regionPriority(region: RegionCode): string[] {
  switch (region) {
    case 'br': return ['br', 'pt', 'us', 'wor', 'eu', 'ss', 'jp'];
    case 'eu': return ['eu', 'wor', 'us', 'br', 'ss', 'jp'];
    case 'jp': return ['jp', 'wor', 'us', 'eu', 'ss'];
    default: return ['us', 'wor', 'eu', 'br', 'ss', 'jp'];
  }
}
