# ShadowGBA Extended Cheats Support — Validation Report

**Spec**: `.specs/features/cheats-extended/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| CHT-01 | `source/src/cheats.h:24` amplia `CHEAT_NAME_LENGTH` para `64`; `source/src/gui.c:1157` amplia `cheat_format_str[MAX_CHEATS][128]`. | PASS |
| CHT-02 | `source/src/cheats.c:156-163` verifica `name_ptr != NULL` antes de `strncpy()`. | PASS |
| CHT-03 | `source/src/cheats.h:25,42` define `MAX_CHEAT_LINES 128`; `source/src/cheats.c:205-208` ignora linhas excedentes. | PASS |
| CHT-04 | `source/src/cheats.c:186-189` valida `sscanf(current_line, "%08x %08x", &address, &value) != 2`. | PASS |
| CHT-05 | `source/src/cheats.c:294-306` implementa comparadores `0..3` (`==`, `!=`, `<=`, `>=`) em `0xD` com skip limitado. | PASS |
| CHT-06 | `source/src/cheats.c:309-321` implementa comparadores `0..3` e `skip = (address >> 16) & 0xFF` limitado em `0xE`. | PASS |
| CHT-07 | `source/src/cheats.c:48-55` e `source/src/cheats.c:194-200` resetam `active_seeds` por bloco e aplicam `0xDEADFACE`. | PASS |
| CHT-08 | `source/src/cheats.c:274-292` implementa `0x8a1`/`8a2`/`8a4` condicionados a `get_pad_input(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)`. | PASS |
| CHT-09 | `source/src/cheats.c:398-413` adiciona condicionais `0xD`/`0xE` com skip limitado em `process_cheat_gs3()`. | PASS |

## Verification Runs

1. **Host C Unit Test (`test_cheats.c`, `gcc -Wall -Wextra -Werror`)**: `ALL 7 CHEATS TEST GROUPS PASSED`.
2. **Docker PSP Build (`scripts/build-psp.ps1`)**: `PSP_BUILD_EXIT=0`, `source/EBOOT.PBP` gerado (`TempGBA.prx`: 5,583,952 bytes).
