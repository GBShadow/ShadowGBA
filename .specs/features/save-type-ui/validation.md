# ShadowGBA Save Type UI Display — Validation Report

**Spec**: `.specs/features/save-type-ui/spec.md`
**Verdict**: PASS
**Result**: PASS

---

## Per-Requirement Evidence

| Requirement ID | Evidence | Result |
| --- | --- | --- |
| STUI-01 | `source/src/memory.h:244` declara `void get_backup_type_label(char *out_buf, size_t out_size);`. | PASS |
| STUI-02 | `source/src/gui.c:1861-1868` desenha `Save: <label>` em `submenu_main()` apenas quando `!first_load`. | PASS |
| STUI-03 | `source/src/memory.c:369-387` inclui sufixo `[cfg]` quando `save_type_override != SAVE_OVERRIDE_AUTO`. | PASS |

## Verification Runs

- **Docker PSP Build (`scripts/build-psp.ps1`)**: `PSP_BUILD_EXIT=0` (`source/EBOOT.PBP` gerado).
