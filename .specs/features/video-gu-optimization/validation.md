# Video GU & Cache Optimization Validation

**Result**: PASS
**Feature**: `video-gu-optimization`
**Diff Range**: `29d6892..87f7b1e`

## Acceptance Criteria Evidence

| Req ID | Evidence (`file:line`) | Status |
| --- | --- | --- |
| VID-01 | `source/src/video.c:3345` substitui `sceKernelDcacheWritebackAll()` por `sceKernelDcacheWritebackRange(screen_texture, GBA_TEXTURE_WRITEBACK_BYTES)` (`81920` B) em `bitbilt_gu()`. | PASS |
| VID-02 | `source/src/video.c:3364` substitui `sceKernelDcacheWritebackAll()` por `sceKernelDcacheWritebackRange(screen_texture, GBA_TEXTURE_WRITEBACK_BYTES)` em `bitbilt_sw()`. | PASS |
| VID-03 | `source/src/video.c:3233-3245` define `gu_pending_sync` e helper `video_gu_sync_if_pending()`. | PASS |
| VID-04 | `source/src/video.c:3352` define `gu_pending_sync = 1;` sem `sceGuSync(0, GU_SYNC_FINISH)` inline em `bitbilt_gu()`. | PASS |
| VID-05 | `source/src/video.c:3249,3262,3344,3363,3416,3474,3575,3619,3659,3701,3733,3910` invocam `video_gu_sync_if_pending()` em `video_term()`, `flip_screen_cpu()`, `bitbilt_gu()`, `bitbilt_sw()`, `video_resolution_small()`, `clear_screen()`, `draw_box_*()`, `draw_hline()`, `draw_vline()` e `draw_volume()`. | PASS |

## Gate Results

- Build PSP Docker (`scripts/build-psp.ps1`): `BUILD_EXIT=0`, `video.o` compilado com `-O3` e zero warnings.
- Smoke test visual no PPSSPP v2.0.2 (Vulkan):
  - Biblioteca (`ppsspp_perf_lib2.png`): limpa, sem flickering/corrupção.
  - **Pokemon - Emerald Version** rodando em modo HLE (`ppsspp_hle_v2.png`) e modo External (`ppsspp_ext_after_down_x.png`): intro animada colorida (`GAME FREAK` / chuva/folhas) sem tearing ou artefatos de VRAM.

## Discrimination / Manual Check Note

- Sem runner unitário para `sceGu*`; cobertura manual recomendada em PSP real para medir ganho de FPS e checar alternância entre todos os 6 modos de escala (`SCALED_NONE`..`SCALED_FULL_16_9`) e `draw_volume()`.
