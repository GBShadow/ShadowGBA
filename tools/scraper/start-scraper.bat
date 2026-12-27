@echo off
cd /d "%~dp0"
where node >nul 2>nul
if errorlevel 1 (
  echo [ShadowGBA Scraper] Node.js 18+ nao encontrado. Instale em https://nodejs.org
  pause
  exit /b 1
)
node dist-server\server\index.js
pause
