# ShadowGBA Config Persistence & Scale Fix Design

**Spec**: `.specs/features/config-persistence/spec.md`
**Status**: Draft

---

## Architecture Overview

A persistência continua usando o formato binário posicional `tempgba.cfg` em `source/src/gui.c`, expandindo de `32` para `40` words (`u32`) com leitura retrocompatível por tamanho exato (`31`, `32` ou `40` words). A correção de `option_screen_scale` ajusta apenas o módulo de `% 4` para `% 6` tanto no config global quanto no config por jogo (`.cfg`).

```mermaid
flowchart LR
    A["save_config_file()"] --> B["file_options[0..39] (160 B)"]
    B --> C["tempgba.cfg"]
    C --> D["load_config_file()"]
    D --> E{"file_size"}
    E -->|124 B (31w)| F["Legacy fields + autosave=0 + defaults 32..39"]
    E -->|128 B (32w)| G["Legacy + autosave + defaults 32..39"]
    E -->|160 B (40w)| H["All fields + side effects"]
    E -->|Outro| I["Keep defaults"]
```

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `clamp_autosave_index()` | `source/src/gui.c` | Reutilizar para índice `31`. |
| `speed_ctrl_clamp_mode()` / `speed_ctrl_clamp_frameskip()` | `source/src/speed_ctrl.c` | Reutilizar nos índices `35` e `36`. |
| `solar_set_level()` | `source/src/solar.c` | Aplicar após restaurar índice `34`. |
| `adhoc_log_set_level()` | `source/src/adhoc_log.c` | Aplicar após restaurar índice `39`. |
| `rewind_apply_mode()` | `source/src/gui.c:318` | Aplicar após restaurar índice `32` (respeita `adhoc_link_is_connected()`). |

---

## Data Models

Layout posicional de `tempgba.cfg` (`u32`, little-endian):

| Índice | Campo | Faixa / Clamp | Default (se legado) |
| --- | --- | --- | --- |
| `0` | `option_screen_scale` | `% 6` (`0..5`) | `SCALED_X15_GU` (`1`) |
| `1..30` | Opções legadas + `gamepad_config_map[0..15]` | inalterado | inalterado |
| `31` | `option_autosave_interval` | `clamp_autosave_index()` | `0` |
| `32` | `option_rewind_mode` | `% 3` (`0..2`) | mantido default |
| `33` | `option_bios_mode` | `% 3` (`0..2`) | mantido default |
| `34` | `option_solar_level` | `% 11` (`0..10`) | mantido default |
| `35` | `option_turbo_speed` | `speed_ctrl_clamp_mode()` | mantido default |
| `36` | `option_turbo_frameskip` | `speed_ctrl_clamp_frameskip()` | mantido default |
| `37` | `option_turbo_mute` | `% 2` (`0..1`) | mantido default |
| `38` | `option_sound_enabled` | `% 2` (`0..1`) | mantido default |
| `39` | `option_link_log_level` | `% 3` (`0..2`) | mantido default |

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| `tempgba.cfg` ausente | Usa defaults em memória | Inicialização normal no primeiro uso |
| `tempgba.cfg` com tamanho diferente de `124`/`128`/`160` B | Ignora leitura do buffer e mantém defaults | Sem crash nem leitura fora de limite |
| Valores corrompidos (`> max`) em `file_options[0]` ou `32..39` | Aplica `%` / `clamp_*` na leitura e na escrita | Opções permanecem válidas |

---

## Risks & Concerns

| Concern | Location (`file:line`) | Impact | Mitigation |
| --- | --- | --- | --- |
| VLA `u32 file_options[file_size / 4]` na stack | `source/src/gui.c:2967` | Tamanho máximo limitado a `40` words (`160` B), mas sempre validado antes da declaração | Guarda `if` explícita aceita somente `31 * 4`, `32 * 4` e `40 * 4` |
| `set_sound_volume()` ao carregar `tempgba.cfg` no boot | `source/src/gui.c:3010` | `option_sound_enabled` é restaurado, mas `sound_update_thread` pode iniciar antes ou depois | Garantir que `load_config_file()` rode antes de `init_sound()` ou chamar `set_sound_volume()` quando seguro |
| `load_game_config_file()` não valida versão do `.cfg` | `source/src/gui.c:2907` | Mantém `GPSP_GAME_CONFIG_NUM` (`23` words) inalterado e apenas corrige `% 4` → `% 6` | Escopo mínimo sem quebrar `.cfg` existentes |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| Expandir array binário `u32` vs novo arquivo | Expandir `tempgba.cfg` de `32` → `40` words | Segue o padrão já adotado em `auto-save-state` (`31` → `32`), zero código extra de parser |
