# ShadowGBA PSP Ad-Hoc Link Cable — Validation Report

**Spec**: `.specs/features/adhoc-link/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| LNK-01 | `source/src/adhoc_log.c:190-237` formata timestamp RTC, severidade (`ERR`/`WRN`/`INF`/`TRC`), estado, tag e mensagem em `adhoc_debug.log`. | PASS |
| LNK-02 | `source/src/adhoc_log.c:239-254` grava API + código `sce*` hexadecimal (`0x%08X`) e preenche `g_err_ring[8]`; usado em `source/src/adhoc_psp.c`. | PASS |
| LNK-03 | `source/src/adhoc_log.c:114-129` rotaciona `adhoc_debug.log` → `adhoc_debug.old` em `262144` bytes (`512 KB` total). | PASS |
| LNK-04 | `source/src/gui.c:311-334` renderiza overlay compacto (`LNK:state H/J RTT TX RX E SCE`) chamado em `source/src/main.c:583`. | PASS |
| LNK-05 | `source/src/gui.c:2059-2072` expõe `Log level` (`Off`/`Info`/`Verbose`), `Debug overlay` e `Clear debug log` no submenu `Link Cable`. | PASS |
| LNK-06 | `source/src/adhoc_log.c:256-277` registra `SIOCNT`/`payload0`/`seq`/`crc16` no ring de `32` frames e no arquivo quando `VERBOSE`. | PASS |
| LNK-07 | `source/src/gui.c:2059-2072` expõe `Host Room`, `Join Room`, `Disconnect`, `Room` (`SHADOW01..04`). | PASS |
| LNK-08 | `source/src/adhoc_link.c:216-260` + `source/src/adhoc_psp.c` implementam Host (`IDLE→INIT→HOST→CONN`) com `sceUtilityLoadNetModule`, `sceNetInit`, `sceNetAdhoc*`. | PASS |
| LNK-09 | `source/src/adhoc_link.c:262-310` + `source/src/adhoc_psp.c` implementam Join (`SCAN→JOIN→CONN`) com handshake `PKT_HELLO`/`PKT_HELLO_ACK`. | PASS |
| LNK-10 | `source/src/adhoc_psp.c` detecta `sceWlanGetSwitchState() == 0` (`0x80410101`), falha de módulo/heap e faz unwind parcial seguro; timeout de `15000 ms` em `source/src/adhoc_link.c:383-390`. | PASS |
| LNK-11 | `source/src/adhoc_link.c:270-285` envia `PKT_DISCONNECT` e chama `shutdown()`; acionado no menu, `reset_gba()` e `quit()`. | PASS |
| LNK-12 | `source/src/memory.c:1246` mantém caminho offline exato quando `!adhoc_link_is_connected()`. | PASS |
| LNK-13 | `source/src/memory.c:1246,1880,1887,1999` roteiam `0x120`, `0x128`, `0x12A`, `0x134` para `adhoc_link_on_sio_write()`. | PASS |
| LNK-14 | `source/src/adhoc_link.c:177-195,339-352` trocam `LinkPacket` 18B `SGBA`, preenchem `SIOMULTI0..3`, limpam bit `0x80`, ajustam ID `0`/`1` e disparam `IRQ_SERIAL`. | PASS |
| LNK-15 | `source/src/adhoc_link.c:109-143,328-337,420-430` validam `magic`, `version`, `size`, `crc16` e descartam `seq` duplicado incrementando `rx_drop`/`rx_crc_err`. | PASS |
| LNK-16 | `source/src/adhoc_link.c:438-449` dispara timeout de `3000 ms` e retorna com segurança para `LINK_IDLE`. | PASS |
| LNK-17 | `source/src/adhoc_link.c:314-326,451-458` implementam `PING`/`PONG` a cada `500 ms` medindo `rtt_ms`. | PASS |
| LNK-18 | `source/src/adhoc_link.c:354-365,499-507` + `source/src/memory.c:1999` implementam troca `NORMAL32` (`PKT_SIO_32`). | PASS |
| LNK-19 | `.specs/features/adhoc-link/ppsspp-test.md` documenta configuração exata 2× PPSSPP (`127.0.0.1`, MACs distintos, servidor embutido) e diagnóstico `sce*`. | PASS |
| LNK-20 | Checklist em `.specs/features/adhoc-link/ppsspp-test.md` define validação de `CONN` + TX/RX nos dois `adhoc_debug.log`. | PASS |

## Verification Runs

1. **Host C Unit Tests (`gcc -Wall -Wextra -Werror`)**:
   - `test_adhoc_log.c` (contra `source/src/adhoc_log.c` real): `ALL 3 ADHOC_LOG TEST GROUPS PASSED`.
   - `test_adhoc_link.c` (contra `source/src/adhoc_log.c` + `source/src/adhoc_link.c` reais): `ALL 9 ADHOC_LINK TEST GROUPS PASSED`.
2. **Docker PSP Cross-Build (`scripts/build-psp.ps1`)**:
   - `adhoc_log.c`, `adhoc_link.c`, `adhoc_psp.c` compilaram com **zero warnings** no `psp-gcc 15.2.0`.
   - Link com `-lpspwlan -lpspnet_adhoc -lpspnet_adhocctl -lpspnet_adhocmatching -lpsputility` em `source/Makefile:59`.
   - `PSP_BUILD_EXIT=0` → `source/EBOOT.PBP` gerado (`TempGBA.prx`: 5,583,952 bytes).

## Dual-PPSSPP 2.0.2 Live Test (PRO Built-in Ad-Hoc Server `127.0.0.1`)

Executado em 2 instâncias isoladas do `PPSSPP v2.0.2` (`ShadowHost` MAC `02:53:47:42:41:01` + `ShadowJoin` MAC `00:02:02:02:02:02`) usando exatamente `source/src/adhoc_log.c`, `source/src/adhoc_link.c` e `source/src/adhoc_psp.c`:

- **4 bugs reais descobertos e corrigidos durante o teste:**
  1. `sceNetGetLocalEtherAddr` retornava `0x80410180` no PPSSPP 2.0.2 → corrigido em `adhoc_psp.c` usando `sceWlanGetEtherAddr()` primeiro (com fallback).
  2. `sceNetAdhocctlJoin` retornava `0x80410B10` (`BUSY`) logo após `Scan` → corrigido respeitando `ADHOC_CTL_SCANNING`, limitando `Scan` a ~1×/s e tentando novamente em `0x80410B10`.
  3. `PKT_HELLO` era enviado apenas uma vez em `JOIN` → corrigido em `adhoc_link.c` com retry a cada `300 ms` em `LINK_JOINING`.
  4. `sceNetAdhocPdpRecv()` retorna `0` em **sucesso** (gravando bytes em `*dataLength`), e a condição `|| ret == 0` descartava todos os pacotes recebidos → corrigido em `adhoc_psp.c`.
- **Evidência final (`adhoc_debug.log` nas duas instâncias):**
  - Host: `peer found MAC=00:02:02:02:02:02 nick=ShadowJoin` → `HOST -> CONN (peer_hello)` → `MULTI OK m0=0xAAAA m1=0x0000 siocnt=0x600C` (ID=0, IRQ=1) → `PROBE PASS tx=3 rx=3 rtt=17ms`.
  - Join: `found room=SHADOW01 ch=11` → `peer found MAC=02:53:47:42:41:01 nick=ShadowHost` → `JOIN -> CONN (hello_ack)` → `MULTI OK m0=0xAAAA m1=0x0000 siocnt=0x001C` (ID=1) → `PING`/`PONG` → `peer requested disconnect` → `IDLE`.

## Pending Physical PSP Hardware Verification

O teste em **hardware real PSP ↔ PSP** (principalmente `PSP_HEAP_SIZE_KB(-800)` em `source/src/main.c:32` e jogos reais como *Pokémon* / *Mario Kart*) permanece aberto em `DEB-TEC-001`.
