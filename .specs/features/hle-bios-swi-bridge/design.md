# ShadowGBA HLE BIOS Direct SWI Bridge Design

**Spec**: `.specs/features/hle-bios-swi-bridge/spec.md`
**Status**: Draft

---

## Architecture Overview

Atualmente `arm_swi()` (`source/src/mips_emit.h:2570`) e `thumb_swi()` (`source/src/mips_emit.h:2639`) sempre chamam `execute_swi` (`source/src/mips_stub.S:3206`) e saltam para `0x00000008`. Para ligar `hle_bios_exec_swi()` (`source/src/memory.c:3693`) sem quebrar a BIOS externa `gba_bios.bin` nem o contrato de `block_exits[]`, propomos um **trampolim condicional em runtime** (`execute_swi_hle`) em `mips_stub.S` combinado com correção de `hb_halt()` em `memory.c`.

```mermaid
flowchart TD
    A["arm_swi() / thumb_swi()"] --> B["bios_read_protect = 0xe3a02004; cycle_count += 2"]
    B --> C{"hle_bios_is_active()?"}
    C -->|0 (gba_bios.bin)| D["execute_swi(next_pc) -> 0x00000008 (legado)"]
    C -->|1 (HLE BIOS)| E["execute_swi_hle(next_pc, swi_num)"]
    E --> F["save_registers_0/1 -> jal hle_bios_exec_swi(swi_num)"]
    F --> G{"reg[CPU_HALT_STATE] != CPU_ACTIVE?"}
    G -->|Sim (SWI 02/04/05)| H["sw next_pc, REG_PC; jal update_gba"]
    G -->|Não| I["restore_registers_0/1"]
    H --> I
    I --> J["Retorna via SUPERVISOR_LR -> 0x00000008 (movs pc, lr) ou salto direto"]
```

---

## Approach Exploration (Complex)

1. **Recomendada — Trampolim `execute_swi_hle(next_pc, swi_num)` em `mips_stub.S` (runtime check + `movs pc, lr` ou retorno direto):**
   - Prós: Funciona mesmo se `option_bios_mode` mudar; preserva `execute_swi` legado 100% intacto; `save_registers_0/1` e `restore_registers_0/1` reutilizam o contrato exato de `mips_stub.S:183-236`.
   - Contras: Exige cuidado com `$ra`, `$16`, `$17`, `$gp`, e `reg[CPU_HALT_STATE]` em assembly MIPS.
   - Nota de retorno: **Opção A** mantém `SUPERVISOR_LR = next_pc`, `SUPERVISOR_SPSR = CPSR`, modo supervisor `0x93` e salta para `0x00000008` (`movs pc, lr`) — preserva `block_exits[block_exit_position]` sem tocar no formato de saída de bloco! **Opção B** salta direto para `next_pc` sem passar por `0x08` (mais rápido, evita 1 salto extra, porém exige ajustar `block_exits` e checar `CHANGED_PC_STATUS`). Vamos detalhar e implementar a **Opção A** primeiro (menor risco no dynarec) com flag de otimização futura se necessário!
2. **Alternativa — Ramificação em translation-time (`if (hle_bios_is_active())` em `mips_emit.h`):**
   - Prós: Zero branch runtime quando BIOS externa está ativa.
   - Contras: Se o usuário alternar `BIOS mode` sem limpar cache de tradução, blocos antigos ficam obsoletos; ainda exige o mesmo trampolim assembly.

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `hle_bios_is_active()` | `source/src/hle_bios.c:29` | Gate de runtime para modo HLE |
| `hle_bios_exec_swi(u8 swi_num)` | `source/src/memory.c:3693` | Despachante C já pronto |
| `hle_bios_install_vectors()` | `source/src/hle_bios.c:39` | `0x08` já contém `0xE1B0F00E` (`movs pc, lr`) |
| `save_registers_0/1` / `restore_registers_0/1` | `source/src/mips_stub.S:183-236` | Preserva `$3..$15`, `$18`, `$24`, `$25`, `$28`, `$30` |
| `update_gba` | `source/src/main.c:480` | Processa `reg[CPU_HALT_STATE] == CPU_HALT` |

---

## Components

### 1. Correção de `hb_halt()` (`source/src/memory.c`)
- Atualizar `hb_halt(void *c, uint32_t irq_mask, int discard_old)`:
  - Se `discard_old != 0`, executar `pIO_REG(REG_IF) &= (u16)~irq_mask;`.
  - Gravar `pIO_REG(REG_HALTCNT) = 0;`.
  - Se `discard_old != 0 || ((pIO_REG(REG_IE) & pIO_REG(REG_IF) & irq_mask) == 0)`, definir `reg[CPU_HALT_STATE] = CPU_HALT;`.
  - Extrair helper testável em host (ou teste via mock de `pIO_REG`/`reg`) para validar ambos os ramos (`discard_old = 0/1`, IRQ já pendente vs não pendente).

### 2. Trampolim `execute_swi_hle` (`source/src/mips_stub.S`)
- Assinatura MIPS a partir do dynarec: `$4 = next_pc`, `$5 = swi_num`.
- Fluxo:
  1. Salvar `SUPERVISOR_LR = $4`, `SUPERVISOR_SPSR = collapsed CPSR`, setar CPSR supervisor `0x93`, `$4 = 3`, `save_registers_0/1`, `jal set_cpu_mode`.
  2. Chamar `jal hle_bios_is_active` (ou checar `g_hle_active` antes de entrar em `hle_bios_exec_swi`).
  3. Se ativo: passar `swi_num` (salvo na stack!) em `$4` e chamar `jal hle_bios_exec_swi`.
  4. Checar `lw $1, CPU_HALT_STATE($16)`: se `!= 0`, chamar `update_gba` com `$4 = SUPERVISOR_LR` (atualizando `EXECUTE_CYCLES` / `CHANGED_PC_STATUS` conforme convenção de `mips_stub.S:3275-3292`!).
  5. Pop `$ra`, `restore_registers_0/1`, `jr $ra`.

### 3. Emissão em `arm_swi()` e `thumb_swi()` (`source/src/mips_emit.h`)
- Em `arm_swi()`: carregar `$5 = (opcode >> 16) & 0xFF` (`ori`/`addiu`), `$4 = pc + 4`, chamar `execute_swi_hle` em vez de `execute_swi` (mantendo `generate_branch_no_cycle_update(arm, ...)` e `bios_read_protect = 0xe3a02004`).
- Em `thumb_swi()`: carregar `$5 = opcode & 0xFF`, `$4 = pc + 2`, chamar `execute_swi_hle`.
- **Atenção ao delay slot**: não usar `generate_function_call_swap_delay` se o load de `$5` ocupar instrução própria; usar `generate_function_call(execute_swi_hle)` ou verificar exatamente qual instrução precede a macro!

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| SWI não implementado (`0x13` Huffman, etc.) | `hb_unimpl()` loga uma única vez via bitmap 256 bits e retorna sem erro | Jogo continua sem spam de log |
| `SWI >= 0xF9` (debug VBA) | `break;` mantido em `arm_swi()`/`thumb_swi()` | Compatibilidade preservada |
| `gba_bios.bin` externo carregado | `hle_bios_is_active()` retorna `0`, cai direto no fluxo supervisor legado | Zero regressão no modo External |
| `VBlankIntrWait` (`SWI 0x05`) com VBlank pendente | `hb_halt` limpa `IF` (`discard_old = 1`) e entra em `CPU_HALT` até próximo VBlank | Pacing estável em 60 Hz |

---

## Risks & Concerns

| Concern | Location (`file:line`) | Impact | Mitigation |
| --- | --- | --- | --- |
| `execute_swi` atual usa `generate_function_call_swap_delay` | `source/src/mips_emit.h:2584,2652` | Trocar a chamada sem ajustar o delay slot corromperia o load de `$4` ou `$5` | Emitir `mips_emit_addiu(reg_a1, reg_zero, swi_num)` + `generate_load_pc(reg_a0, next_pc)` + `generate_function_call(execute_swi_hle)` (sem swap de delay slot) |
| Mutação de `r0..r3` durante `hle_bios_exec_swi` em modo Supervisor | `source/src/mips_stub.S:3227` | Em modo Supervisor, `r0..r12` são compartilhados com User mode, exceto `r13`/`r14` banked; `restore_registers_0/1` restaura os novos valores em `$3/$7/$8/$9` | `r0..r3` funcionam corretamente; `0x08` (`movs pc, lr`) restaura `r13`/`r14` e `CPSR` de User mode! **Atenção:** `hle_bios_dispatch_swi()` não deve sobrescrever `reg[13]`/`reg[14]` |
| `hb_halt()` dentro de Supervisor mode com `IRQ` desabilitado (`CPSR = 0x93`) | `source/src/mips_stub.S:3221` | **CRÍTICO!** `execute_swi` seta bit `I` (`0x80`) em `CPSR`! Se `update_gba` rodar com IRQ mascarado, `IntrWait` poderia nunca acordar! | Em `execute_swi_hle`, limpar `CPU_HALT_STATE` via despertar em `main.c` (`IE & IF`) **ou** despachar `hle_bios_exec_swi` **antes** de mascarar IRQ / antes de entrar em `Supervisor` — verificar `main.c:466-505` durante a implementação e testar com ROM real sem `gba_bios.bin`! |
| Coerência de `reg[CHANGED_PC_STATUS]` após `update_gba` | `source/src/mips_stub.S:3278` | Se `update_gba` disparar IRQ durante `CPU_HALT`, o `PC` pode mudar para `0x18` | Inspecionar `main.c:466-510` na T1 antes de codar `execute_swi_hle` |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| Opção A (`execute_swi_hle` preservando `0x08 movs pc, lr`) vs Opção B (skip `0x08`) | Opção A | Mantém intacto `block_exits[block_exit_position]` no dynarec e isola o risco de `branch_target` |
| Runtime check via `hle_bios_is_active()` | Sim | Custo negligenciável em `SWI` comparado ao ganho de segurança ao alternar `BIOS mode` |
