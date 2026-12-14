#!/bin/bash
# Build the Tab5 firmware on the Mac (after setup_mac_build.sh).
#   ./build_mac.sh        MicroPython + Pyxel (launcher)  -> pyxel-tab5/dist/pyxel_tab5_micropython_full.bin
#   ./build_mac.sh full   standalone CUBE DASH            -> pyxel-tab5/dist/pyxel_tab5_full.bin
#   ./build_mac.sh both
# The first time, the old dist/ is copied next to the repository as
# ../tab5_dist_before/ (flash_mac.sh before writes it back).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
BASE="$(cd "$REPO/.." && pwd)"
export IDF_PATH="$HOME/esp/esp-idf"
export IDF_TOOLS_PATH="$HOME/.espressif"
WHAT="${1:-mp}"

[ -d "$BASE/tab5_dist_before" ] || cp -R "$REPO/dist" "$BASE/tab5_dist_before"
START=$(date +%s)
if [ "$WHAT" = mp ] || [ "$WHAT" = both ]; then
    (cd "$REPO/micropython" && ./build.sh)
fi
if [ "$WHAT" = full ] || [ "$WHAT" = both ]; then
    (cd "$REPO" && ./build.sh)
fi
echo
echo "BUILD DONE in $(( $(date +%s) - START )) s"
shasum -a 256 "$REPO"/dist/*.bin
