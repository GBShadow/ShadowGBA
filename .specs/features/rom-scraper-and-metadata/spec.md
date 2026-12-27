# ShadowGBA Companion ROM Scraper & Metadata Display Specification

## Problem Statement

Atualmente o ShadowGBA carrega apenas capas manuais em `covers/<rom>.png` (`source/src/cover.c`) e exibe somente placeholders estáticos no painel direito da biblioteca (`Type: GBA ROM`, `Dir: ...`, `O: Launch game`, `L/R: Switch ROM/DIR` em `source/src/gui.c:954-968`). O usuário precisa baixar/renomear capas manualmente e não visualiza informações do jogo (ano, produtora, gênero, jogadores, nota e sinopse curta). Precisamos de uma aplicação companheira simples e multiplataforma (`Windows`, `Linux`, `macOS`) dentro do repositório, com identidade visual **Pixel GBA**, que escaneie pastas de ROMs, busque capas e metadados em fontes no estilo Batocera, e integre a exibição dessas informações no painel lateral do emulador.

## Goals

- [ ] Disponibilizar em `tools/scraper/` uma aplicação companheira multiplataforma (`Windows`, `Linux`, `macOS`) com interface no tema **Pixel GBA** (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) capaz de escanear ROMs GBA (`.gba`, `.zip`, `.bin`, `.agb`, `.gbz`) e baixar capas (`covers/<rom>.png`) e metadados.
- [ ] Suportar arquitetura modular de provedores de scraping (padrão *adapter*) para **ScreenScraper** (`screenscraper.fr`) e **TheGamesDB** (`thegamesdb.net`).
- [ ] Gerar arquivos leves e prontos para o PSP (`covers/<rom>.png` otimizado dentro de `COVER_BOX_W=124` × `COVER_BOX_H=84` / `<= 2 MB` e metadados em `covers/<rom>.txt`, com exportação opcional de `gamelist.xml`).
- [ ] Estender o emulador (`source/src/metadata.{h,c}` + `source/src/gui.c:954-968`) para ler e exibir metadados da ROM selecionada logo abaixo da capa e do título, mantendo fallback limpo quando não houver arquivo.

## Out of Scope

| Feature | Reason |
| --- | --- |
| Scraping direto via Wi-Fi dentro do PSP | Exigiria TLS/HTTPS moderno, parsing JSON/XML e uso proibitivo de RAM no hardware do PSP. |
| Download de vídeos/snaps MP4 ou manuais PDF | O emulador PSP (`480×272`, RAM limitada) não reproduz previews de vídeo na biblioteca. |
| Modificação, renomeação ou upload de arquivos de ROM | Apenas leitura de nome/hash da ROM; nunca altera nem envia ROMs. |
| Fontes exclusivas de arcade (ex.: `ArcadeDB`) como padrão para GBA | Listada como opção de escolha, mas não cobre catálogo GBA. |

## Assumptions & Open Questions

| Assumption / decision | Chosen default | Rationale | Confirmed? |
| --- | --- | --- | --- |
| Fontes de scraping iniciais | **ScreenScraper** (capas + metadados completos via CRC32/hash/nome, conta gratuita recomendada) e **TheGamesDB** (capas + metadados abertos, API key gratuita). | Escolha explícita do usuário entre as opções estilo Batocera. | y |
| Stack e UI multiplataforma | **Svelte 5 + Vite + Node.js/TypeScript** em `tools/scraper/`, servindo UI web local **Pixel GBA** em `http://127.0.0.1:<porta>` com API local (sem Python; modo CLI Node opcional). | Escolha explícita do usuário ("use o svelte em vez de python e faça a interface ui web"); roda em Windows, Linux e macOS via Node.js. | y |
| Formato de metadados lido pelo PSP | `covers/<rom_basename>.txt` em formato `chave=valor` UTF-8/ASCII (`title`, `year`, `developer`, `genre`, `players`, `rating`, `description`), mais opção de exportar `gamelist.xml` (Batocera). | Escolha explícita do usuário: parser C mínimo (~80 linhas, seguro no PSP) com compatibilidade Batocera opcional. | y |
| Credenciais de fontes que exigem conta/chave | Lidas de variáveis de ambiente ou arquivo local ignorado pelo Git (`tools/scraper/.env.local`), nunca commitadas no repositório. | Evita vazamento de credenciais (ScreenScraper / TheGamesDB / IGDB). | y |
| Resolução das capas geradas | Redimensionadas proporcionalmente (contain) para PNG `124×84` (ou `248×168` 2× opcional) `<= 2 MB`. | Compatível diretamente com `COVER_MAX_FILE_BYTES = 2 MB` e `COVER_MAX_DIM = 2048` (`source/src/cover.c:13-14`). | y |
| Fallback no emulador quando metadado ausente | Exibir exatamente o layout atual (`Type: GBA ROM`, `Dir: ...`, `O: Launch game`, `L/R: Switch ROM/DIR`). | Zero regressão para ROMs ainda não processadas pelo scraper. | y |

**Open questions:** none - all resolved or logged above.

## Implicit-Requirement Dimensions Sweep (Large)

- **Input validation & bounds:** Validar extensões permitidas (`.gba`, `.zip`, `.bin`, `.agb`, `.gbz`), rejeitar paths fora da pasta selecionada (`path traversal`), sanitizar nomes de arquivo gerados e limitar leitura no PSP (`META_MAX_FILE_BYTES = 4096`, truncamento seguro por campo em `source/src/metadata.c`).
- **Failure / partial-failure states:** IF uma fonte retornar `404`, `429` ou timeout THEN o scraper SHALL marcar o item como `missing`/`error`, continuar o lote para as demais ROMs e preservar capas/metadados já existentes salvo se `overwrite` estiver marcado.
- **Idempotency / retry / duplicate handling:** Reexecutar o scraper na mesma pasta SHALL pular ROMs que já possuem capa e metadado válidos (modo incremental padrão), aplicando backoff exponencial simples em HTTP `429`/`5xx`.
- **Auth boundaries & rate limits:** Respeitar limites de requisições por segundo de cada provedor (`ScreenScraper` threads/quota, `TheGamesDB` quota); UI local vinculada apenas a `127.0.0.1` sem exposição em rede; credenciais nunca gravadas em logs nem commitadas.
- **Concurrency / ordering:** Processamento ordenado por nome de arquivo com concorrência configurável (`1` padrão anônimo, até `2–4` com conta), atualizando progresso em tempo real sem bloquear a UI; leitura no PSP usa cache de 1 item na thread principal (igual a `source/src/cover.c:21-23`).
- **Data lifecycle / expiry:** Cache local opcional de respostas HTTP por `CRC32` + provedor para evitar reconsultas; nenhum arquivo de ROM é alterado ou removido.
- **Observability:** Log estruturado na UI/CLI com contadores (`encontradas`, `baixadas`, `ignoradas`, `falhas`) e motivo por ROM (`404`, `rate limit`, `erro de rede`, `CRC mismatch`).
- **External-dependency failure:** IF todas as fontes falharem ou não houver internet THEN o scraper SHALL encerrar com resumo parcial sem corromper arquivos existentes nem gerar PNG/TXT vazios.
- **State-transition integrity:** Gravação atômica via arquivo temporário + `rename` em `covers/<rom>.png` e `covers/<rom>.txt` para nunca deixar arquivos truncados no cartão SD do PSP.

## User Stories

### P1: Scanner de Pasta & Provedores Modulares (`tools/scraper/`) ⭐ MVP

**User Story**: As a ShadowGBA user on Windows, Linux, or macOS, I want a simple companion app that scans my GBA ROM folder and fetches box art and metadata from chosen Batocera-style sources so that I do not have to curate covers manually.

**Why P1**: Núcleo funcional que resolve o trabalho manual de busca de capas e metadados.

**Acceptance Criteria**:

1. WHEN the user selects a ROM folder and starts scraping THEN the app SHALL scan `.gba`, `.zip`, `.bin`, `.agb`, and `.gbz` files (excluding `covers/` and `patches/`), compute `CRC32` (and normalized No-Intro name), and queue them in alphabetical order. <!-- event-driven -->
2. The app SHALL implement a pluggable `ScraperProvider` interface supporting **ScreenScraper** and **TheGamesDB**. <!-- ubiquitous -->
3. WHEN a matching game is found THEN the app SHALL atomically write `covers/<rom_basename>.png` (valid PNG `<= 2 MB`, dimensions `<= 2048 px`, default `124×84`) and `covers/<rom_basename>.txt` (`chave=valor` metadata). <!-- event-driven -->
4. IF a game already has valid `covers/<rom_basename>.png` and `.txt` AND `overwrite` is disabled THEN the app SHALL skip it and increment the `skipped` counter. <!-- unwanted-behavior -->
5. IF a provider returns HTTP `404`, `429`, `5xx`, or times out THEN the app SHALL record the failure reason for that ROM, apply bounded retry/backoff for `429`/`5xx`, and continue processing the remaining ROMs without crashing or leaving partial files. <!-- unwanted-behavior -->

**Independent Test**: Teste unitário em host cobrindo normalização de nome No-Intro, cálculo `CRC32`, filtro de extensões, skip incremental, gravação atômica, fallback entre provedores e tratamento de `404`/`429`/timeout com respostas HTTP simuladas (mock).

### P1: Interface Multiplataforma no Estilo Pixel GBA ⭐ MVP

**User Story**: As a ShadowGBA user, I want the companion app to share the same dark **Pixel GBA** look as the emulator so that both tools feel like one cohesive product across Windows, Linux, and macOS.

**Why P1**: Requisito explícito de estilo visual e portabilidade.

**Acceptance Criteria**:

1. The companion UI SHALL use the **Pixel GBA** palette tokens from `docs/DESIGN.md` (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#c9bf9e`, `#f5a623`, `#7bc96f`, `#e05545`) and typography (`Press Start 2P` + `IBM Plex Sans` with clean monospace/sans-serif fallbacks offline). <!-- ubiquitous -->
2. The companion UI SHALL allow choosing the ROM folder, toggling enabled source(s), selecting region preference (`USA` / `EUR` / `JPN` / `BR`), toggling `overwrite` and optional `gamelist.xml` export, and previewing fetched covers and metadata live with progress counters. <!-- ubiquitous -->
3. The companion server (if web-local) SHALL bind exclusively to `127.0.0.1` and work on Windows, Linux, and macOS without external build steps. <!-- ubiquitous -->

**Independent Test**: Iniciar a aplicação em host, inspecionar layout Pixel GBA, simular scan/scrape de uma pasta temporária com ROM dummy e verificar preview da capa, progresso e resumo final.

### P1: Exibição de Metadados ao Lado da Capa no Emulador (`source/src/metadata.{h,c}` + `gui.c`) ⭐ MVP

**User Story**: As a PSP player browsing my Game Library in ShadowGBA, I want to see the game's year, developer, genre, players/rating, and short description alongside its cover art so that choosing what to play feels informative and polished.

**Why P1**: Fecha a integração ponta a ponta pedida pelo usuário.

**Acceptance Criteria**:

1. The emulator SHALL add `source/src/metadata.{h,c}` (pure-C parser reusable in host unit tests) searching the same directory precedence as `source/src/cover.c:177-214`: `dir_covers/<base>.txt`, `<current_dir>/covers/<base>.txt`, and `<main_path>covers/<base>.txt`. <!-- ubiquitous -->
2. WHEN a valid `.txt` metadata file (`<= 4096` bytes) exists for the selected ROM THEN `source/src/gui.c` SHALL render `year · developer`, `genre`, `players | rating`, and wrapped `description` (ASCII/Latin sanitized, up to 3 lines) within `x=232..472`, `y=150..222` without overlapping the cover (`y=38..122`), title (`y=134`), clock/battery (`y=228`), or footer (`y=250`). <!-- event-driven -->
3. IF no metadata file exists OR parsing fails/exceeds bounds THEN `source/src/gui.c` SHALL fall back to the existing static details (`Type: GBA ROM`, `Dir: ...`, `O: Launch game`, `L/R: Switch ROM/DIR`) without leaking memory or stalling navigation. <!-- unwanted-behavior -->
4. WHEN the user navigates rapidly across rows THEN `metadata.c` SHALL cache the last selected ROM key (same pattern as `source/src/cover.c:21-23`) so disk I/O runs only on selection change. <!-- event-driven -->

**Independent Test**: Teste unitário C em host (`gcc -Wall -Wextra -Werror`) cobrindo parser `chave=valor`, linhas longas/corrompidas, UTF-8/CRLF, truncamento, word-wrap em 3 linhas e cache; build Docker `scripts/build-psp.ps1` + screenshot no PPSSPP mostrando capa + metadados no painel direito.

### P2: Exportação Opcional `gamelist.xml` (Compatibilidade Batocera)

**User Story**: As a retro gamer who also uses Batocera/EmulationStation, I want an optional toggle to export `gamelist.xml` alongside `covers/` so that I can reuse the scraped metadata in other frontends.

**Why P2**: Aproveita os mesmos dados já coletados sem bloquear o MVP no PSP.

**Acceptance Criteria**:

1. WHERE `export_gamelist_xml` is enabled, WHEN scraping completes THEN the app SHALL write a valid XML-escaped `gamelist.xml` in the ROM folder referencing `./covers/<rom>.png`. <!-- optional-feature -->

## Edge Cases

- IF a ROM filename contains spaces, parentheses, brackets, or accents (e.g., `Pokemon - Emerald Version (USA, Europe).gba`) THEN the scraper and `metadata.c` SHALL preserve the exact basename for `covers/<basename>.png` and `covers/<basename>.txt`.
- IF a metadata `.txt` file contains CRLF endings, UTF-8 BOM, unknown keys, or descriptions longer than `256` bytes THEN `metadata.c` SHALL ignore unknown keys, strip `\r`/BOM, and truncate cleanly without buffer overflow.
- IF `source/src/cover.c` receives a `.png` larger than `2 MB` or `2048 px` THEN the scraper SHALL resize/compress it down to `124×84` PNG before saving so ShadowGBA always decodes it.
- IF a `.zip` archive holds a `.gba` file THEN the scraper SHALL compute the `CRC32` of the inner `.gba` entry rather than the `.zip` container (so hash-based sources like ScreenScraper match accurately).

## Requirement Traceability

| Requirement ID | Story | Phase | Status |
| --- | --- | --- | --- |
| SCR-01 | P1: Scanner & Provedores Modulares | Tasks | Verified |
| SCR-02 | P1: Scanner & Provedores Modulares | Tasks | Verified |
| SCR-03 | P1: Scanner & Provedores Modulares | Tasks | Verified |
| SCR-04 | P1: Scanner & Provedores Modulares | Tasks | Verified |
| SCR-05 | P1: Scanner & Provedores Modulares | Tasks | Verified |
| SCR-06 | P1: UI Multiplataforma Pixel GBA | Tasks | Verified |
| SCR-07 | P1: UI Multiplataforma Pixel GBA | Tasks | Verified |
| SCR-08 | P1: UI Multiplataforma Pixel GBA | Tasks | Verified |
| SCR-09 | P1: Metadados no Emulador | Tasks | Verified |
| SCR-10 | P1: Metadados no Emulador | Tasks | Verified |
| SCR-11 | P1: Metadados no Emulador | Tasks | Verified |
| SCR-12 | P1: Metadados no Emulador | Tasks | Verified |
| SCR-13 | P2: Exportação `gamelist.xml` | Tasks | Verified |

**Coverage:** 13 total, 13 mapped to tasks, 0 unmapped

## Coverage (Join)

| Surface Route / Interface | Requirement IDs |
| --- | --- |
| Scraper core & providers (`tools/scraper/src/server/scraper/`) | SCR-01, SCR-02, SCR-03, SCR-04, SCR-05, SCR-13 |
| Companion Svelte UI & API (`tools/scraper/src/`, `server.ts`) | SCR-06, SCR-07, SCR-08 |
| Emulator metadata parser (`source/src/metadata.{h,c}`) | SCR-09, SCR-11, SCR-12 |
| Game Library detail panel (`source/src/gui.c:954-980`) | SCR-10, SCR-11, SCR-12 |

## Success Criteria

- [ ] Testes unitários TypeScript/Node (`tools/scraper/tests/`) passam cobrindo scanner, ZIP inner CRC32, skip incremental, gravação atômica, mock HTTP `404`/`429`, UI API local e `gamelist.xml`.
- [ ] Teste unitário C em host (`gcc -Wall -Wextra -Werror`) valida `source/src/metadata.c` (parse, CRLF/BOM, bounds, word-wrap, cache).
- [ ] `scripts/build-psp.ps1` compila `source/EBOOT.PBP` com exit code `0`.
- [ ] Screenshot no PPSSPP confirma capa + metadados (`year · developer`, `genre`, `players | rating`, sinopse de 3 linhas) no painel direito sem sobreposição.
