# Library UX, Save State Previews & LCD Visual Filter Specification

## Problem Statement

Na biblioteca do PSP (`load_file()` em `source/src/gui.c`), não há favoritos, jogos recentes, busca nem filtros por gênero/ano, tornando bibliotecas grandes lentas de navegar; além disso, os rótulos do rodapé `△ Folder` e `□ Options` não refletem ações dedicadas na tela. No menu em jogo, `Load Auto-Save` não exibe miniatura nem timestamp antes de carregar `<rom>_auto.svs`, e pairar em `Save state` / `Load state` no menu principal não atualiza o preview para o slot selecionado. Por fim, `video.c` oferece apenas filtro bilinear on/off, sem simulação leve de grade LCD GBA ou correção de cor acelerada via GU/LUT.

## Goals

- [ ] Criar módulo `source/src/library_meta.{h,c}` testável em host para gerenciar Favoritos (`favorites.txt`, até `128`), Recentes (`recent.txt`, até `20`), busca por substring case-insensitive e filtros por `genre`/`year`.
- [ ] Integrar modos `All` / `Favorites` / `Recent`, marcador `[★]` (`*`), busca e filtros na Game Library (`gui.c`) usando `SELECT` (atalho de modo), `△` (focar coluna de pastas / subir), e `□` (modal `Library Options`).
- [ ] Exibir miniatura (`240×160`) e timestamp em cache tanto nos slots `0..9` (`Save state` / `Load state` no menu principal e submenu) quanto em `Load Auto-Save` (`<rom>_auto.svs`).
- [ ] Adicionar 6 modos visuais leves (`Off`, `LCD Grid`, `GBA Color`, `LCD+Color`, `Scanlines`, `Scan+Color`) em `source/src/video.{h,c}` e `emulator_options` (`gui.c`), persistindo `option_lcd_filter` no `tempgba.cfg` (`41` words, retrocompatível com `31`, `32`, `40`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Teclado virtual Unicode completo na biblioteca | Fontes ASCII/bitmap de `480×272` tornam busca ASCII (`A-Z`, `0-9`, espaço) muito mais rápida e enxuta. |
| Shaders GLSL ou filtros pesados (xBRZ, HQ2x) | Hardware PSP não possui shaders programáveis e CPU 333 MHz perderia 60 FPS. |
| Modificar formato binário de arquivos `.svs` | Quebraria compatibilidade com save states existentes. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Persistência de favoritos/recentes | `favorites.txt` (128 máx) e `recent.txt` (20 máx) em `main_path`, 1 filename por linha | Simples, legível, editável no PC e sem alterar `tempgba.cfg`. | y |
| Controle `□ Options` na biblioteca | Abre overlay `Library Options` (View, Favorite, Genre, Year, Search, Clear) | Alinha o rodapé real (`△ Folder`, `□ Options`) à convenção Pixel GBA (`○` confirma, `×` volta). | y |
| Implementação de `LCD Grid` / `GBA Color` | Overlay alpha `256×256` em `bitbilt_gu()` para `LCD Grid`; LUT 15-bit `64 KB` pré-computada (ou cópia filtrada) apenas quando `GBA Color` está ligado | Zero custo quando `Off`, 60 FPS leves no PSP e visual perceptível no PPSSPP. | y |
| Persistência de `option_lcd_filter` | Word `40` em `tempgba.cfg` (`GPSP_CONFIG_NUM = 41`), aceitando `31`, `32`, `40` e `41` | Mesmo padrão testado em `config-persistence` (PR #13). | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `library_meta` aplica cap estrito de `128` favoritos, `20` recentes, `MAX_QUERY_LEN = 24` e `MAX_FACET_LEN = 32`; `option_lcd_filter` sofre clamp `% 6` em load/save.
- **Failure / partial-failure states:** IF `favorites.txt` ou `recent.txt` estiverem ausentes/corrompidos THEN iniciar lista vazia sem crash; IF `<rom>_auto.svs` não existir THEN exibir frame `"No auto-save"` sem sobrescrever `current_screen`.
- **State-transition integrity:** Trocar filtro ou modo de visualização reseta `selection[FILE_LIST] = 0`, `scroll_value[FILE_LIST] = 0`, `in_scroll[FILE_LIST] = 0` e limpa cache de metadados/capa apenas quando necessário; salvar favorito não perde foco da ROM quando em modo `All`.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`, `data lifecycle`): N/A (local single-user PSP UI/rendering).

## User Stories

### P1: Favoritos, Recentes, Busca e Filtros na Game Library ⭐ MVP

**User Story**: As a PSP player with many GBA ROMs, I want to favorite games, see recently played titles, and filter by name, genre, or year so that I can launch games quickly.

**Why P1**: Facilita o uso real em cartões SD grandes e dá função real aos botões `△ Folder` e `□ Options`.

**Acceptance Criteria**:

1. The module `source/src/library_meta.{h,c}` SHALL manage favorites (max `128`), MRU recents (max `20`, deduplicated, newest first), case-insensitive substring matching, and `genre`/`year` matching, with atomic persistence to `favorites.txt` and `recent.txt`. <!-- ubiquitous -->
2. WHEN a ROM is launched in `main.c` or `gui.c` THEN the system SHALL prepend its basename/filename to `recent.txt` via `library_meta_record_recent()`. <!-- event-driven -->
3. WHEN the user presses `SELECT` in `load_file()` THEN the system SHALL cycle the view mode `All → Favorites → Recent → All` and display the active chip (`[FAV]`, `[REC]`, or filter tag) in the topbar. <!-- event-driven -->
4. WHEN the user presses `△` in `load_file()` THEN the system SHALL switch focus to the folder list (`DIR_LIST`) or back to `FILE_LIST`, and pressing `□` SHALL open the `Library Options` overlay (`View`, `Toggle Favorite`, `Genre`, `Year`, `Search`, `Clear`). <!-- event-driven -->
5. IF a view/filter produces zero matching ROMs THEN the library pane SHALL display a clear empty-filter message (`"NO MATCHES"`) instead of crashing or hiding navigation. <!-- unwanted-behavior -->

### P1: Prévia Visual e Timestamp nos Save States e Auto-Save ⭐ MVP

**User Story**: As a PSP player, I want to see the screenshot thumbnail and timestamp of the focused manual slot or auto-save before loading so that I do not accidentally load the wrong progress.

**Why P1**: Evita perda acidental de progresso e unifica a experiência visual do menu em jogo.

**Acceptance Criteria**:

1. WHEN the user focuses `Save state` or `Load state` in `main_options` (or changes slot `0..9` inside `submenu_savestate`) THEN the system SHALL display the cached `240×160` snapshot and timestamp for `savestate_slot` (or `"Empty slot"` when missing). <!-- event-driven -->
2. WHEN the user focuses `Load Auto-Save` in `main_options` THEN the system SHALL load `<rom>_auto.svs` snapshot and timestamp once (cached per menu open) and display `"Auto-Save: <timestamp>"` beneath the preview (or `"Auto-Save: None"` when missing). <!-- event-driven -->

### P2: Filtro Visual LCD GBA e Correção de Cor via GU

**User Story**: As a PSP player, I want optional GBA LCD grid and color correction modes so that games look closer to original GBA hardware without losing performance.

**Why P2**: Melhora visual significativa sem impactar quem prefere imagem crua (`Off`).

**Acceptance Criteria**:

1. The module `source/src/video.{h,c}` SHALL support `option_lcd_filter` values `0` (`Off`), `1` (`LCD Grid`), `2` (`GBA Color`), `3` (`LCD+Color`), `4` (`Scanlines`), and `5` (`Scan+Color`), exposing `video_color_correct_pixel(u16 c)` (deterministic RGB555 gamma/desaturation matrix). <!-- ubiquitous -->
2. WHEN `option_lcd_filter` is `1` or `3` THEN `bitbilt_gu()` SHALL draw a subtle translucent LCD scanline/pixel grid overlay (horizontal + vertical, `0x32000000`) over the rendered GBA viewport; WHEN `4` or `5` THEN it SHALL draw horizontal-only CRT scanlines (`0x5A000000`). <!-- event-driven -->
3. WHEN `option_lcd_filter` is `2`, `3`, or `5` THEN `bitbilt_gu()` SHALL transform pixels through the precomputed 32K-entry `u16` color-correction LUT into a dedicated aligned texture buffer without modifying `screen_texture` in place (preserving clean screenshots and savestate snapshots). <!-- event-driven -->
4. The system SHALL expose `LCD filter: %s` in `emulator_options` (`source/src/gui.c`) and persist it in `tempgba.cfg` word `40` (`GPSP_CONFIG_NUM = 41`), maintaining backward compatibility with `31`, `32`, and `40`-word files. <!-- ubiquitous -->

## Edge Cases

- IF `favorites.txt` already contains `128` entries and the user adds a new favorite THEN `library_meta_toggle_favorite()` SHALL return `0` (not added) without overflowing the array.
- IF `favorites.txt` or `recent.txt` contains CRLF endings, blank lines, or duplicate entries THEN `library_meta_load_*()` SHALL trim, skip blanks, and deduplicate cleanly.
- IF `option_lcd_filter` is `Off` (`0`) THEN `bitbilt_gu()` SHALL skip both the LUT copy and grid overlay pass so zero extra overhead is paid.
- IF `tempgba.cfg` is `160` bytes (`40` words, pre-LCD) THEN `load_config_file()` SHALL restore words `0..39` and default `option_lcd_filter = 0`.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| LUX-01 | P1: Favoritos/Recentes/Busca/Filtros | Phase 1 | Verified |
| LUX-02 | P1: Favoritos/Recentes/Busca/Filtros | Phase 2 | Verified |
| LUX-03 | P1: Favoritos/Recentes/Busca/Filtros | Phase 2 | Verified |
| LUX-04 | P1: Favoritos/Recentes/Busca/Filtros | Phase 2 | Verified |
| LUX-05 | P1: Favoritos/Recentes/Busca/Filtros | Phase 2 | Verified |
| LUX-06 | P1: Prévia Save States e Auto-Save | Phase 2 | Verified |
| LUX-07 | P1: Prévia Save States e Auto-Save | Phase 2 | Verified |
| LUX-08 | P2: Filtro Visual LCD GBA | Phase 3 | Verified |
| LUX-09 | P2: Filtro Visual LCD GBA | Phase 3 | Verified |
| LUX-10 | P2: Filtro Visual LCD GBA | Phase 3 | Verified |
| LUX-11 | P2: Filtro Visual LCD GBA | Phase 3 | Verified |

**Coverage:** 11 total, 11 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Library state module (`source/src/library_meta.{h,c}`) | LUX-01 |
| Game Library UI (`load_file()` in `source/src/gui.c`, launch hook in `main.c`) | LUX-02, LUX-03, LUX-04, LUX-05 |
| Save State / Auto-Save preview (`source/src/gui.c`) | LUX-06, LUX-07 |
| Video LCD / Color filter (`source/src/video.{h,c}`) | LUX-08, LUX-09, LUX-10 |
| Config persistence word `40` + menu (`source/src/gui.c`) | LUX-11 |

## Success Criteria

- [ ] Testes unitários C em host (`gcc -Wall -Wextra -Werror`) passam para `library_meta.c` e `video_color_correct_pixel()` / LUT.
- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0`.
- [ ] Capturas no PPSSPP confirmam Game Library com chip/favorito/opções, preview de Auto-Save/Save State e filtro LCD/GBA Color em jogo.
