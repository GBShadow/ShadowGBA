# ShadowGBA Integrated HLE BIOS Specification

## Problem Statement

Atualmente em `source/src/main.c:724-736`, o ShadowGBA **exige** o arquivo externo `gba_bios.bin` (`16384` bytes, `source/src/memory.c:3654-3669`) e encerra imediatamente (`quit()`) caso o arquivo não exista. O comparativo com o mGBA destaca a **BIOS integrada** como melhoria importante para simplificar a instalação e evitar bloqueio de inicialização quando o usuário não tem o dump externo — mantendo a BIOS externa como opção preferencial para máxima compatibilidade.

## Goals

- [ ] Implementar um módulo clean-room isolado `source/src/hle_bios.{h,c}` (zero código proprietário da Nintendo) cobrindo os vetores e SWIs essenciais do GBA segundo a especificação pública GBATEK.
- [ ] Adicionar política `BIOS mode`: `Auto` (padrão: usa `gba_bios.bin` se existir; caso contrário ativa HLE BIOS automaticamente), `External` (exige `gba_bios.bin`), e `HLE` (força HLE mesmo se `gba_bios.bin` existir).
- [ ] Interceptar `SWI` (`cpu.c:3238`) e exceções `IRQ` (`0x00000018`) quando o modo HLE estiver ativo, sem quebrar o caminho da BIOS externa.
- [ ] Registrar claramente no log (`adhoc_log` ou aviso breve de boot) qual BIOS está em uso e qualquer SWI ainda não implementado (para diagnóstico real jogo a jogo).
- [ ] Validar todas as funções matemáticas e de descompressão da HLE BIOS com testes unitários C em host (`gcc -Wall -Wextra -Werror`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Incluir/embutir `gba_bios.bin` proprietária da Nintendo | Proibido por direitos autorais; a HLE BIOS é 100% clean-room em C. |
| Logo animado de boot do GBA | Cosmético; HLE faz boot direto para o entry point do cartucho (`0x08000000`). |
| Compatibilidade garantida de 100% com todos os jogos comerciais na v1 | Exige rodada dedicada de testes em jogos; a BIOS externa permanece suportada e recomendada em `Auto`. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Política padrão (`BIOS mode`) | `Auto` (usa `gba_bios.bin` se existir; cai para HLE se ausente). | Mantém 100% da compatibilidade atual para quem já tem `gba_bios.bin` e elimina crash fatal para quem não tem. | y |
| Conjunto mínimo de SWIs (P1) | `0x00 SoftReset`, `0x01 RegisterRamReset`, `0x02 Halt`, `0x04 IntrWait`, `0x05 VBlankIntrWait`, `0x06 Div`, `0x07 DivArm`, `0x08 Sqrt`, `0x09 ArcTan`, `0x0A ArcTan2`, `0x0B CpuSet`, `0x0C CpuFastSet`, `0x0E BgAffineSet`, `0x0F ObjAffineSet`, `0x10 BitUnPack`, `0x11 LZ77UnCompWram`, `0x12 LZ77UnCompVram`, `0x14 RLUnCompWram`, `0x15 RLUnCompVram`. | Cobre a grande maioria dos jogos comerciais e homebrew GBA segundo GBATEK. | y |
| Vetor de interrupção (`0x18`) | Stub mínimo limpo gravado em `bios.rom[0x00..0x3F]` salvando `r0..r3,r12,lr`, chamando `[0x03007FFC]` e retornando via `subs pc, lr, #4`. | Compatível com a expectativa do núcleo ARM7TDMI do gpSP (`main.c:231`). | y |
| Tratamento de SWI desconhecido | Registrar código SWI (`0x%02X`) e PC no log de diagnóstico e retornar sem travar (no-op seguro). | Facilita identificar exatamente qual SWI falta ao testar um jogo novo. | y |
| Origem legal | Implementação 100% escrita do zero a partir da documentação pública GBATEK. | Zero risco de licença ou copyright. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Complex)

- **Input validation & bounds:** `Div`/`DivArm` tratam divisão por zero (`denom == 0`) sem crash (retornando resultado determinístico seguro); `LZ77UnComp*`, `RLUnComp*`, `CpuSet`, `CpuFastSet` e `BitUnPack` validam tamanho/endereços contra limites de EWRAM/IWRAM/VRAM para evitar escrita fora de memória.
- **Failure / partial-failure states:** Em modo `External`, a ausência de `gba_bios.bin` exibe `MSG_ERR_BIOS_NONE` como hoje. Em modo `Auto`, a ausência de `gba_bios.bin` ativa `HLE` com aviso discreto `"Using HLE BIOS"`.
- **State-transition integrity:** `hle_bios_reset()` reinicializa estado interno em `reset_gba()` e ao trocar de ROM. Troca de `BIOS mode` passa a valer no próximo reset/carregamento de ROM.
- **Observability:** Cada SWI não implementado é contabilizado e registrado (primeira ocorrência por opcode) para não spammar o log.
- **Remaining dimensions** (`auth boundaries`, `payments`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator.

## User Stories

### P1: Fallback Automático e Stub Clean-Room de Boot/IRQ ⭐ MVP

**User Story**: As a PSP player without an external `gba_bios.bin`, I want ShadowGBA to boot cleanly using an integrated HLE BIOS fallback while continuing to prefer `gba_bios.bin` when present so that the emulator runs out of the box without legal risk.

**Why P1**: Elimina o bloqueio fatal de `main.c:730-734` e estabelece a arquitetura segura.

**Acceptance Criteria**:

1. `load_bios_file()` in `source/src/main.c` SHALL use `gba_bios.bin` whenever present in `Auto` mode; IF `gba_bios.bin` is missing in `Auto` mode THEN it SHALL activate `hle_bios_init()` instead of calling `quit()`. <!-- unwanted-behavior -->
2. WHEN `BIOS mode` is set to `External` and `gba_bios.bin` is missing THEN the system SHALL display `MSG_ERR_BIOS_NONE` and exit, preserving legacy behavior. <!-- event-driven -->
3. WHEN HLE BIOS is active THEN `hle_bios_install_vectors()` SHALL populate the minimal clean-room ARM reset/IRQ stubs inside `bios.rom` and initialize CPU registers/SPs (`SP_irq = 0x03007FA0`, `SP_svc = 0x03007FE0`, `SP_usr = 0x03007F00`, `PC = 0x08000000`). <!-- event-driven -->
4. IF an unimplemented SWI opcode is invoked in HLE mode THEN the dispatcher SHALL log the opcode and PC once (rate-limited by 256-bit bitmap) and return safely without crashing. <!-- unwanted-behavior -->

**Independent Test**: Remover temporariamente `gba_bios.bin` (em diretório de teste) e confirmar boot de homebrew/ROM no PPSSPP usando `Auto` → HLE BIOS.

### P1: Núcleo de SWIs Matemáticos e Cópia/Descompressão (`hle_bios.{h,c}`) ⭐ MVP

**User Story**: As a PSP player running GBA games on HLE BIOS, I want core math, copy, and decompression SWIs implemented accurately so that standard games run properly without an external BIOS.

**Why P1**: Quase todos os jogos GBA chamam `Div`, `Sqrt`, `CpuSet`, `CpuFastSet`, `LZ77UnComp*` e `VBlankIntrWait`.

**Acceptance Criteria**:

1. `hle_bios_dispatch_swi()` in `source/src/hle_bios.c` SHALL implement `Div` (`0x06`), `DivArm` (`0x07`), `Sqrt` (`0x08`), `ArcTan` (`0x09`), and `ArcTan2` (`0x0A`) matching GBATEK signed/unsigned conventions and handling division by zero safely. <!-- event-driven -->
2. `hle_bios_dispatch_swi()` SHALL implement `CpuSet` (`0x0B`), `CpuFastSet` (`0x0C`), `RegisterRamReset` (`0x01`), `BitUnPack` (`0x10`), `LZ77UnCompWram` (`0x11`), `LZ77UnCompVram` (`0x12`), `RLUnCompWram` (`0x14`), and `RLUnCompVram` (`0x15`) with bounds checks. <!-- event-driven -->
3. `hle_bios_dispatch_swi()` SHALL implement `Halt` (`0x02`), `IntrWait` (`0x04`), `VBlankIntrWait` (`0x05`), and `SoftReset` (`0x00`) integrated with `REG_IF`/`REG_IE`/`REG_HALTCNT`. <!-- event-driven -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror`) verificando todos os SWIs listados (`Div` incl. `/0`, `Sqrt`, `ArcTan2`, `CpuSet` fill/copy, `CpuFastSet`, `LZ77UnComp`, `RLUnComp`, `BitUnPack`, bounds rejection e bitmap de SWI desconhecido).

### P2: Seletor `BIOS mode` e Matriz de Compatibilidade

**User Story**: As a PSP player or tester, I want a `BIOS mode: Auto / External / HLE` option in Settings so that I can explicitly test games against HLE BIOS even when `gba_bios.bin` is installed.

**Why P2**: Essencial para testes A/B comparando `gba_bios.bin` vs HLE BIOS.

**Acceptance Criteria**:

1. The Options menu (`emulator_options[]` in `source/src/gui.c`) SHALL expose `BIOS mode: Auto / External / HLE` (default `Auto`), persisted cleanly in `tempgba.cfg` while preserving legacy config compatibility. <!-- ubiquitous -->
2. Validation report (`validation.md`) SHALL record a compatibility table of tested homebrew/commercial ROMs comparing `External` vs `HLE`. <!-- ubiquitous -->

**Independent Test**: Alternar `BIOS mode` para `HLE` com `gba_bios.bin` presente e confirmar boot via HLE nos logs/status.

## Edge Cases

- IF `LZ77UnCompVram` or `RLUnCompVram` writes to VRAM with byte-level output THEN the helper SHALL assemble 16-bit halfword writes matching GBA VRAM bus rules.
- IF `gba_bios.bin` exists but is truncated (`< 16384` bytes) in `Auto` mode THEN `load_bios_file()` SHALL treat it as invalid and fall back to HLE BIOS with a warning.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| BIO-01 | P1: Fallback Automático e Stubs | Design | Pending |
| BIO-02 | P1: Fallback Automático e Stubs | Design | Pending |
| BIO-03 | P1: Fallback Automático e Stubs | Design | Pending |
| BIO-04 | P1: Fallback Automático e Stubs | Design | Pending |
| BIO-05 | P1: Núcleo de SWIs | Design | Pending |
| BIO-06 | P1: Núcleo de SWIs | Design | Pending |
| BIO-07 | P1: Núcleo de SWIs | Design | Pending |
| BIO-08 | P2: Seletor BIOS mode | - | Pending |
| BIO-09 | P2: Matriz de Compatibilidade | - | Pending |

**Coverage:** 9 total, 0 mapped to tasks, 9 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| HLE BIOS Core (`source/src/hle_bios.{h,c}`) | BIO-03, BIO-04, BIO-05, BIO-06, BIO-07 |
| BIOS Loader (`load_bios_file` em `source/src/main.c` / `memory.c`) | BIO-01, BIO-02 |
| CPU SWI Hook (`source/src/cpu.c`) | BIO-04, BIO-05, BIO-06, BIO-07 |
| Options UI (`emulator_options[]` em `source/src/gui.c`) | BIO-08 |
| Validation Compatibility Table (`validation.md`) | BIO-09 |

## Success Criteria

- [ ] Teste unitário C em host (`gcc -Wall -Wextra -Werror`) valida matemática, cópia, `LZ77`, `RL`, `BitUnPack`, `/0`, limites e log único de SWI desconhecido.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Em modo `Auto`, ROMs continuam usando `gba_bios.bin` se presente e inicializam via HLE BIOS se ausente.
- [ ] Nenhum arquivo ou dado proprietário da Nintendo é adicionado ao repositório.
