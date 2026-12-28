# Usability Polish Tasks (PSP & ShadowGBA-Scraper)

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Spec**: `.specs/features/usability-polish/spec.md`
**Status**: Done

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| `tools/scraper/src/lib/filterRoms.ts` | unit | Query CI matching filename/title, buckets `all`, `todo`, `ok`, empty result | `tools/scraper/tests/*.test.ts` | `npm --prefix tools/scraper test` |
| `POST /api/open-covers` (`tools/scraper/server/index.ts`) | integration | Valid dir invokes opener safely (`shell: false`), missing/invalid dir returns `400`, opener failure returns `500` | `tools/scraper/tests/server.test.ts` | `npm --prefix tools/scraper test` |
| `source/src/library_meta.{h,c}` (playtime) | unit | Add/sum/persist/reload, cap 128, malformed/negative skip, format `0m`/`12m`/`2h 05m` | `source/src/library_meta.*` | `gcc -Wall -Wextra -Werror` |
| `source/src/gui.c`, `main.c`, `App.svelte` | build | Vite build + Docker PSP build + PPSSPP check | `source/EBOOT.PBP`, `tools/scraper/dist/` | `npm --prefix tools/scraper run build` + `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após tasks Node/TS ou C host | `npm --prefix tools/scraper test` / `gcc -Wall -Wextra -Werror` |
| Build | Ao final das fases | `npm --prefix tools/scraper run build` + `scripts/build-psp.ps1` |

---

## Execution Plan

### Phase 1: ShadowGBA-Scraper UX

```
T1 → T2
```

### Phase 2: PSP Menu Shortcuts, Toasts & Playtime

```
T2 → T3 → T4
```

### Phase 3: Final Verification

```
T4 → T5
```

---

## Task Breakdown

### T1: Adicionar `filterRoms.ts` e rota `POST /api/open-covers` no scraper

**What**: Criar helper puro `tools/scraper/src/lib/filterRoms.ts` e endpoint `POST /api/open-covers` em `tools/scraper/server/index.ts` (com `opener` injetável para testes e `shell: false`).
**Where**: `tools/scraper/src/lib/filterRoms.ts`
**Depends on**: None
**Reuses**: `resolveRomDirectory()` e `sendJson()` em `tools/scraper/server/index.ts`
**Requirement**: UX-01, UX-03

**Done when**:
- [x] `npm --prefix tools/scraper test` passa cobrindo `filterRoms` e `/api/open-covers` (`200`, `400`, `500`)

**Tests**: unit
**Gate**: quick
**Commit**: `feat(scraper): adiciona filtro rapido de ROMs e rota /api/open-covers`

---

### T2: Integrar filtro, drag-and-drop de capa e botão `ABRIR COVERS/` na UI Svelte

**What**: Adicionar controles de busca/status (`$derived`), dropzone de imagem PNG/JPEG no quadro de capa e botão `ABRIR COVERS/` em `App.svelte` / `scraperState.svelte.ts` / `app.css`.
**Where**: `tools/scraper/src/App.svelte`
**Depends on**: T1
**Reuses**: `store.uploadCoverForSelected()` e `filterRoms()`
**Requirement**: UX-01, UX-02, UX-03

**Done when**:
- [x] `npm --prefix tools/scraper run build` conclui sem erros nem warnings

**Tests**: build
**Gate**: build
**Commit**: `feat(scraper): adiciona filtro na UI, drag-and-drop de capa e botao abrir covers`

---

### T3: Adicionar rastreamento e formatação de `playtime.txt` em `library_meta.{h,c}`

**What**: Adicionar `library_meta_add_playtime()`, `library_meta_get_playtime()`, `library_meta_format_playtime()`, `library_meta_load_playtime()` e `library_meta_save_playtime()` com escrita atômica e testes unitários host.
**Where**: `source/src/library_meta.c`
**Depends on**: T2
**Reuses**: helpers atômicos de `source/src/library_meta.c`
**Requirement**: UX-07

**Done when**:
- [x] Host test C (`gcc -Wall -Wextra -Werror`) valida soma, cap 128, linhas malformadas/negativas, roundtrip e formatação `0m`/`12m`/`2h 05m`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(library): adiciona persistencia de tempo jogado (playtime.txt)`

---

### T4: Integrar `L`/`R` em submenus, toast save/load e exibição de `Played:` no PSP

**What**: Adicionar salto `L`/`R` (`±5`) nos submenus `emulator`/`speed`/`link`/`gamepad`/`analog` (preservando `main_menu` e `cheats_misc_menu`), toast curto ao salvar/carregar estado/auto-save, flush de sessão de playtime ao abrir menu/trocar ROM/sair e exibição `Played: <fmt>` na Game Library.
**Where**: `source/src/gui.c`
**Depends on**: T3
**Reuses**: `library_meta_*_playtime()` e paleta Pixel GBA
**Requirement**: UX-04, UX-05, UX-06, UX-08, UX-09

**Done when**:
- [x] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` e PPSSPP confirma UI sem sobreposição

**Tests**: build
**Gate**: build
**Commit**: `feat(gui): adiciona salto L/R em submenus, toast de estado e exibicao de playtime`

---

### T5: Verificação independente e relatório `validation.md`

**What**: Rodar suíte do scraper, testes C host, build PSP Docker, verificação visual no PPSSPP e gravar `.specs/features/usability-polish/validation.md`.
**Where**: `.specs/features/usability-polish/validation.md`
**Depends on**: T4
**Reuses**: `scripts/build-psp.ps1` e `npm --prefix tools/scraper test`
**Requirement**: UX-01, UX-02, UX-03, UX-04, UX-05, UX-06, UX-07, UX-08, UX-09

**Done when**:
- [x] `validate_state.py usability-polish` retorna `0 error(s)` com `Result: PASS`

**Tests**: build
**Gate**: build
**Commit**: `docs(specs): registra validacao de usability-polish`
