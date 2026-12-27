# mathanim Linux / Termux 一键安装器

三个单文件安装器，采用 EasyX 风格的「自动检测工具链 + 一键放入头文件与链接库」流程，**不内嵌源码、不自动编译产物**：

| 文件 | 目标环境 | 安装内容 |
|---|---|---|
| `mathanim-0.1.0-linux-installer` | Ubuntu / Debian 等 Linux | `include/mathanim/*.hpp`、`capi.h`、`math/*.hpp`；`lib/libmathanim.a`、`lib/libmathanim.so.0.1.0`，以及 `libmathanim.so.0` / `libmathanim.so` 软链接 |
| `mathanim-0.1.0-termux-installer` | Termux / Android（llvm-mingw-w64，**交叉编译 Windows `.exe`**） | 同一套头文件；Windows 交叉库 `lib/libmathanim.a`、`lib/libmathanim.dll.a`，以及 `bin/libmathanim.dll`、`bin/libc++.dll`、`bin/libunwind.dll`；并补齐 `generic-w64-mingw32/include` 中缺失的 UCRT 通用头文件/子目录（如 `sdks/`）与 `include/c++/v1` 软链接 |
| `mathanim-0.1.0-termux-native-installer` | Termux / Android 原生（**直接在 Termux 运行**） | 同一套头文件；Android ELF 库 `lib/libmathanim.a`、`lib/libmathanim.so.0.1.0` 及 `libmathanim.so.0` / `libmathanim.so` 软链接，按 `uname -m` 自动选择 `arm64-v8a` / `x86_64`（可用 `--arch` 指定） |

## 用法

```bash
# 交互选择工具链前缀（像 EasyX 一样列出候选）
bash mathanim-0.1.0-linux-installer

# 纯终端 / 一键安装（非交互）
bash mathanim-0.1.0-linux-installer --yes
bash mathanim-0.1.0-termux-installer --yes

# 指定前缀、预览、卸载
bash mathanim-0.1.0-linux-installer --root /usr/local --yes
bash mathanim-0.1.0-linux-installer --dry-run --yes
bash mathanim-0.1.0-linux-installer --uninstall
```

Termux 两个安装器都会自动定位 `$PREFIX`，临时目录优先使用 `$PREFIX/tmp` 等可写位置，**不依赖 `/tmp`**（Termux 没有 `/tmp`）。交叉编译版会自动定位 `$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32`；原生版按 `uname -m` 选择 `arm64-v8a` 或 `x86_64`。

## 编译示例

Linux（libstdc++ ABI，`clang++` 或 `g++` 均可）：

```bash
clang++ app.cpp -std=c++17 -I/usr/local/include \
  /usr/local/lib/libmathanim.a -o app
# 或动态链接
clang++ app.cpp -std=c++17 -I/usr/local/include -L/usr/local/lib \
  -lmathanim -Wl,-rpath,/usr/local/lib -o app
```

Termux（llvm-mingw clang++ / libc++ ABI，直接产出 Windows `.exe`）：

```bash
ROOT="$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32"
x86_64-w64-mingw32-clang++ app.cpp -std=c++17 \
  -I"$ROOT/include" "$ROOT/lib/libmathanim.a" -static -o app.exe
# 也可用安装器附带的 "$ROOT/bin/mathanim-clang++"
# 动态链接时把 "$ROOT/bin" 下的 *.dll 放到 app.exe 同目录或加入 PATH
```

> **为什么安装器要建软链接并修补 `clang`**：三处 Termux 打包差异会导致 `<iostream>` / `mbstate_t` / `corecrt.h` / `sdks/_mingw_ddk.h` 找不到。
>
> 1. Termux 把 libc++ 头文件与 UCRT 通用头文件/子目录（`corecrt.h`、`wchar.h`、`sdks/`、`sys/` 等）都放在 `opt/llvm-mingw-w64/generic-w64-mingw32/include`，而 `x86_64-w64-mingw32/include` 只有架构相关头文件；同时 clang 只在 `<sysroot>/include/c++/v1` 存在时才启用 libc++ 搜索路径。安装器为缺失的通用头文件、头文件子目录及 `include/c++/v1` 建软链接（全部记入卸载清单）。
> 2. Termux 把 `opt/llvm-mingw-w64/bin/clang` 软链到系统 `$PREFIX/bin/clang`，其 `x86_64-w64-mingw32-clang++` wrapper 只传 `-target`；`--config-system-dir` 又按默认 triple 查找 `.cfg`，导致 `-stdlib=libc++` 与 `--sysroot` 不生效。安装器把该 `clang` 补丁为补齐 `-target x86_64-w64-mingw32 -stdlib=libc++ -rtlib=compiler-rt -unwindlib=libunwind -fuse-ld=lld --sysroot="$ROOT"` 的脚本（卸载时恢复原软链接），并附带独立的 `mathanim-clang++` 包装器。
>
> 若不想重装，手动修复只需执行：
>
> ```bash
> ROOT="$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32"
> GEN="$PREFIX/opt/llvm-mingw-w64/generic-w64-mingw32/include"
> for f in "$GEN"/*; do
>   [ -e "$f" ] || [ -L "$f" ] || continue
>   b="$(basename "$f")"
>   [ "$b" = "c++" ] && continue
>   [ -e "$ROOT/include/$b" ] || ln -s "$f" "$ROOT/include/$b"
> done
> mkdir -p "$ROOT/include/c++"
> [ -e "$ROOT/include/c++/v1" ] || ln -s "$GEN/c++/v1" "$ROOT/include/c++/v1"
> ```
>
> 再在编译命令里加上 `-target x86_64-w64-mingw32 -stdlib=libc++ -rtlib=compiler-rt -unwindlib=libunwind -fuse-ld=lld --sysroot="$ROOT"`。

Termux 原生（Android ELF，直接在 Termux 里运行并产出 PNG/视频）：

```bash
bash mathanim-0.1.0-termux-native-installer --yes
clang++ app.cpp -std=c++17 -I"$PREFIX/include" \
  "$PREFIX/lib/libmathanim.a" -o app
./app
# 动态链接:
clang++ app.cpp -std=c++17 -I"$PREFIX/include" -L"$PREFIX/lib" \
  -lmathanim -Wl,-rpath,"$PREFIX/lib" -o app
```

> **注意**：Android 不支持 `-static`，不要给原生版加 `-static`；交叉编译版（生成 Windows `.exe`）才需要 `-static`。原生版产物是 Android ELF，只能在 Termux / Android 上运行，不能用 `./app.exe` 在 Termux 直接执行 Windows PE。

> **ABI 注意**：Termux 交叉编译版的 `.a` / `.dll` 由 llvm-mingw 20251216 `clang++`（libc++，`std::__1`）交叉编译，与 Termux `llvm-mingw-w64` 工具链匹配；不要与 GCC/libstdc++ 版 MinGW 库混用。Termux 原生版由 Android NDK r27c `clang++`（API 24，libc++ `std::__ndk1`，与 Termux `libc++_shared.so` 一致）构建，仅依赖 `libc` / `libm` / `libdl`。Linux 安装器的静态/共享库由 GCC 13（libstdc++ ABI）构建，系统 `clang++` 与 `g++` 均可直接链接。

## 重新生成安装器

先按云端提示词同步最新 `main` 并完成构建与测试：

```bash
cmake -S . -B build-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-gcc -j"$(nproc)"
ctest --test-dir build-gcc --output-on-failure

cmake -S . -B build-mingw-clang -G Ninja \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_CXX_COMPILER=/opt/llvm-mingw/bin/x86_64-w64-mingw32-clang++ \
  -DCMAKE_RC_COMPILER=/opt/llvm-mingw/bin/x86_64-w64-mingw32-windres \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw-clang -j"$(nproc)"

Android NDK r27c（API 24，arm64-v8a 与 x86_64）：

```bash
NDK=/opt/android-ndk-r27c
for pair in "arm64:arm64-v8a" "x86_64:x86_64"; do
  name="${pair%%:*}"; abi="${pair##*:}"
  cmake -S . -B build-android-$name -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=$abi -DANDROID_PLATFORM=android-24 \
    -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
    -DMATHANIM_BUILD_TESTS=OFF -DMATHANIM_BUILD_EXAMPLES=OFF
  cmake --build build-android-$name -j"$(nproc)"
  "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-debug build-android-$name/libmathanim.a
  "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" build-android-$name/libmathanim.so
done

bash installer/linux/build.sh
```
