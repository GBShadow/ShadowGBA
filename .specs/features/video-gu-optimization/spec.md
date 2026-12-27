# ShadowGBA Video GU & Cache Optimization Specification

## Problem Statement

A cada frame renderizado em `source/src/video.c`, `bitbilt_gu()` (`video.c:3325-3332`) e `bitbilt_sw()` (`video.c:3344-3351`) chamam `sceKernelDcacheWritebackAll()` (descarregando todo o data cache de 16 KB do Allegrex mesmo quando apenas o framebuffer `screen_texture` mudou) e bloqueiam a CPU com `sceGuSync(0, GU_SYNC_FINISH)` imediatamente após `sceGuFinish()`. Isso desperdiça ciclos de CPU no PSP real e reduz a margem de FPS em jogos pesados e no modo turbo.

## Goals

- [ ] Substituir `sceKernelDcacheWritebackAll()` em `bitbilt_gu()` e `bitbilt_sw()` por `sceKernelDcacheWritebackRange(screen_texture, GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16))` (`81.920` bytes exatos, alinhado à linha de cache de 64 bytes).
- [ ] Adiar `sceGuSync(0, GU_SYNC_FINISH)` de `bitbilt_gu()` via flag `gu_pending_sync`, sincronizando apenas antes da próxima submissão GU, troca CPU (`flip_screen_cpu()`) ou encerramento (`video_term()`).
- [ ] Preservar 100% de fidelidade visual em todos os 6 modos de escala (`SCALED_NONE`, `SCALED_X15_GU`, `SCALED_X15_SW`, `SCALED_USER`, `SCALED_FIT_GU`, `SCALED_FULL_16_9`), overlays, volume OSD e screenshots do menu.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Reescrever rasterizador de scanlines (`render_scanline_*`) ou usar VRAM swizzling | Alto risco de artefatos gráficos; otimização focada apenas no envio frame→GE. |
| Trocar `draw_volume()` ou primitivas de menu para async | Executam raramente fora do hot-path crítico de emulação. |
| Double-buffering de `screen_texture` | Aumentaria uso de VRAM/complexidade sem ganho necessário para o passo atual. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Endereço e tamanho do writeback | `screen_texture` (`0x04000000 + PSP_FRAME_SIZE * 2`, múltiplo de 64 B) com tamanho `GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16)` (`256 * 160 * 2 = 81920` B, múltiplo de 64 B). | Cobre exatamente os `160` scanlines × stride `256` u16 usados pela textura `sceGuTexImage(0, 256, 256, GBA_LINE_SIZE, screen_texture)`. | y |
| Pontos de sincronização obrigatórios (`video_gu_sync_if_pending`) | Antes de todo `sceGuStart(GU_DIRECT, display_list)`, em `flip_screen_cpu()` e em `video_term()`. | Impede que CPU ou nova display list sobrescreva `display_list` / `draw_frame` enquanto a GE ainda desenha o frame anterior. | y |
| Preservar `sceGuSync` imediato nas funções de menu/UI (`draw_box_*`, `draw_hline`, `draw_vline`, `draw_volume`, `video_resolution_small`) | Apenas `bitbilt_gu()` deixa `gu_pending_sync = 1`; as demais sincronizam antes de iniciar (via helper) e mantêm seu `sceGuSync` final. | Mantém risco mínimo em caminhos de menu/OSD executados fora do loop de jogo. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium)

- **Concurrency / ordering:** CPU e Graphics Engine (GE) do PSP operam em paralelo enquanto `gu_pending_sync == 1`; toda chamada que reutiliza `display_list` ou lê/escreve o framebuffer via CPU (`flip_screen_cpu`, `pixel_fill_rect`, `print_string`) ou desliga a GE (`video_term`) SHALL drenar `gu_pending_sync` antes de agir.
- **Input validation & bounds:** `GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16)` (`81920`) está totalmente contido na textura alocada (`256 * 256 * 2 = 131072` bytes em VRAM) e alinhado a 64 bytes.
- **Failure / partial-failure states:** IF `video_term()` for chamado com `gu_pending_sync == 1` THEN a GE SHALL ser sincronizada antes de `sceGuTerm()` para evitar travamento no exit para o XMB.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `data lifecycle`, `external-dependency failure`, `observability`): N/A for this scope.

## User Stories

### P1: Writeback Seletivo de Cache para `screen_texture` ⭐ MVP

**User Story**: As a PSP player, I want frame flushes to write back only `screen_texture` instead of invalidating/flushing the entire PSP data cache so that more CPU cycles remain available for GBA emulation.

**Why P1**: Remove overhead de CPU executado `60` vezes por segundo em todo modo de vídeo.

**Acceptance Criteria**:

1. WHEN `bitbilt_gu()` flushes `screen_texture` to memory THEN the system SHALL call `sceKernelDcacheWritebackRange(screen_texture, GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16))` instead of `sceKernelDcacheWritebackAll()`. <!-- event-driven -->
2. WHEN `bitbilt_sw()` flushes `screen_texture` to memory THEN the system SHALL call `sceKernelDcacheWritebackRange(screen_texture, GBA_LINE_SIZE * GBA_SCREEN_HEIGHT * sizeof(u16))` instead of `sceKernelDcacheWritebackAll()`. <!-- event-driven -->

**Independent Test**: Compilar com `scripts/build-psp.ps1`, inspecionar que não resta `sceKernelDcacheWritebackAll()` em `bitbilt_gu()`/`bitbilt_sw()`, e validar frames sem tearing ou pixels sujos no PPSSPP em modos GU e SW.

### P1: `sceGuSync` Diferido Seguro em `bitbilt_gu()` ⭐ MVP

**User Story**: As a PSP player, I want the CPU to continue preparing the next frame while the PSP GE finishes blitting the current frame so that frame pacing and fast-forward throughput improve.

**Why P1**: Elimina stall síncrono da CPU em `bitbilt_gu()` (`source/src/video.c:3332`).

**Acceptance Criteria**:

1. The `source/src/video.c` module SHALL maintain a file-static `gu_pending_sync` flag and a `video_gu_sync_if_pending(void)` helper that calls `sceGuSync(0, GU_SYNC_FINISH)` and clears the flag only when `gu_pending_sync != 0`. <!-- ubiquitous -->
2. WHEN `bitbilt_gu()` finishes submitting `display_list_0` THEN the system SHALL set `gu_pending_sync = 1` instead of calling `sceGuSync(0, GU_SYNC_FINISH)` inline. <!-- event-driven -->
3. WHEN `bitbilt_gu()`, `bitbilt_sw()`, `clear_screen()`, `video_resolution_small()`, `draw_box_line()`, `draw_box_fill()`, `draw_box_alpha()`, `draw_hline()`, `draw_vline()`, `draw_volume()`, `flip_screen_cpu()`, or `video_term()` executes THEN the system SHALL invoke `video_gu_sync_if_pending()` before starting a new `GU_DIRECT` display list, displaying CPU-drawn buffers, or shutting down the GU. <!-- event-driven -->

**Independent Test**: Compilar com `scripts/build-psp.ps1`, executar ROMs no PPSSPP em `SCALED_NONE`, `SCALED_X15_GU`, `SCALED_X15_SW`, `SCALED_FIT_GU` e `SCALED_FULL_16_9`, alternar menu/overlay/volume e sair para confirmar ausência de flickering, corrupção ou hang.

## Edge Cases

- IF the user opens the emulator menu immediately after a `bitbilt_gu()` frame THEN `video_gu_sync_if_pending()` SHALL drain the pending GU list before `clear_screen()` / `flip_screen_cpu()` touches `draw_frame`.
- IF the user switches scaling mode from `GU` to `SCALED_X15_SW` mid-game THEN `clear_screen()` / `bitbilt_sw()` SHALL drain any pending GU list before the CPU writes pixels directly to VRAM.
- IF `screen_texture` lies in cached vs uncached address space THEN `sceKernelDcacheWritebackRange()` remains safe on PSP allegrex (writes back any dirty cache lines covering `[addr, addr + size)`).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| VID-01 | P1: Writeback Seletivo de Cache | Tasks | Implementing |
| VID-02 | P1: Writeback Seletivo de Cache | Tasks | Implementing |
| VID-03 | P1: `sceGuSync` Diferido Seguro | Tasks | Implementing |
| VID-04 | P1: `sceGuSync` Diferido Seguro | Tasks | Implementing |
| VID-05 | P1: `sceGuSync` Diferido Seguro | Tasks | Implementing |

**Coverage:** 5 total, 5 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| `bitbilt_gu()` (`source/src/video.c`) | VID-01, VID-03, VID-04, VID-05 |
| `bitbilt_sw()` (`source/src/video.c`) | VID-02, VID-05 |
| GU entrypoints, `flip_screen_cpu()`, `video_term()` (`source/src/video.c`) | VID-03, VID-05 |

## Success Criteria

- [ ] `bitbilt_gu()` e `bitbilt_sw()` não chamam mais `sceKernelDcacheWritebackAll()`.
- [ ] `bitbilt_gu()` não bloqueia com `sceGuSync(0, GU_SYNC_FINISH)` inline e todas as entradas `GU_DIRECT` / `flip_screen_cpu()` / `video_term()` respeitam `video_gu_sync_if_pending()`.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0` e teste visual no PPSSPP não apresenta tearing, flicker ou hang ao abrir/fechar menu.
