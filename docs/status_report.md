# mathanim 实现现状与后续计划

> 基准日期：2026-12-26 · 当前 commit：`4503d48`（已推送 `origin/main`）
> 对照对象：Manim Community Edition（manimce）
> 定位：零第三方依赖的 C++ 数学动画库（对标 Python Manim），产物为可被 `find_package` 引用的 C++ 库 + Windows MSI / Linux TGZ·DEB + Python/Jupyter 绑定。

---

## 一、总体结论

**代码与测试已就绪**：12 项待办中 10 项完成、2 项部分完成（P3-2 已抽 `ICanvas` 抽象接口、`Canvas` 为默认软件实现，但 `MATHANIM_RENDER_BACKEND` 与 GL/Skia 后端未做；P2-2 的 OpenType GSUB/GPOS/MATH 表未做）。`ctest` 6/6 全过，`test_new_features` 404 条断言 0 失败，Windows MSI 已重新打包，代码已推送 GitHub。

**剩余关键工作不在代码，而在发布与实机验证**：把新 MSI 上传到 GitHub Release `v0.1.0`；由云端 Linux 重新构建并发布含本轮新增内容的 TGZ / DEB；在有 SDL2 / macOS 的环境验证两个可选分支。

---

## 二、已完成能力全景

### 2.1 工程与基础设施

| 能力 | 说明 |
| --- | --- |
| CMake 工程 | 静态库 `mathanim_static` + 动态库 `mathanim_shared`、导出宏、`install` 规则、`mathanimConfig.cmake` |
| 零第三方依赖 | 约 17200 行 C++，PNG 编解码、DEFLATE inflate/deflate、GIF LZW、WAV、软件光栅化、TrueType、SVG 解析全部自研 |
| 字体资源 | 自带 KaTeX 字体（MIT），运行时按 `MATHANIM_FONT_DIR` → exe 旁 `fonts/` → 安装前缀顺序查找 |
| 跨平台 | Windows（MinGW/WiX）、Linux（TGZ/DEB）、macOS 路径/字体/CI/Homebrew 配置 |
| 打包 | CPack WIX MSI / TGZ / DEB；`dist/SHA256SUMS` |
| 测试 | 6 套 ctest + `ttf_crosscheck`（fontTools 交叉校验）+ 新功能 404 条断言 |

### 2.2 对象模型与几何

`Mobject` / `PathMobject` / `Group` / `VMobject`；`Circle` / `Square` / `Rectangle` / `Line` / `Arrow` / `Dot` / `Arc` / `Polygon` / `RegularPolygon` / `Triangle` / `Star` / `DashedLine` / `Brace` / `SurroundingRectangle`；`apply_matrix` / `map_points` / `world_bounds` / `add_updater`。

**三次 Bézier（本轮）**：`CubicBezier{evaluate, derivative, split, subsegment, flatten_into}`（自适应细分）、`VMobject` 同段数逐控制点插值形变、`make_bezier_circle/ellipse/arc`。

### 2.3 文字与 LaTeX

- 自研 TrueType 轮廓解析器（二次 Bézier 自适应细分）与 `Text` / `MathText` TeX 盒模型：上下标、分数、根号（含 `\sqrt[n]`）、`\left\right` 自适应定界符、矩阵、`cases`、`aligned`、`\binom`、重音、`\sum`/`\lim` limits、`\text`。
- 字体族：`\mathbb`（AMS 双线）/`\mathcal`/`\mathbf`/`\mathtt`；CJK 回退字体；`group_keys()` + `TransformMatchingTex`。
- 本轮扩展：`\overbrace`/`\underbrace`（矢量折线花括号 + 上下标签）、`\substack`、`\xrightarrow`/`\xleftarrow`（箭头 + 上下标签）。
- 多行公式自动编号：对 `aligned`/`align`/`gather`/`gathered`/`split`/`eqnarray`/`equation`/`multline` 生成右对齐 `(n)`；支持 `\tag{}` / `\tag*{}` 自定义与 `\nonumber` / `\notag` 抑制。
- 文字 shaping（本轮）：`is_rtl_codepoint`、`bidi_reorder_codepoints`（基础双向重排）、`arabic_presentation_form`（阿拉伯呈现形 U+FE70..FEFF）；`Text::rebuild()` 自动做阿拉伯连接形、拉丁连字（ff/fi/fl/ffi/ffl）、RTL 视觉序重排。

### 2.4 数学对象与绘图

`NumberLine` / `Axes` / `Graph`（函数、参数曲线）/ `ImplicitCurve`（等值线）/ `VectorField` / `PolarPlane` / `ComplexPlane` / `BarChart` / `StreamLines`（**本轮**：RK4 双向积分、归一化速度、弧长重采样 ≤160 点、按模长着色）。

### 2.5 动画引擎

`Create` / `Write`（按字形区间逐字显示）/ `ShowPartial` / `ShowPassingFlash` / `FadeIn` / `FadeOut` / `Indicate` / `Wiggle` / `GrowFromCenter` / `MoveAlongPath` / `Transform` / `ReplacementTransform` / `TransformMatchingTex` / `Shift` / `Rotate` / `ScaleTo` / `Uncreate`(`Unwrite`) / `ShowIncreasingSubsets` / `ApplyFunction` / `ApplyMethod` / `Flash` / `CircleIndicate` / `ChangeNumericValue` / `CountInFrom` / `UpdateFromAlphaFunc` / `AlwaysRedraw` / `Restore` / `FocusOn`；组合 `Succession` / `AnimationGroup` / `LaggedStart` / `SpeedModifier` / `ThereAndBack` / `LaggedStartMap`；9 种缓动。

### 2.6 场景、相机与 3D

- 声明式 `Timeline` 确定性渲染；`Camera` / `CameraTo`；`MovingCameraScene` / `ZoomedScene`（2.5 倍放大取景框、边框、越界裁剪、确定性还原）；`Scene::add_viewport` 分屏/多相机视口（**本轮**）。
- `Vec3` / `Mat4` / `View3D` / `Axes3D` / `SpaceCurve` / `Surface3D`（画家算法 + 背面剔除 + Lambert 光照 + 4 种填充模式）/ `Polyhedron3D`（正多面体、球面）/ `Arrow3D` / `Label3D`（跟随/自动重投影）/ `Orbit`；场景级 3D 相机 `set_camera_orientation`、`ThreeDScene::move_camera`；`Primitive3D` 全局深度排序；`Scene::set_fog` 深度雾化。

### 2.7 图像、SVG、音频与导出（本轮补齐）

| 模块 | 实现 |
| --- | --- |
| PNG 解码 | `decode_png` / `read_png_file`：自研 inflate（stored/fixed/dynamic Huffman）+ 5 种 PNG filter，支持 RGB/RGBA/灰度/调色板、8/16 位、非隔行 |
| `ImageMobject` | `load_image` / `make_image`，逐像素逆变换 + 双线性采样 + 正确的 alpha 合成 |
| `SVGMobject` | `load_svg` / `make_svg`：极简 XML 扫描 + path 全命令 `M/L/H/V/C/S/Q/T/A/Z` + circle/ellipse/rect/line/polyline/polygon/g + transform/fill/stroke/style；按内容包围盒缩放居中翻转 y |
| `StreamLines` | 见 2.4 |
| 音频 | `AudioClip`、`write_wav`/`read_wav`、`synthesize_wave`（正弦/方波/三角 + 5ms 包络）、`mix_audio`；`Scene::add_sound`/`add_sine_wave`/`render_audio`/`audio_duration`；MP4(AAC)/WebM(Opus) 二次混流 |
| 导出 | PNG / APNG / **GIF89a + LZW** / WebM / MP4；`set_background(Color{0,0,0,0})` 透明 RGBA PNG/APNG；`render_frames(dir, resume)` / `set_resume_frames` 断点续渲 |
| 实时预览 | `src/preview.cpp`（SDL2 窗口：空格暂停、左右逐帧、Esc 退出、鼠标/按键回调）、`InteractiveScene`、`MATHANIM_ENABLE_SDL2`（默认 OFF） |

### 2.8 生态与平台（本轮补齐）

- **C ABI**：`include/mathanim/capi.h` + `src/capi.cpp`，`ma_scene_*` / `ma_play_*` / `ma_scene_render` / `ma_add_font_dir` / `ma_last_error`。
- **Python / Jupyter**：`python/mathanim/__init__.py`（ctypes 封装 + Windows DLL 搜索路径修复）、`python/mathanim/magic.py`（`%%manim`，支持 `-ql/-qm/-qh/-qk/-s/-o/--format`，无 ffmpeg 退化最后一帧 PNG）、`pyproject.toml`、`python/README.md`。
- **macOS**：`paths.hpp` `_NSGetExecutablePath`、字体搜索目录与 CJK 候选、CPack `APPLE` dmg/productbuild 配置、`.github/workflows/ci.yml`（ubuntu/macos/windows 矩阵）、`packaging/homebrew/mathanim.rb`、`packaging/macos/README.md`。

---

## 三、TODO 12 项逐项状态

| 编号 | 事项 | 状态 | 落点 / 验证 |
| --- | --- | --- | --- |
| P0-1 | SDL2 实时预览 / InteractiveScene | ✅ 已实现 | `src/preview.cpp`、CMake 选项；无 SDL2 分支已验证，SDL2 分支待实机验证 |
| ~~P0-2~~ | 场景级 3D 相机 | ✅ | 前两轮完成 |
| ~~P0-3~~ | 3D 深度排序/雾化/线宽 | ✅ | 前两轮完成 |
| ~~P0-4~~ | 3D 标签自动重投影 | ✅ | 前两轮完成 |
| ~~P1-1~~ | `Write` / `ShowPartial` / `ShowPassingFlash` | ✅ | 前两轮完成 |
| P1-2 | 三次 Bézier / VMobject | ✅ | `bezier.hpp/.cpp`；分割/子段/展平/圆面积/形变断言 |
| P1-3 | PNG 解码 + ImageMobject + SVG | ✅ | `png.cpp`/`image.cpp`/`svg.cpp`；解码往返、透明像素、SVG 路径断言 |
| P1-4 | 分屏 / MultiCamera | ✅ | `Scene::add_viewport`；隔离/独立相机/越界断言 |
| P1-5 | 音频 / 配音 | ✅ | `audio.hpp/.cpp`；波形、混音、ffmpeg 流检查 |
| ~~P1-6~~ | MovingCameraScene / ZoomedScene | ✅ | 前两轮完成 |
| ~~P1-7~~ | 数值与状态动画 | ✅ | 前两轮完成 |
| P2-1 | 多行公式自动编号 | ✅ | `text.cpp`；编号宽度与实际渲染截图 |
| P2-2 | 更完整 LaTeX 与 shaping | ◐ 部分 | 宏 + RTL/阿拉伯/连字已完成；**GSUB/GPOS/MATH 表未做** |
| P2-3 | StreamLines | ✅ | `axes.cpp`；旋转场同心圆误差、静态场/零场安全 |
| P3-1 | macOS 验证与打包 | ✅ 代码/CI | 待 macOS 机器或 CI runner 实机验证 |
| P3-2 | OpenGL / Skia 后端 | ◐ 部分 | 已抽 `ICanvas` 抽象接口（`icanvas.hpp`），`Canvas` 为默认软件实现、`Renderer` 依赖接口；`MATHANIM_RENDER_BACKEND` 与 GL/Skia 实现未做 |
| P3-3 | Python / Jupyter | ✅ | C ABI + ctypes + magic，本机 Python 3.13 验证 |
| P3-4 | GIF / WebM / 透明 / 断点续渲 | ✅ | 自研 GIF + 透明 RGBA + resume；修复 LZW 码宽 off-by-one |

---

## 四、验证结果与交付物

### 4.1 验证

```text
ctest --test-dir build --output-on-failure
  100% tests passed, 0 tests failed out of 6
  mathanim_math / mathanim_animation / mathanim_text /
  mathanim_objects / mathanim_extensions / mathanim_new_features

test_new_features : 443 checks, 0 failure(s)
Python 3.13: import mathanim 成功，渲染 APNG / GIF / PNG / magic 流程通过
ffmpeg 检查: MP4 = h264 + aac, WebM = vp9 + opus
GIF: ffmpeg 解码无 LZW 错误，画面正常
```

### 4.2 交付物

| 文件 | 说明 |
| --- | --- |
| `dist/mathanim-0.1.0-win64.msi` | 约 1.5 MB，本轮重新打包，含新增头文件与动态库 |
| `dist/SHA256SUMS` | 已更新 3 个 Linux/Windows 包的 SHA256 |
| `docs/linux_cloud_prompt.md` | 云端 Linux 构建/测试/打包/发布提示词 |
| `examples/new_features.cpp` | 新增能力综合示例（Bézier、流线、分屏、音频、APNG/GIF） |
| `README.md` / `TODO.md` | 完整功能说明、API 示例、状态与残留清单 |

> 更新（2026-12-31）：GitHub Release `v0.1.0` 已更新为新包（MSI 1,572,864 B / Linux TGZ 1,450,416 B / DEB 1,452,144 B，含 `SHA256SUMS.linux`）；本地 `dist/` 已同步为与 Release 一致的新包，`dist/SHA256SUMS` 已更新；清理后重新构建并通过 `ctest` 6/6。

---

## 五、未完成与残留

1. **P3-2 OpenGL / Skia 可选渲染后端**：第一步已做——抽出 `ICanvas` 纯虚接口（`include/mathanim/icanvas.hpp`：`width/height/clear/fill_contours/stroke_path/draw_mobject/pixels`），`Canvas : public ICanvas` 作默认软件实现，`Renderer::render` 改为接收 `ICanvas&`，6/6 回归通过。**仍待做**：新增 `MATHANIM_RENDER_BACKEND=software|skia|gl` 选项与真实 GL/Skia 后端实现（独立 TU 中编译），并做视觉一致性对比。
2. **P2-2 GSUB / GPOS / OpenType MATH 表**：未实现。自带 KaTeX 字体子集不含这些表；当前 shaping 由内置规则 + Unicode 呈现形完成。若要完整连字/字距/数学断连，需换完整数学字体（Latin Modern Math / STIX Two Math）并加表解析。
3. **P0-1 / P3-1 实机验证**：SDL2 窗口交互、macOS 构建与 dmg 产物需在有对应环境的机器或 GitHub Actions 上验证。

---

## 六、待办清单（按优先级）

### 高优先级（发布相关）

- [x] **上传新 MSI 到 GitHub Release `v0.1.0`**：已完成（Release 资产 `mathanim-0.1.0-win64.msi` = 1,572,864 B，SHA256 `fc65bf84…`，与本地新包一致）。
- [x] **云端 Linux 构建 + 打包 + 发布**：已完成（Release 上 `mathanim-0.1.0-linux-x86_64.tar.gz` 1,450,416 B、`mathanim_0.1.0_amd64.deb` 1,452,144 B、`SHA256SUMS.linux`，本地 `dist/` 已按校验和同步替换旧包）。
- [x] **本地清理后重建回归**：`build/` 删除后重新 `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` + `cmake --build build -j 4`（96/96 目标）+ `ctest` **6/6 通过**（2026-12-31）。
- [ ] **实机验证 SDL2 与 macOS**（按用户要求暂缓）：装 SDL2 后跑 `-DMATHANIM_ENABLE_SDL2=ON` 验证窗口/按键；在 macOS runner 上验证构建、字体查找、dmg 与 Homebrew formula。

### 中低优先级（功能增强）

- [ ] P3-2：~~抽 `ICanvas` 接口~~ ✅；剩余实现 `MATHANIM_RENDER_BACKEND` 选项与 OpenGL / Skia 后端。
- [ ] P2-2 剩余：TrueType `GSUB`/`GPOS`/`MATH` 表解析与完整数学字体验证。
- [x] Python 绑定补齐本轮新增 API：视口、音频、SVG/PNG 导入、流线（2026-12-31：新增 `image/svg/stream_lines/add_viewport/clear_viewports`，C ABI 同步扩展；同日补齐 **3D 接口**：`set_view3d/axes3d/space_curve/surface3d/polyhedron3d/sphere/arrow3d/label3d/orbit`，C 回调 `curve3d_fn/surface3d_fn` 带 keepalive 防 GC，`test_new_features` 增至 443 checks，ctest 6/6）。
- [ ] 3D 进阶：任意三角网格、精确深度缓冲（透明面/复杂相交）、锁定 3D 轴组合镜头。
- [ ] Web 播放器导出、MSI 代码签名。

---

## 七、常用命令速查

```bash
# Windows（MinGW + Ninja + CMake）
export PATH="/e/tools/cmake/data/bin:$PATH"
cmake -S . -B build -G Ninja
cmake --build build -j 4
ctest --test-dir build --output-on-failure

# 重新打包 MSI
export PATH="/e/tools/cmake/data/bin:/e/tools/wix:$PATH" WIX="E:/tools/wix" WIX_EXTENSIONS="E:/tools/wix-ext"
cpack -G WIX --config build/CPackConfig.cmake -B dist

# Linux 打包（云端）
cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist

# 运行新示例
./build/new_features output out.apng                 # 输出 APNG + GIF
./build/new_features output out.apng 1.5 frame.png   # 只渲染 t=1.5s 单帧 PNG

# Python
PYTHONPATH=python python -c "import mathanim; print(mathanim.__version__)"
```
