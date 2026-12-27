# ShadowGBA Optional Rewind Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/rewind/design.md`
**Status**: Draft

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Rewind Ring Buffer (`rewind.{h,c}`) | unit | LIFO, eviction por bytes e slots, corrupção `zlib`, `clear`, OOM | `source/src/rewind.*` | `gcc -Wall -Wextra -Werror` |
| Emulator Hooks (`memory.c`, `main.c`, `gui.c`) | none | Build gate Docker + medição RAM/FPS no PPSSPP/PSP | `source/src/memory.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Unit | Após `T1` | `gcc -Wall -Wextra -Werror` |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `scripts/build-psp.ps1` + teste unitário C + `validate_state.py rewind` |

---

## Execution Plan

```
T1 → T2 → T3 → T4
```

## Task Breakdown

### T1: Implementar `rewind.{h,c}` (ring buffer comprimido `zlib`)

**What**: Criar `source/src/rewind.h` e `source/src/rewind.c` com pool fixo configurável (`2 MB`, até `12` slots), compressão `Z_BEST_SPEED`, LIFO, eviction, `clear`, `shutdown` e `rewind_get_stats()`.
**Where**: `source/src/rewind.c`
**Depends on**: None
**Reuses**: `source/src/zlib/zlib.h`
**Requirement**: RWD-01, RWD-02, RWD-03, RWD-04, RWD-05

**Done when**:
- [ ] `test_rewind.c` compila com `gcc -Wall -Wextra -Werror` e passa LIFO, eviction, corrupção, `clear` e limite de `2 MB`

**Tests**: unit
**Gate**: unit
**Commit**: `feat(rewind): adiciona ring buffer comprimido com orcamento de RAM`

---

### T2: Expor snapshot/restore em RAM em `memory.c`

**What**: Adicionar `memory_capture_raw_savestate()` e `memory_restore_raw_savestate()` em `source/src/memory.c` reaproveitando `SAVESTATE_BLOCK` sem I/O em disco.
**Where**: `source/src/memory.c`
**Depends on**: T1
**Reuses**: `SAVESTATE_BLOCK`, `clear_metadata_area`
**Requirement**: RWD-07, RWD-08

**Done when**:
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(memory): adiciona captura e restore de savestate em RAM`

---

### T3: Integrar loop/atalho em `main.c` e UI em `gui.c`

**What**: Adicionar `Rewind: Off / 1s / 2s` em `emulator_options[]`, `Rewind step` em `main_options[]`, captura periódica (`60`/`120` frames) desativada quando `adhoc_link_is_connected()`, atalho `L + Select` e limpeza em `reset_gba()`/`load_state()`.
**Where**: `source/src/gui.c`
**Depends on**: T2
**Reuses**: `adhoc_link_is_connected`, `get_pad_input`, `rewind_push`, `rewind_pop`
**Requirement**: RWD-06, RWD-07, RWD-08, RWD-09

**Done when**:
- [ ] `Rewind = Off` aloca zero memória extra e não impacta gameplay
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(gui,main): integra opcoes, atalho e guarda Ad-Hoc do rewind`

---

### T4: Validar build, testes e registrar evidências

**What**: Rodar testes unitários C, build PSP Docker e criar `.specs/features/rewind/validation.md`.
**Where**: `.specs/features/rewind/validation.md`
**Depends on**: T3
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: RWD-01, RWD-02, RWD-03, RWD-04, RWD-05, RWD-06, RWD-07, RWD-08, RWD-09

**Done when**:
- [ ] `validate_state.py rewind` passa com `0 error(s)`

**Tests**: unit
**Gate**: full
**Commit**: `docs(spec): registra validacao de rewind`
