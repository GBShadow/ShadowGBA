# Performance & Cache Optimizations Specification

## Problem Statement

A auditoria direta do código-fonte identificou seis gargalos concretos no PSP e no `ShadowGBA-Scraper`: (1) `bitbilt_gu()` em `source/src/video.c:3417-3450` recalcula até `400` divisões inteiras e reenvia até `800` vértices `GU_LINES` via `sceGuGetMemory()` a cada frame quando `LCD Grid` ou `Scanlines` estão ativos; (2) `pixel_fill_rect()` e `blit_to_screen()` (`video.c:3631-3663`) escrevem `u16` pixel a pixel (até `130.560` escritas/frame); (3) `flip_screen_cpu()` (`video.c:3299`) chama `sceKernelDcacheWritebackAll()` a cada frame de UI mesmo escrevendo em `0x44xxxxxx` (EDRAM uncached); (4) `source/src/sound.c:435-1020` usa `% RING_BUFFER_SIZE` em potência de 2 (`65536`) e faz polling apertado com `sceKernelDelayThread(1)` em `synchronize_sound()`; (5) `source/src/cover.c:21-23` e `source/src/metadata.c:18-19` guardam apenas `1` item em cache, reabrindo o SD e re-decodificando PNGs ao alternar entre dois jogos; (6) `tools/scraper/server/runner.ts:84` processa ROMs em série (`1` por vez), tornando lotes grandes lentos em CDNs públicas.

## Goals

- [x] Pré-compilar os display lists de overlay `LCD Grid` e `Scanlines` (`display_list_grid` / `display_list_scan`) em `set_gba_resolution()` e chamá-los com `sceGuCallList()` em `bitbilt_gu()`.
- [x] Acelerar `pixel_fill_rect()` e `blit_to_screen()` para escritas de `32` bits (`u32` / `memcpy`) mantendo suporte a bordas ímpares.
- [x] Substituir `sceKernelDcacheWritebackAll()` em `flip_screen_cpu()` apenas após validar que todos os escritores de UI gravam em `0x44xxxxxx` uncached (ou usar flush seguro restrito à faixa necessária).
- [x] Substituir `% RING_BUFFER_SIZE` por `& (RING_BUFFER_SIZE - 1)` no hot-path de `source/src/sound.c` e ajustar `sceKernelDelayThread(1)` em `synchronize_sound()` para `250` µs.
- [x] Expandir os caches de `source/src/cover.c` e `source/src/metadata.c` para **LRU de `8` slots** (~`166 KB` totais), com testes unitários C em host da lógica LRU.
- [x] Adicionar concorrência limitada no `tools/scraper/server/runner.ts` (`concurrency = 4` quando apenas `libretro` está habilitado ou via opção explícita, `1` como padrão seguro para provedores com rate limit rígido), mantendo progresso determinístico e testes automatizados.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Alterações no núcleo ARM/MIPS dynarec (`cpu.c`, `mips_emit.h`) | Pertence ao grupo 4 (adiado pelo usuário). |
| Cache persistente em disco de capas decodificadas | Cache em RAM de 8 slots já resolve o thrashing ao rolar a lista com complexidade mínima. |
| Worker threads Node.js no scraper | `Promise` pool assíncrono já paralelize I/O de rede sem overhead de threads. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Tamanho do cache LRU (`cover.c` / `metadata.c`) | `8` slots cada (`cover`: `~162 KB`, `metadata`: `~3.5 KB`) | Cabe com folga em `PSP_LARGE_MEMORY = 1` e elimina re-decode ao alternar jogos vizinhos. | y |
| `display_list_grid` / `display_list_scan` | Gerar em `set_gba_resolution()` com `sceGuStart(GU_CALL, ...)` | Zera divisões `/` e alocações `sceGuGetMemory` por frame em gameplay. | y |
| `sceKernelDelayThread` em `synchronize_sound()` | `250` µs (antes `1` µs) | Reduz spin-wait de CPU mantendo resolução muito abaixo de 1 frame de áudio (~23 ms). | y |
| Concorrência no `runner.ts` | Pool com `concurrency` configurável (`1..4`, auto `4` quando só `libretro`, `1` se `screenscraper`/`thegamesdb`) | Acelera Libretro CDN em ~3–4× sem provocar `429` em APIs com rate limit por usuário. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `runner.ts` aplica clamp de `concurrency` para `[1..4]`; `pixel_fill_rect()` e `blit_to_screen()` respeitam clipping `PSP_SCREEN_WIDTH × PSP_SCREEN_HEIGHT` e endereçamento/borda ímpar; cache LRU nunca excede `8` slots nem lê fora de faixa; `RING_BUFFER_MASK` exige asserção estática de potência de 2 (`(RING_BUFFER_SIZE & (RING_BUFFER_SIZE - 1)) == 0`).
- **Failure / partial-failure states:** IF um `sceGuGetMemory()` ou falha de rede no pool do scraper ocorrer THEN degradar de forma segura (pular overlay sem crash / marcar item individual como `error` sem abortar o lote inteiro).
- **Concurrency:** No `runner.ts`, cada índice do array `summary.items[i]` é escrito por apenas uma task do pool; contadores (`done`, `downloaded`, `skipped`, `missing`, `failed`) são incrementados no event loop single-thread após `await`, garantindo atomicidade lógica e ordem preservada de `xmlEntries`.
- **State-transition integrity:** `clear_cover_cache()` e `clear_metadata_cache()` invalidam todos os `8` slots; `set_gba_resolution()` reconstrói `display_list_grid` e `display_list_scan` sempre que escala ou margem mudam.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `observability`, `data lifecycle`): `rate limits` respeitados pelo default `concurrency = 1` em ScreenScraper/TheGamesDB; demais N/A.

## User Stories

### P1: Otimização de Rendering GU e UI 32-bit no PSP ⭐ MVP

**User Story**: As a PSP player, I want `LCD Grid`, `Scanlines`, and the Game Library/Menu UI to render with minimal CPU overhead so that gameplay stays smooth at 60 FPS and menus feel snappy.

**Why P1**: Remove overhead diário em `video.c` tanto em gameplay filtrado quanto em toda tela de menu.

**Acceptance Criteria**:

1. WHEN `set_gba_resolution()` executes in `source/src/video.c` THEN the system SHALL pre-record `display_list_grid` and `display_list_scan` (using `GU_CALL`) once per resolution change, and `bitbilt_gu()` SHALL invoke them via `sceGuCallList()` instead of recomputing divisions or calling `sceGuGetMemory()` per frame. <!-- event-driven -->
2. WHEN `pixel_fill_rect()` or `blit_to_screen()` draws into the 16-bit framebuffer in `source/src/video.c` THEN the system SHALL write aligned pairs of pixels via `u32` (handling odd leading/trailing columns cleanly) and clamp strictly to `PSP_SCREEN_WIDTH × PSP_SCREEN_HEIGHT`. <!-- ubiquitous -->
3. WHEN `flip_screen_cpu()` runs in `source/src/video.c` THEN the system SHALL avoid calling `sceKernelDcacheWritebackAll()` if all UI writers target uncached `0x44xxxxxx`, or restrict flush strictly to `PSP_FRAME_SIZE` (after verifying `mh_print.c` / `ch_print.c`). <!-- event-driven -->

### P1: Áudio sem Spin-Wait e Máscara Bitwise em `sound.c` ⭐ MVP

**User Story**: As a PSP player, I want audio buffering to consume less CPU so that emulation frames and battery benefit.

**Why P1**: Elimina divisões `%` no caminho quente de síntese e polling de `1 µs`.

**Acceptance Criteria**:

1. The file `source/src/sound.c` SHALL define `RING_BUFFER_MASK (RING_BUFFER_SIZE - 1)` with a compile-time check verifying `RING_BUFFER_SIZE` is a power of two and replace every `% RING_BUFFER_SIZE` with `& RING_BUFFER_MASK`. <!-- ubiquitous -->
2. WHEN `synchronize_sound()` waits for buffer drain in `source/src/sound.c:798` THEN the system SHALL call `sceKernelDelayThread(250)` instead of `sceKernelDelayThread(1)`. <!-- event-driven -->

### P1: Cache LRU de 8 Slots em `cover.c` e `metadata.c` ⭐ MVP

**User Story**: As a PSP player browsing games, I want covers and metadata of recently viewed titles cached in RAM so that scrolling back and forth does not stall on SD card reads or PNG decoding.

**Why P1**: Ganho perceptível imediato ao navegar na Game Library.

**Acceptance Criteria**:

1. The modules `source/src/cover.c` and `source/src/metadata.c` SHALL maintain an 8-entry LRU cache (evicting the least-recently-used slot on miss when full, promoting hits to most-recent, and resetting all slots on `clear_*_cache()`). <!-- ubiquitous -->
2. WHEN a cached ROM is revisited within the last 8 distinct entries THEN the system SHALL serve its pixels/metadata from RAM without invoking `fopen()` or `stbi_load_from_memory()`. <!-- event-driven -->

### P2: Concorrência Controlada no `ShadowGBA-Scraper`

**User Story**: As a user scraping a large GBA library with Libretro Thumbnails, I want bounded parallel downloads so that batches finish 3–4× faster without triggering rate limits on authenticated APIs.

**Why P2**: Melhora expressiva em bibliotecas com 100+ ROMs.

**Acceptance Criteria**:

1. WHEN `runScrapeBatch()` runs in `tools/scraper/server/runner.ts` THEN the system SHALL accept optional `concurrency` (clamped `1..4`), defaulting to `4` when all enabled providers are `'libretro'` and `1` otherwise. <!-- event-driven -->
2. WHEN multiple ROMs run concurrently THEN the system SHALL guarantee final counters (`done`, `downloaded`, `skipped`, `missing`, `failed`) sum to `total`, isolate per-ROM errors, and preserve `items` order matching the scanned list. <!-- ubiquitous -->

## Edge Cases

- IF `pixel_fill_rect()` receives odd `x1` or odd width (`1`, `3`, `5`) THEN the 32-bit fast path SHALL handle leading/trailing single `u16` pixels with zero out-of-bounds writes or visual artifacts.
- IF `display_list_grid` buffer would overflow static capacity THEN `set_gba_resolution()` SHALL fall back cleanly without overwriting adjacent memory.
- IF `cover_cache` misses when all `8` slots are occupied THEN eviction SHALL replace the entry with the oldest access timestamp/counter — never an entry just hit.
- IF `runScrapeBatch()` receives `concurrency = 0` or `99` THEN it SHALL clamp to `1` or `4` respectively.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| PERF-01 | P1: Otimização GU e UI 32-bit | Phase 1 | Done |
| PERF-02 | P1: Otimização GU e UI 32-bit | Phase 1 | Done |
| PERF-03 | P1: Otimização GU e UI 32-bit | Phase 1 | Done |
| PERF-04 | P1: Áudio bitwise & delay | Phase 1 | Done |
| PERF-05 | P1: Áudio bitwise & delay | Phase 1 | Done |
| PERF-06 | P1: Cache LRU 8 slots | Phase 2 | Done |
| PERF-07 | P1: Cache LRU 8 slots | Phase 2 | Done |
| PERF-08 | P2: Concorrência scraper | Phase 3 | Done |
| PERF-09 | P2: Concorrência scraper | Phase 3 | Done |

**Coverage:** 9 total, 9 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| `set_gba_resolution()` & `bitbilt_gu()` (`source/src/video.c`) | PERF-01 |
| `pixel_fill_rect()` & `blit_to_screen()` (`source/src/video.c`) | PERF-02 |
| `flip_screen_cpu()` (`source/src/video.c`) | PERF-03 |
| `synchronize_sound()` & ring buffer (`source/src/sound.c`) | PERF-04, PERF-05 |
| LRU 8-slot caches (`source/src/cover.c`, `source/src/metadata.c`) | PERF-06, PERF-07 |
| Bounded pool `runScrapeBatch()` (`tools/scraper/server/runner.ts`) | PERF-08, PERF-09 |

## Success Criteria

- [x] Testes unitários C em host (`gcc -Wall -Wextra -Werror`) passam para o helper LRU de 8 slots e `pixel_fill_rect` / `blit_to_screen` (larguras/alinhamentos pares e ímpares).
- [x] `npm --prefix tools/scraper test` passa cobrindo `concurrency` clamped `1..4`, auto `4` para `libretro`, auto `1` para outros provedores e isolamento de erros.
- [x] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` e PPSSPP confirma UI/menu/jogo idênticos visualmente sem glitches.
