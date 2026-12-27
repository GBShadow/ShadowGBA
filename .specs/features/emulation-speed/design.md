# ShadowGBA Emulation Speed & Fast-Forward Design

**Spec**: `.specs/features/emulation-speed/spec.md`
**Status**: Draft

## Architecture

1. **`source/src/speed_ctrl.h` / `speed_ctrl.c` (C puro, testável em host):**
   - Enum `TurboSpeedMode`: `TURBO_SPEED_MAX = 0`, `TURBO_SPEED_1_5X = 1`, `TURBO_SPEED_2X = 2`, `TURBO_SPEED_3X = 3`.
   - `speed_ctrl_target_us(mode)`: `0` (Max), `11111` (1.5×), `8333` (2×), `5555` (3×).
   - `speed_ctrl_clamp_frameskip(skip)`: `[2, 9]` (default `6`).
   - `speed_ctrl_should_wait(state, now_us, mode, &wait_us)`: retorna `1` com `wait_us` restante se precisar aguardar, ou `0` e avança `last_frame_us` (com proteção contra wrap/retrocesso).
   - `speed_ctrl_calc_fps(vblank_count, fallback_fps)`: se `vblank_count == 0`, retorna `999` sem dividir por zero.
   - `speed_ctrl_hud_tag(mode)`: `"TM"`, `"T1.5"`, `"T2"`, `"T3"`.

2. **Integração mínima em `source/src/main.c` (`synchronize()`):**
   - Substituir `fps = 3600 / vblank_count;` por `speed_ctrl_calc_fps(vblank_count, fps)`.
   - Calcular `int turbo_active = (!synchronize_flag && !adhoc_link_is_connected());`.
   - Quando `turbo_active`:
     - `used_frameskip_type = FRAMESKIP_MANUAL;`
     - `used_frameskip_value = speed_ctrl_clamp_frameskip(option_turbo_frameskip);`
     - Se `option_turbo_mute`, ativar `sound_pause = 1` (e restaurar `sound_pause = 0` ao sair de turbo ou ao conectar Ad-Hoc!).
     - Se `option_turbo_speed != TURBO_SPEED_MAX`, aplicar `sceKernelDelayThread(wait_us)` calculado por `speed_ctrl_should_wait()`.
     - Exibir tag compacta (`TM` / `T1.5` / `T2` / `T3`) no HUD quando `psp_fps_debug != 0`.
   - Evitar chamar `get_pad_input(PSP_CTRL_HOLD)` desnecessariamente durante turbo.

3. **UI em `source/src/gui.c` (`submenu_turbo` ou `emulator_options`):**
   - Submenu `Speed / Turbo` acessível a partir de `emulator_options[]` (ou direto no menu principal `Link Cable` / `Settings`), evitando lotar as linhas `0..17` já cheias de `emulator_options[]`.
   - Itens: `Turbo speed: Max / 1.5x / 2x / 3x`, `Turbo skip: 2..9`, `Turbo mute: On / Off`.
