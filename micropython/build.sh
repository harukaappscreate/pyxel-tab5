#!/bin/bash
# Build MicroPython + Pyxel (microSD launcher) for M5Stack Tab5 and write one
# merged image: ../dist/pyxel_tab5_micropython_full.bin (flash at 0x0).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export IDF_TOOLS_PATH="${IDF_TOOLS_PATH:-$HERE/../../.espressif}"
export IDF_PATH="${IDF_PATH:-$HERE/../../esp-idf}"
export IDF_PYTHON_CHECK_CONSTRAINTS=no
. "$IDF_PATH/export.sh" > /dev/null
MPY="$HERE/../../micropython"
make -C "$MPY/mpy-cross" -j8 > /dev/null
python3 "$HERE/tools/gen_consts.py" > /dev/null
cd "$HERE"
idf.py -B build -D MICROPY_DIR="$MPY" build
mkdir -p "$HERE/../dist"
idf.py -B build merge-bin -o "$HERE/../dist/pyxel_tab5_micropython_full.bin"
ls -la "$HERE/../dist"
