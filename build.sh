#!/bin/bash
# Rebuild the Tab5 firmware and the single merged image (dist/pyxel_tab5_full.bin).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export IDF_TOOLS_PATH="${IDF_TOOLS_PATH:-$HERE/../.espressif}"
export IDF_PATH="${IDF_PATH:-$HERE/../esp-idf}"
export IDF_PYTHON_CHECK_CONSTRAINTS=no
. "$IDF_PATH/export.sh" > /dev/null
cd "$HERE/firmware"
idf.py build
mkdir -p "$HERE/dist"
idf.py merge-bin -o "$HERE/dist/pyxel_tab5_full.bin"
ls -la "$HERE/dist"
