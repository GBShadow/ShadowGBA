<p align="center">
  <img src="docs/assets/SPLASH.PNG" alt="ShadowGBA — PSP Homebrew Edition" width="480" />
</p>

<h1 align="center">ShadowGBA</h1>

<p align="center">
  <a href="README.md">Português (BR)</a> · <strong>English</strong>
</p>

<p align="center">
  Game Boy Advance emulator for PlayStation Portable (PSP), a fork of <a href="https://github.com/phoe-nix/TempGBA4PSP-mod">TempGBA4PSP-mod</a> featuring the custom <strong>Pixel GBA</strong> visual identity (dark blue, cream, and amber).
</p>

<p align="center">
  <img src="docs/assets/ICON0.PNG" alt="ShadowGBA ICON0" width="144" height="80" />
</p>

---

## About the Project

**ShadowGBA** is an active fork based on **TempGBA4PSP-mod** (`TempGBA4PSP-26731020` with enhancements from `gpSP kai` and `TempGBA-mod-dstwo-26750220`). Its goal is to preserve the proven PSP emulation core while modernizing visual design, performance, and usability for the native `480×272` PSP display.

### Current Status
- Fork with full upstream history (`upstream` → `phoe-nix/TempGBA4PSP-mod`), main branch `main`.
- Modern Docker build (`pspdev/pspdev:latest`, GCC 15.2.0) via `scripts/build-psp.ps1` and testing on **PPSSPP 2.0.2** via `scripts/run-ppsspp.ps1`.
- **Implemented features merged into `main`:**
  - **`pixel-gba-ui`** — **Pixel GBA** theme, `ICON0`/`PIC0`/`PIC1` assets bundled into `EBOOT.PBP`, 2-column Game Library, and `DIR`/`GBA` badges.
  - **`game-covers`** (PR #1) — automatic cover loading from `covers/<rom>.png` via `stb_image.h` with `NO_COVER.PNG` fallback.
  - **`auto-save-state`** (PR #2) — configurable auto-save state (`Off` / `5`..`60 min`, minimum **5 min**) to `<rom>_auto.svs` + `Load Auto-Save`, with `Return to game` as the 1st in-game menu option.
  - **`fullscreen-16-9`** (PR #3) — GPU scaling modes `Fit GU` (`408×272` 3:2) and `16:9 GU` (`480×272` fullscreen).
  - **`cheats-extended`** (PR #4) — cheat names up to 64 bytes, safe parser (`MAX_CHEAT_LINES = 128`), `==/!=/<=/>=` comparators in `0xD`/`0xE`, per-block `DEADFACE`, and `0x8a*` (`L + R`) button codes.
  - **`save-type-override`** (PR #5) — per-game `save_type` override in `game_config.txt` (`auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none`).
  - **`adhoc-link`** (PR #6, PR #7) — 2P Link Cable over PSP Ad-Hoc (`Host`/`Join`, `MULTIPLAYER` 16-bit + `NORMAL32`, `CRC16`, `PING`/`PONG` RTT), rotating persistent logger (`adhoc_debug.log`, 256 KB), and on-screen `Debug Overlay` (verified live on 2× PPSSPP 2.0.2).
  - **`save-type-ui`** (PR #8) — displays `Save: <type>` (with `[cfg]` indicator) on the in-game main menu.
  - **`boktai-solar-sensor`** (PR #8) — simulated solar sensor (`Solar level: 0..10`) via GPIO `0x80000C4` for *Boktai 1/2/3* (`U3I`/`U32`/`U33`).
  - **`rom-patching`** (PR #8) — automatic in-RAM soft-patching (`patches/<rom>.bps|.ups|.ips` or sibling file) with CRC32 validation without modifying the original ROM.
  - **`rewind`** (PR #9) — optional in-RAM rewind (`Off` / `1s` / `2s`, fixed `2 MB` zlib-compressed pool), `Rewind step`, `L + Select` shortcut, and automatic Ad-Hoc guard.
  - **`hle-bios`** (PR #10) — clean-room HLE BIOS (GBATEK) with `Auto → HLE` fallback when `gba_bios.bin` is missing/truncated, and `BIOS mode: Auto / External / HLE`.
  - **`emulation-speed`** (PR #12) — **`Speed & Audio`** submenu with Turbo `Max / 1.5× / 2× / 3×`, `Turbo skip` (`2..9`), `Turbo mute`, Ad-Hoc guard, **`Emu sound: On / Off`** (releases `sceAudioSRC` for PSP music plugins like `music.prx`/`mp3play`), and live **`Emu volume: 0..10`**.
  - **`config-persistence`** (PR #13) — `tempgba.cfg` expanded to `40` words (`160` B, backward compatible with `31` and `32` words) persisting `rewind`, `bios`, `solar`, `turbo_speed`, `turbo_frameskip`, `turbo_mute`, `sound_enabled`, and `link_log_level`, plus `option_screen_scale % 4` → `% 6`.
  - **`adhoc-guards-and-hud`** (PR #13) — simultaneous **Rewind** and **Fast-Forward** guard while `adhoc_link_is_connected()`, `[LINK ON]` gameplay badge, `LINK ON [NO RWD/FF]` main menu badge, `MEM:%luK` telemetry, `PSP_HEAP_SIZE_KB(-1536)`, and `-O3` on `video.o`, `sound.o`, and `speed_ctrl.o`.
  - **`video-gu-optimization`** (PR #13) — `sceKernelDcacheWritebackRange(screen_texture, 81920)` in `bitbilt_gu()`/`bitbilt_sw()` and deferred `sceGuSync(0, GU_SYNC_FINISH)`.
  - **`hle-bios-swi-bridge`** (PR #13) — `execute_swi_hle` trampoline in `mips_stub.S` linking `arm_swi()`/`thumb_swi()` to `hle_bios_exec_swi()`, fixed `hb_halt()` (`CPU_HALT`), and ARM vectors `0x18`/`0xD8` — verified live on *Pokemon - Emerald Version* in both **HLE** and **External** BIOS modes.
  - **`rom-scraper-and-metadata`** — cross-platform companion app **ShadowGBA Scraper** ([`tools/scraper/README.md`](tools/scraper/README.md), **Svelte 5 + Vite + Node.js/TypeScript** with **Pixel GBA** theme) featuring **`CONTA / LOGIN`**, **ScreenScraper**, **TheGamesDB**, and **Libretro Thumbnails** adapters, automatic cover/field fallback, `covers/<rom>.png` (`124×84`) + `covers/<rom>.txt` + optional `gamelist.xml`, and integrated PSP metadata display (`source/src/metadata.{h,c}` + `gui.c`).
  - **`quick-fixes-and-hygiene`** (`88b2a0d`) — includes `.env.example` in `ShadowGBA-PSP.zip` (`include-hidden-files: true`), automatic header dependency tracking in `source/Makefile` (`-MMD -MP` + `-include`), `adhoc_psp_bootstrap()` before `load_config_file()`/`load_bios_file()`, and per-game manual **`Save type`** selector (`<dir_cfg>/<rom_stem>.savtype`).
  - **`library-ux-and-visuals`** (`60c5091`, `2c28a1b`) — `source/src/library_meta.{h,c}` (favorites `128`, MRU recents `20`, ASCII search, genre/year filters), **`LIBRARY OPTIONS`** modal (`□`), `Folder` column toggle (`△`), `All/FAV/REC` view toggle (`SELECT`), cached previews for manual slots and `Auto-Save`, automatic vertical scrolling in `menu()`, and **6 visual filter modes** (`Off`, `LCD Grid`, `GBA Color`, `LCD+Color`, `Scanlines`, `Scan+Color`) persisted in `tempgba.cfg` (`41` words).
  - **`scraper-enhancements`** (`d17e340`) — **`Named_Boxarts` → `Named_Titles` → `Named_Snaps`** fallback on Libretro Thumbnails, `GET /api/metadata`, `POST /api/scrape-one`, manual cover upload (`POST /api/cover/upload`, up to `4 MB` → `124×84` PNG), recent folders history (`localStorage`, max `8`), and accurate **PSP Preview (`480×272`)** (`PspPreview.svelte`).
  - **`performance-and-cache`** (`f628079`) — pre-compiled `display_list_grid`/`display_list_scan` (`sceGuCallList`), `u32` `video_blit_16_fast()`/`video_fill_rect_16_fast()`, uncached `flip_screen_cpu()`, bitwise `RING_BUFFER_MASK` and `sceKernelDelayThread(250)` in `sound.c`, **8-slot LRU** caches in `cover.c` and `metadata.c`, and bounded async pool (`concurrency = 4` for Libretro-only, `1` otherwise) in the scraper.
  - **`usability-polish`** (`2522392`) — scraper quick filter, drag-and-drop PNG/JPEG cover upload, and **`ABRIR COVERS/`** button (`POST /api/open-covers`, `shell: false`); PSP **`L`/`R` (`±5`)** submenu jumps, save/load/auto-save toasts, and accumulated **`playtime.txt`** (`Played: Xh Ym`).
  - **`portuguese-br`** (`fc72f14`, `f2b16e6`, `2c4bf63`) — ASCII-safe **Portuguese (BR)** language (`message[5][MSG_END]`, `180/180` entries), `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` (`7`) auto-detection, **Pixel GBA** UI translations via `tr(en, pt)`, and **`DD/MM/YYYY`** date format (`%02d/%02d/%04d`).
- **CI/CD & Download:** GitHub Actions (`.github/workflows/build-psp.yml`) builds `source/EBOOT.PBP` and **`ShadowGBA-Scraper`**, packages both into **`ShadowGBA-PSP.zip`** (`ShadowGBA/` ready for `ms0:/PSP/GAME/` + `ShadowGBA-Scraper/` for Windows/Linux/macOS with Node.js 18+, no BIOS/ROMs), and publishes to the **[`nightly`](https://github.com/GBShadow/ShadowGBA/releases/tag/nightly)** release on every push to `main`.
- **Open Tech Debt:** [`DEB-TEC-001`](docs/debitos-tecnicos/0001-validacao-adhoc-link-psp-e-ppsspp.md) — validate Ad-Hoc Link Cable on real PSP ↔ PSP hardware and commercial games (collecting `adhoc_debug.log`).

---

## Screenshots

| Game Library | Library Options |
| :---: | :---: |
| <img src="docs/assets/screenshots/01-library.png" alt="Game Library" width="420" /> | <img src="docs/assets/screenshots/02-library-options.png" alt="Library Options" width="420" /> |
| **Main Menu** | **Emulator Options** |
| <img src="docs/assets/screenshots/03-main-menu.png" alt="Main Menu" width="420" /> | <img src="docs/assets/screenshots/04-emulator-options.png" alt="Emulator Options" width="420" /> |

<p align="center">
  <img src="docs/assets/screenshots/05-gameplay.png" alt="Gameplay — Pokemon Emerald" width="480" /><br />
  <em>Gameplay — Pokémon Emerald Version (PPSSPP 2.0.2, native 480×272)</em>
</p>

---

## Project Assets (`docs/assets/`)

All artwork was created in pixel art matching the **Pixel GBA** palette (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) at exact PSP dimensions:

| Preview | File | Size | Description |
| :---: | --- | --- | --- |
| <img src="docs/assets/ICON0.PNG" alt="ICON0.PNG" width="144" /> | `docs/assets/ICON0.PNG` | `144 × 80` | XMB app icon |
| <img src="docs/assets/PIC0.PNG" alt="PIC0.PNG" width="155" /> | `docs/assets/PIC0.PNG` | `310 × 180` (RGBA) | Floating XMB logo |
| <img src="docs/assets/PIC1.PNG" alt="PIC1.PNG" width="240" /> | `docs/assets/PIC1.PNG` | `480 × 272` | Fullscreen XMB background (clean left area) |
| <img src="docs/assets/SPLASH.PNG" alt="SPLASH.PNG" width="240" /> | `docs/assets/SPLASH.PNG` | `480 × 272` | Splash / boot art |
| <img src="docs/assets/NO_COVER.PNG" alt="NO_COVER.PNG" width="124" /> | `docs/assets/NO_COVER.PNG` | `124 × 84` | Default placeholder when a cover is missing |

> An alternative solid-background version is available at `docs/assets/PIC0_SOLID.PNG`.

---

## Controls Convention (Pixel GBA)

| PSP Button | Action |
| :---: | --- |
| **Circle (`○`)** | Confirm / Select / Launch / Edit |
| **Cross (`×`)** | Back / Cancel / Close |
| **Triangle (`△`)** | Folder (toggles folder column focus in the library) |
| **Square (`□`)** | Options (opens `LIBRARY OPTIONS` in the library) |
| **Select** | Cycle library view (`All` → `Favorites` → `Recent`) |
| **L / R** | Jump `±5` items in long submenus (`Emulator`, `Speed`, `Link`, `Gamepad`, `Analog`) |
| **D-Pad (`▲▼`)** | Navigate |

---

## Repository Structure

```text
ShadowGBA/
├── .github/workflows/
│   └── build-psp.yml   # CI/CD: builds EBOOT.PBP and publishes ShadowGBA-PSP.zip (nightly)
├── .specs/features/    # Spec-driven specifications (24 specs: spec, design, tasks, validation)
├── tools/scraper/      # ShadowGBA Scraper (Svelte 5 + Node.js/TS: ScreenScraper, TheGamesDB, Libretro)
├── source/             # C/ASM source, zlib, PRXs, SDK, and Makefile (PSPSDK)
├── documents/          # Original upstream documentation (cheats, directories, credits)
├── docs/
│   ├── assets/         # Pixel art assets and screenshots
│   ├── DESIGN.md       # Palette, tokens, controls, and Doop prototypes
│   ├── CODE-STRUCTURE.md
│   └── INDEX.md        # Governance index
├── scripts/
│   ├── build-psp.ps1       # Docker build (pspdev/pspdev:latest)
│   ├── run-ppsspp.ps1      # Quick launch on PPSSPP (Windows)
│   ├── gen-cover-header.mjs# Generates C header for NO_COVER fallback
│   └── sync_docs.py        # Syncs and checks docs/INDEX.md
└── AGENTS.md           # AI agent guidelines and agent-memory
```

---

## How to Build and Test (PSP + PPSSPP)

### Download Covers and Metadata (ShadowGBA Scraper)

The cross-platform companion app (**Windows, Linux, and macOS**) is bundled in **`ShadowGBA-PSP.zip`** under **`ShadowGBA-Scraper/`** (requires only Node.js 18+):

1. Double-click to launch: `start-scraper.bat` (Windows), `ShadowGBA-Scraper.command` (macOS), or `./start-scraper.sh` (Linux).
2. Point the scanner to **`ShadowGBA/roms/gba/`** inside the emulator folder (pointing to `ShadowGBA/` automatically redirects to `roms/gba/`).
3. `124×84` covers (`covers/<rom>.png`), metadata (`covers/<rom>.txt`), and optional `gamelist.xml` are saved directly where ShadowGBA reads them.
4. Full guide (including **`CONTA / LOGIN`** and CLI): [`tools/scraper/README.md`](tools/scraper/README.md).

### Option 1 — Docker (`pspdev`) + PPSSPP (Recommended on Windows)

1. Make sure **Docker Desktop** is running.
2. Build `EBOOT.PBP`:
   ```powershell
   .\scripts\build-psp.ps1
   ```
   *(To clean build artifacts: `.\scripts\build-psp.ps1 -Clean`)*
3. Launch `EBOOT.PBP` in **PPSSPP** (`winget install --id PPSSPPTeam.PPSSPP --exact`):
   ```powershell
   .\scripts\run-ppsspp.ps1
   ```

### Option 2 — Local PSPSDK

If **PSPSDK** is installed and `psp-config` is in your `PATH`:

```bash
cd source
make
```

The build outputs `EBOOT.PBP` (target `TempGBA`). See [`source/Makefile`](source/Makefile) and [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md) for details.

> **Validation note:** **PPSSPP** is great for testing UI (`480×272`), navigation, `ICON0`/`PIC0`/`PIC1`, and menus; for final validation of performance, memory, and kernel-mode `ku_bridge`, also test on real PSP hardware.

---

## Documentation and Governance

- [`AGENTS.md`](AGENTS.md) — Repository guide and `agent-memory` integration
- [`docs/DESIGN.md`](docs/DESIGN.md) — **Pixel GBA** design system, assets, and Doop prototypes
- [`docs/CODE-STRUCTURE.md`](docs/CODE-STRUCTURE.md) — Source architecture
- [`tools/scraper/README.md`](tools/scraper/README.md) — **ShadowGBA Scraper** usage guide (Svelte 5, login, CLI, output paths)
- [`docs/INDEX.md`](docs/INDEX.md) — Decisions, rules, errors, and tech debt catalog
- [`documents/readme.txt`](documents/readme.txt) — Original upstream documentation

---

## Credits, References, and Origin

This project is directly derived from **[phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)** (kept as the `upstream` remote).

### Original Repository and Releases
- **Upstream GitHub:** [https://github.com/phoe-nix/TempGBA4PSP-mod](https://github.com/phoe-nix/TempGBA4PSP-mod)
- **Original base cited upstream (`TempGBA4PSP-26731020`):** `http://www1.axfc.net/uploader/so/3063963`
- **Code imported upstream:** `TempGBA-mod-dstwo-26750220`

### Changes Present in `TempGBA4PSP-mod`
- Cheat functions ported from **gpSP kai**
- Chinese language support
- *Restore* function
- Updated menu icon

### Historical Projects and References (`documents/thanks.txt` and `source/Makefile`)
- **gpSP** — Gilead Kutnick (Exophase)
- **gpSP kai 3.1** — takka
- **TempGBA** — Nebuleon
- **Full-width text rendering library** — mediumgauge
- **PNG generation and volume bar** — code from `njemu` (NJ)
- **GBA hardware specs:** *GBATEK* (Martin Korth) and *CowBite Virtual Hardware Specifications* (Tom Happ)
- **PC GBA emulator references:** *VisualBoyAdvance* (Forgotten & VBA team) and *VisualBoyAdvance-M* (VBA-M team)

> Original documentation files remain preserved in [`documents/readme.txt`](documents/readme.txt) and [`documents/thanks.txt`](documents/thanks.txt).
