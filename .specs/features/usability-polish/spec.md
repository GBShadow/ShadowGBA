# Usability Polish Specification (PSP & ShadowGBA-Scraper)

## Problem Statement

Após as melhorias estruturais já mescladas em `main`, três lacunas de usabilidade permanecem no dia a dia: (1) no `ShadowGBA-Scraper` (`tools/scraper/src/App.svelte`), não há filtro rápido da lista por status/nome, não há drag-and-drop de capa sobre o quadro de preview e não há atalho para abrir a pasta `covers/` no gerenciador de arquivos do sistema operacional; (2) no menu do PSP (`source/src/gui.c`), submenus longos como `Emulator options` aceitam apenas `▲▼` (sem salto `L`/`R` em blocos de `5` onde `L`/`R` não possuem função própria), e salvar/carregar estado via atalho ou menu não exibe feedback rápido consistente em tela; (3) a Game Library do PSP não registra nem exibe tempo acumulado jogado (`playtime`) por ROM.

## Goals

- [x] No `ShadowGBA-Scraper`: adicionar filtro por nome + status (`Todas`, `Pendentes/Ausentes/Falhas`, `OK`), drag-and-drop de PNG/JPEG sobre o quadro de capa e rota local `POST /api/open-covers` (`explorer` / `open` / `xdg-open`, anti-traversal) com botão `ABRIR COVERS/`.
- [x] No PSP (`source/src/gui.c`): adicionar salto `L`/`R` (`±5` itens) em submenus que não usam `L`/`R` (`emulator_menu`, `speed_menu`, `link_menu`, `gamepad_config_menu`, `analog_config_menu`) preservando `main_menu` e `cheats_misc_menu`, além de toast curto `"Saved Slot N"` / `"Loaded Slot N"` ao executar save/load.
- [x] No PSP (`source/src/library_meta.{h,c}` + `main.c` + `gui.c`): registrar tempo acumulado jogado por ROM em `playtime.txt` (em minutos ou segundos persistidos com gravação ao voltar ao menu / fechar / trocar ROM) e exibir `Played: Xh Ym` no painel direito da Game Library.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Reestruturar atalhos de `main_menu` (`L`/`R`) ou `cheats_misc_menu` | Preserva comportamento existente (`load_file`, `savestate_menu`, `load_cheat_file`). |
| Estatísticas de conquistas / sessões online | Escopo é apenas tempo local acumulado offline em `playtime.txt`. |
| Abrir caminhos arbitrários fora da pasta `covers/` via `/api/open-covers` | Restrição de segurança local em `127.0.0.1`. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Formato de `playtime.txt` | `<filename>|<total_seconds>` por linha em `main_path` (cap `128` ROMs) | Simples, legível, retrocompatível, reutiliza helpers atômicos de `library_meta.c`. | y |
| Momento de flush de `playtime.txt` | Ao entrar no `menu()`, ao trocar ROM ou ao sair (`quit`/`suspend`) | Zero escrita no SD durante gameplay (mantém 60 FPS e protege vida útil do cartão SD). | y |
| Segurança de `POST /api/open-covers` | Aceitar somente `{ romDir }`, resolver com `resolveRomDirectory()`, validar `covers/` dentro de `romDir`, sem aceitar argumentos livres nem shell (`spawn` com array `args`) | Evita injeção de comando em Windows/macOS/Linux. | y |
| Filtro da lista no scraper | Filtro client-side reativo (`$derived`) sobre `store.items` | Instantâneo e sem chamadas extras ao servidor. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `playtime.txt` aplica cap de `128` entradas e rejeita linhas inválidas/negativas/overflow; `POST /api/open-covers` valida `romDir` existente (retorna `400` se ausente/inválido) e cria `covers/` se não existir — usando `spawn` sem `shell: true`.
- **Failure / partial-failure states:** IF `playtime.txt` não existir ou estiver corrompido THEN iniciar em `0` sem crash; IF `explorer`/`open`/`xdg-open` falhar (ambiente headless) THEN retornar HTTP `500` com mensagem legível sem derrubar o servidor.
- **State-transition integrity:** `playtime_session_start()` grava timestamp ao iniciar/retomar jogo e `playtime_session_flush()` soma o delta (`now - start`, limitado a delta positivo) e zera `start` para evitar contagem dupla ao pausar repetidamente no menu.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`, `data lifecycle`): `POST /api/open-covers` fica restrito a `127.0.0.1` e suporta injeção de `opener` nos testes unitários.

## User Stories

### P1: Filtro Rápido, Drag-and-Drop de Capa e `ABRIR COVERS/` no Scraper ⭐ MVP

**User Story**: As a user curating my ROM library, I want to filter pending/missing games, drag-and-drop custom covers directly onto the preview box, and open the `covers/` folder in one click so that fixing incomplete collections takes seconds.

**Why P1**: Fecha os maiores atritos restantes do `ShadowGBA-Scraper`.

**Acceptance Criteria**:

1. The helper `tools/scraper/src/lib/filterRoms.ts` SHALL filter `RomItem[]` by substring query (case-insensitive on `filename`/`metadata.title`) and status bucket (`'all'`, `'todo'` matching `pending|missing|error`, `'ok'` matching `downloaded|skipped`). <!-- ubiquitous -->
2. WHEN a user drags and drops a PNG/JPEG file onto the cover frame in `App.svelte` THEN the UI SHALL call `store.uploadCoverForSelected(file)` using the existing validated `POST /api/cover/upload` pipeline. <!-- event-driven -->
3. The server SHALL expose `POST /api/open-covers` (`{ romDir }`), resolve `romDir`, verify `isDirectory()`, spawn the OS file manager (`explorer` / `open` / `xdg-open`) with `shell: false`, and reject missing/invalid dirs with HTTP `400`. <!-- event-driven -->

### P1: Navegação `L`/`R` em Submenus e Toast de Save/Load no PSP ⭐ MVP

**User Story**: As a PSP player, I want `L`/`R` to jump 5 options at a time inside long submenus and brief visual confirmation when saving or loading a state.

**Why P1**: Torna o menu mais rápido e confiável no console real.

**Acceptance Criteria**:

1. WHEN the user presses `L` or `R` in `menu()` while inside `emulator_menu`, `speed_menu`, `link_menu`, `gamepad_config_menu`, or `analog_config_menu` THEN the cursor SHALL jump `±5` items clamped to `[0, num_options - 1]`. <!-- event-driven -->
2. WHEN `L` or `R` is pressed in `main_menu` or `cheats_misc_menu` THEN existing shortcuts (`menu_load_file`, `savestate_menu`, `menu_load_cheat_file`) SHALL remain unchanged. <!-- ubiquitous -->
3. WHEN `menu_save_state()`, `menu_load_state()`, or `menu_load_autosave()` succeeds in `source/src/gui.c` THEN the system SHALL display a brief non-blocking confirmation toast (`"Saved Slot N"`, `"Loaded Slot N"`, or `"Loaded Auto-Save"`). <!-- event-driven -->

### P2: Tempo Jogado Acumulado (`playtime.txt`) por ROM

**User Story**: As a PSP player, I want ShadowGBA to track how long I have played each ROM and show it on the Game Library detail panel.

**Why P2**: Melhora experiência pessoal de coleção com custo zero durante gameplay.

**Acceptance Criteria**:

1. The module `source/src/library_meta.{h,c}` SHALL track accumulated play seconds per ROM (cap `128`, atomic persistence to `playtime.txt` as `<filename>|<seconds>`), exposing `library_meta_add_playtime()`, `library_meta_get_playtime()`, and `library_meta_format_playtime()` (`"12m"`, `"2h 05m"`, `"0m"`). <!-- ubiquitous -->
2. WHEN a game runs and the player opens `menu()`, switches ROM, suspends, or quits THEN the system SHALL flush elapsed session seconds exactly once (no double counting) without writing to SD during active frames. <!-- event-driven -->
3. WHEN a ROM with `playtime > 0` is focused in `load_file()` THEN the right detail panel SHALL display `Played: <formatted>`. <!-- event-driven -->

## Edge Cases

- IF `playtime.txt` contains negative values, non-numeric seconds, CRLF, or missing `|` separator THEN `library_meta_load_playtime()` SHALL skip the malformed line safely.
- IF a dragged file onto the cover frame is larger than `4 MB` or not PNG/JPEG THEN `uploadCoverForSelected()` / `/api/cover/upload` SHALL show a clear error banner without erasing the existing cover.
- IF `POST /api/open-covers` receives an empty `romDir` or non-existent directory THEN it SHALL return HTTP `400` without spawning any process.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| UX-01 | P1: Filtro/DnD/Abrir covers | Phase 1 | Done |
| UX-02 | P1: Filtro/DnD/Abrir covers | Phase 1 | Done |
| UX-03 | P1: Filtro/DnD/Abrir covers | Phase 1 | Done |
| UX-04 | P1: Navegação `L`/`R` e Toast | Phase 2 | Done |
| UX-05 | P1: Navegação `L`/`R` e Toast | Phase 2 | Done |
| UX-06 | P1: Navegação `L`/`R` e Toast | Phase 2 | Done |
| UX-07 | P2: Tempo jogado (`playtime.txt`) | Phase 2 | Done |
| UX-08 | P2: Tempo jogado (`playtime.txt`) | Phase 2 | Done |
| UX-09 | P2: Tempo jogado (`playtime.txt`) | Phase 2 | Done |

**Coverage:** 9 total, 9 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| `filterRoms()` (`tools/scraper/src/lib/filterRoms.ts`) | UX-01 |
| Drag-and-drop cover zone (`tools/scraper/src/App.svelte`) | UX-02 |
| `POST /api/open-covers` (`tools/scraper/server/index.ts`) | UX-03 |
| Submenu `L`/`R` jump & save/load toast (`source/src/gui.c`) | UX-04, UX-05, UX-06 |
| Playtime persistence & panel (`source/src/library_meta.{h,c}`, `main.c`, `gui.c`) | UX-07, UX-08, UX-09 |

## Success Criteria

- [x] `npm --prefix tools/scraper test && npm --prefix tools/scraper run build` passa cobrindo `filterRoms` e `POST /api/open-covers` (com opener injetado em teste).
- [x] Teste unitário C em host (`gcc -Wall -Wextra -Werror`) valida `playtime.txt` (soma, cap 128, linhas malformadas, formatação `Xm`/`Xh Ym`, roundtrip).
- [x] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` e PPSSPP confirma `Played: ...`, salto `L`/`R` em `Emulator options` e toast.
