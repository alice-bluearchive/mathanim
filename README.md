# mathanim

> 用 C++17 写数学动画：几行代码生成「圆变方、公式逐字写出、函数曲线生长、曲面旋转」这类视频。
> 对标 Python **Manim Community Edition**，但**零第三方运行时依赖**（PNG / APNG / GIF / WAV / TrueType / SVG / 软件光栅化全部自研），产物是可被 `find_package(mathanim)` 引用的静态库 + 动态库。

**文档导航**：
[函数级对照表](docs/manim_function_map.md)（按 Python Manim 函数名查我们实现了什么）·
[对照与优化点](docs/manim_comparison.md) ·
[现状报告](docs/status_report.md) ·
[待办清单](TODO.md) ·
[Python 绑定](python/README.md) ·
[Linux 云端提示词](docs/linux_cloud_prompt.md)

---

## 效果预览

**一元二次方程求根公式的推导**（`examples/quadratic_formula.cpp`，960×540）

<a href="docs/quadratic_formula.mp4"><img src="docs/quadratic_formula.png" width="620" alt="求根公式推导"></a>

**LaTeX 语法速查表**（`examples/latex_syntax.cpp`，1400×2100）

<a href="docs/latex_syntax.mp4"><img src="docs/latex_syntax.png" width="400" alt="LaTeX 语法速查表"></a>

---

## 特性

- **对象与几何**：`Mobject` / `PathMobject` / `VMobject`（三次 Bézier）/ `Group`；`Circle`、`Square`、`Rectangle`、`Line`、`Arrow`、`Dot`、`Arc`、`Polygon`、`RegularPolygon`、`Triangle`、`Star`、`DashedLine`、`Brace`、`Angle`、`RightAngle`、`SurroundingRectangle`、`BraceText`；`ImageMobject`（自研 PNG 解码）、`SVGMobject`（自研 SVG 路径解析）。
- **文字与公式**：自研 TrueType（含 TTC、GSUB 连字、GPOS 字距、CJK 回退、阿拉伯连接形 / RTL）；`Text`、`MathText`（内置 LaTeX 子集 + TeX 盒模型，无外部 LaTeX）、`Table`、`MathTable`、`Code`、`DecimalNumber`、`Integer`。支持 `\frac`、`\sqrt[n]`、`\left\right`、矩阵、`cases`、`aligned` 自动编号、`\tag`、`\overbrace`、`\substack`、`\xrightarrow`、`\mathbb` / `\mathcal` / `\mathbf` / `\mathtt` 等。
- **坐标系与绘图**：`NumberLine`、`Axes`、`NumberPlane`、`PolarPlane`、`ComplexPlane`、`Graph`（函数 / 参数曲线）、`ImplicitCurve`、`VectorField`、`StreamLines`、`BarChart`、`ValueTracker`；**`Axes::plot_*` 系列**直接用数学坐标画点、线、向量、圆、多边形、矩形区域、函数曲线与标签。
- **动画**：`Create` / `Write` / `Uncreate` / `FadeIn` / `FadeOut` / `Transform` / `ReplacementTransform` / `TransformMatchingTex` / `TransformMatchingShapes` / `Shift` / `Rotate` / `ScaleTo` / `GrowFromCenter` / `Indicate` / `Wiggle` / `Flash` / `CircleIndicate` / `MoveAlongPath` / `ShowPartial` / `ShowPassingFlash` / `ShowIncreasingSubsets` / `ApplyFunction` / `ApplyMethod`；`Succession` / `AnimationGroup` / `LaggedStart` / `LaggedStartMap` / `SpeedModifier` / `ThereAndBack`；9 种缓动函数。
- **状态与数值动画**：`ValueTracker`、`ChangeNumericValue`、`CountInFrom`、`UpdateFromAlphaFunc`、`AlwaysRedraw`、`Restore`、`FocusOn`，以及每帧 `updater`。
- **场景与相机**：声明式 `Scene`（逐帧快照还原，乱序渲染仍确定）；`Camera` / `CameraTo`、`MovingCameraScene`、`ZoomedScene`（放大取景框）、`ThreeDScene`、`InteractiveScene`；`Scene::add_viewport` 分屏多相机。
- **3D**：`View3D` 球坐标透视、`Axes3D`、`SpaceCurve`、`Surface3D`（画家算法 + 背面剔除 + Lambert 光照 + 4 种填充）、`Polyhedron3D`（含非凸网格）、`Arrow3D`、`Label3D`（自动跟随重投影）、`Orbit`；全局深度排序、深度雾化、**逐像素深度缓冲**（`Scene::set_depth_buffer(true)`）。
- **导出与音频**：MP4 / WebM（ffmpeg 混流）、APNG / GIF（自研编码）、透明 RGBA PNG/APNG、帧序列断点续渲；WAV 读写与波形合成（正弦 / 方波 / 三角），`Scene::add_sound` / `add_sine_wave`。
- **工程与生态**：CMake 静态库 + 动态库 + `find_package`、Windows MSI、Linux TGZ / DEB、C ABI、Python ctypes 绑定 + Jupyter `%%manim` magic、可选 SDL2 实时预览（默认关闭）。

更完整的「Python Manim 函数 → mathanim 实现」逐条对照见 [`docs/manim_function_map.md`](docs/manim_function_map.md)。

---

## 快速开始

### 构建

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

配置结束会打印构建摘要（编译器、库产物、字体、SDL2 状态、后续命令）。产物在 `build/`：

```
libmathanim.a / libmathanim.dll（Linux 为 .so）/ libmathanim.dll.a
fonts/*.ttf（随库 KaTeX 数学字体）
hello.exe、quadratic_formula.exe …（示例程序）
```

依赖：CMake ≥ 3.20、支持 C++17 的编译器（已验证 MinGW-w64 GCC 16.2 / Linux g++）。可选：ffmpeg（仅 MP4/WebM 导出需要）、SDL2（仅实时预览需要）。

### 最小示例

```cpp
#include <mathanim/mathanim.hpp>
using namespace mathanim;

int main() {
    Scene scene(1280, 720, 60);
    scene.set_background(Color{0.06f, 0.07f, 0.09f, 1.0f});

    auto circle = make_circle(1.5f).set_color(RED);
    auto square = make_square(2.4f).set_color(BLUE);
    auto title  = make_math_text("E = mc^2", 0.8f).set_color(WHITE);
    title.move_to(Vec2{0.0f, 2.4f});

    scene.play(Create(circle, 0.8), Write(title, 1.0));       // 并行
    scene.play(Transform(circle, square, 1.2));
    scene.play(Rotate(circle, 1.5708f, 0.8))
         .wait(0.3)
         .play(FadeOut(circle, 0.6));

    scene.render("output/demo.mp4");    // 也支持 .apng / .gif / .webm / .png
}
```

链接到库：`target_link_libraries(myapp PRIVATE mathanim::mathanim)`（静态）或 `mathanim::mathanim_shared`（动态）。完整示例见 `examples/`。

---

## 查询函数（Manim `get_*` 系列）

`Mobject` 与 `MobjectHandle` 新增了一组取点 / 尺寸查询，可直接链式调用：

| 函数 | 作用 |
| --- | --- |
| `get_center()` | 世界包围盒中心（无几何对象退化为 `position()`） |
| `get_left()` / `get_right()` / `get_top()` / `get_bottom()` | 包围盒四边中点 |
| `get_corner(direction)` | 角点：`direction` 分量 >0 取右/上，<0 取左/下，0 取中线（如 `get_corner(UP + RIGHT)`） |
| `get_start()` / `get_end()` | 主路径起点 / 终点（世界坐标） |
| `point_from_proportion(alpha)` | 主路径上按**累计弧长**比例 `alpha ∈ [0,1]` 取点（等弧长参数化） |
| `get_points()` | 主路径点的世界坐标（同 `world_points()`） |
| `get_width()` / `get_height()` | 世界坐标宽 / 高 |
| `get_bounding_box(lo, hi)` | 世界包围盒（同 `world_bounds`） |
| `set_x(x)` / `set_y(y)` | 只改一个坐标，另一轴保持不动 |

```cpp
auto c = make_circle(2.0f).move_to(Vec2{1.0f, -0.5f});
Vec2 center = c.get_center();              // (1, -0.5)
Vec2 right  = c.get_right();               // 最右点
Vec2 corner = c.get_corner(UP + RIGHT);    // 右上角

auto line = make_line(Vec2{0.0f, 0.0f}, Vec2{3.0f, 4.0f});
Vec2 mid     = line.point_from_proportion(0.5f);   // (1.5, 2.0)
Vec2 start   = line.get_start();                   // (0, 0)
Vec2 finish  = line.get_end();                     // (3, 4)
float len    = line.get_height();                  // 4
```

文字对象同样支持：`get_left()/get_right()` 按字形墨迹包围盒计算；`ValueTracker` 等无几何对象返回当前位置与 0 宽高。

---

## 在平面直角坐标系上表示图形：`Axes::plot_*`

`Axes`（以及 `NumberPlane` / `ComplexPlane`）新增了一组作图辅助函数：**参数全部用数学坐标**，内部按 `Axes::point(x, y)` 换算成世界坐标，返回的对象可以直接 `scene.add(...)` 并参与任意动画。

```cpp
Axes axes(-3, 3, -2, 2, 12, 8);                  // x∈[-3,3], y∈[-2,2]，画成 12×8 世界单位
axes.add_axes_lines(WHITE, 0.02f).add_ticks(1.0, GREY, 0.06f).add_grid(1.0, DARK_GREY, 0.008f);
axes.move_to(Vec2{0.0f, 0.0f});
scene.add(std::make_shared<Axes>(axes));

// 点、线段、直线、向量
scene.add(axes.plot_point(1.5, -1.0, YELLOW));                      // (1.5, -1) 处圆点
scene.add(axes.plot_segment(-2, 0, 2, 2, WHITE, 0.04f));            // 线段
scene.add(axes.plot_line(0, 0, 1, 1, GREEN, 0.035f));               // 直线 y = x（自动裁剪到坐标范围）
scene.add(axes.plot_vector(2, 1, ORANGE, 0.05f));                   // 从原点指向 (2,1) 的箭头

// 图形与区域
scene.add(axes.plot_circle(0, 0, 1.0, BLUE, 0.04f));                // 圆 x² + y² = 1
scene.add(axes.plot_polygon({{-1,-1}, {1,-1}, {0,1}}, BLUE, 0.04f, true));   // 三角形（填充）
scene.add(axes.plot_rectangle(0, 0, 1, 1, Color{1,0.4f,0.2f,1}, 0.03f, true, 0.25f)); // 阴影区域

// 函数 / 参数曲线 / 隐函数 / 标签
scene.add(axes.plot_function([](double x){ return x * x; }, -3, 3, CYAN, 0.045f));
scene.add(axes.plot_parametric([](double t){ return Vec2{std::cos(t), std::sin(t)}; },
                               0, 2 * PI, YELLOW, 0.04f));           // 参数圆
scene.add(axes.plot_implicit([](double x, double y){ return x*x + y*y - 1; },
                             ORANGE, 0.035f));                       // 隐函数 x² + y² = 1
scene.add(axes.plot_label("A", 1, 2, 0.4f, WHITE));                  // 数学坐标处的文字标签
```

| 函数 | 说明 |
| --- | --- |
| `plot_point(x, y, color, radius)` | 数学坐标处的 `Dot` |
| `plot_points(points, color, radius)` | 一组点（`Group`，子对象为 `Dot`） |
| `plot_segment(x1, y1, x2, y2, color, width)` | 两点间的线段 |
| `plot_line(x1, y1, x2, y2, color, width)` | 过两点的**无限直线**，裁剪到 `[x_min,x_max]×[y_min,y_max]`；退化 / 不相交返回空句柄 |
| `plot_arrow(x1, y1, x2, y2, color, width)` | 箭头（`Arrow`） |
| `plot_vector(x, y, color, width)` | 从原点指向 `(x, y)` 的向量（`plot_arrow(0,0,x,y)` 的简写） |
| `plot_circle(cx, cy, r, color, width, filled, samples)` | 圆心 / 半径（数学单位），按 x、y 各自单位映射，非等比例坐标轴也正确 |
| `plot_polygon(vertices, color, width, filled)` | 顶点为数学坐标的多边形（自动闭合） |
| `plot_rectangle(x0, y0, x1, y1, color, width, filled, fill_opacity)` | 矩形区域，默认半透明填充（`fill_opacity` 乘在 alpha 上） |
| `plot_function(f, x0, x1, color, width, samples)` | 函数图像 `y = f(x)`：自动裁剪到坐标系范围；`NaN`、渐近线跳跃自动断开成多段（第一段可 `Create` 生长，其余段存入 `extra_paths_` 一起描边） |
| `plot_parametric(f, t0, t1, color, width, samples)` | 参数曲线 `(x(t), y(t))`，同样裁剪并断开 |
| `plot_implicit(f, color, width, samples, level)` | 方程 `f(x, y) = level` 的等值线（Marching Squares） |
| `plot_label(text, x, y, font_size, color)` | 放在数学坐标处的 `Text`（基线锚点，水平居中） |

要点：

- `unit_x()` / `unit_y()` 给出 1 个数学单位对应的世界长度，便于自算尺寸 / 半径。
- 返回对象与 `Axes` 相互独立（不是 `axes` 的子对象）：**先 `move_to` 再作图**，或作图后把 `axes` 与各对象分别加入场景；之后再移动 `axes` 不会拖着已画出的图形。
- 所有 `plot_*` 都是 `const` 成员函数，返回 `MobjectHandle`；失败（如空函数、退化直线、范围外直线）返回空句柄，可用 `if (h)` 判断。

---

## 核心 API 速览

| 类别 | 主要接口 |
| --- | --- |
| 几何 | `make_circle/square/rectangle/line/arrow/dot/brace/polygon/regular_polygon/triangle/star/dashed_line/surrounding_rectangle`；`Angle` `RightAngle` `BraceText`；`make_bezier_circle/ellipse/arc` |
| 文字 | `make_text` `make_math_text`（`TextStyle` + `FontFamily`）；`Table` `MathTable` `Code`；`\mathbb/\mathcal/\mathbf/\mathtt` |
| 动画 | `Create` `Write` `ShowPartial` `ShowPassingFlash` `FadeIn` `FadeOut` `Transform` `ReplacementTransform` `TransformMatchingTex` `Shift` `Rotate` `ScaleTo` `GrowFromCenter` `Indicate` `Wiggle` `Flash` `CircleIndicate` `MoveAlongPath` `CountInFrom` `ChangeNumericValue` `UpdateFromAlphaFunc` `AlwaysRedraw` `Restore` `FocusOn` `CameraTo` `Orbit` |
| 编排 | `scene.play(...)`（支持一次传多个动画并行）`scene.play_lagged(lag, ...)` `scene.wait(t)`；`Succession` `AnimationGroup` `LaggedStart` `SpeedModifier` `ThereAndBack` `lagged_start_map` |
| 缓动 | `easing::linear/smooth_step/ease_in_cubic/ease_out_cubic/ease_in_out_cubic/ease_in_out_sine/ease_out_back/ease_out_elastic/ease_out_bounce`（`anim.set_easing(fn)`） |
| 坐标系 | `Axes`（`point/to_screen/to_world/plot_*`）`NumberPlane` `NumberLine` `PolarPlane` `ComplexPlane` `Graph::from_function/from_parametric` `ImplicitCurve::from_function` `VectorField` `StreamLines` `BarChart` `ValueTracker` |
| 查询 | `get_center/left/right/top/bottom/corner/start/end/width/height/points/bounding_box`、`point_from_proportion`、`set_x/set_y` |
| 场景 / 相机 | `Scene` `ThreeDScene` `MovingCameraScene` `ZoomedScene` `InteractiveScene`；`scene.set_camera` `CameraTo` `scene.add_viewport` `scene.set_camera_orientation` `scene.move_camera` `scene.set_fog` `scene.set_depth_buffer` |
| 3D | `View3D` `Axes3D` `SpaceCurve` `Surface3D` `Polyhedron3D` `Arrow3D` `Label3D` `Orbit`；`make_sphere/cube/tetrahedron/octahedron/icosahedron/dodecahedron/arrow3d/label3d` |
| 输出 / 音频 | `scene.render(path)`（`.mp4/.webm/.apng/.gif/.png`）`scene.render_frame(png, t)` `scene.render_frames(dir, resume)` `scene.add_sound` `scene.add_sine_wave` `scene.render_audio` |
| 配置 | `parse_cli(argc, argv)`：`-ql/-qm/-qh/-qk`、`-p`、`-s`、`-o PATH`、`--fps N`、`--resolution WxH` |

逐条对照 Python Manim 函数与差异见 [`docs/manim_function_map.md`](docs/manim_function_map.md)。

---

## Python / Jupyter 绑定

C ABI（`include/mathanim/capi.h`）+ ctypes 封装（`python/mathanim/`），不依赖 pybind11。需先构建出动态库，然后：

```bash
pip install .            # 或 PYTHONPATH=python
```

```python
from mathanim import Scene, Circle, Square, Create, Transform, FadeOut, Write

s = Scene(1280, 720, 30)
a, b = Circle(1.2, color="#e04646"), Square(2.0, color="#4682e0")
s.play(Create(a, 1.0))
s.play(Transform(a, b, 1.2))
s.play(FadeOut(a, 0.8))
s.render("out.mp4")                # 也支持 .apng / .gif / .png
```

也支持 `image` / `svg` / `stream_lines` / `add_viewport` 以及 3D：`set_view3d`、`axes3d`、`space_curve`、`surface3d`、`polyhedron3d`、`sphere`、`arrow3d`、`label3d`、`orbit`、`set_depth_buffer`。Jupyter 中：

```python
%load_ext mathanim.magic
%%manim -qm -o demo.mp4
from mathanim import *
s = Scene(1280, 720, 30)
s.play(Create(Circle(1.5, color="#ffd166"), 1.0))
s.render("demo.mp4")
```

详见 [`python/README.md`](python/README.md)。

---

## 安装、下游使用与打包

```bash
cmake --install build --prefix "$PWD/install"
```

下游工程：

```cmake
find_package(mathanim REQUIRED)
add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE mathanim::mathanim)         # 静态库
# 或 mathanim::mathanim_shared                                  # 动态库
```

```bash
cmake -S tests/downstream -B build/downstream -DCMAKE_PREFIX_PATH="$PWD/install"
cmake --build build/downstream
```

安装时会一并部署 KaTeX 字体（`share/mathanim/fonts`）并在包配置里写入字体目录与 Windows DLL 复制规则，下游无需手工配置。

- **Windows MSI**（WiX 4，需 .NET SDK）：

  ```bash
  cpack -G WIX --config build/CPackConfig.cmake -B dist   # → dist/mathanim-0.1.0-win64.msi
  ```

- **Linux TGZ / DEB**：

  ```bash
  cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist
  ```

- 实时预览（可选）：`cmake -S . -B build -DMATHANIM_ENABLE_SDL2=ON` 后调用 `scene.render_preview()`；未编译 SDL2 时优雅返回 `false` 并提示。

---

## 目录结构

```
include/mathanim/   公开头文件（mathanim.hpp 为统一入口；mobject/axes/scene/space3d/animation …）
src/                库实现（光栅化、TrueType/GSUB/GPOS、LaTeX 排版、PNG/GIF/WAV、SVG、C ABI …）
examples/           18 个可运行示例（见下）
tests/              6 套 ctest + fontTools 交叉校验 + downstream find_package 工程
python/             ctypes Python 包与 Jupyter %%manim magic
third_party/fonts/  KaTeX 数学字体（MIT）
cmake/              mathanimConfig.cmake.in
packaging/          macOS / Homebrew 配置
docs/               预览图、视频与对照文档
tools/              fontTools 交叉校验参考值生成脚本等
```

---

## 示例

| 示例 | 内容 |
| --- | --- |
| `hello` / `circle_to_square` | 最小用例 / `Create` + `Transform` |
| `quadratic_formula` | 求根公式完整推导（中文说明 + 连续形变） |
| `math_text` / `latex_showcase` / `latex_syntax` / `matching_tex` | 文字排版、LaTeX 能力海报、语法速查表、`TransformMatchingTex` |
| `number_line` / `function_graph` / `curves_camera` | 数轴、函数曲线、隐函数 / 参数曲线 + 相机运镜 |
| `space3d` / `surface3d` / `scene3d` | 3D 坐标系与空间曲线、曲面、场景级相机 + 标签 + 雾化 |
| `style_options` | 命令行切换曲面填充 / 文字样式 / 显示主题 |
| `manim_classics` / `extensions` / `motion_and_zoom` / `new_features` | 经典动画、数值 / 表格 / 3D 多面体、局部写出 + 放大取景、Bézier / 流线 / 分屏 / 音频 |

运行方式：

```bash
./build/quadratic_formula.exe output          # 输出 PNG（需要输出视频时设置 MATHANIM_FFMPEG）
MATHANIM_FFMPEG=/path/to/ffmpeg ./build/quadratic_formula.exe output
```

---

## 测试

```bash
ctest --test-dir build --output-on-failure
```

当前 6/6 通过：

| 测试 | 覆盖 |
| --- | --- |
| `test_math` | 向量 / 矩阵 / 透视（矩阵逆参考值由 Python `fractions` 精确生成） |
| `test_animation` | Transform 对齐、确定性、`TransformMatchingTex`、经典动画 |
| `test_text` | 字体解析、TeX 盒模型、宏、编号、`TextStyle`、shaping |
| `test_objects` | 数轴 / 曲线 / 相机 / 3D 曲面 / 主题 |
| `test_extensions` | 组合动画、updater、数值对象、`MovingCameraScene` / `ZoomedScene`、3D 场景化、局部写出与状态动画 |
| `test_new_features` | **718 条断言**：Bézier、PNG/SVG、流线、音频、分屏视口、GIF/APNG、C ABI、GSUB/GPOS、Angle/RightAngle/BraceText、z-buffer、**取点查询与 `Axes::plot_*`** |

另有 `ttf_crosscheck` 用 fontTools 对字体表解析做 673 项交叉校验。

---

## 已知限制

- `MathText` 是内置 LaTeX 子集，不调用外部 `latex`；不支持的宏需用基础语法拼装。
- 渲染后端目前只有软件光栅化（`ICanvas` 接口已抽出，OpenGL / Skia 后端未实现）。
- OpenType `MATH` 表布局未实现（GSUB / GPOS 已支持）；自带 KaTeX 字体子集本身不含这些表。
- SDL2 预览与 macOS 打包需在对应环境实机验证（代码与 CI 配置已就绪）。
- `Surface3D` / `Polyhedron3D` 默认画家算法，相交几何或透明面需要 `scene.set_depth_buffer(true)`。

---

## 文档索引

| 文件 | 内容 |
| --- | --- |
| [`docs/manim_function_map.md`](docs/manim_function_map.md) | 按 Python Manim 函数 / 类名逐条对照（✅ / ◐ / ➕ / ❌） |
| [`docs/manim_comparison.md`](docs/manim_comparison.md) | 总体差异、性能与工程优化、有意取舍 |
| [`docs/status_report.md`](docs/status_report.md) | 实现现状与后续计划 |
| [`TODO.md`](TODO.md) | 逐项待办与验收标准 |
| [`python/README.md`](python/README.md) | Python 绑定与 Jupyter magic |
| [`docs/linux_cloud_prompt.md`](docs/linux_cloud_prompt.md) | 云端 Linux 构建 / 测试 / 打包提示词 |

字体资源（`third_party/fonts/`）采用 MIT 许可的 KaTeX 字体。
