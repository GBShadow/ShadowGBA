# ShadowGBA Scraper Enhancements Validation

**Date**: 2026-12-28 (Round 4 final verification)
**Spec**: `.specs/features/scraper-enhancements/spec.md`
**Diff range**: Working tree vs `HEAD` (`bbf7037`) scoped to `tools/scraper/`
**Verifier**: independent sub-agent (author ≠ verifier)
**Result**: PASS

---

## Task Completion

| Task | Status | Notes |
| ---- | ------ | ----- |
| T1 | ✅ Done | `libretro.test.ts` asserts strict `Named_Boxarts` → `Named_Titles` order, Boxarts short-circuit, `Named_Snaps` fallback, and all-404 `null`. |
| T2 | ✅ Done | `BodyTooLargeError` returns `400`; `server.test.ts` kills M1, M2, M3 and covers BOM/CRLF, `#`/`;`, `OnlyComments.txt` `404`, `../` + `..\` traversal `400`, overwrite check, `409`, `> 4 MB` decoded & `> 6 MB` JSON `400`, and `124×84` PNG output. |
| T3 | ✅ Done | `metadataWrap.test.ts` covers `truncateLabel`, exact `38×3` fit without `...`, line-3 overflow with `...`, and >38-char single-word hard-break; `tasks.md` cites `source/src/gui.c` for `truncateLabel 34`. |
| T4 | ✅ Done | `recentDirs.ts` extracted and unit-tested (M5 killed); Svelte 5 UI (`PspPreview.svelte`, `App.svelte`, `scraperState.svelte.ts`) builds with 0 errors and 0 warnings (`build` per `tasks.md` Test Coverage Matrix). |
| T5 | ✅ Done | Full test + build gate green (19/19 passed, 0 warnings); cumulative sensor 8/8 killed, 0 survived. |

---

## Spec-Anchored Acceptance Criteria

| Req | Criterion (summary) | Spec-defined outcome | Implementation (`file:line`) | Test `file:line` + assertion | Result |
| --- | --- | --- | --- | --- | --- |
| SCE-01 | Libretro probe order (`Named_Boxarts` → `Named_Titles` → `Named_Snaps`) | All region candidates probed in `Named_Boxarts`, then `Named_Titles`, then `Named_Snaps` only after `404` | `tools/scraper/server/providers/libretro.ts:12`, `:47-51` | `tools/scraper/tests/libretro.test.ts:39-43` (`lastBoxartIdx >= 0`, `firstTitleIdx > lastBoxartIdx`, no `Named_Snaps`); `:78-79` (`Named_Snaps` hit); `:86` (`res === null`) | ✅ PASS |
| SCE-02 | Stop probing and return non-empty `coverBuffer` on match | Return non-empty `coverBuffer` and stop probing further folders on hit | `tools/scraper/server/providers/libretro.ts:53-56` | `tools/scraper/tests/libretro.test.ts:37-38,43` (Titles hit); `:60-63` (`seen.length === 1`, `Named_Boxarts`); `:78-79` (Snaps hit) | ✅ PASS |
| SCE-03 | `GET /api/metadata?romDir&basename` | Parsed fields from `covers/<basename>.txt`, `404` if absent or comment-only, `400` on unsafe basename, strip BOM/CRLF, ignore `#`/`;`/empty lines | `tools/scraper/server/index.ts:348-354`, `tools/scraper/server/writer.ts:63-96` | `tools/scraper/tests/server.test.ts:250` (`200`); `:252-254` (`title`/`year`/`genre`); `:258` (`OnlyComments` → `404`); `:259` (`../bad` → `400`); `:260` (`..\bad` → `400`) | ✅ PASS |
| SCE-04 | `POST /api/scrape-one` | `runScrapeSingle()` with `overwrite: true`, `409` on concurrent scrape, `404` on missing ROM | `tools/scraper/server/index.ts:378-389`, `tools/scraper/server/runner.ts:213-282` | `tools/scraper/tests/server.test.ts:268` (`200`); `:274-276` (overwrite `.txt` verified); `:281-282` (`404`); `:290-308` (`batchGate` single-use + `AbortSignal.timeout(2000)` + `conflictRes.status === 409`) | ✅ PASS |
| SCE-05 | `POST /api/cover/upload` | Reject `> 4 MB` decoded, invalid images, and traversal (`..`, `/`, `\`) with `400`; resize to `124×84` PNG; write atomically | `tools/scraper/server/index.ts:49-54`, `:62`, `:423-468` | `tools/scraper/tests/server.test.ts:323` (`../evil` → `400`); `:329` (`sub\evil` → `400`); `:335-336` (`> 4 MB` decoded → `400`, `/maior que 4 MB/`); `:342-343` (`> 6 MB` JSON → `400`, `/maior que 4 MB/`); `:350` (`upBadImg` → `400`); `:352-366` (`200`, `124×84` PNG) | ✅ PASS |
| SCE-06 | `localStorage` recent dirs (max `8`, dedup) + auto-load `/api/metadata` on scan | Persist resolved path in `shadowgba.recentDirs` (dedup, max `8`) and call `GET /api/metadata` | `tools/scraper/src/lib/recentDirs.ts:1-7`, `tools/scraper/src/lib/scraperState.svelte.ts:30,133,149,152-153,164` | `tools/scraper/tests/recentDirs.test.ts:10-21` (dedup, move-to-front, blank ignored, max-8 cap); store glue verified via `vite build` | ✅ PASS |
| SCE-07 | `REFAZER SCRAPE` & `ENVIAR CAPA` update item and bust cover cache | Clicking buttons updates item status/cover/metadata immediately and updates `coverBust` query param | `tools/scraper/src/lib/scraperState.svelte.ts:183,211,221,253`, `tools/scraper/src/App.svelte:77,231,234` | Build gate (`vite build` 0 errors, 0 warnings; matrix level `build`) | ✅ PASS |
| SCE-08 | `metadataWrap.ts` parity with PSP C logic | `wrapMetadataLines()` (`38×3`, `...` only on truncation, `source/src/metadata.c`) and `truncateLabel()` (`34` title, `38` header, `source/src/gui.c`) | `tools/scraper/src/lib/metadataWrap.ts:1-3,5,15-18,36` | `tools/scraper/tests/metadataWrap.test.ts:6-7,13-15,21-25,31-33` (includes >38-char single-word hard-break) | ✅ PASS |
| SCE-09 | `PspPreview.svelte` scaled `480×272` mockup | Renders `480×272` frame, `124×84` cover or `NO COVER PLACEHOLDER`, truncated fields, up to 3 wrapped lines | `tools/scraper/src/lib/PspPreview.svelte:26-40,70,108,180`, `tools/scraper/src/App.svelte:242-245` | Build gate (`vite build` 0 errors, 0 warnings; matrix level `build`) | ✅ PASS |

**Status**: ✅ All 9 ACs verified (unit/integration assertions + build gate for Svelte components per `tasks.md`).

---

## Discrimination Sensor (Cumulative Rounds 1–4)

All mutations executed in isolated temporary copies under `C:\Users\timao\AppData\Local\Temp\sgba-verify-sce*` (junction to `tools/scraper/node_modules`, removed via `rmdir` before deleting temp directory). Real repository was never mutated.

| Round | Mutation | File:line | Description | Outcome | Killed? |
| ----- | -------- | --------- | ----------- | ------- | ------- |
| R1 | S1 | `tools/scraper/server/providers/libretro.ts:12` | Removed `'Named_Snaps'` from `LIBRETRO_FOLDERS` | `Libretro falls back to Named_Snaps...` failed (`pass 15, fail 1, exit 1`) | ✅ Killed |
| R1 | S2 | `tools/scraper/src/lib/metadataWrap.ts:36` | Dropped ` + '...'` on line-3 truncation | `wrapMetadataLines truncates overflow...` failed (`pass 15, fail 1, exit 1`) | ✅ Killed |
| R1 | S3 | `tools/scraper/server/index.ts:351` (R1 `:344`) | Bypassed `!isSafeBasename(basename)` on `GET /api/metadata` | `metadata read, single-ROM rescrape...` failed (`pass 15, fail 1, exit 1`) | ✅ Killed |
| R2 | M1 | `tools/scraper/server/index.ts:428` | Changed `BodyTooLargeError` status `400` → `500` | `metadata read, single-ROM rescrape...` failed (`pass 18, fail 1, exit 1`) | ✅ Killed |
| R2 | M4 | `tools/scraper/server/providers/libretro.ts:12` | Swapped `Named_Titles` ahead of `Named_Boxarts` | 2 tests failed (ordering + Boxarts short-circuit; `pass 17, fail 2, exit 1`) | ✅ Killed |
| R2 | M5 | `tools/scraper/src/lib/recentDirs.ts:6` | Removed `.slice(0, maxItems)` cap | `pushRecentDir deduplicates...` failed (`pass 18, fail 1, exit 1`) | ✅ Killed |
| R4 | M2 | `tools/scraper/server/index.ts:379` | Disabled `if (currentSummary.running)` `409` guard on `POST /api/scrape-one` | `metadata read, single-ROM rescrape...` failed fast in `111.1697ms` (`pass 18, fail 1, exit 1`) | ✅ Killed |
| R4 | M3 | `tools/scraper/server/index.ts:449` | Dropped `\|\| decoded.length > 4 * 1024 * 1024` check | `metadata read, single-ROM rescrape...` failed in `236.3073ms` (`pass 18, fail 1, exit 1`) | ✅ Killed |

- **Sensor depth**: expanded lightweight (8 distinct targeted mutations across Rounds 1–4)
- **Sensor outcome**: 8/8 killed, 0 survived
- **Cleanup check**: `TEMP_EXISTS=False`, `REAL_NODE_MODULES_EXISTS=True`. Real repo untouched.

*(History note: R2 flagged `M2` deadlock and `M3` survivor; R3 caught `TS2349` on `releaseBatch`; both fixed and verified killed in R4.)*

---

## Code Quality

| Principle | Status |
| --- | --- |
| Minimum code | ✅ |
| Surgical changes | ✅ |
| No scope creep (within `tools/scraper/`) | ✅ |
| Matches patterns | ✅ |
| Spec-anchored outcome check | ✅ |
| Per-layer Coverage Expectation met | ✅ |
| Every test maps to a spec requirement | ✅ |
| Documented guidelines followed (`spec-driven` + `tasks.md` Test Coverage Matrix) | ✅ |

---

## Edge Cases

- [x] `POST /api/cover/upload` rejects `../evil` and `sub\evil` with `400` (`server.test.ts:323,329`).
- [x] `POST /api/cover/upload` rejects `> 4 MB` decoded and `> 6 MB` JSON with `400` and `/maior que 4 MB/` (`server.test.ts:335-336,342-343`; M1 & M3 killed).
- [x] `GET /api/metadata` strips UTF-8 BOM/CRLF, ignores `#`/`;`/empty lines, and returns `404` on `OnlyComments.txt` (`server.test.ts:242-258`).
- [x] `wrapMetadataLines()` does not append `...` on exact `38×3` fit and hard-breaks single words >38 chars (`metadataWrap.test.ts:13-15,31-33`).

---

## Gate Check

- **Gate command**: `npm --prefix tools/scraper test && npm --prefix tools/scraper run build`
- **Test outcome**: 19 passed, 0 failed, 0 skipped (`duration_ms 807.913`)
- **Build outcome**: Vite web build OK (`dist/assets/index-11qtwzf3.css`, `dist/assets/index-DSLIH0nc.js`), `tsc -p tsconfig.server.json` OK, 0 errors, 0 warnings
- **Test count before feature (`HEAD`)**: 9 (`server.test.ts`: 2, `scraper.test.ts`: 7)
- **Test count after feature**: 19 (`libretro.test.ts`: 4, `metadataWrap.test.ts`: 4, `recentDirs.test.ts`: 1, `scraper.test.ts`: 7, `server.test.ts`: 3)
- **Delta**: +10 new tests
- **Skipped tests**: none
- **Failures**: none

---

## Diff Summary

Tracked files modified in `tools/scraper/` (`9 files changed`):
- `tools/scraper/server/index.ts` (`BodyTooLargeError`, `/api/metadata`, `/api/scrape-one`, `/api/cover/upload`)
- `tools/scraper/server/providers/libretro.ts` (`Named_Boxarts` → `Named_Titles` → `Named_Snaps`)
- `tools/scraper/server/runner.ts` (`runScrapeSingle`)
- `tools/scraper/server/writer.ts` (`parseMetadataTxt`)
- `tools/scraper/src/App.svelte` (history chips/datalist, `REFAZER SCRAPE`, `ENVIAR CAPA`, `PspPreview`)
- `tools/scraper/src/app.css`
- `tools/scraper/src/lib/scraperState.svelte.ts` (`pushRecentDir`, `loadMetadataForSelected`, `rescrapeSelected`, `uploadCoverForSelected`, `coverBust`)
- `tools/scraper/tests/server.test.ts` (metadata, scrape-one, 409 `batchGate`, upload traversal/size/format tests)
- `tools/scraper/tsconfig.server.json` (added `src/lib/metadataWrap.ts`, `src/lib/recentDirs.ts`)

Untracked files in `tools/scraper/` (6):
- `tools/scraper/src/lib/PspPreview.svelte`
- `tools/scraper/src/lib/metadataWrap.ts`
- `tools/scraper/src/lib/recentDirs.ts`
- `tools/scraper/tests/libretro.test.ts`
- `tools/scraper/tests/metadataWrap.test.ts`
- `tools/scraper/tests/recentDirs.test.ts`

---

## Requirement Traceability Update

All `SCE-01`..`SCE-09` verified (ready for commit / status update to `Verified`).

*(Non-blocking note: Svelte store async UI glue in `SCE-06`/`SCE-07` and `PspPreview.svelte` DOM rendering in `SCE-09` rely on build verification rather than browser E2E, consistent with `tasks.md` Test Coverage Matrix.)*

---

## Summary

**Overall**: ✅ Ready (`Result: PASS`)
**Spec-anchored check**: 9/9 ACs verified against implementation + tests/build matrix
**Sensor**: 8/8 mutations killed (cumulative R1–R4), 0 survived
**Gate**: 19 passed, 0 failed; web & server builds passed with 0 warnings
**Next steps**: Update `spec.md` requirement statuses to `Verified` and create atomic commits per task (do not mix with unrelated `source/` / `.github/` changes).
