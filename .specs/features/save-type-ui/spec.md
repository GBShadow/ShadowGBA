# ShadowGBA Save Type UI Display Specification

## Problem Statement

O PR #5 (`save-type-override`) adicionou override `save_type` em `game_config.txt` e o helper `get_backup_type_label()` em `source/src/memory.c:371-387`, mas a informação ainda não aparece na interface do emulador. O usuário não consegue confirmar rapidamente no PSP se o jogo está usando autodetecção ou um override (`[cfg]`).

## Goals

- [ ] Declarar `get_backup_type_label()` em `source/src/memory.h`.
- [ ] Exibir o rótulo do tipo de backup efetivo (ex.: `Save: FLASH 128K` ou `Save: SRAM [cfg]`) no menu principal (`submenu_main`) e/ou status de emulação em `source/src/gui.c`.
- [ ] Preservar 100% da integridade dos arquivos `.sav` existentes (exibição somente leitura).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Conversão automática de `.sav` entre tamanhos diferentes | Risco de corrupção de saves; fora do escopo. |
| Seletor mutável in-game que sobrescreve `.sav` | Pode gerar confusão ou perda de progresso se alterado no meio do jogo. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Local de exibição | Linha informativa discreta no rodapé de `submenu_main` (antes do footer de botões) quando uma ROM estiver carregada. | Não altera índices de `main_options[]` nem o layout da Game Library. | y |
| Formato do texto | `Save: <label>` usando `get_backup_type_label()`. | Reaproveita diretamente o helper já validado no PR #5. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** `snprintf()` com buffer de 48 bytes garante terminação nula segura.
- **Failure / partial-failure states:** Antes de carregar ROM (`first_load != 0`), a linha não é exibida.
- **State-transition integrity:** Trocar de ROM atualiza `backup_type` / `save_type_override` em `memory.c`, refletindo automaticamente no próximo `submenu_main`.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator.

## User Stories

### P1: Exibir Tipo de Backup Efetivo no Menu Principal ⭐ MVP

**User Story**: As a PSP player, I want to see the active save type (`SRAM`, `EEPROM`, `FLASH`, `NONE`, plus `[cfg]` when overridden) in the main menu so that I can diagnose save issues immediately.

**Why P1**: Fecha o ciclo de uso do PR #5 e atende o item 2 de priorização do comparativo mGBA.

**Acceptance Criteria**:

1. `source/src/memory.h` SHALL declare `void get_backup_type_label(char *out_buf, size_t out_size);`. <!-- ubiquitous -->
2. WHEN the In-Game Menu (`submenu_main`) is rendered while a ROM is loaded THEN `source/src/gui.c` SHALL draw `Save: <label>` using `get_backup_type_label()`. <!-- event-driven -->
3. IF the active ROM uses a `save_type` override from `game_config.txt` THEN the displayed label SHALL include `[cfg]`. <!-- unwanted-behavior -->

**Independent Test**: Compilar com `scripts/build-psp.ps1` e verificar no menu em jogo que `Save: SRAM` / `Save: FLASH 128K [cfg]` aparece sem sobrepor opções nem footer.

## Edge Cases

- IF `first_load != 0` (nenhuma ROM aberta) THEN `submenu_main` SHALL omit the `Save:` status line.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| STUI-01 | P1: Exibir Tipo de Backup | Design | Pending |
| STUI-02 | P1: Exibir Tipo de Backup | Design | Pending |
| STUI-03 | P1: Exibir Tipo de Backup | Design | Pending |

**Coverage:** 3 total, 0 mapped to tasks, 3 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Memory API (`source/src/memory.h`) | STUI-01 |
| In-Game Menu (`submenu_main` em `source/src/gui.c`) | STUI-02, STUI-03 |

## Success Criteria

- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] `Save: <label>` é exibido apenas com ROM carregada e sem sobrepor botões ou itens do menu.
