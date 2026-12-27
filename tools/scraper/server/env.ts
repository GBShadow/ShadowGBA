import { existsSync, promises as fs, readFileSync } from 'node:fs';
import path from 'node:path';
import type { ProviderId } from './providers/base.js';

export interface ScraperCredentials {
  screenscraperDevId: string;
  screenscraperDevPass: string;
  screenscraperUser: string;
  screenscraperPass: string;
  thegamesdbApiKey: string;
}

function parseEnvFile(filePath: string): Record<string, string> {
  if (!existsSync(filePath)) return {};
  const map: Record<string, string> = {};
  const content = readFileSync(filePath, 'utf8');
  for (const raw of content.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    const eq = line.indexOf('=');
    if (eq <= 0) continue;
    const key = line.slice(0, eq).trim();
    let val = line.slice(eq + 1).trim();
    if ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith("'") && val.endsWith("'"))) {
      val = val.slice(1, -1);
    }
    map[key] = val;
  }
  return map;
}

export function loadCredentials(baseDir = process.cwd()): ScraperCredentials {
  const fileVars = parseEnvFile(path.join(baseDir, '.env.local'));
  const pick = (k: string) => (process.env[k] ?? fileVars[k] ?? '').trim();
  return {
    screenscraperDevId: pick('SCREENSCRAPER_DEV_ID'),
    screenscraperDevPass: pick('SCREENSCRAPER_DEV_PASS'),
    screenscraperUser: pick('SCREENSCRAPER_USER'),
    screenscraperPass: pick('SCREENSCRAPER_PASS'),
    thegamesdbApiKey: pick('THEGAMESDB_API_KEY')
  };
}

function encodeEnvValue(val: string): string {
  const clean = val.replace(/[\r\n]/g, '').trim();
  if (/[\s#"']/g.test(clean)) {
    return `"${clean.replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
  }
  return clean;
}

/**
 * Persists credentials atomically to <baseDir>/.env.local (mode 0600 on POSIX),
 * keeping unrelated keys intact. Never logs or returns secret values.
 */
export async function saveCredentialsToFile(
  baseDir: string,
  updates: Partial<ScraperCredentials>
): Promise<ScraperCredentials> {
  const envPath = path.join(baseDir, '.env.local');
  const existing = parseEnvFile(envPath);
  const current = loadCredentials(baseDir);

  const next: ScraperCredentials = {
    screenscraperDevId: updates.screenscraperDevId !== undefined ? updates.screenscraperDevId.trim() : current.screenscraperDevId,
    screenscraperDevPass: updates.screenscraperDevPass !== undefined ? updates.screenscraperDevPass.trim() : current.screenscraperDevPass,
    screenscraperUser: updates.screenscraperUser !== undefined ? updates.screenscraperUser.trim() : current.screenscraperUser,
    screenscraperPass: updates.screenscraperPass !== undefined ? updates.screenscraperPass.trim() : current.screenscraperPass,
    thegamesdbApiKey: updates.thegamesdbApiKey !== undefined ? updates.thegamesdbApiKey.trim() : current.thegamesdbApiKey
  };

  existing.SCREENSCRAPER_DEV_ID = next.screenscraperDevId;
  existing.SCREENSCRAPER_DEV_PASS = next.screenscraperDevPass;
  existing.SCREENSCRAPER_USER = next.screenscraperUser;
  existing.SCREENSCRAPER_PASS = next.screenscraperPass;
  existing.THEGAMESDB_API_KEY = next.thegamesdbApiKey;

  const lines = [
    '# Gerado pelo login do ShadowGBA Scraper. Nunca commite este arquivo.',
    ...Object.entries(existing).map(([k, v]) => `${k}=${encodeEnvValue(v)}`)
  ];
  await fs.mkdir(baseDir, { recursive: true });
  const tmpPath = `${envPath}.${process.pid}.${Date.now()}.tmp`;
  await fs.writeFile(tmpPath, lines.join('\n') + '\n', { encoding: 'utf8', mode: 0o600 });
  await fs.rename(tmpPath, envPath);
  return next;
}

export async function clearProviderCredentials(
  baseDir: string,
  provider: Exclude<ProviderId, 'libretro'>
): Promise<ScraperCredentials> {
  if (provider === 'screenscraper') {
    return saveCredentialsToFile(baseDir, {
      screenscraperDevId: '',
      screenscraperDevPass: '',
      screenscraperUser: '',
      screenscraperPass: ''
    });
  }
  return saveCredentialsToFile(baseDir, { thegamesdbApiKey: '' });
}

export function summarizeCredentials(creds: ScraperCredentials): {
  screenscraper: boolean;
  screenscraperAccount: boolean;
  screenscraperUsername: string;
  thegamesdb: boolean;
} {
  return {
    screenscraper: Boolean(creds.screenscraperDevId && creds.screenscraperDevPass),
    screenscraperAccount: Boolean(creds.screenscraperUser && creds.screenscraperPass),
    screenscraperUsername: creds.screenscraperUser || '',
    thegamesdb: Boolean(creds.thegamesdbApiKey)
  };
}
