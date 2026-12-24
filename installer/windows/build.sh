#!/usr/bin/env bash
# Build the mathanim MinGW-w64 SDK MSI installer.
#
# Usage:
#   installer/windows/build.sh [--payload DIR] [--output FILE] [--ca DLL]
#
# Defaults:
#   - payload: dist/mathanim-0.1.0-mingw64-slim.zip, or assembled from
#     build-mingw/ in the repository root.
#   - output:  dist/mathanim-0.1.0-win64.msi
#
# On Windows with WiX 4 installed (wix.exe on PATH):
#   installer/windows/build.sh
#
# On Linux (cross compile custom action with x86_64-w64-mingw32-g++, run WiX 4
# through Wine with the Windows .NET runtime):
#   WIX_DLL=/path/to/wix.dll WIN_DOTNET=/path/to/dotnet.exe installer/windows/build.sh
#
# NOTE: when running WiX under Wine, the locale must map Wine's ANSI code page
# to 936 (e.g. LANG=zh_CN.GBK LC_ALL=zh_CN.GBK). Otherwise Wine's MSI database
# import decodes the CP936 IDT files as CP1252 and Chinese UI text turns into
# mojibake. The script sets this automatically for the Wine build.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
VERSION="0.1.0"
OUTPUT="$REPO/dist/mathanim-${VERSION}-win64.msi"
PAYLOAD_DIR=""
CA_DLL=""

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
        --ca)
            [ $# -ge 2 ] || { echo "error: --ca needs an argument" >&2; exit 2; }
            CA_DLL="$2"; shift 2 ;;
        --ca=*)
            CA_DLL="${1#*=}"; shift ;;
        -h|--help)
            sed -n '2,26p' "$0"; exit 0 ;;
        *)
            echo "error: unknown argument: $1" >&2; exit 2 ;;
    esac
done

TMP="$(mktemp -d "${TMPDIR:-/tmp}/mathanim-msi-build.XXXXXX")"
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT HUP INT TERM

# ---- 1. prepare the slim payload -----------------------------------------
if [ -z "$PAYLOAD_DIR" ]; then
    SLIM_ZIP="$REPO/dist/mathanim-${VERSION}-mingw64-slim.zip"
    if [ -f "$SLIM_ZIP" ]; then
        PAYLOAD_DIR="$TMP/payload"
        mkdir -p "$PAYLOAD_DIR"
        unzip -q "$SLIM_ZIP" -d "$PAYLOAD_DIR"
    elif [ -d "$REPO/build-mingw" ]; then
        PAYLOAD_DIR="$TMP/payload"
        mkdir -p "$PAYLOAD_DIR/lib" "$PAYLOAD_DIR/bin" "$PAYLOAD_DIR/include/mathanim"
        cp -a "$REPO/include/mathanim/." "$PAYLOAD_DIR/include/mathanim/"
        rm -f "$PAYLOAD_DIR/include/mathanim/version.hpp.in"
        if [ -f "$REPO/build-mingw/generated/mathanim/version.hpp" ]; then
            cp "$REPO/build-mingw/generated/mathanim/version.hpp" "$PAYLOAD_DIR/include/mathanim/version.hpp"
        fi
        cp "$REPO/build-mingw/libmathanim.a" "$PAYLOAD_DIR/lib/libmathanim.a"
        cp "$REPO/build-mingw/libmathanim.dll.a" "$PAYLOAD_DIR/lib/libmathanim.dll.a"
        cp "$REPO/build-mingw/libmathanim.dll" "$PAYLOAD_DIR/bin/libmathanim.dll"
    else
        echo "error: no payload found; run the MinGW-w64 cross build first or pass --payload DIR" >&2
        exit 1
    fi
fi
if [ ! -d "$PAYLOAD_DIR/include/mathanim" ] || [ ! -f "$PAYLOAD_DIR/lib/libmathanim.a" ] || [ ! -f "$PAYLOAD_DIR/bin/libmathanim.dll" ]; then
    echo "error: invalid payload directory: $PAYLOAD_DIR" >&2
    exit 1
fi

# ---- 2. compile the native custom action DLL -----------------------------
if [ -z "$CA_DLL" ]; then
    CA_DLL="$TMP/mathanim_ca.dll"
    CXX="${CXX_MINGW:-x86_64-w64-mingw32-g++}"
    if ! command -v "$CXX" >/dev/null 2>&1; then
        echo "error: $CXX not found; install g++-mingw-w64-x86-64 or pass --ca DLL" >&2
        exit 1
    fi
    "$CXX" -std=c++17 -Os -s -ffunction-sections -fdata-sections \
        -shared -static -static-libgcc -static-libstdc++ -Wl,--gc-sections \
        "$HERE/ca.cpp" -o "$CA_DLL" \
        -lmsi -lole32 -luuid -lshell32 -luser32 -ladvapi32
fi

# ---- 3. generate payload component fragment and build MSI ----------------
if [ -n "${WIX_DLL:-}" ]; then
    : "${WIN_DOTNET:?set WIN_DOTNET to the Windows dotnet.exe path}"
    WINE_BIN="${WINE:-wine}"
    wine_path() {
        local p="$1"
        p="${p//\//\\}"
        printf 'Z:%s' "$p"
    }
    python3 "$HERE/gen_payload_wxs.py" --payload "$PAYLOAD_DIR" \
        --out "$TMP/payload.generated.wxs" --source-prefix 'Z:'
    mkdir -p "$(dirname "$OUTPUT")"
    OUTPUT_ABS="$(cd "$(dirname "$OUTPUT")" && pwd)/$(basename "$OUTPUT")"
    LANG=zh_CN.GBK LC_ALL=zh_CN.GBK "$WINE_BIN" "$WIN_DOTNET" "$WIX_DLL" build \
        "$(wine_path "$HERE/mathanim.wxs")" \
        "$(wine_path "$TMP/payload.generated.wxs")" \
        -arch x64 \
        -d "CaDll=$(wine_path "$CA_DLL")" \
        -d "BannerBmp=$(wine_path "$HERE/assets/banner.bmp")" \
        -o "$(wine_path "$OUTPUT_ABS")"
else
    python3 "$HERE/gen_payload_wxs.py" --payload "$PAYLOAD_DIR" \
        --out "$TMP/payload.generated.wxs"
    mkdir -p "$(dirname "$OUTPUT")"
    if command -v wix >/dev/null 2>&1; then
        wix build "$HERE/mathanim.wxs" "$TMP/payload.generated.wxs" \
            -arch x64 \
            -d "CaDll=$CA_DLL" \
            -d "BannerBmp=$HERE/assets/banner.bmp" \
            -o "$OUTPUT"
    elif command -v wix.exe >/dev/null 2>&1; then
        wix.exe build "$HERE/mathanim.wxs" "$TMP/payload.generated.wxs" \
            -arch x64 \
            -d "CaDll=$CA_DLL" \
            -d "BannerBmp=$HERE/assets/banner.bmp" \
            -o "$OUTPUT"
    else
        echo "error: wix not found. Install WiX Toolset v4 (dotnet tool install --global wix --version 4.0.4)," >&2
        echo "       or set WIX_DLL and WIN_DOTNET to run WiX under Wine on Linux." >&2
        exit 1
    fi
fi

echo "Built $OUTPUT ($(stat -c%s "$OUTPUT" 2>/dev/null || stat -f%z "$OUTPUT") bytes)"
