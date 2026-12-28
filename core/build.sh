#!/bin/sh
# Compiles the core to core/silt.wasm. Needs clang and lld with the wasm32 target, plus
# wasi-libc and the wasm32 compiler runtime (Ubuntu: clang lld wasi-libc libclang-rt-18-dev-wasm32).
set -e
cd "$(dirname "$0")"
SRC="$(ls box2d/src/*.c | grep -v timer.c)"
${CC:-clang} --target=wasm32-wasi -mexec-model=reactor -O3 -flto -fvisibility=hidden -msimd128 \
  -D__SSE__ -D__SSE2__ -D__EMSCRIPTEN__ -DNDEBUG -fno-math-errno -fno-trapping-math -Wno-everything \
  -Icompat -Ibox2d/include -Ibox2d/src src/*.c platform/platform.c $SRC \
  -Wl,--strip-all -Wl,--export-dynamic -Wl,--gc-sections -Wl,-z,stack-size=1048576 -o "${1:-silt.wasm}"
