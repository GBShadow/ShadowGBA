# ShadowGBA Fullscreen 16:9 Display Mode Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/fullscreen-16-9/design.md`
**Status**: Draft

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Video Viewport Math (`video.c`) | unit | Validar `(dx, dy, dw, dh)` para `0..5` + fallback | `source/src/video.c` | `gcc -Wall -Wextra -Werror` + `scripts/build-psp.ps1` |
| Options UI (`gui.c`) | none | Build gate + inspeção visual no PPSSPP | `source/src/gui.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` + teste unitário C |
| Build | Após alterações de UI/config | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

---

## Execution Plan

Total: **3 tasks** (fits a single inline batch, no sub-agents needed).

### Phase 1: Video Modes & UI Wiring

```
T1 → T2 → T3
```

---

## Task Breakdown

### T1: Adicionar `SCALED_FIT_GU` e `SCALED_FULL_16_9` em `main.h` e refatorar `video.c`

**What**: Definir `SCALED_FIT_GU = 4` e `SCALED_FULL_16_9 = 5` em `source/src/main.h`; criar `generate_display_list_wh(u32 dw, u32 dh)` em `source/src/video.c` com fallback `default:` seguro em `set_gba_resolution()` e limpeza de framebuffer ao alternar escala.
**Where**: `source/src/main.h`, `source/src/video.c`
**Depends on**: None
**Reuses**: `generate_display_list`, `bitbilt_gu`, `clear_screen`
**Requirement**: DISP-02, DISP-03, DISP-04, DISP-05, DISP-07

**Done when**:
- [x] `SCALED_FIT_GU` (`4`) mapeia para `408×272` (`dx = 36`, `dy = 0`)
- [x] `SCALED_FULL_16_9` (`5`) mapeia para `480×272` (`dx = 0`, `dy = 0`)
- [x] Valores fora de `0..5` em `option_screen_scale` caem em `SCALED_X15_GU`
- [x] Build gate passa: `scripts/build-psp.ps1` com exit code `0`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(video): adiciona modos Fit GU e 16:9 GU via display list`

---

### T2: Expor `Fit GU` e `16:9 GU` em `scale_options[]` no menu de opções

**What**: Expandir `scale_options[]` em `source/src/gui.c` (linhas ~1186 e ~1811) de 4 para 6 opções incluindo `"Fit GU"` e `"16:9 GU"`, preservando persistência em `tempgba.cfg`.
**Where**: `source/src/gui.c`
**Depends on**: T1
**Reuses**: `STRING_SELECTION_OPTION`, `emulator_options[]`, `save_config_file`, `load_config_file`
**Requirement**: DISP-01, DISP-05, DISP-06

**Done when**:
- [x] Seletor de escala em Settings cicla entre `100% GU`, `150% GU`, `150% SW`, `User GU`, `Fit GU` e `16:9 GU`
- [x] `16:9 GU` e `Fit GU` persistem em `tempgba.cfg`
- [x] Build gate passa: `scripts/build-psp.ps1` com exit code `0`

**Tests**: none
**Gate**: build
**Commit**: `feat(gui): expoe opcoes Fit GU e 16:9 GU no menu de video`

---

### T3: Validar geometria com teste unitário C e verificar `EBOOT.PBP`

**What**: Criar e rodar teste unitário C determinístico para o cálculo de viewport `(dx, dy, dw, dh)` de todos os modos (`0..5` + fallback) e executar verificação final no build PSP / PPSSPP.
**Where**: `.specs/features/fullscreen-16-9/validation.md`
**Depends on**: T2
**Reuses**: `scripts/build-psp.ps1`, `scripts/run-ppsspp.ps1`
**Requirement**: DISP-01, DISP-02, DISP-03, DISP-04, DISP-05, DISP-06, DISP-07

**Done when**:
- [x] Teste unitário C compila com `gcc -Wall -Wextra -Werror` e passa todos os cenários
- [x] `validate_state.py fullscreen-16-9` passa com `0 error(s)`

**Tests**: unit
**Gate**: full
**Commit**: `docs(spec): valida fullscreen-16-9 com evidencia de testes e build`
