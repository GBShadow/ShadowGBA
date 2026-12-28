# Quick Fixes & Build Hygiene Specification

## Problem Statement

Quatro pontos pequenos e concretos identificados no repositório afetam confiabilidade e ergonomia: (1) o `ShadowGBA-PSP.zip` omite `.env.example` porque `actions/upload-artifact@v4` ignora dotfiles por padrão em `.github/workflows/build-psp.yml:73-79`; (2) `source/Makefile` não rastreia dependências de headers, exigindo remoção manual de `cpu.o` após editar `mips_emit.h`; (3) `load_bios_file()` em `source/src/main.c:824` roda antes de `adhoc_psp_bootstrap(main_path)` (`main.c:842`), impedindo que avisos de BIOS cheguem ao `adhoc_debug.log` e sobrescrevendo `option_link_log_level` carregado por `load_config_file()`; (4) o usuário consegue visualizar `Save: <tipo>` via `save-type-ui`, mas não consegue alterar `save_type` pelo menu do PSP sem editar `game_config.txt` manualmente.

## Goals

- [ ] Incluir `.env.example` no artifact e no `ShadowGBA-PSP.zip` sem expor `.env.local`.
- [ ] Rastrear dependências automáticas de headers em `source/Makefile` via `-MMD -MP` e `-include`.
- [ ] Inicializar `adhoc_psp_bootstrap(main_path)` antes de `load_config_file()` e `load_bios_file()` para preservar `option_link_log_level` e registrar avisos de BIOS no log.
- [ ] Permitir selecionar e persistir `save_type` por jogo (`auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none`) em `<dir_cfg>/<rom_stem>.savtype` diretamente pelo menu do PSP, sem sobrescrever `.sav` existente.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Editar `game_config.txt` global dentro do PSP | Arquivo de base do upstream; sidecar `<rom_stem>.savtype` isola o override do usuário sem risco de corrupção. |
| Reescrever arquivos `.sav` existentes ao trocar `save_type` | Risco de perda de progresso; o emulador mantém o `.sav` intacto e orienta recarregar o jogo. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Local do override por jogo | `<dir_cfg>/<rom_stem>.savtype` (removido quando volta para `auto`) | Não quebra o tamanho fixo de `game_config_file` (`.cfg`, 23 words) nem altera `game_config.txt`. | y |
| Precedência de `save_type` | `.savtype` > `game_config.txt` > auto-detecção | Permite corrigir qualquer jogo pela UI sem perder os defaults do upstream. | y |
| Onde colocar o seletor na UI | Item `Save type: %s` em `emulator_options` (`source/src/gui.c`) | Mantém `main_options` enxuto e fica perto de `Auto-save` / `BIOS mode`. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium)

- **Input validation & bounds:** `memory_parse_save_type_override()` aceita apenas os 7 nomes válidos (`auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none`); qualquer outro valor cai em `SAVE_OVERRIDE_AUTO`.
- **Failure / partial-failure states:** IF `<rom_stem>.savtype` não existir ou não puder ser lido THEN manter o resultado de `game_config.txt` / auto-detecção; IF nenhum jogo estiver carregado (`first_load`) ao mudar o seletor THEN exibir aviso curto `"Load a game first"` sem gravar arquivo.
- **State-transition integrity:** `adhoc_psp_bootstrap(main_path)` roda logo após `main_path` ser resolvido, antes de `load_config_file()` e `load_bios_file()`; assim `load_config_file()` aplica o `option_link_log_level` salvo em vez de ser sobrescrito por `ADHOC_LOG_INFO`.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`, `data lifecycle`): N/A for this scope (single-user local PSP config/build workflow).

## User Stories

### P1: Higiene de CI, Build e Log de Boot ⭐ MVP

**User Story**: As a developer, I want `.env.example` packaged in CI, automatic header dependency tracking in Make, and BIOS boot warnings captured in `adhoc_debug.log`.

**Why P1**: Elimina armadilhas manuais de build/debug e corrige a perda silenciosa de `option_link_log_level` no boot.

**Acceptance Criteria**:

1. The workflow `.github/workflows/build-psp.yml` SHALL set `include-hidden-files: true` on the `ShadowGBA-Scraper-bundle` upload step. <!-- ubiquitous -->
2. The file `source/Makefile` SHALL pass `-MMD -MP` in `CFLAGS` and include generated dependency files with `-include $(OBJS:.o=.d)`. <!-- ubiquitous -->
3. WHEN `setup_main()` runs in `source/src/main.c` THEN the system SHALL invoke `adhoc_psp_bootstrap(main_path)` after populating `main_path` and before both `load_config_file()` and `load_bios_file()`. <!-- event-driven -->

### P1: Seletor Manual de `save_type` no Menu do PSP ⭐ MVP

**User Story**: As a PSP player, I want to change a game's `save_type` override from the emulator menu so that I can fix problematic games without editing `game_config.txt` on a PC.

**Why P1**: Completa a experiência de `save-type-ui`, que hoje apenas exibe o tipo em modo leitura.

**Acceptance Criteria**:

1. The module `source/src/memory.{h,c}` SHALL expose `memory_get_save_type_override()`, `memory_set_save_type_override(int mode)`, `memory_save_type_override_name(int mode)`, `memory_load_save_type_sidecar()`, and `memory_save_type_sidecar()` covering all 7 modes (`0..6`). <!-- ubiquitous -->
2. WHEN `load_gamepak()` loads a ROM THEN the system SHALL read `<dir_cfg>/<rom_stem>.savtype` after `load_game_config()` so a sidecar override takes precedence over `game_config.txt`. <!-- event-driven -->
3. WHEN the user saves `save_type = auto` (`0`) in `memory_save_type_sidecar()` THEN the system SHALL remove any existing `<rom_stem>.savtype` file instead of leaving stale override text. <!-- event-driven -->
4. WHEN the user changes `Save type: %s` in `emulator_options` while a game is loaded THEN the system SHALL persist `<dir_cfg>/<rom_stem>.savtype`, update the displayed override without deleting or overwriting `.sav`, and show a brief reload notice popup. <!-- event-driven -->
5. IF the user changes `Save type: %s` when no game is loaded (`first_load`) THEN the system SHALL reset `option_save_type_override` to `0` and skip disk writes. <!-- unwanted-behavior -->

## Edge Cases

- IF `<dir_cfg>/<rom_stem>.savtype` contains whitespace, CRLF, or an unknown token THEN `memory_parse_save_type_override()` SHALL trim whitespace and fall back to `SAVE_OVERRIDE_AUTO` without crashing.
- IF a `.sav` file already exists when saving a new override THEN the system SHALL preserve the `.sav` file untouched and warn the user in the popup (`"Existing .sav kept."`).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| QFH-01 | P1: Higiene de CI, Build e Log de Boot | Execute | Verified |
| QFH-02 | P1: Higiene de CI, Build e Log de Boot | Execute | Verified |
| QFH-03 | P1: Higiene de CI, Build e Log de Boot | Execute | Verified |
| QFH-04 | P1: Seletor Manual de `save_type` | Execute | Verified |
| QFH-05 | P1: Seletor Manual de `save_type` | Execute | Verified |
| QFH-06 | P1: Seletor Manual de `save_type` | Execute | Verified |
| QFH-07 | P1: Seletor Manual de `save_type` | Execute | Verified |
| QFH-08 | P1: Seletor Manual de `save_type` | Execute | Verified |

**Coverage:** 8 total, 8 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| CI artifact upload (`.github/workflows/build-psp.yml`) | QFH-01 |
| Make dependency tracking (`source/Makefile`) | QFH-02 |
| Boot initialization (`setup_main()` / `user_main()` in `source/src/main.c`) | QFH-03 |
| Sidecar save_type API (`source/src/memory.{h,c}`) | QFH-04, QFH-05, QFH-06 |
| Emulator options menu (`Save type: %s` in `source/src/gui.c`) | QFH-07, QFH-08 |

## Success Criteria

- [ ] Teste unitário C em host valida parsing, precedência, gravação e remoção de `.savtype` (`gcc -Wall -Wextra -Werror`).
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` e arquivos `.d` de dependência com exit code `0`.
- [ ] `.github/workflows/build-psp.yml` inclui `include-hidden-files: true` no upload do scraper.
