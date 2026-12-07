#!/bin/sh
# Play this build of the game in the browser, locally: builds the
# WebAssembly version (web/sternensturm.*) and serves it with the minimal
# player in dev/web-preview/ (a plain terminal-like screen).
#   ./dev/web-preview.sh          http://127.0.0.1:8000/
#   ./dev/web-preview.sh 9000     another port
# Ctrl+C stops the server and removes the temporary folder.
set -e
cd "$(dirname "$0")/.."
PORT=${1:-8000}

echo "== Building the WebAssembly version"
if command -v em++ >/dev/null 2>&1; then make -s wasm; else make -s wasm-docker; fi

OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
trap 'exit 0' INT TERM
cp dev/web-preview/index.html web/sternensturm.js web/sternensturm.wasm "$OUT/"

echo "== Open http://127.0.0.1:$PORT/   ($(cat web/version.txt); click the game, Ctrl+C here to stop)"
python3 -m http.server "$PORT" --bind 127.0.0.1 --directory "$OUT"
