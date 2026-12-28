# Portuguese (BR) Language Support Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Spec**: `.specs/features/portuguese-br/spec.md`
**Status**: Pending

---

## Test Coverage Matrix

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| `source/src/message.{h,c}` & `source/src/text/message_ansi.h` | unit | Verifica exatamente `MSG_END` entradas em todos os 5 blocos, zero `NULL`, zero bytes UTF-8 indevidos no PT-BR e paridade de especificadores `printf` com `message[1]` (EN) | `source/src/text/message_ansi.h` | `python` parity check + `gcc -Wall -Wextra -Werror` |
| `source/src/gui.c` (`language_option[5]`, `% 5`, `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE`, `tr()`) | build + runtime | Build PSP Docker sem novos warnings + verificação visual PPSSPP (`480×272`) cobrindo Game Library, `LIBRARY OPTIONS`, `Menu` e `Opcoes do Emulador` | `source/EBOOT.PBP` | `scripts/build-psp.ps1` + PPSSPP |

## Gate Check Commands

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após T1 (tabela de mensagens) | Validador Python de paridade `MSG_END` / `printf` / ASCII |
| Build | Após T2/T3 (integração `gui.c` e validação) | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |

---

## Execution Plan

### Phase 1: Message Table & PT-BR Strings

```
T1
```

### Phase 2: PSP Selector, Auto-Detect & Pixel GBA UI

```
T1 → T2 → T3
```

---

## Task Breakdown

### T1: Expandir `message[5][MSG_END]` e adicionar bloco completo PT-BR ASCII-safe

**What**: Adicionar `MSG_LANG_PTBR` em `source/src/message.h`, atualizar `message[5][MSG_END]` em `message.{h,c}`, incluir `"Portugues (BR)"` nos 4 blocos existentes (`message.c` JP e `message_ansi.h` EN/CHS/CHT) e adicionar o bloco completo de índice `4` (PT-BR ASCII-safe) em `source/src/text/message_ansi.h`.
**Where**: `source/src/text/message_ansi.h`
**Depends on**: None
**Reuses**: Estrutura existente `message[]` e macros `FONT_*_GBK` em `source/src/text/message_ansi.h`
**Requirement**: I18N-01, I18N-02, I18N-03

**Done when**:
- [x] Script de verificação confirma `5` blocos com `MSG_END` itens exatos, zero `NULL`, PT-BR 100% ASCII-safe (preservando apenas símbolos/macros do bloco EN) e paridade exata de especificadores `%` contra `message[1]`

**Tests**: unit
**Gate**: quick
**Commit**: `feat(i18n): adiciona tabela de mensagens Portugues (BR) em message_ansi.h`

---

### T2: Adicionar seletor `5` idiomas, auto-detecção PSP e helper `tr(en, pt)` em `gui.c`

**What**: Atualizar `language_option[5]` e bound `5` em `emulator_options[]`, trocar `% 4` por `% 5` em `load_config_file()`, mapear `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE` para `4` em `load_config_file()` e `menu_default()`, e traduzir rótulos customizados Pixel GBA (topbar, rodapé, `LIBRARY OPTIONS`, painel de detalhes, `Emulator options`, `Speed & Audio`, `Link Cable`, toasts e avisos) via `static inline const char *tr(const char *en, const char *pt)`.
**Where**: `source/src/gui.c`
**Depends on**: T1
**Reuses**: `option_language`, `MSG[MSG_LANG_PTBR]`, `PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE`
**Requirement**: I18N-04, I18N-05, I18N-06, I18N-07, I18N-08

**Done when**:
- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0` e zero novos warnings em `message.c`

**Tests**: build
**Gate**: build
**Commit**: `feat(gui): suporta Portugues (BR) no seletor, auto-deteccao e UI Pixel GBA`

---

### T3: Validar no PPSSPP (`480×272`), rodar verificador e registrar `validation.md`

**What**: Testar `Portugues (BR)` no PPSSPP capturando Game Library, `LIBRARY OPTIONS`, `Menu` principal e `Opcoes do Emulador` (conferindo zero corte/sobreposição e persistência em `tempgba.cfg`), executar verificação independente e gravar `.specs/features/portuguese-br/validation.md`.
**Where**: `.specs/features/portuguese-br/validation.md`
**Depends on**: T2
**Reuses**: `scripts/build-psp.ps1` e ambiente portátil `PPSSPPWindows64.exe`
**Requirement**: I18N-01, I18N-02, I18N-03, I18N-04, I18N-05, I18N-06, I18N-07, I18N-08

**Done when**:
- [ ] `validate_state.py portuguese-br` retorna `0 error(s)` com `Result: PASS`

**Tests**: build
**Gate**: build
**Commit**: `docs(specs): registra validacao do idioma portuguese-br`