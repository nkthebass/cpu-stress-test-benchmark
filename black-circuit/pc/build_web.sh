#!/bin/sh
# Builds the PC (browser) version: compiles the shared C code to WebAssembly
# with clang and packs it into one self-contained HTML page.
# Usage: pc/build_web.sh   (needs clang and wasm-ld 15 or later, and node)
set -e
cd "$(dirname "$0")/.."
mkdir -p pc/build
clang --target=wasm32 -std=c99 -O2 -ffreestanding -nostdlib -fno-builtin-memset -fno-builtin-memcpy \
    -Wall -Wextra -Wno-unused-parameter -isystem pc/libc/include -DBC_WEB \
    -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=1048576 -Wl,--strip-all \
    -o pc/build/black_circuit.wasm \
    pc/bc_web.c pc/libc/libc.c core/bc_core.c shared/bc_app.c shared/bc_scene.c shared/bc_render.c \
    shared/bc_sound.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c
node pc/pack_web.mjs pc/build/black_circuit.wasm pc/shell.html web/Black_Circuit_Director.html
