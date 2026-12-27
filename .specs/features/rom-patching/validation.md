# ShadowGBA Soft-Patching (IPS / BPS / UPS) — Validation Report

**Spec**: `.specs/features/rom-patching/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| PCH-01 | `source/src/rom_patch.c:83-146` implementa `rom_patch_apply_ips()` com magic `PATCH`, registros normais e RLE, `EOF` e bounds check `max_out_size`. | PASS |
| PCH-02 | `source/src/rom_patch.c:148-256` implementa `rom_patch_apply_bps()` com magic `BPS1`, VLV, 4 ações (`SourceRead`/`TargetRead`/`SourceCopy`/`TargetCopy`) e validação CRC32 (patch/src/dst). | PASS |
| PCH-03 | `source/src/rom_patch.c:258-329` implementa `rom_patch_apply_ups()` com magic `UPS1`, VLV offset, XOR delta e validação CRC32 (patch/src/dst). | PASS |
| PCH-04 | `source/src/rom_patch.c:405-456` e `source/src/memory.c:3593-3611` aplicam `patches/<base>.bps|.ups|.ips` ou arquivo irmão em RAM (`gamepak_file_large == -1`) sem alterar ROM em disco. | PASS |
| PCH-05 | `source/src/rom_patch.c:381` limita patch a `8 MB` e retorna códigos negativos (`ROM_PATCH_ERR_*`) mantendo ROM original intacta. | PASS |

## Verification Runs

- **Host C Unit Test (`test_mgba_pack.c`, `gcc -Wall -Wextra -Werror`)**: `ALL 4 MGBA-PACK TEST GROUPS PASSED (SOLAR, IPS, BPS, UPS)`.
- **Docker PSP Build (`scripts/build-psp.ps1`)**: `rom_patch.c` compilou com zero warnings; `PSP_BUILD_EXIT=0`.
