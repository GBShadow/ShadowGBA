#!/usr/bin/env sh
set -eu

# Launcher macOS: duplo clique no Finder abre o Terminal e inicia o ShadowGBA Scraper.
cd "$(dirname "$0")"
exec sh ./start-scraper.sh
