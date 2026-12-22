# mathanim Linux 构建、验证与发布报告

**结论：** 在 Ubuntu 24.04 x86_64 上从 `main`（提交 `1168428`）完成 Release 构建、4/4 单元测试、安装与下游 `find_package` 验证、4 个示例的 PNG/MP4 冒烟测试，并生成及校验了 TGZ / DEB 发布包。**发布物可用**；另发现两处环境/兼容性问题，见文末「问题与建议」。

- 仓库：<https://github.com/alice-bluearchive/mathanim>
- 提交：`11684280513ab38cf1c02b003e4a85f6252930af`（`1168428 feat: Linux build, packaging and POSIX path fixes`）
- 系统：Ubuntu 24.04.5 LTS (Noble)，Linux 6.6.69 x86_64
- 工具链：GCC 13.3.0、CMake 3.28.3、Ninja 1.11.1、FFmpeg 6.1.1（`/usr/bin/ffmpeg`）

## 1. 依赖与构建

已执行 `apt-get update` 并确认安装：`build-essential cmake ninja-build git ffmpeg fonts-noto-cjk`。

| 步骤 | 结果 |
|---|---|
| `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` | 配置成功 |
| `cmake --build build` | 67/67 目标构建成功（静态库、动态库、13 个示例、5 个测试程序） |
| `ctest --test-dir build --output-on-failure` | **4/4 通过，0 失败**（`mathanim_math` / `mathanim_animation` / `mathanim_text` / `mathanim_objects`） |

## 2. 安装与下游 `find_package` 验证

- `cmake --install build --prefix "$PWD/install"` 成功，包含公共头文件、`libmathanim.a`、`libmathanim.so{,.0,0.1.0}`、CMake 包配置、6 个 KaTeX 字体、README。
- `tests/downstream` 配置/构建成功，运行结果：

| 程序 | 输出 | 结果 |
|---|---|---|
| `down_static` | `[OK] ./downstream.png (9720 bytes)` | 通过 |
| `down_shared` | `[OK] ./downstream.png (9720 bytes)` | 通过 |

- `readelf -d build/ds/down_shared` 显示 `RUNPATH: [/workspace/mathanim/install/lib]`，动态库可直接找到，**无需** `LD_LIBRARY_PATH`。
- 另将 TGZ 解压、DEB 解包到自定义前缀后分别重跑下游静态/动态程序，均 `[OK]`；`dpkg -i` 实际安装后不设 `CMAKE_PREFIX_PATH` 也能找到并运行（随后已 `dpkg -r` 卸载）。

## 3. 示例冒烟测试

使用 `MATHANIM_FFMPEG=/usr/bin/ffmpeg` 运行，终端均显示类 Manim 进度条及 `File ready at '...' (WxH, N frames, T s)`。

| 示例 | PNG | MP4（H.264） | 画面/帧数 |
|---|---|---|---|
| `quadratic_formula output` | 960×540，59 KB | 960×540，410 KB | 634 帧；公式推导中文标题与注释正常 |
| `manim_classics output` | 1280×720，82 KB | 1280×720，263 KB | 588 帧；标题“Manim 经典动画”等中文正常 |
| `surface3d output` | 1280×720，234 KB | 1280×720，1.5 MB | 492 帧；中文标题/标签、光照曲面正常 |
| `style_options output --fill wireframe --text sans --display light` | 1280×720，284 KB | 1280×720，4.3 MB | 429 帧；浅色主题、sans 字体、wireframe 显示正常，输出名为 `style_wireframe_sans_light.*` |

抽帧检查（`ffmpeg -ss 2`）确认公式、西文与中文字形渲染完整，无缺字或乱码。`file` 确认为有效 PNG 及 ISO Media MP4。

## 4. Linux 发布包

执行 `cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist`，生成：

| 文件 | 大小 | SHA-256 |
|---|---|---|
| `/workspace/mathanim/dist/mathanim-0.1.0-linux-x86_64.tar.gz` | 688 KB | `be492b615a24c31a6163aae94c74d3e81d6f45d6b78e7583d7a2ebea3266db63` |
| `/workspace/mathanim/dist/mathanim_0.1.0_amd64.deb` | 692 KB | `5e4cab9311bb49306bc9b687ac612e903d85d218abe1b1a9ca7dc849c9bd4650` |

**TGZ**（共 49 个条目）：解压根目录 `mathanim-0.1.0-linux-x86_64/usr/`，含 `include/mathanim/*`（含 `math/vec.hpp`、`matrix.hpp`、生成的 `version.hpp`）、`lib/libmathanim.a`、`lib/libmathanim.so*`、`lib/cmake/mathanim/*`、`share/mathanim/fonts/*.ttf`、`share/doc/mathanim/README.md`。

**DEB** 元数据：
- Package `mathanim`，Version `0.1.0`，Architecture `amd64`，Section `libdevel`
- Depends：`libc6, libstdc++6`；Installed-Size：3644 KB
- 内容与 TGZ 一致，符号链接正确（`libmathanim.so -> libmathanim.so.0 -> libmathanim.so.0.1.0`）
- 实际 `dpkg -i` 安装成功，`dpkg -s mathanim` 状态 `install ok installed`

## 5. 问题与建议

1. **FFmpeg 编码器受 PATH 影响（环境问题，非仓库缺陷）**
   - 本机 `command -v ffmpeg` 命中 `/usr/local/bin/ffmpeg`（自编精简版，**不含 `libx264`**），按默认方式运行示例时进度条走完后报 `Unknown encoder 'libx264'`，mp4 文件未生成。
   - apt 安装的 `/usr/bin/ffmpeg` 包含 `libx264`，改用它后全部导出成功。发布说明中建议用户确认 `ffmpeg -encoders | grep libx264`。
   - 附带发现：示例程序在 mp4 导出失败时仍以退出码 0 结束（仅打印 `[FAILED]`），建议示例或库层向上传递失败状态。

2. **`fonts-noto-cjk` 的 Noto Sans CJK 无法被内置解析器读取（仓库兼容性缺陷）**
   - Ubuntu 24.04 的 `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc` 是 OpenType/CFF 轮廓（首个字体为 `OTTO`），而 `src/truetype.cpp` 只支持 TrueType `glyf` 轮廓，遇到 CFF 直接返回失败且无任何警告；即使显式设置 `MATHANIM_CJK_FONT` 指向该 TTC，中文仍被静默丢弃。
   - 已安装 `fonts-wqy-zenhei`（TrueType `glyf` TTC）验证：`Font::find_cjk_font()` 能自动找到 `/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc`，无需环境变量，四个示例中文均正常显示。
   - 建议：要么为解析器增加 CFF 支持，要么在文档/依赖中明确使用 TrueType 中文字体（如 `fonts-wqy-zenhei`），并在加载失败时输出提示。

3. **其它说明**
   - 构建期安装前缀与 `--prefix` 不同时，字体查找仍能工作（下游测试与示例均已验证）；发布包固定安装到 `/usr`，与 CMake 包配置一致。
