# ShadowGBA HLE BIOS Direct SWI Bridge Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/hle-bios-swi-bridge/design.md`
**Status**: In Progress

---

## Test Coverage Matrix

> Generated from codebase (`source/src/memory.c`, `source/src/mips_stub.S`, `source/src/mips_emit.h`, `source/src/hle_bios.c`) and spec - confirm before Execute.

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| HLE BIOS Halt & Dispatch (`source/src/memory.c`, `source/src/hle_bios.c`) | unit | `hb_halt` com `discard_old = 0/1`, IRQ pendente vs futura, `hb_unimpl` sem spam duplicado e SWIs `0x00..0x15` | `source/src/hle_bios.*` | `gcc -Wall -Wextra -Werror` |
| MIPS Dynarec & Trampoline (`source/src/mips_stub.S`, `source/src/mips_emit.h`) | none | Build gate Docker + smoke test em PPSSPP com `BIOS mode = HLE` (sem `gba_bios.bin`) e `External` | `source/src/mips_*` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Validation Report | none | Evidência `file:line` + `validate_state.py hle-bios-swi-bridge` | `.specs/features/hle-bios-swi-bridge/validation.md` | `python <skill-dir>/scripts/validate_state.py hle-bios-swi-bridge` |

## Gate Check Commands

> Generated from codebase - confirm before Execute.

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Unit | Após `T1` | `gcc -Wall -Wextra -Werror` (teste host de `hle_bios.c` + lógica de halt) |
| Quick | Após `T2` / `T3` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `scripts/build-psp.ps1` + teste unitário host + PPSSPP (`HLE` e `External`) + `validate_state.py hle-bios-swi-bridge` |

---

## Execution Plan

### Phase 1: Halt Semantics & MIPS SWI Bridge

```
T1 → T2 → T3 → T4 → T5
```

---

## Task Breakdown

### T1: Corrigir semântica de `hb_halt()` e validar em teste unitário host

**What**: Atualizar `hb_halt()` em `source/src/memory.c` para aplicar `discard_old` em `REG_IF`, gravar `REG_HALTCNT = 0` e setar `reg[CPU_HALT_STATE] = CPU_HALT` quando a IRQ solicitada não estiver pendente; cobrir em teste host com `gcc -Wall -Wextra -Werror`.
**Where**: `source/src/memory.c`
**Depends on**: None
**Reuses**: `hle_bios_dispatch_swi`, `hb_unimpl`, `pIO_REG`, `CPU_HALT`
**Requirement**: BSW-06, BSW-07

**Done when**:
- [x] `hb_halt()` define `reg[CPU_HALT_STATE] = CPU_HALT` corretamente nos casos `discard_old = 0/1`
- [x] Teste host compila com `gcc -Wall -Wextra -Werror` e passa todos os casos (`Halt`, `IntrWait`, `VBlankIntrWait`, `hb_unimpl`)

**Tests**: unit
**Gate**: unit
**Commit**: `fix(bios): corrige estado CPU_HALT em hb_halt para SWIs HLE`

---

### T2: Implementar trampolim `execute_swi_hle` em `mips_stub.S`

**What**: Criar `.global execute_swi_hle` em `source/src/mips_stub.S` recebendo `$4 = next_pc` e `$5 = swi_num`, verificando `hle_bios_is_active()`, invocando `hle_bios_exec_swi(swi_num)` com `save_registers_0/1` e `restore_registers_0/1`, e tratando `CPU_HALT_STATE` sem mascarar o despertar por IRQ (`CPSR = 0x93`).
**Where**: `source/src/mips_stub.S`
**Depends on**: T1
**Reuses**: `execute_swi`, `save_registers_0/1`, `restore_registers_0/1`, `hle_bios_is_active`, `hle_bios_exec_swi`
**Requirement**: BSW-01, BSW-02, BSW-03

**Done when**:
- [x] Caminho `hle_bios_is_active() == 0` executa o fluxo supervisor legado inalterado
- [x] Caminho `hle_bios_is_active() == 1` invoca `hle_bios_exec_swi(swi_num)` preservando `$ra`, `$16`, `$17`, `$gp` e despertando de `CPU_HALT` corretamente
- [x] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(dynarec): adiciona trampolim execute_swi_hle em mips_stub.S`

---

### T3: Ligar `arm_swi()` e `thumb_swi()` a `execute_swi_hle` em `mips_emit.h`

**What**: Declarar `void execute_swi_hle(u32 pc, u32 swi_num);`, carregar `reg_a1` (`$5`) com `(opcode >> 16) & 0xFF` em ARM e `opcode & 0xFF` em Thumb, carregar `reg_a0` com `pc + 4` / `pc + 2` e emitir `generate_function_call(execute_swi_hle)` (sem swap inseguro de delay slot), preservando `bios_read_protect = 0xe3a02004` e filtro `>= 0xF9`.
**Where**: `source/src/mips_emit.h`
**Depends on**: T2
**Reuses**: `generate_load_pc`, `generate_function_call`, `generate_branch_no_cycle_update`
**Requirement**: BSW-01, BSW-02, BSW-03, BSW-04, BSW-05

**Done when**:
- [x] `arm_swi()` e `thumb_swi()` passam `swi_num` correto em `reg_a1` e `next_pc` em `reg_a0`
- [x] SWIs `>= 0xF9` continuam ignorados e `bios_read_protect` permanece `0xe3a02004`
- [x] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(dynarec): conecta arm_swi e thumb_swi ao despachante HLE BIOS`

---

### T4: Smoke test em PPSSPP (`BIOS mode = HLE` e `External`)

**What**: Validar ROM rodando no PPSSPP com `BIOS mode = HLE` (sem `gba_bios.bin`) exercitando SWIs de `Div`/`CpuSet`/`LZ77`/`VBlankIntrWait`, e confirmar zero regressão com `BIOS mode = External`.
**Where**: `source/src/hle_bios.c`
**Depends on**: T3
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: BSW-01, BSW-02, BSW-03, BSW-06, BSW-07

**Done when**:
- [ ] ROM inicia e roda frames estáveis em `BIOS mode = HLE` sem hang em `VBlankIntrWait`
- [ ] `BIOS mode = External` continua funcionando normalmente

**Tests**: unit
**Gate**: full
**Commit**: `test(bios): valida ponte SWI HLE e modo External no PPSSPP`

---

### T5: Registrar relatório de validação

**What**: Preencher `.specs/features/hle-bios-swi-bridge/validation.md` com veredicto `PASS`, evidências `file:line`, resultado do teste host e resultado do smoke test PPSSPP.
**Where**: `.specs/features/hle-bios-swi-bridge/validation.md`
**Depends on**: T4
**Reuses**: `validate_state.py`
**Requirement**: BSW-01, BSW-02, BSW-03, BSW-04, BSW-05, BSW-06, BSW-07

**Done when**:
- [ ] `validate_state.py hle-bios-swi-bridge` retorna `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(spec): registra validacao de hle-bios-swi-bridge`

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: `hb_halt()` + teste host | 1 arquivo (`memory.c`) | ✅ Granular |
| T2: `execute_swi_hle` | 1 arquivo (`mips_stub.S`) | ✅ Granular |
| T3: `arm_swi()` / `thumb_swi()` | 1 arquivo (`mips_emit.h`) | ✅ Granular |
| T4: Smoke test PPSSPP | 1 validação focalizada | ✅ Granular |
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
| T1 | HLE BIOS Halt & Dispatch (`memory.c`) | unit | unit | ✅ OK |
| T2 | MIPS Dynarec & Trampoline (`mips_stub.S`) | none | none | ✅ OK |
| T3 | MIPS Dynarec & Trampoline (`mips_emit.h`) | none | none | ✅ OK |
| T4 | HLE BIOS Halt & Dispatch (`hle_bios.c`) | unit | unit | ✅ OK |
| T5 | Validation Report | none | none | ✅ OK |
