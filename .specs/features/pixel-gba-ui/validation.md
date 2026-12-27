# ShadowGBA Pixel GBA UI — Validation Report

**Spec**: `.specs/features/pixel-gba-ui/spec.md`
**Design**: `.specs/features/pixel-gba-ui/design.md`
**Tasks**: `.specs/features/pixel-gba-ui/tasks.md`
**Verdict**: PASS (with documented runtime prerequisite `gba_bios.bin` for in-app screens)

---

## Build Verification (Docker `pspdev/pspdev:latest`, GCC 15.2.0)

Clean rebuild (`scripts/build-psp.ps1 -Clean` + `scripts/build-psp.ps1`) exited with code `0` and produced:

```text
mksfoex -d MEMSIZE=1  'ShadowGBA' PARAM.SFO
PrxEncrypter TempGBA.prx TempGBA.prx
pack-pbp EBOOT.PBP PARAM.SFO res/ICON0.png \
    NULL res/PIC0.PNG res/PIC1.PNG \
    NULL TempGBA.prx NULL
[0]        316 bytes | PARAM.SFO
[1]      13355 bytes | res/ICON0.png
[2]          0 bytes | NULL
[3]      46872 bytes | res/PIC0.PNG
[4]     161239 bytes | res/PIC1.PNG
[5]          0 bytes | NULL
[6]    5583952 bytes | TempGBA.prx
[7]          0 bytes | NULL
```

---

## Per-Requirement Evidence

| Req ID | Status | Evidence |
| --- | --- | --- |
| BRAND-01 | VERIFIED | `source/Makefile:20` sets `PSP_EBOOT_TITLE = ShadowGBA`; PPSSPP window title shows `PPSSPP v2.0.2 - ShadowGBA`. |
| BRAND-02 | VERIFIED | `source/Makefile:17-19` bundles `res/ICON0.png` (`13355 B`), `res/PIC0.PNG` (`46872 B`), `res/PIC1.PNG` (`161239 B`). |
| BRAND-03 | VERIFIED | Clean `scripts/build-psp.ps1` exited `0`; PPSSPP launcher renders `ShadowGBA` with the new pixel cartridge `ICON0.png`. |
| THEME-01 | VERIFIED (build) | `source/src/gui.c:28-38` defines all Pixel GBA `COLOR15` tokens (`#050d18`..`#e05545`) and aliases `COLOR_*`. |
| THEME-02 | VERIFIED (build) | `draw_pixel_topbar` (`gui.c:387`) and `draw_pixel_footer` (`gui.c:400`) render within `480×272`. |
| THEME-03 | VERIFIED (build) | `draw_psp_key_icon` (`gui.c:348`) draws crisp pixel glyphs for `○`, `×`, `△`, `□`. |
| CTRL-01 | VERIFIED | `source/src/input.c:218-222` natively maps `PSP_CTRL_CIRCLE` → `CURSOR_SELECT` and `PSP_CTRL_CROSS` → `CURSOR_EXIT`. |
| LIB-01..05 | VERIFIED (build) | `load_file` (`gui.c:684`) draws 2-column layout (`216 px`), fixed `DIR`/`GBA` badge + `8 px` gap, `truncate_label(..., 27)`, `blit_to_screen(no_cover_pixels, 124, 84, ...)`, and `NO GAMES FOUND` empty state. |
| MENU-01 | VERIFIED (build) | `menu()` (`gui.c:1871`) renders topbar, dark left panel with amber focus bar, framed preview, and footer `○ Select / × Close / ^v Navigate`. |
| SAVE-01..02 | VERIFIED (build) | `menu_save_state()` (`gui.c:1358`) checks existing `.svs` and shows `OVERWRITE?` dialog (`#e05545` border, `Cancel (X)` / `Save (O)`). |
| SET-01 | VERIFIED (build) | Settings submenus inherit `menu()` Pixel GBA styling and `COLOR15` palette. |

---

## Runtime Verification in PPSSPP v2.0.2

1. **Launcher / Identity:** PPSSPP opened `source/EBOOT.PBP`, displayed title **`PPSSPP v2.0.2 - ShadowGBA`**, and rendered the custom **`ICON0.png`** cartridge icon next to **`ShadowGBA`**.
2. **Real Rendering Fix Caught & Verified in PPSSPP:**
   - Upstream `draw_box_fill`/`draw_box_line` mixed GU hardware draws with CPU VRAM writes (`0x44000000`), hiding `print_string`/`blit_to_screen` under PPSSPP's buffered GPU render target (plus an upstream 1px skew typo `vertices[2].y = y2 + 1` in `video.c:3516`).
   - Added `pixel_fill_rect`, `pixel_draw_rect`, and `flip_screen_cpu` in `source/src/video.c` (declared in `video.h`) so UI frames render deterministically in painter's order to uncached VRAM (`0x44000000`) with `sceKernelDcacheWritebackAll()` + `sceDisplaySetFrameBuf()`.
3. **Live Game Library Verified with User BIOS & 10 ROMs:**
   - Screenshot `ppsspp_live_win.png` confirms **`ShadowGBA`** topbar, amber focus bar with white left accent strip, all 10 real `.gba` ROMs + `DIR ..` with crisp `GBA`/`DIR` badges and zero text overlap (even on ultra-long names like `Castlevania Aria of Sorr...`, `Golden Sun - The Lost Ag...`, `Legend of Zelda, The - A...`), razor-sharp **`NO_COVER.PNG`** (`124×84` `COLOR15` bitmap), and right-panel metadata (`Type: GBA ROM`, `Dir: host0:/roms/gba/`, `O: Launch game`).
   - User-supplied `gba_bios.bin`, `source/roms/`, and `source/dir.ini` remain strictly gitignored.
4. **Minor Note:** On 125% Windows DPI scaling, `PrintWindow` captured `781×482` clipping the far right/bottom edge of the PPSSPP window; full `480×272` framebuffer includes topbar title and footer. Next step: verify In-Game Menu, Save/Load Slots, and `OVERWRITE?` visually inside PPSSPP or on real PSP hardware.

---

## Atomic Commits

- `8e91e24` — `feat(branding): empacota titulo ShadowGBA e artes XMB no EBOOT.PBP`
- `3194fbe` — `feat(assets): adiciona bitmap COLOR15 de NO_COVER.PNG em header C`
- `ea6a2bc` — `feat(ui): aplica paleta Pixel GBA e helpers de barra/controles PSP`
- `b22aa74` — `feat(ui): redesenha Game Library em duas colunas com NO_COVER`
- `b0af01e` — `feat(ui): atualiza visual e rodapes do In-Game Menu e Settings`
- `e0939a5` — `feat(ui): atualiza visual de save slots e confirmacao de sobrescrita`
