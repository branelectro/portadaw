#!/bin/sh
# Builds web/portadaw.wasm from the engine sources using the official Emscripten
# container (podman or docker). No Emscripten install needed.
set -e
cd "$(dirname "$0")/.."
RT=$(command -v podman || command -v docker)
$RT run --rm -v "$PWD":/src:Z -w /src docker.io/emscripten/emsdk:latest \
  em++ -O2 -ffast-math -std=c++20 -DPORTADAW_WEB \
  -sSTANDALONE_WASM=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sMAXIMUM_MEMORY=2GB \
  -sFILESYSTEM=0 -sERROR_ON_UNDEFINED_SYMBOLS=1 --no-entry \
  web/wasm_api.cpp src/engine.cpp src/tape.cpp -o web/portadaw.wasm
echo "export const VERSION = '$(./version.sh)';" > web/version.js
cp "docs/PORTADAW 414 MKII Browser Manual.pdf" web/manual.pdf      # the Manual link in the page header
ls -l web/portadaw.wasm web/version.js web/manual.pdf
