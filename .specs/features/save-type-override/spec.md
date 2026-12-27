# ShadowGBA Save Type Override Specification

## Problem Statement

Conforme documentado em `documents/readme.txt`, a detecção de memória de backup (`SRAM`, `EEPROM`, `FLASH 64KB`, `FLASH 128KB`) em `source/src/memory.c` depende da busca pelo `BACKUP ID` dentro da ROM. Jogos com múltiplos IDs (como *Breath of Fire*) ou ROMs sem `BACKUP ID` (onde o tamanho da `FLASH` não é autodetectado) podem salvar de forma incorreta ou perder o progresso.

## Goals

- [ ] Permitir override explícito de `save_type` por jogo via `game_config.txt` (`save_type = sram | eeprom_512 | eeprom_8k | flash_64k | flash_128k | none`).
- [ ] Preservar 100% da autodetecção atual via `load_backup_id()` quando nenhum override estiver definido.
- [ ] Exibir o tipo de save detectado/efetivo no menu de informações ou opções para facilitar diagnóstico pelo usuário.

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Conversão automática de arquivos `.sav` antigos entre tipos diferentes | Risco de corrupção de saves; o usuário decide se mantém ou recria o `.sav`. |
| Banco de dados online de No-Intro / Redump | ShadowGBA é 100% offline. |
| Detecção heurística de múltiplos IDs com patch automático na ROM | Melhor deixar o override explícito e previsível em `game_config.txt`. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Onde configurar o override | Chave `save_type` em `game_config.txt` (dentro do bloco do jogo existente por `game_name` / `game_code` / `vender_code`). | Reaproveita diretamente o parser `load_game_config()` em `source/src/memory.c` sem inventar novo formato de arquivo. | y |
| Valores aceitos para `save_type` | `auto` (padrão), `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none` (case-insensitive). | Cobre todos os tipos de backup descritos em `documents/readme.txt` (`SRAM`, `EEPROM 4K/64K`, `FLASH 512K/1M`). | y |
| Precedência | Override válido em `game_config.txt` tem prioridade sobre `load_backup_id()`. | Garante correção determinística em ROMs com múltiplos IDs conflitantes. | y |
| Tratamento de `flash_device_id` | `flash_64k` → `FLASH_DEVICE_PANASONIC_64KB`, `flash_128k` → `FLASH_DEVICE_SANYO_128KB`. | Reaproveita exatamente os IDs já usados por `load_backup_id()` em `source/src/memory.c`. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** Valores desconhecidos em `save_type = ...` não alteram `backup_type` e fazem fallback seguro para `auto` (autodetecção por `load_backup_id()`).
- **Failure / partial-failure states:** Se `game_config.txt` estiver ausente ou sem entrada para a ROM, a inicialização de backup funciona exatamente como antes.
- **State-transition integrity:** Trocar de ROM reseta o override interno para `auto` antes de ler `game_config.txt`, impedindo que o `save_type` de um jogo vaze para o próximo jogo carregado.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-user state.

---

## User Stories

### P1: Override de `save_type` em `game_config.txt` ⭐ MVP

**User Story**: As a PSP player with a ROM that fails to save properly (multiple or missing `BACKUP ID`s), I want to set `save_type` in `game_config.txt` so that the emulator uses the correct backup chip reliably.

**Why P1**: Resolve a limitação de compatibilidade descrita em `documents/readme.txt` sem exigir modificação manual da ROM.

**Acceptance Criteria**:

1. WHEN `load_game_config()` parses a matching game entry in `game_config.txt` containing `save_type = <value>` THEN it SHALL recognize `auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, and `none` case-insensitively. <!-- event-driven -->
2. WHEN a non-`auto` `save_type` override is configured for the loaded ROM THEN the emulator SHALL apply the corresponding `backup_type`, size, and `flash_device_id` instead of overwriting them with `load_backup_id()`. <!-- event-driven -->
3. WHEN a new ROM is loaded THEN the emulator SHALL reset the `save_type` override to `auto` before calling `load_game_config()` so overrides never leak across games. <!-- event-driven -->
4. IF `save_type` is omitted, set to `auto`, or contains an unrecognized value THEN the emulator SHALL fall back to the existing `load_backup_id()` auto-detection behavior. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host validando parsing de todos os 7 valores + valor inválido + reset entre ROMs, e confirmação de build PSP.

---

### P2: Exibir Tipo de Backup Efetivo no Menu

**User Story**: As a PSP player, I want to see which save type is active for the current game so that I can verify whether an override took effect.

**Why P2**: Ajuda no diagnóstico sem precisar inspecionar logs.

**Acceptance Criteria**:

1. WHEN the user views the emulator/game info screen or status line while a ROM is loaded THEN the system SHALL format a short label describing the active backup type (`SRAM`, `EEPROM 512B`, `EEPROM 8K`, `FLASH 64K`, `FLASH 128K`, or `NONE`) and indicate `[cfg]` when overridden. <!-- event-driven -->

**Independent Test**: Carregar uma ROM com override `flash_128k` em `game_config.txt` e confirmar que a UI exibe `FLASH 128K [cfg]`.

---

## Edge Cases

- IF a ROM contains multiple `BACKUP ID`s (e.g., *Breath of Fire*) and `save_type` is set in `game_config.txt` THEN the configured override SHALL win regardless of which ID appears last in the ROM.
- IF `save_type = none` is specified THEN the emulator SHALL disable backup writes to avoid creating empty `.sav` files.
- IF `game_config.txt` has trailing whitespace or `\r\n` line endings THEN parsing of `save_type` SHALL trim whitespace cleanly.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| SAVE-01 | P1: Override de `save_type` | Design | Pending |
| SAVE-02 | P1: Override de `save_type` | Design | Pending |
| SAVE-03 | P1: Override de `save_type` | Design | Pending |
| SAVE-04 | P1: Override de `save_type` | Design | Pending |
| SAVE-05 | P2: Exibir Tipo de Backup Efetivo | - | Pending |

**Coverage:** 5 total, 0 mapped to tasks, 5 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Config Parser (`load_game_config` em `source/src/memory.c`) | SAVE-01, SAVE-03, SAVE-04 |
| Backup Initialization (`load_backup_id` / override hook em `source/src/memory.c`) | SAVE-02, SAVE-03, SAVE-04 |
| Status / Info Label (`source/src/gui.c`) | SAVE-05 |

---

## Success Criteria

- [ ] Teste unitário C em host valida parsing case-insensitive, trim de `\r\n`, fallback em valor inválido e reset entre ROMs.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] ROMs sem entrada `save_type` mantêm exatamente o comportamento atual de `load_backup_id()`.
