# ShadowGBA Video GU & Cache Optimization Design

**Spec**: `.specs/features/video-gu-optimization/spec.md`
**Status**: Draft

---

## Architecture Overview

Em vez de `sceKernelDcacheWritebackAll()` + `sceGuSync(0, GU_SYNC_FINISH)` bloqueante por frame, `source/src/video.c` passa a fazer writeback apenas da região exata de `screen_texture` e sincroniza a GE sob demanda usando `gu_pending_sync` + `video_gu_sync_if_pending()`.

```mermaid
flowchart LR
    A["bitbilt_gu()"] --> B["video_gu_sync_if_pending()"]
    B --> C["sceKernelDcacheWritebackRange(screen_texture, 81920)"]
    C --> D["sceGuStart -> sceGuCallList -> sceGuFinish"]
    D --> E["gu_pending_sync = 1 (CPU retorna imediato)"]
    F["Qualquer outro GU / flip_screen_cpu / video_term"] --> G["video_gu_sync_if_pending()"]
```

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `screen_texture` | `source/src/video.c:50` | Ponteiro em `0x04000000 + PSP_FRAME_SIZE * 2` (alinhado a 64 B) |
| `GBA_LINE_SIZE` / `GBA_SCREEN_HEIGHT` | `source/src/video.h:26-27` | `256 * 160 * sizeof(u16) = 81920` B (múltiplo de 64 B) |
| `display_list` / `display_list_0` | `source/src/video.c` | Display lists existentes; reutilização protegida por `video_gu_sync_if_pending()` |

---

## Components

### Cache & Sync Helpers (`source/src/video.c`)

- `#define GBA_TEXTURE_WRITEBACK_BYTES (GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16))` (`81920` B).
- `static int gu_pending_sync = 0;`
- `static inline void video_gu_sync_if_pending(void)`:
  ```c
  if (gu_pending_sync)
  {
    sceGuSync(0, GU_SYNC_FINISH);
    gu_pending_sync = 0;
  }
  ```
- `bitbilt_gu()`:
  - Chama `video_gu_sync_if_pending()` antes de `sceGuStart(GU_DIRECT, display_list)`.
  - Chama `sceKernelDcacheWritebackRange(screen_texture, GBA_TEXTURE_WRITEBACK_BYTES)`.
  - Executa `sceGuStart` → `sceGuCallList(display_list_0)` → `sceGuFinish()`.
  - Define `gu_pending_sync = 1;` (sem `sceGuSync` inline).
- `bitbilt_sw()`:
  - Chama `video_gu_sync_if_pending()` antes de `sceGuStart(GU_DIRECT, display_list)`.
  - Chama `sceKernelDcacheWritebackRange(screen_texture, GBA_TEXTURE_WRITEBACK_BYTES)`.
  - Mantém `sceGuFinish(); sceGuSync(0, GU_SYNC_FINISH);` antes da cópia CPU→VRAM.
- Demais entrypoints que usam `GU_DIRECT` ou tocam framebuffer/GE:
  - `clear_screen()`, `video_resolution_small()`, `draw_box_line()`, `draw_box_fill()`, `draw_box_alpha()`, `draw_hline()`, `draw_vline()`, `draw_volume()`, `flip_screen_cpu()`, `video_term()` chamam `video_gu_sync_if_pending()` no início.

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| Menu abre imediatamente após `bitbilt_gu()` | `clear_screen()` / `flip_screen_cpu()` drena `gu_pending_sync` primeiro | Zero flicker ou lixo visual |
| Troca de modo `GU` → `SW` mid-game | `clear_screen()` / `bitbilt_sw()` drena `gu_pending_sync` | VRAM não é sobrescrita pela CPU com GE ativa |
| Saída do emulador com frame pendente | `video_term()` drena `gu_pending_sync` antes de `sceGuTerm()` | Encerramento limpo sem hang |

---

## Risks & Concerns

| Concern | Location (`file:line`) | Impact | Mitigation |
| --- | --- | --- | --- |
| Sobreposição entre CPU escrevendo `screen_texture` no frame `N+1` e GE lendo `screen_texture` do frame `N` | `source/src/video.c:3325` | Possível tearing sutil se CPU rasterizar rápido demais antes do término do blit GU | `bitbilt_gu()` e demais funções chamam `video_gu_sync_if_pending()` antes de novo frame; validar visualmente em PPSSPP/PSP real — se houver tearing, manter `sceGuSync` apenas em `flip_screen()` |
| `copy_screen()` lê `screen_texture` via CPU | `source/src/video.c:3480` | `copy_screen()` apenas lê `screen_texture` (não escreve), sem conflito de escrita com a GE | Ainda assim seguro; `clear_screen()` / `flip_screen_cpu()` já sincronizam ao abrir o menu |
| `flip_screen()` (`sceGuSwapBuffers`) chamado após `bitbilt_gu()` | `source/src/video.c:3240` | `sceGuSwapBuffers()` agenda troca na fila da GE; no PSPSDK é seguro com lista finalizada via `sceGuFinish()` | Validar no PPSSPP com todos os 6 modos de escala |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| Writeback de `81920` B vs `131072` B (`256×256×2`) | `81920` B (`256×160×2`) | Os pixels fora das linhas `0..159` não são renderizados pelo `display_list_0` |
| Helper único `video_gu_sync_if_pending()` | `static inline` em `video.c` | Evita esquecer de zerar `gu_pending_sync` em algum entrypoint |
