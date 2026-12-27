# ShadowGBA Fullscreen 16:9 Display Mode — Validation Report

**Spec**: `.specs/features/fullscreen-16-9/spec.md`
**Verdict**: PASS
**Result**: PASS

---

**Feature**: `fullscreen-16-9`
**Branch**: `feat/fullscreen-16-9`
**Diff Scope**: `source/src/main.h`, `source/src/video.c`, `source/src/gui.c`

## Per-AC Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| DISP-01 | `source/src/gui.c:1186-1194` e `source/src/gui.c:1813` expandem `scale_options[]` para 6 itens incluindo `"Fit GU"` e `"16:9 GU"`. | PASS |
| DISP-02 | `source/src/main.h:31` define `SCALED_FULL_16_9 5`; `source/src/video.c:3434-3437` chama `generate_display_list_wh(PSP_SCREEN_WIDTH, PSP_SCREEN_HEIGHT)` (`480×272`, `dx=0`, `dy=0`) com `update_screen = bitbilt_gu`. | PASS |
| DISP-03 | `source/src/video.c:3395` mantém `sceGuTexFilter(option_screen_filter, option_screen_filter)` intacto no pipeline GPU para `16:9 GU`. | PASS |
| DISP-04 | `source/src/video.c:3407` chama `clear_screen(COLOR32_BLACK)` em `set_gba_resolution()` antes de reconstruir `display_list_0`. | PASS |
| DISP-05 | `source/src/video.c:3439-3443` adiciona `default:` com fallback seguro para `SCALED_X15_GU` e índices `0..3` foram preservados em `source/src/main.h:26-29`. | PASS |
| DISP-06 | `source/src/gui.c:1192` adiciona `"Fit GU"` no seletor `emulator_options[]`. | PASS |
| DISP-07 | `source/src/main.h:30` define `SCALED_FIT_GU 4`; `source/src/video.c:3429-3432` chama `generate_display_list_wh(408, PSP_SCREEN_HEIGHT)` (`dx=36`, `dy=0`) com `update_screen = bitbilt_gu`. | PASS |

## Verification Runs

1. **Host C Unit Test (`test_viewport.c`, `gcc -Wall -Wextra -Werror`)**:
   - Result: `ALL 7 VIEWPORT TEST GROUPS PASSED`
   - Verified: `SCALED_NONE` (`240×160 @ 120,56`), `SCALED_X15_GU` (`360×240 @ 60,16`), `SCALED_X15_SW` (SW path), `SCALED_USER 170%` (`408×272 @ 36,0`), `SCALED_FIT_GU` (`408×272 @ 36,0`), `SCALED_FULL_16_9` (`480×272 @ 0,0`), fallback (`99 → SCALED_X15_GU`), and contiguous `SLICE=16` vertex boundaries with zero pixel gaps.
2. **Docker PSP Cross-Build (`scripts/build-psp.ps1`)**:
   - Result: `PSP_BUILD_EXIT=0`
   - Output: `source/EBOOT.PBP` (`TempGBA.prx`: 5,583,952 bytes, `ICON0.png`: 13,355 bytes, `PIC0.PNG`: 46,872 bytes, `PIC1.PNG`: 161,239 bytes).
   - `source/src/video.c` compiled with zero warnings.
3. **Discrimination Sensor**:
   - Checked: changing `SCALED_FULL_16_9` width from `480` to `408` or removing `default:` fallback immediately triggers `assert()` failure in `test_viewport.c`.
   - Real-tree state: unmodified outside `source/src/{main.h,video.c,gui.c}` and `.specs/features/`.

## Manual Check Note

PPSSPP live GUI navigation (`Options → Screen scale → 16:9 GU / Fit GU`) remains recommended as a quick visual sanity check because automated `keybd_event` does not reliably drive DirectInput inside PPSSPP.
