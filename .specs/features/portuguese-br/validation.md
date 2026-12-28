# Portuguese (BR) Language Support Validation

**Date**: 2026-12-28 (Round 2 re-verification)
**Spec**: `.specs/features/portuguese-br/spec.md`
**Diff range**: `51f2336..2c4bf63` (`fc72f14`, `f2b16e6`, `2c4bf63`)
**Verifier**: independent sub-agent (`author != verifier`)
**Result**: PASS

---

## Task Completion

| Task | Status | Notes |
| --- | --- | --- |
| T1 | ✅ Done | `message.h`, `message.c`, `message_ansi.h` pass parity, encoding, byte-preservation, and `gcc -Wall -Wextra -Werror` checks |
| T2 | ✅ Done | Round 1 Gaps #1–#4 closed in `2c4bf63`; unused static arrays removed with zero dangling references |
| T3 | ✅ Done | Refreshed PPSSPP `480×272` screenshots confirm `28/12/2026 SEG 1:13`, `Filtro LCD: Desl.`, `Retroceder: Desl.`, `Auto-salvar: Desl.`, clean spacing/topbars, zero clipping or broken glyphs |

---

## Round 1 Gap Resolution (`2c4bf63`)

| Round 1 Gap | Status | Verification Evidence |
| --- | --- | --- |
| #1 `Rewind: %s` / `Auto-save: %s` untranslated | ✅ Fixed | `source/src/gui.c:2712` (`tr("Rewind: %s", "Retroceder: %s")`), `source/src/gui.c:2730` (`tr("Auto-save: %s", "Auto-salvar: %s")`); confirmed live in `ppsspp_ptbr_emu_options.png` |
| #2 Library detail panel fallback branch untranslated | ✅ Fixed | `source/src/gui.c:1405-1410` (`"Tipo: Pasta"` / `"Tipo: ROM GBA"`, `"Pasta:"`, `"O: Abrir pasta"` / `"O: Abrir jogo"`, `"L/R: Trocar ROM/Pasta"`; `dir_buf` shifted to `+54` with `truncate_label(..., 28)`) |
| #3 `SEARCH GAMES` modal & `OVERWRITE?` dialog untranslated | ✅ Fixed | `source/src/gui.c:762` (`"BUSCAR JOGOS"`), `790` (`"O: Digitar/OK  X: Canc."`); `source/src/gui.c:2107-2115` (`"SOBRESCREVER?"`, `"Slot %d ja possui um save salvo."`, `"Sobrescrever com o estado atual?"`, `"Canc. (X)"`, `"Salvar (O)"`) |
| #4 Option value arrays left in English | ✅ Fixed | `source/src/gui.c:1802-1843` (`bios_mode_options`, `rewind_options`, `link_log_options`, `lcd_filter_disp`, `autosave_disp`, `save_type_disp`); old static `save_type_options`, `lcd_filter_options`, `autosave_options` deleted (0 remaining references in `source/src/*.{c,h}`); confirmed live as `Filtro LCD: Desl.`, `Retroceder: Desl.`, `Auto-salvar: Desl.` |

---

## Spec-Anchored Acceptance Criteria

| Requirement / Criterion | Spec-defined outcome | `file:line` + assertion / evidence | Result |
| --- | --- | --- | --- |
| **I18N-01**: `message.h` declares `MSG_LANG_PTBR` after `MSG_LANG_CHT` and `message[5][MSG_END]` | `MSG_LANG_PTBR` immediately after `MSG_LANG_CHT`; `extern const char *message[5][MSG_END];` | `source/src/message.h:219` (`MSG_LANG_PTBR,`), `source/src/message.h:258` (`extern const char *message[5][MSG_END];`) | ✅ PASS |
| **I18N-02**: `message_ansi.h` defines `"Portugues (BR)"` in all blocks and complete index-`4` PT-BR block (ASCII-safe, matching `printf` specifiers except zero-padded `%02d/%02d/%04d` per `I18N-09`) | 5 blocks × 180 entries, 0 `NULL`, 0 unexpected empty slots, zero disallowed non-ASCII chars, exact `printf` & macro parity with EN (with `I18N-09` zero-pad exception) | `source/src/text/message_ansi.h:478-479` (EN), `1026-1027` (CHS), `1574-1575` (CHT), `2121-2122` (PT-BR), `1644-2191` (PT-BR block), `1661` (`"%02d/%02d/%04d %-3s %2d:%02d"`), `1835` (`"%02d/%02d/%04d %-3s %2d:%02d:%02d"`); parity script: `MSG_END=180`, `blocks=[180,180,180,180,180]`, `errors=0` | ✅ PASS |
| **I18N-03**: `message.c` initializes `message[5][MSG_END]` and adds `MSG_LANG_PTBR` to JP block without corrupting Shift-JIS | `const char *message[5][MSG_END] =`, JP `MSG_LANG_PTBR` = `"Portugues (BR)"`, strict `shift_jis` valid | `source/src/message.c:24` (`message[5][MSG_END]`), `source/src/message.c:503-504` (`"Portugues (BR)"`); strict `shift_jis` decode OK (`11578` bytes); LF-normalized byte delta vs `51f2336`: `exact=True (+44 LF bytes)` | ✅ PASS |
| **I18N-04**: `language_option[]` has 5 entries ending in `MSG[MSG_LANG_PTBR]`, bound is `5` | 5-element array + `STRING_SELECTION_ACTION_OPTION` bound `5` | `source/src/gui.c:1855-1862` (5 entries ending with `MSG[MSG_LANG_PTBR]` at line `1861`), `source/src/gui.c:2732` (bound `5`) | ✅ PASS |
| **I18N-05**: `load_config_file()` clamps `option_language` with `% 5`, keeping `GPSP_CONFIG_NUM = 41` | `file_options[14] % 5`; `GPSP_CONFIG_NUM` = `41`; legacy sizes `31/32/40/41` kept | `source/src/gui.c:30` (`(25 + 16)` = `41`), `source/src/gui.c:3466` (`file_options[14] = option_language`), `source/src/gui.c:3580-3583` (41/40/32/31 words), `source/src/gui.c:3605` (`option_language = file_options[14] % 5;`) | ✅ PASS |
| **I18N-06**: `load_config_file()` (no config) and `menu_default()` map `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` to `4` | Both functions set `option_language = LANG_PTBR` (`4`) | `source/src/gui.c:2402-2403` (`menu_default()`), `source/src/gui.c:3669-3670` (`load_config_file()` fallback); `source/src/gui.c:322` (`#define LANG_PTBR (4)`) | ✅ PASS |
| **I18N-07**: `tr(en, pt)` helper returns `pt` iff `option_language == 4` | `static inline const char *tr(const char *en, const char *pt)` | `source/src/gui.c:324-327` (`return (option_language == LANG_PTBR) ? pt : en;`) | ✅ PASS |
| **I18N-08**: Custom Pixel GBA UI labels, modals (`LIBRARY OPTIONS`, `SEARCH GAMES`, `OVERWRITE?`), detail panel (with/without metadata), custom menus & option values (`Desl.`, `Externa`, `Nenhum`, `Detalhado`), and toasts render in ASCII-safe PT-BR without clipping/overlap on `480×272` | All user-facing Pixel GBA labels/dialogs/option arrays translated via `tr()`; clean layout | `source/src/gui.c:762,790` (`BUSCAR JOGOS`), `1405-1410` (fallback detail panel), `1802-1843` (`bios_mode_options`, `rewind_options`, `link_log_options`, `lcd_filter_disp`, `autosave_disp`, `save_type_disp`), `2107-2115` (`SOBRESCREVER?`), `2708,2712,2722,2730,2734,2736,2828`; confirmed visually in all 4 PPSSPP PNGs | ✅ PASS |
| **I18N-09**: PT-BR timestamps and empty savestate placeholders force `DD/MM/YYYY` zero-padded (`%02d/%02d/%04d`) regardless of PSP `date_format`; other languages keep PSP `date_format` | `eff_fmt = (option_language == LANG_PTBR) ? 2 : date_format` in both call sites + zero-padded PT-BR formats | `source/src/gui.c:1655-1656` (empty savestate placeholder), `source/src/gui.c:3366-3377` (`get_timestamp_string()` `case 2: DATE_FORMAT_DDMMYYYY`), `source/src/text/message_ansi.h:1661` (`"%02d/%02d/%04d %-3s %2d:%02d"`), `1835` (`"%02d/%02d/%04d %-3s %2d:%02d:%02d"`); screenshot filenames (`gui.c:3832`) also follow `DD_MM_YYYY`; visually confirmed as `28/12/2026 SEG 1:13` in all 4 PPSSPP PNGs | ✅ PASS |

**Status**: ✅ 9/9 requirements PASS.

---

## File Encoding & Byte-Safety Verification

| File | Encoding Check | Result |
| --- | --- | --- |
| `source/src/message.c` | Strict `shift_jis` decode OK (`11578` bytes) + exact LF-normalized byte delta vs `51f2336` (`exact=True`, `+44` bytes) | ✅ PASS |
| `source/src/message.h` | Strict `utf-8` decode OK (`5191` bytes) | ✅ PASS |
| `source/src/text/message_ansi.h` | Strict `utf-8` decode OK (`42435` bytes); only 2 lines changed in `2c4bf63` (`1661`, `1835`) | ✅ PASS |
| `source/src/gui.c` | Strict `utf-8` decode OK (`132791` bytes) | ✅ PASS |

---

## Discrimination Sensor

Independent Python parity/safety validator run against an isolated temp copy (`%TEMP%\verify_ptbr_r2`, deleted after run).

| Mutation | Target | Description | Killed? |
| --- | --- | --- | --- |
| M1 | `message_ansi.h` (PT-BR `MSG_MAIN_MENU_11`) | Injected accented UTF-8 `'ã'` (`"Sair do Não ShadowGBA"`) | ✅ Killed (`disallowed U+00E3 ('ã')`) |
| M2 | `message_ansi.h` (PT-BR `MSG_OPTION_MENU_0`) | Dropped `%s` specifier (`"Modo de tela   : "`) | ✅ Killed (`printf mismatch PT=[] EN=['%s']`) |
| M3 | `message_ansi.h` (PT-BR `MSG_MENU_DATE_FMT_1`) | Dropped time/weekday specifiers (`"%02d/%02d/%04d"`) | ✅ Killed (`printf mismatch` against `I18N-09` contract) |
| M4 | `message_ansi.h` (PT-BR block) | Dropped 1 entry (`MSG_BLANK`) | ✅ Killed (`Block PTBR len=179 != 180`) |

**Sensor depth**: lightweight (4 targeted behavior-level mutations, all killed specifically by their own check).
**Sensor outcome**: 4/4 killed ✅

---

## Gate Check

- **Host parity check (Python)**: `MSG_END=180, blocks=[180, 180, 180, 180, 180], errors=0`.
- **Host compile & runtime check (`gcc -Wall -Wextra -Werror` on isolated copy with stub `common.h`)**: `gccExit=0 runExit=0`; output: `OK: 5 x 180; fmt1=%02d/%02d/%04d %-3s %2d:%02d; state_fmt1=%02d/%02d/%04d %-3s %2d:%02d:%02d`.
- **PSP artifact check**: `source/EBOOT.PBP` exists (`5805774` bytes, timestamp `28/12/2026 01:12:56`, ignored via `.gitignore:9:*.PBP`). `scripts/build-psp.ps1` was NOT re-run by the read-only verifier to avoid regenerating workspace artifacts.
- **Dead-reference check**: 0 remaining references to removed `save_type_options`, `lcd_filter_options`, or `autosave_options` across `source/src/*.{c,h}`.

---

## Visual Screenshot Inspection (`480×272` PPSSPP)

| Screenshot | Layout / Clipping / Glyphs | Language & Date Format |
| --- | --- | --- |
| `ppsspp_ptbr_library.png` | Clean: zero clipping, overlap, or broken glyphs. `ShadowGBA` / `Biblioteca`, `Jogado: 1h 05m`, `Tipo: ROM GBA`, footer `[O] Abrir  [X] Voltar  [^] Pasta  [□] Opcoes  3 itens`. | ✅ `28/12/2026 SEG 1:13` (`DD/MM/YYYY`), complete PT-BR |
| `ppsspp_ptbr_lib_options.png` | Clean: `OPCOES DA BIBLIOTECA` modal fits with clean borders (`Visao: Todos`, `Favorito: Remover [*]`, `Genero: Todos`, `Ano: Todos`, `Buscar: (nenhum)`, `Limpar filtros`, `Fechar`), footer `[O] Editar  [X] Voltar  ^v Navegar`. | ✅ `28/12/2026 SEG 1:13`, complete PT-BR |
| `ppsspp_ptbr_main_menu.png` | Clean: all 17 entries inside `PIXEL_LIST_W`, right preview `Nenhum jogo aberto`, footer `[O] Selec.  [X] Fechar ^v Navegar`. | ✅ `28/12/2026 SEG 1:13`, `Retroceder 1x` now matches `Retroceder: Desl.` |
| `ppsspp_ptbr_emu_options.png` | Clean: zero clipping, overlap, or broken glyphs; `Opcoes do Emulador`, `Idioma         : Portugues (BR)`, `Retroceder: Desl.`, `Auto-salvar: Desl.`, `Filtro LCD: Desl.` fit comfortably inside `PIXEL_LIST_W`. | ✅ `28/12/2026 SEG 1:13`, all visible labels & values in PT-BR |

---

## Edge Cases

- [x] Legacy `tempgba.cfg` (`31`, `32`, `40`, `41` words) accepted without layout change (`source/src/gui.c:30`, `3580-3583`); `file_options[14] >= 5` safely clamped by `% 5` (`source/src/gui.c:3605`).
- [x] `MSG_LANG_PTBR` renders `"Portugues (BR)"` in all 5 blocks (`JP`, `EN`, `CHS`, `CHT`, `PTBR`).
- [x] Footer abbreviations (`Selec.`, `Conf.`, `Canc.`, `Config.`) fit cleanly without clipping on `480×272`.
- [x] PT-BR dates render `DD/MM/YYYY` zero-padded regardless of PSP `date_format`; other languages still use `date_format` (`source/src/gui.c:1655`, `3366`).
- [x] `mh_print.c:69-89` only renders `0x20..0x7E`, `0xA1..0xDF`, and `0xF0..0xFD` icons; PT-BR strings contain zero accented UTF-8 letters.

---

## Code Quality

| Principle | Status | Notes |
| --- | --- | --- |
| Minimum code | ✅ | Inline `tr(en, pt)` helper; removed dead static option arrays |
| Surgical changes | ✅ | `2c4bf63` touches only `gui.c`, `message_ansi.h`, and `spec.md` |
| No scope creep | ✅ | Only requested `I18N-09` date fix + Round 1 gaps |
| Matches patterns | ✅ | Reuses `MSG[]`, `option_language`, `LANG_PTBR`, `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` |
| Spec-anchored outcome check | ✅ | 9/9 ACs match spec-defined outcomes |
| Documented guidelines followed | ✅ | ASCII-safe PT-BR constraint enforced; `none - strong defaults applied` |

---

## Non-Blocking Cosmetic / Follow-Up Notes

1. `source/src/gui.c:2201`: `"Retroceder off no Ad-Hoc"` still uses `"off"` (minor; could become `"desl."` in a future polish pass).
2. `source/src/gui.c:1829-1833`: uses `if (option_language != LANG_PTBR) lcd_filter_disp[5] = "Scan+Color";` instead of `tr("Scan+Color", "Scan+Cor")` — functionally identical.
3. Live language switch inside `Emulator options` when no game is loaded (`first_load == 1`) updates `MSG[]` immediately, while `menu()`-local `tr()` arrays re-evaluate on next menu entry (pre-existing C initializer behavior).
4. `BUSCAR JOGOS`, `SOBRESCREVER?`, and the library folder/no-metadata fallback panel were verified by code inspection (not pictured in the 4 PPSSPP screenshots).

---

## Requirement Traceability Update

| Requirement | Previous Status | New Status |
| --- | --- | --- |
| I18N-01 | Done | ✅ Verified |
| I18N-02 | Done | ✅ Verified |
| I18N-03 | Done | ✅ Verified |
| I18N-04 | Done | ✅ Verified |
| I18N-05 | Done | ✅ Verified |
| I18N-06 | Done | ✅ Verified |
| I18N-07 | Done | ✅ Verified |
| I18N-08 | Needs Fix | ✅ Verified |
| I18N-09 | Done | ✅ Verified |

---

## Summary

**Overall**: ✅ Ready (`Result: PASS`)

**Spec-anchored check**: 9/9 ACs PASS (`I18N-01..I18N-09`)
**Sensor**: 4/4 mutations killed
**Gate**: Python parity `0 errors` (`5 × 180`), `gcc -Wall -Wextra -Werror` exit `0` / run exit `0`, visual screenshots confirm `28/12/2026 SEG 1:13`, `Filtro LCD: Desl.`, `Retroceder: Desl.`, `Auto-salvar: Desl.` with zero clipping, overlap, or broken glyphs.

**Next steps**: Close `portuguese-br` (no blocking gaps remaining).
