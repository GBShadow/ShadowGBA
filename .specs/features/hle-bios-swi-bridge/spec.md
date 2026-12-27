# ShadowGBA HLE BIOS Direct SWI Bridge Specification

## Problem Statement

A implementação clean-room `hle_bios_exec_swi()` (`source/src/memory.c:3693`) existe e passou em testes unitários host (PR #10), porém ainda não é chamada pelo emulador: `arm_swi()` e `thumb_swi()` (`source/src/mips_emit.h:2570,2639`) sempre chamam `execute_swi` (`source/src/mips_stub.S:3206`) e saltam para o vetor `0x00000008`, onde a BIOS HLE atualmente possui apenas `movs pc, lr` (`source/src/hle_bios.c:48`). Além disso, `hb_halt()` (`source/src/memory.c:3680-3685`) escreve apenas `pIO_REG(REG_HALTCNT) = 0` sem ajustar `reg[CPU_HALT_STATE] = CPU_HALT`, o que impediria `Halt` / `IntrWait` / `VBlankIntrWait` de suspender a CPU corretamente quando a ponte for ligada.

## Goals

- [ ] Ligar `arm_swi()` (`source/src/mips_emit.h:2570`) e `thumb_swi()` (`source/src/mips_emit.h:2639`) ao despachante C `hle_bios_exec_swi(swi_num)` **exclusivamente** quando `hle_bios_is_active()` for verdadeiro, preservando `100%` intacto o caminho de execução da BIOS externa `gba_bios.bin`.
- [ ] Corrigir `hb_halt()` em `source/src/memory.c` para transicionar `reg[CPU_HALT_STATE] = CPU_HALT` (e limpar/preservar `REG_IF` conforme `discard_old`), permitindo que `SWI 0x02`, `0x04` e `0x05` funcionem de verdade em jogos sem `gba_bios.bin`.
- [ ] Garantir integridade de registradores MIPS em cache (`save_registers_0/1` / `restore_registers_0/1`), `bios_read_protect = 0xe3a02004`, ignorar SWIs de debug VBA (`>= 0xF9`), e logar cada SWI não implementado apenas uma vez via bitmap de 256 bits.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Novos algoritmos de SWI (ex.: `Huffman` `0x13`, `Diff8bit/16bitUnFilter`, `SoundBias`, `MidiKey2Freq`) | Fora do escopo da ponte; SWIs ausentes continuam registrados uma única vez via `hb_unimpl()`. |
| Modificar execução quando `gba_bios.bin` externo está ativo | Caminho externo já funciona e deve permanecer 100% idêntico. |
| Animação de boot da BIOS oficial Nintendo | Escopo proibido por motivos legais (apenas código clean-room conforme GBATEK). |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Despacho condicional em runtime vs translation-time | Despachar em **runtime** dentro de `execute_swi_hle` (ou checando `hle_bios_is_active()` no trampolim MIPS em `mips_stub.S`) — ou na tradução com invalidação garantida ao trocar `BIOS mode`. | Decisão padrão recomendada: **translation-time** só se `BIOS mode` sempre recarregar a ROM (limpando o cache do dynarec); caso contrário, **runtime check** garante segurança absoluta. A arquitetura detalhada ficará em `design.md`. | y |
| Comportamento de `SWI 0x04` (`IntrWait`) / `0x05` (`VBlankIntrWait`) | Ao entrar em HLE halt, definir `reg[CPU_HALT_STATE] = CPU_HALT` e sinalizar atualização de ciclos (`EXECUTE_CYCLES`) / `update_gba` para avançar até a próxima IRQ habilitada em `IE & IF`. | Evita loop ocupado de 100% CPU e sincroniza corretamente o ritmo de frames (`VBlank`). | y |
| Retorno após `hle_bios_exec_swi()` | Se `hle_bios_exec_swi()` tratar o SWI sem erro, avançar para `pc + 4` (ARM) ou `pc + 2` (Thumb) sem entrar em Supervisor mode (ou manter retorno via `SUPERVISOR_LR` + vetor `0x08 movs pc, lr`, preservando `block_exits`). | Manter `SUPERVISOR_LR` + retorno via `0x08` reduz risco no dynarec porque preserva `block_exits[block_exit_position]`; avaliado em `design.md`. | y |
| Proteção de leitura de BIOS | Preservar `bios_read_protect = 0xe3a02004;` em `arm_swi()` e `thumb_swi()` no modo HLE. | Jogos que leem o endereço de BIOS após SWI esperam esse valor (comportamento GBATEK). | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** Extrair `swi_num` com `(opcode >> 16) & 0xFF` em ARM e `opcode & 0xFF` em Thumb; ignorar `swi_num >= 0xF9` (debug console VBA), preservando exatamente o comportamento atual de `mips_emit.h:2577,2645`.
- **Failure / partial-failure states:** IF `hle_bios_exec_swi()` receber um SWI não implementado THEN logar aviso único via `hb_unimpl()` (`adhoc_log_write`) sem travar a CPU nem abortar a ROM.
- **State-transition integrity:** Salvar todos os registradores MIPS em cache (`save_registers_0/1`) antes da chamada C e restaurar (`restore_registers_0/1`) depois, preservando `$ra`, `$16` (`reg`), `$17` (ciclos) e flags `CPSR`/`NZCV`. Se `hb_halt()` colocar `reg[CPU_HALT_STATE] = CPU_HALT`, o loop principal (`main.c:480-501`) deve avançar até o despertar por IRQ e retornar para `next_pc`.
- **Concurrency / ordering:** SWIs executam sincronamente na thread de emulação; escrita em EWRAM/IWRAM/VRAM por `CpuSet`/`LZ77`/`RL` passa por `write_memory*`, mantendo a coerência de cache de tradução do dynarec.
- **Observability:** Cada SWI não implementado é logado uma vez (`"unimplemented SWI 0x%02X pc=0x%08X"`) usando o bitmap de 256 bits existente em `hle_bios.c`.
- **External-dependency failure:** Quando `option_bios_mode == External` e `gba_bios.bin` é carregado, `hle_bios_is_active()` retorna `0` e `execute_swi` segue exatamente o fluxo legado.
- **Idempotency / retry / duplicate handling:** Bitmap de 256 bits evita spam de log para SWIs não implementados chamados por frame; `hle_bios_reset()` limpa o bitmap ao carregar nova ROM.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `data lifecycle`): N/A because BIOS SWI dispatch is strictly local CPU emulation.

## User Stories

### P1: Despacho Direto de SWI para `hle_bios_exec_swi()` no Dynarec ⭐ MVP

**User Story**: As a PSP player without a dumped `gba_bios.bin`, I want ARM and Thumb `SWI` instructions to invoke ShadowGBA's clean-room HLE BIOS dispatcher so that homebrew and games relying on `Div`, `Sqrt`, `CpuSet`, `LZ77`, `RL`, and `VBlankIntrWait` run properly.

**Why P1**: Sem esta ponte, `hle_bios_exec_swi()` é código morto e jogos sem BIOS externa não recebem resultados reais de SWI.

**Acceptance Criteria**:

1. WHEN an ARM `SWI` with `((opcode >> 16) & 0xFF) < 0xF9` executes while `hle_bios_is_active()` is true THEN the dynarec SHALL save MIPS-cached registers, invoke `hle_bios_exec_swi(swi_num)` with `swi_num = (opcode >> 16) & 0xFF`, restore registers (reflecting mutated `r0..r3`/`r12`), and resume execution at `pc + 4`. <!-- complex -->
2. WHEN a Thumb `SWI` with `(opcode & 0xFF) < 0xF9` executes while `hle_bios_is_active()` is true THEN the dynarec SHALL save MIPS-cached registers, invoke `hle_bios_exec_swi(swi_num)` with `swi_num = opcode & 0xFF`, restore registers (reflecting mutated `r0..r3`/`r12`), and resume execution at `pc + 2`. <!-- complex -->
3. WHILE `hle_bios_is_active()` is false (external `gba_bios.bin` loaded) THEN `arm_swi()` and `thumb_swi()` SHALL execute the exact legacy `execute_swi` path into `0x00000008` without calling `hle_bios_exec_swi()`. <!-- state-driven -->
4. WHEN an ARM or Thumb `SWI` executes with `swi_num >= 0xF9` THEN the system SHALL keep skipping it as a VBA debug console instruction. <!-- event-driven -->
5. The system SHALL preserve `bios_read_protect = 0xe3a02004` when translating `arm_swi()` and `thumb_swi()`. <!-- ubiquitous -->

**Independent Test**: Compilar com `scripts/build-psp.ps1`, iniciar uma ROM de teste/jogo sem `gba_bios.bin` (forçando `BIOS mode = HLE`) no PPSSPP e confirmar execução estável de `Div`/`CpuSet`/`LZ77`/`VBlankIntrWait` sem travamento nem regressão no modo `External`.

### P1: Semântica Real de `Halt` / `IntrWait` / `VBlankIntrWait` em `hb_halt()` ⭐ MVP

**User Story**: As a PSP player running on HLE BIOS, I want `SWI 0x02`, `0x04`, and `0x05` to properly halt the CPU until the requested interrupt fires so that games sync to VBlank instead of busy-looping or freezing.

**Why P1**: `hb_halt()` atual (`source/src/memory.c:3680-3685`) apenas zera `pIO_REG(REG_HALTCNT)` e nunca altera `reg[CPU_HALT_STATE]`.

**Acceptance Criteria**:

1. WHEN `hb_halt(ctx, irq_mask, discard_old)` runs THEN the system SHALL clear `irq_mask` in `pIO_REG(REG_IF)` when `discard_old != 0`, set `pIO_REG(REG_HALTCNT) = 0`, and set `reg[CPU_HALT_STATE] = CPU_HALT` when the requested interrupt is not already pending (or trigger `update_gba` cycle drain so `main.c` processes the halt cleanly). <!-- event-driven -->
2. IF an unimplemented SWI is called in HLE mode THEN `hb_unimpl()` SHALL log a warning once per SWI number via the 256-bit bitmap in `hle_bios.c` without corrupting registers. <!-- unwanted-behavior -->

**Independent Test**: Estender `test_hle_bios.c` em host (`gcc -Wall -Wextra -Werror`) cobrindo `hb_halt` com `discard_old = 0/1`, `SWI 0x04/0x05` com IRQ já pendente vs pendente no futuro, e `hb_unimpl` sem spam duplicado.

## Edge Cases

- IF `CpuSet`, `CpuFastSet`, `LZ77UnComp*`, or `RLUnComp*` writes over previously translated EWRAM/IWRAM code THEN `write_memory*` SHALL maintain code invalidation coherently without executing stale MIPS blocks.
- IF `hle_bios_exec_swi()` returns while `reg[CPU_HALT_STATE] == CPU_HALT` THEN the trampoline SHALL invoke `update_gba` (or clear `EXECUTE_CYCLES` / drain cycles) so the CPU actually halts instead of advancing blindly past the SWI.
- IF the user switches `BIOS mode` in the menu and reloads a ROM THEN `hle_bios_init()` / `hle_bios_reset()` SHALL reset state and flush the dynarec cache cleanly.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| BSW-01 | P1: Despacho Direto de SWI | Tasks | Implementing |
| BSW-02 | P1: Despacho Direto de SWI | Tasks | Implementing |
| BSW-03 | P1: Despacho Direto de SWI | Tasks | Implementing |
| BSW-04 | P1: Despacho Direto de SWI | Tasks | Implementing |
| BSW-05 | P1: Despacho Direto de SWI | Tasks | Implementing |
| BSW-06 | P1: Semântica Real de `hb_halt()` | Tasks | Implementing |
| BSW-07 | P1: Semântica Real de `hb_halt()` | Tasks | Implementing |

**Coverage:** 7 total, 7 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| ARM/Thumb SWI emit (`source/src/mips_emit.h`) | BSW-01, BSW-02, BSW-03, BSW-04, BSW-05 |
| MIPS SWI HLE trampoline (`source/src/mips_stub.S`) | BSW-01, BSW-02, BSW-03 |
| HLE BIOS bridge & halt (`source/src/memory.c`, `source/src/hle_bios.c`) | BSW-06, BSW-07 |

## Success Criteria

- [ ] Teste unitário host (`gcc -Wall -Wextra -Werror`) valida `hle_bios_dispatch_swi()` e a semântica de `hb_halt()`/`discard_old`.
- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0`.
- [ ] ROM rodando no PPSSPP com `BIOS mode = HLE` (sem `gba_bios.bin`) executa SWIs reais sem travar, e `BIOS mode = External` permanece sem regressão.
