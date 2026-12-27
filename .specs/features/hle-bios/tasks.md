# ShadowGBA Integrated HLE BIOS Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/hle-bios/design.md`
**Status**: Draft

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| HLE BIOS Math & Decompress (`hle_bios.{h,c}`) | unit | `Div` (incl. `/0`), `DivArm`, `Sqrt`, `ArcTan/2`, `CpuSet`, `CpuFastSet`, `BitUnPack`, `LZ77`, `RL`, bitmap de SWI desconhecido | `source/src/hle_bios.*` | `gcc -Wall -Wextra -Werror` |
| Loader, CPU Hook & UI (`main.c`, `cpu.c`, `gui.c`) | none | Build gate Docker + teste A/B `External` vs `HLE` no PPSSPP | `source/src/main.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Unit | Após `T1` | `gcc -Wall -Wextra -Werror` |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `scripts/build-psp.ps1` + teste unitário C + `validate_state.py hle-bios` |

---

## Execution Plan

```
T1 → T2 → T3 → T4
```

## Task Breakdown

### T1: Implementar `hle_bios.{h,c}` (vetores clean-room + SWIs P1)

**What**: Criar `source/src/hle_bios.h` e `source/src/hle_bios.c` com stubs ARM de Reset/IRQ, bitmap de SWI desconhecido e implementação dos SWIs P1 (`0x00..0x15`) com `BiosMemOps` injetável e limites seguros.
**Where**: `source/src/hle_bios.c`
**Depends on**: None
**Reuses**: documentação pública GBATEK (clean-room)
**Requirement**: BIO-03, BIO-04, BIO-05, BIO-06, BIO-07

**Done when**:
- [ ] `test_hle_bios.c` compila com `gcc -Wall -Wextra -Werror` e passa todos os testes matemáticos, de cópia, descompressão, `/0` e bitmap único

**Tests**: unit
**Gate**: unit
**Commit**: `feat(bios): implementa HLE BIOS clean-room e SWIs essenciais`

---

### T2: Integrar `load_bios_file()` em `main.c` e dispatch SWI em `cpu.c`

**What**: Validar tamanho `0x4000` em `load_bios()`, suportar fallback `Auto → HLE` em `load_bios_file()` e despachar SWI em `source/src/cpu.c` quando `hle_bios_is_active()`.
**Where**: `source/src/main.c`
**Depends on**: T1
**Reuses**: `hle_bios_init`, `hle_bios_install_vectors`, `hle_bios_dispatch_swi`
**Requirement**: BIO-01, BIO-02, BIO-03, BIO-04

**Done when**:
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(core): ativa fallback Auto para HLE BIOS e hook SWI na CPU`

---

### T3: Adicionar seletor `BIOS mode: Auto / External / HLE` em `gui.c`

**What**: Expor `BIOS mode` em `emulator_options[]` persistido em `tempgba.cfg` com fallback seguro para `Auto` em configs legadas.
**Where**: `source/src/gui.c`
**Depends on**: T2
**Reuses**: `emulator_options[]`, `save_config_file`, `load_config_file`
**Requirement**: BIO-08

**Done when**:
- [ ] `scripts/build-psp.ps1` passa com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(gui): adiciona seletor BIOS mode (Auto/External/HLE)`

---

### T4: Executar matriz A/B (`External` vs `HLE`) e registrar `validation.md`

**What**: Testar boot no PPSSPP com e sem `gba_bios.bin` e documentar resultados e SWIs não implementados em `.specs/features/hle-bios/validation.md`.
**Where**: `.specs/features/hle-bios/validation.md`
**Depends on**: T3
**Reuses**: `scripts/build-psp.ps1`, `scripts/run-ppsspp.ps1`
**Requirement**: BIO-01, BIO-02, BIO-03, BIO-04, BIO-05, BIO-06, BIO-07, BIO-08, BIO-09

**Done when**:
- [ ] `validate_state.py hle-bios` passa com `0 error(s)`

**Tests**: unit
**Gate**: full
**Commit**: `docs(spec): registra validacao e matriz de compatibilidade HLE BIOS`
