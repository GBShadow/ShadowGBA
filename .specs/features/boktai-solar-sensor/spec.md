# ShadowGBA Boktai Solar Sensor Specification

## Problem Statement

A série *Boktai* (*Boktai: The Sun Is in Your Hand*, *Boktai 2*, *Boktai 3*) usa um sensor solar físico conectado ao barramento GPIO do cartucho (`0x80000C4`..`0x80000C8`). O ShadowGBA já intercepta esse barramento para o RTC em `source/src/memory.c:2393`, mas não emula o sensor solar, impedindo progredir em jogos *Boktai* sem patch externo.

## Goals

- [ ] Implementar módulo isolado `source/src/solar.{h,c}` emulando o contador serial de luz solar do cartucho *Boktai* (nível `0` = escuridão total até `10` = sol máximo).
- [ ] Ativar o sensor solar **somente** quando o `game_code` da ROM corresponder a *Boktai* (`U3I`, `U32`, `U33`), mantendo jogos RTC comuns 100% intactos.
- [ ] Expor `Solar sensor: 0..10` nas configurações do emulador (`source/src/gui.c`).
- [ ] Validar toda a máquina de estados do sensor em teste unitário C em host (`gcc -Wall -Wextra -Werror`).

## Out of Scope

| Feature | Reason |
| --- | --- |
| Leitura de webcam/sensor de luz real | PSP não possui sensor solar nativo. |
| Emulação de giroscópio (*WarioWare Twisted*) | Fora do escopo; o analógico já cobre inclinação básica documentada. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Detecção de jogo *Boktai* | Prefixos de `game_code` (bytes `0xAC..0xAE`): `U3I`, `U32`, `U33`. | Cobre todas as regiões de *Boktai 1*, *2* e *3*. | y |
| Mapeamento de nível solar | `0..10` (padrão `5`). `threshold = 0xE8 - (level * 0x16)` (mín `0x0C` em nível `10`, máx `0xE8` em nível `0`). | Compatível com o comportamento documentado de leitura do contador solar no GPIO GBA. | y |
| Pinos GPIO | `DATA (0xC4)`: bit 0 = CLK (borda de subida incrementa contador), bit 1 = RST (nível alto zera contador), bit 3 = FLG (alto quando `counter >= threshold`). | Protocolo padrão do sensor solar *Boktai*. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** `solar_set_level(int level)` faz clamp seguro em `[0, 10]`.
- **Failure / partial-failure states:** Em ROMs não-*Boktai* (`solar_is_enabled() == 0`), `write_rtc()` e leituras de `0x80000C4` seguem exatamente o caminho RTC original.
- **State-transition integrity:** `solar_reset(game_code)` reinicia `counter = 0`, `prev_data = 0` e detecta `enabled` a cada ROM carregada.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator.

## User Stories

### P1: Emulação do Sensor Solar *Boktai* (`solar.{h,c}`) ⭐ MVP

**User Story**: As a PSP player playing *Boktai 1/2/3*, I want to adjust simulated sunlight from `0` to `10` so that solar-powered weapons and puzzles work without hardware patches.

**Why P1**: Entrega suporte nativo ao periférico destacado no comparativo mGBA sem afetar jogos RTC comuns.

**Acceptance Criteria**:

1. `solar_detect_game()` in `source/src/solar.c` SHALL enable the solar sensor if and only if `game_code` starts with `"U3I"`, `"U32"`, or `"U33"`. <!-- ubiquitous -->
2. WHEN the ROM writes GPIO `0x80000C4` with RST bit (`0x02`) high THEN `solar_write_gpio()` SHALL reset the internal counter to `0`. <!-- event-driven -->
3. WHEN the ROM toggles CLK bit (`0x01`) from `0` to `1` while RST is low THEN `solar_write_gpio()` SHALL increment the internal counter (capped at `0xFF`). <!-- event-driven -->
4. WHEN the ROM reads GPIO `0x80000C4` while the sensor is enabled THEN `solar_read_data()` SHALL set bit `3` (`0x08`) if and only if `counter >= threshold(level)`. <!-- event-driven -->
5. IF `solar_set_level()` receives a value below `0` or above `10` THEN it SHALL clamp the value to `[0, 10]`. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host cobrindo detecção de código (`U3I`/`U32`/`U33` vs `BPEE`), clamp `0..10`, reset por RST, contagem por borda de subida de CLK e disparo do bit `0x08` exatamente no threshold.

### P2: Controle `Solar level` no Menu de Opções

**User Story**: As a PSP player, I want to change the solar level from the Options menu while playing *Boktai* so that I can charge my weapon or hide from sunlight on demand.

**Why P2**: Torna o sensor utilizável diretamente pela UI do ShadowGBA.

**Acceptance Criteria**:

1. The Options menu (`emulator_options[]` in `source/src/gui.c`) SHALL expose a `Solar level` selector cycling `0` through `10` (default `5`), updating `solar_set_level()`. <!-- ubiquitous -->

**Independent Test**: Compilar com `scripts/build-psp.ps1` e verificar a opção `Solar level` em Settings.

## Edge Cases

- IF a game uses RTC without solar sensor (e.g., *Pokémon Emerald*, code `BPEE`) THEN `solar_is_enabled()` SHALL return `0` and RTC behavior SHALL remain identical.
- WHEN `level == 0` THEN the solar threshold (`0xE8`) keeps bit `0x08` low for short charge loops (total darkness).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| SOL-01 | P1: Emulação do Sensor Solar | Design | Pending |
| SOL-02 | P1: Emulação do Sensor Solar | Design | Pending |
| SOL-03 | P1: Emulação do Sensor Solar | Design | Pending |
| SOL-04 | P1: Emulação do Sensor Solar | Design | Pending |
| SOL-05 | P1: Emulação do Sensor Solar | Design | Pending |
| SOL-06 | P2: Controle no Menu | - | Pending |

**Coverage:** 6 total, 0 mapped to tasks, 6 unmapped ⚠️ (pre-Tasks phase)

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Solar Core (`source/src/solar.{h,c}`) | SOL-01, SOL-02, SOL-03, SOL-04, SOL-05 |
| GPIO Hook (`write_rtc` / `load_gamepak` em `source/src/memory.c`) | SOL-01, SOL-02, SOL-03, SOL-04 |
| Options UI (`emulator_options[]` em `source/src/gui.c`) | SOL-06 |

## Success Criteria

- [ ] Teste unitário C em host compila com `gcc -Wall -Wextra -Werror` e passa todos os cenários.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
