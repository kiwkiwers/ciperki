#!/bin/sh
# Rebuilds ui/engine.js (the engine as WebAssembly inside a script). Needs emscripten and Eigen 3 (only sample import uses Eigen).
cd "$(dirname "$0")" && emcc wasm.cpp -std=c++17 -O3 -msimd128 -msse2 -ffast-math -fno-exceptions -fno-rtti -DEIGEN_DONT_VECTORIZE -I"${EIGEN:-/usr/include/eigen3}" \
  -s STANDALONE_WASM=1 -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=33554432 -s TOTAL_STACK=1048576 --no-entry -s ERROR_ON_UNDEFINED_SYMBOLS=1 -o /tmp/engine.wasm &&
  { printf '/* built from engine/ by engine/build-wasm.sh */\nconst CK_WASM="'; base64 -w0 /tmp/engine.wasm; printf '";\n'; } > ../ui/engine.js && ls -l /tmp/engine.wasm ../ui/engine.js
