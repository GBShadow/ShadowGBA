# ShadowGBA Emulation Speed & Audio Control — Validation Report

**Spec**: `.specs/features/emulation-speed/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| SPD-01 | `source/src/speed_ctrl.c:10-20,56-85` implementa intervalos `11111` (`1.5x`), `8333` (`2x`), `5555` (`3x`) e `0` (`Max`) com proteção contra wrap/retrocesso. | PASS |
| SPD-02 | `source/src/speed_ctrl.c:22-29` faz clamp de frameskip turbo em `[2, 9]`. | PASS |
| SPD-03 | `source/src/speed_ctrl.c:31-37` + `source/src/main.c:528` eliminam divisão por zero quando `vblank_count == 0`. | PASS |
| SPD-04 | `source/src/speed_ctrl.c:39-42` + `source/src/main.c:520` bloqueiam turbo enquanto `adhoc_link_is_connected()`. | PASS |
| SPD-05 | `source/src/main.c:566-570` + `source/src/sound.c:1049-1062` pausam áudio e evitam `sceAudioSRCOutputBlocking()` no turbo. | PASS |
| SPD-06 | `source/src/main.c:596-604` restaura `sound_pause = 0` ao sair do turbo ou conectar Ad-Hoc. | PASS |
| SPD-07 | `source/src/main.c:586-594` evita `sceDisplayWaitVblankStart()` no turbo e usa `speed_ctrl_should_wait()` para `1.5x/2x/3x`. | PASS |
| SPD-08 | `source/src/main.c:553-559` exibe `speed_ctrl_hud_tag()` (`TM`/`T1.5`/`T2`/`T3`) junto ao FPS. | PASS |
| SPD-09 | `source/src/gui.c:2255-2266` expõe submenu `Speed & Audio` (`Turbo speed`, `Turbo skip`, `Turbo mute`). | PASS |
| SPD-10 | `source/src/main.c:520,584-594` leem opções diretamente a cada frame sem reiniciar ROM. | PASS |
| SPD-11 | `source/src/gui.c:2260-2261` expõe `Emu sound: On/Off` e `Emu volume: 0..10` chamando `set_sound_volume()` imediatamente. | PASS |
| SPD-12 | `source/src/sound.c:1012-1025` chama `psp_sound_release()` quando `option_sound_enabled == 0` e drena buffer sem bloquear (liberando `sceAudioSRC` para plugins de música). | PASS |
| SPD-13 | `source/src/sound.c:1027-1037` readquire `sceAudioSRC` via `psp_sound_frequency()` ao reativar `Emu sound: On`. | PASS |

## Verification Runs

- **Host C Unit Test (`test_speed_ctrl.c`, `gcc -Wall -Wextra -Werror`)**: `ALL SPEED_CTRL TEST GROUPS PASSED`.
- **Docker PSP Build (`scripts/build-psp.ps1`)**: `speed_ctrl.c` compilou com **zero warnings**; `PSP_BUILD_EXIT=0` (`source/EBOOT.PBP` gerado).
