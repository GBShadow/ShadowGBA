import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCredentials } from './env.js';
import type { ProviderId, RegionCode, ScraperProvider } from './providers/base.js';
import { ScreenScraperProvider } from './providers/screenscraper.js';
import { TheGamesDbProvider } from './providers/thegamesdb.js';
import { LibretroThumbnailsProvider } from './providers/libretro.js';
import { runScrapeBatch } from './runner.js';

function getArg(args: string[], flag: string): string | undefined {
  const idx = args.indexOf(flag);
  return idx >= 0 ? args[idx + 1] : undefined;
}

async function main(): Promise<void> {
  const args = process.argv.slice(2);
  const romDir = getArg(args, '--dir');
  if (!romDir) {
    console.error('Uso: node dist-server/server/cli.js --dir <pasta_roms> [--sources screenscraper,thegamesdb,libretro] [--region us|eu|jp|br] [--overwrite] [--export-xml]');
    process.exit(1);
  }

  const sourcesArg = getArg(args, '--sources') ?? 'screenscraper,thegamesdb,libretro';
  const region = ((getArg(args, '--region') ?? 'us').toLowerCase() as RegionCode);
  const overwrite = args.includes('--overwrite');
  const exportXml = args.includes('--export-xml');

  const appRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
  const creds = loadCredentials(appRoot);

  const selected = sourcesArg
    .split(',')
    .map((s) => s.trim().toLowerCase())
    .filter((s): s is ProviderId => s === 'screenscraper' || s === 'thegamesdb' || s === 'libretro');

  const providers: ScraperProvider[] = [];
  for (const id of selected) {
    if (id === 'screenscraper') providers.push(new ScreenScraperProvider(creds));
    if (id === 'thegamesdb') providers.push(new TheGamesDbProvider(creds));
    if (id === 'libretro') providers.push(new LibretroThumbnailsProvider());
  }

  if (providers.length === 0) {
    console.error('Nenhuma fonte valida selecionada (use screenscraper,thegamesdb,libretro).');
    process.exit(1);
  }

  const summary = await runScrapeBatch({
    romDir,
    providers,
    region,
    overwrite,
    exportXml,
    onProgress: (s) => {
      if (s.running && s.done > 0) {
        const last = s.items[s.done - 1];
        console.log(`[${s.done}/${s.total}] ${last.status.toUpperCase()} ${last.filename}${last.reason ? ` (${last.reason})` : ''}`);
      }
    }
  });

  console.log(
    `Resumo: total=${summary.total} baixadas=${summary.downloaded} ignoradas=${summary.skipped} ausentes=${summary.missing} falhas=${summary.failed} xml=${summary.xmlExported}`
  );
  if (summary.failed > 0 && summary.downloaded === 0) {
    process.exit(2);
  }
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
