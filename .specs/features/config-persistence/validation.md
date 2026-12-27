# Config Persistence & Scale Fix Validation

**Result**: PASS
**Feature**: `config-persistence`
**Diff Range**: `d43678c..8276034`

## Acceptance Criteria Evidence

| Req ID | Evidence (`file:line`) | Status |
| --- | --- | --- |
| CFG-01 | `source/src/gui.c:25-27` define `GPSP_LEGACY_CONFIG_NUM = 31`, `GPSP_AUTOSAVE_CONFIG_NUM = 32`, `GPSP_CONFIG_NUM = 40`. | PASS |
| CFG-02 | `source/src/gui.c:2858-2865` serializa índices `32..39` em `save_config_file()` com clamp (`% 3`, `% 11`, `speed_ctrl_clamp_mode`, `speed_ctrl_clamp_frameskip`, `% 2`). | PASS |
| CFG-03 | `source/src/gui.c:3002-3015` restaura índices `32..39` quando `file_size == 160` e chama `solar_set_level()`, `adhoc_log_set_level()` e `rewind_apply_mode()`. | PASS |
| CFG-04 | `source/src/gui.c:2963-2965,2997-3000` aceita `124` (31w), `128` (32w) e `160` (40w) bytes; `file_size == 124` mantém `option_autosave_interval = 0` e defaults seguros nos demais campos. | PASS |
| CFG-05 | `source/src/gui.c:2973` aplica `option_screen_scale = file_options[0] % 6;` em `load_config_file()`. | PASS |
| CFG-06 | `source/src/gui.c:2907` aplica `option_screen_scale = file_options[0] % 6;` em `load_game_config_file()`. | PASS |

## Gate Results

- Build PSP Docker (`scripts/build-psp.ps1`): `BUILD_EXIT=0`, `source/EBOOT.PBP` (`5,805,774` bytes), zero novos warnings em `gui.c`.
- Ordem de boot confirmada: `load_config_file()` (`source/src/main.c:818`) roda antes de `set_sound_volume()` (`829`) e `init_sound()` (`830`).
- Commit check (`check_commit.py`): `OK`.

## Discrimination / Manual Check Note

- Camada `source/src/gui.c` possui `Tests: none` na matriz (sem runner unitário para UI/PSPSDK). Smoke test no PPSSPP v2.0.2 (`ppsspp_perf_lib2.png`, `ppsspp_ext_after_down_x.png`) confirmou boot limpo sem crash; ciclo interativo salvar → reiniciar → carregar com `Fit GU`/`16:9 GU` e arquivo legado `124`/`128` B deve ser conferido em uso manual no PSP/PPSSPP.
