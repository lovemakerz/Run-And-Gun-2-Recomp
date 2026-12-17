#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 build_native.py
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
out="$tmp/RunAndGun2-Linux-Natif"
mkdir -p "$out/roms"
gcc -std=c11 -O2 -Isrc linux/check_input.c -o "$out/Test-Manette" -l:libSDL3.so.0 -ldl
cp recomplauncher.json launcher/import_inputs.py "$out/"
cp LICENSE linux/{Jouer.sh,prepare.py,LINUX.md,menu.bmp,DejaVu-LICENSE.txt} "$out/"
mkdir "$out/src"
cp src/rom_manifest.json "$out/src/"
cp private/RunAndGun2 build_native.py prepare_graphics.py THIRD_PARTY_NOTICES.txt "$out/"
if [[ -n ${LIBRA_DIR:-} ]]; then
    CRT_OUT="$out/crt" linux/crt/build.sh
else
    echo "LIBRA_DIR absent, paquet SDL sans filtres Vulkan additionnels." >&2
fi
tar -C "$tmp" -czf "../RunAndGun2-Linux-Natif.tar.gz" RunAndGun2-Linux-Natif
