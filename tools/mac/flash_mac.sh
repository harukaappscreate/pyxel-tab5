#!/bin/bash
# Write the built firmware to the Tab5 (USB-C to the Mac).
#   ./flash_mac.sh          MicroPython + Pyxel (launcher)
#   ./flash_mac.sh full     standalone CUBE DASH
#   ./flash_mac.sh before   the MicroPython firmware saved by build_mac.sh (../tab5_dist_before)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
BASE="$(cd "$REPO/.." && pwd)"
case "${1:-mp}" in
    mp) BIN="$REPO/dist/pyxel_tab5_micropython_full.bin" ;;
    full) BIN="$REPO/dist/pyxel_tab5_full.bin" ;;
    before) BIN="$BASE/tab5_dist_before/pyxel_tab5_micropython_full.bin" ;;
    *) echo "usage: $0 [mp|full|before]"; exit 1 ;;
esac
[ -f "$BIN" ] || { echo "Not found: $BIN"; exit 1; }

PORTS=( $(ls /dev/cu.usbmodem* 2> /dev/null || true) )
if [ "${#PORTS[@]}" -ne 1 ]; then
    echo "Tab5 port: found ${#PORTS[@]} (${PORTS[*]:-none}). Connect only the Tab5 with USB-C and try again."
    exit 1
fi
export IDF_PATH="$HOME/esp/esp-idf"
export IDF_TOOLS_PATH="$HOME/.espressif"
. "$IDF_PATH/export.sh" > /dev/null
echo "writing $(basename "$BIN") ($(shasum -a 256 "$BIN" | cut -c1-8)) to ${PORTS[0]}"
python -m esptool --chip esp32p4 --port "${PORTS[0]}" --baud 460800 write_flash 0x0 "$BIN"
echo "FLASH DONE"
