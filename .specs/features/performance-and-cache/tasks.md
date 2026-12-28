# Performance & Cache Optimizations Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Spec**: `.specs/features/performance-and-cache/spec.md`
**Status**: Done

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| `source/src/video.c` (fill/blit 32-bit, grid DL, writeback) | unit + build | Host unit test for odd/even `u32` fill/blit edge cases + Docker PSP build + PPSSPP check | `source/src/video.c` | `gcc -Wall -Wextra -Werror` + `scripts/build-psp.ps1` |
| `source/src/sound.c` (bitwise mask + delay 250) | build | `_Static_assert` power-of-2 check + Docker PSP build | `source/src/sound.c` | `scripts/build-psp.ps1` |
| `source/src/cover.c` & `source/src/metadata.c` (LRU 8) | unit | Hit promotion, eviction of oldest slot, full-cap 8, `clear_*_cache()` reset | `source/src/metadata.c`, `cover.c` | `gcc -Wall -Wextra -Werror` |
| `tools/scraper/server/runner.ts` (bounded pool) | unit | Auto concurrency (`4` libretro / `1` others), clamp `[1..4]`, max in-flight bound, exact counter totals, error isolation | `tools/scraper/tests/*.test.ts` | `npm --prefix tools/scraper test` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após tasks Node/TS ou C host | `npm --prefix tools/scraper test` / `gcc -Wall -Wextra -Werror` |
| Build | Ao final das fases PSP | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

---

## Execution Plan

### Phase 1: PSP Video & Audio Hot Paths

```
T1 → T2
```

### Phase 2: 8-Slot LRU Caches

```
T2 → T3 → T4
```

### Phase 3: Scraper Concurrency & Verification

```
T4 → T5 → T6
```

---

## Task Breakdown

### T1: Otimizar `video.c` (display lists estáticos de Grid/Scanlines, `u32` fill/blit e `flip_screen_cpu`)

**What**: Pré-gravar `display_list_grid` e `display_list_scan` em `set_gba_resolution()`, converter `pixel_fill_rect()` e `blit_to_screen()` para escritas `u32` (tratando bordas ímpares) e revisar/otimizar `sceKernelDcacheWritebackAll()` em `flip_screen_cpu()` após checar `mh_print.c`/`ch_print.c`.
**Where**: `source/src/video.c`
**Depends on**: None
**Reuses**: `VertexLineCol32` e `display_list_0` em `source/src/video.c`
**Requirement**: PERF-01, PERF-02, PERF-03

**Done when**:
- [x] Teste unitário host valida `pixel_fill_rect`/`blit_to_screen` em coordenadas pares, ímpares, largura 1 e bordas `480×272`; `bitbilt_gu()` chama `sceGuCallList()` sem divisões por frame

**Tests**: unit
**Gate**: quick
**Commit**: `perf(video): pre-compila grid/scanlines, acelera fill/blit u32 e revisa writeback`

---

### T2: Otimizar ring buffer bitwise e `sceKernelDelayThread(250)` em `sound.c`

**What**: Introduzir `RING_BUFFER_MASK` com `_Static_assert` de potência de 2, substituir `% RING_BUFFER_SIZE` por `& RING_BUFFER_MASK` em `source/src/sound.c` e alterar `sceKernelDelayThread(1)` em `synchronize_sound()` para `250`.
**Where**: `source/src/sound.c`
**Depends on**: T1
**Reuses**: `RING_BUFFER_SIZE` (`65536`) em `source/src/sound.c`
**Requirement**: PERF-04, PERF-05

**Done when**:
- [x] Zero ocorrências de `% RING_BUFFER_SIZE` em `source/src/sound.c` e build PSP compila sem warnings novos

**Tests**: build
**Gate**: build
**Commit**: `perf(sound): usa mascara bitwise no ring buffer e reduz spin-wait para 250us`

---

### T3: Adicionar cache LRU de 8 slots em `source/src/metadata.c`

**What**: Expandir `g_cached_meta` para `8` slots LRU com contador monotônico, promoção em hit, despejo do menos recente e reset completo em `clear_metadata_cache()`.
**Where**: `source/src/metadata.c`
**Depends on**: T2
**Reuses**: `metadata_parse_buffer()` e `RomMetadata` em `source/src/metadata.{h,c}`
**Requirement**: PERF-06, PERF-07

**Done when**:
- [x] Host test C (`gcc -Wall -Wextra -Werror`) valida hit sem re-leitura, despejo exato do mais antigo, promoção LRU e `clear_metadata_cache()`

**Tests**: unit
**Gate**: quick
**Commit**: `perf(metadata): expande cache em RAM para LRU de 8 slots`

---

### T4: Adicionar cache LRU de 8 slots em `source/src/cover.c`

**What**: Expandir `cover_cache` para `8` slots LRU (`~162 KB` BSS) evitando reabrir/re-decodificar PNG via `stb_image` ao alternar entre jogos recentes.
**Where**: `source/src/cover.c`
**Depends on**: T3
**Reuses**: `try_decode_cover_png()` e `clear_cover_cache()` em `source/src/cover.c`
**Requirement**: PERF-06, PERF-07

**Done when**:
- [x] Host test C da política LRU passa e `scripts/build-psp.ps1` compila sem erros

**Tests**: unit
**Gate**: build
**Commit**: `perf(cover): expande cache de capas decodificadas para LRU de 8 slots`

---

### T5: Implementar concorrência limitada no `runScrapeBatch()` do `ShadowGBA-Scraper`

**What**: Adicionar `concurrency` opcional (`1..4`, auto `4` quando somente `libretro`, `1` nos demais) com worker pool assíncrono em `tools/scraper/server/runner.ts` e testes unitários medindo max in-flight e isolamento de erros.
**Where**: `tools/scraper/server/runner.ts`
**Depends on**: T4
**Reuses**: `runScrapeBatch()` em `tools/scraper/server/runner.ts`
**Requirement**: PERF-08, PERF-09

**Done when**:
- [x] `npm --prefix tools/scraper test` passa cobrindo clamp `[1..4]`, paralelismo real max-in-flight `<= 4`, preservação da ordem de `items`, somas corretas e isolamento de erro

**Tests**: unit
**Gate**: quick
**Commit**: `perf(scraper): adiciona pool de concorrencia limitada no runScrapeBatch`

---

### T6: Build PSP, validação visual no PPSSPP e relatório `validation.md`

**What**: Compilar `source/EBOOT.PBP`, conferir visualmente UI/menu/jogo no PPSSPP (`480×272`), rodar verificador independente e registrar `.specs/features/performance-and-cache/validation.md`.
**Where**: `.specs/features/performance-and-cache/validation.md`
**Depends on**: T5
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: PERF-01, PERF-02, PERF-03, PERF-04, PERF-05, PERF-06, PERF-07, PERF-08, PERF-09

**Done when**:
- [x] `validate_state.py performance-and-cache` retorna `0 error(s)` com `Result: PASS`

**Tests**: build
**Gate**: build
**Commit**: `docs(specs): registra validacao de performance-and-cache`
