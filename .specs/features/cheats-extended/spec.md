# ShadowGBA Extended Cheats Support Specification

## Problem Statement

O documento original `documents/cheats_jp.txt` registra diversas limitações explícitas do motor de cheats em `source/src/cheats.c` e `source/src/cheats.h`: nomes de cheat truncados em `24` bytes (`CHEAT_NAME_LENGTH = 25`, ~5 caracteres full-width em UTF-8), condicionais `D`/`E` suportando apenas igualdade (`=`), ausência de `DEADFACE` (troca de seed de criptografia), códigos `8a*` (ativação por botão) ignorados e falta de suporte a códigos condicionais `IF` em GameShark v3 / PAR v3.

## Goals

- [ ] Expandir `CHEAT_NAME_LENGTH` para exibir e armazenar nomes UTF-8N/ANSI completos sem truncamento agressivo.
- [ ] Completar os comparadores condicionais (`=`, `!=`, `<=`, `>=`) nos opcodes `0xD` e `0xE` de `process_cheat_gs1()`.
- [ ] Implementar troca de seed `DEADFACE` (`decrypt_gsa_code` / seeds dinâmicos por cheat) para códigos GS v1/v2/v3 criptografados.
- [ ] Ignorar/limitar linhas inválidas de forma segura sem buffer overflow em `cheats[].cheat_codes[256]`.
- [ ] Suportar ativação por botão em `0x8` (GS button) mapeado a uma combinação de botão do PSP ou flag configurável (fase P2).

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Editor de cheats in-game | Alto custo de UI no PSP; arquivos `.cht` continuam sendo editados no PC. |
| Slow motion (`80F00000`) | Requer alteração no loop de timing principal do emulador com baixo uso prático. |
| Hook routines (`0x0F` / master codes) | Não necessários em emulação (como documentado em `cheats_jp.txt`). |
| Busca/scanner de memória (Cheat Engine) | Fora do escopo; foco em completar a especificação de `cheats_jp.txt`. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Novo tamanho de `CHEAT_NAME_LENGTH` | `64` bytes (até 63 chars ASCII ou ~21 chars UTF-8 3-byte). | Resolve a nota `test8.7以降で拡張予定` sem desperdiçar RAM no PSP (`40 * 64 = 2.5 KB`). | y |
| Comparações nos opcodes `0xD` e `0xE` | `0`: `==`, `1`: `!=`, `2`: `<=` (unsigned u16), `3`: `>=` (unsigned u16). | Segue exatamente a especificação de `documents/cheats_jp.txt`. | y |
| Escopo da seed `DEADFACE` | Resetar para a seed padrão no início de cada bloco de cheat em `add_cheats()` e aplicar `DEADFACE` apenas às linhas seguintes do mesmo bloco. | Evita que um cheat com `DEADFACE` corrompa a descriptografia de cheats subsequentes. | y |
| Limite de linhas por cheat | `MAX_CHEAT_LINES = 128` (256 `u32` em `cheat_codes[256]`). | Previne buffer overflow quando um arquivo `.cht` tem mais de 128 linhas no mesmo cheat. | y |
| Código `0x8a*` (GS button) | Verificar se o botão físico atribuído (ex.: `PSP_CTRL_LTRIGGER + PSP_CTRL_RTRIGGER` ou trigger dedicado) está pressionado antes de aplicar a escrita. | Permite usar códigos de botão sem precisar de hardware físico de PAR/GS. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** `add_cheats()` deve verificar `num_cheat_lines < 128` antes de gravar em `cheat_code_ptr[0..1]`, checar `name_ptr != NULL` antes de `strncpy()`, e validar `sscanf(current_line, "%08x %08x", ...) == 2` para ignorar linhas malformadas ou comentários.
- **Failure / partial-failure states:** Linhas inválidas ou truncadas são puladas sem corromper `cheats[]`; saltos condicionais (`skip`) em `0xD`/`0xE` verificam `i + skip < cheat->num_cheat_lines` para nunca ler fora de `cheat_codes[256]`.
- **State-transition integrity:** O estado de `cheat_active` e a ordem de execução permanecem idênticos para arquivos `.cht` legados que já funcionam hoje.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `external-dependency failure`, `concurrency / ordering`, `observability`, `data lifecycle`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-user state.

---

## User Stories

### P1: Nomes UTF-8/ANSI Maiores e Parser Seguro ⭐ MVP

**User Story**: As a PSP player using `.cht` files, I want longer cheat names and safe parsing so that cheats are readable and malformed `.cht` files cannot overflow memory.

**Why P1**: Resolve a pendência documentada de `code_name` e elimina riscos de memória (`NULL` deref em `name_ptr` e overflow em `cheat_codes[256]`).

**Acceptance Criteria**:

1. `CHEAT_NAME_LENGTH` in `source/src/cheats.h` SHALL be increased to `64` bytes while preserving null termination on every loaded cheat name. <!-- ubiquitous -->
2. IF a cheat header line in `add_cheats()` has no space separator (`name_ptr == NULL`) THEN the parser SHALL skip copying the name safely instead of calling `strncpy()` with `NULL`. <!-- unwanted-behavior -->
3. IF a cheat block contains more than `128` code lines THEN `add_cheats()` SHALL ignore excess lines so `cheats[n].cheat_codes[256]` is never overwritten out of bounds. <!-- unwanted-behavior -->
4. IF a line inside a cheat block does not parse two 32-bit hex values (`sscanf(...) != 2`) THEN `add_cheats()` SHALL skip that line without incrementing `num_cheat_lines`. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror`) alimentando `add_cheats()` com nome longo (50 chars), header sem espaço, linha lixo e bloco com 150 linhas.

---

### P1: Condicionais Completos (`0xD` / `0xE`) e `DEADFACE` ⭐ MVP

**User Story**: As a PSP player, I want `!=`, `<=`, `>=` conditional cheats and `DEADFACE` seed codes to work so that GameShark/Action Replay codes from standard databases execute accurately.

**Why P1**: Completa os opcodes explicitamente marcados como `現在未対応` em `documents/cheats_jp.txt`.

**Acceptance Criteria**:

1. WHEN `process_cheat_gs1()` executes opcode `0xD` THEN it SHALL evaluate condition `(value >> 16) & 0x0F` as `0: ==`, `1: !=`, `2: <=`, `3: >=` against `read_memory16(address)` and skip the next line only when false. <!-- event-driven -->
2. WHEN `process_cheat_gs1()` executes opcode `0xE` THEN it SHALL evaluate condition `(value >> 28) & 0x0F` as `0: ==`, `1: !=`, `2: <=`, `3: >=` against `read_memory16(value & 0x0FFFFFFF)` and skip `skip = (address >> 16) & 0xFF` lines bounded by `num_cheat_lines` when false. <!-- event-driven -->
3. WHEN `add_cheats()` reads an encrypted GS v1/v2 or v3 line equal to `DEADFACE 0000xxxx` THEN it SHALL update the active seed for subsequent lines of that same cheat block and reset to default seeds for the next cheat block. <!-- event-driven -->

**Independent Test**: Teste unitário C com fake `read_memory16`/`write_memory*` cobrindo os 4 comparadores de `0xD` e `0xE`, além de skip limitado ao fim do bloco.

---

### P2: Códigos GS Button (`0x8a*`) e Condicionais Básicos GS v3 (`IF`)

**User Story**: As a PSP player, I want button-activated codes (`8a1`/`8a2`/`8a4`) and basic v3 `IF` conditionals to execute so that trigger-based cheats work on PSP.

**Why P2**: Melhora compatibilidade com códigos avançados sem bloquear o MVP P1.

**Acceptance Criteria**:

1. WHEN `process_cheat_gs1()` executes opcode `0x8` with sub-op `0xA` (`8a1`/`8a2`/`8a4`) THEN it SHALL write 1/2/4 bytes to the target address only while the PSP cheat-trigger button state is active. <!-- event-driven -->
2. WHEN `process_cheat_gs3()` encounters a documented v3 conditional (`IF` code with `00000000` / comparison mask) THEN it SHALL skip the guarded lines when the condition evaluates false, bounded by `num_cheat_lines`. <!-- event-driven -->

**Independent Test**: Teste unitário C simulando botão ativo vs. inativo para `8a1`/`8a2`/`8a4` e skip condicional em `process_cheat_gs3()`.

---

## Edge Cases

- IF a conditional `0xD` or `0xE` is the last line of a cheat block THEN skipping SHALL clamp safely at `num_cheat_lines` without out-of-bounds reads.
- WHEN `DEADFACE` appears with an encrypted cheat using `direct_v1` or `direct_v3` THEN it SHALL be ignored because direct codes are already unencrypted.
- IF a cheat name exceeds `63` bytes (e.g., UTF-8 multi-byte string) THEN truncation SHALL still null-terminate cleanly without crashing the menu renderer.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| CHT-01 | P1: Nomes UTF-8/ANSI e Parser Seguro | Design | Pending |
| CHT-02 | P1: Nomes UTF-8/ANSI e Parser Seguro | Design | Pending |
| CHT-03 | P1: Nomes UTF-8/ANSI e Parser Seguro | Design | Pending |
| CHT-04 | P1: Nomes UTF-8/ANSI e Parser Seguro | Design | Pending |
| CHT-05 | P1: Condicionais `0xD`/`0xE` e `DEADFACE` | Design | Pending |
| CHT-06 | P1: Condicionais `0xD`/`0xE` e `DEADFACE` | Design | Pending |
| CHT-07 | P1: Condicionais `0xD`/`0xE` e `DEADFACE` | Design | Pending |
| CHT-08 | P2: GS Button `0x8a*` e v3 `IF` | - | Pending |
| CHT-09 | P2: GS Button `0x8a*` e v3 `IF` | - | Pending |

**Coverage:** 9 total, 0 mapped to tasks, 9 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Cheat Types & Limits (`source/src/cheats.h`) | CHT-01, CHT-03 |
| Cheat Loader (`add_cheats` / `decrypt_gsa_code` em `source/src/cheats.c`) | CHT-02, CHT-03, CHT-04, CHT-07 |
| Cheat Runtime (`process_cheat_gs1` / `process_cheat_gs3` em `source/src/cheats.c`) | CHT-05, CHT-06, CHT-08, CHT-09 |

---

## Success Criteria

- [ ] Teste unitário C em host compila com `gcc -Wall -Wextra -Werror` e valida parser seguro, `0xD`/`0xE`, `DEADFACE`, `0x8a*` e limites de array.
- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] Arquivos `.cht` existentes continuam carregando e ativando normalmente.
