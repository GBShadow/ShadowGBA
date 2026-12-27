# ShadowGBA PSP Ad-Hoc Link Cable Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/adhoc-link/design.md`
**Status**: Draft

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Debug Logger (`adhoc_log.{h,c}`) | unit | Níveis, RTC, ring de 8 erros `sce*`, rotação `256 KB → .old`, falha de abertura | `source/src/adhoc_log.*` | `gcc -Wall -Wextra -Werror` |
| Protocol & SIO FSM (`adhoc_link.{h,c}`) | unit | CRC16, packet framing, Host/Join handshake, `MULTIPLAYER` 16b, `NORMAL32`, `PING`/`PONG`, timeouts | `source/src/adhoc_link.*` | `gcc -Wall -Wextra -Werror` |
| PSP Backend (`adhoc_psp.c`, `Makefile`) | none | Build gate Docker (`libpspnet_adhoc*`, `libpsputility`) + teste 2× PPSSPP | `source/src/adhoc_psp.c` | `scripts/build-psp.ps1` |
| Memory SIO Hooks (`memory.{h,c}`) | none | Build gate + regressão offline (`LINK_IDLE`) | `source/src/memory.c` | `scripts/build-psp.ps1` |
| Link UI & Debug Overlay (`gui.c`, `main.c`) | none | Build gate + verificação visual no PPSSPP | `source/src/gui.c` | `scripts/build-psp.ps1` |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após cada tarefa em `source/src/` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Unit | Após `T1` e `T2` | `gcc -Wall -Wextra -Werror` (host test suite) |
| Full | Ao final da implementação | `scripts/build-psp.ps1` + testes unitários C + checklist 2× PPSSPP |

---

## Execution Plan

Total: **7 tasks** (fits a single inline batch, or can be split by phase if preferred).

### Dependency Chain (All Phases)

```
T1 → T2 → T3 → T4 → T5 → T6 → T7
```

- **Phase 1 — Logging & Protocol Core:** `T1 → T2`
- **Phase 2 — PSP Ad-Hoc Transport & Makefile:** `T3 → T4`
- **Phase 3 — Emulator Hooks, UI & Dual-PPSSPP Validation:** `T5 → T6 → T7`

---

## Task Breakdown

### T1: Implementar `adhoc_log.{h,c}` (logger persistente + rotação + ring buffer)

**What**: Criar `source/src/adhoc_log.h` e `source/src/adhoc_log.c` com níveis `OFF`/`INFO`/`VERBOSE`, timestamp RTC injetável, log hexadecimal de erros `sce*`, ring buffer de 8 erros e 32 frames `TRACE`, rotação `256 KB → adhoc_debug.old`, `adhoc_log_clear()` e `adhoc_log_get_snapshot()`.
**Where**: `source/src/adhoc_log.c`
**Depends on**: None
**Reuses**: nenhuma dependência de rede; compatível com host C e PSPSDK
**Requirement**: LNK-01, LNK-02, LNK-03, LNK-05, LNK-06

**Done when**:
- [x] Teste unitário `test_adhoc_log.c` compila com `gcc -Wall -Wextra -Werror` e valida níveis, erro hex `0x%08X`, rotação `256 KB` e fallback read-only
- [x] `adhoc_debug.log` + `.old` nunca excedem `512 KB`

**Tests**: unit
**Gate**: unit
**Commit**: `feat(adhoc): adiciona logger persistente e ring buffer de debug`

---

### T2: Implementar `adhoc_link.{h,c}` (pacote `SGBA` CRC16 + FSM + SIO 16b/32b)

**What**: Criar `source/src/adhoc_link.h` e `source/src/adhoc_link.c` com `LinkPacket` packed (18 bytes + CRC-16/CCITT), interface `AdhocTransport`, FSM (`IDLE..CONNECTED..ERROR`), handshake Host/Client (`player_id` 0/1), troca `MULTIPLAYER` (`SIOMULTI0..3`, `SIOCNT`, `IRQ_SERIAL`), `NORMAL32`, `PING`/`PONG` RTT e timeouts (`15000 ms` pairing / `3000 ms` connected).
**Where**: `source/src/adhoc_link.c`
**Depends on**: T1
**Reuses**: `adhoc_log_write`, `adhoc_log_sce_error`, `adhoc_log_record_packet`
**Requirement**: LNK-08, LNK-09, LNK-10, LNK-11, LNK-14, LNK-15, LNK-16, LNK-17, LNK-18

**Done when**:
- [x] Teste unitário `test_adhoc_link.c` compila com `gcc -Wall -Wextra -Werror` e passa handshake, troca 16b/32b, CRC ruim, pacote duplicado, RTT e timeouts
- [x] Todo erro ou transição grava entrada correspondente via `adhoc_log`

**Tests**: unit
**Gate**: unit
**Commit**: `feat(adhoc): implementa protocolo SGBA, CRC16 e maquina de estados SIO`

---

### T3: Implementar backend `adhoc_psp.c` (`sceNetAdhoc*` + `sceUtilityLoadNetModule`)

**What**: Criar `source/src/adhoc_psp.c` implementando `AdhocTransport` real sobre `psputility_netmodules`, `pspnet`, `pspnet_adhoc`, `pspnet_adhocctl`, `pspnet_adhocmatching` (porta `0x309`, `ADHOC_F_NONBLOCK`) e registrando cada retorno `sce*` em `adhoc_log_sce_error()`.
**Where**: `source/src/adhoc_psp.c`
**Depends on**: T2
**Reuses**: `AdhocTransport`, `adhoc_log_sce_error`
**Requirement**: LNK-02, LNK-08, LNK-09, LNK-10, LNK-11

**Done when**:
- [x] Cada chamada `sce*` loga código hexadecimal em caso de falha (`ret < 0`)
- [x] Retorno `would-block` em `recv` não é logado como erro
- [x] Desconexão encerra PDP socket e grupo Ad-Hoc sem vazar recursos

**Tests**: none
**Gate**: quick
**Commit**: `feat(adhoc): adiciona backend PSP Ad-Hoc com diagnostico sce*`

---

### T4: Linkar módulos e libs Ad-Hoc no `source/Makefile`

**What**: Adicionar `adhoc_log.o`, `adhoc_link.o`, `adhoc_psp.o` e libs `-lpspnet_adhoc -lpspnet_adhocctl -lpspnet_adhocmatching -lpsputility` em `source/Makefile`.
**Where**: `source/Makefile`
**Depends on**: T3
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: LNK-08, LNK-09

**Done when**:
- [x] `scripts/build-psp.ps1` compila e linka `source/EBOOT.PBP` com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `build(psp): linka bibliotecas Ad-Hoc e novos objetos no Makefile`

---

### T5: Conectar hooks SIO em `memory.{h,c}` e polling em `main.c`

**What**: Declarar `REG_SIOMULTI0..3` e `REG_SIOMLT_SEND` em `source/src/memory.h`; encaminhar escritas `0x120`, `0x128`, `0x12A`, `0x134` para `adhoc_link_on_sio_write()` somente quando `LINK_CONNECTED`; chamar `adhoc_link_poll()` em `update_gba()` e `adhoc_link_shutdown()` no encerramento/troca de ROM.
**Where**: `source/src/memory.c`
**Depends on**: T4
**Reuses**: `sio_control`, `write_io_register16`, `write_io_register32`, `update_gba`
**Requirement**: LNK-12, LNK-13, LNK-14, LNK-18

**Done when**:
- [x] `LINK_IDLE` preserva comportamento offline idêntico ao atual
- [x] Build gate passa: `scripts/build-psp.ps1` com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(sio): integra hooks de registradores SIO com adhoc_link`

---

### T6: Adicionar submenu `Link Cable` e `Debug Overlay` em `gui.c`

**What**: Adicionar submenu `Link Cable` (`Host Room`, `Join Room`, `Disconnect`, `Room Code`, `Log Level`, `Debug Overlay`, `Clear Debug Log`) e helper `draw_link_debug_overlay()` usando `adhoc_log_get_snapshot()` em `source/src/gui.c`.
**Where**: `source/src/gui.c`
**Depends on**: T5
**Reuses**: `draw_pixel_topbar`, `draw_pixel_footer`, `pixel_fill_rect`, `print_string`, `adhoc_log_get_snapshot`
**Requirement**: LNK-04, LNK-05, LNK-07, LNK-08, LNK-09, LNK-10, LNK-11

**Done when**:
- [x] Submenu segue paleta **Pixel GBA** e controles `○` Confirm / `×` Back
- [x] Overlay exibe estado, papel (`HOST`/`JOIN`), RTT, `TX/RX/ERR` e último erro `sce*` sem sobrepor a área de status
- [x] Build gate passa: `scripts/build-psp.ps1` com exit code `0`

**Tests**: none
**Gate**: quick
**Commit**: `feat(gui): adiciona submenu Link Cable e overlay de debug Ad-Hoc`

---

### T7: Criar guia de validação 2× PPSSPP e validar feature completa

**What**: Criar `.specs/features/adhoc-link/ppsspp-test.md` com instruções exatas de rede Ad-Hoc no PPSSPP 2.0.2 (2 instâncias + `127.0.0.1` + MACs distintos + coleta de `adhoc_debug.log`), rodar suíte unitária + build PSP e gerar `.specs/features/adhoc-link/validation.md`.
**Where**: `.specs/features/adhoc-link/ppsspp-test.md`
**Depends on**: T6
**Reuses**: `scripts/build-psp.ps1`, `scripts/run-ppsspp.ps1`
**Requirement**: LNK-19, LNK-20

**Done when**:
- [x] Guia documenta passo a passo reproduzível em 2 instâncias do PPSSPP e em PSP físico (incluindo checagem de heap `-800` caso `sceNetInit` falhe)
- [x] `validate_state.py adhoc-link` passa com `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(adhoc): adiciona guia de teste 2x PPSSPP e validacao final`
