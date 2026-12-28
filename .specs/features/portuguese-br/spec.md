# Portuguese (BR) Language Support Specification

## Problem Statement

O ShadowGBA atualmente suporta apenas quatro idiomas (`option_language` `0..3`: Japonês, Inglês, Chinês Simplificado e Chinês Tradicional) em `source/src/message.{h,c}` e `source/src/text/message_ansi.h`, com `option_language` truncado por `% 4` em `source/src/gui.c:3575` e sem detecção automática de `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`). Além disso, os textos adicionados pelo tema **Pixel GBA** diretamente em `source/src/gui.c` (topbar, rodapé, modal `LIBRARY OPTIONS`, `Played:`, `Speed & Audio`, `Link Cable`, `LCD filter`, `Rewind`, `BIOS mode`, `Auto-save`, `Solar level`, `Save type` e toasts) permanecem fixos em inglês. Como o renderizador `mh_print.c` suporta apenas ASCII `0x20..0x7E` (além de katakana Shift-JIS e ícones de bateria/GBA), strings UTF-8 com acentos renderizariam caracteres inválidos ou espaços.

## Goals

- [ ] Expandir `message[4][MSG_END]` para `message[5][MSG_END]` em `source/src/message.{h,c}` e adicionar o bloco completo **Português (BR)** ASCII-safe no índice `4` de `source/src/text/message_ansi.h`, mais o rótulo `MSG_LANG_PTBR` (`"Portugues (BR)"`) nos 5 idiomas.
- [ ] Atualizar `source/src/gui.c` para listar `5` idiomas em `language_option[]`, validar `file_options[14] % 5` (mantendo `tempgba.cfg` com `41` words intacto) e auto-selecionar `option_language = 4` quando o sistema PSP retornar `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`).
- [ ] Adicionar helper enxuto `tr(en, pt)` (`option_language == 4 ? pt : en`) em `source/src/gui.c` para traduzir todas as telas e opções customizadas do tema **Pixel GBA** (topbar, rodapé, `LIBRARY OPTIONS`, painel de detalhes, menus `Emulator options` / `Speed & Audio` / `Link Cable`, toasts e avisos), sem alterar Inglês, Japonês ou Chinês.
- [ ] Validar em host (`gcc -Wall -Wextra -Werror`) a paridade estrutural de `message[5][MSG_END]` (nenhum slot `NULL` ou vazio inesperado, zero bytes não-ASCII no bloco PT-BR e especificadores `printf` compatíveis com o bloco Inglês), compilar `EBOOT.PBP` via Docker e verificar visualmente no PPSSPP (`480×272`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Alteração de fonte bitmap (`shinonomefont.c` / `gbkfont.c`) para suportar UTF-8/Latin-1 acentuado | Escopo maior de fonte; PT-BR ASCII-safe garante leitura nítida e imediata no PSP e segue o padrão de `metadata.c`. |
| Tradução do `ShadowGBA-Scraper` (`tools/scraper/`) | Já está integralmente em Português (BR). |
| Alteração do layout de `tempgba.cfg` (`41` words) | `file_options[14]` já armazena `option_language`; basta trocar `% 4` por `% 5`. |
| Alteração em `message_ansi.h` para Inglês, Chinês Simplificado ou Chinês Tradicional (exceto inclusão de `MSG_LANG_PTBR`) | Evita regressões em idiomas já existentes. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Conjunto de caracteres em PT-BR | ASCII imprimível (`0x20..0x7E`, sem acentos/cedilha UTF-8) | `mh_print.c:69-89` ignora/substitui bytes fora de `0x20..0x7E` por espaço; evita glifos quebrados. | y |
| Índice do idioma PT-BR | `option_language = 4` (`LANG_PTBR`) | Preserva `0=JP`, `1=EN`, `2=CHS`, `3=CHT` em configs `tempgba.cfg` existentes. | y |
| Detecção automática do sistema PSP | `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`) → `option_language = 4` | Constante confirmada em `<psputility_sysparam.h>` no `pspdev/pspdev:latest`. | y |
| Tradução dos rótulos customizados de `gui.c` | Helper inline `tr(en, pt)` (`option_language == 4 ? pt : en`) | Cobre 100% da UI Pixel GBA com impacto mínimo e zero risco para JP/EN/CHS/CHT. | y |
| Rótulo de exibição de `MSG_LANG_PTBR` | `"Portugues (BR)"` nos 5 idiomas | Permite reconhecer e voltar ao idioma mesmo se o usuário trocar para Japonês ou Chinês por engano. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `load_config_file()` aplica `% 5` em `file_options[14]` (nunca indexa `message[]` fora de `0..4`); `language_option[]` tem exatamente `5` entradas correspondendo ao limite `5` de `STRING_SELECTION_ACTION_OPTION` em `emulator_options[]`.
- **Format-string safety:** Toda entrada do bloco `message[4]` (Português BR) que corresponde a uma string formatada em `message[1]` (Inglês) deve preservar exatamente a mesma sequência de especificadores `%` (`%s`, `%d`, `%2d`, `%02d`, `%04d`, etc.) e zero bytes UTF-8 fora de `0x20..0x7E` (exceto códigos de ícones `FONT_*_GBK` usados no original).
- **Layout bounds (`480×272`):** Rótulos em PT-BR respeitam a largura das colunas do menu esquerdo (`PIXEL_LIST_W`), da topbar (`title_x >= 120`) e do rodapé (`480 px`), evitando sobreposição ou corte visual.
- **State-transition integrity:** Ao alterar `Language` em `Emulator options`, `menu_exit` fecha/reabre ou redesenha imediatamente com o novo idioma, e `menu_default()` detecta novamente `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`).
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`, `data lifecycle`): N/A (feature puramente local de i18n/UI).

## User Stories

### P1: Tabela de Mensagens PT-BR Completa e Segura (`message.h`, `message.c`, `message_ansi.h`) ⭐ MVP

**User Story**: As a Brazilian Portuguese speaker, I want all emulator menus, prompts, and error messages translated into PT-BR without broken characters or crashes so that I can configure and use ShadowGBA comfortably.

**Why P1**: Base obrigatória de internacionalização do emulador.

**Acceptance Criteria**:

1. The header `source/src/message.h` SHALL declare `MSG_LANG_PTBR` immediately after `MSG_LANG_CHT` and change the table declaration from `extern const char *message[4][MSG_END]` to `extern const char *message[5][MSG_END]`. <!-- ubiquitous -->
2. The file `source/src/text/message_ansi.h` SHALL define `MSG_LANG_PTBR` (`"Portugues (BR)"`) in all ANSI/GBK blocks and append the complete index-`4` Portuguese (BR) block matching every `MESSAGE_ITEM` slot (`0..MSG_END-1`), using ASCII-safe text (`0x20..0x7E` plus `FONT_*_GBK` constants matching English) and preserving the exact `printf` specifier sequence of `message[1]` (English), except zero-padded `%02d/%02d/%04d` on `MSG_MENU_DATE_FMT_1` and `MSG_STATE_MENU_DATE_FMT_1` per `I18N-09`. <!-- ubiquitous -->
3. The file `source/src/message.c` SHALL initialize `const char *message[5][MSG_END]` and include `MSG_LANG_PTBR` (`"Portugues (BR)"`) in the Japanese block (index `0`). <!-- ubiquitous -->

### P1: Seleção, Persistência e Auto-Detecção de PT-BR (`gui.c`) ⭐ MVP

**User Story**: As a PSP player, I want to select `Portugues (BR)` in Emulator options, have it saved across restarts, and have it auto-detected when my PSP system language is Portuguese.

**Why P1**: Sem o seletor, o clamp `% 5` e a detecção de sistema, o bloco `message[4]` ficaria inacessível.

**Acceptance Criteria**:

1. WHEN `emulator_options[]` exposes the Language selector in `source/src/gui.c` THEN `language_option[]` SHALL contain 5 entries ending with `MSG[MSG_LANG_PTBR]` and the option bound SHALL be `5`. <!-- event-driven -->
2. WHEN `load_config_file()` reads `tempgba.cfg` in `source/src/gui.c` THEN `option_language` SHALL be clamped with `% 5` while keeping `GPSP_CONFIG_NUM = 41` unchanged. <!-- event-driven -->
3. WHEN `load_config_file()` (no config file) or `menu_default()` detects `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` THEN `option_language` SHALL be set to `4`. <!-- event-driven -->

### P1: Tradução da UI Customizada Pixel GBA (`gui.c`) ⭐ MVP

**User Story**: As a Brazilian Portuguese speaker, I want ShadowGBA's custom Pixel GBA screens (Game Library, Library Options, Emulator options, Speed & Audio, Link Cable, footer hints, and toasts) to also appear in PT-BR so that the interface feels consistent instead of half-English.

**Why P1**: Cerca de metade dos textos visíveis no tema Pixel GBA vive diretamente em `gui.c`.

**Acceptance Criteria**:

1. The file `source/src/gui.c` SHALL provide `static inline const char *tr(const char *en, const char *pt)` returning `pt` when `option_language == 4` and `en` otherwise, keeping JP/EN/CHS/CHT completely unchanged. <!-- ubiquitous -->
2. WHEN `option_language == 4` THEN topbar titles, footer hints, `LIBRARY OPTIONS` modal, `SEARCH GAMES` modal, `OVERWRITE?` dialog, empty/detail panel labels (with and without metadata), custom `main_menu` / `emulator_menu` / `speed_menu` / `link_menu` entries and option values (`Desl.`, `Externa`, `Nenhum`, `Detalhado`), and save/load/auto-save/Ad-Hoc toasts SHALL render in ASCII-safe Portuguese (BR) without clipping or overlapping on `480×272`. <!-- event-driven -->
3. WHEN `option_language == 4` THEN `get_timestamp_string()` and empty savestate placeholders SHALL use `DD/MM/YYYY` (`dia/mes/ano`, zero-padded `%02d/%02d/%04d`) regardless of PSP `date_format`, leaving other languages respecting PSP system `date_format`. <!-- event-driven -->

## Edge Cases

- IF an existing `tempgba.cfg` (`31`, `32`, `40`, or `41` words) has `file_options[14]` equal to `0..3` THEN it SHALL keep loading the exact same language without migration errors; IF corrupted to `>= 5` THEN `% 5` clamps it safely into `0..4`.
- IF a user switches to Japanese/Chinese and wants to return to PT-BR THEN `MSG_LANG_PTBR` renders `"Portugues (BR)"` in all 5 language blocks.
- IF a PT-BR label is wider than its column (footer or `PIXEL_LIST_W`) THEN it SHALL use concise abbreviations (`Selec.`, `Conf.`, `Canc.`, `Veloc.`, `Config.`) verified visually in PPSSPP (`480×272`).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| I18N-01 | P1: Tabela de mensagens PT-BR | Phase 1 | Done |
| I18N-02 | P1: Tabela de mensagens PT-BR | Phase 1 | Done |
| I18N-03 | P1: Tabela de mensagens PT-BR | Phase 1 | Done |
| I18N-04 | P1: Seleção, persistência e auto-detecção | Phase 2 | Done |
| I18N-05 | P1: Seleção, persistência e auto-detecção | Phase 2 | Done |
| I18N-06 | P1: Seleção, persistência e auto-detecção | Phase 2 | Done |
| I18N-07 | P1: Tradução da UI Pixel GBA | Phase 2 | Done |
| I18N-08 | P1: Tradução da UI Pixel GBA | Phase 2 | Done |
| I18N-09 | P1: Tradução da UI Pixel GBA | Phase 2 | Done |

**Coverage:** 9 total, 9 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| `enum MESSAGE_ITEM` & `message[5][MSG_END]` (`source/src/message.{h,c}`) | I18N-01, I18N-03 |
| Bloco PT-BR índice `4` (`source/src/text/message_ansi.h`) | I18N-02 |
| `language_option[5]`, `% 5` clamp & `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`source/src/gui.c`) | I18N-04, I18N-05, I18N-06 |
| Helper `tr(en, pt)` & rótulos Pixel GBA (`source/src/gui.c`) | I18N-07, I18N-08, I18N-09 |

## Success Criteria

- [ ] Script de verificação C/Python em host confirma: `message[5][MSG_END]` tem 5 blocos completos sem ponteiros `NULL`, bloco `4` (PT-BR) possui 100% de strings com bytes ASCII seguros (além dos ícones `FONT_*_GBK` e `○`/`×`/`□`/`△`/`↑`/`↓`/`←`/`→` usados no bloco Inglês) e mesma sequência de especificadores `printf` que o bloco Inglês (`message[1]`).
- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` e zero novos warnings em `message.c`.
- [ ] Verificação ao vivo no PPSSPP (`480×272`) em `Portugues (BR)` captura e confirma Game Library (`Biblioteca`, `Jogado:`, rodapé), `LIBRARY OPTIONS` (`OPCOES DA BIBLIOTECA`), `Menu` principal e `Opcoes do Emulador` (`Idioma: Portugues (BR)`) sem corte nem sobreposição.