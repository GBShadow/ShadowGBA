<p align="center">
  <img src="docs/assets/SPLASH.PNG" alt="ShadowGBA — PSP Homebrew Edition" width="480" />
</p>

<h1 align="center">ShadowGBA</h1>

<p align="center">
  <strong>Português (BR)</strong> · <a href="README.en.md">English</a>
</p>

<p align="center">
  Emulador de Game Boy Advance para PlayStation Portable (PSP), fork de <a href="https://github.com/phoe-nix/TempGBA4PSP-mod">TempGBA4PSP-mod</a> com identidade visual própria <strong>Pixel GBA</strong> (azul-escuro, creme e âmbar).
</p>

<p align="center">
  <img src="docs/assets/ICON0.PNG" alt="ShadowGBA ICON0" width="144" height="80" />
</p>

---

## Sobre o Projeto

**ShadowGBA** é um fork em desenvolvimento baseado no **TempGBA4PSP-mod** (`TempGBA4PSP-26731020` com melhorias do `gpSP kai` e `TempGBA-mod-dstwo-26750220`). O objetivo é manter a base consolidada de emulação para PSP e evoluir a experiência visual, a performance e a usabilidade com foco em legibilidade na tela nativa de `480×272`.

### Status Atual
- Fork criado com histórico completo do upstream (`upstream` → `phoe-nix/TempGBA4PSP-mod`), com branch principal `main`.
- Build moderno em Docker (`pspdev/pspdev:latest`, GCC 15.2.0) via `scripts/build-psp.ps1` e testes em **PPSSPP 2.0.2** via `scripts/run-ppsspp.ps1`.
- **Features já implementadas e mescladas em `main`:**
  - **`pixel-gba-ui`** — tema **Pixel GBA**, artes `ICON0`/`PIC0`/`PIC1` empacotadas no `EBOOT.PBP`, Game Library em 2 colunas e badges `DIR`/`GBA`.
  - **`game-covers`** (PR #1) — carregamento automático de capas em `covers/<rom>.png` via `stb_image.h` com fallback para `NO_COVER.PNG`.
  - **`auto-save-state`** (PR #2) — auto-save state configurável (`Off` / `5`..`60 min`, mínimo **5 min**) em `<rom>_auto.svs` + `Load Auto-Save` e `Return to game` como 1ª opção do menu em jogo.
  - **`fullscreen-16-9`** (PR #3) — modos de escala `Fit GU` (`408×272` 3:2) e `16:9 GU` (`480×272` tela cheia) via GPU.
  - **`cheats-extended`** (PR #4) — nomes até 64 bytes, parser seguro (`MAX_CHEAT_LINES = 128`), comparadores `==/!=/<=/>=` em `0xD`/`0xE`, `DEADFACE` por bloco e códigos de botão `0x8a*` (`L + R`).
  - **`save-type-override`** (PR #5) — override `save_type` por jogo em `game_config.txt` (`auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none`).
  - **`adhoc-link`** (PR #6, PR #7) — Link Cable 2P via PSP Ad-Hoc (`Host`/`Join`, `MULTIPLAYER` 16-bit + `NORMAL32`, `CRC16`, `PING`/`PONG` RTT), logger persistente com rotação (`adhoc_debug.log`, 256 KB) e `Debug Overlay` em tela (validado ao vivo em 2× PPSSPP 2.0.2).
  - **`save-type-ui`** (PR #8) — exibe `Save: <tipo>` (com indicador `[cfg]`) no menu principal em jogo.
  - **`boktai-solar-sensor`** (PR #8) — sensor solar simulado (`Solar level: 0..10`) via GPIO `0x80000C4` exclusivo para *Boktai 1/2/3* (`U3I`/`U32`/`U33`).
  - **`rom-patching`** (PR #8) — soft-patching automático em RAM (`patches/<rom>.bps|.ups|.ips` ou arquivo irmão) com validação CRC32 sem alterar a ROM original.
  - **`rewind`** (PR #9) — rewind opcional em RAM (`Off` / `1s` / `2s`, pool fixo `2 MB` com compressão `zlib`), `Rewind step`, atalho `L + Select` e bloqueio automático em Ad-Hoc.
  - **`hle-bios`** (PR #10) — HLE BIOS clean-room (GBATEK) com fallback `Auto → HLE` quando `gba_bios.bin` está ausente/truncada e seletor `BIOS mode: Auto / External / HLE`.
  - **`emulation-speed`** (PR #12) — submenu **`Speed & Audio`** com Turbo `Max / 1.5× / 2× / 3×`, `Turbo skip` (`2..9`), `Turbo mute` (auto-mute no fast-forward), guarda Ad-Hoc, **`Emu sound: On / Off`** (libera o canal `sceAudioSRC` para plugins de música do PSP como `music.prx`/`mp3play`) e **`Emu volume: 0..10`** ao vivo.
  - **`config-persistence`** (PR #13) — `tempgba.cfg` expandido para `40` words (`160` B, retrocompatível com `31` e `32` words) persistindo `rewind`, `bios`, `solar`, `turbo_speed`, `turbo_frameskip`, `turbo_mute`, `sound_enabled` e `link_log_level`, além de corrigir `option_screen_scale % 4` → `% 6` (preservando `Fit GU` e `16:9 GU`).
  - **`adhoc-guards-and-hud`** (PR #13) — bloqueio simultâneo de **Rewind** e **Fast-Forward** enquanto `adhoc_link_is_connected()`, popup `"Rewind disabled in Ad-Hoc"` no menu, indicadores **`[LINK ON]`** em gameplay (mesmo com overlay `Off`) e **`LINK ON [NO RWD/FF]`** no menu principal, telemetria `MEM:%luK`, `PSP_HEAP_SIZE_KB(-1536)` e flags `-O3` em `video.o`, `sound.o` e `speed_ctrl.o`.
  - **`video-gu-optimization`** (PR #13) — `sceKernelDcacheWritebackRange(screen_texture, 81920)` em `bitbilt_gu()`/`bitbilt_sw()` e `sceGuSync(0, GU_SYNC_FINISH)` diferido via `gu_pending_sync` + `video_gu_sync_if_pending()`.
  - **`hle-bios-swi-bridge`** (PR #13) — ponte runtime `execute_swi_hle` em `mips_stub.S` ligando `arm_swi()`/`thumb_swi()` a `hle_bios_exec_swi()`, correção de `hb_halt()` para `CPU_HALT` preservando `POSTFLG`, e correção dos vetores ARM `0x18` (`b 0xD0`) e `0xD8` (`add lr, pc, #0`) — validado ao vivo em *Pokemon - Emerald Version* (16 MB) nos modos **HLE** (sem `gba_bios.bin`) e **External**.
  - **`rom-scraper-and-metadata`** — app companheiro multiplataforma **ShadowGBA Scraper** ([`tools/scraper/README.md`](tools/scraper/README.md), **Svelte 5 + Vite + Node.js/TypeScript** no tema **Pixel GBA**) com tela **`CONTA / LOGIN`**, adaptadores **ScreenScraper**, **TheGamesDB** e **Libretro Thumbnails** (capas oficiais No-Intro zero-config), fallback automático de capa/campos entre provedores, geração de `covers/<rom>.png` (`124×84`) + `covers/<rom>.txt` + `gamelist.xml` opcional dentro de **`ShadowGBA/roms/gba/`**, e exibição integrada no painel direito da biblioteca do PSP (`source/src/metadata.{h,c}` + `gui.c`).
  - **`quick-fixes-and-hygiene`** (`88b2a0d`) — inclusão de `.env.example` no `ShadowGBA-PSP.zip` (`include-hidden-files: true`), rastreamento automático de dependências de headers em `source/Makefile` (`-MMD -MP` + `-include`), `adhoc_psp_bootstrap()` movido antes de `load_config_file()` e `load_bios_file()` (preservando `option_link_log_level` e gravando avisos de BIOS em `adhoc_debug.log`), e seletor manual **`Save type`** por jogo em `Emulator options` (sidecar `<dir_cfg>/<rom_stem>.savtype` sem alterar `.sav` nem `game_config.txt`).
  - **`library-ux-and-visuals`** (`60c5091`, `2c28a1b`) — módulo `source/src/library_meta.{h,c}` (favoritos em `favorites.txt` até `128`, recentes MRU em `recent.txt` até `20`, busca case-insensitive e filtros por gênero/ano), modal **`LIBRARY OPTIONS`** (`□`), foco na coluna `Folder` (`△`), alternância `All/FAV/REC` (`SELECT`), preview em cache com timestamp nos slots `0..9` e `Load Auto-Save`, rolagem vertical automática em `menu()`, topbar limpa em `Emulator options`, e **6 modos de filtro visual** (`Off`, `LCD Grid`, `GBA Color`, `LCD+Color`, `Scanlines`, `Scan+Color`) em `video.{h,c}` persistidos em `tempgba.cfg` (`41` words, retrocompatível com `31`, `32` e `40`).
  - **`scraper-enhancements`** (`d17e340`) — fallback **`Named_Boxarts` → `Named_Titles` → `Named_Snaps`** no **Libretro Thumbnails**, carregamento automático de metadados existentes (`GET /api/metadata`), re-scrape por jogo (`POST /api/scrape-one`), upload manual de capa (`POST /api/cover/upload`, até `4 MB` → `124×84` PNG), histórico de pastas recentes (`localStorage`, máx. `8`) e **Preview fiel ao PSP (`480×272`)** (`PspPreview.svelte`).
  - **`performance-and-cache`** (`f628079`) — display lists pré-compilados `display_list_grid` / `display_list_scan` (`sceGuCallList`), `video_blit_16_fast()` / `video_fill_rect_16_fast()` em `u32`, remoção de `sceKernelDcacheWritebackAll()` em `flip_screen_cpu()`, máscara bitwise `RING_BUFFER_MASK` e `sceKernelDelayThread(250)` em `sound.c`, caches **LRU de 8 slots** em `cover.c` e `metadata.c`, e pool assíncrono (`concurrency = 4` para Libretro-only, `1` nos demais) no scraper.
  - **`usability-polish`** (`2522392`) — no scraper: filtro rápido por nome/status, drag-and-drop PNG/JPEG no quadro de capa e botão **`ABRIR COVERS/`** (`POST /api/open-covers`, `shell: false`); no PSP: salto **`L`/`R` (`±5`)** nos submenus (`emulator`, `speed`, `link`, `gamepad`, `analog`), toasts de save/load/auto-save e tempo jogado acumulado em **`playtime.txt`** (`Played: Xh Ym` na biblioteca).
  - **`portuguese-br`** (`fc72f14`, `f2b16e6`, `2c4bf63`) — idioma **Português (BR)** ASCII-safe (`message[5][MSG_END]`, `180/180` entradas), auto-detecção de `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`), tradução da UI **Pixel GBA** (`Biblioteca`, `OPCOES DA BIBLIOTECA`, `BUSCAR JOGOS`, `SOBRESCREVER?`, menus, opções e toasts) via `tr(en, pt)` e data **`dia/mes/ano`** (`%02d/%02d/%04d`).
- **CI/CD & Download:** GitHub Actions (`.github/workflows/build-psp.yml`) compila `source/EBOOT.PBP` e **`ShadowGBA-Scraper`**, empacota ambos em **`ShadowGBA-PSP.zip`** (`ShadowGBA/` pronta para `ms0:/PSP/GAME/` + `ShadowGBA-Scraper/` pronta para Windows/Linux/macOS com Node.js 18+, sem BIOS/ROMs) e publica automaticamente na release **[`nightly`](https://github.com/GBShadow/ShadowGBA/releases/tag/nightly)** a cada push em `main`.
- **Débito aberto:** [`DEB-TEC-001`](docs/debitos-tecnicos/0001-validacao-adhoc-link-psp-e-ppsspp.md) — validar o Link Cable Ad-Hoc em hardware real PSP ↔ PSP e jogos reais (coletando `adhoc_debug.log`).

---

## Capturas de Tela

| Biblioteca de Jogos | Opções da Biblioteca |
| :---: | :---: |
| <img src="docs/assets/screenshots/01-library.png" alt="Biblioteca de Jogos" width="420" /> | <img src="docs/assets/screenshots/02-library-options.png" alt="Opções da Biblioteca" width="420" /> |
| **Menu Principal** | **Opções do Emulador** |
| <img src="docs/assets/screenshots/03-main-menu.png" alt="Menu Principal" width="420" /> | <img src="docs/assets/screenshots/04-emulator-options.png" alt="Opções do Emulador" width="420" /> |

<p align="center">
  <img src="docs/assets/screenshots/05-gameplay.png" alt="Gameplay — Pokemon Emerald" width="480" /><br />
  <em>Gameplay — Pokémon Emerald Version (PPSSPP 2.0.2, 480×272 nativo)</em>
</p>

---

## Artes do Projeto (`docs/assets/`)

Todas as imagens foram criadas em pixel art seguindo a paleta **Pixel GBA** (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) e exportadas nas dimensões exatas do PSP:

| Preview | Arquivo | Dimensão | Descrição |
| :---: | --- | --- | --- |
| <img src="docs/assets/ICON0.PNG" alt="ICON0.PNG" width="144" /> | `docs/assets/ICON0.PNG` | `144 × 80` | Ícone exibido no XMB do PSP |
| <img src="docs/assets/PIC0.PNG" alt="PIC0.PNG" width="155" /> | `docs/assets/PIC0.PNG` | `310 × 180` (RGBA) | Logo flutuante sobre o fundo do XMB |
| <img src="docs/assets/PIC1.PNG" alt="PIC1.PNG" width="240" /> | `docs/assets/PIC1.PNG` | `480 × 272` | Fundo em tela cheia do XMB (lado esquerdo limpo) |
| <img src="docs/assets/SPLASH.PNG" alt="SPLASH.PNG" width="240" /> | `docs/assets/SPLASH.PNG` | `480 × 272` | Tela de splash / abertura |
| <img src="docs/assets/NO_COVER.PNG" alt="NO_COVER.PNG" width="124" /> | `docs/assets/NO_COVER.PNG` | `124 × 84` | Placeholder padrão para jogos sem capa |

> Também há uma versão alternativa com fundo sólido em `docs/assets/PIC0_SOLID.PNG`.

---

## Convenção de Controles (Pixel GBA)

| Botão PSP | Ação |
| :---: | --- |
| **Círculo (`○`)** | Confirmar / Selecionar / Launch / Edit |
| **X (`×`)** | Voltar / Cancelar / Close |
| **Triângulo (`△`)** | Pasta (`Folder` — alterna coluna de pastas na biblioteca) |
| **Quadrado (`□`)** | Opções (`Options` — abre `LIBRARY OPTIONS` na biblioteca) |
| **Select** | Alternar visão na biblioteca (`All` → `Favorites` → `Recent`) |
| **L / R** | Saltar `±5` itens em submenus longos (`Emulator`, `Speed`, `Link`, `Gamepad`, `Analog`) |
| **D-Pad (`▲▼`)** | Navegar |

---

## Estrutura do Repositório

```text
ShadowGBA/
├── .github/workflows/
│   └── build-psp.yml   # CI/CD: compila EBOOT.PBP e publica ShadowGBA-PSP.zip (release nightly)
├── .specs/features/    # Especificações spec-driven (24 specs: spec, design, tasks, validation)
├── tools/scraper/      # ShadowGBA Scraper (Svelte 5 + Node.js/TS: ScreenScraper, TheGamesDB, Libretro)
├── source/             # Código-fonte C/ASM, zlib, PRXs, SDK e Makefile (PSPSDK)
├── documents/          # Documentação original do upstream (cheats, diretórios, créditos)
├── docs/
│   ├── assets/         # Artes pixel art do ShadowGBA para PSP
│   ├── DESIGN.md       # Paleta, tokens, controles e referências dos protótipos Doop
│   ├── CODE-STRUCTURE.md
│   └── INDEX.md        # Índice de governança do projeto
├── scripts/
│   ├── build-psp.ps1       # Build via Docker (pspdev/pspdev:latest)
│   ├── run-ppsspp.ps1      # Execução rápida no PPSSPP no Windows
│   ├── gen-cover-header.mjs# Gera header C de fallback NO_COVER
│   └── sync_docs.py        # Sincronização e checagem de docs/INDEX.md
└── AGENTS.md           # Diretrizes para agentes de IA e agent-memory
```

---

## Como Compilar e Testar (PSP + PPSSPP)

### Baixar Capas e Metadados (ShadowGBA Scraper)

O app companheiro multiplataforma (**Windows, Linux e macOS**) já acompanha o **`ShadowGBA-PSP.zip`** na pasta **`ShadowGBA-Scraper/`** (requer apenas Node.js 18+):

1. Abra com duplo clique: `start-scraper.bat` (Windows), `ShadowGBA-Scraper.command` (macOS) ou `./start-scraper.sh` (Linux).
2. Aponte a busca para **`ShadowGBA/roms/gba/`** dentro da pasta do emulador (se apontar para a raiz `ShadowGBA/`, ele redireciona automaticamente para `roms/gba/`).
3. As capas `124×84` (`covers/<rom>.png`), metadados (`covers/<rom>.txt`) e `gamelist.xml` opcional são gravados diretamente onde o emulador lê.
4. Guia completo (incluindo tela **`CONTA / LOGIN`** e CLI): [`tools/scraper/README.md`](tools/scraper/README.md).

### Opção 1 — Docker (`pspdev`) + PPSSPP (Recomendado no Windows)

1. Certifique-se de que o **Docker Desktop** está em execução.
2. Compile o `EBOOT.PBP`:
   ```powershell
   .\scripts\build-psp.ps1
   ```
   *(Para limpar artefatos: `.\scripts\build-psp.ps1 -Clean`)*
3. Abra o `EBOOT.PBP` no **PPSSPP** (instalado via `winget install --id PPSSPPTeam.PPSSPP --exact`):
   ```powershell
   .\scripts\run-ppsspp.ps1
   ```

### Opção 2 — PSPSDK Local

Se tiver o **PSPSDK** instalado e `psp-config` disponível no `PATH`:

```bash
cd source
make
```

O build gera o executável `EBOOT.PBP` (alvo `TempGBA`). Veja detalhes em [`source/Makefile`](source/Makefile) e [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md).

> **Nota de validação:** O **PPSSPP** é ótimo para testar UI (`480×272`), navegação, `ICON0`/`PIC0`/`PIC1` e menus; para validação final de performance, memória e `ku_bridge` em kernel mode, teste também em hardware real de PSP.

---

## Documentação e Governança

- [`AGENTS.md`](AGENTS.md) — Guia do repositório e integração com `agent-memory`
- [`docs/DESIGN.md`](docs/DESIGN.md) — Design system **Pixel GBA**, artes e protótipos no Doop
- [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md) — Arquitetura real do código-fonte
- [`tools/scraper/README.md`](tools/scraper/README.md) — Guia de uso do **ShadowGBA Scraper** (Svelte 5, login, CLI e locais dos arquivos)
- [`docs/INDEX.md`](docs/INDEX.md) — Catálogo de decisões, regras, erros e débitos técnicos
- [`documents/readme.txt`](documents/readme.txt) — Documentação original do upstream

---

## Créditos, Referências e Origem

Este projeto é derivado diretamente de **[phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)** (mantido aqui como remote `upstream`).

### Repositório e Releases Originais
- **Upstream GitHub:** [https://github.com/phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)
- **Base original citada no upstream (`TempGBA4PSP-26731020`):** `http://www1.axfc.net/uploader/so/3063963`
- **Código importado pelo upstream:** `TempGBA-mod-dstwo-26750220`

### Alterações presentes no `TempGBA4PSP-mod`
- Funções de cheats portadas do **gpSP kai**
- Suporte a idioma chinês
- Função *restore*
- Ícone de menu atualizado

### Projetos e Referências Históricas (`documents/thanks.txt` e `source/Makefile`)
- **gpSP** — Gilead Kutnick (Exophase)
- **gpSP kai 3.1** — takka
- **TempGBA** — Nebuleon
- **Biblioteca de exibição de texto full-width** — mediumgauge
- **Geração de PNG e barra de volume** — código de `njemu` (NJ)
- **Especificações de hardware GBA:** *GBATEK* (Martin Korth) e *CowBite Virtual Hardware Specifications* (Tom Happ)
- **Referências de emuladores GBA para PC:** *VisualBoyAdvance* (Forgotten & VBA team) e *VisualBoyAdvance-M* (VBA-M team)

> Os arquivos originais de documentação continuam preservados em [`documents/readme.txt`](documents/readme.txt) e [`documents/thanks.txt`](documents/thanks.txt).
