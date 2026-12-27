# ShadowGBA Companion ROM Scraper & Metadata Display Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/rom-scraper-and-metadata/design.md`
**Status**: Done

---

## Test Coverage Matrix

> Generated from codebase (`source/src/cover.c`, `source/src/gui.c`, `source/Makefile`, `scripts/build-psp.ps1`) and approved user stack (`Svelte 5 + Vite + Node.js/TypeScript`, `ScreenScraper + TheGamesDB`).

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Scraper Core & Providers (`tools/scraper/server/*.ts`) | unit | Scan de extensões, CRC32 interno de `.zip`, normalização No-Intro, skip incremental, gravação atômica, mock HTTP `404`/`429`/timeout, `gamelist.xml` | `tools/scraper/tests/*.test.ts` | `npm test` (em `tools/scraper`) |
| Companion Svelte UI & Local API (`tools/scraper/server/index.ts`, `src/*`) | integration | Endpoints `/api/scan`, `/api/scrape`, `/api/status`, `/api/cover` em `127.0.0.1` + `npm run build` Vite/Svelte + inspeção visual Pixel GBA | `tools/scraper/tests/server.test.ts` | `npm test && npm run build` |
| PSP Metadata Parser (`source/src/metadata.{h,c}`) | unit | Parse `chave=valor`, CRLF/BOM, truncamento, sanitização ASCII, word-wrap 3 linhas e limites | `source/src/metadata.*` | `gcc -Wall -Wextra -Werror` |
| Game Library UI (`source/src/gui.c`, `source/Makefile`) | none | Build gate Docker + screenshot PPSSPP (`480×272`) com e sem `.txt` | `source/src/gui.c` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após tasks Node/TS/Svelte | `npm --prefix tools/scraper test` |
| Unit | Após `metadata.{h,c}` | `gcc -Wall -Wextra -Werror` |
| Full | Ao final da feature | `npm --prefix tools/scraper test && npm --prefix tools/scraper run build` + teste C host + `scripts/build-psp.ps1` + PPSSPP + `validate_state.py rom-scraper-and-metadata` |

---

## Execution Plan

### Phase 1: Companion Scraper Core

```
T1 → T2 → T3
```

### Phase 2: Companion Pixel GBA UI

```
T3 → T4 → T5
```

### Phase 3: Emulator Metadata Integration

```
T5 → T6 → T7 → T8
```

---

## Task Breakdown

### T1: Criar scanner de ROMs e writer atômico (`covers/*.png`, `*.txt`, `gamelist.xml`)

**What**: Inicializar projeto `tools/scraper/` (`package.json`, `tsconfig.json`, `vite.config.ts`) e implementar `server/scanner.ts` (extensões GBA, limpeza No-Intro, `CRC32` streaming incluindo `.gba` dentro de `.zip`) e `server/writer.ts` (resize PNG puro JS `124×84` via `pngjs`, escrita atômica, sanitização ASCII e `gamelist.xml` opcional) com testes unitários.
**Where**: `tools/scraper/server/scanner.ts`
**Depends on**: None
**Reuses**: contrato de `source/src/cover.c:13-14` (`<= 2 MB`, `<= 2048 px`, `124×84`)
**Requirement**: SCR-01, SCR-03, SCR-04, SCR-13

**Done when**:
- [x] `npm --prefix tools/scraper test` passa cobrindo scan, `.zip` CRC32, skip incremental, escrita atômica e escape XML

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona scanner de ROMs e writer atomico em TypeScript`

---

### T2: Criar `ScraperProvider`, ScreenScraper e TheGamesDB

**What**: Implementar a abstração `server/providers/base.ts` e os adaptadores `screenscraper.ts` e `thegamesdb.ts` com timeout, backoff em `429`/`5xx`, leitura segura de credenciais via env/`.env.local` e fallback encadeado.
**Where**: `tools/scraper/server/providers/base.ts`
**Depends on**: T1
**Reuses**: contrato `ScraperProvider` de `design.md`
**Requirement**: SCR-02, SCR-05

**Done when**:
- [x] Testes com mocks `fetch` validam match, `404`, backoff `429`/`5xx`, timeout e fallback entre ScreenScraper e TheGamesDB

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona adaptadores ScreenScraper e TheGamesDB`

---

### T3: Adicionar orquestrador de lote e CLI Node (`server/runner.ts`, `server/cli.ts`)

**What**: Implementar execução incremental do lote e CLI (`--dir`, `--sources`, `--region`, `--overwrite`, `--export-xml`) com resumo final (`encontradas`, `baixadas`, `ignoradas`, `falhas`).
**Where**: `tools/scraper/server/runner.ts`
**Depends on**: T2
**Reuses**: `scanner.ts`, `providers/`, `writer.ts`
**Requirement**: SCR-01, SCR-03, SCR-04, SCR-05, SCR-13

**Done when**:
- [x] Execução em pasta temporária com mocks conclui lote incremental com resumo preciso

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona orquestrador de lote e modo CLI Node`

---

### T4: Criar servidor HTTP local em `127.0.0.1` (`tools/scraper/server/index.ts`)

**What**: Expor API local segura (`127.0.0.1` apenas, proteção contra `path traversal`) para `/api/config`, `/api/scan`, `/api/scrape`, `/api/status`, `/api/cover` e servir `dist/` em Windows, Linux e macOS.
**Where**: `tools/scraper/server/index.ts`
**Depends on**: T3
**Reuses**: `runner.ts`
**Requirement**: SCR-06, SCR-07, SCR-08

**Done when**:
- [x] Testes de integração validam bind em `127.0.0.1`, rejeição de `path traversal`, scan e scrape simulado

**Tests**: integration
**Gate**: quick
**Commit**: `feat(scraper): adiciona servidor HTTP local em 127.0.0.1`

---

### T5: Criar UI web Svelte 5 no tema Pixel GBA (`tools/scraper/src/`)

**What**: Implementar interface em **Svelte 5** (runes) fiel aos tokens de `docs/DESIGN.md` (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) com seleção de pasta, toggles **ScreenScraper** / **TheGamesDB**, região, `overwrite`, `export gamelist.xml`, progresso em tempo real e preview de capa + metadados.
**Where**: `tools/scraper/src/App.svelte`
**Depends on**: T4
**Reuses**: tokens de `docs/DESIGN.md`
**Requirement**: SCR-06, SCR-07

**Done when**:
- [x] `npm --prefix tools/scraper run build` conclui sem erros e UI exibe progresso/preview corretamente

**Tests**: integration
**Gate**: quick
**Commit**: `feat(scraper): adiciona interface web Svelte 5 no tema Pixel GBA`

---

### T6: Implementar `source/src/metadata.{h,c}` (parser C puro + word-wrap + cache)

**What**: Criar parser seguro `chave=valor` (limite `4096` B, CRLF/BOM, truncamento, ASCII sanitizado), word-wrap de até 3 linhas (`38` colunas) e cache de 1 item seguindo `source/src/cover.c`.
**Where**: `source/src/metadata.c`
**Depends on**: T5
**Reuses**: padrão de busca de diretórios e cache de `source/src/cover.c:177-249`
**Requirement**: SCR-09, SCR-11, SCR-12

**Done when**:
- [x] Teste unitário host (`gcc -Wall -Wextra -Werror`) valida parse, CRLF/BOM, chaves desconhecidas, truncamento, word-wrap e fallback

**Tests**: unit
**Gate**: unit
**Commit**: `feat(metadata): adiciona parser leve e cache de metadados de ROMs`

---

### T7: Integrar exibição de metadados no painel direito de `gui.c` e `Makefile`

**What**: Registrar `metadata.o` em `source/Makefile` e atualizar `source/src/gui.c:954-980` para exibir `year - developer`, `genre`, `players | score` e até 3 linhas de `description` quando `loaded == 1`, mantendo o fallback atual quando ausente.
**Where**: `source/src/gui.c`
**Depends on**: T6
**Reuses**: `metadata_get_for_rom`, `metadata_wrap_lines`, `print_string`, `draw_selected_cover`
**Requirement**: SCR-10, SCR-11, SCR-12

**Done when**:
- [x] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0` sem novos warnings em `metadata.c` ou `gui.c`
- [x] Screenshot no PPSSPP (`480×272`) mostra capa + metadados sem sobreposição e fallback limpo sem `.txt`

**Tests**: none
**Gate**: full
**Commit**: `feat(gui): exibe metadados da ROM ao lado da capa na biblioteca`

---

### T8: Validar ponta a ponta e registrar `validation.md`

**What**: Executar suite Python, teste C host, build PSP Docker, smoke test PPSSPP com capa + `.txt` gerados pelo scraper, e gravar `.specs/features/rom-scraper-and-metadata/validation.md`.
**Where**: `.specs/features/rom-scraper-and-metadata/validation.md`
**Depends on**: T7
**Reuses**: `validate_state.py`
**Requirement**: SCR-01, SCR-02, SCR-03, SCR-04, SCR-05, SCR-06, SCR-07, SCR-08, SCR-09, SCR-10, SCR-11, SCR-12, SCR-13

**Done when**:
- [x] `validate_state.py rom-scraper-and-metadata` retorna `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(spec): registra validacao de rom-scraper-and-metadata`

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: Scanner & writer atômico | 1 módulo core + testes | ✅ Granular |
| T2: `ScraperProvider` & adapters | 1 camada de adaptadores + mocks | ✅ Granular |
| T3: Orquestrador & CLI | 1 arquivo (`runner.py`) | ✅ Granular |
| T4: Servidor local `127.0.0.1` | 1 arquivo (`app.py`) | ✅ Granular |
| T5: UI Pixel GBA | 1 camada UI (`web/`) | ✅ Granular |
| T6: `metadata.{h,c}` + teste C | 1 módulo C puro | ✅ Granular |
| T7: Integração `gui.c` + `Makefile` | 1 superfície UI PSP | ✅ Granular |
| T8: `validation.md` | 1 artefato | ✅ Granular |

## Diagram-Definition Cross-Check

| Task | Depends On (task body) | Diagram Shows | Status |
| --- | --- | --- | --- |
| T1 | None | Phase 1 raiz | ✅ Match |
| T2 | T1 | T1 → T2 | ✅ Match |
| T3 | T2 | T2 → T3 | ✅ Match |
| T4 | T3 | Phase 2 (segue Phase 1) | ✅ Match |
| T5 | T4 | T4 → T5 | ✅ Match |
| T6 | T5 | Phase 3 (segue Phase 2) | ✅ Match |
| T7 | T6 | T6 → T7 | ✅ Match |
| T8 | T7 | T7 → T8 | ✅ Match |

## Test Co-location Validation

| Task | Code Layer Created/Modified | Matrix Requires | Task Says | Status |
| --- | --- | --- | --- | --- |
| T1 | Scraper Core (`scanner.py`) | unit | unit | ✅ OK |
| T2 | Scraper Providers | unit | unit | ✅ OK |
| T3 | Scraper Runner / CLI | unit | unit | ✅ OK |
| T4 | Companion Web API (`app.py`) | integration | integration | ✅ OK |
| T5 | Companion Web UI (`web/`) | integration | integration | ✅ OK |
| T6 | PSP Metadata Parser (`metadata.*`) | unit | unit | ✅ OK |
| T7 | Game Library UI (`gui.c`) | none | none | ✅ OK |
| T8 | Validation Report | none | none | ✅ OK |
