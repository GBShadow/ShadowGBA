# ShadowGBA Ad-Hoc Guards, Indicator, Heap & Hot-Path Flags Specification

## Problem Statement

Durante sessões multiplayer Ad-Hoc, `rewind_tick()` e `menu_rewind_step()` ainda não impedem o uso de Rewind (`source/src/gui.c:318-386,1695`), e o botão `BUTTON_ID_FASTFORWARD` (`source/src/input.c:346`) só é contido parcialmente no loop sem feedback visual claro de que o Ad-Hoc está ligado. Além disso, o usuário não tem um indicador visual persistente quando o modo Ad-Hoc está ativo (mesmo com `Debug Overlay = Off`), o heap do PSP ainda usa `PSP_HEAP_SIZE_KB(-800)` (`source/src/main.c:32`) com pouca folga para buffers de Rewind + Ad-Hoc, e `video.o`, `sound.o`, `speed_ctrl.o` não recebem `-O3` no `source/Makefile`.

## Goals

- [ ] Bloquear **Rewind** e **Fast-Forward** simultaneamente enquanto o Ad-Hoc estiver ativo/conectado, limpando qualquer estado de rewind pendente e exibindo aviso explícito ao tentar rebobinar pelo menu.
- [ ] Exibir indicador visual claro quando o Ad-Hoc estiver ligado: badge compacto `[LINK ON]` no gameplay (mesmo com `Debug Overlay = Off`), badge `LINK ON [NO RWD/FF]` no menu principal, e telemetria `MEM:<free>K` no overlay de debug quando `On`.
- [ ] Aumentar a folga de heap em `source/src/main.c` (`PSP_HEAP_SIZE_KB(-1536)`) e habilitar `-O3` para `video.o`, `sound.o` e `speed_ctrl.o` em `source/Makefile`.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Sincronização de Rewind distribuído entre dois PSPs (rollback netcode) | Complexidade desproporcional; usuário pediu explicitamente bloquear Rewind e Fast-Forward no Ad-Hoc. |
| Redesign completo do submenu `Link Cable` | Já implementado nos PRs #6/#7; escopo aqui é travamento, indicador e orçamento de memória/compilação. |
| Teste físico PSP-1000 ↔ PSP-2000 | Coberto pelo débito técnico `DEB-TEC-001`. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Condição de travamento e indicador | Usar `adhoc_link_is_connected()` como trava de gameplay (`LINK_CONNECTED`); opcionalmente confirmar se `LINK_HOSTING`/`LINK_SCANNING`/`LINK_JOINING` também devem bloquear. | `LINK_CONNECTED` já é o contrato de `speed_ctrl_is_turbo_allowed()` (`source/src/main.c:520`) e evita bloquear atalhos enquanto usuário apenas testa sala vazia; decisão sinalizada para confirmação no review. | y |
| Texto do indicador visual | `[LINK ON]` no canto superior direito `(402,2)-(478,16)` em gameplay e `LINK ON [NO RWD/FF]` em `(356,2)-(476,16)` no menu principal. | Compacto, alto contraste (`COLOR_PIXEL_ACCENT` / `COLOR_PIXEL_FOCUS_FG`) e não cobre o placar FPS à esquerda. | y |
| Liberação do buffer de Rewind em Ad-Hoc | Chamar `rewind_apply_mode()` (que executa `rewind_shutdown()` e `free(g_rewind_raw_buf)`) ao detectar conexão Ad-Hoc e bloquear `rewind_step_now()`/`rewind_tick()`/`menu_rewind_step()`. | Evita rewind acidental e libera ~2,5 MB de RAM durante multiplayer. | y |
| Tamanho da reserva de stack/sistema | `PSP_HEAP_SIZE_KB(-1536)` (antes `-800`). | Aumenta a margem para módulos de rede PSP (`pspnet_adhoc*`) e biblioteca de áudio sem comprometer o limite de ROMs no PSP. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium)

- **State-transition integrity:** WHEN Ad-Hoc conecta THEN `synchronize_flag` SHALL voltar para `1`, Rewind SHALL ser bloqueado e seu buffer liberado; WHEN Ad-Hoc desconecta THEN o usuário SHALL poder reativar Fast-Forward e Rewind normalmente (se `option_rewind_mode != 0`).
- **Concurrency / ordering:** Todas as verificações de `adhoc_link_is_connected()` ocorrem na thread principal (`update_input`, `synchronize`, `rewind_tick`, `draw_link_debug_overlay`, `menu`).
- **Failure / partial-failure states:** IF o usuário tentar `menu_rewind_step()` enquanto Ad-Hoc estiver conectado THEN exibir popup `"Rewind disabled in Ad-Hoc"` por `900 ms` e retornar sem alterar o estado da ROM.
- **Observability:** `draw_link_debug_overlay()` passa a incluir `MEM:%luK` (`sceKernelTotalFreeMemSize() / 1024u`) quando `option_link_debug_overlay != 0`, ajudando a validar o impacto de `PSP_HEAP_SIZE_KB(-1536)` no PSP real e no PPSSPP.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `input validation`, `data lifecycle`, `external-dependency failure`): N/A for this scope.

## User Stories

### P1: Bloqueio de Rewind e Fast-Forward em Ad-Hoc ⭐ MVP

**User Story**: As a PSP player in an Ad-Hoc session, I want both Rewind and Fast-Forward locked automatically so that neither player can desynchronize the link by rewinding or speeding up.

**Why P1**: Requisito explícito do usuário para evitar dessincronização durante multiplayer.

**Acceptance Criteria**:

1. WHILE `adhoc_link_is_connected()` is true THEN `rewind_apply_mode()` SHALL shut down the rewind pool and free `g_rewind_raw_buf`. <!-- state-driven -->
2. WHILE `adhoc_link_is_connected()` is true THEN `rewind_step_now()` SHALL return `REWIND_ERR_DISABLED` and `rewind_tick()` SHALL skip both `L+Select` popping and frame capture. <!-- state-driven -->
3. WHILE `adhoc_link_is_connected()` is true, WHEN the user invokes `menu_rewind_step()` THEN the system SHALL display `"Rewind disabled in Ad-Hoc"` for `900 ms` and return without loading any rewind slot. <!-- complex -->
4. WHILE `adhoc_link_is_connected()` is true, WHEN the user presses `BUTTON_ID_FASTFORWARD` THEN `update_input()` SHALL force `synchronize_flag = 1` and return `0` without toggling turbo. <!-- complex -->
5. WHILE `adhoc_link_is_connected()` is true THEN `synchronize()` in `source/src/main.c` SHALL enforce `synchronize_flag = 1` even if turbo was enabled prior to connecting. <!-- state-driven -->

**Independent Test**: Compilar com `scripts/build-psp.ps1`, ativar Ad-Hoc conectado em duas instâncias PPSSPP, pressionar `BUTTON_ID_FASTFORWARD`, `L+Select` e `Rewind Step` no menu, e confirmar que velocidade permanece `1×` e nenhum frame é rebobinado.

### P1: Indicador Visual `[LINK ON]` e Telemetria de Memória ⭐ MVP

**User Story**: As a PSP player, I want a clear visual badge whenever Ad-Hoc Link is ON so that I immediately know why multiplayer is active and why Rewind/Fast-Forward are locked.

**Why P1**: Requisito explícito do usuário ("colocar um indicativo de estar ligado").

**Acceptance Criteria**:

1. WHILE `adhoc_link_is_connected()` is true AND `option_link_debug_overlay == 0` THEN `draw_link_debug_overlay()` SHALL render a `[LINK ON]` badge at `(402,2)-(478,16)` during gameplay. <!-- state-driven -->
2. WHILE `adhoc_link_is_connected()` is true AND `option_link_debug_overlay != 0` THEN `draw_link_debug_overlay()` SHALL render the status bar including `MEM:%luK` reporting `sceKernelTotalFreeMemSize() / 1024u`. <!-- state-driven -->
3. WHILE `adhoc_link_is_connected()` is true THEN `submenu_main()` in `source/src/gui.c` SHALL render a `LINK ON [NO RWD/FF]` badge at `(356,2)-(476,16)`. <!-- state-driven -->

**Independent Test**: Conectar duas instâncias PPSSPP e inspecionar visualmente gameplay com `Debug Overlay = Off` (`[LINK ON]`), `Debug Overlay = On` (`MEM:...K`) e menu principal (`LINK ON [NO RWD/FF]`).

### P2: Reserva de Heap e Otimização `-O3` em Hot-Paths

**User Story**: As a developer and PSP player, I want more system RAM headroom for Ad-Hoc modules and `-O3` compilation on video/audio/speed hot-paths so that multiplayer stays stable and rendering runs faster.

**Why P2**: Ganho preventivo de estabilidade e desempenho de baixo risco.

**Acceptance Criteria**:

1. The system SHALL configure `PSP_HEAP_SIZE_KB(-1536)` in `source/src/main.c`. <!-- ubiquitous -->
2. The `source/Makefile` SHALL append `CFLAGS += -O3` for `video.o`, `sound.o`, and `speed_ctrl.o`. <!-- ubiquitous -->

**Independent Test**: Verificar `scripts/build-psp.ps1` com exit code `0` e confirmar na saída de build que `video.c`, `sound.c` e `speed_ctrl.c` compilam com `-O3`; checar `MEM:` no PPSSPP/PSP real com ROM carregada.

## Edge Cases

- IF the player had Fast-Forward ON before connecting Ad-Hoc THEN `synchronize()` SHALL reset `synchronize_flag = 1` on the first frame after `adhoc_link_is_connected()` becomes true and restore normal audio.
- IF `adhoc_link_is_connected()` transitions from true to false THEN `rewind_apply_mode()` SHALL be able to re-enable rewind according to `option_rewind_mode` without crashing (when called on mode change or menu close).
- IF `sceKernelTotalFreeMemSize()` drops low on PSP-1000 (`32 MB` RAM) with `PSP_HEAP_SIZE_KB(-1536)` + ROM + Rewind pool THEN `rewind_apply_mode()` SHALL fall back cleanly to `option_rewind_mode = 0` when `malloc` fails.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| LKG-01 | P1: Bloqueio Rewind/FF em Ad-Hoc | Tasks | Implementing |
| LKG-02 | P1: Bloqueio Rewind/FF em Ad-Hoc | Tasks | Implementing |
| LKG-03 | P1: Bloqueio Rewind/FF em Ad-Hoc | Tasks | Implementing |
| LKG-04 | P1: Bloqueio Rewind/FF em Ad-Hoc | Tasks | Implementing |
| LKG-05 | P1: Bloqueio Rewind/FF em Ad-Hoc | Tasks | Implementing |
| LKG-06 | P1: Indicador Visual `[LINK ON]` | Tasks | Implementing |
| LKG-07 | P1: Indicador Visual `[LINK ON]` | Tasks | Implementing |
| LKG-08 | P1: Indicador Visual `[LINK ON]` | Tasks | Implementing |
| LKG-09 | P2: Heap e `-O3` Hot-Paths | Tasks | Implementing |
| LKG-10 | P2: Heap e `-O3` Hot-Paths | Tasks | Implementing |

**Coverage:** 10 total, 10 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Rewind guard & popup (`source/src/gui.c`) | LKG-01, LKG-02, LKG-03 |
| Input Fast-Forward guard (`source/src/input.c`) | LKG-04 |
| Main loop Fast-Forward guard & heap (`source/src/main.c`) | LKG-05, LKG-09 |
| Gameplay/menu Link badge & `MEM:` telemetry (`source/src/gui.c`) | LKG-06, LKG-07, LKG-08 |
| Hot-path compiler flags (`source/Makefile`) | LKG-10 |

## Success Criteria

- [ ] Enquanto Ad-Hoc estiver conectado, Rewind e Fast-Forward ficam 100% bloqueados e `[LINK ON]` / `LINK ON [NO RWD/FF]` ficam visíveis.
- [ ] Com `Debug Overlay = On`, a barra exibe `MEM:<free>K` válido.
- [ ] `scripts/build-psp.ps1` compila `video.o`, `sound.o` e `speed_ctrl.o` com `-O3` e gera `source/EBOOT.PBP` com exit code `0`.
