# ShadowGBA Optional Rewind Design

**Spec**: `.specs/features/rewind/spec.md`
**Status**: Draft

## Architecture

1. **`source/src/rewind.h` / `rewind.c` (puro C + `zlib`):**
   - Pool fixo alocado sob demanda quando `Rewind` sai de `Off` (default `2 MB`, máx. `4 MB`, máx. `12` slots).
   - Estrutura de slot (`RewindSlot`): `{ u32 offset; u32 comp_len; u32 raw_len; u32 seq; }`.
   - `rewind_push(const u8 *raw, u32 raw_len)`: comprime via `compress2(..., Z_BEST_SPEED)`. Se `comp_len > pool_bytes`, rejeita sem corromper o ring. Evicta o slot mais antigo até caber em `pool_bytes` e `max_slots`.
   - `rewind_pop(u8 *out_raw, u32 max_raw_len, u32 *out_len)`: descomprime o slot mais recente via `uncompress()`, valida `out_len == raw_len`, remove do topo (LIFO).
   - `rewind_clear()`: reseta índices/contadores em `reset_gba()`, `load_gamepak()` e `load_state()`.
   - `rewind_shutdown()`: libera buffer de pool quando usuário seleciona `Off`.

2. **Hooks em `memory.c`, `main.c` e `gui.c`:**
   - `memory.c`: adicionar `memory_capture_raw_savestate(u8 *dst, u32 max_len)` e `memory_restore_raw_savestate(const u8 *src, u32 len)` reaproveitando `SAVESTATE_BLOCK` (sem tocar no Memory Stick!).
   - `main.c`: no loop de frame em `update_gba()`, se `option_rewind_mode != 0` e `!adhoc_link_is_connected()`, capturar a cada `60` (`1s`) ou `120` (`2s`) frames; atalho `L + Select` faz `rewind_pop()` + `clear_metadata_area()`.
   - `gui.c`: adicionar `Rewind: Off / 1s / 2s` em `emulator_options[]` e ação `Rewind step` em `main_options[]`.
