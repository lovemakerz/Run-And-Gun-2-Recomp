#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
python3 -I import_inputs.py
for file in rungun2.zip konamigx.zip; do
    if [[ ! -s roms/$file ]]; then
        echo "Archive absente : $PWD/roms/$file" >&2
        if [[ ! -t 2 ]] && command -v zenity >/dev/null; then
            zenity --error --no-markup --text="Archive absente : $PWD/roms/$file"
        fi
        exit 1
    fi
done
exec 9>.session.lock
flock -n 9 || { echo "Jeu déjà ouvert" >&2; exit 1; }
python3 -I -c 'import sys,runpy; sys.path.insert(0,"."); runpy.run_path("prepare.py")'
if [[ ${1:-} == --prepare ]]; then exit 0; fi
mkdir -p diagnostics
export RG_RENDERER="${RG_RENDERER:-vulkan}"
exec >diagnostics/game.log 2>&1
if [[ ${1:-} == --test ]]; then
    mkdir -p diagnostics/test
    cd diagnostics/test
    exec ../../RunAndGun2 ../../private/main_image.bin ../../private/sound_padded.bin ../../private/samples.bin 150000000 ../../private/graphics
fi
exec ./RunAndGun2
