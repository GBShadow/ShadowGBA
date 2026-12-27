# ShadowGBA Integrated HLE BIOS Design

**Spec**: `.specs/features/hle-bios/spec.md`
**Status**: Draft

## Architecture

1. **`source/src/hle_bios.h` / `hle_bios.c` (clean-room C baseado em GBATEK):**
   - `hle_bios_is_active()` / `hle_bios_init()` / `hle_bios_reset()`.
   - `hle_bios_install_vectors(u8 *bios_rom, u32 size)`: grava apenas stubs ARM mínimos limpos em `0x00000000` (Reset → `0x08000000`) e `0x00000018` (IRQ dispatcher chamando `[0x03007FFC]` e retornando via `subs pc, lr, #4`).
   - `hle_bios_dispatch_swi(u8 swi_num, u32 *regs, AdhocBiosMemOps *mem)`: implementa os SWIs P1 (`0x00`, `0x01`, `0x02`, `0x04`, `0x05`, `0x06`, `0x07`, `0x08`, `0x09`, `0x0A`, `0x0B`, `0x0C`, `0x0E`, `0x0F`, `0x10`, `0x11`, `0x12`, `0x14`, `0x15`).
   - Bitmap de 256 bits (`u32 unimpl_bitmap[8]`) garantindo que cada SWI não implementado seja logado **uma única vez** com opcode e PC.
   - Interface `BiosMemOps` injetável para testar 100% dos SWIs de cópia/descompressão (`CpuSet`, `CpuFastSet`, `BitUnPack`, `LZ77UnComp*`, `RLUnComp*`) em host com `gcc -Wall -Wextra -Werror`.

2. **Integração com `main.c`, `memory.c`, `cpu.c` e `gui.c`:**
   - `memory.c`: `load_bios()` valida tamanho exato `0x4000` (`16384` bytes).
   - `main.c`: `load_bios_file()` respeita `option_bios_mode` (`0=Auto`, `1=External`, `2=HLE`). Em `Auto`, se `gba_bios.bin` faltar ou for inválido/truncado, ativa `hle_bios_init()` com aviso `"Using HLE BIOS"` em vez de `quit()`.
   - `cpu.c`: no ponto de `SWI` (`cpu.c:3238`), se `hle_bios_is_active()`, despacha diretamente para `hle_bios_dispatch_swi()` sem pular para código ausente em `0x00000008`.
   - `gui.c`: seletor `BIOS mode: Auto / External / HLE` persistido em `tempgba.cfg` (preservando compatibilidade com arquivos antigos).
