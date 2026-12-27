# ShadowGBA Companion ROM Scraper & Metadata Display Design

**Spec**: `.specs/features/rom-scraper-and-metadata/spec.md`
**Status**: Approved

---

## Architecture Overview

A solução divide-se em dois componentes desacoplados que se comunicam apenas via arquivos estáticos no diretório `covers/` do cartão SD do PSP:

1. **Companion App (`tools/scraper/`)** — **Svelte 5 + Vite + Node.js/TypeScript**; roda em Windows, Linux e macOS via Node.js. O servidor local (`127.0.0.1`) serve a UI **Pixel GBA** e a API (`/api/scan`, `/api/scrape`, `/api/status`, `/api/cover`), escaneia ROMs, consulta **ScreenScraper** e **TheGamesDB**, otimiza a capa para PNG (`124×84`) e grava `covers/<rom>.png` + `covers/<rom>.txt` (mais `gamelist.xml` opcional).
2. **Módulo PSP (`source/src/metadata.{h,c}` + `source/src/gui.c`)** — parser C puro, leve e sem dependências externas, que lê `covers/<rom>.txt` sob demanda com cache de 1 item e renderiza os metadados no painel direito (`x=232..472`, `y=150..222`).

```mermaid
flowchart LR
    A["Pasta de ROMs (.gba/.zip)"] --> B["tools/scraper (Svelte 5 + Node.js)"]
    B --> C{"Adapters Batocera"}
    C --> C1["ScreenScraper"]
    C --> C2["TheGamesDB"]
    B --> D["covers/<rom>.png (124x84)"]
    B --> E["covers/<rom>.txt (chave=valor)"]
    B -.-> F["gamelist.xml (opcional)"]
    D --> G["ShadowGBA cover.c"]
    E --> H["ShadowGBA metadata.c"]
    G --> I["gui.c Painel Direito (480x272)"]
    H --> I
```

---

## Decisão de Stack Multiplataforma (Aprovada)

- **Frontend:** **Svelte 5** (runes `$state`, `$derived`, `$effect`) + **Vite** + CSS **Pixel GBA** fiel a `docs/DESIGN.md` (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`, `#7bc96f`, `#e05545`).
- **Backend local:** **Node.js** (`http` nativo, restrito a `127.0.0.1`) + **TypeScript**, sem framework pesado. Lê credenciais (`SCREENSCRAPER_DEV_ID`, `SCREENSCRAPER_DEV_PASS`, `SCREENSCRAPER_USER`, `SCREENSCRAPER_PASS`, `THEGAMESDB_API_KEY`) via env vars ou `tools/scraper/.env.local` (ignorado no `.gitignore`).
- **Processamento de imagem PNG:** `sharp` (ou `jimp` puro JS caso `sharp` exija binário nativo — preferimos **`jimp`** ou decoder/encoder PNG puro JS como **`pngjs`**, garantindo instalação idêntica em Windows, Linux e macOS sem compilação C++!).
- **Leitura de `.zip`:** `yauzl` / `adm-zip` (ou helper ZIP streaming com `zlib` nativo do Node) para calcular `CRC32` da entrada `.gba` interna.
- **Testes:** `node:test` ou `vitest` para core/providers/API; `gcc -Wall -Wextra -Werror` para `source/src/metadata.c`.

---

## Fontes de Scraping Estilo Batocera (Opções)

| Fonte | Capas | Metadados | Conta / API Key | Cobertura GBA | Observação |
| --- | --- | --- | --- | --- | --- |
| **ScreenScraper** (`screenscraper.fr`) | Sim (2D/3D/cartucho) | Completos (ano, dev, gênero, nota, sinopse, jogadores) | Conta gratuita recomendada (evita limite anônimo) | Excelente | Padrão ouro do Batocera; match exato por CRC32/MD5/SHA1 |
| **Libretro Thumbnails** (`thumbnails.libretro.com`) | Sim (`Named_Boxarts`) | Não (apenas imagens) | Não exige conta nem key | Muito boa (No-Intro) | Zero-config; ótimo fallback/modo rápido para capas |
| **TheGamesDB** (`thegamesdb.net`) | Sim | Bons (ano, dev, gênero, sinopse, jogadores) | API Key gratuita | Boa | Boa alternativa aberta ao ScreenScraper |
| **HFSDB** | Sim (foco HyperSpin/wheels) | Parciais | Conta gratuita | Média | Melhor para logos/marquees do que fichas GBA |
| **IGDB** (`igdb.com` / Twitch) | Sim | Muito bons | Client ID + Secret (Twitch OAuth) | Boa | Mais burocracia de autenticação; focado em jogos gerais |
| **ArcadeDB** | Arcade apenas | Arcade apenas | Não exige | N/A | Exclusivo de MAME/FBNeo; listado apenas para completude |

---

## Code Reuse Analysis

### Existing Components to Leverage

| Component | Location | How to Use |
| --- | --- | --- |
| `draw_selected_cover()` / `dir_covers` | `source/src/cover.c:177-249` | Seguir exatamente a mesma ordem de busca de diretórios e o mesmo padrão de cache de 1 entrada |
| Tokens Pixel GBA (`#050d18`, `#0a1828`, `#1e3a55`, `#f4ecd8`, `#f5a623`) | `docs/DESIGN.md:9-20` | Replicar 1:1 na CSS da UI do scraper |
| `truncate_label()` / `print_string()` | `source/src/gui.c:959-968` | Renderizar título e metadados no painel direito (`PIXEL_DETAIL_X + 14`) |
| `source/Makefile` | `source/Makefile` | Adicionar `metadata.o` em `OBJS` |

---

## Components

### 1. Companion App (`tools/scraper/`)
- `package.json`, `vite.config.ts`, `tsconfig.json`
- `src/App.svelte`, `src/app.css`, `src/lib/scraperState.svelte.ts`: UI **Svelte 5** no tema **Pixel GBA** (`docs/DESIGN.md`), com painel de pasta, toggles de provedores (**ScreenScraper** / **TheGamesDB**), credenciais (status configurado sem expor segredos), região, `overwrite`, `export gamelist.xml`, progresso em tempo real e preview da capa + metadados.
- `server/scanner.ts`: descoberta de ROMs (`.gba`, `.zip`, `.bin`, `.agb`, `.gbz`), limpeza No-Intro e `CRC32` (lendo `.gba` interno em `.zip`).
- `server/providers/base.ts`, `screenscraper.ts`, `thegamesdb.ts`: interface `ScraperProvider`, timeout, backoff em `429`/`5xx`, fallback encadeado.
- `server/writer.ts`: resize PNG (`124×84` / `248×168` opcional) via `pngjs` (JS puro multiplataforma), sanitização ASCII, escrita atômica (`*.tmp` → `fs.rename`) de `covers/<base>.png`, `covers/<base>.txt` e `gamelist.xml`.
- `server/runner.ts`: orquestração incremental do lote com concorrência limitada e snapshot de progresso.
- `server/index.ts`: servidor HTTP nativo em `127.0.0.1` servindo `dist/` + API (`/api/config`, `/api/scan`, `/api/scrape`, `/api/status`, `/api/cover`).
- `server/cli.ts`: entrypoint CLI opcional (`--dir`, `--sources`, `--region`, `--overwrite`, `--export-xml`).

### 2. Formato de Metadados (`covers/<rom_basename>.txt`)
```ini
title=Pokemon - Emerald Version
year=2004
developer=Game Freak
publisher=Nintendo
genre=RPG
players=1-4
rating=9.0
description=Explore Hoenn and stop Team Magma and Team Aqua from awakening ancient legends.
```
- UTF-8/ASCII, máximo `4096` bytes lidos pelo PSP, chaves desconhecidas ignoradas.

### 3. Parser & Cache no Emulador (`source/src/metadata.{h,c}`)
- `typedef struct { int loaded; char title[64]; char year[8]; char developer[40]; char genre[32]; char players[12]; char rating[8]; char description[192]; } RomMetadata;`
- `int metadata_parse_buffer(const char *buf, size_t len, RomMetadata *out);` (C puro testável em host)
- `int metadata_wrap_lines(const char *text, int max_cols, int max_lines, char out_lines[][44]);` (C puro testável em host)
- `const RomMetadata *metadata_get_for_rom(const char *current_dir, const char *rom_name, int is_dir);` (busca `dir_covers`, `<current_dir>/covers`, `<main_path>covers` com cache de 1 entrada).

### 4. Integração Visual (`source/src/gui.c:954-980`)
- Manter capa em `(232, 38)` (`124×84`) e título em `(232, 134)`.
- Se `metadata_get_for_rom()` retornar `loaded == 1`:
  - `y = 150`: `<year> - <developer>` (ou só o campo presente)
  - `y = 162`: `Genre: <genre>`
  - `y = 174`: `Players: <players>  ★ <rating>` (ASCII `Score:`/`*` sem glifo ausente)
  - `y = 188, 200, 212`: até 3 linhas de `description` (word-wrap `38` colunas)
- Se não houver metadado: manter linhas estáticas atuais (`Type: GBA ROM`, `Dir: ...`, `O: Launch game`, `L/R: Switch ROM/DIR`).

---

## Error Handling Strategy

| Error Scenario | Handling | User Impact |
| --- | --- | --- |
| Fonte sem resultado (`404`) | Tenta próximo provedor habilitado; se nenhum achar, registra `missing` | Continua lote e mantém `NO_COVER` no PSP |
| HTTP `429` / `5xx` / timeout | Backoff exponencial limitado (ex.: 2 retries) | Evita bloqueio de conta ou travamento |
| Arquivo `.txt` corrompido / > `4096` B no PSP | Ignora/trunca com segurança e retorna `loaded = 0` | Volta para metadados estáticos sem crash |
| Falha ao escrever PNG/TXT | Remove `.tmp` se existir; nunca sobrescreve arquivo válido | Protege biblioteca existente no SD |

---

## Risks & Concerns

| Concern | Location (`file:line`) | Impact | Mitigation |
| --- | --- | --- | --- |
| Credenciais de `ScreenScraper`/`TheGamesDB` vazarem no Git | `tools/scraper/` | Exposição de chave pessoal | Ler de env vars ou `.env.local` adicionado ao `.gitignore`; nunca logar segredos |
| Glifos Unicode ausentes na fonte bitmap do PSP (`mh_print`) | `source/src/gui.c:960` | Caracteres quebrados (`★`, acentos) | Sanitizar `description`/`developer` para ASCII limpo no `writer.ts` e no fallback de `metadata.c` |
| Espaço vertical apertado entre título (`y=134`) e relógio (`y=228`) | `source/src/gui.c:960-979` | Sobreposição de texto | Limitar rigorosamente a `y=150..212` (máx. 6 linhas de `12 px` / `38` colunas) |
| Tamanho de ROM `.zip` ao calcular `CRC32` interno | `tools/scraper/scraper/scanner.py` | Lentidão em arquivos grandes | Ler em chunks streaming (`64 KB`) dentro do `zipfile.ZipFile` |

---

## Tech Decisions

| Decision | Choice | Rationale |
| --- | --- | --- |
| `covers/<rom>.txt` vs XML no PSP | `.txt` (`chave=valor`) no PSP + `gamelist.xml` opcional no scraper | Parser C simples, previsível e sem heap extra no PSP; compatibilidade Batocera preservada pela exportação XML |
| Servidor local restrito a `127.0.0.1` | Sim | Segurança por padrão em ferramenta desktop multiplataforma |
