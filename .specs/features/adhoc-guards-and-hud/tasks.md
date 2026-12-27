# ShadowGBA Ad-Hoc Guards, Indicator, Heap & Hot-Path Flags Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/adhoc-guards-and-hud/design.md`
**Status**: In Progress

---

## Test Coverage Matrix

> Generated from codebase (`source/src/gui.c`, `source/src/input.c`, `source/src/main.c`, `source/Makefile`) and spec - confirm before Execute.

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Ad-Hoc Guards & Badges (`gui.c`, `input.c`, `main.c`) | none | Build gate Docker + teste em duas instâncias PPSSPP confirmando `[LINK ON]`, `LINK ON [NO RWD/FF]`, `MEM:` e bloqueio Rewind/FF | `source/src/*.c` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Build Flags (`source/Makefile`) | none | Build gate Docker confirmando `-O3` em `video.o`, `sound.o` e `speed_ctrl.o` | `source/Makefile` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Validation Report | none | Evidência `file:line` + `validate_state.py adhoc-guards-and-hud` | `.specs/features/adhoc-guards-and-hud/validation.md` | `python <skill-dir>/scripts/validate_state.py adhoc-guards-and-hud` |

## Gate Check Commands

> Generated from codebase - confirm before Execute.

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após cada tarefa em `source/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` + teste 2× PPSSPP + `validate_state.py adhoc-guards-and-hud` |

---

## Execution Plan

### Phase 1: Guards, Indicator & Build Flags

```
T1 → T2 → T3 → T4 → T5
```

---

## Task Breakdown

### T1: Bloquear Rewind e adicionar badges `[LINK ON]` e `MEM:` em `gui.c`

**What**: Integrar `adhoc_link_is_connected()` em `rewind_apply_mode()`, `rewind_step_now()`, `rewind_tick()` e `menu_rewind_step()` (popup `"Rewind disabled in Ad-Hoc"`), renderizar `[LINK ON]` em gameplay quando `Debug Overlay = Off`, `MEM:%luK` quando `On`, e `LINK ON [NO RWD/FF]` em `submenu_main()`.
**Where**: `source/src/gui.c`
**Depends on**: None
**Reuses**: `adhoc_link_is_connected`, `pixel_fill_rect`, `pixel_draw_rect`, `print_string`, `sceKernelTotalFreeMemSize`
**Requirement**: LKG-01, LKG-02, LKG-03, LKG-06, LKG-07, LKG-08

**Done when**:
- [x] Rewind fica desligado/liberado e exibe popup quando `adhoc_link_is_connected()` for verdadeiro
- [x] `[LINK ON]`, `LINK ON [NO RWD/FF]` e `MEM:%luK` são desenhados conforme estado do overlay
- [x] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(adhoc): bloqueia rewind e adiciona indicador LINK ON e telemetria MEM`

---

### T2: Bloquear toggle de Fast-Forward em `input.c`

**What**: Em `case BUTTON_ID_FASTFORWARD`, forçar `synchronize_flag = 1` e retornar `0` enquanto `adhoc_link_is_connected()`.
**Where**: `source/src/input.c`
**Depends on**: T1
**Reuses**: `adhoc_link_is_connected`
**Requirement**: LKG-04

**Done when**:
- [x] Pressionar `BUTTON_ID_FASTFORWARD` conectado mantém `synchronize_flag = 1`
- [x] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(input): bloqueia botao fast-forward durante Ad-Hoc`

---

### T3: Forçar `synchronize_flag = 1` em Ad-Hoc e aumentar heap em `main.c`

**What**: Ajustar `PSP_HEAP_SIZE_KB(-1536)` e garantir `if (adhoc_link_is_connected() && !synchronize_flag) synchronize_flag = 1;` dentro de `synchronize()`.
**Where**: `source/src/main.c`
**Depends on**: T2
**Reuses**: `adhoc_link_is_connected`, `speed_ctrl_is_turbo_allowed`
**Requirement**: LKG-05, LKG-09

**Done when**:
- [x] `PSP_HEAP_SIZE_KB(-1536)` aplicado em `source/src/main.c:32`
- [x] Turbo ativo antes da conexão é desligado no primeiro frame conectado
- [x] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `perf(main): amplia reserva de heap e trava fast-forward no loop Ad-Hoc`

---

### T4: Habilitar `-O3` para módulos hot-path no `Makefile`

**What**: Adicionar `video.o sound.o speed_ctrl.o: CFLAGS += -O3` em `source/Makefile`.
**Where**: `source/Makefile`
**Depends on**: T3
**Reuses**: regras de build PSPSDK existentes
**Requirement**: LKG-10

**Done when**:
- [x] Log de `scripts/build-psp.ps1` confirma `-O3` apenas em `video.o`, `sound.o` e `speed_ctrl.o` e gera `source/EBOOT.PBP` com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `perf(build): habilita -O3 em video.o, sound.o e speed_ctrl.o`

---

### T5: Registrar relatório de validação

**What**: Preencher `.specs/features/adhoc-guards-and-hud/validation.md` com veredicto `PASS`, evidências `file:line`, resultado do build e teste em duas instâncias PPSSPP.
**Where**: `.specs/features/adhoc-guards-and-hud/validation.md`
**Depends on**: T4
**Reuses**: `validate_state.py`
**Requirement**: LKG-01, LKG-02, LKG-03, LKG-04, LKG-05, LKG-06, LKG-07, LKG-08, LKG-09, LKG-10

**Done when**:
- [ ] `validate_state.py adhoc-guards-and-hud` retorna `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(spec): registra validacao de adhoc-guards-and-hud`

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: Rewind guard + badges em `gui.c` | 1 arquivo (`gui.c`) | ✅ Granular |
| T2: Fast-Forward guard em `input.c` | 1 arquivo (`input.c`) | ✅ Granular |
| T3: Heap + loop guard em `main.c` | 1 arquivo (`main.c`) | ✅ Granular |
| T4: `-O3` em `source/Makefile` | 1 arquivo (`Makefile`) | ✅ Granular |
| T5: `validation.md` | 1 artefato | ✅ Granular |

## Diagram-Definition Cross-Check

| Task | Depends On (task body) | Diagram Shows | Status |
| --- | --- | --- | --- |
| T1 | None | raiz | ✅ Match |
| T2 | T1 | T1 → T2 | ✅ Match |
| T3 | T2 | T2 → T3 | ✅ Match |
| T4 | T3 | T3 → T4 | ✅ Match |
| T5 | T4 | T4 → T5 | ✅ Match |

## Test Co-location Validation

| Task | Code Layer Created/Modified | Matrix Requires | Task Says | Status |
| --- | --- | --- | --- | --- |
| T1 | Ad-Hoc Guards & Badges (`gui.c`) | none | none | ✅ OK |
| T2 | Ad-Hoc Guards & Badges (`input.c`) | none | none | ✅ OK |
| T3 | Ad-Hoc Guards & Badges (`main.c`) | none | none | ✅ OK |
| T4 | Build Flags (`Makefile`) | none | none | ✅ OK |
| T5 | Validation Report | none | none | ✅ OK |
