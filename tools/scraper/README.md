# ShadowGBA Scraper (Pixel GBA)

Aplicação companheira multiplataforma (**Windows, Linux e macOS**) para escanear ROMs GBA e gerar capas PNG (`124×84`) + metadados (`covers/<rom>.txt`) prontos para o **ShadowGBA** no PSP, com exportação opcional de `gamelist.xml` (Batocera).

## Requisitos
- **Node.js 18+** (sem Python, sem compilação C++ nativa).

## Como usar (pacote `ShadowGBA-PSP.zip`)
1. **Sem chave (zero-config):** **Libretro Thumbnails** já vem habilitado e baixa capas oficiais No-Intro diretamente (sem metadados de texto).
2. *(Opcional, para metadados completos)* Copie `.env.example` para `.env.local` e preencha suas credenciais gratuitas:
   - **ScreenScraper:** `SCREENSCRAPER_DEV_ID`, `SCREENSCRAPER_DEV_PASS`, `SCREENSCRAPER_USER`, `SCREENSCRAPER_PASS`
   - **TheGamesDB:** `THEGAMESDB_API_KEY`
3. Execute:
   - **Windows:** `start-scraper.bat`
   - **Linux / macOS:** `sh start-scraper.sh`
4. A interface web **Pixel GBA** abre em `http://127.0.0.1:4321`.

## Modo CLI (opcional)
```bash
node dist-server/server/cli.js --dir /caminho/para/roms/gba --sources screenscraper,thegamesdb,libretro --region us --export-xml
```

## Desenvolvimento (repositório)
```bash
cd tools/scraper
npm install
npm test
npm run build
npm start
```
