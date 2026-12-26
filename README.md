# mathanim —— C++ 数学动画库

> 对标 Manim 的 C++ 动画库：写几行脚本，生成"圆变方、公式渐显、函数曲线生长"这类视频。
> 目标产物是一套**能被 `find_package` 引用的真正 C++ 库工程**（`.h` / `.a` / `.so` / `.dll`）。

---

## 现状（按作战地图推进）

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| 0 · 工程骨架 | CMake 工程、静态库 + 动态库双产物、导出宏、install 规则、`mathanimConfig.cmake` | ✅ 完成 |
| 1 · 对象模型 | `Mobject` / `PathMobject`、弧长重采样、Circle/Square/Rectangle/Line/Arrow/Dot/Arc、矢量数学库、软件光栅化器 + 自带 PNG 编码器 | ✅ 完成 |
| 2 · 动画引擎 | `Animation` 基类、`Timeline`、Create/FadeIn/FadeOut/Transform/TransformMatchingTex/Shift/Rotate/ScaleTo | ✅ 完成 |
| 2 · 经典动画 | `Write` / `Indicate` / `Wiggle` / `GrowFromCenter` / `MoveAlongPath`、`Polygon` / `RegularPolygon` | ✅ 完成 |
| 3 · 组合与缓动 | 串行 / 并行 / 错开启动（lagged）、8 种缓动函数 | ✅ 完成 |
| 4 · 数学对象 | `Axes` / `NumberPlane` / `Graph`（函数 · 参数曲线）/ `ImplicitCurve`（隐函数等值线）/ `NumberLine` / `Brace` | ✅ 完成 |
| 4 · 文字排版 | 自研 TrueType 轮廓解析器（自适应 Bézier 细分）+ `Text` / `MathText`（LaTeX 子集）+ TeX 间距/斜体修正 + `\sqrt[n]` | ✅ 完成 |
| 4 · LaTeX 扩展 | `\left\right` 自适应定界符、矩阵/`cases`/`aligned` 环境、`\binom`、重音、`\sum`/`\lim` 上下限、`\text` | ✅ 完成 |
| 4 · 2D 相机 | `Camera` + `Shift` / `ScaleTo` / `CameraTo`（平移、缩放镜头），逐帧还原保证确定性 | ✅ 完成 |
| 4 · 3D 图形 | `Vec3` 叉积/归一化、`Mat4` look_at/perspective、`View3D` 透视投影、`Axes3D`、`SpaceCurve`、`Surface3D`（深度排序面填充 / 背面剔除 / Lambert 光照）、`Orbit` | ✅ 完成 |
| 4 · 风格选项 | `SurfaceFillMode`（实体/半透明/线框/实体+网格线）、`TextStyle` + `FontFamily`、`DisplayMode` + `Theme`、`Scene::set_background` | ✅ 完成 |
| 5 · 导出与发布 | PNG 帧序列、APNG（库内建）、MP4（交给 ffmpeg）、install + `find_package`、README | ✅ 完成 |

工程规模：约 9200 行 C++（含头文件与实现），**零第三方依赖**（PNG 编码、DEFLATE 压缩、
软件光栅化、TrueType 解析全部自研）。

---

## 效果预览

两张渲染产物（PNG 截图 + MP4 演示，存于 `docs/`，点击图片可看视频）：

**一元二次方程求根公式的推导**（`examples/quadratic_formula.cpp`，960×540，10.57 s）

<a href="docs/quadratic_formula.mp4"><img src="docs/quadratic_formula.png" width="640" alt="求根公式推导"></a>

**LaTeX 语法速查表**（`examples/latex_syntax.cpp`，1400×2100，12.37 s，左列源码 / 右列排版结果）

<a href="docs/latex_syntax.mp4"><img src="docs/latex_syntax.png" width="430" alt="LaTeX 语法速查表"></a>

---

## 目录结构

```
mathanim/
├── CMakeLists.txt              # 顶层构建脚本（双库产物 + install + find_package）
├── cmake/
│   └── mathanimConfig.cmake.in # 下游 find_package(mathanim) 的配置模板
├── include/mathanim/
│   ├── mathanim.hpp            # umbrella header，用户只 include 这一个
│   ├── export.hpp              # 符号导出宏（Windows 动态库必备）
│   ├── version.hpp.in          # 版本号模板（CMake 生成 version.hpp）
│   ├── color.hpp               # Color + 常用色
│   ├── mobject.hpp             # Mobject / PathMobject / Group / MobjectHandle
│   ├── shapes.hpp              # Circle / Square / Rectangle / Line / Arrow / Dot / Arc
│   ├── easing.hpp              # 缓动函数库
│   ├── animation.hpp           # Animation 及具体动画
│   ├── timeline.hpp            # 时间轴（串行 / 并行 / 错开）
│   ├── canvas.hpp              # 软件光栅化器
│   ├── png.hpp                 # PNG / DEFLATE / zlib 编码
│   ├── renderer.hpp            # 渲染器
│   ├── scene.hpp               # Scene（用户直接操作的对象）
│   ├── axes.hpp                # Axes / NumberPlane / Graph / ImplicitCurve / NumberLine
│   ├── camera.hpp              # Camera / CameraTo（2D 相机）
│   ├── space3d.hpp             # View3D / Axes3D / SpaceCurve / Surface3D / Orbit（3D）
│   ├── truetype.hpp            # 自研 TrueType 轮廓解析器（阶段 4）
│   ├── font_bootstrap.hpp      # 启动期注册字体目录（下游零配置找到字体）
│   ├── text.hpp                # Text / MathText（阶段 4）、TextStyle / FontFamily
│   ├── style.hpp               # DisplayMode / Theme（显示方式，header-only）
│   └── math/
│       ├── vec.hpp             # Vec2T / Vec3T（header-only）
│       └── matrix.hpp          # Mat4T（header-only）
├── src/                        # 编译进库的实现
├── docs/                       # 预览图与演示视频（求根公式、LaTeX 语法速查表）
├── examples/                   # hello / circle_to_square / function_graph / math_text / quadratic_formula /
│                               # latex_showcase / latex_syntax / matching_tex / number_line / curves_camera /
│                               # space3d / surface3d / style_options / manim_classics
├── tests/                      # 单元测试 + 下游 find_package 验证工程
├── third_party/fonts/          # KaTeX 数学字体（MIT 许可）
├── tools/                      # 参考数值生成脚本 + PNG 裁剪工具
├── build/                      # 构建产物（.a / .dll / .exe）
└── install/                    # 安装前缀（cmake --install 的目标）
```

---

## 构建

### 依赖

* CMake ≥ 3.20
* 支持 C++17 的编译器（已验证：MinGW-w64 GCC 16.2）
* 可选：ffmpeg（仅 MP4 导出需要；APNG 不需要任何外部程序）

### 命令

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

产物：

```
build/libmathanim.a        # 静态库
build/libmathanim.dll      # 动态库（Linux 上是 libmathanim.so）
build/libmathanim.dll.a    # Windows 导入库
build/fonts/*.ttf          # 随库字体（方便直接跑示例）
build/hello.exe            # 示例
```

### 安装 & 下游使用

```bash
cmake --install build --prefix /usr/local      # 或任意目录
```

下游工程：

```cmake
find_package(mathanim REQUIRED)
add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE mathanim::mathanim)          # 静态库
# 或 mathanim::mathanim_shared                                    # 动态库
```

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=<mathanim 安装目录>
cmake --build build
```

两件事已经自动处理好，不用下游操心：

* **字体**：安装到 `<prefix>/share/mathanim/fonts`，包配置会把该目录写进目标的
  `INTERFACE_COMPILE_DEFINITIONS`，使用者编译出的程序自带这个绝对路径；
  `mathanim.hpp` 里的注册器在程序启动时把它注册进库，运行时便直接找到
  KaTeX 字体（不会退到系统字体而丢掉 `∑`、`√` 这些符号）。
  这条链路不依赖"配置期安装前缀"，`cmake --install --prefix <别的目录>` 也不会失效。
* **Windows 的 DLL**：`mathanimConfig.cmake` 会在链接 `mathanim::mathanim_shared` 时，
  把 `libmathanim.dll` 自动复制到使用者 exe 旁边（Windows 的 DLL 搜索路径里没有
  "库所在目录"，不复制就会报"找不到 DLL"）。

`tests/downstream/` 里就是一个可运行的验证工程：

```bash
cmake -S tests/downstream -B build/downstream -DCMAKE_PREFIX_PATH=./install
cmake --build build/downstream && ./build/downstream/downstream.exe
```

> MinGW 下 `-lmathanim` 会优先命中导入库 `libmathanim.dll.a`；想强制静态链接用 `-l:libmathanim.a`。

### Windows EXE 安装器（x64 / x86，原生单文件，支持纯终端）

`dist/mathanim-0.1.0-win64-setup.exe`（x64，内置 x64 SDK）和
`dist/mathanim-0.1.0-win32-setup.exe`（x86，内置 i686 SDK）是原生 Windows
单文件安装器：一个文件同时包含安装程序、精简 SDK 载荷（头文件 + 静态库 +
导入库 + 动态库）和卸载器，不依赖 .NET / WiX / PowerShell。默认启动图形界面，
也可以在没有桌面的环境（Windows Server Core、SSH、自动化脚本）里用终端安装：

```bat
mathanim-0.1.0-win64-setup.exe                         :: 图形界面（自动探测；找不到时提示输入/浏览）
mathanim-0.1.0-win64-setup.exe --console               :: 纯终端交互安装（找不到时在终端询问）
mathanim-0.1.0-win64-setup.exe --silent                :: 静默安装（自动探测；找不到返回非零退出码）
mathanim-0.1.0-win64-setup.exe --root C:\msys64\mingw64 --silent
mathanim-0.1.0-win64-setup.exe --uninstall --console   :: 终端卸载（--yes 跳过确认）
mathanim-0.1.0-win32-setup.exe --console               :: 32 位安装器（i686-w64-mingw32 工具链）
```

* **x64 版**定位 `x86_64-w64-mingw32` 工具链：环境变量
  `MATHANIM_MINGW64_ROOT`、`MINGW64_ROOT`、`MINGW64_HOME`、`MINGW_HOME`、
  `MINGW_ROOT`、`MINGW64_PREFIX`、`MINGW_PREFIX`、`MSYSTEM_PREFIX`、`MSYS2_ROOT`
  等 → `MSYSTEM=MINGW64` → `PATH` 中的 `...\bin`（含 MSYS2 的
  `<msys>\mingw64\bin`、`<msys>\usr\bin`）→ 各磁盘常见目录
  （`msys64\mingw64`、`msys2\mingw64`、`mingw64`、`Program Files` 等）。
* **x86 版**（PE32）同理，定位 `i686-w64-mingw32` 工具链（MSYS2 `mingw32`、
  独立的 i686 MinGW-w64 等），安装的是 32 位 `libmathanim.dll` / `.a` / `.dll.a`。
* 安装写入 `include\mathanim`、`lib`、`bin\libmathanim.dll`，并写入
  `share\mathanim\mingw64-sdk.manifest` 与 `share\mathanim\uninstall.exe`，
  在注册表 `...\Uninstall\MathanimMingw64Sdk`（x86 为 `MathanimMingw32Sdk`）
  登记卸载项（`DisplayName`、`InstallLocation`、`UninstallString` 等）。
* 找不到有效根目录时：图形界面会提示并让用户输入或点“浏览...”选择；终端模式
  会循环询问（无效会重问，输入 `q` 退出）；静默模式直接报错并以退出码 2 结束。
* 卸载只删除清单里属于 mathanim 的文件并清理空目录，不碰工具链其他文件；
  卸载器会自删除并移除自己的注册表项。其他参数：`--gui` 强制图形界面、
  `-y/--yes`、`-V/--version`、`-h/--help`。
* 只支持终端时可用 `--console`（或直接重定向输入）；GUI 不可用时会自动退回终端。

重新构建（需要 `x86_64-w64-mingw32-gcc` 与 `i686-w64-mingw32-gcc`）：

```bash
# 可选：先交叉编译 32 位库（x64 已有 build-mingw / slim.zip）
cmake -S . -B build-mingw32 -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres \
  -DCMAKE_BUILD_TYPE=Release -DMATHANIM_BUILD_EXAMPLES=OFF -DMATHANIM_BUILD_TESTS=OFF
cmake --build build-mingw32

installer/windows/build-setup.sh --arch all
# 可选参数：--payload DIR（x64 载荷目录）、--payload-x86 DIR、--outdir DIR
```

源码在 `installer/windows/`：`setup.c`（同时编译安装器与卸载器，按 `_WIN64`
自动选择 x86_64/i686 三元组与 `mingw64`/`mingw32` 路径）、`setup.rc`、
`setup.manifest`、`build-setup.sh`；载荷打包脚本为 `installer/common/pack_payload.py`。
`setup.exe` 使用单个合并资源节内嵌载荷（101）和卸载器（102），并用外部 strip
压缩体积（绕开 GNU ld PE32 在 `--gc-sections -s` 下损坏 `.rsrc` 的问题）。

### Windows MSI 安装包（旧版，保留兼容；自动定位 MinGW-w64，一键安装 SDK）

`installer/windows/` 下的独立安装器会生成 `dist/mathanim-0.1.0-win64.msi`
（x64，per-machine，固定 `UpgradeCode` 便于以后升级）。它把精简版 SDK
（头文件 + 链接库）直接装进你现有的 MinGW-w64 工具链，而不是另装到
`C:\Program Files`：

```
include/mathanim/*.hpp（含 math/、version.hpp）
lib/libmathanim.a, lib/libmathanim.dll.a
bin/libmathanim.dll
```

定位 MinGW-w64 根目录的规则（按顺序）：

1. 安装时传入的 `MINGW64_ROOT` 属性 / 环境变量 `MATHANIM_MINGW64_ROOT`
2. 环境变量 `MINGW64_ROOT`、`MINGW64_HOME`、`MINGW_HOME`、`MINGW_ROOT`、
   `MINGW64_PREFIX`、`MINGW_PREFIX`、`MSYSTEM_PREFIX`、`MSYS2_ROOT` 等
3. `MSYSTEM=MINGW64` + MSYS2 路径提示，`PATH` 中的 `...\bin`（含 MSYS2 的
   `<msys>\mingw64\bin`、`<msys>\usr\bin`）
4. 各磁盘的常见位置（`msys64\mingw64`、`msys2\mingw64`、`mingw64` 等）

找到时直接显示根目录，点“安装”即可一键写入；找不到时不静默失败，而是弹出
同一安装界面询问用户手动输入根目录，或点“浏览...”选择目录。界面、提示和
错误信息为简体中文（MSI 使用 CP936 代码页）。

安装 / 卸载（在 cmd 里执行；Git Bash 下要加 `MSYS_NO_PATHCONV=1`）：

```
msiexec /i mathanim-0.1.0-win64.msi                         # 图形界面（自动探测/询问目录）
msiexec /i mathanim-0.1.0-win64.msi /qn                     # 静默安装（用环境变量/自动探测）
set MATHANIM_MINGW64_ROOT=C:\msys64\mingw64
msiexec /i mathanim-0.1.0-win64.msi /qn                     # 静默安装到指定根目录
msiexec /x mathanim-0.1.0-win64.msi /qn                     # 静默卸载
```

静默安装如果找不到有效根目录会以非零退出码失败，并记录中文错误信息；也可在
命令行直接传属性：`msiexec /i ... MINGW64_ROOT=C:\msys64\mingw64 /qn`。
卸载只移除安装清单中属于 mathanim 的文件（`include\mathanim`、两个 `.a`、
`bin\libmathanim.dll`），不会碰工具链里其他文件。升级/维护模式会从注册表
记录的 `InstallLocation` 找回上次的根目录。

装完后无需改 `CMAKE_PREFIX_PATH`，直接在 C++ 里 `#include <mathanim/mathanim.hpp>`
并链接 `-lmathanim` 即可（`-lmathanim` 默认命中 `libmathanim.dll.a` 动态库；
要静态链接用 `-l:libmathanim.a`）。

源码在 `installer/windows/`：

* `mathanim.wxs`：WiX v4 的 MSI 定义（自定义中文界面、环境探测/询问流程）
* `ca.cpp`：原生 x64 自定义动作 DLL（`DetectMingw64`、`BrowseMingw64`、
  `ValidateTarget`、`EnsureValidTarget`）
* `gen_payload_wxs.py`：根据 staging 目录生成 WiX 组件片段
* `assets/banner.bmp`：安装向导横幅

重新生成 MSI：

```bash
# Windows（安装 WiX Toolset v4 后）
installer/windows/build.sh

# Linux 交叉构建（MinGW-w64 g++ 编译 CA DLL，Wine 中运行 Windows .NET 版 WiX 4）
WIX_DLL=/path/to/wix/4.0.4/tools/net6.0/any/wix.dll \
WIN_DOTNET=/path/to/dotnet.exe \
installer/windows/build.sh
```

脚本默认使用 `dist/mathanim-0.1.0-mingw64-slim.zip` 作为载荷（也可 `--payload DIR`），
输出到 `dist/mathanim-0.1.0-win64.msi`。注意用 Wine 跑 WiX 时必须让 Wine 的
ANSI 代码页映射为 936（脚本内部会设置 `LANG=zh_CN.GBK LC_ALL=zh_CN.GBK`），
否则 MSI 表里的中文会被 Wine 的 MSI 导入按 CP1252 解码而乱码。

### Linux / Termux 版 MinGW-w64 SDK 安装器（无扩展名，clang/libc++ 版）

`dist/mathanim-0.1.0-mingw64-linux-installer`（**没有后缀名**）是自解压的一键
安装脚本：前半段是 bash 脚本，后半段内嵌 tar.gz 载荷（头文件 + 静态库 +
导入库 + 动态库）。**它只负责把链接文件装进已有的 MinGW-w64 工具链，不内嵌源码、
不自动编译**；编译由你直接用 clang++ 完成。

本版 SDK 由 llvm-mingw `20251216`（与 Termux `llvm-mingw-w64` 包同版本）的
`x86_64-w64-mingw32-clang++` 编译，采用 **libc++ ABI**，因此可以直接被 Termux 的
`x86_64-w64-mingw32-clang++` 链接，不再出现 `std::__cxx11::basic_string` /
`std::filesystem` 未定义符号。载荷包含 `include/mathanim/`（含 `math/` 子目录）、
`lib/libmathanim.a`、`lib/libmathanim.dll.a`、`bin/libmathanim.dll`，以及动态链接时
可能需要的 `bin/libc++.dll` 与 `bin/libunwind.dll`（`libmathanim.dll` 本身已静态
链入 libc++）。

Termux（Android，无需 root）：

```bash
pkg update && pkg install llvm-mingw-w64
# Termux 无 /bin、/usr/bin，请用 bash 调用（或先 pkg install termux-exec）：
bash mathanim-0.1.0-mingw64-linux-installer

# 安装器会定位到 "$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32"，随后直接用 clang++ 编译：
ROOT="$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32"
x86_64-w64-mingw32-clang++ app.cpp -std=c++17 \
  -I"$ROOT/include" "$ROOT/lib/libmathanim.a" -static -o app.exe
```

动态链接方式（产生的 `.exe` 需与 DLL 放在同一目录）：

```bash
x86_64-w64-mingw32-clang++ app.cpp -std=c++17 \
  -I"$ROOT/include" -L"$ROOT/lib" -lmathanim -o app.exe
cp "$ROOT/bin/"*.dll .     # libmathanim.dll、libc++.dll、libunwind.dll
```

Linux 桌面 / 服务器（安装到 Debian/Ubuntu 的交叉 sysroot 或自定义目录）：

```bash
chmod +x mathanim-0.1.0-mingw64-linux-installer
./mathanim-0.1.0-mingw64-linux-installer              # 自动探测；找不到时终端交互询问
./mathanim-0.1.0-mingw64-linux-installer --dry-run    # 只显示计划，不写入
sudo ./mathanim-0.1.0-mingw64-linux-installer --root /usr/x86_64-w64-mingw32
sudo ./mathanim-0.1.0-mingw64-linux-installer --uninstall --yes
```

> **ABI 区别**：本无后缀安装器装的是 **clang/libc++ 版**，供
> `x86_64-w64-mingw32-clang++`（Termux `llvm-mingw-w64` 等）使用；而 Windows
> `.exe` / `.msi` 安装器与旧 `mathanim-0.1.0-mingw64-slim.zip` 装的是
> **GCC/libstdc++ 版**，供 MSYS2 的 `x86_64-w64-mingw32-g++` 使用。两者不可混用，
> 否则会出现大量 `std::__cxx11` 未定义符号。

探测顺序：先读 `MATHANIM_MINGW64_ROOT`、`MINGW64_ROOT`、`MINGW64_HOME`、
`MINGW_HOME`、`MINGW_ROOT`、`MINGW64_PREFIX`、`MINGW_PREFIX`、`MINGW64_SYSROOT`、
`MINGW_SYSROOT`、`MSYSTEM_PREFIX`、`MSYS2_ROOT` 等环境变量；再看 Termux
`$PREFIX` 下的 `$PREFIX/opt/llvm-mingw-w64/x86_64-w64-mingw32`（以及
`$PREFIX/x86_64-w64-mingw32` 等）；再根据 `PATH` 里的
`x86_64-w64-mingw32-g++` / `-gcc` / `-g++-posix` / `-gcc-posix` /
`-clang++` / `-clang` 推导出工具链/sysroot 根目录；最后检查
`/usr/x86_64-w64-mingw32`、`/usr/x86_64-w64-mingw32/sys-root/mingw`、
`/usr/local/x86_64-w64-mingw32`、`/opt/...`、`~/.local/...`、`~/mingw64` 等常见目录。
都没有时会在终端交互式询问根目录（支持 `~`，无效会重问，输入 `q` 退出）。运行
环境会显示为 `Termux/Android (aarch64)` 或 `Linux (x86_64)` 等。

脚本只用 bash + coreutils，不含架构专用原生二进制，因此同一份无后缀文件可用于
x86_64、aarch64、armv7l 的 Linux 与 Termux；解压临时目录会依次尝试 `$TMPDIR`、
`$PREFIX/tmp`、`/data/local/tmp`、`/tmp`、`$HOME`，不依赖 Termux 不存在的 `/tmp`。
安装会写入 `share/mathanim/mingw64-sdk.manifest` 清单，`--uninstall` 只删除清单内
属于 mathanim 的文件并清理空目录。脚本在 `installer/linux/install.sh`，重新打包：

```bash
installer/linux/build.sh    # 默认取 dist/mathanim-0.1.0-mingw64-clang-slim.zip
                            # 或 build-mingw-clang/，输出无后缀安装器
```

如需从源码重新生成 clang/libc++ 版库（以 llvm-mingw `20251216` 为例）：

```bash
TC=/opt/llvm-mingw/bin
CXX="$TC/x86_64-w64-mingw32-clang++"
AR="$TC/x86_64-w64-mingw32-ar"
D=build-mingw-clang
mkdir -p "$D/obj" "$D/generated/mathanim"
sed -e 's/@PROJECT_VERSION_MAJOR@/0/g' -e 's/@PROJECT_VERSION_MINOR@/1/g' \
    -e 's/@PROJECT_VERSION_PATCH@/0/g' -e 's/@PROJECT_VERSION@/0.1.0/g' \
    include/mathanim/version.hpp.in > "$D/generated/mathanim/version.hpp"
for f in src/*.cpp; do
    "$CXX" -std=c++17 -O2 -Iinclude -I"$D/generated" -c "$f" -o "$D/obj/$(basename "$f").o"
done
"$AR" rcs "$D/libmathanim.a" "$D/obj"/*.o
"$CXX" -shared -o "$D/libmathanim.dll" "$D/obj"/*.o \
    -Wl,-Bstatic -lc++ -lc++abi -lunwind -Wl,-Bdynamic \
    -Wl,--out-implib,"$D/libmathanim.dll.a"
```

### Linux 构建、打包与运行

Linux 与 Windows 共用同一套源码（平台差异都在 `#if defined(_WIN32)` / `__linux__` 分支里），
依赖只有 CMake ≥ 3.20 和 g++（C++17）；ffmpeg 仅导出 MP4 时需要。

```bash
# 构建与测试
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure

# 安装到前缀（find_package 下游可用）
cmake --install build --prefix "$PWD/install"
cmake -S tests/downstream -B build/ds -G Ninja -DCMAKE_PREFIX_PATH="$PWD/install"
cmake --build build/ds && ./build/ds/down_shared
```

```bash
# 打包：dist/mathanim-0.1.0-linux-x86_64.tar.gz 与 mathanim_0.1.0_amd64.deb（安装到 /usr）
cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist
```

* 动态库在 Linux 是 `libmathanim.so`（`SONAME` 带主版本），静态库 `libmathanim.a`；
  下游动态链接在构建树里自动带 RPATH，安装后可 `dpkg -i mathanim_*.deb` 到 `/usr` 后用
  `find_package(mathanim REQUIRED)`。
* 字体搜索：`MATHANIM_FONT` / `MATHANIM_FONT_DIR` → 启动期注册目录 → exe 旁 `fonts/`（Linux 通过
  `/proc/self/exe` 取 exe 目录）→ 系统字体（DejaVu 等）。中文标签需装中文字体并在代码里
  `fonts->set_fallback(Font::find_cjk_font())`（Debian/Ubuntu：`apt-get install -y fonts-noto-cjk`；
  找不到时可用 `MATHANIM_CJK_FONT=/path/to/font.ttf` 指定）。
* MP4 导出：外部程序改由 `/bin/sh -c`（`std::system`）调 ffmpeg，帧序列路径用 `/`；
  APNG/PNG 完全由库内生成，不依赖任何外部程序。

---

## 使用方式

```cpp
#include <mathanim/mathanim.hpp>

int main() {
    using namespace mathanim;

    Scene scene(960, 540, 60);

    auto circle = make_circle(1.5f).set_color(RED);
    auto square = make_square(2.4f).set_color(BLUE);

    scene.play(Create(circle), 1.0)
        .play(Transform(circle, square), 1.5)
        .play(Rotate(circle, static_cast<float>(PI / 2.0)), 1.0)
        .wait(0.3)
        .play(FadeOut(circle), 0.8);

    scene.render("output/circle_to_square.mp4");   // 需要 ffmpeg
    scene.render("output/circle_to_square.apng");   // 库内建编码器，无需外部程序
}
```

常用 API：

| 类别 | 接口 |
| --- | --- |
| 图形 | `make_circle` `make_square` `make_rectangle` `make_polygon` `make_regular_polygon` `make_line` `make_arrow` `make_dot` `make_brace` |
| 文字 | `make_text` `make_math_text` `.set_alignment(TextAlign::Left/Center/Right)` |
| 链式设置 | `.set_color()` `.set_opacity()` `.set_fill()` `.set_stroke()` `.set_radius()` `.shift()` `.scale_to()` `.rotate()` |
| 动画 | `Create`/`Write` `FadeIn` `FadeOut` `Transform` `ReplacementTransform` `TransformMatchingTex` `Shift` `Rotate` `ScaleTo` `CameraTo` `Orbit`（3D）`Indicate` `Wiggle` `GrowFromCenter` `MoveAlongPath` |
| 编排 | `scene.play()` `scene.play_parallel()` `scene.play_lagged(lag, ...)` `scene.wait()` |
| 缓动 | `easing::smooth_step` `ease_in_out_cubic` `ease_out_back` `ease_out_elastic` `ease_out_bounce` …（`anim.set_easing(fn)`） |
| 坐标 | `Axes` `NumberPlane` `NumberLine`（刻度/标签/箭头/`point(v)`）`Brace`（`label_point()`）|
| 曲线 | `Graph::from_function` `Graph::from_parametric` `ImplicitCurve::from_function`（Marching Squares）|
| 相机 | `scene.camera()` `scene.set_camera(center, world_width)` `CameraTo(camera, center, width)` |
| 3D | `Vec3` `Mat4::look_at/perspective` `View3D`（`project/depth/eye`）`Axes3D` `SpaceCurve`（`set_view`）`Orbit(objects, yaw, pitch)` |
| 3D 曲面 | `Surface3D(f, u0, u1, nu, v0, v1, nv, view, color, edge_w, edge_color)` `.set_shading()` `.set_light()` `.set_ambient()` `.set_cull_backface()` `.set_edges()` `.depth_order()` `.set_fill_mode(SurfaceFillMode)` `.set_fill_alpha()` |
| 风格 | `TextStyle::title/heading/body/caption()` `.with_*(...)` `FontFamily::Serif/SansSerif/MathItalic` `make_text(s, style)` `DisplayMode::Dark/Light/Blueprint` `Theme::for_mode()` `scene.set_background()` |
| 输出 | `scene.render(path)` `scene.render_frame(png, t)` `scene.render_frames(dir)` |

`ffmpeg` 位置可用环境变量指定：

```bash
MATHANIM_FFMPEG=/path/to/ffmpeg ./myapp
```

### 渲染日志（类 Manim 进度条）

`scene.render("out.mp4")` / `render("out.apng")` / `render_frames(dir)` 会打印 Manim 风格的进度：

```
Rendering 1280x720 @ 60 fps  ·  429 frames  ·  7.15 s  →  output/demo.mp4
  Rendering [####################........]  72%  309/429   21.40s
File ready at 'output/demo.mp4'  (1280x720, 429 frames, 29.83 s)
```

环境变量 `MATHANIM_QUIET=1` 可关闭；`render("x.png")` 打印 `File ready at '...'`。

### Manim 语法对照

| Manim | 本库 |
| --- | --- |
| `UP / DOWN / LEFT / RIGHT / ORIGIN` | 同名 `Vec2` 常量（`LEFT * 2 + UP`） |
| `TAU / DEGREES` | 同名 `float` 常量（`90 * DEGREES`） |
| `scene.play(Create(a), FadeIn(b))` | 同名 variadic `play`：多个动画同时开始（各自动画时长用构造参数给） |
| `Write(text)` / `ShowCreation(m)` | 别名 `Write` / `ShowCreation`（= `Create`） |
| `TransformMatchingShapes` | 别名（= `Transform`，按尺寸相似度配对；公式推荐 `TransformMatchingTex`） |

### Manim 经典动画与多边形

| 名称 | 效果 | 实现要点 |
| --- | --- | --- |
| `Indicate(target, YELLOW, 1.2, 1.0)` | 短暂放大 + 高亮染色再复原 | 脉冲 `sin(πα)`，首尾精确回到基态（颜色/缩放），幂等 |
| `Wiggle(target, 1.1, 5*DEGREES, 6, 1.0)` | 左右摆动（幅度渐衰）+ 轻微放大 | 绕自身中心旋转 `sin(TAU·n·α)·(1−α)`，保留原角度/缩放 |
| `GrowFromCenter(target, 0.8)` | 从中心缩放长出 + 淡入 | `defines_prestate`：开始前不可见；缩放/透明度 0→1 |
| `MoveAlongPath(target, path, 2.0)` | 沿折线按弧长滑动 | `path` 可为 `vector<Vec2>` 或对象；对象路径每次 `recapture_start` 取 `world_points()`，移动路径后重播也能跟上 |
| `make_polygon(vertices)` | 任意多边形 | `Polygon : PathMobject`，默认填充，可 `set_fill/set_stroke`、参与 Transform |
| `make_regular_polygon(n, radius)` | 正 n 边形 | 首顶点在正上方（三角形朝上），`sides()/radius()` |

`examples/manim_classics.cpp`（1280×720，9.80 s / 588 帧）：左半 Dot 沿 sin 曲线 `MoveAlongPath`；右上 `Write`
写出 `a² + b² = c²` 后 `Indicate` 高亮；右下正六边形 `GrowFromCenter` → `Wiggle` → `Indicate`；
并用 `scene.play(a, b)` 并行、`LEFT/UP/TAU/DEGREES` 常量。产物 `output/manim_classics.png` / `.mp4`。

---

## 文字排版（阶段 4）

### 为什么不用 FreeType

方案 §5.6 建议"先用 FreeType 做普通文字，LaTeX 拖到阶段 4，用外部 latex 生成 SVG 再解析"。
本库走了另一条路：**自带一个 TrueType 轮廓解析器**（`include/mathanim/truetype.hpp`），
理由有两条：

1. **字形是矢量轮廓**，能直接参与 `Transform` 形变动画；位图做不到。
2. **零第三方依赖 + 确定性渲染**（方案 §5.7）：不链接 FreeType、不调用外部 latex，
   任何机器上同一份字体渲染出同一张图。

### 用法

```cpp
// 普通文字（UTF-8）
auto title = make_text("mathanim", 1.4f).set_color(WHITE);
title.move_to(Vec2{0.0f, 2.0f});

// 数学排版（LaTeX 子集）
auto f = make_math_text("f(x) = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}", 0.8f);
f.move_to(Vec2{0.0f, 0.8f});
```

支持的 LaTeX 子集：

| 语法 | 说明 |
| --- | --- |
| `x^2` / `x_i` | 上标 / 下标（同时出现时上下标并列，不会串成嵌套） |
| `\frac{a}{b}` | 分数（分子分母自动降到 0.8 倍，分数线落在数学轴上，上下留净空） |
| `\binom{n}{k}` | 二项式系数（无分数线，圆括号随高度伸缩） |
| `\sqrt{x}` | 根号（用 Size1 字体真实的 √ 字形 + 独立横杠） |
| `\alpha` `\beta` `\Gamma` `\sum` `\int` `\prod` … | 希腊字母与常用符号（200+ 条命令表，含 `\le` `\ge` `\ne` `\mapsto` 等别名） |
| `\sin` `\cos` `\log` `\max` `\lim` … | 函数名排成正体（不斜）；算符原子所以 `\sin x` 之间有细空 |
| `\sum_{i=1}^{n}` `\prod` `\bigcup` … | 上下标排在**正上 / 正下**（`\int` 例外，仍在右侧） |
| `\lim_{x \to 0}` `\max_{x}` `\sup` `\inf` | 函数名类也算符，上下限同样排正上 / 正下 |
| `\left( … \right)` | **自适应定界符**：按内容高度在 Main(1em) → Size1(1.2em) → Size2(1.8em) 里挑，仍不够就纵向拉伸；支持 `( ) [ ] \{ \} | \| \langle \rangle \lfloor \rfloor \lceil \rceil`，`.` 表示空定界符 |
| `\begin{pmatrix} a & b \\ c & d \end{pmatrix}` | 矩阵环境：`matrix` / `pmatrix` / `bmatrix` / `Bmatrix` / `vmatrix` / `Vmatrix`；`&` 分列、`\\` 换行，列居中 |
| `\begin{cases} x & x \ge 0 \\ -x & x < 0 \end{cases}` | 分段函数（`rcases` 同理）：左对齐 + 左侧大括号 |
| `\begin{aligned} a &= b \\ &= c \end{aligned}` | 对齐环境（`align` / `align*` / `split`）：奇偶列右 / 左交替，**等号对齐** |
| `\vec{a}` `\hat{x}` `\bar{x}` `\overline{AB}` `\tilde{x}` `\dot{x}` | 重音：矢量箭头、尖帽、横线、波浪、点（矢量轮廓自己画，不依赖组合变音符字形） |
| `\text{…}` `\textrm{…}` | 普通文字：保留空格、正体（主字体），中文走回退字体 |
| `\,` `\:` `\;` `\ ` `\quad` `\qquad` | 间距命令（1/6em、2/9em、5/18em、0.33em、1em、2em） |
| `\mathbb{R}` `\mathbf{x}` `\mathrm{d}` `\mathit{x}` | 字体切换（黑板体/粗体当前字体没有，退化成主字体正体；`\mathit` 用斜体） |
| `{ }` | 分组 |

排版遵循 TeX 的原子类别与间距规则（TeXbook Ch.18）：细空 `1/6 em`、中空 `2/9 em`、
粗空 `5/18 em`，二元运算符在列表开头会降级成普通原子（所以 `-b` 不会多出空格）。
数学模式里的 `-` 用减号 `U+2212`（在数学轴上），不是贴基线的 ASCII 连字符。

### 坐标系与对齐

* `y = 0` 是**基线**（x 向右，y 向上），和 TeX 一致；下标会伸到基线以下。
* `x = 0` 默认落在文字的**墨迹水平中心**（和 `Circle` / `Square` 等其它 Mobject 一致，
  `move_to` 就是把文字摆在目标位置）。
* 需要左/右对齐时用 `.set_alignment(TextAlign::Left / Right)`。

### 字体

自带 KaTeX 数学字体（MIT 许可，`third_party/fonts/`）：

| 字体 | 覆盖 |
| --- | --- |
| `KaTeX_Main-Regular` | ASCII、大写希腊、常用符号 |
| `KaTeX_Math-Italic` | 小写希腊、斜体字母数字 |
| `KaTeX_Size1-Regular` | `∑` `∏` `∫` `√` 等大算符，1.2em 定界符 |
| `KaTeX_Size2-Regular` | 1.8em 大定界符（`()` `[]` `{}` `⟨⟩` `⌊⌋` `⌈⌉`）、`\widehat` `\widetilde` 字形 |
| `KaTeX_AMS-Regular` | AMS 符号 |

查找顺序（`src/truetype.cpp` / `src/text.cpp`）：

1. `MATHANIM_FONT` 环境变量（指定单个字体文件）
2. `MATHANIM_FONT_DIR` 环境变量（指定字体目录，运行时覆盖）
3. 启动期注册的目录（`Font::add_search_path`，由 `font_bootstrap.hpp` 在程序启动时调用）
4. 可执行文件旁的 `fonts/`、`../fonts/`、`../share/mathanim/fonts/`
5. 系统字体目录（`C:/Windows/Fonts` 等）兜底

> 自己换字体：把 `.ttf` 放进一个目录，设 `MATHANIM_FONT_DIR` 指向它即可；
> 也可以直接 `Font::load("path/to/xxx.ttf")` 后用 `FontSet::make(...)` 组装字体集。

### 中文标签（回退字体）

KaTeX 数学字体只有拉丁字母和希腊字母，做中文标签要另外找一个中文字体兜底：

```cpp
auto fonts = FontSet::load_default();
if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

auto title = make_math_text("一元二次方程求根公式的推导", 0.44f, fonts);
```

`Font::find_cjk_font()` 会依次找：环境变量 `MATHANIM_CJK_FONT` 指定的文件 → Windows 的
微软雅黑 / 黑体 / 宋体 / 楷体 / 等线 → macOS 的苹方 / 黑体 → Linux 的 Noto CJK / 文泉驿。
找不到就返回 `nullptr`，**不会报错**，只是中文显示不出来（缺字形按空格处理）。

回退字体是**显式开启**的，不设置时行为和以前完全一样 —— 这样渲染结果保持确定性
（方案 §5.7），不会因为"这台机器有没有装某字体"而变。

---

## 示例

| 示例 | 说明 |
| --- | --- |
| `examples/hello.cpp` | 最小用例：建对象、加场景、渲染 |
| `examples/circle_to_square.cpp` | 圆变方：`Create` + `Transform` |
| `examples/function_graph.cpp` | 函数曲线生长（`Axes` + `Graph`） |
| `examples/math_text.cpp` | 文字排版：普通文字 + 分数 / 根号 / 希腊字母 / 文字形变 |
| `examples/quadratic_formula.cpp` | **一元二次方程求根公式的推导**（见下） |
| `examples/latex_showcase.cpp` | **LaTeX 排版能力展示**：定界符 / 矩阵 / cases / aligned / 重音 / limits / 中文 |
| `examples/latex_syntax.cpp` | **LaTeX 语法速查表**：左列源码写法、右列排版结果 |
| `examples/matching_tex.cpp` | **符号匹配形变**：`Transform` 与 `TransformMatchingTex` 同一组公式对比 |
| `examples/number_line.cpp` | **数轴 NumberLine**：刻度 / 标签 / 箭头 / `point(v)` 定位 + 点沿轴滑动 |
| `examples/curves_camera.cpp` | **B + C 综合**：隐函数圆 + 参数曲线 + 花括号标注 + 相机推近/拉回 |
| `examples/space3d.cpp` | **3D 基础**：透视投影坐标系 + 螺旋线/波浪圆空间曲线 + `Orbit` 环绕视角 |
| `examples/surface3d.cpp` | **3D 曲面**：环面（背面剔除）+ 波纹面（双面光照），深度排序填充 + `Orbit` 转半圈 |
| `examples/style_options.cpp` | **风格选项**：命令行选择填充方式 / 文字样式 / 显示方式，产物名带三个选项 |
| `examples/manim_classics.cpp` | **Manim 经典动画**：MoveAlongPath 沿曲线 / Write+Indicate 公式 / 六边形 Grow→Wiggle→Indicate |

### 求根公式的推导

`examples/quadratic_formula.cpp` 是最完整的一个示例，把前面几块能力串了起来：
标题、每一步的说明文字、**同一个式子连续形变**、把推完的步骤抄写成推导清单、
最后给结论画框并做数值验证。

```bash
cmake --build build
./build/quadratic_formula.exe output      # 输出最后一帧 PNG
```

它演示的关键点：

* **连续形变**：式子一步步从 `ax^2+bx+c=0` 形变到 `x=\frac{-b\pm\sqrt{b^2-4ac}}{2a}`。
  同一个对象一路形变下去，第二次形变的起点是第一次的终点（见下面第 12 条设计决策）。
* **形变终点带着位置**：形变会连位置一起插值，所以让形变终点放在下一行，
  式子就一边变形一边往下挪，省掉一个单独的 `Shift`。
* **抄写推导清单**：每推完一步，就把它淡入到下方固定的一行，最后形成完整的推导过程。
* **中文说明**：每一步配一句中文说明（走回退字体）。

### LaTeX 排版能力展示

`examples/latex_showcase.cpp` 把上面这些排版能力排成一张海报并逐行 `Create` 写出
（11.86 s，1280×960）：

```bash
./build/latex_showcase.exe output                     # 最后一帧 PNG
MATHANIM_FFMPEG=E:/tools/ffmpeg/ffmpeg.exe ./build/latex_showcase.exe output   # 另出 MP4
```

* **自适应定界符**：`\left( \frac{a}{b} \right)` 里的括号会跟着分数长到 1.2em；
  `\left| \begin{matrix} … \end{matrix} \right|` 的行列式竖线会纵向前后拉伸。
  实现是逐档换字体（Main 1em → Size1 1.2em → Size2 1.8em），都装不下才对最大那档做
  **纯纵向拉伸**（横向不缩放，笔画粗细不变，效果接近 TeX 的堆叠式大定界符）。
  双竖线 `\|` 直接用两根细矩形画（字体里的 `‖` 字形不完整）。
* **矩阵环境**：`pmatrix` / `bmatrix` / `Bmatrix` / `vmatrix` / `Vmatrix` / `matrix`；
  `&` 分列、`\\` 换行，支持嵌套（`\begin{pmatrix}` 里再放 `\begin{matrix}`）。
  行距取 `max(上行深度 + 本行高度 + 0.3em, 1.2em)`，含分数的行不会互相压住。
* **`cases` 分段函数 / `aligned` 对齐**：`cases` 全部左对齐 + 左大括号；
  `aligned` 奇偶列右/左交替，于是两行的 `=` 严格落在同一个 x 上。
* **重音**：`\vec \hat \bar \overline \tilde \dot` 全部用矢量轮廓画（箭头 + 三角头、
  两段斜线组成的尖帽、横线、字体里的波浪字形、实心圆点）。每一条笔画单独成组，
  否则同一组内 even-odd 会把交叉处挖空。
* **上下限**：`\sum_{i=1}^{n}`、`\lim_{x \to 0}` 的上下标排在正上 / 正下并各自居中；
  `\int` 例外（TeX 的 nolimits），上下标仍在右侧。

### LaTeX 语法速查表

`examples/latex_syntax.cpp` 是一张"左列源码、右列结果"的对排版（1400×2100，12.37 s / 742 帧）：
左列把每条 LaTeX 写法当普通文字排出来（浅蓝），右列是 `MathText` 的排版结果（白），
黄色小节标题分六组——基本 / 大算符 / 定界符 / 环境 / 重音 / 文字·字体·间距。

```bash
./build/latex_syntax.exe output                     # 最后一帧 PNG
MATHANIM_FFMPEG=E:/tools/ffmpeg/ffmpeg.exe ./build/latex_syntax.exe output   # 另出 MP4
```

---

## 按符号匹配的形变（TransformMatchingTex）

`Transform` 把两组轮廓按"尺寸相似度"整排重配对：改一个公式时，即使大部分符号没变，
它们也会跟变了的符号互相拉扯着变形。`TransformMatchingTex` 改成按**符号键**匹配：

```cpp
auto work   = make_math_text("x^2 + 2x + 1 = 0", 0.5f);
auto target = make_math_text("x^2 + 2x = -1",   0.5f);
target.move_to(work.position());

scene.play(TransformMatchingTex(work, target), 1.8);   // 只动需要动的符号
```

* 排版时每个轮廓组都带一个**符号键**（`MathText::group_keys()`，与组一一对应）：
  字形 = `g:<码位>:<字体偏好>`（斜体 `x` 与 `\mathrm{x}` 是两个符号）；分数线 `bar:frac`、
  根号 `sqrt:sign` / `sqrt:bar`、重音 `acc:vec:bar` / `acc:hat:a` / …；
  定界符带 `L:` / `R:` 前缀（左括号只配左括号）。
* 形变时对两边的键序列做**带位置偏好的最长公共子序列**（配对得分 `100 − 40·|位置差|`）：
  键相同的组互相形变（尺寸一样的字形就是纯平移），只在起点有的组收缩成点、
  只在终点有的组从中心长出来。
* 连续多次 `TransformMatchingTex` 也能衔接：收缩掉的组带一个"死键"（`x:gone`），
  下一轮不会参与配对；`blend_matched()` 会把新键一起写回对象。
* 任何一边不是 `MathText` 时自动退化成普通 `Transform`。

`examples/matching_tex.cpp` 用同一组 `x^2 + 2x + 1 = 0 → x^2 + 2x = -1` 上下对比两种形变
（4.40 s / 264 帧 / 1280×720，输出 `output/matching_tex.png` 与 `.mp4`）：
普通 `Transform` 里 `+` 会去变 `=`、`1` 会去变 `−`；`TransformMatchingTex` 里
`x^2 + 2x` 纹丝不动，等号滑过去、`+` 收缩、`−` 长出来。

---

---

## 字体与动画优化（准备 3D 前的一轮打磨）

### 字体 / 排版

* **自适应 Bézier 细分**（`src/truetype.cpp`）：原来每条二次曲线固定 8 段；现在按弦高偏差
  `|p0 − 2c + p1|` 选段数（容差 0.0006 em，1~24 段）。平缓曲线只 1~3 段（点更少、光栅化更快），
  弯得厉害的给更多段 —— 2D 相机推近 2~3 倍也看不到折线。
* **斜体修正**：`layout_script` 里测出基底墨迹探出 advance 的量（`f`、`j` 这类斜体字母），
  上/下标起点改为 `base.width + max(0.04em, overhang + 0.02em)`，`f^2` 不再压到 f 的钩上。
* **`\sqrt[n]{x}`**：解析可选根指数（扫描到同层 `]` 后交给子解析器），排成 0.55 倍字号、
  压在根号上勾的左上角（基线与横杠齐平略抬），不撑宽。
* 伽马/斜体字体键照旧；新增字形仍走 `Font` 缓存。

### 动画

* **默认缓动改为 `easing::smooth_step`**（类 Manim 的 smooth，缓入缓出）；要匀速显式
  `anim.set_easing(easing::linear)`。`Create` / `FadeIn` / `Transform` / `Orbit` 全部受益。
* **`Scene::settle()` 增量结算**：只把"上次结算之后新加入"的动画推进到 1.0
  （`settled_count_`），脚本里 `play()` 很多次时从 O(n²) 降到 O(n)。

## 3D 准备

```
3D 数学源 (Vec3) ──View3D::project──▶ 2D 本地坐标 ──PathMobject──▶ 现有光栅化/描边/填充
```

* `Vec3` 补了叉积 / 归一化 / 除以标量；`Mat4` 补了 `look_at` 与 `perspective`（右手系，OpenGL 约定）。
* `View3D`：相机绕 target 的球坐标（`yaw_deg` / `pitch_deg` / `distance` / `fov_deg` / `viewport`），
  `eye()` / `depth(p)` / `project(p)`；z 向上，相机背后的点按最小深度夹住，极远点 clamp 防撑爆包围盒。
* `Axes3D`：x（红）/ y（绿）/ z（蓝）三轴 + 可选 xy 平面网格，都是 2D 子对象；
  `set_view()` 重新投影；`axis_x()/axis_y()/axis_z()` 可逐个 `Create`。
* `SpaceCurve`：3D 参数曲线投影成 `PathMobject`，可 `Create` 沿曲线生长，`set_view()` 重投影。
* `Orbit`：一次驱动一组 3D 对象的 (yaw, pitch)（保持 distance/target/fov/viewport），
  走当前缓动；是后续 3D 镜头动画的最小实现。

```cpp
View3D view; view.yaw_deg = -52; view.pitch_deg = 24; view.distance = 8;
auto axes = std::make_shared<Axes3D>(view, 2.3f, 4, 0.5f);    // 4×4 格网
auto helix = std::make_shared<SpaceCurve>(f, 0.0, 4 * PI, 280, view, CYAN, 0.042f);
scene.play(Orbit({axes, helix}, 163.0f, 30.0f), 4.2);          // 绕一圈
```

`examples/space3d.cpp`（1280×720，10.40 s / 624 帧）演示整套流程，
产物 `output/space3d.png` 与 `output/space3d.mp4`。

## 3D 曲面：深度排序填充（Surface3D）

```
f(u,v) → 网格顶点 (nu+1)×(nv+1) → 每格一个四边形面（PathMobject）
       → 按相机 depth 从远到近排序成 children → 逐面 fill + 按法向 Lambert 着色
```

```cpp
View3D view; view.yaw_deg = -48; view.pitch_deg = 24; view.distance = 8.5;
auto torus = std::make_shared<Surface3D>(
    [](double u, double v) {
        const float R = 1.15f, r = 0.45f;
        return Vec3{(R + r * std::cos(v)) * std::cos(u),
                    (R + r * std::cos(v)) * std::sin(u),
                    r * std::sin(v)};
    },
    0.0, 2 * PI, 36, 0.0, 2 * PI, 18, view, Color::hex(0x5b8def), 0.008f,
    Color{1, 1, 1, 0.22f});
torus->set_cull_backface(true);     // 参数方向让 ∂u × ∂v 朝外 → 只画正面
torus->move_to(Vec2{-3.0f, -0.35f});
scene.add(torus);
scene.play(Orbit({torus}, 132.0f, 30.0f, 4.6));   // 和别的 3D 对象一样用 Orbit 转
```

* **画家算法**：每个面是一个 2D 填充子对象（4 个投影点 + 自己明暗后的颜色），
  `rebuild()` 算每面中心到相机的 `depth`，`children_` 按深度**从远到近**排列：
  远面先画、近面后画自然遮挡。不需要深度缓冲，光栅化/抗锯齿全部复用现有 `Canvas`。
* **正面约定**：法向 ∝ `∂u × ∂v`（用四边形对角线叉积 `(c−a)×(d−b)`，非平面四边形也稳定）。
  `set_cull_backface(true)` 只保留 `n·(eye−center) > 0` 的面（球 / 环面参数顺序要让法向朝外）；
  默认双面，背面把法向翻向相机后照样受光。
* **光照**：`color` 为基色，`factor = ambient + (1−ambient)·max(0, n·L)`（`L` 为指向光源的方向，
  世界坐标；`set_light` / `set_ambient`，默认 `(0.35,−0.55,0.75)` / 0.32）。
  `set_shading(false)` 时所有面就是基色；`color` 是基色，`Mobject::set_color` 改为虚函数，
  `Surface3D` 覆写它保留明暗重新着色（`MobjectHandle::set_color` 也会正确派发）。
* **抗锯齿接缝**：关掉描边时，相邻面各自只盖住边的半个像素，背景会从网格缝里透出来。
  无描边模式下每个面沿质心外扩 `viewport.x × 0.0006`（≈0.6px，与分辨率无关），
  相邻面互相压住就看不到缝了；开描边时描边本身盖住接缝。
* **深度顺序可查**：`face_count()`（nu×nv）、`visible_face_count()`（剔除后）、
  `depth_order()`（远→近的面编号，面编号 = `j*nu + i`）。
* **快照确定性**：`children_` 的顺序随视角变化，不能按下标逐个拷状态；
  `Surface3D::copy_state_from` 从快照拷回参数 + 视角后整体 `build_geometry()` + `rebuild()`，
  所以"先渲染后面帧、再回头渲染前面帧"结果一致。
* 每个面带 `fill`（明暗色）与可选 `stroke`（网格线）；`FadeIn` / `Create` 的透明度
  通过父对象传给子对象（子对象继承不透明度），整片曲面一起淡入。
* 与 `Axes3D` 一致，曲面位于本地投影坐标（原点居中，范围 ≈ `view.viewport`），
  用 `move_to` / `scale_by` / `rotate` 摆放。

`examples/surface3d.cpp`（1280×720，8.20 s / 492 帧）：环面（背面剔除 + 半透明网格线）+
波纹面 `z = 0.85·sin(3.6r)/(3.6r)·e^(−0.1r²)`（双面光照），`Orbit` 把 yaw 从 −48° 转到 132°。
产物 `output/surface3d.png` 与 `output/surface3d.mp4`。

## 风格选项：填充方式 / 文字样式 / 显示方式

三个维度都由用户自行选择：代码里设 API，示例里用命令行切换。

### 填充方式：`Surface3D::set_fill_mode(SurfaceFillMode)`

| 枚举 | 效果 |
| --- | --- |
| `Solid`（默认） | 实体面填充；是否打光由 `set_shading` 决定，描边由 `set_edges`（或构造参数）决定 |
| `Translucent` | 半透明面填充：alpha = 基色 alpha × `set_fill_alpha()`（默认 0.5），画家算法从远到近混合，能透过近面看到远面 |
| `Wireframe` | 只画线框、不填充；没显式设网格线时用面自身的明暗色画 0.010 细线（X 光效果） |
| `SolidWireframe` | 实体面 + 网格线；没设网格线时自动加 0.010 细线 |

```cpp
surface->set_fill_mode(SurfaceFillMode::Translucent).set_fill_alpha(0.55f);
surface->set_fill_mode(SurfaceFillMode::Wireframe);
```

`set_fill_mode` / `set_fill_alpha` 触发 `rebuild()`，和 `set_shading` / `set_cull_backface` / `set_edges` 正交；
`copy_state_from` 快照还原也保留填充方式与半透明度。半透明示例里环面不剔除背面，才能看到远面。

### 文字样式：`TextStyle` + `FontFamily`

`FontSet` 新增 `sans_serif()`（KaTeX_SansSerif）；`Text::set_family(FontFamily)` 选字体族：
`Serif`（主字体）/ `SansSerif`（无衬线）/ `MathItalic`（数学斜体——数字等缺字回退主字体，中文走回退字体）。

```cpp
auto title = make_text("Surface Style", TextStyle::title(0.42f)
                                           .with_color(theme.foreground)
                                           .with_family(FontFamily::SansSerif), fonts);
auto note  = make_math_text("\\frac{a}{b}", TextStyle::body(0.3f).with_color(theme.accent), fonts);
```

* `TextStyle` 字段：`font_size` / `color` / `opacity` / `alignment` / `family`；
  值语义链式 `with_size/with_color/with_opacity/with_alignment/with_family`；
  预设 `title()/heading()/body()/caption()`（caption 默认灰色）。
* `make_text(content, TextStyle, fonts)` 与 `make_math_text(latex, TextStyle, fonts)` 重载一次套好全部属性；
  `MathText` 用数学字体，忽略 `family`（只影响普通 `Text`）。
* `Text::clone()` / `copy_state_from()` 也保留字体族。

### 显示方式：`DisplayMode` + `Theme`（`style.hpp`，header-only）

`Theme::for_mode(DisplayMode::Dark / Light / Blueprint)` 返回一套纯数据配色：
`background / foreground / muted / accent / secondary / grid / edge`。
`Light` 是暖纸白底（适合讲义 / 论文插图），`Blueprint` 是深蓝底 + 青色强调。
配合新增的 `Scene::set_background(theme.background)` 切换画布底色；`Theme` 本身不依赖 Scene / 文字 / 3D。

```cpp
const Theme theme = Theme::for_mode(DisplayMode::Light);
scene.set_background(theme.background);
auto torus = std::make_shared<Surface3D>(..., theme.accent, 0.008f, theme.edge, opt.fill);
```

### 示例：`examples/style_options.cpp`

命令行选三个维度，产物文件名自带三个选项（`--fill=...` / `--text=...` / `--display=...` 也可，`--help` 看选项）：

```bash
./build/style_options.exe output                                           # 默认 solid / serif / dark
./build/style_options.exe output --fill translucent --display dark
./build/style_options.exe output --fill wireframe --text sans --display light
./build/style_options.exe output --fill solidwireframe --text math --display blueprint
```

`output/` 里已有四张对照图（默认组合另出 MP4，7.15 s / 429 帧）：

| 产物 | 组合 |
| --- | --- |
| `output/style_solid_serif_dark.png` / `.mp4` | 实体面（无网格线，靠光照）+ 衬线 + 暗色 |
| `output/style_translucent_serif_dark.png` | 半透明（环面不去背面）+ 衬线 + 暗色 |
| `output/style_wireframe_sans_light.png` | 线框（明暗色线）+ 无衬线 + 浅色主题 |
| `output/style_solidwireframe_math_blueprint.png` | 实体 + 网格线 + 数学斜体 + 蓝图主题 |

（示例在 `--fill solid` 时不传网格线、`solidwireframe` 才加主题网格线，所以两种模式下画面明确可分。）

**下一步 3D**：深度雾化/线宽随深度变化、球面相机 `Camera3D` 与场景级 3D 相机、
3D 箭头与标签、任意三角网格（非参数曲面）、锁定 3D 轴的组合镜头。

---

## 数轴、曲线与相机（B + C）

### NumberLine 数轴

```cpp
auto nl = std::make_shared<NumberLine>(-3.0f, 3.0f, 10.0f);
nl->add_ticks(1.0f, 0.15f)          // 向下的刻度线（step, 高度, 颜色, 线宽）
   .add_labels(1.0f, 0.30f)          // 数字标签（负数用 U+2212；自动排在刻度下方）
   .add_arrow();                     // 右端（+∞）箭头
nl->move_to(Vec2{0.0f, -1.6f});
scene.add(nl);
dot.move_to(nl->point(2.0f));        // 数学值 → 世界坐标（含位置/缩放/旋转）
```

* 轴本身是 `PathMobject` 的路径：`Create(nl)` 会沿轴画出来；刻度、标签、箭头都是**子对象**。
* 渲染时父对象的不透明度会**乘给子对象**（这次顺手补的渲染语义）：所以 `Create` / `FadeIn(nl)`
  会把整条数轴一起淡入；要单独动某个标签/刻度用 `label_at(i)` / `tick_at(i)`。
* 支持非整数范围/步长（`add_ticks(0.5f)` 只取范围内的倍数，不累积浮点误差）。

### Brace 花括号标注

```cpp
auto brace = make_brace(from, to, /*height=*/0.26f, /*up=*/false, ORANGE, 0.04f);
label.move_to(brace->label_point(0.34f));   // 尖端外侧留白处，直接摆标签
```

两端各两个四分之一圆弧 + 中间尖端，描边绘制；半径受线段长度限制（短括号不自交）。
`label_point()` 已算上对象的位置 / 缩放 / 旋转。

### 参数曲线与隐函数曲线

```cpp
Graph circle = Graph::from_parametric(axes, [](double t) {
    return Vec2{2 * std::cos(t), 2 * std::sin(t)};
}, 0.0, 2.0 * PI, 256, YELLOW, 0.04f);

ImplicitCurve ic = ImplicitCurve::from_function(
    axes, [](double x, double y) { return x * x + y * y - 4.0; }, 96, 96, CYAN, 0.045f);
ic.move_to(axes.position());   // 和 Graph 一样：本地坐标取 axes.to_screen，需摆到同一位置
```

* `Graph::from_parametric`：`f(t)` 返回数学坐标，同样支持 `Create` 沿路径生长。
* `ImplicitCurve`：Marching Squares 提取 `f(x,y) = level` 的等值线；每段存进 `extra_paths_`
  逐段描边（多分支天然支持）；鞍点用单元中心符号消歧。`Create` 效果是整体淡入。

### 2D 相机

```cpp
scene.play(CameraTo(scene.camera(), Vec2{1.25f, 0.95f}, 6.0f), 1.8);   // 推近：中心 + 画面宽度
scene.play(CameraTo(scene.camera(), Vec2{0.0f, 0.0f}, 14.0f), 1.6);   // 拉回全景
// 单独平移 / 缩放也可以用已有动画驱动相机：
scene.play(Shift(scene.camera(), Vec2{1.5f, 0.0f}), 1.0);
scene.play(ScaleTo(scene.camera(), 2.0f), 1.0);                        // 2 倍拉近
```

* `Camera` 复用 `Mobject` 的位置 / 缩放：`position` = 画面中心，`scale` = 放大倍率，
  世界宽度 = `base_width(14) / scale`；`Scene` 每帧把它应用为 `Canvas::set_viewport`。
* `Scene` 自带默认相机（中心 (0,0)、宽 14，和以前的可视范围完全一致），初始镜头用
  `scene.set_camera(center, world_width)` 设（会刷新相机快照）。
* **确定性**：`Scene::restore()` 会把相机也还原到快照，回头渲染更早的时刻镜头不会残留。
* `CameraTo` 同时插值中心与画面宽度（宽度按**等比**插值，缩放速度视觉均匀）。
  不要并行 `play_parallel(Shift(camera), ScaleTo(camera))`：同一对象同一时刻只由最后一个
  开始的动画驱动，两者会互相覆盖；用 `CameraTo` 一次写全。

## 测试

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

* `tests/test_math.cpp`：矢量/矩阵运算。**矩阵逆的参考值由 Python `fractions` 精确求解生成**
  （`tools/gen_math_reference.py`），逐项对照验证乘法顺序与求逆结果；
  另测 `Vec3` 叉积/归一化、`Mat4::look_at` / `perspective`（轴映射与透视单调性）。共 210 条断言。
* `tests/test_animation.cpp`：动画语义，重点覆盖两个历史坑：
  * Transform 点数对齐（圆 72 点 → 方 4 点，重采样后逐点插值，并做起点对齐避免"扭转"）
  * Transform 之后的 replacement 语义（`Transform` 保持身份，`ReplacementTransform` 换身份）
  * 以及确定性渲染：同一时刻两次渲染必须得到完全相同的像素。
  * `TransformMatchingTex`：`ab→ad` 结束时 a/d 落在目标处、b 缩成点；连续两次形变
    （`ab→ad→ae`）死键不误配；非文字对象退化成普通形变；默认缓动为 smooth_step、Manim 语法
    （方向/角度常量、`Write/ShowCreation/TransformMatchingShapes` 别名、variadic `play` 并行）；
    `Indicate`/`Wiggle`/`GrowFromCenter`/`MoveAlongPath`（脉冲/晃动首尾精确复原、弧长采样、路径对象
    `recapture_start`、Scene 中途高亮与预状态）。共 290 条断言。
* `tests/test_text.cpp`：字体与排版。覆盖 UTF-8 编解码、空字形、字形孔洞、
  上下标、分数、根号、希腊字母、**TeX 间距规则**、**墨迹对齐**，
  **自适应定界符高度/空定界符**、**矩阵行不重叠**、**cases 大括号**、
  **aligned 等号同 x**、**limits 上下标居中**、`\binom`、五种重音、`\text` 保留空格、
  间距命令、减号 `U+2212`、函数名细空，以及"含中文的字体路径必须能打开"（Windows ANSI 代码页的坑）。
  还覆盖**符号键与按符号匹配的形变**（键区分斜体/正体、定界符左右、矩阵单元；
  `ab→ad` 收缩点宽度为 0、`\left(x\right)→\left(y\right)` 只配括号）、
  **`\sqrt[n]` 根指数高度/宽度**、**斜体修正（`f^2` 上标不压钩）**、自适应细分点数范围；
  **`TextStyle` / `FontFamily`**（预设与链式字段、`make_text/make_math_text(s, style)` 套用、三种字体族
  的 `a` 轮廓互不相同、MathItalic 缺中文走回退字体、clone 保留字体族）。共 193 条断言。
* `tests/test_objects.cpp`：`NumberLine`（`point()` 的映射与变换、刻度/标签数量与 U+2212 负号、
  克隆槽位）、**子对象不透明度传递**（父 0.5 × 子 0.5 = 0.25 白，按像素验证）、`Brace`
  （端点/尖端/label_point/up=false）、参数曲线与隐函数圆（等值线点满足 |r−1.5|<0.06）、
  `Camera`（`ScaleTo` 放大后白色像素面积约 4 倍、回头渲染 t=0 相机还原、`Shift` 平移出画、
  `CameraTo` 几何平均宽度）、`View3D` 投影/透视单调性、`Axes3D` 子对象与 `set_view`、
  `SpaceCurve` 采样、`Orbit` 中/终点/幂等、3D clone；`Surface3D` 面数/投影/远→近排序、
  Lambert 光照（正对=基色、侧光=环境光）、`set_color` 保留明暗、球面背面剔除（可见面法向都朝相机）、
  转 180° 后顺序改变、快照还原后顺序与面数据逐项一致、`Orbit` 驱动、场景中途/回头渲染逐像素一致；
  **填充方式**（Solid/Translucent/Wireframe/SolidWireframe 的 filled/描边/线色、`fill_alpha`、显式网格线、
  clone 保留）、`Theme` 三套配色的前景/背景亮度对比与 `Scene::set_background` 实际像素；
  `Polygon` / `RegularPolygon`（外接圆半径、首顶点朝上、三角形、clone 保留参数）。共 437 条断言。
* `tests/ttf_crosscheck.cpp`：本库的 TrueType 解析器与 **fontTools**（业界参考实现）
  逐码位交叉校验 `advance` 与轮廓数——673 个码位 0 不符。

PNG 编码器也做过独立校验：用 Python 的 `zlib` 解码本库输出的 PNG，逐块校验 CRC 并还原像素。

---

## 设计决策

1. **混合库形态**（方案 §2.3）：数学模板（`vec.hpp` / `matrix.hpp`）header-only；核心引擎编译进
   静态库 + 动态库双产物；对外只有一个 umbrella header `mathanim.hpp`。
2. **导出宏**：`MATHANIM_API` 在 Windows 上区分 `dllexport` / `dllimport`，Linux/macOS 用
   `visibility("default")`，配合 `-fvisibility=hidden` 可以隐藏内部符号。
3. **自研 PNG 编码器**：避免引入第三方依赖，同时顺手解决了"渲染层零依赖"的问题。
   DEFLATE 用固定 Huffman + LZ77 实现，PNG 用 `Up` filter，压缩率足够（276 帧 960×540 的
   APNG 约 4 MB）。
4. **不用 `std::system` 调 ffmpeg**：`cmd.exe` 对"以引号开头"的命令行会按最后一个引号切分程序
   路径，带引号的 exe 路径直接失效。改用 `CreateProcessW` 直接启动，路径与参数都不会被 shell 改写。
5. **动画用 `shared_ptr` + `clone()`**：如果按值存放基类会发生**对象切片**，
   `ReplacementTransform` 之类会被切成 `Animation`，派生行为全部丢失。
6. **确定性渲染**：每次渲染前把场景对象恢复到入场快照，再按时间推进，保证同一个 alpha
   一定渲染出同一画面。
7. **自研 TrueType 解析器**（替代 FreeType）：见上面"为什么不用 FreeType"。
   解析 `head`/`maxp`/`hhea`/`hmtx`/`loca`/`glyf`/`cmap`(format 4 & 12)/`name`，
   支持简单字形与复合字形，二次贝塞尔离散化成折线。
8. **字形孔洞用 even-odd 多轮廓填充**：`A` 的三角孔、根号的空腔都靠它，
   所以字形组要整组一起光栅化，而不是逐轮廓叠加。
9. **文字对齐按墨迹而不是排版盒**：TeX 的盒宽含字形两侧边距，用它居中会让
   最后一个字形的右边距把整段文字推偏。改用墨迹包围盒后居中才准。
10. **Windows 上路径统一按 UTF-8 处理**：窄字符文件 API 按系统 ANSI 代码页解释路径，
    `E:\文件\...` 这种路径会被误解码而打不开。库内部一律存 UTF-8，
    读写时用 `std::filesystem::u8path` / `GetModuleFileNameW` 转成宽字符。
11. **字体目录靠"启动期注册"传递，而不是固化绝对路径**：把安装前缀固化进库，
    一旦 `cmake --install --prefix` 换了目录就失效。改成由包配置把目录写进使用者的
    编译宏，`font_bootstrap.hpp` 里的注册器在 `main` 之前把它注册进库，
    于是路径跟着"实际安装位置"走。
12. **场景是声明式的：每个对象只由"最后一个已经开始的动画"驱动**。
    这是阶段 2 引擎的一个真实缺陷带来的设计决定。原来每个动画都按自己的起点快照
    往目标插值，于是同一条链上连续 `Transform` 时，后一个动画会拿"最初的形状"当起点，
    公式每一步都跳回原样。改成：
    * `Scene::play()` 在把动画加入时间轴前，先把对象**结算**到当前时刻
      （前面所有动画播完的状态），再重新捕获起点快照 —— 于是第二个形变的起点
      就是第一个形变的终点；
    * 播放时，一个对象只由它身上**最后一个已经开始的动画**驱动，没开始的动画不再
      碰这个对象（否则它们会用自己的旧快照覆盖正在进行的形变）。
13. **淡入/淡出要预设起始状态，但每个对象只预设一次**：对象在第一个动画开始前应该
    不可见。但"先淡入、后淡出"的对象上，淡出的预状态是"完全可见"，排在后面就会把
    淡入的预状态（不可见）覆盖掉。所以只有**第一个**定义预状态的动画能预设。
14. **形变按"符号尺寸相似度"保序对齐**：两个公式的符号个数常常不同，按下标硬配对
    会把 `+` 变形成 `=`。改用 Needleman-Wunsch 按尺寸相似度做保序对齐，
    配上的符号互相形变，配不上的一个收缩消失、一个从中心长出来。
15. **定界符"逐档换字体 + 纵向拉伸"**：KaTeX 没有可无限堆叠的定界符部件，所以按内容
    高度依次试 Main(1em)、Size1(1.2em)、Size2(1.8em) 的字形，都装不下就把最大那档
    **只拉长 y、不拉宽 x**（笔画粗细不变）。定界符的垂直中心对到**内容中心**而不是
    数学轴，矩阵那种上下不对称的内容才看起来居中。
16. **矩阵按“环境名”决定风格**：`pmatrix`→`( )`、`vmatrix`→`| |`、`Vmatrix`→自绘双竖线、
    `cases`→左大括号 + 全左对齐、`aligned`→奇偶列右/左交替（等号对齐）。行距用
    “上一行深度 + 本行高度 + 0.3em”（下限 1.2em），含分数的行不会重叠。
17. **分数上下留净空**：分子/分母与分数线之间各留 0.10em，否则数字会贴着横线像是被划掉。
    顺带修了 `Box::depth` 的老 bug：原来写成 `-(den_shift + den.height)`，分母的深度
    被算成了负数，定界符与矩阵高度都会跟着算错；正确是 `-den_shift + den.depth`。
18. **函数名是 Op 原子、`-` 是 U+2212**：`\sin` 等函数名行用 `Op` 类别，`\sin x`
    才有细空（之前是 `Ord`，会挤成 "sinx"）；数学模式里 ASCII `-` 换成减号 `U+2212`
    （连字符又短又低，不是减号）。`\mathrm`/`\mathbf`/`\operatorname` 现在会真正
    把整棵子树改成主字体正体（之前对不带大括号的参数无效）。
19. **光栅化按包围盒清空 / 合成**：`Canvas::fill_contours` / `fill_polygon` / `stroke_path`
    以前每次都把整幅覆盖率缓冲 memset 再全画布扫描合成。字形组通常只有几十×几十像素，
    1400×2100 的语法速查表有 1000+ 个字形组，每帧要扫约 30 亿像素（6 s/帧）。
    改为先算这些轮廓的像素包围盒（外扩 1px 给抗锯齿），只清、只合成这一块：
    同一帧 PNG **字节完全一致**，整段 742 帧视频从预计 40+ 分钟降到 7 分钟。
20. **形变按"符号键"匹配（`TransformMatchingTex`）**：轮廓组在排版时顺手带上符号键
    （字形 `g:码位:字体偏好`、`bar:frac`、`sqrt:sign/bar`、重音笔画、定界符加 `L:`/`R:` 前缀），
    存在 `MathText::group_keys()`。形变时用**带位置偏好的 LCS**（得分 `100−40·位置差`）
    对齐两串键：键相同才配对，配不上的起点组收缩、终点组长出。
    位置偏好解决"The same token 出现多次"的配对和"`=` 与 `1` 只能配一个时配谁"的选择；
    收缩掉的组写回一个死键 `x:gone`，所以连续多次匹配形变也不会误配。
    `blend_matched()` 必须跟 `Mobject::blend()` 同步更新键，`clone()` / `copy_state_from()`
    也要连键一起拷（否则快照丢键会退化成普通形变）。
21. **子对象继承父对象的不透明度**：`Canvas::draw_object` 以前只看自身 `m.opacity()`，
    对 `Group` / `Axes` / `NumberLine` 整组做 `Create` / `FadeIn` 时子对象要么全亮要么全灭。
    现在把父不透明度乘下来（`opacity = m.opacity() · parent_opacity`，递归传给 children），
    整组才能一起淡入；子对象自己的不透明度照样相乘。
22. **相机复用 Mobject 的位置与缩放**：`Camera` 就是"位置 = 画面中心、缩放 = 放大倍率"的
    `Mobject`，所以 `Shift` / `ScaleTo` 不改代码就能当镜头动画用。`Scene` 里相机不进
    `objects_`（`register_animation` 跳过它），快照单独存一份并在 `restore()` 里还原，
    否则"先渲染后面帧再回头渲染前面帧"时镜头会残留；`CameraTo` 一次插值中心+宽度，
    避开"同一对象同时只能被一个动画驱动"导致 parallel(Shift, ScaleTo) 互相覆盖的坑。
23. **字体细节是"量出来"的而不是查表**：TeX 的斜体修正表不在 TTF 里，于是直接用
    基底轮廓墨迹的右边界 `ink max_x − advance` 当 overhang；自适应细分按二次 Bézier
    的弦高公式 `|p0−2c+p1|/(4n²)` 反推段数（容差 0.0006 em）。两处都不改数据格式，
    却让 `f^2`、放大后的字形都能看。
24. **3D 复用 2D 渲染栈**：3D 不新开一套渲染器，而是 `View3D` 先把 3D 点透视投影成
    2D 本地坐标（`PathMobject` 的 points），投影一改就 `set_points` 重新投影。
    `Object3D` 接口只约定 `set_view/view`，`Orbit` 用 dynamic_cast 驱动所有目标；
    默认缓动 smooth_step + `settle()` 增量结算（`settled_count_`）让长脚本不再 O(n²)。
25. **面填充用"子对象顺序"当深度缓冲**：`Surface3D` 不往 `Canvas` 加深度缓冲，
    而是把每个四边形面做成一个填充子对象，按相机 depth **从远到近**排进 `children_`
    （画家算法）：Canvas 顺序绘制，近面后画自然盖住远面；深度相同的面按面编号打破平局，
    保证重建结果确定。代价是每面一次小包围盒填充（648 面环面 + 784 面波纹面
    492 帧只要 45 s），换来实现零侵入、可叠透明、可复用 `FadeIn` 透明度继承。
    因为 `children_` 顺序随视角变，`copy_state_from` 不能按下标拷子对象，
    而是拷回参数/视角后整体重建 —— 否则快照还原后会出现"面位置和颜色错配"。
26. **无描边时的抗锯齿接缝要外扩**：两个相邻面共享一条边，各自抗锯齿后都只覆盖
    约半个像素，背景从缝里透出来就是一圈网格暗线。无描边模式下把每个面的 4 个投影点
    沿质心外扩 `viewport.x × 0.0006`（约 0.6 像素），相邻面互相压住就无缝；
    有描边时网格线本身盖住接缝，不需要外扩。
27. **风格是"可组合的数据 + 枚举"，不做全局状态**：填充方式挂在 `Surface3D` 上由 `rebuild()` 按单个枚举
    派生每面的 filled / stroke / alpha（与光照、剔除、网格线设置正交）；文字样式是值语义 `TextStyle`，
    通过工厂重载套到 `Text`/`MathText`；显示方式 `Theme` 是 header-only 的纯配色数据（示例里把字段分给
    场景背景 / 各文字 / 曲面），不引入库级单例，所以同一进程里可以同时渲染多套风格，确定性也不受影响。
    字体族只换 `Text` 的基准字形字体，缺字仍走 `find_glyph` + 回退字体，不改变 MathText 的数学字体。

---

## 后续计划

* **预览窗口**：SDL2 实时预览（当前只支持离渲染）。
* **换 Skia 渲染后端**：只影响 `Canvas` 的实现，`Mobject` / `Animation` / `Scene` 不用改。
* **3D 进阶**：深度雾化与线宽随深度变化、球面相机 `Camera3D` 与场景级 3D 相机、
  3D 箭头与标签、任意三角网格（非参数曲面）、锁定 3D 轴的组合镜头。
* **更完整的 LaTeX 支持**：真正的 OpenType 数学布局（MATH 断连表）、
  `\mathbb` 真黑板体（需要额外字体）、多行公式整体编号。
* **更多数学对象**：向量（带标签的 `Arrow` 封装）、`Dot` 网格、极坐标曲线。
* **复刻 3Blue1Brown 片段**作为 showcase（`examples/function_graph.cpp` 已经是雏形）。
