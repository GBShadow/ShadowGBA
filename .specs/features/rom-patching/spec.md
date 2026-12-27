# ShadowGBA Soft-Patching Specification (IPS / BPS / UPS)

## Problem Statement

Jogadores que usam traduções (ex.: PT-BR / EN) e romhacks no ShadowGBA hoje precisam aplicar patches manualmente no PC antes de copiar a ROM para o PSP. O mGBA oferece soft-patching automático em tempo de carregamento. Precisamos aplicar patches **IPS**, **BPS** e **UPS** diretamente na memória ao abrir a ROM, sem jamais modificar o arquivo original no Memory Stick.

## Goals

- [ ] Implementar módulo isolado `source/src/rom_patch.{h,c}` suportando **IPS**, **BPS** e **UPS**.
- [ ] Detectar e aplicar automaticamente `patches/<rom_basename>.ips|.bps|.ups` (ou arquivo irmão `<rom_dir>/<rom_basename>.ips|.bps|.ups`) ao carregar uma ROM em `load_gamepak()`.
- [ ] Validar magic headers, limites de buffer e checksums CRC32 (BPS/UPS) para nunca corromper memória com patches inválidos ou truncados.
- [ ] Validar os 3 formatos com testes unitários C determinísticos em host (`gcc -Wall -Wextra -Werror`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Patches em arquivos `.zip` / `.gbz` | Patches são lidos como arquivos soltos `.ips`/`.bps`/`.ups` na pasta `patches/` ou ao lado da ROM. |
| Soft-patching para ROMs grandes em streaming (`gamepak_file_large != -1`) | Aplicado quando a ROM está carregada em RAM (`gamepak_rom`); evita lentidão severa no Memory Stick. |
| Criação/exportação de patches | Fora do escopo. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Ordem de busca de arquivo patch | 1) `<rom_dir>/patches/<basename>.bps|.ups|.ips`; 2) `<rom_dir>/<basename>.bps|.ups|.ips` (prioridade: BPS → UPS → IPS). | BPS/UPS validam CRC32 antes de aceitar, sendo mais seguros que IPS. | y |
| Limite de tamanho do patch | Máximo `8 MB` (`8 * 1024 * 1024` bytes) em leitura. | Protege heap do PSP contra arquivos errados/corrompidos. | y |
| Limite de ROM patched | `max_out_size` fornecido pelo caller (`gamepak_rom_buffer_size`, tipicamente `32 MB`). | Previne buffer overflow em `gamepak_rom`. | y |
| Caso de erro no patch | Logar/avisar e continuar com a ROM original intacta (ou retornar código negativo sem modificar o disco). | Segurança máxima contra crash ou arquivo original corrompido. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** Todo offset e comprimento em IPS (incluindo RLE), BPS (`SourceRead`, `TargetRead`, `SourceCopy`, `TargetCopy`) e UPS (VLV + XOR) é validado contra `patch_size` e `max_out_size` antes de qualquer leitura/escrita.
- **Failure / partial-failure states:** Patches com magic inválido, truncados, excedendo `max_out_size` ou com CRC32 divergente retornam erro negativo explícito (`ROM_PATCH_ERR_*`). Em BPS/UPS, um buffer temporário ou checagem prévia de CRC32 de origem evita aplicar patch errado em ROM incompatível.
- **State-transition integrity:** A ROM original no disco **nunca** é aberta para escrita.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator.

## User Stories

### P1: Motor de Patching IPS, BPS e UPS (`rom_patch.{h,c}`) ⭐ MVP

**User Story**: As a PSP player using fan translations or ROM hacks, I want ShadowGBA to apply `.ips`, `.bps`, or `.ups` patches automatically in RAM when launching a ROM so that I never have to overwrite or pre-patch my original ROM file.

**Why P1**: Entrega a funcionalidade prática mais valorizada do comparativo mGBA com zero impacto de FPS durante gameplay.

**Acceptance Criteria**:

1. `rom_patch_apply_ips()` in `source/src/rom_patch.c` SHALL verify the `"PATCH"` magic header, apply normal and RLE records up to `"EOF"`, enforce `max_out_size`, and reject truncated or malformed records. <!-- event-driven -->
2. `rom_patch_apply_bps()` in `source/src/rom_patch.c` SHALL verify `"BPS1"`, validate source/patch CRC32 before writing output, decode VLV lengths and all 4 actions (`SourceRead`, `TargetRead`, `SourceCopy`, `TargetCopy`), and verify target CRC32. <!-- event-driven -->
3. `rom_patch_apply_ups()` in `source/src/rom_patch.c` SHALL verify `"UPS1"`, validate source/patch CRC32, apply VLV-offset XOR delta records safely within `max_out_size`, and verify target CRC32. <!-- event-driven -->
4. WHEN `load_gamepak()` loads an in-memory ROM (`gamepak_file_large == -1`) THEN it SHALL search `patches/<basename>.bps|.ups|.ips` and `<rom_dir>/<basename>.bps|.ups|.ips`, applying the first matching valid patch without modifying the ROM file on disk. <!-- event-driven -->
5. IF a patch file is missing, exceeds `8 MB`, has invalid magic, or fails CRC32 validation THEN the loader SHALL return an error code cleanly and keep the original ROM unmodified. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror`) cobrindo IPS normal + RLE + truncado, BPS com as 4 ações + CRC32 inválido, e UPS com XOR delta + CRC32 inválido.

## Edge Cases

- IF a ROM filename has multiple dots (e.g., `Game v1.0.gba`) THEN the basename stripper SHALL remove only the final extension to locate `Game v1.0.bps`/`.ups`/`.ips`.
- IF a BPS/UPS patch targets a different ROM (source CRC32 mismatch) THEN `rom_patch_apply_bps()`/`ups()` SHALL reject it immediately without mutating the output buffer.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| PCH-01 | P1: Motor de Patching IPS/BPS/UPS | Design | Pending |
| PCH-02 | P1: Motor de Patching IPS/BPS/UPS | Design | Pending |
| PCH-03 | P1: Motor de Patching IPS/BPS/UPS | Design | Pending |
| PCH-04 | P1: Motor de Patching IPS/BPS/UPS | Design | Pending |
| PCH-05 | P1: Motor de Patching IPS/BPS/UPS | Design | Pending |

**Coverage:** 5 total, 0 mapped to tasks, 5 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Patch Core (`source/src/rom_patch.{h,c}`) | PCH-01, PCH-02, PCH-03, PCH-05 |
| ROM Loader Hook (`load_gamepak` em `source/src/memory.c`) | PCH-04, PCH-05 |

## Success Criteria

- [ ] Teste unitário C em host compila com `gcc -Wall -Wextra -Werror` e valida IPS (normal + RLE), BPS (4 ações + CRC32), UPS (XOR + CRC32) e rejeição de patches inválidos.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
