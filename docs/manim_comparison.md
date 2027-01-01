# mathanim 对照 Python Manim：实现清单与优化点

> 基准：2026-12-31（commit `a75b07d` 之后），对照对象为 Manim Community Edition（manimce）。
> 相关文件：`docs/status_report.md`（现状与待办）、`TODO.md`（逐项验收）、`README.md`（用法）。

---

## 一、总体差异

| 维度 | Python Manim (manimce) | mathanim（本库） |
| --- | --- | --- |
| 语言 | Python | C++17 |
| 运行时依赖 | numpy、cairo/pango、ffmpeg、LaTeX 发行版、pycairo 等 | **零第三方运行时依赖**（PNG/APNG/GIF/PNG 解码/DEFLATE/TrueType/SVG/WAV/软件光栅化全部自研；仅 MP4/WebM 外部调 ffmpeg） |
| 数学公式 | 外部 `latex` + dvisvgm/MathJax | 内置 LaTeX 子集解析 + TeX 盒模型 + 自研 TrueType（KaTeX 字体） |
| 渲染 | Cairo / OpenGL 后端 | 软件光栅化（`ICanvas` 可插拔接口，默认 `Canvas` 实现） |
| 产物 | 库 + 命令行 `manim` + 插件 | 静态库 + 动态库 + `find_package(mathanim)` + Windows MSI / Linux TGZ+DEB + C ABI + Python/Jupyter 绑定 |
| 确定性 | 一般 | 每帧 `restore()` 快照 + 时间轴纯函数求值，乱序渲染结果一致（`ZoomedScene`/分屏/3D 相机均覆盖） |

---

## 二、功能对照

### 2.1 对象与几何

| Manim | mathanim | 状态 |
| --- | --- | --- |
| `Mobject` / `VMobject` | `Mobject` / `PathMobject` / `VMobject`（三次 Bézier、同段数逐控制点形变） | ✅ |
| Circle / Square / Rectangle / Line / Arrow / Dot / Arc / Polygon / RegularPolygon / Triangle / DashedLine / Star | 同名类 + `make_*` 工厂；额外 `Square` / `SurroundingRectangle` / `Brace` | ✅ |
| `set_fill` / `set_stroke` / `set_color` / `set_opacity` / `shift` / `move_to` / `rotate` / `scale` / `apply_matrix` / `stretch` / `flip` | 对应方法齐全（含 `apply_matrix`、`map_points`、`world_bounds`、`set_stroke_width` 等） | ✅ |
| `always_redraw` / updater | `add_updater` / `AlwaysRedraw` / `UpdateFromAlphaFunc` | ✅ |
| `ImageMobject`（PNG） | `ImageMobject`（自研 PNG 解码：RGB/RGBA/灰度/调色板、8/16 位、5 种 filter；双线性采样 + alpha 合成） | ✅ |
| `SVGMobject` | `SVGMobject`（XML 扫描 + path `M/L/H/V/C/S/Q/T/A/Z` + 基本图元 + transform/fill/stroke/style） | ✅ |

### 2.2 文字与 LaTeX

| Manim | mathanim | 状态 |
| --- | --- | --- |
| `Text`（Pango 排版） | 自研 TrueType（含 TTC）+ `Text`：字体缓存、斜体 overhang 修正、CJK 回退、RTL/阿拉伯连接形/拉丁连字 | ✅（GSUB/GPOS 表未解析） |
| `MathTex`（外部 LaTeX） | 内置 LaTeX 解析 + TeX 盒模型：上下标、分数、根号（含 `\sqrt[n]`）、`\left\right`、矩阵、`cases`、`aligned`、`\binom`、重音、limits、`\mathbb`/`\mathcal`/`\mathbf`/`\mathtt`、`\text` | ✅（子集） |
| 多行环境 | `aligned/align/gather/gathered/split/eqnarray/equation/multline`，自动编号 `(n)`，`\tag`/`\tag*`/`\nonumber`/`\notag` | ✅ |
| 装饰 | `\overbrace`/`\underbrace`、`\substack`、`\xrightarrow`/`\xleftarrow` | ✅ |
| `MathTex` 变换 | `TransformMatchingTex`（按符号键 LCS 匹配） | ✅ |
| 逐字写出 | `Write`（按字形区间，非整体淡入） | ✅ |

### 2.3 动画与时间轴

| Manim | mathanim | 状态 |
| --- | --- | --- |
| Create / Write / Uncreate / FadeIn / FadeOut / GrowFromCenter / Indicate / Wiggle / MoveAlongPath / Transform / ReplacementTransform / TransformMatchingTex / Shift / Rotate / ScaleTo / Flash / CircleIndicate / ShowIncreasingSubsets | 同名动画齐全；另有 `ShowPartial` / `ShowPassingFlash`（弧长区间裁剪 + 滑动淡出） | ✅ |
| `CountInFrom` / `UpdateFromAlphaFunc` / `Restore` / `FocusOn` / `AlwaysRedraw` | 同名类（`CountInFrom` 支持 NumericTracker/DecimalNumber） | ✅ |
| `Succession` / `AnimationGroup` / `LaggedStart` / `LaggedStartMap` / `SpeedModifier` / `ThereAndBack` | `Succession` / `AnimationGroup` / `LaggedStart` / `SpeedModifier` / `ThereAndBack`（`play(a, b)` 并行）+ `Angle` / `RightAngle` / `BraceText`（2027-01-01 补齐） | ✅ |
| 缓动 | 9 种（smooth/linear/ease_in/out/in_out、there_and_back 等，`easing.hpp`） | ✅ |

### 2.4 数学对象与绘图

| Manim | mathanim | 状态 |
| --- | --- | --- |
| NumberLine / Axes / NumberPlane | `NumberLine` / `Axes` / `NumberPlane` | ✅ |
| FunctionGraph / ParametricFunction | `Graph`（函数、参数曲线） | ✅ |
| ImplicitFunction | `ImplicitCurve`（等值线） | ✅ |
| VectorField / StreamLines | `VectorField` / `StreamLines`（RK4 双向积分、归一化速度、弧长重采样 ≤160 点、按场强着色） | ✅ |
| PolarPlane / ComplexPlane / BarChart | 同名类 + `make_bar_chart` | ✅ |
| ValueTracker / DecimalNumber / Integer | 同名类（`watch()` 绑定） | ✅ |
| Table / MathTable / Code | `Table` / `MathTable` / `Code`（Typewriter 等高亮样式） | ✅ |
| Brace / SurroundingRectangle | `Brace` / `SurroundingRectangle` | ✅ |

### 2.5 相机、场景与 3D

| Manim | mathanim | 状态 |
| --- | --- | --- |
| `Scene` + `play/wait/add` | 声明式 `Scene`（`play` 先 `settle` 再录起始快照；`play(a,b)` 并行） | ✅ |
| `Camera` / `MovingCameraScene` / `ZoomedScene` | `Camera` / `CameraTo` / `MovingCameraScene` / `ZoomedScene`（2.5× 放大取景框 + 边框 + 裁剪 + 确定性还原） | ✅ |
| 分屏 / MultiCamera | `Scene::add_viewport`（独立相机 + 对象快照 + 背景/边框） | ✅ |
| `ThreeDScene` / `set_camera_orientation` / `move_camera` | `ThreeDScene` / `Scene::set_camera_orientation` / `move_camera` | ✅ |
| `ThreeDAxes` / `SpaceCurve` / `Surface` / `Polyhedron` / `Arrow3D` / `Text3D` | `Axes3D` / `SpaceCurve` / `Surface3D`（画家算法 + 背面剔除 + Lambert 光照 + 4 种填充）/ `Polyhedron3D` / `Arrow3D` / `Label3D`（自动跟随锚点重投影） | ✅ |
| 深度排序 / 雾化 | `Primitive3D` 全局深度排序；`Scene::set_fog(near, far, strength)` 线性雾化 + 线宽随深度 | ✅ |
| `Orbit` | `Orbit`（绑定场景级 3D 相机） | ✅ |
| OpenGL / Skia 渲染器 | `ICanvas` 接口已抽出，默认软件光栅化；真实 GL/Skia 后端未实现 | ◐ |

### 2.6 导出、音频与交互

| Manim | mathanim | 状态 |
| --- | --- | --- |
| MP4（ffmpeg）/ 关键帧 PNG / GIF | MP4 / WebM（VP9+Opus）/ PNG / APNG / GIF89a（自研 LZW）/ 帧序列断点续渲（`render_frames(dir, resume)`） | ✅ |
| 透明通道 | `set_background(Color{0,0,0,0})` 导出 RGBA PNG/APNG | ✅ |
| 音频 / 音效 | `Scene::add_sound` / `add_sine_wave` / `render_audio`（自研 WAV 读写、正弦/方波/三角 + 5ms 包络、混音；MP4 混 AAC、WebM 混 Opus） | ✅ |
| 实时预览 | `Scene::render_preview()`（可选 SDL2，`MATHANIM_ENABLE_SDL2=ON`；空格暂停、左右逐帧、Esc 退出、键鼠回调）；无 SDL2 优雅降级 | ✅（SDL2 分支待实机验证） |
| 质量预设 `-ql/-qm/-qh/-qk`、`-p/-s` | `parse_cli`（`-ql/-qm/-qh/-qk/-p/-s/-o`） | ✅ |

### 2.7 生态与工程

| Manim | mathanim | 状态 |
| --- | --- | --- |
| `pip install manim` + `manim` 命令 | CMake 工程：静态/动态库 + `find_package(mathanim)` + CPack WIX MSI / TGZ / DEB | ✅ |
| Python API / Jupyter | C ABI（`capi.h`）+ ctypes Python 包（`from mathanim import Scene, ...`）+ `%%manim` Jupyter magic | ✅ |
| 插件生态 | 无（设计为纯 C++ 库，可被任意语言通过 C ABI 调用） | — |
| 测试 | 6 套 ctest（含 `test_new_features` 404 checks）+ fontTools 交叉校验 `ttf_crosscheck` 673 项 | ✅ |
| CI / 平台 | `.github/workflows/ci.yml`（Ubuntu/macOS/Windows）；macOS 路径/字体/Homebrew/dmg 配置；Linux 已实机验证 | ✅（macOS 实机验证暂缓） |

---

## 三、相比 Python Manim 做的优化与取舍

### 3.1 性能与确定性

1. **零第三方依赖的软件光栅化**：自研抗锯齿多边形填充（even-odd + 孔洞）、描边、透明合成；避免 Cairo/OpenGL 的部署负担。
2. **每帧快照 + 增量 `settle()`**：`play()` 前 `settle()` 只推进已结束的动画（`settled_count_` 增量），不是每帧重算全部历史；乱序渲染 / 中间起渲结果一致。
3. **局部绘制裁剪**：`Write` / `ShowPartial` / `ShowPassingFlash` 在画布层按弧长区间裁剪折线，文字按 `fill_groups()` 取字形区间，只画当前进度需要的部分，而不是整对象淡入。
4. **按包围盒清屏 / 合成**：`Canvas` 只对覆盖率包围盒做 clear/composite，减少全屏遍历。
5. **Bézier 表示**：`VMobject` 用三次 Bézier 控制点（圆仅 4 段），点数更少、缩放更平滑；`Transform` 同段数直接逐控制点插值，否则才退回等弧长重采样 + Needleman-Wunsch 对齐。
6. **流线重采样**：`StreamLines` RK4 双向积分后按弧长重采样到 ≤160 点，既保留形状又让 `Create` 生长速度均匀、渲染开销可控。
7. **3D 全局排序**：所有 3D 对象拆成 `Primitive3D` 统一按深度降序排序（画家算法），解决不同 3D 对象间的互相遮挡；`Surface3D` 背面剔除 + Lambert 光照 + 接缝外扩防裂纹。
8. **字形与字体缓存**：`FontSet::load_default()` 缓存字体；`fill_groups()` 预计算字形组，`Write` 每帧只切区间。
9. **单帧字符串 / 数学公式盒模型一次性排版**：排版结果存为 `ContourGroup`，动画只改变换矩阵与可见范围。

### 3.2 工程与易用性

1. **构建输出**：CMake 配置末尾打印结构化摘要（构建类型、编译器、生成器、安装前缀、源码/头文件/字体数量、示例/测试开关、SDL2 状态、后续命令）；运行期渲染进度条带百分比、帧数、已用时间、**ETA 与 fps**，编码阶段（ffmpeg / APNG / GIF）有独立进度；`MATHANIM_QUIET=1` 静默。
2. **C ABI 先行**：Python 绑定不依赖 pybind11（零编译期第三方依赖），ctypes 直接调用动态库；Windows 下自动把 MinGW 运行时目录加入 DLL 搜索路径。
3. **UTF-8 全链路**：内部路径统一 `std::filesystem::u8path` / `to_path`；Windows 外部进程用 `CreateProcessW`，避免 `std::system` 编码与转义问题。
4. **打包**：CPack WIX（MSI，升级 GUID 固定、x64、perMachine）、TGZ、DEB（`CPACK_DEBIAN_*`）；`find_package` 导出的 `mathanimConfig.cmake` 不固化安装前缀（字体目录由启动注册器 + 编译期定义双保险）。
5. **错误处理**：C ABI 用 `ma_last_error()` 返回最近一次失败原因；渲染/加载失败返回 false 而不是崩溃（坏 PNG、缺失字体、非法 SVG 均有测试覆盖）。
6. **可测试性**：`test_new_features` 按模块组织断言（Bézier/PNG/Image/SVG/StreamLines/音频/视口/导出/LaTeX/shaping/C ABI），并保留 `ttf_crosscheck` 与 fontTools 的 673 项交叉校验。

### 3.3 与 Manim 的有意差异

- **不使用外部 LaTeX**：公式排版完全内置（支持常用子集），优点是零安装、速度快、跨平台一致；代价是 LaTeX 覆盖范围有限，不是完整 TeX。
- **没有插件系统**：核心是 C++ 库与 C ABI，语言绑定通过外部封装（当前提供 Python/Jupyter）。
- **图像只内建 PNG 解码**：JPG 等其他格式需转 PNG 或自行提供像素（保持零依赖）。
- **渲染后端**：目前只有软件光栅化；`ICanvas` 接口已就绪，OpenGL/Skia 后端留作可选扩展。

---

## 四、尚未覆盖 / 后续待办

| 项 | 说明 |
| --- | --- |
| P3-2 剩余 | `MATHANIM_RENDER_BACKEND=software\|skia\|gl` 选项与真实 OpenGL/Skia 后端（需可选 SDK；`ICanvas` 接口已完成） |
| P2-2 剩余 | TrueType `GSUB`/`GPOS`/OpenType `MATH` 表解析（自带 KaTeX 子集不含这些表，需要完整数学字体） |
| Python 3D 接口 | 当前 Python 绑定覆盖 2D 对象/动画/音频/图像/SVG/流线/分屏视口；3D 对象未暴露 |
| 实机验证 | SDL2 窗口预览、macOS 构建与 dmg 按用户要求暂缓 |
| 其他可选 | ~~任意三角网格、精确深度缓冲~~ ✅ 2027-01-01（`Polyhedron3D::set_auto_orient(false)` 非凸网格 + `Scene::set_depth_buffer` 逐像素 z-buffer）；Web 播放器、MSI 代码签名仍待做 |

---

## 五、验证数据速查

```text
ctest --test-dir build --output-on-failure
  100% tests passed, 0 tests failed out of 6
  mathanim_math / mathanim_animation / mathanim_text / mathanim_objects /
  mathanim_extensions / mathanim_new_features
test_new_features : 404 checks, 0 failures
ttf_crosscheck    : 673 项 fontTools 交叉校验，0 不符
Release v0.1.0    : mathanim-0.1.0-win64.msi (1,572,864 B, SHA256 fc65bf84…)
                    mathanim-0.1.0-linux-x86_64.tar.gz (1,450,416 B, SHA256 d9952e3f…)
                    mathanim_0.1.0_amd64.deb (1,452,144 B, SHA256 0c949eb8…)
```
