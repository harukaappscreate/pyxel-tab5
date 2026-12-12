#!/bin/bash
# usage: run_host.sh <micropython> <fakeroot>   (env: SHOTS, TAPS, PAD, SCALE, OUT)
# Copies modules/ and sd_games/ into <fakeroot> (keeps launch.txt / lasterr.txt).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
MP="$1"; ROOT="$2"
mkdir -p "$ROOT/lib" "$ROOT/sd"
cp "$HERE"/../../micropython/modules/*.py "$ROOT/lib/"
mkdir -p "$ROOT/lib/pyxel" && cp "$HERE"/../../micropython/modules/pyxel/*.py "$ROOT/lib/pyxel/"
rm -f "$ROOT/lib/main.py" "$ROOT/lib/pyxel.py"
cp -r "$HERE"/../../micropython/sd_games/* "$ROOT/sd/"
cd "$ROOT"
PYXEL_FAKEROOT="$ROOT" "$MP" "$HERE/host_run.py" "$ROOT"
