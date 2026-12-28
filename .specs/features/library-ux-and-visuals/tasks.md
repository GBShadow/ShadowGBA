# Library UX, Save State Previews & LCD Visual Filter Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Spec**: `.specs/features/library-ux-and-visuals/spec.md`
**Status**: Done

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| `source/src/library_meta.{h,c}` | unit | Favorites cap/toggle/dedup, recents MRU cap 20, CRLF/blank trim, substring search, genre/year filters, save/load roundtrip | `source/src/library_meta.*` | `gcc -Wall -Wextra -Werror` |
| `source/src/video.{h,c}` color LUT | unit | Pure RGB555 color-correction curve monotonicity, bounds `[0..31]`, idempotent black/white safety | `source/src/video.*` | `gcc -Wall -Wextra -Werror` |
| `source/src/gui.c`, `main.c`, `video.c` | build | Docker PSP build + PPSSPP screenshots (`480×272`) | `source/EBOOT.PBP` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após módulos host-testáveis | `gcc -Wall -Wextra -Werror` (no teste unitário) |
| Build | Ao final das fases | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

---

## Execution Plan

### Phase 1: Library Metadata Core

```
T1
```

### Phase 2: Game Library & Save State UI

```
T1 → T2 → T3
```

### Phase 3: LCD Filter, Color Correction & Config Persistence

```
T3 → T4 → T5 → T6
```

---

## Task Breakdown

### T1: Criar módulo `library_meta.{h,c}` e testes unitários C

**What**: Implementar favoritos (`favorites.txt`, cap 128), recentes MRU (`recent.txt`, cap 20), busca substring case-insensitive e filtros de gênero/ano com testes unitários host.
**Where**: `source/src/library_meta.{h,c}`, `source/Makefile`
**Depends on**: None
**Reuses**: padrão `LIBRARY_META_HOST_TEST` de `source/src/metadata.c`
**Requirement**: LUX-01

**Done when**:
- [x] Host test C compila com `-Wall -Wextra -Werror` e valida cap 128/20, dedup, CRLF, busca, gênero/ano e persistência

**Tests**: unit
**Gate**: quick
**Commit**: `feat(library): adiciona modulo library_meta para favoritos, recentes e filtros`

---

### T2: Integrar Favoritos, Recentes, Busca, Filtros e ações `△`/`□` na Game Library

**What**: Conectar `library_meta` ao `load_file()` em `gui.c` (`SELECT` alterna `All/Fav/Rec`, `△` alterna coluna `Folder`, `□` abre overlay `Library Options` com toggle favorito, view, gênero, ano, teclado ASCII de busca e limpar), adicionar chip no topbar, marcador `*` e gravação de recentes ao lançar ROM em `gui.c`/`main.c`.
**Where**: `source/src/gui.c`, `source/src/main.c`, `source/src/input.h`, `source/src/input.c`
**Depends on**: T1
**Reuses**: `metadata_get_for_rom()` (`source/src/metadata.h`) e tokens Pixel GBA
**Requirement**: LUX-02, LUX-03, LUX-04, LUX-05

**Done when**:
- [x] `load_file()` compila limpo para PSP sem warnings novos e implementa todas as teclas/filtros/empty-state

**Tests**: build
**Gate**: build
**Commit**: `feat(gui): adiciona favoritos, recentes, busca e filtros na Game Library`

---

### T3: Adicionar preview em cache de Save States e Auto-Save no menu principal

**What**: Criar cache de snapshot/timestamp para `<rom>_auto.svs` ao focar `Load Auto-Save`, e atualizar `screen_image_ptr` + legenda ao focar `Save state`/`Load state` no menu principal (preservando `submenu_savestate`).
**Where**: `source/src/gui.c`
**Depends on**: T2
**Reuses**: `get_savestate_info()`, `get_autosave_filename()`, `savestate_screen`
**Requirement**: LUX-06, LUX-07

**Done when**:
- [x] Hover em `Save state`, `Load state` e `Load Auto-Save` mostra preview e timestamp (ou `"Empty slot"` / `"Auto-Save: None"`) sem reler SD a cada frame

**Tests**: build
**Gate**: build
**Commit**: `feat(gui): exibe miniatura e timestamp nos save states e auto-save`

---

### T4: Implementar `LCD Grid` e `GBA Color` (LUT 15-bit) em `video.{h,c}`

**What**: Adicionar `option_lcd_filter` (`0=Off`, `1=LCD Grid`, `2=GBA Color`, `3=LCD+Color`), helper puro `video_color_correct_pixel(u16 c)`, LUT 32K `u16` em buffer separado (sem alterar `screen_texture`) e overlay de grade LCD alpha no `bitbilt_gu()`.
**Where**: `source/src/video.h`, `source/src/video.c`
**Depends on**: T3
**Reuses**: `bitbilt_gu()` e `video_gu_sync_if_pending()`
**Requirement**: LUX-08, LUX-09, LUX-10

**Done when**:
- [x] Host test valida `video_color_correct_pixel()` (bounds `[0..31]`, monotonicidade, preto/branco seguros) e `bitbilt_gu()` pula todo trabalho extra quando `Off`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(video): adiciona filtro LCD Grid e correcao de cor GBA via GU/LUT`

---

### T5: Expor `LCD filter: %s` em `emulator_options` e expandir `tempgba.cfg` para `41` words

**What**: Adicionar `LCD filter: %s` em `emulator_options` e persistir `option_lcd_filter` no índice `40` (`GPSP_CONFIG_NUM = 41`), mantendo leitura retrocompatível de `31`, `32` e `40` words.
**Where**: `source/src/gui.c`
**Depends on**: T4
**Reuses**: padrão `GPSP_CONFIG_NUM` em `source/src/gui.c`
**Requirement**: LUX-11

**Done when**:
- [x] Teste unitário host valida layout/clamp de `31`, `32`, `40` e `41` words e `scripts/build-psp.ps1` compila sem erros

**Tests**: unit
**Gate**: build
**Commit**: `feat(config): persiste option_lcd_filter em tempgba.cfg (41 words)`

---

### T6: Build Docker completo e validação visual no PPSSPP

**What**: Compilar `source/EBOOT.PBP`, capturar screenshots no PPSSPP (`480×272`) da Game Library (filtros/opções/favorito), preview de savestate/auto-save e jogo com filtro LCD/GBA Color, e registrar `validation.md`.
**Where**: `.specs/features/library-ux-and-visuals/validation.md`
**Depends on**: T5
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: LUX-01, LUX-02, LUX-03, LUX-04, LUX-05, LUX-06, LUX-07, LUX-08, LUX-09, LUX-10, LUX-11

**Done when**:
- [x] Build PSP passa (`exit 0`), screenshots comprovam UI sem sobreposição e `validation.md` está com veredicto `PASS`

**Tests**: build
**Gate**: build
**Commit**: `docs(specs): registra validacao de library-ux-and-visuals`
