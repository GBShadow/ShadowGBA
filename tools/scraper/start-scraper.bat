@echo off
chcp 65001 >nul
title ShadowGBA Scraper
cd /d "%~dp0"

echo ========================================
echo   ShadowGBA Scraper (Pixel GBA)
echo ========================================
echo.

where node >nul 2>nul
if errorlevel 1 (
  echo [ERRO] Node.js 18+ nao encontrado.
  echo Instale em: https://nodejs.org
  echo.
  pause
  exit /b 1
)

if not exist "dist-server\server\index.js" goto :build
if not exist "dist\index.html" goto :build
goto :run

:build
echo [INFO] Compilando ShadowGBA Scraper pela primeira vez...
if not exist "node_modules" call npm install
call npm run build
if errorlevel 1 (
  echo [ERRO] Falha ao preparar o scraper.
  pause
  exit /b 1
)

:run

echo Iniciando em http://127.0.0.1:4321
echo Feche esta janela ou pressione Ctrl+C para encerrar.
echo.
node dist-server\server\index.js
if errorlevel 1 (
  echo.
  pause
)
