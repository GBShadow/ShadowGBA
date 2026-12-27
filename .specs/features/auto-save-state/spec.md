# ShadowGBA Auto Save State Specification

## Problem Statement

Jogadores no PSP podem perder progresso se a bateria acabar, o console desligar ou um jogo travar antes de um save state manual. Precisamos de uma função **Auto Save State** configurável onde o usuário escolhe o intervalo de tempo entre salvamentos automáticos, com **intervalo mínimo obrigatório de 5 minutos**, gravando em um arquivo dedicado sem sobrescrever os slots manuais existentes.

## Goals

- [ ] Permitir escolher o intervalo de Auto Save State nas configurações (`Off`, `5`, `10`, `15`, `20`, `30`, `60` minutos).
- [ ] Garantir o intervalo mínimo de **5 minutos** tanto na UI quanto ao carregar configurações persistidas.
- [ ] Executar o salvamento automático apenas durante gameplay ativo (pausado quando no menu ou navegador de ROMs).
- [ ] Gravar em arquivo dedicado (`<dir_state>/<rom_basename>_auto.svs`) para nunca sobrescrever os slots manuais (`0..9`).
- [ ] Persistir a configuração entre sessões mantendo compatibilidade com arquivos `tempgba.cfg` antigos.

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Intervalos menores que 5 minutos (ex.: 1 min, 30 s) | Requisito explícito do usuário: intervalo mínimo é 5 minutos para evitar desgaste/engasgos no Memory Stick. |
| Múltiplos backups rotativos de auto-save | Fora do escopo do MVP; um arquivo `_auto.svs` por jogo é suficiente e previsível. |
| Auto-load automático ao abrir a ROM | Não solicitado; o usuário decide quando carregar o auto-save. |
| Sincronização em nuvem | PSP/ShadowGBA opera 100% offline. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Lista de intervalos na UI | `Off`, `5 min`, `10 min`, `15 min`, `20 min`, `30 min`, `60 min` (padrão: `Off`). | Cobre exatamente do mínimo (5 min) até sessões longas sem poluir o menu. | y |
| Arquivo de destino do auto-save | `<dir_state>/<rom_basename>_auto.svs` (fallback para `main_path` se `dir_state` estiver vazio). | Isola o auto-save dos slots manuais `0..9` (`savestate_slot`). | y |
| Fonte de tempo | Acumulador de frames de gameplay em `update_gba()` (`60 frames ≈ 1 s`, `intervalo_frames = minutos * 60 * 60`). | Pausa naturalmente quando o usuário abre o menu ou suspende, sem disparar saves em loop no menu. | y |
| Compatibilidade com `tempgba.cfg` existente | Aceitar leitura de configs legadas (`31 * 4` bytes) mantendo `auto_save_interval = 0` (`Off`), e salvar com o novo tamanho. | Evita invalidar configurações já salvas pelos usuários. | y |
| Feedback visual ao salvar | Exibir aviso breve na tela (`Auto-saved`) sem abrir modal bloqueante. | Informa o usuário sem interromper a jogatina. | y |
| Opção de carregar o auto-save | Adicionar entrada `Load Auto-Save` no menu principal (desabilitada/aviso se `_auto.svs` não existir). | Torna o arquivo `_auto.svs` utilizável diretamente pelo usuário. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** Qualquer valor de intervalo diferente de `0` (`Off`) e menor que `5` minutos (por exemplo, de um arquivo `.cfg` editado manualmente) é normalizado para `5` minutos; valores acima de `60` são limitados a `60` minutos.
- **Failure / partial-failure states:** Se não houver espaço no Memory Stick ou `save_state()` falhar, o timer é reiniciado para o próximo ciclo (evita tentar salvar a cada frame e travar o jogo) e o usuário é avisado.
- **State-transition integrity:** O contador de frames é zerado ao carregar uma ROM, dar reset, entrar/sair de `menu()` após save manual, ou alterar o intervalo nas configurações.
- **Concurrency / ordering:** O auto-save executa no próprio thread principal após o frame em `update_gba()`, evitando corrida com o emulador ou com `menu()`.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-user state.

---

## User Stories

### P1: Configuração de Intervalo do Auto Save State (Mínimo 5 min) ⭐ MVP

**User Story**: As a PSP player, I want to pick an Auto Save State interval in Settings with a minimum of 5 minutes (or turn it Off) so that I control how often my game is backed up.

**Why P1**: Entrega o controle central solicitado pelo usuário e garante o piso de 5 minutos.

**Acceptance Criteria**:

1. The Settings menu in `source/src/gui.c` SHALL expose an `Auto-save` option cycling through `Off`, `5 min`, `10 min`, `15 min`, `20 min`, `30 min`, and `60 min`, defaulting to `Off` (`0`). <!-- ubiquitous -->
2. IF a persisted config file supplies a non-zero auto-save interval lower than `5` minutes THEN the system SHALL clamp it to `5` minutes before scheduling saves. <!-- unwanted-behavior -->
3. WHEN the user changes the `Auto-save` interval in Settings THEN the system SHALL persist the setting in `tempgba.cfg` and reset the elapsed gameplay timer to `0`. <!-- event-driven -->
4. IF an existing `tempgba.cfg` uses the legacy size (`31 * 4` bytes) without the auto-save field THEN the system SHALL still load the existing options and initialize `Auto-save` to `Off` (`0`). <!-- unwanted-behavior -->

**Independent Test**: Abrir Settings no PPSSPP, alterar `Auto-save` de `Off` → `5 min` → `10 min` → `60 min`, confirmar que não existe opção entre `Off` e `5 min`, e reiniciar verificando persistência.

---

### P1: Execução Automática em Arquivo Dedicado (`_auto.svs`) ⭐ MVP

**User Story**: As a PSP player, I want the emulator to save automatically in the background while I play without overwriting my manual save slots so that my progress is safe.

**Why P1**: É o comportamento principal que protege o progresso do jogador.

**Acceptance Criteria**:

1. WHILE a GBA ROM is actively running and `auto_save_interval_min >= 5` THEN the system SHALL increment the elapsed frame counter once per frame in `update_gba()`. <!-- state-driven -->
2. WHILE the user is in the Game Library, In-Game Menu, or Settings THEN the system SHALL NOT increment the auto-save frame counter or trigger an auto-save. <!-- state-driven -->
3. WHEN the elapsed frame counter reaches `auto_save_interval_min * 60 * 60` frames THEN the system SHALL invoke `save_state()` targeting `<dir_state>/<rom_basename>_auto.svs` and reset the counter to `0`. <!-- event-driven -->
4. WHEN an auto-save finishes THEN the system SHALL NOT modify any manual save slot (`0..9`) or `savestate_slot`. <!-- event-driven -->
5. WHEN a new ROM is loaded or the current game is reset THEN the system SHALL reset the auto-save frame counter to `0`. <!-- event-driven -->
6. IF `save_state()` fails or the state directory is unavailable THEN the system SHALL reset the auto-save frame counter to `0` so it does not retry on every frame. <!-- unwanted-behavior -->

**Independent Test**: Verificar via código e build (e teste de timer acelerado em dev ou sessão de 5 min no PPSSPP) que `_auto.svs` é criado no intervalo exato, que o menu pausa o contador e que os slots `0..9` ficam intactos.

---

### P2: Carregar Auto-Save pelo Menu

**User Story**: As a PSP player, I want a `Load Auto-Save` action in the In-Game Menu so that I can restore my latest automatic backup easily.

**Why P2**: Fecha o ciclo de uso do arquivo `_auto.svs` sem precisar procurar no navegador de arquivos.

**Acceptance Criteria**:

1. WHEN the user selects `Load Auto-Save` and `<dir_state>/<rom_basename>_auto.svs` exists THEN the system SHALL call `load_state()` on that file and resume gameplay. <!-- event-driven -->
2. IF `<dir_state>/<rom_basename>_auto.svs` does not exist THEN the system SHALL leave gameplay unchanged and display `No auto-save found`. <!-- unwanted-behavior -->

**Independent Test**: Executar um auto-save e depois restaurá-lo pela opção `Load Auto-Save` no menu em jogo no PPSSPP.

---

## Edge Cases

- IF the ROM filename has multiple dots (e.g., `Game v1.0.gba`) THEN the system SHALL strip only the final `.gba`/`.zip` extension to form `Game v1.0_auto.svs`.
- IF the resulting auto-save path exceeds `MAX_PATH - 1` bytes THEN the system SHALL skip the save safely without buffer overflow.
- WHEN the user switches `Auto-save` from `Off` to `5 min` mid-game THEN the first auto-save SHALL trigger 5 full minutes after the setting was changed, not immediately.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| AUTO-01 | P1: Configuração de Intervalo | Design | Pending |
| AUTO-02 | P1: Configuração de Intervalo | Design | Pending |
| AUTO-03 | P1: Configuração de Intervalo | Design | Pending |
| AUTO-04 | P1: Configuração de Intervalo | Design | Pending |
| AUTO-05 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-06 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-07 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-08 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-09 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-10 | P1: Execução Automática (`_auto.svs`) | Design | Pending |
| AUTO-11 | P2: Carregar Auto-Save pelo Menu | - | Pending |
| AUTO-12 | P2: Carregar Auto-Save pelo Menu | - | Pending |

**Coverage:** 12 total, 0 mapped to tasks, 12 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Settings UI (`source/src/gui.c`) | AUTO-01, AUTO-02, AUTO-03 |
| Config Persistence (`save_config_file` / `load_config_file` em `source/src/gui.c`) | AUTO-02, AUTO-03, AUTO-04 |
| Gameplay Tick (`update_gba` em `source/src/main.c`) | AUTO-05, AUTO-06, AUTO-07, AUTO-08, AUTO-09, AUTO-10 |
| Auto-Save Helper (`get_autosave_filename` / `reset_autosave_timer`) | AUTO-07, AUTO-08, AUTO-09, AUTO-10 |
| In-Game Menu (`Load Auto-Save` em `source/src/gui.c`) | AUTO-11, AUTO-12 |

---

## Success Criteria

- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Não existe opção de intervalo ativo abaixo de **5 minutos** na UI nem em valores carregados de `tempgba.cfg`.
- [ ] Auto-save grava exclusivamente em `<dir_state>/<rom_basename>_auto.svs` e nunca sobrescreve slots manuais `0..9`.
- [ ] Configurações antigas `tempgba.cfg` (`31 * 4` bytes) continuam carregando sem erro.
