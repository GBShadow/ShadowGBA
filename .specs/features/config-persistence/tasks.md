# ShadowGBA Config Persistence & Scale Fix Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/config-persistence/design.md`
**Status**: In Progress

---

## Test Coverage Matrix

> Generated from codebase (`source/src/gui.c`, `scripts/build-psp.ps1`, host tests in prior PRs) and spec - confirm before Execute.

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Config UI & Serialization (`source/src/gui.c`) | none | Build gate Docker + validação manual salvar/reiniciar/carregar no PPSSPP (`31`/`32`/`40` words e `option_screen_scale` `4`/`5`) | `source/src/gui.c` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Validation Report (`.specs/features/config-persistence/validation.md`) | none | Evidência `file:line` + `validate_state.py config-persistence` | `.specs/features/config-persistence/validation.md` | `python <skill-dir>/scripts/validate_state.py config-persistence` |

## Gate Check Commands

> Generated from codebase - confirm before Execute.

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` + teste PPSSPP + `validate_state.py config-persistence` |

---

## Execution Plan

### Phase 1: Config Layout & Scale Fix

```
T1 → T2 → T3
```

---

## Task Breakdown

### T1: Expandir `tempgba.cfg` para 40 words e corrigir `option_screen_scale % 6`

**What**: Definir `GPSP_AUTOSAVE_CONFIG_NUM = 32` e `GPSP_CONFIG_NUM = 40`, serializar/restaurar índices `32..39` com clamp e efeitos colaterais (`solar_set_level`, `adhoc_log_set_level`, `rewind_apply_mode`), aceitar arquivos de `31`/`32`/`40` words, e corrigir `file_options[0] % 4` → `% 6` em `load_game_config_file()` e `load_config_file()`.
**Where**: `source/src/gui.c`
**Depends on**: None
**Reuses**: `clamp_autosave_index`, `speed_ctrl_clamp_mode`, `speed_ctrl_clamp_frameskip`, `rewind_apply_mode`
**Requirement**: CFG-01, CFG-02, CFG-03, CFG-04, CFG-05, CFG-06

**Done when**:
- [x] `GPSP_CONFIG_NUM` vale `40`, `GPSP_AUTOSAVE_CONFIG_NUM` vale `32` e `GPSP_LEGACY_CONFIG_NUM` vale `31`
- [x] `load_config_file()` e `load_game_config_file()` usam `file_options[0] % 6`
- [x] `load_config_file()` aceita `124`, `128` e `160` bytes e chama `solar_set_level()`, `adhoc_log_set_level()` e `rewind_apply_mode()` quando `file_size == 160`
- [x] `scripts/build-psp.ps1` passa com exit code `0` sem novos warnings em `gui.c`

**Tests**: none
**Gate**: quick
**Commit**: `feat(config): persiste novas opcoes em tempgba.cfg e corrige scale % 6`

---

### T2: Verificar build PSP e ciclo salvar/carregar no PPSSPP

**What**: Confirmar build Docker de `source/EBOOT.PBP`, checar persistência dos 8 novos campos (`32..39`) e dos modos `Fit GU` (`4`) e `16:9 GU` (`5`), além de leitura segura de `tempgba.cfg` legado (`124`/`128` B) ou inválido.
**Where**: `source/src/gui.c`
**Depends on**: T1
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: CFG-02, CFG-03, CFG-04, CFG-05, CFG-06

**Done when**:
- [ ] Ciclo salvar → fechar → reabrir no PPSSPP preserva `option_screen_scale = 4/5` e índices `32..39`
- [ ] Arquivo `tempgba.cfg` de tamanho inválido não causa crash e mantém defaults
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: full
**Commit**: `test(config): valida persistencia de 40 words e escala GU`

---

### T3: Registrar relatório de validação

**What**: Preencher `.specs/features/config-persistence/validation.md` com veredicto `PASS`, evidências `file:line` e saída do build/teste.
**Where**: `.specs/features/config-persistence/validation.md`
**Depends on**: T2
**Reuses**: `validate_state.py`
**Requirement**: CFG-01, CFG-02, CFG-03, CFG-04, CFG-05, CFG-06

**Done when**:
- [ ] `validate_state.py config-persistence` retorna `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(spec): registra validacao de config-persistence`

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: Expandir `tempgba.cfg` e corrigir `% 6` | 1 arquivo (`gui.c`) | ✅ Granular |
| T2: Verificar build e persistência | 1 validação focalizada | ✅ Granular |
| T3: Registrar `validation.md` | 1 artefato | ✅ Granular |

## Diagram-Definition Cross-Check

| Task | Depends On (task body) | Diagram Shows | Status |
| --- | --- | --- | --- |
| T1 | None | raiz | ✅ Match |
| T2 | T1 | T1 → T2 | ✅ Match |
| T3 | T2 | T2 → T3 | ✅ Match |

## Test Co-location Validation

| Task | Code Layer Created/Modified | Matrix Requires | Task Says | Status |
| --- | --- | --- | --- | --- |
| T1 | Config UI & Serialization (`gui.c`) | none | none | ✅ OK |
| T2 | Config UI & Serialization (`gui.c`) | none | none | ✅ OK |
| T3 | Validation Report | none | none | ✅ OK |
