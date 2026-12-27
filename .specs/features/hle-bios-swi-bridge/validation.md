# HLE BIOS Direct SWI Bridge Validation

**Result**: PASS
**Feature**: `hle-bios-swi-bridge`
**Diff Range**: `87f7b1e..HEAD`

## Acceptance Criteria Evidence

| Req ID | Evidence (`file:line`) | Status |
| --- | --- | --- |
| BSW-01 | `source/src/mips_emit.h:2585-2587` e `source/src/mips_stub.S:3245-3310` passam `swi_num = (opcode >> 16) & 0xFF` em `reg_a1` (`$5`) e invocam `hle_bios_exec_swi(swi_num)` com `save_registers_0/1` e `restore_registers_0/1` quando `hle_bios_is_active()`. | PASS |
| BSW-02 | `source/src/mips_emit.h:2653-2655` e `source/src/mips_stub.S:3245-3310` passam `swi_num = opcode & 0xFF` em Thumb com retorno preservando bit `T` via `SUPERVISOR_SPSR` / `0x08` (`movs pc, lr`) ou `lookup_pc_changed` em caso de IRQ. | PASS |
| BSW-03 | `source/src/mips_stub.S:3249-3267` preserva o fluxo supervisor legado (`SUPERVISOR_LR`, `SUPERVISOR_SPSR`, `0x93`, `set_cpu_mode(3)`) quando `hle_bios_is_active() == 0`. | PASS |
| BSW-04 | `source/src/mips_emit.h:2577,2645` preserva o filtro de debug console VBA (`>= 0xF9`). | PASS |
| BSW-05 | `source/src/mips_emit.h:2572,2640` preserva `bios_read_protect = 0xe3a02004;`. | PASS |
| BSW-06 | `source/src/memory.c:3679-3688` aplica `discard_old` em `REG_IF`, zera apenas `ADDRESS8(io_registers, 0x301)` e ativa `reg[CPU_HALT_STATE] = CPU_HALT` quando a IRQ solicitada não está pendente. | PASS |
| BSW-07 | `source/src/hle_bios.c:34-37` e `source/src/memory.c:3689-3694` logam cada SWI não implementado uma única vez via bitmap de 256 bits. | PASS |

## Bugs Caught & Fixed During Validation

- `source/src/hle_bios.c:53`: vetor IRQ `0x18` continha `0xEA000034u` (`b 0xF0`) em vez de `0xEA00002Cu` (`b 0xD0`). Corrigido.
- `source/src/hle_bios.c:60`: `0xD8` continha `0xE28FE004u` (`add lr, pc, #4`, pulando `ldmia` em `0xE0`). Corrigido para `0xE28FE000u` (`add lr, pc, #0`).

## Gate Results

- Teste unitário host (`gcc -Wall -Wextra -Werror`, `test_hle_bios_halt.c` + `hle_bios.c`): `ALL HLE BIOS SWI BRIDGE HOST TESTS PASSED` (`HOST_TEST_EXIT=0`), incluindo validação de `SWI 0x02/0x04/0x05` (`discard_old = 0/1`), `Div`, `Sqrt`, bitmap único `0x13` e encoding ARM exato de `0x00`, `0x18` e `0xD8`.
- Build PSP Docker (`scripts/build-psp.ps1`, incluindo rebuild completo de `cpu.o`): `BUILD_EXIT=0`, `source/EBOOT.PBP` (`5,805,774` bytes), zero warnings em `cpu.c`, `hle_bios.c` e `mips_stub.S`.
- Smoke test ao vivo no PPSSPP v2.0.2 com **Pokemon - Emerald Version** (16 MB):
  - **Modo HLE (sem `gba_bios.bin`)**: `ppsspp_hle_v2.png` abriu e animou a intro (cena verde de chuva/folhas) sem travar em `VBlankIntrWait`.
  - **Modo External (com `gba_bios.bin`)**: `ppsspp_ext_after_down_x.png` abriu e animou a intro (`GAME FREAK`) sem regressão.

## Discrimination / Manual Check Note

- `test_hle_bios_halt.c` rodou no scratch da sessão e valida `hle_bios_dispatch_swi()` + `hle_bios_install_vectors()` + semântica espelhada de `hb_halt()`; o teste real no PPSSPP validou ambos os caminhos de `execute_swi_hle` e o wakeup de `CPU_HALT`. Observação menor para futuro: `load_bios_file()` (`source/src/main.c:824`) roda antes de `adhoc_psp_bootstrap()` (`842`), então o aviso inicial `"gba_bios.bin missing/invalid"` não é gravado no log até o logger abrir.
