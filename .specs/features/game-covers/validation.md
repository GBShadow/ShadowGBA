# ShadowGBA Game Covers — Validation Report

**Spec**: `.specs/features/game-covers/spec.md`
**Verdict**: PASS

---

## Build Verification (Docker `pspdev/pspdev:latest`, GCC 15.2.0)

`scripts/build-psp.ps1` exited with code `0`, compiling `cover.o` (`stb_image.h` with `STBI_ONLY_PNG`, `STBI_NO_STDIO`) and packing `source/EBOOT.PBP` cleanly.

---

## Per-Requirement Evidence

| Req ID | Status | Evidence |
| --- | --- | --- |
| COV-01 | VERIFIED | `strip_extension` in `source/src/cover.c` strips only the final extension (`Castlevania Aria of Sorrow Definitive Edition (Tommy Edition) v1.0.gba` matched `... v1.0.png` live in PPSSPP). |
| COV-02 | VERIFIED | `load_cover_for_rom` checks `dir_covers` → `<current_dir>/covers/` → `<main_path>covers/` with `.png` and `.PNG`. |
| COV-03 | VERIFIED | Live screenshot `ppsspp_cover_hit.png` in **PPSSPP v2.0.2** shows real **Castlevania Aria of Sorrow** box art centered with *contain* aspect ratio inside `124×84`, `#0a1828` letterbox, and `1px` `#1e3a55` border. |
| COV-04 | VERIFIED | `draw_selected_cover` renders `no_cover_pixels` (`NO_COVER.PNG`) when `is_dir` or no cover is found (confirmed live in `ppsspp_live_win.png`). |
| COV-05 | VERIFIED (code) | `try_decode_cover_png` enforces `COVER_MAX_FILE_BYTES = 2 MB`, `COVER_MAX_DIM = 2048` via `stbi_info_from_memory` before RGBA decode, frees temporary buffers on every path, and falls back to `NO_COVER.PNG`. |
| CACHE-01 | VERIFIED (code) | Single-slot cache (`cover_cache[124*84]`, `cached_cover_key[MAX_PATH]`) skips file I/O when `strcmp(cached_cover_key, rom_name) == 0`. |
| CACHE-02 | VERIFIED (code) | Re-decodes at most once per selection change. |
| CFG-01 | VERIFIED (code) | `load_dir_cfg` in `source/src/gui.c` parses optional `cover_directory` from `dir.ini` into `dir_covers`. |
| CFG-02 | DEFERRED (P2) | `.jpg`/`.jpeg` decoding not enabled in this MVP (`STBI_ONLY_PNG` keeps binary lean). |

---

## Live PPSSPP Evidence

- **Real cover match (`ppsspp_cover_hit.png`):** `Castlevania Aria of Sorrow Definitive Edition (Tommy Edition) v1.0.png` loaded automatically from `source/roms/gba/covers/` and displayed cleanly inside `124×84` next to the Game Library list.
- **No-cover fallback (`ppsspp_live_win.png`):** Verified live rendering of `NO_COVER.PNG` prior to populating `covers/`.
- **Git hygiene:** `source/roms/`, `source/covers/`, `source/gba_bios.bin`, and `source/dir.ini` remain strictly gitignored.
