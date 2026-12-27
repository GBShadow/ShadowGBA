# ShadowGBA Companion ROM Scraper & Metadata Display Validation

**Result**: PASS
**Feature**: `rom-scraper-and-metadata`
**Diff Range**: `02b8ef4..HEAD`

## Acceptance Criteria Evidence

| Req ID | Evidence (`file:line`) | Status |
| --- | --- | --- |
| SCR-01 | `tools/scraper/server/scanner.ts:132-186` escaneia `.gba/.zip/.bin/.agb/.gbz`, ignora `covers/`, calcula `CRC32` streaming e `CRC32` interno de `.zip` (`readZipInnerRomInfo`). | PASS |
| SCR-02 | `tools/scraper/server/providers/base.ts:19-24`, `screenscraper.ts`, `thegamesdb.ts` implementam `ScraperProvider` para **ScreenScraper** e **TheGamesDB**. | PASS |
| SCR-03 | `tools/scraper/server/writer.ts:116-196` converte PNG/JPEG para PNG `124×84` (`<= 2 MB`), sanitiza ASCII e grava `covers/<base>.png` e `.txt` atomicamente (`writeFileAtomic`). | PASS |
| SCR-04 | `tools/scraper/server/runner.ts:76-83` pula ROMs já com capa e metadado quando `overwrite == false`. | PASS |
| SCR-05 | `tools/scraper/server/providers/base.ts:36-74` implementa timeout, backoff exponencial em `429`/`5xx`, retorno direto em `404` e fallback em `runner.ts:89-105`. | PASS |
| SCR-06 | `tools/scraper/src/app.css:1-14` e `src/App.svelte` aplicam a paleta **Pixel GBA** (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#c9bf9e`, `#f5a623`, `#7bc96f`, `#e05545`) e ícones SVG inline. | PASS |
| SCR-07 | `tools/scraper/src/App.svelte:41-106` permite selecionar pasta, fontes, região, `overwrite`, `exportXml`, progresso em tempo real e preview da capa + metadados. | PASS |
| SCR-08 | `tools/scraper/server/index.ts:266` faz bind exclusivamente em `127.0.0.1` e `index.ts:207-220` bloqueia `path traversal` em `/api/cover`. | PASS |
| SCR-09 | `source/src/metadata.c:250-302` segue a mesma precedência de `source/src/cover.c` (`dir_covers`, `<current_dir>/covers`, `<main_path>covers`). | PASS |
| SCR-10 | `source/src/gui.c:955-1019` exibe `title`, `year - developer`, `Genre`, `Players / Score` e 3 linhas de `description` entre `y=134..212` (`FONTWIDTH=6`, `232 + 38*6 = 460 < 480`). | PASS |
| SCR-11 | `source/src/gui.c:1009-1018` mantém o fallback estático original quando `meta == NULL`. | PASS |
| SCR-12 | `source/src/metadata.c:304-319` cacheia o último `rom_name` e `metadata.c:83-170` lida com BOM UTF-8, CRLF, chaves desconhecidas e truncamento `<= 4096 B`. | PASS |
| SCR-13 | `tools/scraper/server/writer.ts:61-91` e `runner.ts:151-154` exportam `gamelist.xml` com escape XML quando `exportXml == true`. | PASS |

## Gate Results

- **Suite Node/TS (`npm --prefix tools/scraper test`):** `5/5 PASS` (`519 ms`) — cobre scanner/ZIP CRC32, writer `124×84`/ASCII/XML, retry `429`/`404`, fallback ScreenScraper → TheGamesDB/skip incremental e API HTTP `127.0.0.1` + anti-path-traversal.
- **Build Svelte 5 + Vite (`npm --prefix tools/scraper run build`):** `PASS` (`1.63s`, **zero warnings**, `dist/assets/index-BclodG8z.js` `60.05 kB`).
- **Teste unitário C host (`gcc -Wall -Wextra -Werror -DMETADATA_HOST_TEST`):** `ALL METADATA HOST TESTS PASSED` (`META_TEST_EXIT=0`).
- **Build Docker PSP (`scripts/build-psp.ps1`):** `BUILD_EXIT=0` (`metadata.o` compilado e empacotado em `source/EBOOT.PBP`, `5,805,774` bytes).
- **Smoke test ao vivo no PPSSPP v2.0.2:** `ppsspp_metadata_panel.png` renderizou capa `124×84` + `.txt` gerados pelo próprio `writer.js` do scraper com zero sobreposição vertical (`Pokemon Emerald`, `2004 - Game Freak`, `Genre: RPG`, `Players: 1-4  Score: 9.0`, sinopse).

## Packaging & Notes

- `.github/workflows/build-psp.yml` atualizado com o job `build-scraper` empacotando **`ShadowGBA-Scraper/`** (bundle pronto com `dist/`, `dist-server/server/`, `node_modules` de runtime puro JS `{pngjs,jpeg-js}`, `.env.example`, `start-scraper.bat`, `start-scraper.sh`, `README.md`) dentro do mesmo **`ShadowGBA-PSP.zip`** da pasta **`ShadowGBA/`** (`EBOOT.PBP`).
- Requisições reais para **ScreenScraper** / **TheGamesDB** exigem credenciais do usuário em `.env.local` (nunca commitadas).
- Aviso menor no PSP (`source/src/metadata.c:41`): `-Wformat-truncation` inofensivo (igual a `cover.c`, protegido por `snprintf`).
