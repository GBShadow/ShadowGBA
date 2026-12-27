# ShadowGBA Pixel GBA UI & Branding Specification

## Problem Statement

O fork **ShadowGBA** ainda exibe a identidade visual legada do `TempGBA4PSP-mod` (`TempGBA mod`, `res/ICON0.png` antigo, sem `PIC0`/`PIC1`, paleta azul-acinzentada genérica e menu de texto simples). Precisamos aplicar no emulador C/PSP real a identidade **ShadowGBA** e o design **Pixel GBA** aprovado no Doop (`r6LdwY6bcY` / página `W2un-2T9_h`), garantindo legibilidade em `480×272`, controles consistentes (`○` confirmar, `×` voltar, `△` Folder, `□` Options) e compilação/execução verificáveis via Docker (`pspdev`) e **PPSSPP**.

## Goals

- [ ] Empacotar o `EBOOT.PBP` com título `ShadowGBA` e artes `ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` nas dimensões exatas do PSP.
- [ ] Aplicar a paleta **Pixel GBA** (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`, `#7bc96f`, `#e05545`) em todas as telas da UI em `480×272`.
- [ ] Exibir a biblioteca de jogos (`load_file`) com painel esquerdo (lista com badges `DIR`/`GBA` separados dos nomes e truncamento seguro) e painel direito (capa `NO_COVER.PNG`, título e metadados do arquivo selecionado).
- [ ] Padronizar dicas e ações de controle em todas as telas: **`○`** confirmar/selecionar, **`×`** voltar/cancelar, **`△`** Folder e **`□`** Options.
- [ ] Compilar o `EBOOT.PBP` via `scripts/build-psp.ps1` com exit code `0` e validar visualmente as telas no **PPSSPP** (`480×272`).

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Tema *Modern Contemporary* (página `1O1QJR4F3V` do Doop) | Aprovado apenas como direção alternativa de protótipo; esta spec cobre somente **Pixel GBA**. |
| Scraping / download automático de capas de jogos | Fora do escopo; jogos sem capa exibem `NO_COVER.PNG`. |
| Ícone animado (`ICON1.PMF`) e áudio XMB (`SND0.AT3`) | Opcionais futuros; o `EBOOT.PBP` MVP inclui `ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG`. |
| Alterações no núcleo de emulação (`cpu.c`, `sound.c`, `video.c`) | Risco de regressão desnecessário; o trabalho foca em branding, assets e UI (`gui.c`, `Makefile`, `res/`). |
| Publicar o repositório como público no GitHub | O usuário manteve `GBShadow/ShadowGBA` privado por enquanto. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Conversão da paleta hex para `COLOR15(r, g, b)` | Arredondamento padrão de 8-bit (`0..255`) para 5-bit (`0..31`, `v >> 3`): ground `#050d18` → `(0,1,3)`, ground-2 `#0a1828` → `(1,3,5)`, border `#1e3a55` → `(3,7,10)`, ink `#f4ecd8` → `(30,29,27)`, muted `#c9bf9e` → `(25,23,19)`, accent `#f5a623` → `(30,20,4)`, ok `#7bc96f` → `(15,25,13)`, danger `#e05545` → `(28,10,8)`. | `gui.c` usa `COLOR15(r,g,b)` nativo de 15 bits do PSP GU. | y |
| Integração do `PIC0.PNG` e `PIC1.PNG` no `EBOOT.PBP` | Copiar `docs/assets/ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` para `source/res/` e declarar `PSP_EBOOT_ICON`, `PSP_EBOOT_PIC0` e `PSP_EBOOT_PIC1` em `source/Makefile` (título `ShadowGBA`). | Suporte nativo do `build.mak` / `pack-pbp` do PSPSDK sem código extra em C. | y |
| `NO_COVER.PNG` no painel direito da biblioteca | Carregar `NO_COVER.PNG` (ou bitmap 15-bit embutido em header gerado a partir de `docs/assets/NO_COVER.PNG`) com fallback gracioso para caixa pixelada + texto `NO COVER` caso a textura falhe ao carregar. | Garante funcionamento mesmo se o `EBOOT.PBP` for movido sem pasta de assets externa. | y |
| Tela de `SPLASH.PNG` | Opcional (P3) exibida por até 1.5s ou pulada ao pressionar qualquer botão; não bloqueia o boot. | Mantém o boot rápido no PSP real. | y |
| Mapeamento físico de botões `○`/`×` | Respeitar a convenção solicitada no protótipo Pixel GBA (**`○`** confirmar/selecionar, **`×`** voltar/cancelar) nas telas de menu e biblioteca. | Solicitação explícita do usuário em todas as telas Pixel GBA. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** Nomes de ROM longos são truncados dentro da coluna esquerda (`210 px`) com `...` sem sobrepor o badge `DIR`/`GBA` nem invadir o painel direito.
- **Failure / partial-failure states:** Se a pasta de ROMs estiver vazia ou inacessível, a UI exibe estado vazio (`NO GAMES FOUND`) com instruções de `/roms/gba` sem travar. Se `NO_COVER.PNG` não puder ser carregada, exibe placeholder em texto centralizado.
- **State-transition integrity:** Ações destrutivas de save state (sobrescrever slot ocupado) exibem confirmação `OVERWRITE?` antes de gravar; cancelar (`×`) retorna aos slots sem modificar dados.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `data lifecycle`, `observability`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-user state.

---

## User Stories

### P1: Identidade Visual ShadowGBA & Assets no `EBOOT.PBP` ⭐ MVP

**User Story**: As a PSP player, I want ShadowGBA to show its own title and pixel-art `ICON0`/`PIC0`/`PIC1` in the PSP XMB so that my fork is clearly distinguishable from `TempGBA4PSP-mod`.

**Why P1**: Define a identidade oficial do fork e valida o pipeline de empacotamento `pack-pbp` do `EBOOT.PBP`.

**Acceptance Criteria**:

1. The `source/Makefile` SHALL set `PSP_EBOOT_TITLE = ShadowGBA` so `PARAM.SFO` identifies the app as `ShadowGBA`. <!-- ubiquitous -->
2. The `source/Makefile` SHALL bundle `source/res/ICON0.PNG` (`144×80`), `source/res/PIC0.PNG` (`310×180`), and `source/res/PIC1.PNG` (`480×272`) into `source/EBOOT.PBP` via `pack-pbp`. <!-- ubiquitous -->
3. WHEN `scripts/build-psp.ps1` runs THEN the system SHALL produce `source/EBOOT.PBP` with exit code `0` and non-zero byte entries for slots `[0] PARAM.SFO`, `[1] ICON0.PNG`, `[3] PIC0.PNG`, `[4] PIC1.PNG`, and `[6] TempGBA.prx`. <!-- event-driven -->

**Independent Test**: Executar `scripts/build-psp.ps1`, inspecionar a saída do `pack-pbp` (todos os slots esperados não-nulos) e abrir `source/EBOOT.PBP` no **PPSSPP** verificando título e ícone.

---

### P1: Paleta Pixel GBA & Barra de Controles Unificada ⭐ MVP

**User Story**: As a PSP player, I want consistent dark-blue, cream, and amber colors and clear PSP button hints across all screens so that menus remain readable on the `480×272` screen.

**Why P1**: Aplica a direção visual aprovada e garante a convenção de botões exigida pelo usuário (`○` confirmar, `×` voltar, `△` Folder, `□` Options).

**Acceptance Criteria**:

1. The UI palette constants in `source/src/gui.c` SHALL map to the Pixel GBA tokens (`ground=#050d18`, `ground-2=#0a1828`, `border=#1e3a55`, `ink=#f4ecd8`, `muted=#c9bf9e`, `accent=#f5a623`, `ok=#7bc96f`, `danger=#e05545`) using `COLOR15`. <!-- ubiquitous -->
2. WHILE any Pixel GBA screen (`Game Library`, `Empty Library`, `In-Game Menu`, `Save/Load Slots`, `Settings`) is displayed THEN the system SHALL render a top bar with `ShadowGBA` and screen title, and a bottom bar with button hints inside the `480×272` bounds without clipping. <!-- state-driven -->
3. WHEN a button hint bar is rendered THEN the system SHALL use **Circle (`○`)** for confirm/select/launch/edit, **Cross (`×`)** for back/cancel/close, **Triangle (`△`)** for `Folder`, and **Square (`□`)** for `Options`. <!-- event-driven -->
4. WHEN the user presses **Circle** in menus or library THEN the system SHALL confirm/open the focused item, and WHEN the user presses **Cross** THEN the system SHALL cancel/go back to the parent screen or resume play. <!-- event-driven -->

**Independent Test**: Navegar pelas telas no PPSSPP confirmando cores dark/amber, rodapé visível em `480×272` e funcionamento de `○`/`×` em cada transição.

---

### P1: Game Library em Duas Colunas com `NO_COVER.PNG` ⭐ MVP

**User Story**: As a PSP player, I want a balanced Game Library with folders/ROMs on the left and selected game info + cover placeholder on the right so that long filenames never collide with badges or icons.

**Why P1**: Resolve o principal problema visual reportado (sobreposição ícone/texto) e entrega o layout central do protótipo.

**Acceptance Criteria**:

1. WHILE `load_file` displays entries THEN the system SHALL render the left list column (`210 px` wide) with fixed-width `DIR` or `GBA` badges separated from the entry name by at least `8 px` so badge and text never overlap on focused or unfocused rows. <!-- state-driven -->
2. WHEN a filename exceeds the available text width of the left column THEN the system SHALL truncate the rendered label with `...` without overflowing into the right panel. <!-- event-driven -->
3. WHILE a valid ROM is focused in the list THEN the system SHALL display `NO_COVER.PNG` (`124×84` centered) in the right panel along with the game title, filename, and size. <!-- state-driven -->
4. IF no `.gba`/`.zip` files exist in the current directory THEN the system SHALL display the empty-library state (`NO GAMES FOUND` + `/roms/gba`) on the left and placeholder guidance on the right, with `× Back` and `□ Options` hints in the footer. <!-- unwanted-behavior -->
5. IF `NO_COVER.PNG` fails to decode at runtime THEN the system SHALL render a bordered dark box with centered `NO COVER` text instead of crashing or leaving garbage pixels. <!-- unwanted-behavior -->

**Independent Test**: Abrir uma pasta com ROMs de nomes curtos e longos (ex.: `Pokemon Emerald Version (U).gba`) e uma pasta vazia no PPSSPP, capturando screenshot de ambos os estados.

---

### P2: In-Game Menu, Save/Load Slots & Confirmação de Sobrescrita

**User Story**: As a PSP player, I want the In-Game Menu, Save/Load Slots, and Settings screens to match the Pixel GBA layout and show clear overwrite confirmation so that I do not accidentally lose a save state.

**Why P2**: Completa a consistência visual em todas as 5 telas prototipadas sem alterar a lógica interna de savestate.

**Acceptance Criteria**:

1. WHILE the In-Game Menu is open THEN the system SHALL draw a centered panel (`MENU`) with amber highlight on the focused option above the bottom footer (`○ Select`, `× Close`, `▲▼ Navigate`) without overlapping the footer. <!-- state-driven -->
2. WHILE the Save/Load Slots screen is open THEN the system SHALL display slots in a 2×2 grid with `SAVED` (`#7bc96f`) or `EMPTY` (`#1e3a55`) badges and keep the footer (`○ Confirm`, `× Cancel`, `▲▼ Navigate`) fully visible within `272 px` height. <!-- state-driven -->
3. WHEN the user selects an occupied save slot to save THEN the system SHALL display a bordered `OVERWRITE?` confirmation dialog highlighting the danger action (`#e05545`) and SHALL abort writing if the user presses **Cross** or selects `Cancel`. <!-- event-driven -->
4. WHILE the Settings screen is open THEN the system SHALL group options under section headers (`DISPLAY`, `AUDIO`, `PERFORMANCE`, `INPUT / SYSTEM`) with left-aligned labels and right-aligned values and support scrolling cleanly above the footer (`○ Edit`, `× Back`, `▲▼ Navigate`). <!-- state-driven -->

**Independent Test**: Abrir o menu em jogo no PPSSPP, navegar até Save/Load Slots, disparar confirmação de sobrescrita em slot ocupado, cancelar com `×`, e inspecionar Settings.

---

### P3: Tela de Splash Opcional (`SPLASH.PNG`)

**User Story**: As a PSP player, I want a brief `ShadowGBA` splash screen on startup so that launching the emulator feels polished.

**Why P3**: Melhoria estética opcional; não bloqueia nenhuma funcionalidade principal.

**Acceptance Criteria**:

1. WHERE splash screen is enabled THEN the system SHALL display `SPLASH.PNG` (`480×272`) on boot for at most `1500 ms` or dismiss immediately when any PSP button is pressed. <!-- optional-feature -->

**Independent Test**: Iniciar `source/EBOOT.PBP` no PPSSPP e verificar exibição da splash e skip ao pressionar um botão.

---

## Edge Cases

- IF a directory path is deeper than the topbar width THEN the system SHALL truncate the displayed path from the left (e.g., `.../gba/extra`) without overlapping the screen title.
- IF a save slot name is longer than the card width THEN the system SHALL clip/truncate it inside the card bounds without overwriting the `SAVED`/`EMPTY` badge.
- WHEN the user presses `×` in the empty library state THEN the system SHALL exit the browser safely without hanging or reading uninitialized list entries.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| BRAND-01 | P1: Identidade Visual ShadowGBA & Assets | Design | Pending |
| BRAND-02 | P1: Identidade Visual ShadowGBA & Assets | Design | Pending |
| BRAND-03 | P1: Identidade Visual ShadowGBA & Assets | Design | Pending |
| THEME-01 | P1: Paleta Pixel GBA & Barra de Controles | Design | Pending |
| THEME-02 | P1: Paleta Pixel GBA & Barra de Controles | Design | Pending |
| THEME-03 | P1: Paleta Pixel GBA & Barra de Controles | Design | Pending |
| CTRL-01 | P1: Paleta Pixel GBA & Barra de Controles | Design | Pending |
| LIB-01 | P1: Game Library em Duas Colunas | Design | Pending |
| LIB-02 | P1: Game Library em Duas Colunas | Design | Pending |
| LIB-03 | P1: Game Library em Duas Colunas | Design | Pending |
| LIB-04 | P1: Game Library em Duas Colunas | Design | Pending |
| LIB-05 | P1: Game Library em Duas Colunas | Design | Pending |
| MENU-01 | P2: In-Game Menu, Slots & Settings | Design | Pending |
| SAVE-01 | P2: In-Game Menu, Slots & Settings | Design | Pending |
| SAVE-02 | P2: In-Game Menu, Slots & Settings | Design | Pending |
| SET-01 | P2: In-Game Menu, Slots & Settings | Design | Pending |
| SPLASH-01 | P3: Tela de Splash Opcional | - | Pending |

**Coverage:** 17 total, 0 mapped to tasks, 17 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| `EBOOT.PBP` (`source/Makefile`, `source/res/*`) | BRAND-01, BRAND-02, BRAND-03 |
| Game Library (`load_file` em `source/src/gui.c`) | THEME-01, THEME-02, THEME-03, CTRL-01, LIB-01, LIB-02, LIB-03, LIB-05 |
| Game Library Empty (`load_file` em `source/src/gui.c`) | THEME-01, THEME-02, THEME-03, CTRL-01, LIB-04 |
| In-Game Menu (`menu` em `source/src/gui.c`) | THEME-01, THEME-02, THEME-03, CTRL-01, MENU-01 |
| Save / Load Slots (`gui.c`) | THEME-01, THEME-02, THEME-03, CTRL-01, SAVE-01, SAVE-02 |
| Settings (`gui.c`) | THEME-01, THEME-02, THEME-03, CTRL-01, SET-01 |
| Boot Splash (`main.c`, opcional) | SPLASH-01 |

---

## Success Criteria

- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` sem erros com `ShadowGBA`, `ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` empacotados.
- [ ] Screenshots capturados no **PPSSPP** confirmam zero sobreposição entre badges `DIR`/`GBA` e nomes de arquivos (inclusive nomes longos e linha selecionada).
- [ ] Todas as 5 telas respeitam paleta dark blue / cream / amber e controles **`○` confirmar / `×` voltar / `△` Folder / `□` Options**.
- [ ] `NO_COVER.PNG` aparece centralizado e sem overflow na área da capa.
- [ ] Nenhuma regressão no carregamento de ROMs ou na navegação básica do emulador.
