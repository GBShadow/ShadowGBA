# ShadowGBA Scraper — Guia de Uso

Aplicação companheira multiplataforma (**Windows, Linux e macOS**) com interface web no estilo **Pixel GBA** (`http://127.0.0.1:4321`) para escanear suas ROMs GBA, baixar capas oficiais e informações do jogo e salvar tudo diretamente nos locais lidos pelo emulador **ShadowGBA** no PSP.

> **Requisitos:** apenas **Node.js 18+** (não requer Python, Rust nem compilação C++ nativa).

---

## ⚠️ Onde Apontar a Busca (Importante!)

Sempre selecione a **pasta de ROMs dentro da pasta do emulador**:

```text
ShadowGBA/
└── roms/
    └── gba/            <-- APONTE O SCRAPER AQUI!
        ├── Pokemon - Emerald Version (USA, Europe).gba
        └── covers/     <-- Criada automaticamente pelo scraper
```

- **Windows (exemplo com cartão SD do PSP):** `E:\PSP\GAME\ShadowGBA\roms\gba`
- **macOS (exemplo):** `/Volumes/PSP/PSP/GAME/ShadowGBA/roms/gba`
- **Linux (exemplo):** `/media/$USER/PSP/PSP/GAME/ShadowGBA/roms/gba`

> **Proteção automática:** se você selecionar por engano a raiz **`ShadowGBA/`** (em vez de `ShadowGBA/roms/gba/`), o scraper detecta automaticamente a subpasta `roms/gba/` e salva os arquivos lá dentro. Mesmo assim, recomenda-se sempre apontar diretamente para `ShadowGBA/roms/gba/`.

---

## 📁 Onde os Arquivos São Gerados

Dentro da pasta de ROMs selecionada (`ShadowGBA/roms/gba/`), o scraper cria e atualiza:

| Arquivo gerado | Conteúdo | Como o ShadowGBA usa |
| --- | --- | --- |
| `covers/<nome_da_rom>.png` | Capa ajustada em **`124×84` PNG** (`<= 2 MB`, fundo `#0a1828` e borda `#1e3a55`) | Exibida automaticamente no painel direito da biblioteca |
| `covers/<nome_da_rom>.txt` | Metadados em `chave=valor` (`title`, `year`, `developer`, `publisher`, `genre`, `players`, `rating`, `description`) sanitizados para ASCII (`<= 4096` B) | Exibidos logo abaixo da capa (`year - developer`, `Genre`, `Players / Score` e 3 linhas de sinopse) |
| `gamelist.xml` *(opcional)* | Catálogo XML escapado referenciando `./covers/<nome_da_rom>.png` | Compatível com **Batocera / EmulationStation** |
| `.env.local` *(na pasta `ShadowGBA-Scraper/`)* | Credenciais salvas pela tela **CONTA / LOGIN** (permissão `0600` em Linux/macOS, ignorado pelo Git) | Autenticação na fonte **TheGamesDB** |

> As ROMs originais (`.gba`, `.zip`, `.bin`, `.agb`, `.gbz`) são apenas lidas (incluindo o `CRC32` interno de arquivos `.zip`) e **nunca são modificadas ou renomeadas**.

---

## 🚀 Como Usar

### 1. Pelo pacote `ShadowGBA-PSP.zip` (sem `npm install`)

1. Extraia **`ShadowGBA-PSP.zip`** — ele contém as pastas `ShadowGBA/` (para copiar para `ms0:/PSP/GAME/`) e `ShadowGBA-Scraper/` (para rodar no PC).
2. Abra o scraper com **duplo clique**:
   - **Windows:** `ShadowGBA-Scraper\start-scraper.bat`
   - **macOS:** `ShadowGBA-Scraper/ShadowGBA-Scraper.command` *(no Finder, `.command` abre o Terminal automaticamente; se o Gatekeeper avisar na primeira vez, clique com botão direito → Abrir)*
   - **Linux:** `./ShadowGBA-Scraper/start-scraper.sh` *(já versionado com permissão executável; caso use gerenciador de arquivos, ative "Executar como programa" / "Run in Terminal")*
   - *Nota:* Se rodar direto de um clone do repositório sem `dist/` compilado, os scripts executam `npm install` + `npm run build` automaticamente na primeira vez.
3. O navegador abre automaticamente em **`http://127.0.0.1:4321`** (acesso apenas local).
4. *(Opcional)* Clique em **`CONTA / LOGIN`** no canto superior direito para conectar sua conta:
   - **Libretro Thumbnails:** **já vem ativo sem login** — baixa capas oficiais No-Intro com fallback automático **`Named_Boxarts` → `Named_Titles` → `Named_Snaps`** (não inclui ano/gênero/sinopse).
   - **TheGamesDB:** crie conta gratuita em `https://thegamesdb.net/`, gere sua **API Key** e clique em **`VALIDAR & SALVAR`**.
5. Clique em **`PASTA`** para abrir o seletor de pastas do sistema (Explorer no Windows, Finder no macOS, Zenity/Kdialog no Linux) ou digite/cole diretamente o caminho de **`ShadowGBA/roms/gba/`**, escolha a região (`USA`, `EUR`, `BR`, `JPN`) e clique em **`ESCANEAR`** (ao escolher pela janela **`PASTA`**, o scan roda automaticamente).
   - As últimas **8 pastas** escaneadas ficam salvas no histórico local do navegador (chips de acesso rápido + autocomplete).
   - Use o filtro rápido por nome/título e status (**`Todas`**, **`Pendentes / Ausentes / Falhas`**, **`OK / Ignoradas`**) para focar nos jogos que ainda precisam de capa.
   - Clique em **`ABRIR COVERS/`** para abrir a pasta `covers/` diretamente no gerenciador de arquivos do sistema (`explorer.exe` / `open` / `xdg-open`, sem `shell`).
   - Metadados já existentes em `covers/<rom>.txt` são carregados automaticamente no painel lateral e no **Preview PSP (`480×272`)**.
6. Clique em **`BUSCAR CAPAS`** (ou ajuste um jogo individualmente):
   - Arquivos já existentes (capa + `.txt`) são ignorados automaticamente no modo incremental (marque **Sobrescrever existentes** se quiser atualizar).
   - Quando apenas **Libretro Thumbnails** está selecionado, o lote roda com até **4 downloads em paralelo** (com **TheGamesDB** o padrão seguro é **1** por vez, preservando rate limits e ordem).
   - Se a primeira fonte trouxer metadados **sem capa** (ou com campos em branco), o scraper consulta automaticamente as próximas fontes habilitadas para completar.
   - Para um único jogo (ex.: quando 3 de 10 falham), edite o campo **Nome de pesquisa** (não altera o arquivo da ROM) e clique em **`BUSCAR ESTE JOGO`** (ou **`Enter`** / botão **`↻`** direto na linha da lista). Os arquivos continuam sendo salvos como `covers/<nome_original_da_rom>.png|.txt`. Você também pode usar **`ENVIAR CAPA`** ou **arrastar e soltar** um PNG/JPEG diretamente sobre o quadro de capa (`POST /api/cover/upload`, até `4 MB` convertido para `124×84` PNG).
   - Marque **Exportar gamelist.xml** se também usar Batocera/EmulationStation.
   - O **Preview PSP (`480×272`)** replica a mesma quebra de **3 linhas × 38 colunas** (`source/src/metadata.c`) e truncamento de título (`source/src/gui.c`) exibidos no console.

### 2. Modo CLI (linha de comando)

```bash
node dist-server/server/cli.js \
  --dir "/caminho/para/ShadowGBA/roms/gba" \
  --sources thegamesdb,libretro \
  --region us \
  --export-xml
```

Flags disponíveis:
- `--dir <pasta>` *(obrigatório)* — aponte para `ShadowGBA/roms/gba/` (ou `ShadowGBA/`, que é resolvido automaticamente)
- `--sources <lista>` — `thegamesdb`, `libretro` (padrão: os dois, nessa ordem)
- `--region <cod>` — `us`, `eu`, `br`, `jp` (padrão: `us`)
- `--overwrite` — rebaixa e sobrescreve capas e `.txt` existentes
- `--export-xml` — gera `gamelist.xml` na pasta de ROMs

---

## 🔧 Ordem de Leitura no Emulador PSP

Para referência, `source/src/cover.c` e `source/src/metadata.c` procuram os arquivos nesta ordem:
1. `<cover_directory>/<nome_da_rom>.png|.txt` *(caso você defina `cover_directory` manualmente em `dir.ini`)*
2. **`<pasta_atual_das_roms>/covers/<nome_da_rom>.png|.txt`** *(padrão usado pelo scraper: `ShadowGBA/roms/gba/covers/`)*
3. `<ShadowGBA>/covers/<nome_da_rom>.png|.txt`

---

## 🧪 Desenvolvimento e Testes (repositório)

```bash
cd tools/scraper
npm install
npm test        # compila TS do servidor e roda os 25 testes (node --test)
npm run build   # gera dist/ (Svelte 5 + Vite) e dist-server/ (Node.js)
npm start       # inicia em http://127.0.0.1:4321
```

## 🔌 Rotas da API Local (`127.0.0.1:4321`)

- `GET /api/config` — status dos provedores configurados (nunca expõe segredos)
- `POST /api/auth/login` / `POST /api/auth/logout` — validação e gravação em `.env.local`
- `POST /api/pick-folder` — abre o seletor nativo de pastas do sistema (Windows Explorer `IFileOpenDialog` / macOS `osascript` / Linux `zenity`/`kdialog`, sem `shell`) e redireciona raiz `ShadowGBA/` → `roms/gba/`
- `POST /api/scan` — lista ROMs (redirecionando raiz `ShadowGBA/` → `roms/gba/`)
- `POST /api/scrape` / `GET /api/status` — busca em lote incremental e progresso
- `POST /api/scrape-one` — busca individual com `query` customizada opcional (`409` se houver lote ativo)
- `GET /api/metadata` — lê `covers/<rom>.txt` existente (anti-traversal)
- `GET /api/cover` — serve `covers/<rom>.png` (anti-traversal)
- `POST /api/cover/upload` — envia PNG/JPEG (até `4 MB`, JSON `<= 6 MB`) e grava `124×84` PNG atomicamente
- `POST /api/open-covers` — abre `<romDir>/covers/` no gerenciador de arquivos do sistema (`shell: false`, anti-traversal; `400` se `romDir` inválido, `500` se opener falhar)

## ❓ Solução de Problemas

- **Capa baixada mas sem ano/gênero/sinopse:** isso acontece quando apenas **Libretro Thumbnails** está ativo (ele fornece somente imagens). Conecte **TheGamesDB** (`API Key`) em **`CONTA / LOGIN`** e rode novamente com **Sobrescrever existentes** (ou use **`BUSCAR ESTE JOGO`**).
- **ROM não encontrada:** edite o campo **Nome de pesquisa** para o nome oficial No-Intro (ex.: `Pokemon - Emerald Version`) e clique em **`BUSCAR ESTE JOGO`** (ou **`↻`** na lista). O provedor Libretro consulta `raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance/master/` na ordem **`Named_Boxarts` → `Named_Titles` → `Named_Snaps`** com variações de região automaticamente. Para romhacks sem arte nas APIs, use **`ENVIAR CAPA`**.
