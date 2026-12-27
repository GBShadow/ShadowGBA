# ShadowGBA Auto Save State — Validation Report

**Spec**: `.specs/features/auto-save-state/spec.md`
**Verdict**: PASS

---

## Build Verification (Docker `pspdev/pspdev:latest`, GCC 15.2.0)

`scripts/build-psp.ps1` exited with code `0`, compiling `main.o` and `gui.o` and packing `source/EBOOT.PBP` (`PARAM.SFO`, `ICON0.png`, `PIC0.PNG`, `PIC1.PNG`, `TempGBA.prx`).

---

## Per-Requirement Evidence

| Req ID | Status | Evidence |
| --- | --- | --- |
| AUTO-01 | VERIFIED (build/code) | `source/src/gui.c:307` defines `autosave_minutes_table[7] = { 0, 5, 10, 15, 20, 30, 60 }` and `autosave_options[7] = { "Off", "5 min", "10 min", "15 min", "20 min", "30 min", "60 min" }`; exposed in `submenu_emulator` (`source/src/gui.c:1844`). |
| AUTO-02 | VERIFIED (code) | `source/src/gui.c:312` (`clamp_autosave_index`) enforces `0=Off`, minimum active interval `5 min` (index `1`), and max `60 min` (index `6`). `source/src/gui.c:365` guards `if (minutes < 5) minutes = 5;`. |
| AUTO-03 | VERIFIED (code) | `source/src/gui.c:1489` (`menu_autosave_changed`) clamps, resets timer, and calls `save_config_file()`. |
| AUTO-04 | VERIFIED (code) | `source/src/gui.c:2593` accepts both `GPSP_CONFIG_NUM * 4` (`32 * 4`) and `GPSP_LEGACY_CONFIG_NUM * 4` (`31 * 4`), initializing `option_autosave_interval = 0` for legacy configs. |
| AUTO-05 | VERIFIED (code) | `source/src/main.c:581` calls `autosave_tick()` inside `synchronize()` once per completed gameplay frame. |
| AUTO-06 | VERIFIED (code) | `synchronize()` does not execute while inside `load_file()`, `menu()`, or Settings, pausing the counter naturally. |
| AUTO-07 | VERIFIED (code) | `source/src/gui.c:371` invokes `save_state(auto_path, NULL)` targeting `<dir_state>/<rom_basename>_auto.svs` when `autosave_frame_counter >= minutes * 60u * 60u`. |
| AUTO-08 | VERIFIED (code) | `source/src/gui.c:320` (`get_autosave_filename`) writes to `<rom_basename>_auto.svs`, never modifying `savestate_slot` or manual slots `0..9`. |
| AUTO-09 | VERIFIED (code) | `source/src/main.c:868` (`reset_gba`) and `source/src/gui.c:1483` (`menu_load_state`) call `reset_autosave_timer()`. |
| AUTO-10 | VERIFIED (code) | `source/src/gui.c:373` resets `autosave_frame_counter = 0` before calling `save_state`, preventing per-frame retry loops on failure. |
| AUTO-11 | VERIFIED (code) | `source/src/gui.c:1496` (`menu_load_autosave`) loads `<rom_basename>_auto.svs` when present and resumes gameplay. |
| AUTO-12 | VERIFIED (code) | `source/src/gui.c:1514` displays `No auto-save found` when `_auto.svs` does not exist. |

---

## Runtime Verification Note

- Compilation and linking via Docker `pspdev/pspdev:latest` passed with exit code `0`.
- Full 5-minute wall-clock endurance test inside PPSSPP / real PSP hardware should be performed manually by the user during normal play to confirm Memory Stick write latency.
