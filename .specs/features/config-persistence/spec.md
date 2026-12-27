# ShadowGBA Config Persistence & Scale Fix Specification

## Problem Statement

O arquivo `tempgba.cfg` salva apenas `32` words (`128` bytes), descartando `option_rewind_mode`, `option_bios_mode`, `option_solar_level`, `option_turbo_speed`, `option_turbo_frameskip`, `option_turbo_mute`, `option_sound_enabled` e `option_link_log_level` a cada reinicialização (`source/src/gui.c:25-26,2857`). Além disso, `load_game_config_file()` e `load_config_file()` aplicam `file_options[0] % 4` (`source/src/gui.c:2907,2973`), resetando silenciosamente os modos `Fit GU` (`4`) e `16:9 GU` (`5`) para `0`/`1`.

## Goals

- [ ] Persistir as 8 opções adicionadas nas features anteriores em `tempgba.cfg` expandindo o formato de `32` para `40` words (`160` bytes) mantendo compatibilidade reversa com arquivos legados de `31` words (`124` bytes) e `32` words (`128` bytes).
- [ ] Corrigir o truncamento de `option_screen_scale` de `% 4` para `% 6` em `load_game_config_file()` e `load_config_file()` preservando todos os 6 modos de vídeo (`0..5`).
- [ ] Aplicar automaticamente os estados derivados (`solar_set_level`, `adhoc_log_set_level`, `rewind_apply_mode` e sincronização de áudio) imediatamente após carregar `tempgba.cfg`.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Migração de `tempgba.cfg` para INI/JSON | Quebraria compatibilidade binária com configurações já existentes no PSP e exigiria parser extra sem ganho funcional. |
| Persistência por jogo (`.cfg`) das novas opções globais | Os 8 campos são preferências globais do emulador; apenas `option_screen_scale % 6` é corrigido no `.cfg` por jogo. |
| Persistência de estado de sessão Ad-Hoc (sala conectada) | Conexões multiplayer não devem reconectar automaticamente no boot. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Tamanhos aceitos de `tempgba.cfg` | Aceitar `31` (`124` B), `32` (`128` B) e `40` (`160` B) words; qualquer outro tamanho cai nos defaults seguros. | Preserva configs pré-autosave e configs autosave-era sem ler memória inválida. | y |
| Clamping ao carregar/salvar | Aplicar `%` / helpers (`clamp_autosave_index`, `speed_ctrl_clamp_mode`, `speed_ctrl_clamp_frameskip`) nos índices `31..39`. | Impede valores fora de faixa oriundos de arquivo corrompido ou versão futura. | y |
| Sincronização de efeitos colaterais no load | Chamar `solar_set_level()`, `adhoc_log_set_level()`, `rewind_apply_mode()` e manter `option_sound_enabled` pronto antes de `sound_update_thread()` / `set_sound_volume()`. | Evita divergência entre o valor exibido no menu e o comportamento em runtime. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium)

- **Input validation & bounds:** Validar `file_size` exatamente contra `31 * 4`, `32 * 4` ou `40 * 4` bytes antes de ler `file_options[]`; aplicar clamp em `option_screen_scale` (`% 6`), `option_autosave_interval` e índices `32..39`.
- **Failure / partial-failure states:** IF `tempgba.cfg` tiver tamanho inesperado ou falhar na leitura THEN manter defaults seguros sem crash nem sobrescrita implícita.
- **State-transition integrity:** Garantir que `load_config_file()` aplique `solar_set_level()`, `adhoc_log_set_level()` e `rewind_apply_mode()` após preencher as variáveis globais; se `adhoc_link_is_connected()` for verdadeiro, `rewind_apply_mode()` mantém o rewind desativado.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `data lifecycle`, `external-dependency failure`, `observability`): N/A for this scope because `tempgba.cfg` is a local single-user binary config file loaded once at startup / menu save.

## User Stories

### P1: Salvar e Carregar os 8 Novos Campos em `tempgba.cfg` ⭐ MVP

**User Story**: As a PSP player, I want my Rewind, BIOS, Solar, Turbo, Sound, and Link Log choices saved in `tempgba.cfg` so that I do not have to reconfigure them every time I launch ShadowGBA.

**Why P1**: Sem persistência, as funcionalidades implementadas nos PRs #6–#12 voltam para o padrão ao fechar o emulador.

**Acceptance Criteria**:

1. The system SHALL define `GPSP_LEGACY_CONFIG_NUM = 31`, `GPSP_AUTOSAVE_CONFIG_NUM = 32`, and `GPSP_CONFIG_NUM = 40` in `source/src/gui.c`. <!-- ubiquitous -->
2. WHEN `save_config_file()` writes `tempgba.cfg` THEN the system SHALL serialize indices `32..39` with clamped values for `option_rewind_mode` (`% 3`), `option_bios_mode` (`% 3`), `option_solar_level` (`% 11`), `option_turbo_speed` (`speed_ctrl_clamp_mode`), `option_turbo_frameskip` (`speed_ctrl_clamp_frameskip`), `option_turbo_mute` (`% 2`), `option_sound_enabled` (`% 2`), and `option_link_log_level` (`% 3`). <!-- event-driven -->
3. WHEN `load_config_file()` reads a `160`-byte (`40`-word) `tempgba.cfg` THEN the system SHALL restore indices `32..39` with identical clamping and invoke `solar_set_level()`, `adhoc_log_set_level()`, and `rewind_apply_mode()`. <!-- event-driven -->
4. IF `load_config_file()` reads a `124`-byte (`31`-word) or `128`-byte (`32`-word) legacy `tempgba.cfg` THEN the system SHALL restore all supported legacy fields, set `option_autosave_interval = 0` when `file_size == 124`, and preserve safe defaults for indices `32..39` without out-of-bounds reads. <!-- unwanted-behavior -->

**Independent Test**: Compilar com `scripts/build-psp.ps1`, validar serialização/desserialização em teste unitário C de layout/clamp para `31`, `32`, `40` e tamanho inválido (`12` bytes), e confirmar persistência entre reinícios no PPSSPP.

### P1: Corrigir Truncamento de `option_screen_scale` (`% 4` → `% 6`) ⭐ MVP

**User Story**: As a PSP player using `Fit GU` (`4`) or `16:9 GU` (`5`), I want my chosen scaling mode preserved after restarting the emulator or reloading a per-game config.

**Why P1**: Bug silencioso real que apaga os modos de tela adicionados no PR #3 (`fullscreen-16-9`).

**Acceptance Criteria**:

1. WHEN `load_config_file()` reads `file_options[0]` THEN the system SHALL compute `option_screen_scale = file_options[0] % 6`. <!-- event-driven -->
2. WHEN `load_game_config_file()` reads `file_options[0]` THEN the system SHALL compute `option_screen_scale = file_options[0] % 6`. <!-- event-driven -->

**Independent Test**: Salvar `option_screen_scale = 4` (`Fit GU`) e `5` (`16:9 GU`), recarregar `tempgba.cfg` e `.cfg` do jogo, e confirmar que ambos permanecem `4` e `5` em vez de resetarem para `0` e `1`.

## Edge Cases

- IF `tempgba.cfg` contains corrupted values above enum bounds (e.g. `0xFFFFFFFF` in words `0` or `32..39`) THEN the system SHALL clamp every field to its legal range without crashing or producing invalid enum states.
- IF `tempgba.cfg` has an unrecognized size (e.g. `16`, `132`, `200` bytes) THEN `load_config_file()` SHALL skip reading `file_options` and leave existing defaults intact.
- WHEN a `40`-word file is loaded while `option_sound_enabled == 0` THEN the audio thread SHALL keep `sceAudioSRC` released without requiring the user to toggle the menu again.

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| CFG-01 | P1: Salvar e Carregar Novos Campos | Tasks | Implementing |
| CFG-02 | P1: Salvar e Carregar Novos Campos | Tasks | Implementing |
| CFG-03 | P1: Salvar e Carregar Novos Campos | Tasks | Implementing |
| CFG-04 | P1: Salvar e Carregar Novos Campos | Tasks | Implementing |
| CFG-05 | P1: Corrigir `option_screen_scale` | Tasks | Implementing |
| CFG-06 | P1: Corrigir `option_screen_scale` | Tasks | Implementing |

**Coverage:** 6 total, 6 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Global config save (`save_config_file()` in `source/src/gui.c`) | CFG-01, CFG-02 |
| Global config load (`load_config_file()` in `source/src/gui.c`) | CFG-01, CFG-03, CFG-04, CFG-05 |
| Per-game config load (`load_game_config_file()` in `source/src/gui.c`) | CFG-06 |

## Success Criteria

- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` sem novos warnings em `gui.c`.
- [ ] `Fit GU` (`4`) e `16:9 GU` (`5`) sobrevivem ao ciclo salvar → reiniciar → carregar em `tempgba.cfg` e `.cfg` de jogo.
- [ ] Todos os 8 campos (`32..39`) sobrevivem ao ciclo salvar → reiniciar → carregar e arquivos legados de `31`/`32` words carregam sem erro.
