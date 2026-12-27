# ShadowGBA Video GU & Cache Optimization Tasks

## Execution Protocol (MANDATORY -- do not skip)

Implement these tasks with the `spec-driven` skill: **activate it by name and follow its Execute flow and Critical Rules.**

---

**Design**: `.specs/features/video-gu-optimization/design.md`
**Status**: In Progress

---

## Test Coverage Matrix

> Generated from codebase (`source/src/video.c`, `scripts/build-psp.ps1`) and spec - confirm before Execute.

| Code Layer | Required Test Type | Coverage Expectation | Location Pattern | Run Command |
| --- | --- | --- | --- | --- |
| Video GU / Cache (`source/src/video.c`) | none | Build gate Docker + teste visual no PPSSPP em todos os 6 modos de escala, menu, overlay e saída | `source/src/video.c` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Validation Report | none | Evidência `file:line` + `validate_state.py video-gu-optimization` | `.specs/features/video-gu-optimization/validation.md` | `python <skill-dir>/scripts/validate_state.py video-gu-optimization` |

## Gate Check Commands

> Generated from codebase - confirm before Execute.

| Gate Level | When to Use | Command |
| --- | --- | --- |
| Quick | Após alteração em `source/src/video.c` | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` |
| Full | Ao final da feature | `powershell -ExecutionPolicy Bypass -File scripts/build-psp.ps1` + teste visual PPSSPP + `validate_state.py video-gu-optimization` |

---

## Execution Plan

### Phase 1: Writeback Range & Deferred GU Sync

```
T1 → T2 → T3
```

---

## Task Breakdown

### T1: Implementar `video_gu_sync_if_pending()` e writeback seletivo em `video.c`

**What**: Adicionar `GBA_TEXTURE_WRITEBACK_BYTES`, `gu_pending_sync` e `video_gu_sync_if_pending()`; trocar `sceKernelDcacheWritebackAll()` por `sceKernelDcacheWritebackRange(screen_texture, GBA_TEXTURE_WRITEBACK_BYTES)` em `bitbilt_gu()` e `bitbilt_sw()`; diferir `sceGuSync` em `bitbilt_gu()`; e sincronizar em todos os entrypoints `GU_DIRECT`, `flip_screen_cpu()` e `video_term()`.
**Where**: `source/src/video.c`
**Depends on**: None
**Reuses**: `GBA_LINE_SIZE`, `GBA_SCREEN_HEIGHT`, `screen_texture`
**Requirement**: VID-01, VID-02, VID-03, VID-04, VID-05

**Done when**:
- [x] `bitbilt_gu()` e `bitbilt_sw()` não chamam mais `sceKernelDcacheWritebackAll()`
- [x] `bitbilt_gu()` define `gu_pending_sync = 1` sem `sceGuSync(0, GU_SYNC_FINISH)` inline
- [x] Todos os entrypoints `GU_DIRECT`, `flip_screen_cpu()` e `video_term()` chamam `video_gu_sync_if_pending()`
- [x] `scripts/build-psp.ps1` passa com exit code `0` sem novos warnings em `video.c`

**Tests**: none
**Gate**: quick
**Commit**: `perf(video): usa writeback range e sceGuSync diferido em bitbilt_gu`

---

### T2: Validar visualmente os 6 modos de escala, menu e saída no PPSSPP

**What**: Executar ROM no PPSSPP percorrendo `SCALED_NONE`, `SCALED_X15_GU`, `SCALED_X15_SW`, `SCALED_USER`, `SCALED_FIT_GU` e `SCALED_FULL_16_9`, alternando menu/overlay/volume e encerramento.
**Where**: `source/src/video.c`
**Depends on**: T1
**Reuses**: `scripts/build-psp.ps1`
**Requirement**: VID-01, VID-02, VID-03, VID-04, VID-05

**Done when**:
- [ ] Zero tearing, flicker, lixo de VRAM ou travamento em todos os 6 modos e na abertura do menu

**Tests**: none
**Gate**: full
**Commit**: `test(video): valida fidelidade visual com writeback range e sync diferido`

---

### T3: Registrar relatório de validação

**What**: Preencher `.specs/features/video-gu-optimization/validation.md` com veredicto `PASS` e evidências `file:line`.
**Where**: `.specs/features/video-gu-optimization/validation.md`
**Depends on**: T2
**Reuses**: `validate_state.py`
**Requirement**: VID-01, VID-02, VID-03, VID-04, VID-05

**Done when**:
- [ ] `validate_state.py video-gu-optimization` retorna `0 error(s)`

**Tests**: none
**Gate**: full
**Commit**: `docs(spec): registra validacao de video-gu-optimization`

---

## Task Granularity Check

| Task | Scope | Status |
| --- | --- | --- |
| T1: Writeback range + `gu_pending_sync` | 1 arquivo (`video.c`) | ✅ Granular |
| T2: Validação visual PPSSPP | 1 validação focalizada | ✅ Granular |
| T3: `validation.md` | 1 artefato | ✅ Granular |

## Diagram-Definition Cross-Check

| Task | Depends On (task body) | Diagram Shows | Status |
| --- | --- | --- | --- |
| T1 | None | raiz | ✅ Match |
| T2 | T1 | T1 → T2 | ✅ Match |
| T3 | T2 | T2 → T3 | ✅ Match |

## Test Co-location Validation

| Task | Code Layer Created/Modified | Matrix Requires | Task Says | Status |
| --- | --- | --- | --- | --- |
| T1 | Video GU / Cache (`video.c`) | none | none | ✅ OK |
| T2 | Video GU / Cache (`video.c`) | none | none | ✅ OK |
| T3 | Validation Report | none | none | ✅ OK |
