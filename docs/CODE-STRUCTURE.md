# 🗺️ Estrutura de Código e Arquitetura — ShadowGBA

> Mapa de referência para humanos e agentes de IA sobre a organização real do repositório **ShadowGBA** (fork de `TempGBA4PSP-mod` para PSP).

---

## 🏗️ Visão Geral da Arquitetura

- **Plataforma:** PlayStation Portable (PSP) — `PSP_FW_VERSION = 371`, `PSP_LARGE_MEMORY = 1`
- **Linguagem:** C e Assembly MIPS Allegrex (`-march=allegrex -mabi=eabi`)
- **Build System:** GNU Make + PSPSDK (`source/Makefile` → `EBOOT.PBP`)
- **Ponto de Entrada:** `source/src/main.c`

---

## 📂 Mapa de Diretórios e Responsabilidades

```text
ShadowGBA/
├── README.md                  # Apresentação do fork, artes, build e créditos
├── AGENTS.md                  # Governança para agentes de IA e bloco agent-memory
├── .github/workflows/
│   └── build-psp.yml          # CI/CD: compila EBOOT.PBP e publica ShadowGBA-PSP.zip na release nightly
├── .specs/features/           # Specs, designs, tasks e validações de todas as features (24 specs)
├── tools/scraper/             # App companheiro multiplataforma (Svelte 5 + Vite + Node.js/TS)
│   ├── README.md              # Guia de uso, login, API local, CLI e estrutura de saída
│   ├── start-scraper.{bat,sh} # Launchers prontos (Windows / Linux) + ShadowGBA-Scraper.command (macOS)
│   ├── server/                # Scanner (auto-resolve roms/gba), pool (1..4), writer PNG/TXT/XML, upload, open-covers, API 127.0.0.1
│   │   └── providers/         # ScreenScraper, TheGamesDB e Libretro (Named_Boxarts -> Titles -> Snaps)
│   ├── src/                   # UI Svelte 5 (runes) no tema Pixel GBA + modal CONTA / LOGIN + drag-and-drop de capa
│   │   └── lib/               # scraperState.svelte.ts, PspPreview.svelte, filterRoms.ts, metadataWrap.ts, recentDirs.ts
│   └── tests/                 # Testes unitários e de integração (23 testes via node --test)
├── source/
│   ├── Makefile               # Makefile principal (Target TempGBA / EBOOT.PBP; -O3 em video/sound/speed_ctrl; -MMD -MP)
│   ├── res/
│   │   ├── ICON0.png          # Ícone ShadowGBA empacotado no EBOOT.PBP
│   │   ├── PIC0.PNG           # Logo flutuante XMB (310×180 RGBA)
│   │   └── PIC1.PNG           # Fundo XMB (480×272)
│   ├── src/
│   │   ├── main.c / main.h    # Boot (adhoc_psp_bootstrap antes de config/BIOS), library_meta_init, heap -1536 KB e auto-save
│   │   ├── cpu.*              # Núcleo de emulação ARM7TDMI / MIPS
│   │   ├── memory.*           # Memória GBA, savestates, save_type + sidecar .savtype, hle_bios_exec_swi e hb_halt
│   │   ├── video.*            # PSP GU (escala 0..5), LCD Grid/Scanlines pré-compilados (GU_CALL), fill/blit u32, GBA Color LUT e flip_screen_cpu uncached
│   │   ├── sound.*            # Saída de áudio sceAudioSRC (Emu sound = Off), RING_BUFFER_MASK bitwise e delay 250us
│   │   ├── input.*            # Mapeamento de botões/analógico (CURSOR_FOLDER em △) e guarda FF Ad-Hoc
│   │   ├── gui.*              # UI Pixel GBA, tempgba.cfg (41 words, lang % 5), i18n PT-BR (`tr()` + data dd/mm/yyyy), LIBRARY OPTIONS, menu_scroll, L/R (±5), toasts e Played:
│   │   ├── cover.*            # Carregamento de capas PNG (`covers/<rom>.png`) via stb_image.h com cache LRU de 8 slots
│   │   ├── metadata.*         # Parser leve e cache LRU de 8 slots de metadados (`covers/<rom>.txt`, wrap 3 linhas)
│   │   ├── library_meta.*     # Favoritos (`favorites.txt`, 128), recentes (`recent.txt`, 20), playtime (`playtime.txt`, 128), busca e filtros gênero/ano
│   │   ├── no_cover_art.h     # Bitmap COLOR15 estático de fallback (124×84)
│   │   ├── cheats.*           # Cheats estendidos (64B, D/E completos, DEADFACE, 8a* L+R)
│   │   ├── adhoc_log.*        # Logger persistente Ad-Hoc (rotação 256 KB + ring buffer)
│   │   ├── adhoc_link.*       # Protocolo SGBA (CRC16), FSM 2P e troca SIO 16b/32b
│   │   ├── adhoc_psp.*        # Backend real PSP Wi-Fi Ad-Hoc (sceNetAdhoc*, sceWlan*)
│   │   ├── solar.*            # Sensor solar simulado para Boktai 1/2/3 (GPIO 0x80000C4)
│   │   ├── rom_patch.*        # Soft-patching em RAM (IPS, BPS e UPS com CRC32)
│   │   ├── rewind.*           # Ring buffer de rewind comprimido em RAM (zlib, 2 MB)
│   │   ├── hle_bios.*         # HLE BIOS clean-room (vetores ARM 0x00/0x08/0x18/0xC0/0xD0/0xD8 + SWIs)
│   │   ├── speed_ctrl.*       # Pacing turbo (Max/1.5x/2x/3x), clamp skip e FPS seguro
│   │   ├── message.* / text/  # Tabelas de idioma message[5][MSG_END] (JP, EN, CHS, CHT e PT-BR ASCII-safe)
│   │   ├── mh_print.*         # Renderização de fonte/texto
│   │   ├── ch_print.*         # Suporte a caracteres chineses
│   │   ├── zip.* / png.*      # Leitura de arquivos compactados e PNG
│   │   ├── ku_bridge.*        # Ponte kernel/user mode do PSP
│   │   ├── exception.*        # Tratamento de exceções
│   │   ├── mips_emit.h        # Emissão dynarec MIPS (arm_swi/thumb_swi → execute_swi_hle)
│   │   ├── mips_stub.*        # Stubs em Assembly MIPS (incl. trampolim execute_swi_hle)
│   │   ├── libpower/          # libpsppower.a (clock/energia PSP)
│   │   └── zlib/              # Código embutido da biblioteca zlib
│   ├── prx/
│   │   ├── ku_bridge/         # PRX de ponte kernel/user
│   │   └── exceptionHandler/  # PRX de captura de exceções + teste
│   └── SDK/                   # Headers e libs auxiliares do PSP
├── documents/                 # Documentação original do upstream (cheats, diretório, créditos)
├── docs/
│   ├── assets/                # Kit visual pixel art do ShadowGBA (ICON0, PIC0, PIC1, SPLASH, NO_COVER)
│   ├── DESIGN.md              # Design system Pixel GBA, paleta, controles e links do Doop
│   ├── CODE-STRUCTURE.md      # Este documento
│   └── INDEX.md               # Catálogo de decisões, regras, erros e débitos
└── scripts/
    ├── build-psp.ps1          # Build via Docker (pspdev/pspdev:latest)
    ├── run-ppsspp.ps1         # Execução no PPSSPP no Windows
    ├── gen-cover-header.mjs   # Geração de source/src/no_cover_art.h
    └── sync_docs.py           # Validação e sincronização automática de docs/INDEX.md
```

---

## 🔒 Fronteiras e Invariantes

1. **Core vs Interface:** Mudanças visuais (novo tema *Pixel GBA*, paleta dark, placeholders de capa e dicas de botões `○`/`×`/`△`/`□`) devem permanecer confinadas em `gui.*`, renderização de texto/UI e recursos em `res/` — sem introduzir regressões em `cpu.*`, `memory.*`, `sound.*` ou `video.*`.
2. **Compilação moderna (`pspdev/pspdev:latest`):** `source/Makefile` compila com GCC 15.2.0 usando `-fcommon` (sem `-Werror` devido a warnings legados de `sprintf`), `-O3` seletivo em `video.o`, `sound.o` e `speed_ctrl.o`, e `-MMD -MP` com `-include $(OBJS:.o=.d)` para rastreamento automático de dependências de headers (arquivos `*.d` são ignorados no Git). Novos códigos devem compilar limpos e ter testes unitários C em host com `gcc -Wall -Wextra -Werror` quando aplicável.
3. **Alinhamento de assets PSP:** As artes integradas em `source/res/` (`ICON0.png`, `PIC0.PNG`, `PIC1.PNG`) devem respeitar as dimensões do XMB detalhadas em [`docs/DESIGN.md`](./DESIGN.md).
