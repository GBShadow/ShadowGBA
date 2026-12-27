# ShadowGBA Ad-Hoc Link Cable — Guia de Teste (2× PPSSPP e PSP Real)

## 1. Teste Local em 2 Instâncias do PPSSPP (`2.0.2+`)

1. Copie `source/EBOOT.PBP` (e `gba_bios.bin`, `dir.ini`, ROMs) para **duas pastas isoladas** (ex.: `ppsspp-host/` e `ppsspp-join/`) para que cada instância mantenha seu próprio `adhoc_debug.log` e configuração.
2. Em **ambas** as instâncias, abra `Settings → Networking`:
   - Marque **Enable networking/WLAN**.
   - Defina **PRO ad hoc server IP address** = `127.0.0.1`.
   - Defina **Enable built-in PRO ad hoc server**:
     - Instância 1 (**Host**): **ON**
     - Instância 2 (**Join**): **OFF**
   - Gere **endereços MAC diferentes** em cada instância (**Change MAC address**).
3. Abra o `ShadowGBA` (`EBOOT.PBP`) nas duas instâncias e carregue a mesma ROM (ex.: *Pokémon* ou *Mario Kart*).
4. Em ambas, abra o menu do emulador → **`Link Cable (Ad-Hoc)`**:
   - Deixe `Room: SHADOW01`.
   - Deixe `Log level: Info` (ou `Verbose` para dumps completos de pacotes `SIOCNT`/`SIOMLT_SEND`/`crc16`).
   - Ligue `Debug overlay: On` para ver em tempo real `LNK:CONN H/J RTT:.. TX:.. RX:.. E:.. SCE:........`.
5. Na Instância 1, selecione **`Host Room`**. Na Instância 2, selecione **`Join Room`**.
6. Volte ao jogo (`Return to game`) nas duas instâncias e verifique no overlay (e nos arquivos `adhoc_debug.log`):
   - Transições `IDLE -> INIT -> HOST/SCAN -> CONN`.
   - `TX` e `RX` incrementando continuamente (`PING`/`PONG` a cada `500 ms` + trocas `SIO`).
   - `RTT` em ms e `ERR:0` (`SCE:00000000`).

## 2. Teste em Hardware Real (PSP ↔ PSP)

1. Copie `EBOOT.PBP` (e `ku_bridge.prx`, `exception.prx`, `gba_bios.bin`, `game_config.txt`, `dir.ini`) para `ms0:/PSP/GAME/ShadowGBA/` nos dois PSPs.
2. Confirme que a **chave física WLAN** está ligada em ambos os consoles.
3. No menu `Link Cable (Ad-Hoc)`:
   - Ative `Log level: Verbose` e `Debug overlay: On` no primeiro teste.
   - Use `Host Room` em um PSP e `Join Room` no outro (mesmo `Room`).
4. Após o teste (ou se ocorrer erro), copie `ms0:/PSP/GAME/ShadowGBA/adhoc_debug.log` (e `.old` se existir) para o PC.

## 3. Diagnóstico Rápido dos Principais Códigos `sce*`

| Código no log | Significado provável | Ação |
| --- | --- | --- |
| `0x80410101` (`sceWlanGetSwitchState`) | Chave WLAN desligada ou networking desativado no PPSSPP | Ligar chave Wi-Fi / ativar Networking no PPSSPP |
| `0x8002013A` / falta de heap em `sceUtilityLoadNetModule` ou `sceNetInit` | Reserva de memória insuficiente no `EBOOT.PBP` | Ajustar `PSP_HEAP_SIZE_KB(-800)` em `source/src/main.c:32` para `-1536` ou `-2048` |
| `0x80110802` | Módulo de rede já carregado | Apenas `WRN`; o emulador continua normalmente |
| `0x80410709` / `0x80410002` | `WOULD_BLOCK` em socket não-bloqueante | Ignorado automaticamente no `recv`/`send` |
| `pairing timeout after 15000ms` | Sala não encontrada ou MACs duplicados / servidor Ad-Hoc parado | Conferir `Room`, `127.0.0.1`, servidor embutido e MACs distintos |
