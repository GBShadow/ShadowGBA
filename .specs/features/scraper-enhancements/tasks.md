# ShadowGBA Scraper Enhancements Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Spec**: `.specs/features/scraper-enhancements/spec.md`
**Status**: Done

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| `server/providers/libretro.ts` | unit | Boxarts priority, `404` fallback to `Named_Titles` then `Named_Snaps`, all-404 returns `null` | `tools/scraper/tests/*.test.ts` | `npm --prefix tools/scraper test` |
| `server/index.ts` & `server/runner.ts` | integration | `/api/metadata` (happy, BOM/CRLF, 404, traversal), `/api/scrape-one` (happy, 404, 409), `/api/cover/upload` (PNG resize 124×84, invalid image 400, traversal 400, size cap 400) | `tools/scraper/tests/*.test.ts` | `npm --prefix tools/scraper test` |
| `src/lib/metadataWrap.ts` | unit | Parity with `source/src/metadata.c` (`38×3`, ellipsis `...`, exact fit, single long word) and `source/src/gui.c` (`truncateLabel 34`) | `tools/scraper/tests/*.test.ts` | `npm --prefix tools/scraper test` |
| `src/lib/PspPreview.svelte` & `App.svelte` | build | Svelte 5 Vite build + zero warnings | `tools/scraper/dist/` | `npm --prefix tools/scraper run build` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após tasks Node/TS | `npm --prefix tools/scraper test` |
| Build | Ao final da feature | `npm --prefix tools/scraper test && npm --prefix tools/scraper run build` |

---

## Execution Plan

### Phase 1: Libretro Fallback

```
T1
```

### Phase 2: Server Endpoints

```
T1 → T2
```

### Phase 3: Wrap Helper & Svelte 5 UI

```
T2 → T3 → T4 → T5
```

---

## Task Breakdown

### T1: Adicionar fallback `Named_Titles` e `Named_Snaps` no `LibretroThumbnailsProvider`

**What**: Alterar `libretro.ts` para tentar todas as regiões em `Named_Boxarts/`, depois `Named_Titles/` e por fim `Named_Snaps/`, adicionando testes unitários com mocks `fetch`.
**Where**: `tools/scraper/server/providers/libretro.ts`, `tools/scraper/tests/libretro.test.ts`
**Depends on**: None
**Reuses**: `fetchWithRetry` em `server/providers/base.ts`
**Requirement**: SCE-01, SCE-02

**Done when**:
- [x] Testes confirmam prioridade de Boxarts, fallback para Titles/Snaps e retorno `null` quando tudo retorna `404`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona fallback Named_Titles e Named_Snaps no Libretro`

---

### T2: Adicionar `GET /api/metadata`, `POST /api/scrape-one` e `POST /api/cover/upload`

**What**: Adicionar parser `parseMetadataTxt()` em `writer.ts`, `runScrapeSingle()` em `runner.ts` e as 3 rotas seguras em `server/index.ts` (com proteção contra traversal e limite 4 MB), com testes de integração.
**Where**: `tools/scraper/server/writer.ts`, `tools/scraper/server/runner.ts`, `tools/scraper/server/index.ts`, `tools/scraper/tests/server.test.ts`
**Depends on**: T1
**Reuses**: `renderCoverPng()`, `writeFileAtomic()`, `isSafeBasename()`
**Requirement**: SCE-03, SCE-04, SCE-05

**Done when**:
- [x] Testes cobrem happy paths, BOM/CRLF, `404`, `409`, traversal `400`, imagem inválida `400` e saída `124×84` PNG

**Tests**: integration
**Gate**: quick
**Commit**: `feat(scraper): adiciona rotas de metadata, re-scrape individual e upload de capa`

---

### T3: Criar `src/lib/metadataWrap.ts` fiel ao `metadata.c`

**What**: Implementar `truncateLabel()` e `wrapMetadataLines()` espelhando exatamente `source/src/metadata.c` (`38` colunas × `3` linhas, `...` apenas ao truncar) com testes unitários.
**Where**: `tools/scraper/src/lib/metadataWrap.ts`, `tools/scraper/tests/metadataWrap.test.ts`
**Depends on**: T2
**Reuses**: constantes de `source/src/metadata.h` (`META_WRAP_COLS=38`, `META_WRAP_MAX_LINES=3`)
**Requirement**: SCE-08

**Done when**:
- [x] Testes unitários validam wrap normal, palavra longa, ajuste exato `38×3` sem `...`, e truncamento com `...`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona helper metadataWrap espelhando metadata.c`

---

### T4: Adicionar `PspPreview.svelte`, histórico de pastas e ações individuais na UI

**What**: Criar `src/lib/PspPreview.svelte` (`480×272` Pixel GBA), adicionar histórico de pastas (`localStorage`, máx 8), carregamento automático de `/api/metadata` no scan/seleção, botão `REFAZER SCRAPE` e upload `ENVIAR CAPA` em `scraperState.svelte.ts` + `App.svelte` + `app.css`.
**Where**: `tools/scraper/src/lib/PspPreview.svelte`, `tools/scraper/src/lib/scraperState.svelte.ts`, `tools/scraper/src/App.svelte`, `tools/scraper/src/app.css`
**Depends on**: T3
**Reuses**: Svelte 5 runes (`$state`, `$derived`, `$effect`, `$props`) e classes `class={[...]}`
**Requirement**: SCE-06, SCE-07, SCE-09

**Done when**:
- [x] `npm --prefix tools/scraper run build` conclui sem erros nem warnings

**Tests**: build
**Gate**: build
**Commit**: `feat(scraper): adiciona preview PSP 480x272, historico e acoes por jogo`

---

### T5: Verificação final da suíte e build do `ShadowGBA-Scraper`

**What**: Rodar `npm test` + `npm run build` completos em `tools/scraper`, validar ausência de warnings e registrar `validation.md`.
**Where**: `.specs/features/scraper-enhancements/validation.md`
**Depends on**: T4
**Reuses**: scripts npm de `tools/scraper/package.json`
**Requirement**: SCE-01, SCE-02, SCE-03, SCE-04, SCE-05, SCE-06, SCE-07, SCE-08, SCE-09

**Done when**:
- [x] `npm --prefix tools/scraper test && npm --prefix tools/scraper run build` passa e `validation.md` está com veredicto `PASS`

**Tests**: build
**Gate**: build
**Commit**: `docs(specs): registra validacao de scraper-enhancements`
