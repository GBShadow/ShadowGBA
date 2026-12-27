# ShadowGBA Save Type Override — Validation Report

**Spec**: `.specs/features/save-type-override/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| SAVE-01 | `source/src/memory.c:295-326` implementa `parse_save_type_override()` case-insensitive com trim de `\r`/`\n`/espaços para `auto`, `sram`, `eeprom_512`, `eeprom_8k`, `flash_64k`, `flash_128k`, `none`. | PASS |
| SAVE-02 | `source/src/memory.c:328-368` implementa `apply_save_type_override()` configurando `backup_type`, `eeprom_size`, `flash_size`, `flash_device_id` e `flash_manufacturer_id`; `source/src/memory.c:3556-3559` prioriza override sobre `load_backup_id()`. | PASS |
| SAVE-03 | `source/src/memory.c:3355` reseta `save_type_override = SAVE_OVERRIDE_AUTO` no início de `load_game_config()`. | PASS |
| SAVE-04 | `source/src/memory.c:325` faz fallback para `SAVE_OVERRIDE_AUTO` em valores desconhecidos/nulos, acionando `load_backup_id()`. | PASS |
| SAVE-05 | `source/src/memory.c:371-387` implementa `get_backup_type_label()` com sufixo `[cfg]` quando override está ativo. | PASS |

## Verification Runs

1. **Host C Unit Test (`test_savetype.c`, `gcc -Wall -Wextra -Werror`)**: `ALL 10 SAVE-TYPE TEST CASES PASSED`.
2. **Docker PSP Build (`scripts/build-psp.ps1`)**: `PSP_BUILD_EXIT=0`, `source/EBOOT.PBP` gerado (`TempGBA.prx`: 5,583,952 bytes).
