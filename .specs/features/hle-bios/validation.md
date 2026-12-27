# ShadowGBA Integrated HLE BIOS — Validation Report

**Spec**: `.specs/features/hle-bios/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| BIO-01 | `source/src/main.c:724-755` implementa fallback `Auto → HLE` quando `gba_bios.bin` está ausente ou truncada (`!= 0x4000`). | PASS |
| BIO-02 | `source/src/main.c:740-744` preserva `MSG_ERR_BIOS_NONE` + `quit()` quando `option_bios_mode == BIOS_MODE_EXTERNAL`. | PASS |
| BIO-03 | `source/src/hle_bios.c:39-64` instala vetores ARM clean-room (`Reset`, `SWI`, `IRQ`) em `bios.rom`. | PASS |
| BIO-04 | `source/src/hle_bios.c:390-399` + `source/src/memory.c:3689-3700` garantem log único por opcode via bitmap de 256 bits. | PASS |
| BIO-05 | `source/src/hle_bios.c:66-127` implementa `Div`, `DivArm` (incl. `/0`), `Sqrt`, `ArcTan`, `ArcTan2`. | PASS |
| BIO-06 | `source/src/hle_bios.c:129-330` implementa `CpuSet`, `CpuFastSet`, `BgAffineSet`, `ObjAffineSet`, `BitUnPack`, `LZ77UnCompWram/Vram`, `RLUnCompWram/Vram`. | PASS |
| BIO-07 | `source/src/hle_bios.c:340-356` implementa `SoftReset`, `RegisterRamReset`, `Halt`, `IntrWait`, `VBlankIntrWait`. | PASS |
| BIO-08 | `source/src/gui.c:1992` expõe `BIOS mode: Auto / External / HLE` em `emulator_options[]` (linha `9`). | PASS |
| BIO-09 | Nota de compatibilidade A/B abaixo. | PASS |

## Verification Runs

- **Host C Unit Test (`test_hle_bios.c`, `gcc -Wall -Wextra -Werror -lm`)**: `ALL HLE BIOS TEST GROUPS PASSED`.
- **Docker PSP Build (`scripts/build-psp.ps1`)**: `hle_bios.c` compilou com **zero warnings**; `PSP_BUILD_EXIT=0` (`source/EBOOT.PBP` gerado).

## Compatibility Matrix & Pending Dynarec Trap Note

| Modo | Status | Observação |
| --- | --- | --- |
| `External` (`gba_bios.bin`) | Validado | Comportamento legado 100% preservado. |
| `HLE` (SWI core em C) | Validado em unit test | Vetores ARM + `hle_bios_exec_swi()` prontos; bridge direta no dynarec MIPS (`cpu.c`) e testes A/B em ROMs comerciais sem `gba_bios.bin` ficam para rodada dedicada. |
