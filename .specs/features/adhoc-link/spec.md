# ShadowGBA PSP Ad-Hoc Link Cable Specification

## Problem Statement

Jogadores do ShadowGBA no PSP atualmente não conseguem conectar dois emuladores para recursos de **Link Cable** do GBA (como trocas e batalhas 2P em *Pokémon* ou corridas em *Mario Kart*). Em `source/src/memory.c:1190-1250`, o registrador `REG_SIOCNT` apenas faz stub de `MULTIPLAYER` e dispara `IRQ_SERIAL` local em `NORMAL8`/`NORMAL32`. Além disso, ao testar rede Ad-Hoc diretamente em hardware real de PSP (ou em duas instâncias do PPSSPP), falhas de inicialização de módulos de rede, memória heap insuficiente, perda de pacotes e dessincronização de `SIO` ficam invisíveis sem um subsistema dedicado de **logs e debug persistentes**.

## Goals

- [ ] Implementar suporte a **Link Cable 2 jogadores (1P/2P)** via **PSP Wi-Fi Ad-Hoc** (`sceNetAdhoc`, `sceNetAdhocctl`, `sceNetAdhocMatching`, `sceUtilityLoadNetModule`) focado em troca e batalha (ex.: *Pokémon*, *Mario Kart*).
- [ ] Disponibilizar dois modos explícitos no menu: **Host (criar sala)** e **Join (procurar/entrar)** com nome/código curto da sala.
- [ ] Emular o protocolo serial **GBA SIO Multiplayer 16-bit** (`MULTIPLAYER`, `SIOMULTI0..3`, `SIOMLT_SEND`, `SIOCNT`, `RCNT`, `IRQ_SERIAL`) sobre transporte desacoplado e testável em host (`gcc -Wall -Wextra -Werror`).
- [ ] Incluir **sistema completo de Logs e Debug desde o primeiro passo** (`adhoc_debug.log` com rotação/limite de tamanho, timestamps RTC, códigos `sce*` em hexadecimal, transições de estado, contadores TX/RX/drop/timeout e overlay opcional em tela) para diagnóstico real no PSP e no PPSSPP.
- [ ] Permitir validação local ponta a ponta com **2 instâncias do PPSSPP + servidor Ad-Hoc local** (sem depender de hardware físico para testar o protocolo).

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Multiplayer 3P / 4P | Escopo inicial aprovado pelo usuário foca em 2 jogadores (1P/2P) para garantir estabilidade de latência. |
| GBA Wireless Adapter (RFU) | Protocolo distinto do Link Cable serial (`SIO`); pode virar spec futura separada. |
| Internet / matchmaking em nuvem / rollback netcode | Ad-Hoc opera exclusivamente em LAN local (PSP↔PSP ou PPSSPP↔PPSSPP + servidor Ad-Hoc local). |
| Modo UART e JOYBUS (GameCube) | Não são usados em trocas/batalhas GBA padrão. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Escopo de jogadores | 2 jogadores (`player_id = 0` Host/Master, `player_id = 1` Client/Slave). | Aprovado pelo usuário; simplifica máquina de estados e cabeçalhos de pacote. | y |
| Modo de conexão na UI | Menu **Link Cable** com `Host Room`, `Join Room`, `Disconnect`, `Room Code` e `Debug Log / Overlay`. | Aprovado pelo usuário; funciona tanto no PSP real quanto em duas instâncias do PPSSPP. | y |
| Validação sem hardware físico | Suportar teste local com **2 instâncias do PPSSPP + `AdhocServer`** (ou loopback em host C). | Aprovado pelo usuário; garante feedback reproduzível antes de rodar no PSP. | y |
| Formato de log persistente | `<main_path>adhoc_debug.log` (rotação para `adhoc_debug.old` ao atingir `256 KB`), gravado com flush controlado (`ERROR`/`WARN`/`STATE` imediatos; `TRACE` em buffer circular). | Evita encher o Memory Stick e mantém diagnóstico completo mesmo em travamentos ou quedas de Wi-Fi. | y |
| Níveis de log | `OFF`, `INFO` (padrão quando Link ativo: estado, sala, erros `sce*`, resumo periódico), `VERBOSE` (dumps de frames `SIOCNT`/`SIOMLT_SEND`/RX/TX). | Permite coletar falhas em uso normal sem derrubar FPS e detalhar pacotes quando necessário. | y |
| Biblioteca de rede PSP | `pspnet_adhoc`, `pspnet_adhocctl`, `pspnet_adhocmatching` e `psputility` (já confirmadas em `pspdev/pspdev:latest`). | Bibliotecas nativas do PSPSDK disponíveis no container Docker atual. | y |
| Reserva de Heap / VRAM no PSP | Validar `sceUtilityLoadNetModule` com log explícito de retorno; prever ajuste de `PSP_HEAP_SIZE_KB(-800)` em `source/src/main.c:32` se houver `0x8002013A` / falta de memória em PSP real. | Módulos Ad-Hoc no FW 3.71+ consomem heap extra; registrar o erro exato evita falhas silenciosas. | y |
| Pacote de protocolo | Frame fixo versionado (`magic = "SGBA"`, `version = 1`, `type`, `seq`, `player_id`, `sio_mode`, `siocnt`, `payload_u16[2]`, `crc16`). | Cabe em pacote UDP/Ad-Hoc único, detecta corrupção, perda e pacotes duplicados/fora de ordem. | y |
| Comportamento offline | Quando `link_state == LINK_IDLE`, `sio_control()` preserva o comportamento atual de `source/src/memory.c:1216-1250`. | Zero regressão para jogos single-player. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Large/Complex)

- **Input validation & bounds:** `room_code` sanitizado (alfanumérico ASCII, máx. 8 chars, mapeado para `product.product` / `groupName` compatível com `sceNetAdhocctlCreate`). Pacotes recebidos validam `size == sizeof(LinkPacket)`, `magic`, `version`, `crc16` e `player_id <= 1` antes de alterar `SIOMULTI*`.
- **Failure / partial-failure states:** Cada chamada `sceUtilityLoadNetModule`, `sceNetInit`, `sceNetAdhocInit`, `sceNetAdhocctlInit`, `sceNetAdhocctlCreate/Join`, `sceNetAdhocPdpCreate/Send/Recv` captura o `int ret` exato e registra no `adhoc_debug.log` em hexadecimal (`0x%08X`) com nome da etapa. Timeout de peer (ex.: `3000 ms` sem heartbeat/frame) faz transição limpa para `LINK_DISCONNECTED`, restaura `SIOCNT` em modo seguro e exibe aviso sem congelar o emulador.
- **State-transition integrity:** Máquina de estados explícita `IDLE → INIT → HOSTING | SCANNING → JOINING → CONNECTED → DISCONNECTING → IDLE` (ou `ERROR → IDLE`). Desconectar ou trocar de ROM sempre encerra socket PDP, sai do grupo Ad-Hoc e libera módulos (`sceNetAdhocctlDisconnect` / `Term`), evitando estado preso ou vazamento de sockets.
- **Concurrency / ordering:** Operações de rede bloqueantes (init, scan, join) rodam apenas no menu ou via polling não-bloqueante (`ADHOC_F_NONBLOCK`) em gameplay (`update_gba()`), nunca travando o thread principal do emulador indefinidamente. Sequenciamento por `seq` (`u16`) descarta duplicatas/pacotes antigos.
- **Observability (Logs & Debug):** Requisito P1 obrigatório: log em arquivo com rotação (`adhoc_debug.log`, máx. `256 KB`), carimbo de tempo RTC (`YYYY-MM-DD HH:MM:SS.mmm`), nível (`ERR`, `WRN`, `INF`, `TRC`), estado atual, contadores TX/RX/drop/CRC/timeout, últimos 4 erros `sce*`, opção de exportar/limpar log e overlay compacto opcional em tela.
- **Data lifecycle:** Log antigo rotacionado para `adhoc_debug.old` (máx. `512 KB` totais no Memory Stick); `adhoc_debug.log` nunca contém dados pessoais além do MAC Ad-Hoc mascarado/exibido apenas para diagnóstico local.
- **External-dependency failure:** Chave Wi-Fi desligada no PSP (`WLAN switch OFF`), falha ao carregar módulos de rede, ou servidor Ad-Hoc ausente no PPSSPP são detectados, logados com código `sce*` e reportados claramente na UI com retorno seguro ao modo offline.
- **Remaining dimensions** (`auth boundaries`, `payments`, `rate limits`): N/A because ShadowGBA Ad-Hoc operates strictly over local peer-to-peer Wi-Fi / local PPSSPP Ad-Hoc server with no accounts or internet backend.

---

## User Stories

### P1: Sistema de Logs e Debug Ad-Hoc (`adhoc_log`) ⭐ MVP

**User Story**: As a PSP developer and tester, I want detailed timestamped Ad-Hoc logs written to a file and an optional on-screen debug overlay so that when testing on real PSP hardware or PPSSPP I can immediately diagnose network, memory, or sync failures.

**Why P1**: Sem observabilidade persistente, qualquer falha de `sceNetAdhoc*` ou dessincronização `SIO` no PSP real fica impossível de investigar.

**Acceptance Criteria**:

1. WHEN any Link Cable event occurs (module load, init, state transition, room host/join, peer connect/disconnect, packet error, timeout, or teardown) THEN `adhoc_log_write()` SHALL append a formatted line containing RTC timestamp, severity (`ERR`/`WRN`/`INF`/`TRC`), link state, component tag, and message to `adhoc_debug.log`. <!-- event-driven -->
2. IF a PSP `sce*` networking or utility API returns a negative status code THEN the system SHALL log the exact API name and 32-bit hexadecimal error code (`0x%08X`) and record it in the `last_error` ring buffer. <!-- unwanted-behavior -->
3. WHEN `adhoc_debug.log` reaches or exceeds `262144` bytes (`256 KB`) THEN the logger SHALL rotate it to `adhoc_debug.old` (overwriting the previous backup) and continue logging cleanly without exceeding `512 KB` total disk usage. <!-- event-driven -->
4. WHILE `Link Debug Overlay` is enabled in the Link Cable menu THEN the emulator SHALL render a compact non-overlapping debug strip showing current state, role (`HOST`/`JOIN`), RTT estimate (ms), `TX/RX/ERR` counters, and last `sce*` error code. <!-- state-driven -->
5. The Link Cable menu SHALL expose `Log Level` (`OFF` / `INFO` / `VERBOSE`) and `Clear Debug Log` so testers can capture verbose packet traces on demand or reset the log before a test run. <!-- ubiquitous -->
6. WHEN `Log Level` is `VERBOSE` THEN the logger SHALL record `SIOCNT`, `RCNT`, `SIOMLT_SEND`, `SIOMULTI0..3`, `seq`, and `crc16` for SIO exchange events via a bounded ring buffer without blocking each frame unnecessarily. <!-- event-driven -->

**Independent Test**: Teste unitário C em host validando formatação, níveis (`OFF`/`INFO`/`VERBOSE`), buffer circular de últimos erros e rotação em `256 KB` (arquivo + backup `.old`).

---

### P1: Gerenciamento de Sessão Ad-Hoc (Host / Join / Teardown) ⭐ MVP

**User Story**: As a PSP player, I want to open the Link Cable menu, choose Host (create room) or Join (find and join a room by code), and disconnect cleanly so that two PSPs or two PPSSPP instances can pair reliably.

**Why P1**: Entrega o fluxo de conexão selecionado pelo usuário com ciclo de vida seguro.

**Acceptance Criteria**:

1. The In-Game Menu and/or Settings SHALL provide a `Link Cable` submenu exposing `Host Room`, `Join Room`, `Disconnect`, `Room Code` (default `"SHADOW01"`), `Log Level`, `Debug Overlay`, and `Clear Debug Log`. <!-- ubiquitous -->
2. WHEN the user selects `Host Room` THEN the system SHALL transition `IDLE → INIT → HOSTING`, initialize PSP net modules (`sceUtilityLoadNetModule`, `sceNetInit`, `sceNetAdhocInit`, `sceNetAdhocctlInit`, `sceNetAdhocPdpCreate`), create the Ad-Hoc group for `room_code`, wait non-blockingly for 1 peer, and log every API return code. <!-- event-driven -->
3. WHEN the user selects `Join Room` THEN the system SHALL transition `IDLE → INIT → SCANNING → JOINING`, scan/join the matching Ad-Hoc group for `room_code`, complete the `SGBA` handshake with the Host (`player_id = 0` Host, `player_id = 1` Client), and enter `CONNECTED`. <!-- event-driven -->
4. IF WLAN is disabled, a net module fails to load (including insufficient heap), or no peer responds within `15000 ms` during pairing THEN the system SHALL log the exact failure code, display an error message on screen, tear down partial resources, and return to `IDLE`. <!-- unwanted-behavior -->
5. WHEN the user selects `Disconnect`, loads another ROM, or exits the emulator THEN the system SHALL send a `DISCONNECT` packet (best-effort), close the PDP socket, leave the Ad-Hoc group, flush `adhoc_debug.log`, and transition to `IDLE`. <!-- event-driven -->

**Independent Test**: Teste unitário C com `AdhocTransport` fake cobrindo Host/Join handshake, timeout, falha de init parcial e teardown; validação local em 2 instâncias do PPSSPP com `AdhocServer`.

---

### P1: Emulação GBA SIO Multiplayer 16-bit (`MULTIPLAYER`) ⭐ MVP

**User Story**: As a PSP player, I want two linked ShadowGBA instances to exchange 16-bit multiplayer SIO words (`SIOMULTI0..3`, `SIOMLT_SEND`, `SIOCNT`, `IRQ_SERIAL`) so that 2-player trades and battles work.

**Why P1**: Núcleo funcional do Link Cable para jogos como *Pokémon* e *Mario Kart*.

**Acceptance Criteria**:

1. WHILE `link_state == LINK_IDLE` THEN `sio_control()` and `write_io_register16()`/`32()` in `source/src/memory.c` SHALL preserve the exact offline behavior currently implemented. <!-- state-driven -->
2. WHEN the ROM writes `REG_SIOCNT` (`0x128`), `REG_SIOMLT_SEND` (`0x12A`), `REG_RCNT` (`0x134`), or `SIOMULTI0..3` (`0x120..0x127`) while `link_state == LINK_CONNECTED` THEN `memory.c` SHALL route the event to `adhoc_link_on_sio_write()`. <!-- event-driven -->
3. WHEN the Master/Host (`player_id = 0`) initiates a `MULTIPLAYER` transfer (`SIOCNT` start bit `0x0080` set) THEN the protocol SHALL exchange a versioned `LinkPacket` (`magic = "SGBA"`, `version = 1`, `seq`, `crc16`, `SIOMLT_SEND`) with the Client (`player_id = 1`), populate `SIOMULTI0` (Host), `SIOMULTI1` (Client), `SIOMULTI2..3 = 0xFFFF`, clear start bit `0x0080`, set `SI_MULTI` ID bits (`0` for Host, `1` for Client), and raise `IRQ_SERIAL` when `IRQ` enable bit (`0x4000`) is set. <!-- event-driven -->
4. IF a received packet fails `magic`, `version`, `size`, or `crc16` validation, or carries a stale `seq` THEN the protocol SHALL drop it silently in gameplay, increment the `rx_drop`/`rx_crc_err` counter, and log the event (`WRN` or `TRC`). <!-- unwanted-behavior -->
5. IF no valid reply/heartbeat arrives within `3000 ms` while `CONNECTED` THEN the link state machine SHALL log a timeout (`ERR`), increment `timeout_count`, disconnect cleanly, and restore offline `SIOCNT` behavior so the game never deadlocks forever. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C com dois contextos `AdhocLinkState` (Host e Client) trocando palavras 16-bit sobre `AdhocTransport` em memória, validando `SIOMULTI0/1`, bit ID (`0`/`1`), `IRQ_SERIAL`, corrupção de CRC, pacote duplicado e timeout.

---

### P2: Suporte `NORMAL32` / Handshake Básico + Heartbeat de Latência

**User Story**: As a PSP player, I want keep-alive RTT pings and basic `NORMAL32` exchange hooks so that menus/lobbies that probe serial lines stay synchronized and debug overlay shows live latency.

**Why P2**: Melhora estabilidade em lobbies e dá telemetria real de RTT no `Debug Overlay`.

**Acceptance Criteria**:

1. WHILE `link_state == LINK_CONNECTED` and no SIO transfer occurred for `500 ms` THEN the Host SHALL send a `PING` packet and measure RTT in milliseconds on `PONG` receipt, updating the debug overlay and periodic `INFO` log summary. <!-- state-driven -->
2. WHEN a game uses `NORMAL32` (`0x120` 32-bit word transfer) while `LINK_CONNECTED` THEN the transport SHALL support 32-bit payload exchange via the same framed `LinkPacket` header (`type = PKT_SIO32`). <!-- event-driven -->

**Independent Test**: Teste unitário C simulando `PING`/`PONG` com latência controlada e troca `NORMAL32` de `0x12345678` ↔ `0xCAFEBABE`.

---

### P2: Validação Local em 2 Instâncias do PPSSPP (`AdhocServer`)

**User Story**: As a developer, I want a documented, reproducible local test script/guide using 2 PPSSPP instances + local Ad-Hoc server so that I can verify pairing, packet exchange, and `adhoc_debug.log` before copying `EBOOT.PBP` to a physical PSP.

**Why P2**: Permite validar ponta a ponta no PC e acelerar depuração de jogos reais.

**Acceptance Criteria**:

1. The repository SHALL include a concise validation guide/checklist (`.specs/features/adhoc-link/ppsspp-test.md` or section in `validation.md`) documenting exact PPSSPP Ad-Hoc networking settings (`Enable networking/WLAN`, `AdhocServer` IP `127.0.0.1`, distinct `MAC` addresses, `Enable built-in PRO Ad hoc server`). <!-- ubiquitous -->
2. Running two instances of PPSSPP with ShadowGBA `EBOOT.PBP` configured as `Host Room` and `Join Room` with the same `Room Code` SHALL produce matching `CONNECTED` entries and TX/RX counters in each instance's `adhoc_debug.log`. <!-- event-driven -->

**Independent Test**: Executar duas instâncias do PPSSPP 2.0.2 em `127.0.0.1`, iniciar Host e Join com `SHADOW01` e conferir os dois `adhoc_debug.log`.

---

## Edge Cases

- IF `sceNetAdhocPdpRecv` returns `0` / would-block (`0x80410709` or `0x80410002`) during non-blocking polling THEN it SHALL NOT be logged as an error (counted as idle poll only).
- IF a peer disconnects abruptly (closes PPSSPP or flips WLAN off) THEN the surviving peer SHALL recover cleanly after `3000 ms` timeout without crashing or corrupting save files.
- IF `adhoc_debug.log` cannot be opened (e.g., Memory Stick full or read-only) THEN the logger SHALL disable file writes silently for the session, keep in-memory ring counters working, and never crash the emulator.
- WHEN `save_state()` / `load_state()` is used while `LINK_CONNECTED` THEN the link layer SHALL log a `WRN` and avoid restoring stale socket handles into the live transport state.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| LNK-01 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-02 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-03 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-04 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-05 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-06 | P1: Logs e Debug (`adhoc_log`) | Design | Pending |
| LNK-07 | P1: Sessão Ad-Hoc (Host/Join) | Design | Pending |
| LNK-08 | P1: Sessão Ad-Hoc (Host/Join) | Design | Pending |
| LNK-09 | P1: Sessão Ad-Hoc (Host/Join) | Design | Pending |
| LNK-10 | P1: Sessão Ad-Hoc (Host/Join) | Design | Pending |
| LNK-11 | P1: Sessão Ad-Hoc (Host/Join) | Design | Pending |
| LNK-12 | P1: Emulação GBA SIO Multiplayer | Design | Pending |
| LNK-13 | P1: Emulação GBA SIO Multiplayer | Design | Pending |
| LNK-14 | P1: Emulação GBA SIO Multiplayer | Design | Pending |
| LNK-15 | P1: Emulação GBA SIO Multiplayer | Design | Pending |
| LNK-16 | P1: Emulação GBA SIO Multiplayer | Design | Pending |
| LNK-17 | P2: `NORMAL32` + Heartbeat RTT | - | Pending |
| LNK-18 | P2: `NORMAL32` + Heartbeat RTT | - | Pending |
| LNK-19 | P2: Validação 2× PPSSPP | - | Pending |
| LNK-20 | P2: Validação 2× PPSSPP | - | Pending |

**Coverage:** 20 total, 0 mapped to tasks, 20 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Logger & Ring Buffer (`source/src/adhoc_log.{h,c}`) | LNK-01, LNK-02, LNK-03, LNK-05, LNK-06 |
| Debug Overlay (`draw_link_debug_overlay` em `source/src/gui.c` / `main.c`) | LNK-04 |
| Link Cable Submenu (`source/src/gui.c`) | LNK-05, LNK-07, LNK-08, LNK-09, LNK-10, LNK-11 |
| Ad-Hoc Session & Protocol Core (`source/src/adhoc_link.{h,c}`) | LNK-08, LNK-09, LNK-10, LNK-11, LNK-14, LNK-15, LNK-16, LNK-17, LNK-18 |
| PSP Ad-Hoc Transport (`source/src/adhoc_psp.c`) | LNK-02, LNK-08, LNK-09, LNK-10, LNK-11 |
| GBA SIO Register Hooks (`source/src/memory.{h,c}`) | LNK-12, LNK-13, LNK-14, LNK-18 |
| PPSSPP Dual-Instance Validation Guide (`ppsspp-test.md`) | LNK-19, LNK-20 |

---

## Success Criteria

- [ ] Testes unitários C em host (`gcc -Wall -Wextra -Werror`) cobrem `adhoc_log` (níveis, ring buffer, rotação 256 KB), `LinkPacket` (CRC16, rejeição de pacote inválido), máquina de estados (Host/Join/timeout/teardown) e troca SIO 2P (`SIOMULTI0/1`, `IRQ_SERIAL`, `NORMAL32`).
- [ ] `scripts/build-psp.ps1` linka `libpspnet_adhoc`, `libpspnet_adhocctl`, `libpspnet_adhocmatching` e `libpsputility` e gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Jogos single-player (`LINK_IDLE`) têm comportamento idêntico ao atual e zero overhead perceptível.
- [ ] `adhoc_debug.log` registra todos os códigos `sce*` em hex, transições de estado, TX/RX/ERR e rotações ao testar no PPSSPP (2 instâncias) ou no PSP real.
