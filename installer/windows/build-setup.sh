#!/usr/bin/env bash
# Build the native Windows .exe installer/uninstaller for the mathanim
# MinGW-w64 SDK (x64 and x86).
#
# Usage:
#   installer/windows/build-setup.sh [--payload DIR] [--payload-x86 DIR] [--outdir DIR] [--arch x64|x86|all]
#
# Outputs (default in dist/):
#   mathanim-0.1.0-win64-setup.exe   (x64 native PE, GUI + terminal modes)
#   mathanim-0.1.0-win32-setup.exe   (x86 PE, i686 payload/toolchain; GUI + terminal modes)
#
# Requires: x86_64-w64-mingw32-gcc and i686-w64-mingw32-gcc (or set CC_X64 /
# CC_X86 / WINDRES_X64 / WINDRES_X86), Python 3, unzip.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
VERSION="0.1.0"
OUTDIR="$REPO/dist"
PAYLOAD_DIR=""
PAYLOAD_X86_DIR=""
ARCH="all"

while [ $# -gt 0 ]; do
    case "$1" in
        --payload)
            [ $# -ge 2 ] || { echo "error: --payload needs an argument" >&2; exit 2; }
            PAYLOAD_DIR="$2"; shift 2 ;;
        --payload=*)
            PAYLOAD_DIR="${1#*=}"; shift ;;
        --payload-x86)
            [ $# -ge 2 ] || { echo "error: --payload-x86 needs an argument" >&2; exit 2; }
            PAYLOAD_X86_DIR="$2"; shift 2 ;;
        --payload-x86=*)
            PAYLOAD_X86_DIR="${1#*=}"; shift ;;
        --outdir)
            [ $# -ge 2 ] || { echo "error: --outdir needs an argument" >&2; exit 2; }
            OUTDIR="$2"; shift 2 ;;
        --outdir=*)
            OUTDIR="${1#*=}"; shift ;;
        --arch)
            [ $# -ge 2 ] || { echo "error: --arch needs an argument" >&2; exit 2; }
            ARCH="$2"; shift 2 ;;
        --arch=*)
            ARCH="${1#*=}"; shift ;;
        -h|--help)
            sed -n '2,16p' "$0"; exit 0 ;;
        *)
            echo "error: unknown argument: $1" >&2; exit 2 ;;
    esac
done

TMP="$(mktemp -d "${TMPDIR:-/tmp}/mathanim-win-setup-build.XXXXXX")"
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT HUP INT TERM

# ---- 1. prepare the slim payloads (x64 -> mingw64, x86 -> mingw32) --------
RESOLVED_PAYLOAD=""
resolve_payload() {
    local arch="$1" explicit="$2" outdir="$3"
    local tag builddir zipfile
    if [ "$arch" = "x64" ]; then
        tag="mingw64"; builddir="$REPO/build-mingw"
    else
        tag="mingw32"; builddir="$REPO/build-mingw32"
    fi
    RESOLVED_PAYLOAD=""
    if [ -n "$explicit" ]; then
        RESOLVED_PAYLOAD="$explicit"
    else
        zipfile="$REPO/dist/mathanim-${VERSION}-${tag}-slim.zip"
        if [ -f "$zipfile" ]; then
            mkdir -p "$outdir"
            unzip -q "$zipfile" -d "$outdir"
            RESOLVED_PAYLOAD="$outdir"
        elif [ -d "$builddir" ]; then
            mkdir -p "$outdir/lib" "$outdir/bin" "$outdir/include/mathanim"
            cp -a "$REPO/include/mathanim/." "$outdir/include/mathanim/"
            rm -f "$outdir/include/mathanim/version.hpp.in"
            if [ -f "$builddir/generated/mathanim/version.hpp" ]; then
                cp "$builddir/generated/mathanim/version.hpp" "$outdir/include/mathanim/version.hpp"
            fi
            cp "$builddir/libmathanim.a" "$outdir/lib/libmathanim.a"
            cp "$builddir/libmathanim.dll.a" "$outdir/lib/libmathanim.dll.a"
            cp "$builddir/libmathanim.dll" "$outdir/bin/libmathanim.dll"
            RESOLVED_PAYLOAD="$outdir"
        else
            echo "error: no $arch payload found; build with MinGW-w64 first (build-$tag) or pass --payload DIR" >&2
            exit 1
        fi
    fi
    if [ ! -d "$RESOLVED_PAYLOAD/include/mathanim" ] || [ ! -f "$RESOLVED_PAYLOAD/lib/libmathanim.a" ] ||
       [ ! -f "$RESOLVED_PAYLOAD/lib/libmathanim.dll.a" ] || [ ! -f "$RESOLVED_PAYLOAD/bin/libmathanim.dll" ]; then
        echo "error: invalid $arch payload directory: $RESOLVED_PAYLOAD" >&2
        exit 1
    fi
}

resolve_payload x64 "$PAYLOAD_DIR" "$TMP/payload-x64"
X64_PAYLOAD_SRC="$RESOLVED_PAYLOAD"
resolve_payload x86 "${PAYLOAD_X86_DIR:-$PAYLOAD_DIR}" "$TMP/payload-x86"
X86_PAYLOAD_SRC="$RESOLVED_PAYLOAD"

python3 "$REPO/installer/common/pack_payload.py" --payload "$X64_PAYLOAD_SRC" --out "$TMP/payload-x64.bin"
python3 "$REPO/installer/common/pack_payload.py" --payload "$X86_PAYLOAD_SRC" --out "$TMP/payload-x86.bin"

# ---- 2. copy resource sources to temp (relative paths in rc) -------------
cp "$HERE/setup.rc" "$TMP/setup.rc"
cp "$HERE/setup.manifest" "$TMP/setup.manifest"
cp "$HERE/setup.c" "$TMP/setup.c"

mkdir -p "$OUTDIR"

build_one() {
    local tag="$1"
    local cc="$2"
    local windres="$3"
    local strip="$4"
    local outname="$5"
    local payload_bin="$6"
    local adir="$TMP/$tag"
    mkdir -p "$adir"
    cp "$TMP/setup.c" "$TMP/setup.rc" "$TMP/setup.manifest" "$adir/"
    cp "$payload_bin" "$adir/payload.bin"
    (
        cd "$adir"
        "$windres" setup.rc -O coff -o setup_res.o

        # uninstaller (no payload resources)
        "$cc" -std=c11 -Os -s -mconsole -ffunction-sections -fdata-sections \
            -DMATHANIM_UNINSTALLER -finput-charset=UTF-8 \
            -Wl,--gc-sections -static -static-libgcc \
            setup.c setup_res.o -o uninstaller.exe \
            -lole32 -luuid -lshell32 -luser32 -ladvapi32 -lcomctl32 -lgdi32

        # Compile all resources (dialog + manifest + payload + uninstaller)
        # into a single .rsrc input section. Linking two separate .rsrc COFF
        # objects is unreliable in GNU ld for PE32 and can drop resources.
        printf '101 RCDATA "payload.bin"\n102 RCDATA "uninstaller.exe"\n' > payload.rc
        cat setup.rc payload.rc > all.rc
        "$windres" all.rc -O coff -o all_res.o

        # Note: combining -Wl,--gc-sections with -s triggers a GNU ld PE32
        # bug ("(.rsrc) is too large") that can corrupt resource merging, so
        # strip with the external strip tool after linking instead.
        "$cc" -std=c11 -Os -mconsole -ffunction-sections -fdata-sections \
            -finput-charset=UTF-8 -Wl,--gc-sections -static -static-libgcc \
            setup.c all_res.o -o "$outname" \
            -lole32 -luuid -lshell32 -luser32 -ladvapi32 -lcomctl32 -lgdi32
        "$strip" -s "$outname"

        printf '  uninstaller: %s bytes\n' "$(stat -c%s uninstaller.exe)"
    )
    cp "$adir/$outname" "$OUTDIR/$outname"
    printf 'Built %s (%s bytes)\n' "$OUTDIR/$outname" "$(stat -c%s "$OUTDIR/$outname")"
}

case "$ARCH" in
    x64)
        build_one x64 "${CC_X64:-x86_64-w64-mingw32-gcc}" "${WINDRES_X64:-x86_64-w64-mingw32-windres}" \
            "${STRIP_X64:-x86_64-w64-mingw32-strip}" "mathanim-${VERSION}-win64-setup.exe" \
            "$TMP/payload-x64.bin" ;;
    x86)
        build_one x86 "${CC_X86:-i686-w64-mingw32-gcc}" "${WINDRES_X86:-i686-w64-mingw32-windres}" \
            "${STRIP_X86:-i686-w64-mingw32-strip}" "mathanim-${VERSION}-win32-setup.exe" \
            "$TMP/payload-x86.bin" ;;
    all)
        build_one x64 "${CC_X64:-x86_64-w64-mingw32-gcc}" "${WINDRES_X64:-x86_64-w64-mingw32-windres}" \
            "${STRIP_X64:-x86_64-w64-mingw32-strip}" "mathanim-${VERSION}-win64-setup.exe" \
            "$TMP/payload-x64.bin"
        build_one x86 "${CC_X86:-i686-w64-mingw32-gcc}" "${WINDRES_X86:-i686-w64-mingw32-windres}" \
            "${STRIP_X86:-i686-w64-mingw32-strip}" "mathanim-${VERSION}-win32-setup.exe" \
            "$TMP/payload-x86.bin" ;;
    *)
        echo "error: --arch must be x64, x86 or all" >&2; exit 2 ;;
esac
