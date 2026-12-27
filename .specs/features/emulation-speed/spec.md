# ShadowGBA Emulation Speed & Fast-Forward Specification

## Problem Statement

Atualmente o ShadowGBA possui apenas um modo turbo binário em `source/src/input.c:346-347` (`synchronize_flag ^= 1`) que fixa `used_frameskip_value = 4` em `source/src/main.c:576-577`, não limita a velocidade alvo (dificultando controle em *Pokémon* / RPGs), mantém a mixagem/saída de áudio ativa durante fast-forward (causando estalos e bloqueios que limitam o ganho de FPS no PSP), não protege `fps = 3600 / vblank_count` contra divisão por zero (`main.c:525`), e não bloqueia turbo durante sessões multiplayer **Ad-Hoc**. Precisamos de um controle completo de velocidade e otimização segura do loop de emulação.

## Goals

- [ ] Criar módulo isolado `source/src/speed_ctrl.{h,c}` gerenciando velocidade alvo (`1×`, `1.5×`, `2×`, `3×`, `Max`), frameskip de fast-forward (`4..9`), pacing por tempo RTC/vblank e auto-mute opcional durante turbo.
- [ ] Evitar gargalos reais no hot-loop de `source/src/main.c`: proteger `vblank_count == 0`, pular mixagem/saída bloqueante de áudio durante fast-forward quando `Mute in Turbo` estiver ativo, e desabilitar turbo automaticamente enquanto `adhoc_link_is_connected()`.
- [ ] Permitir configurar **Turbo Speed** (`1.5×` / `2×` / `3×` / `Max`), **Turbo Frameskip** (`2..9`), **Turbo Audio Mute** (`On` / `Off`, padrão `On`), **Emu Sound** (`On` / `Off`, padrão `On` — liberando o canal `sceAudioSRC` para plugins de música do PSP como `music.prx` / `mp3play`) e **Emu Volume** (`0..10`) no menu (`source/src/gui.c`).
- [ ] Garantir ganho real e mensurável de velocidade sem introduzir regressões em `1×` (normal) nem quebrar compatibilidade de `tempgba.cfg`.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Reescrita do dynarec MIPS (`cpu.c`) ou assembly ARM | Alto risco de regressões de compatibilidade; fora do escopo desta spec. |
| Underclocking abaixo de `1×` (slow-motion) | Não solicitado; o foco é aumentar a velocidade da emulação. |
| Turbo durante sessão multiplayer Ad-Hoc | Dessincronizaria os dois consoles; deve ser bloqueado automaticamente. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Velocidades de Turbo disponíveis | `Max` (sem throttle), `1.5×`, `2×`, `3×` (padrão `2×` ou `Max` quando o usuário aciona `BUTTON_ID_FASTFORWARD`). Default: `Max` para preservar comportamento esperado, ajustável para `1.5×/2×/3×`. | RPGs ficam muito mais jogáveis em `2×`/`3×`, enquanto `Max` continua disponível para pular cenas. | y |
| Áudio durante fast-forward | `Mute in Turbo = On` (padrão). | Evita `sceAudioOutputBlocking` segurar o FPS do turbo e elimina estalos. | y |
| Frameskip no turbo | Configurável `2..9` (padrão `6`, antes hardcoded em `4`). | Libera mais CPU do PSP para avançar frames lógicos da ROM. | y |
| Persistência de config | Manter compatibilidade com `tempgba.cfg` legado; novos campos assumem defaults seguros se ausentes. | Zero quebra em configs existentes. | y |
| Bloqueio em Ad-Hoc | Se `adhoc_link_is_connected()` for verdadeiro, `speed_ctrl_effective_turbo()` retorna `0` (`1×`). | Protege sincronização 2P. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** `turbo_speed_mode` limitado a `0..3` (`Max`, `1.5×`, `2×`, `3×`); `turbo_frameskip` limitado a `[2, 9]`; `vblank_count == 0` no cálculo de FPS retorna `fps = 999` (ou último válido) sem divisão por zero.
- **Failure / partial-failure states:** Se o timer RTC não avançar ou retroceder (`now_us < last_us`), o pacer reseta `last_us = now_us` e não entra em loop infinito.
- **State-transition integrity:** Ao sair do turbo (ou entrar em Ad-Hoc / menu / reset), `sound_pause` retorna ao estado normal sem deixar o jogo permanentemente mudo e `used_frameskip_type` volta para `option_frameskip_type`.
- **Concurrency / ordering:** Todas as decisões de pacing e mute rodam no thread principal em `synchronize()` (`main.c`).
- **Observability:** Modo `Show FPS` continua exibindo `fps(frames_drawn)` sem divisão por zero, e exibe marcador `Tx` (`T2`, `T3`, `TM`) no modo turbo para confirmar visualmente a velocidade selecionada.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator when turbo is active.

## User Stories

### P1: Controlador de Velocidade e Pacing (`speed_ctrl.{h,c}`) ⭐ MVP

**User Story**: As a PSP player, I want configurable fast-forward speed targets (`1.5×`, `2×`, `3×`, `Max`) and higher turbo frameskip (`2..9`) so that I can speed through grinding and cutscenes smoothly.

**Why P1**: Núcleo puro C testável em host que remove os valores hardcoded de `main.c:576-577`.

**Acceptance Criteria**:

1. `speed_ctrl_should_wait()` in `source/src/speed_ctrl.c` SHALL enforce exact target frame intervals for `1.5×` (`11111 µs`), `2×` (`8333 µs`), and `3×` (`5555 µs`) relative to `1×` (`16667 µs`), and return `0` (no wait) for `Max`. <!-- event-driven -->
2. `speed_ctrl_effective_frameskip()` SHALL clamp turbo frameskip to `[2, 9]` while turbo is active and return the normal user frameskip when turbo is inactive. <!-- ubiquitous -->
3. `speed_ctrl_calc_fps()` SHALL guard against `vblank_count == 0` so fast-forward never triggers division by zero. <!-- unwanted-behavior -->
4. IF `adhoc_link_is_connected()` is true THEN `speed_ctrl_is_turbo_allowed()` SHALL return `0` and force normal `1×` speed with audio restored. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror`) cobrindo `1×/1.5×/2×/3×/Max`, wrap/retrocesso de timestamp, clamp de frameskip `[2,9]`, guarda `vblank_count == 0` e bloqueio em Ad-Hoc.

### P1: Auto-Mute em Turbo e Otimização do Hot-Loop (`main.c` / `sound.c`) ⭐ MVP

**User Story**: As a PSP player, I want audio mixing/blocking paused cleanly while fast-forwarding (configurable) so that fast-forward reaches significantly higher FPS without audio crackling.

**Why P1**: Em PSP real, `sceAudioOutputBlocking` costuma ser o maior gargalo que impede o modo turbo de passar de ~1.5×.

**Acceptance Criteria**:

1. WHILE fast-forward is active, allowed, AND `option_turbo_mute` is enabled THEN `synchronize()` SHALL mute/pause audio output (`sound_pause`) without losing playback synchronization when returning to `1×`. <!-- state-driven -->
2. WHEN fast-forward is deactivated OR the user opens the menu / connects Ad-Hoc THEN audio pause state SHALL be restored cleanly to normal gameplay state. <!-- event-driven -->
3. WHEN fast-forward is active THEN `synchronize()` SHALL avoid calling `sceDisplayWaitVblankStart()` unconditionally and use `speed_ctrl_should_wait()` to pace `1.5×/2×/3×`. <!-- event-driven -->
4. WHEN `psp_fps_debug` is enabled during turbo THEN the HUD SHALL show the active turbo tag (`TM`, `T1.5`, `T2`, `T3`) alongside `fps(frames_drawn)`. <!-- event-driven -->

**Independent Test**: Build Docker `scripts/build-psp.ps1` com exit code `0` + medição comparativa de FPS antes/depois no PPSSPP/PSP real com a mesma ROM.

### P1: Desativar Som da Emulação e Volume para Plugins de Música do PSP ⭐ MVP

**User Story**: As a PSP player listening to background music via PSP plugins (`music.prx` / `mp3play`), I want an option to completely disable emulation sound (releasing `sceAudioSRC`) and adjust emulation volume smoothly so that music plugins can play cleanly alongside ShadowGBA.

**Why P1**: Em `source/src/sound.c:1018-1025`, mesmo com volume `0` ou `sound_pause == 1`, `sceAudioSRCOutputBlocking()` continua segurando o canal de áudio do PSP.

**Acceptance Criteria**:

1. The `Speed / Turbo` or `Settings` menu in `source/src/gui.c` SHALL expose `Emu Sound: On / Off` (default `On`) and `Emu Volume: 0..10` (calling `set_sound_volume()` immediately on change). <!-- ubiquitous -->
2. WHEN `Emu Sound` is set to `Off` THEN `sound_update_thread()` in `source/src/sound.c` SHALL release the `sceAudioSRC` channel via `psp_sound_release()` and skip `sceAudioSRCOutputBlocking()` (draining `sound_buffer_base` without blocking) so external PSP music plugins can use the audio hardware freely. <!-- event-driven -->
3. WHEN `Emu Sound` is switched back from `Off` to `On` THEN the audio thread SHALL re-acquire `sceAudioSRC` via `psp_sound_frequency()` and resume normal playback without restarting the ROM. <!-- event-driven -->

**Independent Test**: Compilar com `scripts/build-psp.ps1` e validar transição `On → Off → On` e ajuste de volume `0..10` sem travar o loop de emulação nem o thread de áudio.

### P2: Opções de Velocidade no Menu (`gui.c`)

**User Story**: As a PSP player, I want to configure `Turbo speed`, `Turbo skip`, and `Turbo mute` from the Options menu so that I can tune speed per preference without editing config files.

**Why P2**: Fecha a usabilidade do controlador de velocidade.

**Acceptance Criteria**:

1. The Options menu (ou submenu `Speed / Turbo` em `source/src/gui.c`) SHALL expose `Turbo speed: Max / 1.5x / 2x / 3x`, `Turbo skip: 2..9`, and `Turbo mute: On / Off`. <!-- ubiquitous -->
2. WHEN the user toggles `Turbo speed` or `Turbo skip` THEN the new setting SHALL take effect on the very next frame without restarting the ROM. <!-- event-driven -->

**Independent Test**: Abrir Options no PPSSPP, alterar `Turbo speed` e `Turbo mute`, voltar ao jogo e confirmar novo comportamento ao acionar o botão de Fast-Forward.

## Edge Cases

- IF a player enters turbo and then saves/loads state THEN normal `1×` pacing and audio SHALL resume cleanly after loading state.
- IF `now_us` wraps around `uint32_t` or jumps backwards THEN `speed_ctrl_should_wait()` SHALL reset its baseline timestamp instead of stalling.
- WHEN `option_turbo_mute` is `Off` THEN fast-forward SHALL keep audio running (for users who prefer sound even during turbo).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| SPD-01 | P1: Controlador de Velocidade | Design | Pending |
| SPD-02 | P1: Controlador de Velocidade | Design | Pending |
| SPD-03 | P1: Controlador de Velocidade | Design | Pending |
| SPD-04 | P1: Controlador de Velocidade | Design | Pending |
| SPD-05 | P1: Auto-Mute e Hot-Loop | Design | Pending |
| SPD-06 | P1: Auto-Mute e Hot-Loop | Design | Pending |
| SPD-07 | P1: Auto-Mute e Hot-Loop | Design | Pending |
| SPD-08 | P1: Auto-Mute e Hot-Loop | Design | Pending |
| SPD-09 | P2: Opções no Menu | - | Pending |
| SPD-10 | P2: Opções no Menu | - | Pending |
| SPD-11 | P1: Som/Volume para Plugins | Design | Pending |
| SPD-12 | P1: Som/Volume para Plugins | Design | Pending |
| SPD-13 | P1: Som/Volume para Plugins | Design | Pending |

**Coverage:** 13 total, 0 mapped to tasks, 13 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Speed Controller (`source/src/speed_ctrl.{h,c}`) | SPD-01, SPD-02, SPD-03, SPD-04 |
| Main Frame Loop (`synchronize` em `source/src/main.c`) | SPD-03, SPD-04, SPD-05, SPD-06, SPD-07, SPD-08 |
| Speed / Turbo Options UI (`source/src/gui.c`) | SPD-09, SPD-10, SPD-11 |
| Audio Channel Release (`source/src/sound.c`) | SPD-12, SPD-13 |

## Success Criteria

- [ ] Teste unitário C em host (`gcc -Wall -Wextra -Werror`) valida `speed_ctrl` (`Max/1.5×/2×/3×`, wrap de timestamp, clamp `[2,9]`, guarda `vblank_count == 0`, bloqueio Ad-Hoc).
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Com turbo desligado (`1×`), comportamento e áudio permanecem 100% idênticos ao atual.
- [ ] Com turbo ligado e `Turbo mute = On`, `sceAudioOutputBlocking` não limita mais o avanço de frames.
