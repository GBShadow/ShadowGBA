# ShadowGBA Optional Rewind Specification

## Problem Statement

No ShadowGBA atual, se o jogador cometer um erro ou perder um momento crítico, precisa recarregar manualmente um save state (`0..9`) ou o auto-save (`_auto.svs`, mínimo 5 min). O comparativo com o mGBA destaca o **rewind** contínuo curto como uma melhoria útil de qualidade de vida — porém no PSP (`32 MB` no PSP-1000 / `64 MB` no PSP-2000+), um histórico ilimitado esgotaria rapidamente a RAM. Precisamos de um **rewind opcional, enxuto e com orçamento estrito de memória**.

## Goals

- [ ] Implementar módulo isolado `source/src/rewind.{h,c}` com ring buffer de snapshots em RAM e orçamento fixo configurável (padrão `Off` para zero impacto em single-player/Ad-Hoc).
- [ ] Comprimir cada snapshot (`SAVESTATE_SIZE = 512 KB` em `source/src/memory.c:394`) usando `zlib` já embutido (`source/src/zlib/`) para maximizar segundos de rewind com pouca RAM.
- [ ] Capturar snapshots apenas durante gameplay ativo offline (pausado em menus e **desativado automaticamente** quando `adhoc_link_is_connected()`).
- [ ] Permitir acionar rewind pelo menu em jogo (`Rewind step`) ou atalho configurável (ex.: `L + Select` / `R + Select`), restaurando o snapshot mais recente com `clear_metadata_area()`.
- [ ] Validar alocação, rotação do ring buffer, compressão/descompressão, orçamento de RAM e tratamento de OOM em teste unitário C em host (`gcc -Wall -Wextra -Werror`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Rewind contínuo quadro a quadro (60 snapshots/s) | Inviável no PSP em RAM e CPU (`512 KB × 60 = 30 MB/s`). |
| Rewind durante sessão multiplayer Ad-Hoc | Dessincronizaria imediatamente o peer conectado. |
| Persistir buffer de rewind no Memory Stick | Desgaste e engasgos de I/O; rewind é puramente volátil em RAM. |
| Rewind padrão ligado no primeiro boot | Mantemos `Off` como padrão para preservar heap e performance no PSP-1000. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Intervalo de captura | `1 s` (`60` frames) ou `2 s` (`120` frames). Padrão: `Off`. | Equilibra suavidade do rewind com custo mínimo de CPU na compressão `zlib` (nível `1` / `Z_BEST_SPEED`). | y |
| Orçamento máximo de RAM | `2 MB` (`2 * 1024 * 1024` bytes) de pool fixo, máx. `12` snapshots. | Seguro até mesmo em PSP-1000 (`32 MB`) após ROM + GU + Ad-Hoc. | y |
| Biblioteca de compressão | `zlib` (`compress2` / `uncompress`, `Z_BEST_SPEED`) já compilado em `source/src/zlib/`. | Zero novas dependências externas. | y |
| Incompatibilidade com Ad-Hoc | Se `adhoc_link_is_connected()` for verdadeiro, captura e disparo de rewind são ignorados com segurança. | Evita dessincronização de Link Cable. | y |
| Fallback se `malloc()` falhar | Rewind volta automaticamente para `Off`, libera memória parcial e não interrompe gameplay. | Proteção contra OOM no PSP-1000. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `rewind_init(pool_bytes, max_slots)` limita `pool_bytes <= 4 MB` e `max_slots <= 16`. Snapshot comprimido maior que o pool inteiro é descartado sem sobrescrever estados válidos.
- **Failure / partial-failure states:** Falha de alocação de RAM (`malloc == NULL`), erro em `compress2`/`uncompress`, ou buffer vazio retornam código negativo (`REWIND_ERR_*`) mantendo gameplay intacto.
- **State-transition integrity:** Trocar de ROM, dar `reset_gba()`, carregar save state manual ou desativar rewind limpa o ring buffer (`rewind_clear()`), impedindo restaurar estado de outra ROM.
- **Concurrency / ordering:** Captura e restore executam exclusivamente no thread principal entre frames (`update_gba()` / `menu()`).
- **Observability:** Contadores `slots_used`, `bytes_used`, `capture_count`, `restore_count`, `evicted_count` e `last_err` expostos via `rewind_get_stats()` para diagnóstico no PSP.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator when rewind is active.

## User Stories

### P1: Buffer Circular Comprimido de Rewind (`rewind.{h,c}`) ⭐ MVP

**User Story**: As a PSP player, I want a memory-bounded compressed ring buffer of gameplay snapshots so that I can rewind a few seconds without exhausting PSP RAM.

**Why P1**: Núcleo isolado e testável em host que garante segurança de memória antes de ligar ao loop do emulador.

**Acceptance Criteria**:

1. `rewind_init()` in `source/src/rewind.c` SHALL allocate a fixed memory budget (`<= 4 MB`, default `2 MB` when enabled) and up to `max_slots` (`<= 16`, default `12`) entries; IF allocation fails THEN it SHALL free any partial allocations and leave rewind disabled. <!-- unwanted-behavior -->
2. WHEN `rewind_push()` receives a raw savestate buffer THEN it SHALL compress it with `zlib` (`Z_BEST_SPEED`), evict the oldest slot(s) if `bytes_used` or `slots_used` would exceed limits, and record the snapshot strictly in LIFO order. <!-- event-driven -->
3. WHEN `rewind_pop()` is called with a non-empty buffer THEN it SHALL decompress the most recent snapshot into the caller's buffer, verify exact expected uncompressed size, and decrement `slots_used`. <!-- event-driven -->
4. WHEN `rewind_clear()` is called (ROM load, reset, manual `load_state()`, or disabling rewind) THEN all stored snapshots SHALL be invalidated immediately (`slots_used = 0`, `bytes_used = 0`). <!-- event-driven -->
5. IF a snapshot fails compression/decompression or exceeds the entire pool budget THEN `rewind_push()`/`rewind_pop()` SHALL return an explicit negative error code without corrupting remaining snapshots. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror` linkado com `-lz` ou stub) validando LIFO, eviction por bytes e por slots, erro em payload corrompido, `clear` e falha de alocação.

### P1: Integração com `memory.c`, `main.c` e Menu de Opções ⭐ MVP

**User Story**: As a PSP player, I want to turn Rewind `Off` / `1s` / `2s` in Options and trigger `Rewind` from the In-Game Menu or hotkey so that I can recover quickly from mistakes.

**Why P1**: Torna o buffer utilizável no emulador mantendo zero custo quando `Off`.

**Acceptance Criteria**:

1. The Options menu (`emulator_options[]` in `source/src/gui.c`) SHALL expose `Rewind: Off / 1s / 2s` (default `Off`). <!-- ubiquitous -->
2. WHILE rewind is active (`1s` or `2s`), a ROM is running, AND `!adhoc_link_is_connected()` THEN `update_gba()` SHALL capture a compressed snapshot every `60` or `120` gameplay frames via `memory.c`. <!-- state-driven -->
3. WHEN the user triggers `Rewind` in the In-Game Menu or holds the configured rewind hotkey (`L + Select`) while `!adhoc_link_is_connected()` THEN the emulator SHALL pop the latest snapshot, restore state, call `clear_metadata_area()`, and resume gameplay. <!-- event-driven -->
4. WHILE `adhoc_link_is_connected()` is true THEN rewind capture and rewind restore SHALL be suppressed completely. <!-- state-driven -->

**Independent Test**: Build Docker `scripts/build-psp.ps1` com exit code `0` e validação manual de uso + heap livre no PPSSPP / PSP físico.

## Edge Cases

- IF `rewind_pop()` is called when `slots_used == 0` THEN it SHALL return `REWIND_ERR_EMPTY` and leave gameplay unchanged.
- WHEN the user switches `Rewind` from `1s` to `Off` THEN `rewind_shutdown()` SHALL free the entire RAM pool immediately.
- IF `option_rewind_mode` is persisted in `tempgba.cfg` THEN legacy `tempgba.cfg` files without this field SHALL still load safely with `Rewind = Off`.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| RWD-01 | P1: Buffer Circular Comprimido | Design | Pending |
| RWD-02 | P1: Buffer Circular Comprimido | Design | Pending |
| RWD-03 | P1: Buffer Circular Comprimido | Design | Pending |
| RWD-04 | P1: Buffer Circular Comprimido | Design | Pending |
| RWD-05 | P1: Buffer Circular Comprimido | Design | Pending |
| RWD-06 | P1: Integração e Menu | Design | Pending |
| RWD-07 | P1: Integração e Menu | Design | Pending |
| RWD-08 | P1: Integração e Menu | Design | Pending |
| RWD-09 | P1: Integração e Menu | Design | Pending |

**Coverage:** 9 total, 0 mapped to tasks, 9 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Rewind Core (`source/src/rewind.{h,c}`) | RWD-01, RWD-02, RWD-03, RWD-04, RWD-05 |
| Snapshot Hooks (`source/src/memory.c`, `source/src/main.c`) | RWD-07, RWD-08, RWD-09 |
| Options & In-Game Menu (`source/src/gui.c`) | RWD-06, RWD-08 |

## Success Criteria

- [ ] Teste unitário C em host (`gcc -Wall -Wextra -Werror`) valida LIFO, eviction, erro de corrupção, `clear` e teto de `2 MB`.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Com `Rewind = Off` (padrão), zero memória extra é alocada e zero custo é adicionado por frame.
- [ ] Consumo real de RAM e FPS com `Rewind = 1s / 2s` documentado após medição no PPSSPP/PSP físico.
