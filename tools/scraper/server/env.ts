import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';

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

export function summarizeCredentials(creds: ScraperCredentials): {
  screenscraper: boolean;
  screenscraperAccount: boolean;
  thegamesdb: boolean;
} {
  return {
    screenscraper: Boolean(creds.screenscraperDevId && creds.screenscraperDevPass),
    screenscraperAccount: Boolean(creds.screenscraperUser && creds.screenscraperPass),
    thegamesdb: Boolean(creds.thegamesdbApiKey)
  };
}
