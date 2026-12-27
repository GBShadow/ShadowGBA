# ShadowGBA Ad-Hoc Guards, Indicator, Heap & Hot-Path Flags Design

**Spec**: `.specs/features/adhoc-guards-and-hud/spec.md`
**Status**: Draft

---

## Architecture Overview

Reaproveita `adhoc_link_is_connected()` como ponto único de verdade para travamento de Rewind/Fast-Forward e exibição dos badges de status em gameplay e no menu principal. A reserva de heap sobe de `-800` KB para `-1536` KB em `main.c`, e `Makefile` aplica `-O3` somente aos módulos de renderização/áudio/pacing.

```mermaid
flowchart TD
    A["adhoc_link_is_connected()"] --> B["gui.c: rewind_apply_mode()"]
    A --> C["gui.c: rewind_step_now() / rewind_tick()"]
    A --> D["gui.c: menu_rewind_step() popup"]
    A --> E["gui.c: draw_link_debug_overlay() [LINK ON] / MEM:K"]
    A --> F["gui.c: submenu_main() LINK ON [NO RWD/FF]"]
    A --> G["input.c: BUTTON_ID_FASTFORWARD -> sync=1"]
    A --> H["main.c: synchronize() -> sync=1"]
```

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `adhoc_link_is_connected()` | `source/src/adhoc_link.c:592` | Predicado único de sessão conectada |
| `speed_ctrl_is_turbo_allowed()` | `source/src/main.c:520` | Já bloqueia turbo quando conectado; reforçado por reset de `synchronize_flag = 1` |
| `rewind_shutdown()` | `source/src/rewind.c` | Chamado por `rewind_apply_mode()` quando Ad-Hoc conecta |
| `pixel_fill_rect()` / `pixel_draw_rect()` / `print_string()` | `source/src/video.c` | Renderizar badges e popup no tema Pixel GBA |
| `sceKernelTotalFreeMemSize()` | PSPSDK `pspkernel.h` | Reportar RAM livre (`KB`) na barra de debug |

---

## Components

### 1. Rewind Guard & Link Badges (`source/src/gui.c`)
- `rewind_apply_mode()`: inclui `|| adhoc_link_is_connected()` na condição de desligar/liberar `g_rewind_raw_buf`.
- `rewind_step_now()` e `rewind_tick()`: retornam imediatamente (`REWIND_ERR_DISABLED` / no-op) enquanto `adhoc_link_is_connected()`.
- `menu_rewind_step()`: se `adhoc_link_is_connected()`, desenha popup `(96,110)-(384,152)` `"Rewind disabled in Ad-Hoc"` por `900000 µs` e retorna.
- `draw_link_debug_overlay()`: se `connected && !option_link_debug_overlay`, desenha `[LINK ON]` em `(402,2)-(478,16)`. Se `option_link_debug_overlay != 0`, inclui `MEM:%luK` (`sceKernelTotalFreeMemSize() / 1024u`).
- `submenu_main()`: se `connected`, desenha `LINK ON [NO RWD/FF]` em `(356,2)-(476,16)`.

### 2. Fast-Forward Guard (`source/src/input.c`, `source/src/main.c`)
- `update_input()` (`case BUTTON_ID_FASTFORWARD`): se `adhoc_link_is_connected()`, força `synchronize_flag = 1` e retorna `0`.
- `synchronize()` (`main.c`): se `adhoc_link_is_connected() && !synchronize_flag`, força `synchronize_flag = 1`.

### 3. Heap & Compiler Flags (`source/src/main.c`, `source/Makefile`)
- `main.c:32`: `PSP_HEAP_SIZE_KB(-1536);` (antes `-800`).
- `Makefile`: `video.o sound.o speed_ctrl.o: CFLAGS += -O3`.

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| Usuário aciona `Rewind Step` durante Ad-Hoc | Popup `"Rewind disabled in Ad-Hoc"` e retorno sem alterar estado | Feedback claro sem dessincronizar |
| Usuário pressiona `BUTTON_ID_FASTFORWARD` durante Ad-Hoc | Força `synchronize_flag = 1` | Mantém velocidade `1×` |
| Turbo já ligado ao conectar Ad-Hoc | `synchronize()` reseta `synchronize_flag = 1` no próximo frame | Restaura `1×` e áudio |
| Memória livre baixa no PSP-1000 | `rewind_apply_mode()` desliga rewind com segurança se `malloc` falhar | Sem crash OOM |

---

## Risks & Concerns

| Concern | Location (`file:line`) | Impact | Mitigation |
| --- | --- | --- | --- |
| Margem de RAM no PSP-1000 (`32 MB`) com `PSP_HEAP_SIZE_KB(-1536)` | `source/src/main.c:32` | Reduz heap de usuário em `736 KB` (pode afetar ROMs de `16–32 MB` com Rewind `2.5 MB` ativo) | Telemetria `MEM:%luK` no overlay para validar em PSP real / PPSSPP; `rewind_apply_mode()` já faz fallback se `malloc` falhar |
| Trava somente em `LINK_CONNECTED` vs `state != LINK_IDLE` | `source/src/adhoc_link.c:592` | Durante `LINK_HOSTING`/`LINK_SCANNING`/`LINK_JOINING` ainda não há peer conectado | Logado como decisão `Confirmed?: n` na spec para o usuário confirmar antes da implementação final |
| Badges podem cobrir canto superior direito de HUD de jogos | `source/src/gui.c:398` | Pequena área `(402,2)-(478,16)` sobreposta somente enquanto Ad-Hoc estiver conectado | Compacto (`76×14 px`) e some automaticamente ao desconectar |
| Verificar se `sceKernelTotalFreeMemSize()` pode ter custo em hot-loop | `source/src/gui.c:418` | Executado apenas quando `option_link_debug_overlay != 0` | Sem impacto no modo padrão (`Debug Overlay = Off`) |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| Per-file `-O3` vs global `-O3` | Apenas `video.o sound.o speed_ctrl.o` | Evita regressões de timing/aliasing no dynarec ou código legado de I/O |
| Badge sempre visível quando Ad-Hoc conectado | `if (connected && !option_link_debug_overlay)` em `draw_link_debug_overlay()` | Usuário pediu indicativo visível sem precisar ligar barra completa de debug |
