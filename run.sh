#!/bin/bash
# Configure + build (Release) + launch CHAOS COLLECTION.   ./run.sh [game args...]
set -e
cd "$(dirname "$0")"
if ! command -v cmake >/dev/null; then echo "cmake not found (brew install cmake)"; exit 1; fi
if ! brew --prefix sdl2 >/dev/null 2>&1 && ! [ -e /opt/homebrew/lib/libSDL2.dylib ] && ! [ -e /usr/local/lib/libSDL2.dylib ]; then
  echo "SDL2 not found. Install it once with:  brew install sdl2"; exit 1
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -Wno-dev >/dev/null
cmake --build build -j"$(sysctl -n hw.ncpu 2>/dev/null || echo 4)" --target chaos
exec ./build/chaos "$@"
