#!/bin/bash
# One-time setup on the Mac (Apple Silicon) for building the Tab5 firmware.
# Downloads about 3 GB and takes 20-40 minutes. Safe to run again: finished
# steps are skipped.
#
#   ESP-IDF v5.5.2      -> ~/esp/esp-idf (tools in ~/.espressif)
#   Rust nightly-2026-11-19 + rust-src, copied to ~/esp/rust-esp-nightly,
#     patched (pyxel-tab5/rust-std-espidf-stat.patch) and linked as "esp-nightly"
#   MicroPython 68993f3 -> next to this repository: ../micropython
#   mdns (esp-protocols mdns-v1.3.2) -> ../mp_components/espressif__mdns
#     (the build scripts look for these two next to the repository)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"     # this repository (tools/mac/../..)
BASE="$(cd "$REPO/.." && pwd)"         # the folder that holds it
ESP="$HOME/esp"
IDF_VER=v5.5.2
RUST_NIGHTLY=nightly-2026-11-19
MPY_COMMIT=68993f3
MDNS_TAG=mdns-v1.3.2

step() { echo; echo "=== $* ==="; }
need() { command -v "$1" > /dev/null || { echo "Not found: $1  ($2)"; exit 1; }; }

need git "run: xcode-select --install"
need python3 "install Python 3"
need rustup "install Rust from https://rustup.rs"
[ -d "$REPO" ] || { echo "Not found: $REPO"; exit 1; }

step "1/4 ESP-IDF $IDF_VER"
mkdir -p "$ESP"
if [ ! -d "$ESP/esp-idf" ]; then
    git clone -b "$IDF_VER" --depth 1 --recursive --shallow-submodules \
        https://github.com/espressif/esp-idf.git "$ESP/esp-idf"
else
    echo "already there: $ESP/esp-idf ($(git -C "$ESP/esp-idf" describe --tags 2>/dev/null || echo '?'))"
fi
export IDF_TOOLS_PATH="$HOME/.espressif"
"$ESP/esp-idf/install.sh" esp32p4

step "2/4 Rust $RUST_NIGHTLY as esp-nightly"
rustup toolchain install "$RUST_NIGHTLY" --profile minimal --component rust-src
TC="$ESP/rust-esp-nightly"
if [ -f "$TC/.pyxel-patched" ]; then
    echo "already there: $TC"
else
    # Leftovers from an unfinished try are moved (not deleted) to ~/esp/_old/.
    for LEFT in "$TC" "$TC.part"; do
        if [ -e "$LEFT" ]; then
            mkdir -p "$ESP/_old"
            echo "moving the unfinished $LEFT to $ESP/_old/ (you can delete it later)"
            mv "$LEFT" "$ESP/_old/$(basename "$LEFT").$(date +%Y%m%d%H%M%S)"
        fi
    done
    SYSROOT="$(rustup run "$RUST_NIGHTLY" rustc --print sysroot)"
    TMP="$TC.part"
    echo "copying $SYSROOT (about a minute)"
    cp -R "$SYSROOT" "$TMP"
    # The patch changes 2 files (std/src/sys/fs/unix.rs, std/src/os/espidf/fs.rs).
    # Split it per file and patch each one by its path under the toolchain.
    # --batch: never stop to ask a question (it would wait forever).
    PDIR="$(mktemp -d)"
    awk -v d="$PDIR" '/^--- /{n++} {print > (d "/part" n ".diff")}' "$REPO/rust-std-espidf-stat.patch"
    for P in "$PDIR"/part*.diff; do
        REL="$(sed -n '2s#^+++ [^[:space:]]*/rust-esp-nightly/\([^[:space:]]*\).*#\1#p' "$P")"
        if [ -z "$REL" ] || [ ! -f "$TMP/$REL" ]; then
            echo "patch target not found: $REL"; exit 1
        fi
        echo "checking $REL"
        patch --batch --forward --dry-run "$TMP/$REL" < "$P"
    done
    for P in "$PDIR"/part*.diff; do
        REL="$(sed -n '2s#^+++ [^[:space:]]*/rust-esp-nightly/\([^[:space:]]*\).*#\1#p' "$P")"
        echo "patching $REL"
        patch --batch --forward "$TMP/$REL" < "$P"
    done
    touch "$TMP/.pyxel-patched"
    mv "$TMP" "$TC"
fi
rustup toolchain link esp-nightly "$TC"
rustup run esp-nightly rustc --version

step "3/4 MicroPython $MPY_COMMIT"
if [ ! -d "$BASE/micropython" ]; then
    git clone --filter=blob:none https://github.com/micropython/micropython.git "$BASE/micropython"
fi
git -C "$BASE/micropython" checkout -q "$MPY_COMMIT"
git -C "$BASE/micropython" submodule update --init --filter=blob:none lib/berkeley-db-1.xx lib/micropython-lib
git -C "$BASE/micropython" log --oneline -1

step "4/4 mdns ($MDNS_TAG)"
if [ ! -d "$BASE/mp_components/espressif__mdns" ]; then
    if [ ! -d "$BASE/_esp-protocols" ]; then
        git clone --depth 1 -b "$MDNS_TAG" https://github.com/espressif/esp-protocols.git "$BASE/_esp-protocols"
    fi
    mkdir -p "$BASE/mp_components"
    cp -R "$BASE/_esp-protocols/components/mdns" "$BASE/mp_components/espressif__mdns"
fi
ls "$BASE/mp_components/espressif__mdns" | head -5

echo
echo "SETUP DONE. Next: bash $HERE/build_mac.sh"
