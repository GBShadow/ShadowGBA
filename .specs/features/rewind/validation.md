# ShadowGBA Optional Rewind — Validation Report

**Spec**: `.specs/features/rewind/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| RWD-01 | `source/src/rewind.c:99-127` aloca pool fixo (padrão `2 MB`, teto `4 MB`, máx. `12..16` slots) e libera alocações parciais em OOM. | PASS |
| RWD-02 | `source/src/rewind.c:159-203` comprime com `zlib` (`Z_BEST_SPEED`), faz evict do slot mais antigo por bytes/slots e mantém ordem LIFO. | PASS |
| RWD-03 | `source/src/rewind.c:205-254` descomprime o topo com validação exata de `decoded_len == top.raw_len`. | PASS |
| RWD-04 | `source/src/rewind.c:146-152`, `source/src/memory.c:3718`, `source/src/main.c:873` limpam buffer ao dar reset / `load_state()`. | PASS |
| RWD-05 | `source/src/rewind.c:177-186,236-245` retornam `REWIND_ERR_*` sem corromper slots remanescentes. | PASS |
| RWD-06 | `source/src/gui.c:2050` expõe `Rewind: Off / 1s / 2s` (padrão `Off`). | PASS |
| RWD-07 | `source/src/gui.c:356-380` captura snapshot a cada `60`/`120` frames via `memory_capture_raw_savestate()` (`source/src/memory.c:3775-3784`). | PASS |
| RWD-08 | `source/src/gui.c:344-354,1625-1645,2190` oferece `Rewind step` e atalho `L + Select` chamando `memory_restore_raw_savestate()` (`source/src/memory.c:3786-3800`). | PASS |
| RWD-09 | `source/src/gui.c:347,359` bloqueiam captura e restore quando `adhoc_link_is_connected()` é verdadeiro. | PASS |

## Verification Runs

- **Host C Unit Test (`test_rewind.c`, `gcc -Wall -Wextra -Werror`)**: `ALL REWIND TEST GROUPS PASSED`.
- **Docker PSP Build (`scripts/build-psp.ps1`)**: `rewind.c` compilou com **zero warnings**; `PSP_BUILD_EXIT=0` (`source/EBOOT.PBP` gerado).
