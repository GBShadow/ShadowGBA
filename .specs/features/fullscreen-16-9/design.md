# ShadowGBA Fullscreen 16:9 Display Mode Design

**Spec**: `.specs/features/fullscreen-16-9/spec.md`
**Status**: Draft

## Overview

Adicionar dois novos modos de escala GPU ao ShadowGBA sem quebrar a compatibilidade com `tempgba.cfg` existente (`SCALED_NONE=0`, `SCALED_X15_GU=1`, `SCALED_X15_SW=2`, `SCALED_USER=3`):

- `SCALED_FIT_GU = 4` → `408×272` centralizado (`dx = 36`, `dy = 0`), preservando proporção `3:2`.
- `SCALED_FULL_16_9 = 5` → `480×272` exato (`dx = 0`, `dy = 0`), preenchendo a tela inteira do PSP via GPU.

## Architecture Decisions

1. **Preservar índices legados (`0..3`) em `source/src/main.h`:**
   ```c
   #define SCALED_NONE      0
   #define SCALED_X15_GU    1
   #define SCALED_X15_SW    2
   #define SCALED_USER      3
   #define SCALED_FIT_GU    4
   #define SCALED_FULL_16_9 5
   ```
   Isso garante que configs antigas (`tempgba.cfg` e `.cfg` por jogo) continuem carregando o modo exato do usuário.

2. **Refatorar `generate_display_list()` em `source/src/video.c`:**
   Criar `static void generate_display_list_wh(u32 dw, u32 dh)` (ou `generate_display_list_xy(float mag_x, float mag_y)`) para calcular diretamente `dx = (PSP_SCREEN_WIDTH - dw) >> 1` e `dy = (PSP_SCREEN_HEIGHT - dh) >> 1`, evitando erro de arredondamento float em `480×272`. Manter `generate_display_list(float mag)` como wrapper fino.

3. **Limpeza de framebuffer ao trocar modo:**
   Em `set_gba_resolution()`, adicionar `default:` com fallback seguro para `SCALED_X15_GU` e garantir `clear_screen(COLOR32_BLACK)` no retorno ao jogo para eliminar artefatos laterais ao sair de `16:9 GU`.

4. **UI em `source/src/gui.c`:**
   Expandir `scale_options[]` de `4` para `6` entradas (`"100% GU"`, `"150% GU"`, `"150% SW"`, `"User GU"`, `"Fit GU"`, `"16:9 GU"`) e atualizar a contagem no `STRING_SELECTION_OPTION` de `emulator_options[]` (`4` → `6`).

## Verification Strategy

- **Unit test em host (C, `gcc -Wall -Wextra -Werror`):** validar cálculo de `(dx, dy, dw, dh)` para todos os modos `0..5` e fallback de valor inválido (`99 → SCALED_X15_GU`).
- **Build gate:** `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` com exit code `0`.
- **Verificação visual no PPSSPP:** alternar para `16:9 GU`, `Fit GU` e de volta para `100% GU`.
