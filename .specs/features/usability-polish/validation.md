# Validation Report: `usability-polish`

**Result**: PASS
**Diff range**: `f98080d..HEAD` (local working tree prior to commit)
**Verifier**: Independent subagent `0ccee58e-5d1e-45f5-bb5a-bff9c3fcb2f0` (**5/5 mutants killed**; 1 medium + 2 low findings fixed before sign-off) + host C tests + Docker PSP build + PPSSPP visual verification

## Per-Requirement Evidence

| Req ID | Evidence (`file:line`) | Verification |
| --- | --- | --- |
| UX-01 | `tools/scraper/src/lib/filterRoms.ts:1-12`, `tools/scraper/src/App.svelte:183-185` | Case-insensitive query on `filename`/`metadata.title` and status buckets (`all`, `todo`, `ok`). Covered in `tools/scraper/tests/filterRoms.test.ts` (**23/23 PASS**). |
| UX-02 | `tools/scraper/src/App.svelte:16-23,254` | Drag-and-drop PNG/JPEG on `.cover-frame` calls `store.uploadCoverForSelected(file)` and guards against `store.running || store.itemBusy`. Vite build (`1.83s`) passed with zero warnings. |
| UX-03 | `tools/scraper/server/index.ts:41-68,505`, `tools/scraper/src/App.svelte:190,244-245`, `tools/scraper/tests/server.test.ts:397` | `POST /api/open-covers` resolves `romDir`, uses `shell: false`, returns `400` on missing/invalid dir without invoking opener (`assert.equal(openedPath, '')`), `500` on opener error. Fixed `defaultOpenFolder()` to resolve inside `child.once('spawn', ...)` (after `child.unref()`) and reject on async `'error'`. `store.itemMsg` moved outside `{#if store.selectedItem}` so folder feedback always displays. |
| UX-04 | `source/src/gui.c:1447,1507,3074,3092` | `L`/`R` jump `±5` items in `emulator_menu`, `speed_menu`, `link_menu`, `gamepad_config_menu`, and `analog_config_menu`. Verified live in PPSSPP: `ppsspp_perfux_emu_top.png` (index `0`: `Display mode`) → `R` → `ppsspp_perfux_emu_rjump.png` (index `5`: `Rewind: Off`). |
| UX-05 | `source/src/gui.c:3074,3092` | `main_menu` and `cheats_misc_menu` preserve existing `L`/`R` shortcuts (`menu_load_file`, `savestate_menu`, `menu_load_cheat_file`). Built cleanly with zero warnings. |
| UX-06 | `source/src/gui.c:734,2105,2118,2146` | `show_menu_toast()` displays `"Saved Slot N"`, `"Loaded Slot N"`, and `"Loaded Auto-Save"` after successful save/load/auto-save actions. |
| UX-07 | `source/src/library_meta.c:25-26,193-198,355-492` | Atomic `playtime.txt` (`<filename>|<seconds>`, cap `128`), BOM/CRLF/negative/non-numeric/overflow skipping, `library_meta_format_playtime()` (`"0m"`, `"12m"`, `"2h 05m"`). Host C tests (`run_playtime_test.py` and `run_library_meta_test.py`) passed. |
| UX-08 | `source/src/gui.c:699,714,1957,1964,1978,2879,3186`, `source/src/main.c:857,876` | `playtime_session_start()` on launch/resume and `playtime_session_flush()` on menu entry, ROM switch, suspend, and quit — zero SD writes during gameplay and no double counting. |
| UX-09 | `source/src/gui.c:1345` | `Played:` label rendered beside cover frame at `(PIXEL_DETAIL_X + 148, 48/62)`. Verified live in PPSSPP: `ppsspp_perfux_library.png` shows `Played:` / `1h 05m` from seeded `playtime.txt` (`3900`s) with zero overlap. |

## Build & Runtime Evidence

- **Scraper suite & build**: `npm --prefix tools/scraper test && npm --prefix tools/scraper run build` → **23/23 PASS** (`1127 ms`), Vite `1.83s`, `tsc` exit `0`.
- **Host C tests** (`gcc -Wall -Wextra -Werror`): `ALL PLAYTIME HOST TESTS PASSED`, `ALL LIBRARY_META HOST TESTS PASSED`.
- **Docker PSP build**: `scripts/build-psp.ps1` → exit `0` (`TempGBA.prx`: `5,583,952` bytes), zero new warnings in `library_meta.c`.
- **PPSSPP live check**: `ppsspp_perfux_library.png` (`Played: 1h 05m`), `ppsspp_perfux_emu_top.png` → `ppsspp_perfux_emu_rjump.png` (`R` jump `0 → 5`), `ppsspp_perfux_ingame.png` (*Pokemon Emerald* gameplay).

## Verifier Findings Resolved

1. **Medium (`tools/scraper/server/index.ts:41-68`)**: `defaultOpenFolder()` previously resolved before async spawn `'error'`. Fixed with `child.once('spawn', ...)` + `settled` guard.
2. **Low (`tools/scraper/src/App.svelte:16-23,244-245`)**: Added `if (store.running || store.itemBusy) return;` in `onCoverDrop()` and rendered `store.itemMsg` unconditionally inside `.detail-pane`.
3. **Low (`tools/scraper/tests/server.test.ts:397`)**: Added `assert.equal(openedPath, '')` after the two `400` calls.
4. **Info (`.specs/features/usability-polish/spec.md:34`)**: Aligned implicit-sweep prose from `404` to `400` for missing `romDir`.
