#!/usr/bin/env bash
# Build the extensionless self-extracting Linux/Termux installer/builder for
# mathanim. It embeds BOTH the MinGW-w64 Windows SDK payload and the pure C++17
# source tree, so the resulting portable bash script (no arch-specific binary)
# can build native programs and render videos on x86_64, aarch64, armv7l, ...
# Linux and inside Termux (Android).
#
# Usage:
#   installer/linux/build.sh [--payload DIR] [--output FILE]
#
# If --payload is omitted, the payload is taken from
# dist/mathanim-<ver>-mingw64-slim.zip when present, otherwise assembled from
# build-mingw/ output in the repository root.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
VERSION="0.1.0"
OUTPUT="$REPO/dist/mathanim-${VERSION}-mingw64-linux-installer"
PAYLOAD_DIR=""

while [ $# -gt 0 ]; do
    case "$1" in
        --payload)
            [ $# -ge 2 ] || { echo "error: --payload needs an argument" >&2; exit 2; }
            PAYLOAD_DIR="$2"; shift 2 ;;
        --payload=*)
            PAYLOAD_DIR="${1#*=}"; shift ;;
        --output)
            [ $# -ge 2 ] || { echo "error: --output needs an argument" >&2; exit 2; }
            OUTPUT="$2"; shift 2 ;;
        --output=*)
            OUTPUT="${1#*=}"; shift ;;
        -h|--help)
            sed -n '2,15p' "$0"; exit 0 ;;
        *)
            echo "error: unknown argument: $1" >&2; exit 2 ;;
    esac
done

TMPDIR_BUILD="$(mktemp -d "${TMPDIR:-/tmp}/mathanim-linux-installer-build.XXXXXX")"
cleanup() { rm -rf "$TMPDIR_BUILD"; }
trap cleanup EXIT HUP INT TERM

STAGE="$TMPDIR_BUILD/payload"

if [ -z "$PAYLOAD_DIR" ]; then
    SLIM_ZIP="$REPO/dist/mathanim-${VERSION}-mingw64-slim.zip"
    if [ -f "$SLIM_ZIP" ]; then
        mkdir -p "$STAGE"
        unzip -q "$SLIM_ZIP" -d "$STAGE"
    elif [ -d "$REPO/build-mingw" ]; then
        mkdir -p "$STAGE/lib" "$STAGE/bin" "$STAGE/include/mathanim"
        cp -a "$REPO/include/mathanim/." "$STAGE/include/mathanim/"
        rm -f "$STAGE/include/mathanim/version.hpp.in"
        if [ -f "$REPO/build-mingw/generated/mathanim/version.hpp" ]; then
            cp "$REPO/build-mingw/generated/mathanim/version.hpp" "$STAGE/include/mathanim/version.hpp"
        fi
        cp "$REPO/build-mingw/libmathanim.a" "$STAGE/lib/libmathanim.a"
        cp "$REPO/build-mingw/libmathanim.dll.a" "$STAGE/lib/libmathanim.dll.a"
        cp "$REPO/build-mingw/libmathanim.dll" "$STAGE/bin/libmathanim.dll"
    else
        echo "error: no payload found; run Windows cross build first or pass --payload DIR" >&2
        exit 1
    fi
else
    STAGE="$PAYLOAD_DIR"
    if [ ! -d "$STAGE/include/mathanim" ] || [ ! -f "$STAGE/lib/libmathanim.a" ] || [ ! -f "$STAGE/bin/libmathanim.dll" ]; then
        echo "error: invalid payload directory: $STAGE (need include/mathanim, lib/libmathanim.a, bin/libmathanim.dll)" >&2
        exit 1
    fi
fi

# ---- add the pure-C++17 native source tree for cross-arch video builds ----
NATIVE_STAGE="$STAGE/native"
if [ ! -d "$NATIVE_STAGE/src" ]; then
    mkdir -p "$NATIVE_STAGE/include" "$NATIVE_STAGE/generated/mathanim" \
             "$NATIVE_STAGE/examples" "$NATIVE_STAGE/src"
    cp -a "$REPO/include/." "$NATIVE_STAGE/include/"
    cp -a "$REPO/src/." "$NATIVE_STAGE/src/"
    cp -a "$REPO/examples/." "$NATIVE_STAGE/examples/"
    cp "$REPO/CMakeLists.txt" "$NATIVE_STAGE/CMakeLists.txt"
    sed -e 's/@PROJECT_VERSION_MAJOR@/0/g' \
        -e 's/@PROJECT_VERSION_MINOR@/1/g' \
        -e 's/@PROJECT_VERSION_PATCH@/0/g' \
        -e 's/@PROJECT_VERSION@/0.1.0/g' \
        "$REPO/include/mathanim/version.hpp.in" > "$NATIVE_STAGE/generated/mathanim/version.hpp"
fi

if [ ! -f "$HERE/install.sh" ]; then
    echo "error: missing $HERE/install.sh" >&2
    exit 1
fi

mkdir -p "$(dirname "$OUTPUT")"
TMP_OUT="$TMPDIR_BUILD/installer"
cat "$HERE/install.sh" > "$TMP_OUT"
printf '\n__MATHANIM_PAYLOAD_BELOW__\n' >> "$TMP_OUT"
LC_ALL=C tar -czf - -C "$STAGE" include lib bin native >> "$TMP_OUT"
mv "$TMP_OUT" "$OUTPUT"
chmod 0755 "$OUTPUT"

echo "Built $OUTPUT ($(stat -c%s "$OUTPUT") bytes)"
