# Ad-Hoc Guards, Indicator, Heap & Hot-Path Flags Validation

**Result**: PASS
**Feature**: `adhoc-guards-and-hud`
**Diff Range**: `8276034..29d6892`

## Acceptance Criteria Evidence

| Req ID | Evidence (`file:line`) | Status |
| --- | --- | --- |
| LKG-01 | `source/src/gui.c:321` desliga/libera rewind em `rewind_apply_mode()` quando `adhoc_link_is_connected()`. | PASS |
| LKG-02 | `source/src/gui.c:355,365` impede `rewind_step_now()` (`REWIND_ERR_DISABLED`) e `rewind_tick()` enquanto conectado. | PASS |
| LKG-03 | `source/src/gui.c:1698-1706` exibe popup `"Rewind disabled in Ad-Hoc"` por `900000 µs` em `menu_rewind_step()`. | PASS |
| LKG-04 | `source/src/input.c:347-351` força `synchronize_flag = 1` e retorna `0` em `BUTTON_ID_FASTFORWARD` conectado. | PASS |
| LKG-05 | `source/src/main.c:521-522` força `synchronize_flag = 1` em `synchronize()` enquanto `adhoc_link_is_connected()`. | PASS |
| LKG-06 | `source/src/gui.c:396-401` renderiza `[LINK ON]` em `(402,2)-(478,16)` quando conectado com overlay `Off`. | PASS |
| LKG-07 | `source/src/gui.c:411-419` adiciona `MEM:%luK` (`sceKernelTotalFreeMemSize() / 1024u`) no overlay `On`. | PASS |
| LKG-08 | `source/src/gui.c:2031-2035` renderiza `LINK ON [NO RWD/FF]` em `(356,2)-(476,16)` em `submenu_main()`. | PASS |
| LKG-09 | `source/src/main.c:32` define `PSP_HEAP_SIZE_KB(-1536)`. | PASS |
| LKG-10 | `source/Makefile:70` aplica `video.o sound.o speed_ctrl.o: CFLAGS += -O3`. | PASS |

## Gate Results

- Build PSP Docker (`scripts/build-psp.ps1`): `BUILD_EXIT=0`; saída de compilação confirmou flag `-O3` em `video.o`, `sound.o` e `speed_ctrl.o`.
- Smoke test no PPSSPP v2.0.2 com `PSP_HEAP_SIZE_KB(-1536)` carregou **Pokemon - Emerald Version** (16 MB) sem erro OOM nos dois modos (`ppsspp_hle_v2.png`, `ppsspp_ext_after_down_x.png`).
- `adhoc_debug.log` confirmou inicialização limpa: `ShadowGBA adhoc initialized`.

## Discrimination / Manual Check Note

- Validação física PSP ↔ PSP e sessão multiplayer 2× PPSSPP para inspeção visual do badge `[LINK ON]` conectado permanecem cobertas pelo débito `DEB-TEC-001` (`docs/debitos-tecnicos/0001-validacao-adhoc-link-psp-e-ppsspp.md`).
