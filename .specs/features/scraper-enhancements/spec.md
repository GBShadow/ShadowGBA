# ShadowGBA Scraper Enhancements Specification

## Problem Statement

O `ShadowGBA-Scraper` (`tools/scraper/`) hoje apresenta três lacunas práticas: (1) o provedor `LibretroThumbnailsProvider` consulta apenas `Named_Boxarts/`, retornando vazio para jogos que possuem arte em `Named_Titles/` ou `Named_Snaps/`; (2) o usuário precisa digitar o caminho da pasta toda vez, não consegue refazer o scrape de um único jogo, não consegue enviar uma capa manual para romhacks/traduções e não enxerga metadados já salvos em `covers/<rom>.txt` ao escanear; (3) o painel lateral não mostra como a capa `124×84` e as 3 linhas × 38 colunas de sinopse realmente aparecem na tela `480×272` do PSP.

## Goals

- [ ] Adicionar fallback em `LibretroThumbnailsProvider` (`Named_Boxarts` → `Named_Titles` → `Named_Snaps`) preservando `Named_Boxarts` como prioridade máxima.
- [ ] Expor `GET /api/metadata` (lendo `covers/<rom>.txt` ao escanear), `POST /api/scrape-one` (re-scrape individual) e `POST /api/cover/upload` (upload manual seguro redimensionado para `124×84` PNG).
- [ ] Adicionar histórico recente de pastas (`localStorage`, máx. `8`), botão `REFAZER SCRAPE` por jogo, upload manual `ENVIAR CAPA` e carregamento automático de metadados existentes no scan.
- [ ] Exibir preview fiel ao PSP (`480×272`) usando a mesma lógica de quebra `38×3` de `source/src/metadata.c`.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Browser nativo de diretórios via Electron/dialog OS | Mantém o app zero-dependência nativa em Windows/Linux/macOS (apenas Node 18+). |
| Edição de texto livre dos metadados dentro da UI | Foco pedido é re-scrape individual, upload manual de capa, histórico e preview fiel. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Ordem de fallback Libretro | `Named_Boxarts` → `Named_Titles` → `Named_Snaps` | Boxart oficial sempre vence; title/snap só entram quando não há boxart. | y |
| Histórico de pastas | `localStorage` no browser (`shadowgba.recentDirs`, máx `8`) | Zero arquivos extras na pasta do pacote e instantâneo em qualquer OS. | y |
| Limite de upload manual | `<= 4 MB` base64 (PNG ou JPEG), redimensionado via `renderCoverPng()` | Protege o servidor local e garante compatibilidade `124×84` PNG no PSP. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `isSafeBasename()` bloqueia path traversal em `/api/metadata`, `/api/scrape-one` e `/api/cover/upload`; upload limita payload a `6 MB` JSON (~`4 MB` binário) e aceita apenas imagens válidas decodificadas por `renderCoverPng()`; `localStorage` mantém no máximo `8` caminhos únicos.
- **Failure / partial-failure states:** IF Libretro retornar `404` nas três pastas THEN retornar `null`; IF upload receber imagem corrompida/não suportada THEN retornar HTTP `400` sem tocar na capa existente; IF `/api/scrape-one` for chamado durante um lote em andamento THEN retornar HTTP `409`.
- **State-transition integrity:** `runScrapeSingle()` atualiza somente o item alvo (e preserva o restante da lista na UI); escrita de capa e `.txt` usa `writeFileAtomic()`.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`, `data lifecycle`): servidor escuta apenas em `127.0.0.1` e não altera credenciais existentes.

## User Stories

### P1: Fallback `Named_Titles` e `Named_Snaps` no Libretro ⭐ MVP

**User Story**: As a user scraping GBA ROMs, I want Libretro Thumbnails to fall back to title screen or gameplay snapshots when no box art exists so that fewer games stay without an image.

**Why P1**: Aumenta cobertura imediata sem exigir login nem chaves de API.

**Acceptance Criteria**:

1. WHEN `LibretroThumbnailsProvider.lookup()` searches a ROM THEN the provider SHALL probe `Named_Boxarts` across all region candidates first, then `Named_Titles`, then `Named_Snaps` only when prior folders return `404`. <!-- event-driven -->
2. WHEN an image is matched in `Named_Boxarts`, `Named_Titles`, or `Named_Snaps` THEN the provider SHALL return its non-empty `coverBuffer` and stop probing further folders. <!-- event-driven -->

### P1: Histórico, Metadados Existentes, Re-Scrape Individual e Upload Manual de Capa ⭐ MVP

**User Story**: As a user managing my collection, I want recent folder history, automatic loading of saved `.txt` metadata, per-game re-scrape, and manual cover upload so that I can fix missing covers (like romhacks) without re-running the entire batch.

**Why P1**: Fluxo essencial para manter coleções grandes e traduções/romhacks.

**Acceptance Criteria**:

1. The server SHALL expose `GET /api/metadata?romDir=<dir>&basename=<name>` returning parsed fields from `covers/<basename>.txt` (or `404` if absent) and rejecting unsafe basenames with HTTP `400`. <!-- ubiquitous -->
2. The server SHALL expose `POST /api/scrape-one` running `runScrapeSingle()` for a single ROM with `overwrite: true`, rejecting concurrent scrapes with HTTP `409` and missing ROMs with HTTP `404`. <!-- event-driven -->
3. The server SHALL expose `POST /api/cover/upload` accepting `{ romDir, basename, dataBase64 }`, rejecting payloads over `4 MB` decoded or invalid images with HTTP `400`, resizing to `124×84` PNG via `renderCoverPng()`, and saving atomically to `covers/<basename>.png`. <!-- event-driven -->
4. WHEN the user scans a directory in the UI THEN `ScraperStore` SHALL store the resolved path in `localStorage` (deduplicated, max `8`) and load existing metadata for the selected ROM via `GET /api/metadata`. <!-- event-driven -->
5. WHEN the user clicks `REFAZER SCRAPE` or selects a file via `ENVIAR CAPA` on a ROM THEN the UI SHALL update that item's status/cover/metadata immediately and bust the cover cache. <!-- event-driven -->

### P2: Preview Fiel ao PSP (`480×272`)

**User Story**: As a user inspecting scraped results, I want a faithful `480×272` Pixel GBA preview showing how the `124×84` cover and wrapped `38×3` synopsis will appear on the PSP screen before copying files to the SD card.

**Why P2**: Elimina surpresas de truncamento/quebra de linha no hardware real.

**Acceptance Criteria**:

1. The helper `tools/scraper/src/lib/metadataWrap.ts` SHALL replicate `metadata_wrap_lines()` (`max_cols = 38`, `max_lines = 3`, ellipsis `...` on the last line when truncated, matching `source/src/metadata.c`) and `truncateLabel()` (`title = 34` cols, header lines `38` cols, matching `source/src/gui.c`). <!-- ubiquitous -->
2. The component `tools/scraper/src/lib/PspPreview.svelte` SHALL render a scaled `480×272` Pixel GBA Game Library mockup displaying the `124×84` cover (or `NO COVER PLACEHOLDER`), truncated title, `year - developer`, `Genre`, `Players / Score`, and up to 3 wrapped description lines. <!-- ubiquitous -->

## Edge Cases

- IF `POST /api/cover/upload` receives `basename` containing `..`, `/` or `\` THEN the server SHALL reject it with HTTP `400`.
- IF `GET /api/metadata` reads a `.txt` with CRLF and UTF-8 BOM THEN `parseMetadataTxt()` SHALL strip BOM/CRLF and ignore comment/empty lines.
- IF a description fits exactly in `38` chars per line for `3` lines THEN `wrapMetadataLines()` SHALL NOT append `...`.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| SCE-01 | P1: Fallback Libretro | Phase 1 | Verified |
| SCE-02 | P1: Fallback Libretro | Phase 1 | Verified |
| SCE-03 | P1: Histórico / APIs individuais | Phase 2 | Verified |
| SCE-04 | P1: Histórico / APIs individuais | Phase 2 | Verified |
| SCE-05 | P1: Histórico / APIs individuais | Phase 2 | Verified |
| SCE-06 | P1: Histórico / APIs individuais | Phase 3 | Verified |
| SCE-07 | P1: Histórico / APIs individuais | Phase 3 | Verified |
| SCE-08 | P2: Preview fiel ao PSP | Phase 3 | Verified |
| SCE-09 | P2: Preview fiel ao PSP | Phase 3 | Verified |

**Coverage:** 9 total, 9 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Libretro provider (`tools/scraper/server/providers/libretro.ts`) | SCE-01, SCE-02 |
| `GET /api/metadata` (`tools/scraper/server/index.ts`) | SCE-03 |
| `POST /api/scrape-one` (`tools/scraper/server/index.ts`, `runner.ts`) | SCE-04 |
| `POST /api/cover/upload` (`tools/scraper/server/index.ts`) | SCE-05 |
| Recent dirs & controls (`tools/scraper/src/lib/scraperState.svelte.ts`, `App.svelte`) | SCE-06, SCE-07 |
| Wrap helper & PSP preview (`tools/scraper/src/lib/metadataWrap.ts`, `PspPreview.svelte`) | SCE-08, SCE-09 |

## Success Criteria

- [ ] `npm --prefix tools/scraper test` passa cobrindo fallback Libretro, `/api/metadata`, `/api/scrape-one`, `/api/cover/upload` e `metadataWrap`.
- [ ] `npm --prefix tools/scraper run build` compila Svelte 5 + Node.js sem erros nem warnings.
