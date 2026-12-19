#!/bin/sh
# Builds the PC preview of Black Circuit 3D (the first-person 3DS game) into
# one self-contained page, web/Black_Circuit_3D.html.
# Usage: pc/build_3d.sh   (needs clang and wasm-ld 15 or later, and node)
set -e
cd "$(dirname "$0")/.."
mkdir -p pc/build
clang --target=wasm32 -std=c99 -O2 -ffreestanding -nostdlib -fno-builtin-memset -fno-builtin-memcpy \
    -Wall -Wextra -Wno-unused-parameter -isystem pc/libc/include -DBC_WEB \
    -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=1048576 -Wl,--strip-all \
    -o pc/build/black_circuit_3d.wasm \
    pc/bc_fp_web.c pc/libc/libc.c core/bc_core.c shared/bc_app.c shared/bc_scene.c shared/fp/bc_fp.c shared/fp/bc_life.c shared/fp/bc_walk.c shared/fp/bc_soft.c \
    shared/fp/bc_gun.c shared/fp/generated/bc_walk_data.c shared/fp/generated/bc_sfx_data.c shared/generated/bc_assets_data.c shared/generated/bc_tex_3ds.c
node pc/pack_web.mjs pc/build/black_circuit_3d.wasm pc/shell_3d.html web/Black_Circuit_3D.html
