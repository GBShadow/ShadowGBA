#!/usr/bin/env sh
set -eu

cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

echo "========================================"
echo "  ShadowGBA Scraper (Pixel GBA)"
echo "========================================"
echo

if ! command -v node >/dev/null 2>&1; then
  echo "[ERRO] Node.js 18+ nao encontrado." >&2
  echo "Instale em: https://nodejs.org" >&2
  printf "Pressione Enter para sair..."
  read -r _ || true
  exit 1
fi

if [ ! -f "dist-server/server/index.js" ] || [ ! -f "dist/index.html" ]; then
  echo "[INFO] Compilando ShadowGBA Scraper pela primeira vez..."
  if [ ! -d "node_modules" ]; then
    npm install
  fi
  npm run build
fi

echo "Iniciando em http://127.0.0.1:4321"
echo "Feche esta janela ou pressione Ctrl+C para encerrar."
echo
exec node dist-server/server/index.js
