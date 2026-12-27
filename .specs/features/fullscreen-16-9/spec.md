# ShadowGBA Fullscreen 16:9 Display Mode Specification

## Problem Statement

O GBA opera em resolução nativa `240x160` (proporção `3:2`), enquanto o PSP tem tela `480x272` (proporção `16:9`). Atualmente o ShadowGBA oferece apenas escalas proporcionais (`100% GU`, `150% GU`, `150% SW` e `User GU` com zoom uniforme via `generate_display_list(float mag)`), deixando barras laterais mesmo em `170%`. As issues abertas `#3`, `#4` e `#8` do repositório original (`phoe-nix/TempGBA4PSP-mod`) pedem suporte a tela cheia `16:9` no PSP.

## Goals

- [ ] Adicionar o modo `16:9 GU` (`SCALED_FULL_16_9`) para preencher os `480x272` pixels da tela do PSP via GPU sem barras laterais.
- [ ] Adicionar opcionalmente o modo proporcional máximo (`Fit GU`) que escala uniformemente até `170%` (`408x272`) sem distorcer a proporção `3:2`.
- [ ] Preservar intactos os modos legados (`SCALED_NONE`, `SCALED_X15_GU`, `SCALED_X15_SW`, `SCALED_USER`) e compatibilidade com `tempgba.cfg`.
- [ ] Manter o filtro bilinear (`option_screen_filter`) funcionando normalmente no modo `16:9 GU`.

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Fullscreen em software (`SW`) | A CPU do PSP sofre queda de FPS em escala não-inteira; a GPU (`GU`) faz `480x272` sem custo. |
| Shaders CRT / scanlines customizadas | Fora do escopo; pode ser uma spec separada. |
| Crop/overscan com recorte da área de jogo | Não solicitado; `16:9 GU` estica a imagem completa `240x160 → 480x272`. |
| Alteração na resolução da UI do menu | O menu e a Game Library já usam `480x272`. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Implementação de escala não-uniforme | Refatorar `generate_display_list(float mag)` para `generate_display_list_xy(float mag_x, float mag_y)` e manter `generate_display_list(mag)` como wrapper. | Mínima mudança em `source/src/video.c` e reaproveita o loop de slices `SLICE` e `GU_SPRITES`. | y |
| Valores de escala do `16:9 GU` | `dw = PSP_SCREEN_WIDTH (480)`, `dh = PSP_SCREEN_HEIGHT (272)`, `dx = 0`, `dy = 0`. | Garante preenchimento exato pixel a pixel sem erro de arredondamento float (`480.0 / 240.0 = 2.0`, `272.0 / 160.0 = 1.7`). | y |
| Enumeração de `option_screen_scale` | Adicionar `SCALED_FULL_16_9` ao final do enum (preservando os índices `0..3` existentes). | Garante compatibilidade total com `tempgba.cfg` e configs por jogo já salvos. | y |
| Padrão para novos usuários | Manter `SCALED_X15_GU` como padrão atual. | Evita mudar abruptamente a proporção de quem já usa o emulador. | y |
| Opção `Fit GU` (3:2 máximo) | `mag_x = mag_y = 272.0f / 160.0f` (`1.7`, gerando `408x272` centralizado com `dx = 36`, `dy = 0`). | Aproveita 100% da altura sem distorção, atendendo quem prefere aspect ratio fiel. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** `set_gba_resolution()` trata qualquer valor fora do enum conhecido com fallback seguro para `SCALED_X15_GU`, garantindo que `option_screen_scale` carregado de um `.cfg` corrompido nunca deixe `update_screen` nulo ou vertices fora da tela `480x272`.
- **Failure / partial-failure states:** Se `sceGuGetMemory()` retornar `NULL`, `generate_display_list_xy()` ignora o draw sem dereferenciar ponteiro nulo (preservando o comportamento atual).
- **State-transition integrity:** Alternar entre `100% GU`, `150% GU`, `150% SW`, `User GU`, `Fit GU` e `16:9 GU` em tempo de execução atualiza imediatamente `display_list_0` e limpa o framebuffer ao voltar para o jogo, evitando sobras visuais na lateral.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-user state.

---

## User Stories

### P1: Modo Fullscreen 16:9 via GPU (`16:9 GU`) ⭐ MVP

**User Story**: As a PSP player, I want a `16:9 GU` display option that fills the entire `480x272` PSP screen so that I can play GBA games without black sidebars.

**Why P1**: Resolve diretamente as issues abertas `#3`, `#4` e `#8` da origem usando apenas o pipeline GPU existente.

**Acceptance Criteria**:

1. The `scale_options[]` list in `source/src/gui.c` SHALL expose `16:9 GU` (mapped to `SCALED_FULL_16_9`) in the `emulator_options[]` screen scale selector. <!-- ubiquitous -->
2. WHEN `option_screen_scale` is set to `SCALED_FULL_16_9` THEN `set_gba_resolution()` in `source/src/video.c` SHALL generate `display_list_0` mapping source `(0,0)–(240,160)` to destination `(0,0)–(480,272)` and bind `update_screen = bitbilt_gu`. <!-- event-driven -->
3. WHILE `option_screen_scale` is `SCALED_FULL_16_9` and `option_screen_filter` is toggled THEN the GPU texture filter SHALL follow `option_screen_filter` (nearest or bilinear) without altering destination dimensions. <!-- state-driven -->
4. WHEN the user switches from `16:9 GU` back to `100% GU`, `150% GU`, or `Fit GU` THEN the system SHALL clear leftover edge pixels so no stale frame artifacts remain on the sides. <!-- event-driven -->
5. IF a persisted `tempgba.cfg` or per-game config stores an unknown `option_screen_scale` value THEN `set_gba_resolution()` SHALL fall back to `SCALED_X15_GU` safely. <!-- unwanted-behavior -->

**Independent Test**: Selecionar `16:9 GU` no menu de opções no PPSSPP, retornar ao jogo e confirmar que a imagem ocupa `480x272` sem barras pretas e sem artefatos ao alternar de volta para `100% GU`.

---

### P2: Modo Proporcional Máximo (`Fit GU` 3:2)

**User Story**: As a PSP player, I want a `Fit GU` option that fills the full `272px` height while preserving the `3:2` GBA aspect ratio so that I get maximum screen size without stretching.

**Why P2**: Aproveita a mesma refatoração `generate_display_list_xy()` com custo quase zero e atende jogadores puristas.

**Acceptance Criteria**:

1. The `scale_options[]` list in `source/src/gui.c` SHALL expose `Fit GU` (mapped to `SCALED_FIT_GU`). <!-- ubiquitous -->
2. WHEN `option_screen_scale` is set to `SCALED_FIT_GU` THEN `set_gba_resolution()` SHALL map the GBA frame to `408x272` centered horizontally (`dx = 36`, `dy = 0`) using `bitbilt_gu`. <!-- event-driven -->

**Independent Test**: Selecionar `Fit GU` no PPSSPP e verificar altura completa (`272px`) com barras laterais simétricas de `36px`.

---

## Edge Cases

- IF `option_screen_scale` is `SCALED_FULL_16_9` THEN `option_screen_mag` SHALL be ignored until the user switches back to `SCALED_USER`.
- WHEN the PSP switches between `video_resolution_large()` (menu `480x272`) and gameplay THEN the `16:9 GU` display list SHALL remain valid without requiring a ROM reload.
- WHEN `SCALED_FULL_16_9` is persisted in `tempgba.cfg` or game-specific `.cfg` THEN reopening the emulator SHALL restore `16:9 GU` automatically.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| DISP-01 | P1: Modo Fullscreen 16:9 (`16:9 GU`) | Design | Pending |
| DISP-02 | P1: Modo Fullscreen 16:9 (`16:9 GU`) | Design | Pending |
| DISP-03 | P1: Modo Fullscreen 16:9 (`16:9 GU`) | Design | Pending |
| DISP-04 | P1: Modo Fullscreen 16:9 (`16:9 GU`) | Design | Pending |
| DISP-05 | P1: Modo Fullscreen 16:9 (`16:9 GU`) | Design | Pending |
| DISP-06 | P2: Modo Proporcional Máximo (`Fit GU`) | - | Pending |
| DISP-07 | P2: Modo Proporcional Máximo (`Fit GU`) | - | Pending |

**Coverage:** 7 total, 0 mapped to tasks, 7 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Options UI (`emulator_options[]` / `scale_options[]` em `source/src/gui.c`) | DISP-01, DISP-06 |
| GU Display List (`generate_display_list_xy` / `set_gba_resolution` em `source/src/video.c`) | DISP-02, DISP-03, DISP-04, DISP-05, DISP-07 |
| Config Persistence (`save_config_file` / `load_config_file` em `source/src/gui.c`) | DISP-05 |

---

## Success Criteria

- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] `16:9 GU` preenche `480x272` sem barras laterais e sem erros de recorte.
- [ ] `Fit GU` exibe `408x272` centralizado (`dx = 36`, `dy = 0`) preservando proporção `3:2`.
- [ ] Modos antigos (`0..3`) e arquivos `tempgba.cfg` existentes permanecem 100% compatíveis.
