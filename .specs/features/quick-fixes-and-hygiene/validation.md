# Validation: quick-fixes-and-hygiene

**Result**: PASS
**Date**: 2026-12-27
**Diff Range**: working tree on `main` (`bbf7037`)

## Test Gates
- `gcc -Wall -Wextra -Werror` (`memory.c` save_type sidecar slice + `test_save_type.c`): `ALL SAVE_TYPE SIDECAR HOST TESTS PASSED`
- `scripts/build-psp.ps1`: exit `0`; `source/cpu.d` verified generated (`-MMD -MP`), incremental rebuild recompiled only `gui.o` in `51s`
- PPSSPP v2.0.2 portable without `gba_bios.bin`: `adhoc_debug.log` recorded `[WRN] [IDLE] [BIOS] gba_bios.bin missing/invalid, using HLE BIOS` immediately after `ShadowGBA adhoc initialized`

## Requirement Evidence
- `QFH-01`: `.github/workflows/build-psp.yml:74-80` — `include-hidden-files: true` added to `ShadowGBA-Scraper-bundle` upload step.
- `QFH-02`: `source/Makefile:63,76` — `CFLAGS += -MMD -MP` and `-include $(OBJS:.o=.d)`; verified `source/cpu.d` exists (`True`).
- `QFH-03`: `source/src/main.c:808,844` — `adhoc_psp_bootstrap(main_path)` moved before `load_config_file()` and `load_bios_file()`; live `adhoc_debug.log` captured BIOS warning.
- `QFH-04` / `QFH-05` / `QFH-06`: `source/src/memory.h:245-250`, `source/src/memory.c:327-429,3739` — host test passed parsing, invalid fallback, sidecar roundtrip, `auto` removal, and `.sav` preservation.
- `QFH-07` / `QFH-08`: `source/src/gui.c:1800-1830,2632` — `Save type: Auto` rendered cleanly in `ppsspp_v2_emu_options.png`; popup guards `first_load` and warns `"Existing .sav kept untouched."`.
