# ShadowGBA Pixel GBA UI & Branding Design

**Spec**: `.specs/features/pixel-gba-ui/spec.md`
**Status**: Draft

---

## Architecture Overview

A implementação mantém o núcleo de emulação (`cpu.c`, `memory.c`, `sound.c`, `video.c`) intacto e concentra todas as mudanças na camada de empacotamento (`source/Makefile`, `source/res/`) e na interface (`source/src/gui.c`, `source/src/no_cover_art.h` gerado a partir de `docs/assets/NO_COVER.PNG`).

```mermaid
graph TD
    A["docs/assets/* (PNGs pixel art)"] --> B["source/res/ICON0.PNG, PIC0.PNG, PIC1.PNG"]
    B --> C["source/Makefile (pack-pbp -> EBOOT.PBP)"]
    A --> D["scripts/gen-cover-header.py"]
    D --> E["source/src/no_cover_art.h (RGB555/COLOR15 bitmap)"]
    E --> F["source/src/gui.c (load_file / menu / settings / slots)"]
    G["source/src/input.c (O=SELECT, X=EXIT, □=BACK)"] --> F
    F --> H["PPSSPP 2.0.2 (480x272 verification)"]
```

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `COLOR15(r, g, b)` & `COLOR15_TO_32` | `source/src/video.h` / `source/src/gui.c:27` | Mapear diretamente a paleta hex **Pixel GBA** para cores nativas 15-bit do PSP GU. |
| `draw_box_line`, `draw_box_fill`, `clear_screen` | `source/src/gui.c` / `mh_print.c` | Desenhar bordas pixeladas, painéis, barra superior/inferior e destaque âmbar sem novas dependências. |
| `print_string`, `print_string_gbk` | `source/src/mh_print.c` / `ch_print.c` | Manter compatibilidade com caracteres ASCII e chinês já suportados pelo upstream. |
| `get_gui_input()` | `source/src/input.c:218-225` | Reaproveitar mapeamento existente: `PSP_CTRL_CIRCLE` → `CURSOR_SELECT`, `PSP_CTRL_CROSS` → `CURSOR_EXIT`, `PSP_CTRL_SQUARE` → `CURSOR_BACK`. |
| `build.mak` / `pack-pbp` | `source/Makefile` | Declarar `PSP_EBOOT_TITLE`, `PSP_EBOOT_ICON`, `PSP_EBOOT_PIC0`, `PSP_EBOOT_PIC1`. |

### Integration Points

| System | Integration Method |
| --- | --- |
| PSP XMB (`EBOOT.PBP`) | Slots `PARAM.SFO`, `ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` empacotados via `source/Makefile`. |
| Game Library (`load_file`) | Painel esquerdo (`210 px`) com badges `DIR`/`GBA` + truncamento, painel direito com bitmap `NO_COVER.PNG` (`124×84`) e metadados. |
| Menus (`menu`) | Topbar `ShadowGBA`, painéis centralizados com destaque âmbar, grid de slots `2×2` e rodapé `○ / × / △ / □`. |

---

## Components

### 1. Empacotamento de Identidade (`source/Makefile` + `source/res/`)

- **Purpose**: Embutir título `ShadowGBA` e artes `ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` no `EBOOT.PBP`.
- **Location**: `source/Makefile`, `source/res/ICON0.PNG`, `source/res/PIC0.PNG`, `source/res/PIC1.PNG`.
- **Interfaces**: `PSP_EBOOT_TITLE = ShadowGBA`, `PSP_EBOOT_ICON = res/ICON0.PNG`, `PSP_EBOOT_PIC0 = res/PIC0.PNG`, `PSP_EBOOT_PIC1 = res/PIC1.PNG`.
- **Dependencies**: `docs/assets/*.PNG`, `pspdev/pspdev:latest`.
- **Reuses**: `build.mak` / `pack-pbp`.

### 2. Header de Bitmap `NO_COVER` (`source/src/no_cover_art.h`)

- **Purpose**: Fornecer `NO_COVER.PNG` (`124×84`) como array estático `const u16 no_cover_pixels[124 * 84]` em formato nativo `COLOR15` do PSP para zero dependência de I/O externo em runtime.
- **Location**: `scripts/gen-cover-header.py` → `source/src/no_cover_art.h`.
- **Interfaces**: `NO_COVER_WIDTH`, `NO_COVER_HEIGHT`, `no_cover_pixels[]`.
- **Dependencies**: Python + Pillow (ou `sharp` via Node).
- **Reuses**: `docs/assets/NO_COVER.PNG`.

### 3. Tema & Helpers Visuais Pixel GBA (`source/src/gui.c`)

- **Purpose**: Centralizar paleta `COLOR15`, helpers de topbar/footer/badge e botões vetoriais (`○`, `×`, `△`, `□`) em `480×272`.
- **Location**: `source/src/gui.c`.
- **Interfaces**:
  - `draw_pixel_topbar(const char *screen_title)` — barra `32 px` com `ShadowGBA` em âmbar à esquerda e título à direita.
  - `draw_pixel_footer(int mode)` — barra `24–28 px` com dicas de botão `○`, `×`, `△`, `□` desenhadas com primitivas simples (`draw_box_line`/`draw_box_fill` ou pequenos ícones pixel).
  - `draw_no_cover_art(int x, int y)` — blit seguro de `no_cover_pixels` com fallback de caixa + `NO COVER`.
  - `draw_entry_badge(int x, int y, int is_dir, u16 color)` — badge fixo `DIR`/`GBA` separado do texto por `>= 8 px`.
- **Dependencies**: `no_cover_art.h`, `mh_print.c`, `input.c`.
- **Reuses**: `COLOR15`, `draw_box_fill`, `draw_box_line`, `print_string`.

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| Pasta de ROMs vazia ou inacessível | Exibir painel esquerdo `NO GAMES FOUND` + `/roms/gba` e painel direito informativo | Sem crash; usuário pressiona `×` para voltar |
| Falha/ausência de `no_cover_pixels` | Desenhar caixa `124×84` bordada com `NO COVER` centralizado | Placeholder legível sempre presente |
| Nome de arquivo longo (> espaço da coluna esquerda) | Truncar string com `...` respeitando largura máxima | Zero sobreposição com badge `DIR`/`GBA` ou painel direito |
| Cancelar sobrescrita de save state | Pressionar `×` ou escolher `Cancel` aborta gravação | Save existente permanece intacto |

---

## Risks & Concerns

| Concern | Location | Impact | Mitigation |
| --- | --- | --- | --- |
| `input.c` mapeia `PSP_CTRL_SQUARE` para `CURSOR_BACK` | `source/src/input.c:224` | No protótipo, `□` é `Options` e `×` é `Back/Cancel`. | Manter `○=SELECT`, `×=EXIT` e revisar o comportamento de `□`/`△` na biblioteca antes de alterar qualquer menu existente. |
| `source/src/gui.c` é grande (`~2511` linhas) e compilado com `-fcommon` | `source/src/gui.c` | Mudanças invasivas podem quebrar menus internos/chinês. | Alterações incrementais e isoladas por tarefa com build Docker após cada commit. |
| Sem testes unitários em C no repositório | Repositório | Validação automática via compilação + inspeção no PPSSPP. | Build gate (`scripts/build-psp.ps1`) após cada tarefa + validação visual em `480×272` no PPSSPP ao final. |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| Formato de `NO_COVER.PNG` em runtime | Array C estático `COLOR15` (`124×84`) gerado por script | Apenas `~20 KB` no binário; funciona mesmo sem pasta `assets/` ao lado do `EBOOT.PBP`. |
| Desenho de ícones `○`/`×`/`△`/`□` | Primitivas pixel/bitmap no próprio `gui.c` | Evita dependência de glifos Unicode ausentes na fonte bitmap do `mh_print.c`. |
| Escopo inicial | P1 + P2 (P3 Splash opcional fica por último) | Entrega MVP verificável rápido sem atrasar a biblioteca e os menus principais. |
