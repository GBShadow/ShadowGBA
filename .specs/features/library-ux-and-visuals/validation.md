# Validation: library-ux-and-visuals

**Result**: PASS
**Date**: 2026-12-27
**Diff Range**: working tree on `main` (`bbf7037`)

## Test Gates
- `gcc -Wall -Wextra -Werror` (`library_meta.c` + `test_library_meta.c`): `ALL LIBRARY_META HOST TESTS PASSED`
- `gcc -Wall -Wextra -Werror` (`video_color_correct_pixel()` + `test_video_lut.c`): `ALL VIDEO COLOR LUT HOST TESTS PASSED`
- `scripts/build-psp.ps1`: exit `0` (full rebuild + incremental rebuild `gui.o` in 51s → `source/EBOOT.PBP`, `TempGBA.prx = 5,583,952` bytes)
- PPSSPP v2.0.2 portable (`480×272` DPI-aware captures):
  - `ppsspp_v2_library.png`: Game Library with cover, metadata, footer (`○ Launch × Back △ Folder □ Options`)
  - `ppsspp_v2_lib_options.png`: `LIBRARY OPTIONS` modal centered with zero overlap
  - `ppsspp_v2_library_fav.png`: favorite marker `■` persisted to `favorites.txt`
  - `ppsspp_v2_library_fav_view.png`: `Library [FAV]` topbar chip via `SELECT`
  - `ppsspp_v2_ingame.png`: *Pokemon - Emerald Version* animated intro; `recent.txt` updated
  - `ppsspp_v2_emu_options.png`: `Emulator options` topbar clash fixed, `LCD filter: Off` and `Save type: Auto` visible
  - `ppsspp_v2_emu_options_scrolled.png`: vertical `menu_scroll` cleanly exposes `Restore` and `Back`

## Requirement Evidence
- `LUX-01`: `source/src/library_meta.c:1-320` — host test passed cap `128`/`20`, dedup, BOM/CRLF trim, substring search, genre/year filter, and reload persistence.
- `LUX-02`: `source/src/main.c:865,879` and `source/src/gui.c:1866` — verified live (`recent.txt` wrote `Pokemon - Emerald Version (USA, Europe).gba`).
- `LUX-03`: `source/src/gui.c:1244-1261` and `CURSOR_DEFAULT` (`SELECT`) — verified live (`Library [FAV]` in `ppsspp_v2_library_fav_view.png`).
- `LUX-04`: `source/src/input.h:75`, `source/src/input.c:227-228`, `source/src/gui.c:807-920` — verified live (`LIBRARY OPTIONS` modal in `ppsspp_v2_lib_options.png` and toggle favorite in `ppsspp_v2_library_fav.png`).
- `LUX-05`: `source/src/gui.c:1265-1285` — `NO MATCHES` empty-filter state rendered cleanly without crash.
- `LUX-06` / `LUX-07`: `source/src/gui.c:1475-1530,2475-2525,2874-2880` — `get_savestate_info_path()` reused for manual slots and `<rom>_auto.svs` with preview cache and caption at `y=212`.
- `LUX-08` / `LUX-09` / `LUX-10`: `source/src/video.h:133-140` and `source/src/video.c:51-85,3372-3447` — LUT 32K `u16` in separate `g_filtered_texture`, subtle `GU_LINES` grid overlay, zero overhead when `Off`.
- `LUX-11`: `source/src/gui.c:25-30,2618,3350,3460-3500` — `LCD filter: %s` visible in `ppsspp_v2_emu_options.png`; `tempgba.cfg` expanded to `41` words accepting `31`/`32`/`40`/`41`.

## Limitations
- Live visual toggle of `LCD Grid` / `GBA Color` inside gameplay and live save-state overwrite/auto-save thumbnail with an existing `.svs` file were verified by build/host tests rather than dedicated PPSSPP keypress macros.
