#!/usr/bin/env bash
# 生成 mathanim 0.1.0 的 Linux、Termux 交叉编译与 Termux 原生三个单文件一键安装器
# 用法: bash installer/linux/build.sh [仓库根目录]
set -euo pipefail

REPO="${1:-$(cd "$(dirname "$0")/../.." && pwd)}"
cd "$REPO"

LINUX_BUILD="${LINUX_BUILD:-build-gcc}"
MINGW_BUILD="${MINGW_BUILD:-build-mingw-clang}"
ANDROID_ARM64_BUILD="${ANDROID_ARM64_BUILD:-build-android-arm64}"
ANDROID_X86_64_BUILD="${ANDROID_X86_64_BUILD:-build-android-x86_64}"
LLVM_MINGW="${LLVM_MINGW:-/opt/llvm-mingw}"
OUT_DIR="${OUT_DIR:-dist}"
VERSION="0.1.0"

for req in \
  "$LINUX_BUILD/libmathanim.a" \
  "$LINUX_BUILD/libmathanim.so.0.1.0" \
  "$MINGW_BUILD/libmathanim.a" \
  "$MINGW_BUILD/libmathanim.dll.a" \
  "$MINGW_BUILD/libmathanim.dll" \
  "$LLVM_MINGW/x86_64-w64-mingw32/bin/libc++.dll" \
  "$LLVM_MINGW/x86_64-w64-mingw32/bin/libunwind.dll" \
  "$ANDROID_ARM64_BUILD/libmathanim.a" \
  "$ANDROID_ARM64_BUILD/libmathanim.so" \
  "$ANDROID_X86_64_BUILD/libmathanim.a" \
  "$ANDROID_X86_64_BUILD/libmathanim.so" \
  "$LINUX_BUILD/generated/mathanim/version.hpp"; do
  [ -f "$req" ] || { echo "缺少构建产物: $req" >&2; exit 1; }
done

mkdir -p "$OUT_DIR"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

build_payload() {
  local kind="$1"
  local dir="$STAGE/$kind"
  mkdir -p "$dir/include/mathanim" "$dir/lib" "$dir/bin"
  mkdir -p "$dir/include/mathanim/math"
  cp -f include/mathanim/*.hpp include/mathanim/*.h "$dir/include/mathanim/"
  cp -f include/mathanim/math/*.hpp "$dir/include/mathanim/math/"
  cp -f "$LINUX_BUILD/generated/mathanim/version.hpp" "$dir/include/mathanim/version.hpp"
  if [ "$kind" = "linux" ]; then
    cp -f "$LINUX_BUILD/libmathanim.a" "$dir/lib/"
    cp -f "$LINUX_BUILD/libmathanim.so.0.1.0" "$dir/lib/"
  elif [ "$kind" = "termux-native" ]; then
    mkdir -p "$dir/lib/android-arm64" "$dir/lib/android-x86_64"
    cp -f "$ANDROID_ARM64_BUILD/libmathanim.a" "$ANDROID_ARM64_BUILD/libmathanim.so" "$dir/lib/android-arm64/"
    cp -f "$ANDROID_X86_64_BUILD/libmathanim.a" "$ANDROID_X86_64_BUILD/libmathanim.so" "$dir/lib/android-x86_64/"
  else
    cp -f "$MINGW_BUILD/libmathanim.a" "$dir/lib/"
    cp -f "$MINGW_BUILD/libmathanim.dll.a" "$dir/lib/"
    cp -f "$MINGW_BUILD/libmathanim.dll" "$dir/bin/"
    cp -f "$LLVM_MINGW/x86_64-w64-mingw32/bin/libc++.dll" "$dir/bin/"
    cp -f "$LLVM_MINGW/x86_64-w64-mingw32/bin/libunwind.dll" "$dir/bin/"
  fi
  tar -czf "$STAGE/$kind.tar.gz" -C "$dir" include lib bin
  base64 -w 76 "$STAGE/$kind.tar.gz" > "$STAGE/$kind.b64"
}

emit() {
  local kind="$1" template="$2" out="$3"
  cp "$template" "$out"
  cat "$STAGE/$kind.b64" >> "$out"
  chmod 755 "$out"
  echo "生成: $out ($(du -h "$out" | cut -f1))"
}

build_payload linux
build_payload termux
build_payload termux-native
emit linux installer/linux/linux-installer.sh.in "$OUT_DIR/mathanim-$VERSION-linux-installer"
emit termux installer/linux/termux-installer.sh.in "$OUT_DIR/mathanim-$VERSION-termux-installer"
emit termux-native installer/linux/termux-native-installer.sh.in "$OUT_DIR/mathanim-$VERSION-termux-native-installer"
