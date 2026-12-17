#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${LIBRA_DIR:?Set LIBRA_DIR to the absolute path of the librashader 0.11.2 release build}"
: "${CRT_OUT:?Set CRT_OUT to the destination directory}"
mkdir -p "$CRT_OUT"
cp "$LIBRA_DIR/liblibrashader_capi.so" "$CRT_OUT/"
gcc -std=c11 -O2 -Wall -Wextra -Werror -I. -shared -fPIC linux-crt.c \
    -o "$CRT_OUT/linux-crt.so" -L"$CRT_OUT" -llibrashader_capi \
    -l:libvulkan.so.1 -l:libSDL3.so.0 -Wl,-rpath,'$ORIGIN'
cp -r presets licenses "$CRT_OUT/"
cp README.md "$CRT_OUT/"
