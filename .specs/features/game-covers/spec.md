# ShadowGBA Game Covers Auto-Detection & Display Specification

## Problem Statement

A biblioteca de jogos (`load_file`) do **ShadowGBA** exibe apenas o placeholder estático `NO_COVER.PNG` para todas as ROMs. Os usuários já possuem capas `.png` com o mesmo nome base das ROMs (como na própria pasta de testes `C:\Users\timao\Downloads\Games\GBA`). Precisamos detectar, decodificar, redimensionar e exibir automaticamente a capa correspondente dentro da área `124×84` do painel direito — mantendo performance estável, baixo uso de memória no PSP e fallback seguro para `NO_COVER.PNG`.

## Goals

- [ ] Detectar automaticamente a capa `<rom_basename>.png` dentro da pasta `covers/` quando uma ROM estiver selecionada na biblioteca.
- [ ] Decodificar e redimensionar a imagem preservando proporção (*contain*) dentro de `124×84` em formato nativo `COLOR15`.
- [ ] Cachear em memória a última capa decodificada para que permanecer em um jogo ou navegar em idle não re-leia o arquivo a cada frame.
- [ ] Fazer fallback gracioso para `NO_COVER.PNG` quando a capa não existir, falhar ao decodificar ou quando o item selecionado for uma pasta (`DIR`).
- [ ] Validar em tempo real no **PPSSPP v2.0.2** usando as capas `.png` reais do usuário.

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
| --- | --- |
| Download / scraping automático de capas pela internet | O PSP e o emulador operam offline; o usuário fornece os arquivos em `covers/`. |
| Cache persistente em disco de miniaturas | Complexidade desnecessária no MVP; cache em RAM da última capa selecionada atende com zero I/O extra no idle. |
| Grade de capas (grid view) | Fora do escopo; o layout aprovado é duas colunas (lista à esquerda, capa `124×84` à direita). |
| Alterações no núcleo de emulação (`cpu.c`, `memory.c`, `sound.c`) | Feature restrita à biblioteca (`gui.c`), decoder de imagem e documentação. |

---

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Ordem de busca da pasta `covers/` | 1) `dir_covers` (se `cover_directory` estiver definido em `dir.ini`); 2) `<current_rom_dir>/covers/`; 3) `<main_path>covers/`. | Funciona tanto com `covers/` ao lado das ROMs quanto na raiz do app (`EBOOT.PBP`) ou customizado via `dir.ini`. | y |
| Regra de casamento de nome | Remove apenas a última extensão do arquivo da ROM (`.gba`, `.zip`) e procura `<basename>.png` (fallback `.PNG`). | Atende exatamente à regra "mesmo nome que a rom do jogo". | y |
| Decoder de imagem em C | Header único `stb_image.h` em `source/src/` com `STBI_ONLY_PNG` (P1) — opcionalmente habilitar `STBI_ONLY_JPEG` em P2. | `source/src/png.c` atual possui apenas `save_png`; `stb_image.h` tem zero dependências externas e compila limpo com `psp-gcc`. | y |
| Enquadramento na área `124×84` | *Contain* (preserva proporção) centralizado sobre fundo `#0a1828` (`COLOR_PIXEL_GROUND2`) com borda `1px` `#1e3a55` (`COLOR_PIXEL_BORDER`). | Evita distorção tanto em capas quadradas quanto horizontais/verticais. | y |
| Limites de proteção de memória no PSP | Rejeitar arquivos maiores que `2 MB` ou imagens maiores que `2048×2048` px antes de alocar o buffer decodificado. | Evita estouro de RAM no PSP real (especialmente PSP-1000 com 32 MB). | y |
| Escrita da capa em tela | Renderizar via `blit_to_screen` (VRAM uncached `0x44000000`) + `flip_screen_cpu`. | Mantém compatibilidade comprovada com PPSSPP v2.0.2 e PSP real. | y |

**Open questions:** none - all resolved or logged above.

---

## Implicit-Requirement Dimensions Sweep (Medium/Large)

- **Input validation & bounds:** Nomes de ROM com espaços, parênteses, colchetes e até `MAX_PATH` são tratados com `snprintf` (sem overflow). Arquivos > `2 MB` ou dimensões > `2048×2048` são rejeitados com segurança.
- **Failure / partial-failure states:** Arquivo inexistente, ilegível, corrompido ou truncado resulta em fallback imediato para `NO_COVER.PNG` sem crash e sem vazamento de memória.
- **Data lifecycle / expiry:** O buffer de entrada e o bitmap RGBA temporário são liberados (`free` / `stbi_image_free`) imediatamente após o resize para o buffer fixo estático `u16 cover_cache[124 * 84]`.
- **State-transition integrity:** Quando a seleção muda para um diretório (`DIR`) ou outra ROM, o cache é atualizado exatamente uma vez por mudança de seleção.
- **Remaining dimensions** (`auth boundaries`, `rate limits`, `concurrency`, `external-dependency failure`, `observability`): N/A because ShadowGBA is an offline single-player PSP homebrew emulator without network, auth, or multi-threaded UI rendering.

---

## User Stories

### P1: Descoberta e Exibição Automática de Capas PNG (`covers/`) ⭐ MVP

**User Story**: As a PSP player, I want ShadowGBA to automatically find and display `<rom_basename>.png` from a `covers/` folder when I browse my library so that each game shows its real cover art without manual setup.

**Why P1**: Entrega exatamente o pedido principal do usuário e valor visual imediato na Game Library.

**Acceptance Criteria**:

1. WHEN a `.gba` or `.zip` ROM entry is focused in `load_file` THEN the system SHALL resolve the cover basename by stripping the final extension from the ROM filename. <!-- event-driven -->
2. WHEN resolving the cover file path THEN the system SHALL search in order: `dir_covers` (if configured in `dir.ini`), `<current_dir>/covers/<basename>.png` (and `.PNG`), and `<main_path>covers/<basename>.png` (and `.PNG`). <!-- event-driven -->
3. WHEN a matching PNG file exists within `2 MB` and `2048×2048` pixels THEN the system SHALL decode it, scale it preserving aspect ratio (*contain*) into the `124×84` `COLOR15` cover buffer on `#0a1828` background, and render it at the right-panel cover coordinates. <!-- event-driven -->
4. IF no matching cover file exists or the focused item is a `DIR` entry THEN the system SHALL render `NO_COVER.PNG` (`no_cover_pixels`) without showing stale artwork from the previous ROM. <!-- unwanted-behavior -->
5. IF a matching cover file is corrupted, exceeds `2 MB`, exceeds `2048×2048` pixels, or fails to decode THEN the system SHALL free any temporary memory and fall back to `NO_COVER.PNG` without crashing. <!-- unwanted-behavior -->

**Independent Test**: Copiar as capas `.png` reais do usuário para `source/roms/gba/covers/`, abrir `source/EBOOT.PBP` no PPSSPP e navegar entre uma ROM com capa (ex.: `Castlevania Aria of Sorrow...`) e uma ROM sem capa (ex.: `Golden Sun...`), verificando troca correta entre capa real e `NO_COVER.PNG`.

---

### P1: Cache em RAM da Capa Ativa (Zero Re-decode em Idle) ⭐ MVP

**User Story**: As a PSP player, I want scrolling and staying on a game to remain responsive so that the UI does not stutter while reading PNG files repeatedly from the Memory Stick.

**Why P1**: Essencial para usabilidade fluida em hardware PSP real (leitura de MS Duo é lenta).

**Acceptance Criteria**:

1. WHILE the focused ROM path remains unchanged across consecutive frames in `load_file` THEN the system SHALL reuse the cached `124×84` `COLOR15` buffer without reopening or re-decoding the PNG file. <!-- state-driven -->
2. WHEN the user moves focus to a different ROM or directory THEN the system SHALL update the cache key and decode at most once for the newly focused entry. <!-- event-driven -->

**Independent Test**: Inspecionar o código de `load_file` confirmando comparação da chave `cached_cover_key` antes de qualquer chamada de I/O, e validar navegação fluida no PPSSPP.

---

### P2: Suporte Opcional a `cover_directory` em `dir.ini` e `.jpg`

**User Story**: As a PSP player, I want to optionally specify `cover_directory` in `dir.ini` and use `.jpg` covers so that I can organize artwork wherever I prefer on the Memory Stick.

**Why P2**: Flexibilidade adicional sem bloquear o MVP `.png` em `covers/`.

**Acceptance Criteria**:

1. WHERE `cover_directory` is present in `dir.ini` THEN the system SHALL validate the directory with `sceIoDopen` and prioritize it when resolving covers. <!-- optional-feature -->
2. WHERE JPEG decoding is enabled THEN the system SHALL also check `<basename>.jpg` / `<basename>.jpeg` after `.png` / `.PNG`. <!-- optional-feature -->

**Independent Test**: Configurar `cover_directory = host0:/covers/` em `source/dir.ini` e verificar resolução correta no PPSSPP.

---

## Edge Cases

- IF a ROM filename contains spaces, parentheses, brackets, or hyphens (e.g., `Fire Emblem (Europe) (En,Es,It).gba`) THEN the system SHALL match `Fire Emblem (Europe) (En,Es,It).png` verbatim without truncating the lookup key.
- IF a ROM filename has multiple dots (e.g., `Castlevania Aria of Sorrow Definitive Edition (Tommy Edition) v1.0.gba`) THEN the system SHALL strip only the final `.gba` extension, preserving `v1.0` in the cover basename.
- IF a cover path exceeds `MAX_PATH - 1` bytes THEN the system SHALL skip that candidate safely and fall back to `NO_COVER.PNG`.
- WHEN the image is much taller or wider than `124×84` THEN the system SHALL scale using `min(124/src_w, 84/src_h)` and center inside the `124×84` buffer.

---

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| COV-01 | P1: Descoberta e Exibição Automática de Capas PNG | Design | Pending |
| COV-02 | P1: Descoberta e Exibição Automática de Capas PNG | Design | Pending |
| COV-03 | P1: Descoberta e Exibição Automática de Capas PNG | Design | Pending |
| COV-04 | P1: Descoberta e Exibição Automática de Capas PNG | Design | Pending |
| COV-05 | P1: Descoberta e Exibição Automática de Capas PNG | Design | Pending |
| CACHE-01 | P1: Cache em RAM da Capa Ativa | Design | Pending |
| CACHE-02 | P1: Cache em RAM da Capa Ativa | Design | Pending |
| CFG-01 | P2: Suporte Opcional a `cover_directory` e `.jpg` | - | Pending |
| CFG-02 | P2: Suporte Opcional a `cover_directory` e `.jpg` | - | Pending |

**Coverage:** 9 total, 0 mapped to tasks, 9 unmapped ⚠️ (pre-Tasks phase)

---

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Game Library (`load_file` em `source/src/gui.c`) | COV-01, COV-02, COV-03, COV-04, COV-05, CACHE-01, CACHE-02 |
| Cover Loader (`source/src/cover.c` / `cover.h`) | COV-01, COV-02, COV-03, COV-04, COV-05, CACHE-01, CACHE-02 |
| Config (`load_dir_cfg` em `source/src/gui.c` / `dir.ini`) | CFG-01, CFG-02 |

---

## Success Criteria

- [ ] `scripts/build-psp.ps1` gera `source/EBOOT.PBP` com exit code `0`.
- [ ] No **PPSSPP v2.0.2**, uma ROM com `.png` correspondente em `covers/` exibe a capa real redimensionada corretamente dentro de `124×84`.
- [ ] Uma ROM sem capa (ou uma entrada `DIR`) exibe `NO_COVER.PNG` sem manter a capa anterior na tela.
- [ ] Nomes com múltiplos pontos (`v1.0.gba`), espaços e parênteses resolvem corretamente.
- [ ] Nenhuma capa/ROM/BIOS do usuário é adicionada ao Git.
