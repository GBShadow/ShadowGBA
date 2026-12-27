# ShadowGBA PSP Ad-Hoc Link Cable Design

**Spec**: `.specs/features/adhoc-link/spec.md`
**Status**: Draft

## Overview

A arquitetura separa completamente **observabilidade**, **protocolo GBA SIO**, **transporte de rede PSP** e **UI/menu**, permitindo testar 90% da lógica em C puro no host (`gcc -Wall -Wextra -Werror`) antes de rodar em duas instâncias do PPSSPP ou no PSP físico.

```mermaid
flowchart LR
  MEM["memory.c (SIO regs)"] --> LINK["adhoc_link.c (FSM + SIO 16b/32b + CRC16)"]
  GUI["gui.c (Link Menu + Overlay)"] --> LINK
  MAIN["main.c (update_gba poll)"] --> LINK
  LINK --> LOG["adhoc_log.c (Ring + adhoc_debug.log)"]
  LINK --> TR["AdhocTransport vtable"]
  TR --> PSP["adhoc_psp.c (sceNetAdhoc*)"]
  TR --> TEST["Host loopback fake (unit tests)"]
```

## Module Breakdown

1. **`source/src/adhoc_log.h` / `adhoc_log.c` (sem dependência de rede)**
   - API:
     - `adhoc_log_init(const char *base_path, AdhocLogLevel level)`
     - `adhoc_log_set_level(AdhocLogLevel level)`
     - `adhoc_log_write(AdhocLogLevel level, const char *tag, const char *state, const char *fmt, ...)`
     - `adhoc_log_sce_error(const char *api_name, const char *state, int ret_code)`
     - `adhoc_log_record_packet(const char *dir, u16 seq, u8 type, u16 siocnt, u16 payload0, u16 crc)`
     - `adhoc_log_clear(void)`
     - `adhoc_log_get_snapshot(AdhocLogSnapshot *out)` (alimenta o `Debug Overlay`)
   - Rotação: se `file_size >= 262144` (256 KB), fecha, renomeia `adhoc_debug.log` → `adhoc_debug.old` (remove `.old` anterior) e reabre novo arquivo.
   - Ring buffer em RAM para os últimos **8 erros `sce*`** e últimos **32 eventos `TRACE`**, garantindo diagnóstico mesmo se o Memory Stick falhar ou estiver cheio.
   - Fonte de tempo: `AdhocLogClockFn` injetável (no PSP usa `sceRtcGetCurrentClockLocalTime`; em host usa relógio determinístico de teste).

2. **`source/src/adhoc_link.h` / `adhoc_link.c` (C puro + `AdhocTransport`)**
   - **Máquina de estados:**
     `LINK_IDLE`, `LINK_INIT`, `LINK_HOSTING`, `LINK_SCANNING`, `LINK_JOINING`, `LINK_CONNECTED`, `LINK_DISCONNECTING`, `LINK_ERROR`
   - **Pacote versionado (18 bytes packed, little-endian):**
     ```c
     typedef struct {
       char magic[4];      /* "SGBA" */
       u8   version;       /* 1 */
       u8   type;          /* HELLO, HELLO_ACK, SIO_MULTI, SIO_32, PING, PONG, DISCONNECT */
       u8   player_id;     /* 0 = Host, 1 = Client */
       u8   flags;         /* reserved */
       u16  seq;
       u16  siocnt;
       u16  payload[2];    /* MULTI: payload[0]=SIOMLT_SEND; 32b: lo/hi */
       u16  crc16;         /* CRC-16/CCITT sobre os 16 bytes anteriores */
     } LinkPacket;
     ```
   - **Interface `AdhocTransport`:**
     - `init(const char *room_code, int is_host)`
     - `poll_peer(void)` (detecta peer na sala / conclui join)
     - `send(const void *buf, u32 len)`
     - `recv(void *buf, u32 max_len)` (não-bloqueante; `0` = sem dados)
     - `get_mac_str(char *out, u32 max_len)`
     - `shutdown(void)`
   - **Timeouts:**
     - Pairing (`HOSTING`/`SCANNING`/`JOINING`): `15000 ms` → log `ERR`, cleanup, `LINK_IDLE`.
     - Connected idle (`PING` / `PONG`): ping a cada `500 ms` sem tráfego; disconnect após `3000 ms` sem resposta válida.

3. **`source/src/adhoc_psp.c` (backend real PSP / PPSSPP)**
   - Headers: `<psputility_netmodules.h>`, `<pspnet.h>`, `<pspnet_adhoc.h>`, `<pspnet_adhocctl.h>`, `<pspnet_adhocmatching.h>`.
   - Sequência de init com log detalhado de cada `ret` em hex:
     1. `sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON)`
     2. `sceUtilityLoadNetModule(PSP_NET_MODULE_ADHOC)`
     3. `sceNetInit(128*1024, 42, 4*1024, 42, 4*1024)`
     4. `sceNetAdhocInit()`
     5. `sceNetAdhocctlInit(0x2000, 0x20, &product)` (produto `"ULUS00000"` ou derivado seguro de `room_code`)
     6. `sceNetAdhocctlCreate(group_name)` (Host) ou `sceNetAdhocctlJoin(bss_info)` (Client)
     7. `sceNetAdhocPdpCreate(my_mac, 0x309, 0x400, 0)` (porta fixa `0x309`, não-bloqueante via `ADHOC_F_NONBLOCK`).
   - Nota de heap (`source/src/main.c:32`): atualmente `PSP_HEAP_SIZE_KB(-800)`. O primeiro teste em PSP real deve inspecionar `adhoc_debug.log` para confirmar se `sceNetInit` / `sceUtilityLoadNetModule` passam ou se é necessário ajustar a reserva para `-1536` / `-2048`.

4. **Integração em `source/src/memory.h` / `memory.c` / `main.c` / `gui.c`**
   - `memory.h`: declarar `REG_SIOMULTI0 = 0x120/2 .. REG_SIOMULTI3 = 0x126/2`, `REG_SIOMLT_SEND = 0x12A/2`.
   - `memory.c`: em `sio_control()` (`0x128`), `write_io_register16()` (`0x12A`, `0x134`) e `write_io_register32()` (`0x120`), encaminhar para `adhoc_link_on_sio_write()` **somente** quando `adhoc_link_is_connected()`. Caso contrário, caminho offline idêntico ao atual.
   - `main.c`: chamar `adhoc_link_poll()` uma vez por frame em `update_gba()` e `adhoc_link_shutdown()` ao sair/trocar ROM; renderizar `draw_link_debug_overlay()` quando ativo.
   - `gui.c`: submenu `Link Cable` (`Host Room`, `Join Room`, `Disconnect`, `Room Code`, `Log Level: Off/Info/Verbose`, `Debug Overlay: Off/On`, `Clear Debug Log`).
   - `source/Makefile`: adicionar `adhoc_log.o adhoc_link.o adhoc_psp.o` e `-lpspnet_adhoc -lpspnet_adhocctl -lpspnet_adhocmatching -lpsputility`.

## Verification Strategy

- **Host C Unit Tests (`gcc -Wall -Wextra -Werror`):**
  1. `test_adhoc_log.c` — níveis, formatação RTC, ring buffer de 8 erros `sce*`, rotação `256 KB → .old`, tolerância a caminho read-only.
  2. `test_adhoc_link.c` — CRC16, rejeição de pacote inválido/duplicado, handshake Host/Client sobre `AdhocTransport` fake em memória, troca `MULTIPLAYER` (`SIOMULTI0/1`, `SIOCNT` ID bit, `IRQ_SERIAL`), troca `NORMAL32`, `PING`/`PONG` RTT e timeouts (`3s`/`15s`).
- **Docker PSP Build:** `scripts/build-psp.ps1` confirmando link das bibliotecas `pspnet_adhoc*` e `psputility`.
- **Dual PPSSPP Test:** checklist documentado em `.specs/features/adhoc-link/ppsspp-test.md` usando 2 instâncias do PPSSPP 2.0.2 + built-in PRO Ad-Hoc server (`127.0.0.1`) e inspeção dos dois `adhoc_debug.log`.
