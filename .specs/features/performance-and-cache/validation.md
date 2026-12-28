# Validation Report: `performance-and-cache`

**Result**: PASS
**Diff range**: `f98080d..HEAD` (local working tree prior to commit)
**Verifier**: Independent subagent `0ccee58e-5d1e-45f5-bb5a-bff9c3fcb2f0` (scraper TS/pool, **5/5 mutants killed**) + host C tests + Docker PSP build + PPSSPP visual verification

## Per-Requirement Evidence

| Req ID | Evidence (`file:line`) | Verification |
| --- | --- | --- |
| PERF-01 | `source/src/video.c:49-50`, `source/src/video.c:3401-3410`, `source/src/video.c:3475-3479` | Pre-compiled `display_list_grid[64]` and `display_list_scan[64]` recorded via `sceGuStart(GU_CALL, ...)` and invoked via `sceGuCallList()` in `bitbilt_gu()`. Built with zero warnings in `scripts/build-psp.ps1`. |
| PERF-02 | `source/src/video.c:3660-3721` | `video_blit_16_fast()` (`memcpy` per row) and `video_fill_rect_16_fast()` (`u32` aligned pairs + odd leading/trailing `u16` handling) passed host C test (`run_perf_host_tests.py`: `ALL VIDEO FAST UI HOST TESTS PASSED`). |
| PERF-03 | `source/src/video.c:3301-3308` | Removed `sceKernelDcacheWritebackAll()` from `flip_screen_cpu()` after verifying all UI writers write to uncached `(u32)draw_frame | 0x44000000`. PPSSPP (`ppsspp_perfux_library.png`, `ppsspp_perfux_ingame.png`) rendered cleanly with zero glitches. |
| PERF-04 | `source/src/sound.c:26-27`, `source/src/sound.c:437,503,687,716,914,974,984,1022,1061` | `RING_BUFFER_MASK (RING_BUFFER_SIZE - 1)` guarded by `_Static_assert((RING_BUFFER_SIZE & RING_BUFFER_MASK) == 0, ...)`. Zero `% RING_BUFFER_SIZE` occurrences remaining (`ZERO_MOD_RING_BUFFER_OK`). |
| PERF-05 | `source/src/sound.c:800` | `synchronize_sound()` updated from `sceKernelDelayThread(1)` to `sceKernelDelayThread(250)`. Zero new warnings in Docker PSP build. |
| PERF-06 | `source/src/metadata.c:18-34,352-391`, `source/src/cover.c:21-45,250-291` | Both caches expanded to 8-slot LRU (`META_CACHE_SLOTS = 8`, `COVER_CACHE_SLOTS = 8`) with monotonic LRU clocks, hit promotion, oldest eviction, and full reset in `clear_*_cache()`. |
| PERF-07 | `source/src/metadata.c:352-391`, `source/src/cover.c:250-291` | Host C test (`run_perf_host_tests.py`: `ALL METADATA LRU CACHE HOST TESTS PASSED`) confirmed hit reuse without re-read, oldest eviction, and cache reset. |
| PERF-08 | `tools/scraper/server/runner.ts:46,54,83,89,202` | `resolveConcurrency()` defaults to `4` for libretro-only and `1` otherwise, clamping `1..4`. Verified end-to-end in `tools/scraper/tests/runnerConcurrency.test.ts` (including `concurrency: 0` → `maxInFlight === 1` and `concurrency: 99` → `2..4`). |
| PERF-09 | `tools/scraper/server/runner.ts:83-202`, `tools/scraper/tests/runnerConcurrency.test.ts` | Order preserved (`items` and `gamelist.xml`), error isolated per ROM (`failed: 1`, `downloaded: 5`, `total: 6`). `npm --prefix tools/scraper test` passed **23/23**. |

## Build & Runtime Evidence

- **Host C tests** (`gcc -Wall -Wextra -Werror`): `ALL VIDEO FAST UI HOST TESTS PASSED`, `ALL METADATA LRU CACHE HOST TESTS PASSED`.
- **Scraper suite**: `npm --prefix tools/scraper test` → **23/23 PASS** (`1127 ms`).
- **Docker PSP build**: `scripts/build-psp.ps1` → exit `0` (`TempGBA.prx`: `5,583,952` bytes), zero warnings in `video.c` and `sound.c` (pre-existing `snprintf` truncation warnings only in `cover.c:62` and `metadata.c:51`).
- **PPSSPP live check** (`480×272` portable build): `ppsspp_perfux_library.png`, `ppsspp_perfux_emu_top.png`, `ppsspp_perfux_ingame.png` — UI and *Pokemon Emerald* intro rendered cleanly.

## Independent Discrimination Sensor

- Verifier `0ccee58e` mutated scraper code in isolated temp scratch and killed **5/5** mutants (`M1`, `M2`, `M3`, `M4a`, `M4b`); added end-to-end `runScrapeBatch` clamp assertions (`0` and `99`) in `tools/scraper/tests/runnerConcurrency.test.ts` to close the low coverage gap.
