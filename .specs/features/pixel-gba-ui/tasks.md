# ShadowGBA Pixel GBA UI & Branding Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/pixel-gba-ui/design.md`
**Status**: Approved

---

## Test Coverage Matrix

> Generated from codebase (`source/Makefile`, `AGENTS.md`) and spec. Guidelines found: `AGENTS.md`, `source/Makefile`. Repositório em C/PSPSDK não possui suite de testes unitários automatizados; o gate determinístico é a compilação cruzada via Docker (`pspdev/pspdev:latest`) + validação visual no `PPSSPP 2.0.2`.

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Packaging (`Makefile`, `res/*`) | none | Build gate: `pack-pbp` gera todos os slots não-nulos | `source/Makefile`, `source/res/*` | `scripts/build-psp.ps1` |
| Generated Asset Header (`no_cover_art.h`) | none | Build gate: header compila limpo com dimensões `124×84` | `source/src/no_cover_art.h` | `scripts/build-psp.ps1` |
| UI Rendering (`gui.c`) | none | Build gate + verificação visual no PPSSPP (`480×272`) | `source/src/gui.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da fase de UI | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` + screenshot/inspeção no `PPSSPP` |
| Build | Após tarefas de empacotamento/assets | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

---

## Execution Plan

Phases are ordered and run sequentially - each phase completes before the next begins, and tasks within a phase execute in order. Total: **7 tasks** (fits a single inline batch, no sub-agents needed).

### Phase 1: Branding & Assets

```
T1 → T2
```

### Phase 2: Theme & Game Library

```
T3 → T4 → T5
```

### Phase 3: Menus, Overwrite Dialog & Settings

```
T6 → T7
```

---

## Task Breakdown

### T1: Empacotar título `ShadowGBA` e artes `ICON0`/`PIC0`/`PIC1` no `EBOOT.PBP`

**What**: Copiar `docs/assets/ICON0.PNG`, `PIC0.PNG` e `PIC1.PNG` para `source/res/` e configurar `PSP_EBOOT_TITLE = ShadowGBA`, `PSP_EBOOT_ICON`, `PSP_EBOOT_PIC0` e `PSP_EBOOT_PIC1` em `source/Makefile`.
**Where**: `source/Makefile`
**Depends on**: None
**Reuses**: `docs/assets/ICON0.PNG`, `docs/assets/PIC0.PNG`, `docs/assets/PIC1.PNG`
**Requirement**: BRAND-01, BRAND-02, BRAND-03

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] `source/Makefile` define `PSP_EBOOT_TITLE = ShadowGBA`, `PSP_EBOOT_ICON = res/ICON0.png`, `PSP_EBOOT_PIC0 = res/PIC0.PNG`, `PSP_EBOOT_PIC1 = res/PIC1.PNG`
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` com exit code `0`
- [x] Saída do `pack-pbp` mostra tamanhos > 0 para `PARAM.SFO`, `ICON0.PNG`, `PIC0.PNG`, `PIC1.PNG` e `TempGBA.prx`

**Tests**: none
**Gate**: build
**Commit**: `feat(branding): empacota titulo ShadowGBA e artes XMB no EBOOT.PBP`

---

### T2: Gerar header estático `source/src/no_cover_art.h` a partir de `NO_COVER.PNG`

**What**: Criar script `scripts/gen-cover-header.mjs` (usando `sharp` ou conversor PNG) que gera `source/src/no_cover_art.h` com `NO_COVER_WIDTH = 124`, `NO_COVER_HEIGHT = 84` e `no_cover_pixels[]` em `COLOR15`.
**Where**: `source/src/no_cover_art.h`
**Depends on**: T1
**Reuses**: `docs/assets/NO_COVER.PNG`
**Requirement**: LIB-03, LIB-05

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] `source/src/no_cover_art.h` existe com `124 * 84 = 10416` valores `u16` em formato `COLOR15`
- [x] Header é válido em C sem warnings adicionais quando incluído
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1`

**Tests**: none
**Gate**: build
**Commit**: `feat(assets): adiciona bitmap COLOR15 de NO_COVER.PNG em header C`

---

### T3: Atualizar paleta **Pixel GBA** e helpers de topbar/footer/ícones PSP em `gui.c`

**What**: Substituir as constantes `COLOR_*` pela paleta **Pixel GBA** (`COLOR15`) e adicionar helpers para topbar (`ShadowGBA`), footer com ícones pixel (`○`, `×`, `△`, `□`), badge `DIR`/`GBA` e blit de `no_cover_pixels`.
**Where**: `source/src/gui.c`
**Depends on**: T2
**Reuses**: `COLOR15`, `draw_box_fill`, `draw_box_line`, `print_string`, `source/src/no_cover_art.h`
**Requirement**: THEME-01, THEME-02, THEME-03, CTRL-01

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] Constantes `COLOR_*` refletem exatamente `#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#c9bf9e`, `#f5a623`, `#7bc96f`, `#e05545` em `COLOR15`
- [x] Helpers `draw_pixel_topbar`, `draw_pixel_footer`, `draw_entry_badge` e `draw_no_cover_art` compilam sem erros
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1`

**Tests**: none
**Gate**: quick
**Commit**: `feat(ui): aplica paleta Pixel GBA e helpers de barra/controles PSP`

---

### T4: Redesenhar Game Library (`load_file`) em duas colunas com `NO_COVER.PNG`

**What**: Atualizar `load_file` em `source/src/gui.c` para exibir coluna esquerda (`210 px`) com badges fixos `DIR`/`GBA` separados dos nomes (`>= 8 px`) e truncamento seguro com `...`, painel direito com `NO_COVER.PNG` (`124×84`) + título/arquivo/tamanho, e estado vazio (`NO GAMES FOUND`) com `× Back` / `□ Options`.
**Where**: `source/src/gui.c`
**Depends on**: T3
**Reuses**: Helpers da T3 e `load_file` existente
**Requirement**: LIB-01, LIB-02, LIB-03, LIB-04, LIB-05

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] Badges `DIR`/`GBA` nunca se sobrepõem aos nomes (inclusive linha focada e nomes longos)
- [x] Painel direito mostra `NO_COVER.PNG` centralizado e metadados do item focado
- [x] Estado vazio exibe `NO GAMES FOUND` + `/roms/gba` e permite sair com `×`
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1`

**Tests**: none
**Gate**: quick
**Commit**: `feat(ui): redesenha Game Library em duas colunas com NO_COVER`

---

### T5: Atualizar rodapé e visual do In-Game Menu (`menu`) e Settings

**What**: Aplicar `draw_pixel_topbar`, `draw_pixel_footer` (`○ Select/Edit`, `× Close/Back`, `▲▼ Navigate`), destaque âmbar e cabeçalhos de seção nos menus existentes em `source/src/gui.c`.
**Where**: `source/src/gui.c`
**Depends on**: T4
**Reuses**: Helpers da T3 e `menu()` existente
**Requirement**: MENU-01, SET-01

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] In-Game Menu centralizado acima do rodapé sem colisão
- [x] Settings exibe seções organizadas com destaque âmbar e rodapé `○ Edit`, `× Back`
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1`

**Tests**: none
**Gate**: quick
**Commit**: `feat(ui): atualiza visual e rodapes do In-Game Menu e Settings`

---

### T6: Atualizar Save/Load Slots e confirmação visual `OVERWRITE?`

**What**: Ajustar a apresentação dos slots de savestate com badges `SAVED`/`EMPTY`, destaque âmbar no foco e confirmação `OVERWRITE?` destacada em `#e05545` antes de sobrescrever slot ocupado.
**Where**: `source/src/gui.c`
**Depends on**: T5
**Reuses**: Helpers da T3 e lógica de savestate existente
**Requirement**: SAVE-01, SAVE-02

**Tools**:
- MCP: NONE
- Skill: NONE

**Done when**:
- [x] Slots mostram estado `SAVED`/`EMPTY` claramente dentro de `480×272` com rodapé visível
- [x] Sobrescrita exige confirmação e cancelar (`×`) aborta sem gravar
- [x] Build gate passa: `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1`

**Tests**: none
**Gate**: quick
**Commit**: `feat(ui): atualiza visual de save slots e confirmacao de sobrescrita`

---

### T7: Validação visual completa no PPSSPP (`480×272`) e registro de evidências

**What**: Executar `source/EBOOT.PBP` no `PPSSPP 2.0.2` (`scripts/run-ppsspp.ps1`), capturar screenshots das telas principais e registrar evidências em `.specs/features/pixel-gba-ui/validation.md`.
**Where**: `.specs/features/pixel-gba-ui/validation.md`
**Depends on**: T6
**Reuses**: `scripts/run-ppsspp.ps1`, `winapp` MCP
**Requirement**: BRAND-03, THEME-02, LIB-01, LIB-02, LIB-03, LIB-04, MENU-01, SAVE-01, SET-01

**Tools**:
- MCP: `winapp`
- Skill: NONE

**Done when**:
- [x] `source/EBOOT.PBP` abre sem erro no PPSSPP (`PPSSPP v2.0.2 - ShadowGBA` com `ICON0.png`)
- [x] Game Library ao vivo validada no PPSSPP com BIOS + 10 ROMs reais (`NO_COVER.PNG`, badges `GBA`/`DIR` sem sobreposição e truncamento limpo)
- [x] `validation.md` preenchido com veredito e evidências

**Tests**: none
**Gate**: full
**Commit**: `docs(validation): registra evidencias visuais da UI Pixel GBA no PPSSPP`

---

## Phase Execution Map

```
Phase 1 → Phase 2 → Phase 3

T1 → T2 → T3 → T4 → T5 → T6 → T7
```

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: Empacotar título e artes no `Makefile` | 1 arquivo de build + assets | ✅ Granular |
| T2: Gerar `no_cover_art.h` | 1 header gerado | ✅ Granular |
| T3: Paleta e helpers em `gui.c` | 1 arquivo (helpers) | ✅ Granular |
| T4: Redesenhar Game Library (`load_file`) | 1 função principal | ✅ Granular |
| T5: Visual de In-Game Menu e Settings | 1 camada de menu | ✅ Granular |
| T6: Save/Load Slots + `OVERWRITE?` | 1 fluxo de savestate | ✅ Granular |
| T7: Validação no PPSSPP | 1 relatório de validação | ✅ Granular |

---

## Diagram-Definition Cross-Check

| Task | Depends On (task body) | Diagram Shows | Status |
| --- | --- | --- | --- |
| T1 | None | start of Phase 1 | ✅ Match |
| T2 | T1 | T1 → T2 | ✅ Match |
| T3 | T2 | Phase 1 → Phase 2 (T3) | ✅ Match |
| T4 | T3 | T3 → T4 | ✅ Match |
| T5 | T4 | T4 → T5 | ✅ Match |
| T6 | T5 | Phase 2 → Phase 3 (T6) | ✅ Match |
| T7 | T6 | T6 → T7 | ✅ Match |

---

## Test Co-location Validation

| Task | Code Layer Created/Modified | Matrix Requires | Task Says | Status |
| --- | --- | --- | --- | --- |
| T1 | Packaging (`Makefile`, `res/*`) | none | none | ✅ OK |
| T2 | Generated Asset Header (`no_cover_art.h`) | none | none | ✅ OK |
| T3 | UI Rendering (`gui.c`) | none | none | ✅ OK |
| T4 | UI Rendering (`gui.c`) | none | none | ✅ OK |
| T5 | UI Rendering (`gui.c`) | none | none | ✅ OK |
| T6 | UI Rendering (`gui.c`) | none | none | ✅ OK |
| T7 | Validation Report (`validation.md`) | none | none | ✅ OK |
