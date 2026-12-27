# ShadowGBA Emulation Speed & Fast-Forward Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/emulation-speed/design.md`
**Status**: Draft

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Speed Controller (`speed_ctrl.{h,c}`) | unit | Intervalos `1.5×/2×/3×/Max`, wrap/retrocesso de clock, clamp `[2,9]`, `vblank_count == 0`, HUD tag | `source/src/speed_ctrl.*` | `gcc -Wall -Wextra -Werror` |
| Main Loop & Audio Mute (`main.c`) | none | Build gate Docker + medição comparativa no PPSSPP/PSP | `source/src/main.c` | `scripts/build-psp.ps1` |
| Speed / Turbo UI (`gui.c`) | none | Build gate Docker + inspeção visual no PPSSPP | `source/src/gui.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Unit | Após `T1` | `gcc -Wall -Wextra -Werror` |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `scripts/build-psp.ps1` + teste unitário C + `validate_state.py emulation-speed` |

---

## Execution Plan

```
T1 → T2 → T3 → T4
```

## Task Breakdown

### T1: Implementar `speed_ctrl.{h,c}` (pacing, clamp frameskip, FPS seguro)

**What**: Criar `source/src/speed_ctrl.h` e `source/src/speed_ctrl.c` com intervalos `Max/1.5×/2×/3×`, proteção contra wrap/retrocesso de timestamp, clamp `[2,9]`, `speed_ctrl_calc_fps()` seguro para `vblank_count == 0` e tags HUD.
**Where**: `source/src/speed_ctrl.c`
**Depends on**: None
**Reuses**: nenhuma dependência PSP (compatível com host C e PSPSDK)
**Requirement**: SPD-01, SPD-02, SPD-03, SPD-04

**Done when**:
- [ ] `test_speed_ctrl.c` compila com `gcc -Wall -Wextra -Werror` e passa todos os cenários

**Tests**: unit
**Gate**: unit
**Commit**: `feat(speed): adiciona controlador de velocidade e pacing turbo`

---

### T2: Integrar pacing, auto-mute e guarda Ad-Hoc em `main.c`

**What**: Atualizar `synchronize()` em `source/src/main.c` para usar `speed_ctrl`, bloquear turbo durante `adhoc_link_is_connected()`, pausar/restaurar `sound_pause` com `option_turbo_mute` e corrigir divisão por zero de FPS.
**Where**: `source/src/main.c`
**Depends on**: T1
**Reuses**: `speed_ctrl_calc_fps`, `speed_ctrl_should_wait`, `adhoc_link_is_connected`
**Requirement**: SPD-03, SPD-04, SPD-05, SPD-06, SPD-07, SPD-08

**Done when**:
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(main): integra turbo pacing, auto-mute e guarda Ad-Hoc`

---

### T3: Adicionar submenu `Speed / Turbo` em `gui.c`

**What**: Criar submenu `Speed / Turbo` com `Turbo speed` (`Max`/`1.5x`/`2x`/`3x`), `Turbo skip` (`2..9`) e `Turbo mute` (`On`/`Off`).
**Where**: `source/src/gui.c`
**Depends on**: T2
**Reuses**: `MAKE_MENU`, `STRING_SELECTION_OPTION`, `NUMERIC_SELECTION_OPTION`
**Requirement**: SPD-09, SPD-10

**Done when**:
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(gui): adiciona submenu Speed / Turbo nas configuracoes`

---

### T4: Validar testes unitários, build PSP e registrar evidências

**What**: Executar `test_speed_ctrl.c`, `scripts/build-psp.ps1` e gravar `.specs/features/emulation-speed/validation.md`.
**Where**: `.specs/features/emulation-speed/validation.md`
**Depends on**: T3
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: SPD-01, SPD-02, SPD-03, SPD-04, SPD-05, SPD-06, SPD-07, SPD-08, SPD-09, SPD-10

**Done when**:
- [ ] `validate_state.py emulation-speed` passa com `0 error(s)`

**Tests**: unit
**Gate**: full
**Commit**: `docs(spec): registra validacao de emulation-speed`
