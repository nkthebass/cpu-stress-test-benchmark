#!/bin/sh
# Cross-compile Blackwater for Windows from Linux (mingw-w64).
#   i686  build -> Blackwater.exe      (Windows XP SP2+ / any 32 or 64-bit Windows)
#   x86_64 build -> Blackwater64.exe   (only used for testing under 64-bit wine)
set -e
cd "$(dirname "$0")"
SRC="src/main_win32.c src/game.c src/world.c src/render.c src/audio.c"
LIBS="-lopengl32 -lglu32 -lwinmm -lgdi32 -luser32 -lkernel32"
CFLAGS="-std=gnu99 -O2 -Wall -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation -DWINVER=0x0501 -D_WIN32_WINNT=0x0501"
XP="-Wl,--major-subsystem-version,5,--minor-subsystem-version,1,--major-os-version,5,--minor-os-version,1"
mkdir -p build
i686-w64-mingw32-windres res/blackwater.rc -O coff -o build/res32.o
i686-w64-mingw32-gcc $CFLAGS -march=pentium3 -mtune=generic -mfpmath=387 -mwindows -static-libgcc $XP \
    $SRC build/res32.o -o Blackwater.exe $LIBS
x86_64-w64-mingw32-windres res/blackwater.rc -O coff -o build/res64.o
x86_64-w64-mingw32-gcc $CFLAGS -mwindows -static-libgcc $SRC build/res64.o -o build/Blackwater64.exe $LIBS
i686-w64-mingw32-strip Blackwater.exe
echo "built Blackwater.exe"
