# 🎨 Design System & Artes — ShadowGBA (Pixel GBA)

Este documento registra a identidade visual **ShadowGBA** definida para o fork, os protótipos no Doop e as especificações das artes geradas para o PSP (`EBOOT.PBP`).

---

## 🖌️ Paleta de Cores (Direção Pixel GBA — Dark)

| Token | Hex | Uso |
| --- | --- | --- |
| `--color-pixel-ground` | `#050d18` | Fundo principal (azul meia-noite) |
| `--color-pixel-ground-2` | `#0a1828` | Painéis, topbar, lista e rodapé |
| `--color-pixel-border` | `#1e3a55` | Bordas pixeladas e divisórias |
| `--color-pixel-ink` | `#f4ecd8` | Texto principal (creme) |
| `--color-pixel-ink-muted` | `#c9bf9e` | Texto secundário / legendas |
| `--color-pixel-accent` | `#f5a623` | Seleção ativa, títulos e ícones de botão (âmbar) |
| `--color-pixel-accent-2` | `#e08a14` | Estado hover/ênfase do âmbar |
| `--color-pixel-ok` | `#7bc96f` | Badge `SAVED` / sucesso |
| `--color-pixel-danger` | `#e05545` | Diálogo destrutivo (`OVERWRITE?`) |

### Tipografia de Referência (Protótipos)
- **Display:** `Press Start 2P`, monospace
- **Corpo:** `IBM Plex Sans`, sans-serif
- **Resolução alvo:** `480 × 272 px` (tela nativa do PSP)

---

## 🎮 Convenção de Controles PSP

Todas as telas do tema **Pixel GBA** seguem:
- **Círculo (`○`)**: Confirmar / Selecionar / Launch / Edit
- **X (`×`)**: Voltar / Cancelar / Close
- **Triângulo (`△`)**: Pasta (`Folder` — alterna foco entre ROMs e pastas na biblioteca)
- **Quadrado (`□`)**: Opções (`Options` — abre o modal `LIBRARY OPTIONS` na biblioteca)
- **Select**: Alterna visão na biblioteca (`All` → `Favorites` → `Recent`)
- **L / R**: Salta `±5` itens em submenus longos (`Emulator`, `Speed`, `Link`, `Gamepad`, `Analog`)
- **D-Pad (`▲▼`)**: Navegar

> Nos protótipos HTML do Doop os ícones usam SVG inline para evitar glifos ausentes ou ambíguos em exportação.

---

## 🖼️ Kit de Artes PSP (`docs/assets/`)

| Arquivo | Dimensão | Formato | Uso no PSP |
| --- | --- | --- | --- |
| `ICON0.PNG` | `144 × 80 px` | PNG | Ícone do app no menu XMB |
| `PIC1.PNG` | `480 × 272 px` | PNG | Wallpaper de fundo do XMB (lado esquerdo escuro para legibilidade) |
| `PIC0.PNG` | `310 × 180 px` | PNG (RGBA transparente) | Logo flutuante `ShadowGBA / FOR PSP` sobre o `PIC1.PNG` |
| `PIC0_SOLID.PNG` | `310 × 180 px` | PNG | Versão alternativa do `PIC0` com fundo sólido `#050d18` |
| `SPLASH.PNG` | `480 × 272 px` | PNG | Tela de abertura opcional do emulador |
| `NO_COVER.PNG` | `124 × 84 px` | PNG | Placeholder padrão para jogos sem capa na biblioteca |

> Opcionais futuros para `EBOOT.PBP`: `ICON1.PMF` (ícone animado `144×80`) e `SND0.AT3` (áudio curto em loop).

---

## 🗂️ Protótipos no Doop

- **Canvas:** `r6LdwY6bcY` — página **Pixel GBA** (`W2un-2T9_h`)
- **Telas principais (`480×272`):**
  - `kS3Z4snZQR` — *Pixel GBA — Game Library* (lista com badges `DIR`/`GBA` separados dos nomes, `NO_COVER.PNG` e rodapé `○ / × / △ / □`)
  - `j4TuAeom16` — *Pixel GBA — Game Library (empty)*
  - `YhqA-bssH7` — *Pixel GBA — In-Game Menu*
  - `rjqy5dBNL5` — *Pixel GBA — Save / Load Slots* (com modal de confirmação de sobrescrita)
  - `NV07Gxz519` — *Pixel GBA — Settings*
- **Pranchas de identidade visual (`480×272`):**
  - `-gFWspSf34` — *ShadowGBA — Splash Screen*
  - `MYCwMAPN58` — *ShadowGBA — PSP XMB Preview* (`PIC1 + PIC0 + ICON0`)
  - `CRqL08QHpr` — *ShadowGBA — PSP Assets Sheet*

> **Status de implementação:** O tema **Pixel GBA** está implementado em `source/src/gui.c` / `source/src/video.c` (incluindo `library-ux-and-visuals`, `quick-fixes-and-hygiene`, `performance-and-cache`, `usability-polish` e `portuguese-br`): suporte a **Português (BR)** ASCII-safe com data **`dia/mes/ano`**, metadados e `Played: Xh Ym` ao lado da capa (`source/src/metadata.{h,c}`, `source/src/library_meta.{h,c}`), favoritos (`■`), chips `Library [FAV]` / `[REC]` / `[FLT]`, modal **`LIBRARY OPTIONS`** com busca ASCII, preview em cache de slots e `Auto-Save`, rolagem vertical automática em `menu()`, salto `L`/`R` (`±5`) em submenus, toasts de save/load/auto-save, topbar limpa em `Menu` e `Emulator options`, **6 modos de filtro visual** (`Off`, `LCD Grid`, `GBA Color`, `LCD+Color`, `Scanlines`, `Scan+Color`) com display lists `GU_CALL` pré-compilados, e indicadores de sessão Ad-Hoc em âmbar (`[LINK ON]` em gameplay, `LINK ON [NO RWD/FF]` no menu principal, telemetria `MEM:%luK` e popup `"Rewind disabled in Ad-Hoc"`). A mesma paleta e ícones SVG inline também são usados na UI web e no **`PspPreview.svelte`** (`480×272`) do **ShadowGBA Scraper** ([`tools/scraper/README.md`](../tools/scraper/README.md)). Os frames no Doop continuam como referência visual.
