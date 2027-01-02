# 参照 Python Manim 的函数实现清单

> 基准：源码现状（GSUB/GPOS、Angle/RightAngle/BraceText、3D 逐像素深度缓冲、Python 3D 绑定之后；`test_new_features` 455 checks，`ctest` 6/6）。
> 对照对象：Manim Community Edition（manimce，Python `manim` 包）。
> 目标：按 **Python Manim 的类 / 函数名** 逐条查「我们做了哪些、对应叫什么、有什么差异」。
>
> 相关文档：`docs/manim_comparison.md`（总体差异与优化点）、`docs/status_report.md`（现状与计划）、`TODO.md`（待办细项）、`README.md`（用法）。

## 图例

| 标记 | 含义 |
| --- | --- |
| ✅ | 已实现，功能与 Manim 同名或等价（C++ 命名/参数风格可能不同） |
| ◐ | 部分实现 / 子集 / 语义有差异（备注中写明限制） |
| ➕ | mathanim 额外提供，Python Manim 无直接同名函数 |
| ❌ | 暂未实现（汇总在文末第 10 节） |

C++ 类与工厂函数均位于 `namespace mathanim`，头文件在 `include/mathanim/`，统一入口 `#include <mathanim/mathanim.hpp>`。大多数几何工厂返回 `MobjectHandle`（继承 `std::shared_ptr<Mobject>`，支持 `make_circle(2).set_color(RED)` 链式调用）。

---

## 1. 基础对象、几何与变换

对应 Manim 模块：`manim.mobject.mobject`、`manim.mobject.types.vectorized_mobject`、`manim.mobject.geometry.*`、`manim.mobject.opacity`

### 1.1 对象基类与组合

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Mobject` | `Mobject`（`mobject.hpp`） | 基类；`position_` / `scale_` / `angle_` + `clone()` 虚深拷贝 |
| `VMobject` | `VMobject`（`bezier.hpp`）、`PathMobject`（`mobject.hpp`） | `VMobject` 用三次 Bézier 控制点；`PathMobject` 用折线轮廓兼容层 |
| `VGroup` / `Group` | `Group`（`mobject.hpp`） | 子对象组合，`add_child()` / `children()` |
| `ImageMobject` | `ImageMobject` / `make_image`（`image.hpp`） | 自研 PNG 解码（RGB/RGBA/灰度/调色板、8/16 位、5 种 filter）+ 双线性采样 |
| `SVGMobject` | `SVGMobject` / `make_svg`（`image.hpp`） | 自研 XML + path `M/L/H/V/C/S/Q/T/A/Z` + 基本图元 + transform/fill/stroke |

### 1.2 几何图形（`shapes.hpp` / `bezier.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Circle` | `Circle` / `make_circle(radius)` | 折线版；Bézier 版 `make_bezier_circle` |
| `Square` | `Square` / `make_square(side)` | |
| `Rectangle` | `Rectangle` / `make_rectangle(w, h)` | |
| `Line` | `Line` / `make_line(start, end)` | |
| `Arrow` | `Arrow` / `make_arrow(start, end)` | 主线 + 箭头两翼 |
| `Dot` | `Dot` / `make_dot(radius)` | |
| `Arc` | `Arc` / `make_bezier_arc(radius, start, angle)` | |
| `Polygon` | `Polygon` / `make_polygon(vertices)` | |
| `RegularPolygon` | `RegularPolygon` / `make_regular_polygon(n, radius)` | |
| `Triangle` | `Triangle` / `make_triangle(side)` | |
| `Star` | `Star` / `make_star(points, outer_radius, ...)` | |
| `DashedLine` | `DashedLine` / `make_dashed_line(...)` | |
| `Brace` | `Brace` / `make_brace(start, end, height, ...)` | 矢量花括号 |
| `BraceLabel` | `BraceText`（`make_brace` + `Text` 组合） | 2027-01-01 补齐 |
| `SurroundingRectangle` | `SurroundingRectangle` / `make_surrounding_rectangle(target, buff)` | |
| `Angle` | `Angle`（`other_angle`、`label_point()`） | 2027-01-01 补齐 |
| `RightAngle` | `RightAngle` | 直角方框，2027-01-01 补齐 |
| `Ellipse` | `make_bezier_ellipse(rx, ry)` | ◐ 只有 Bézier 工厂，无同名 `Ellipse` 类 |
| `CubicBezier`（自研） | `CubicBezier`（求值/导数/分割/子段/自适应展平） | ➕ Manim 无此公开类 |

### 1.3 通用方法（`Mobject`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `.shift(vec)` | `shift(Vec2)` | |
| `.move_to(point)` | `move_to(Vec2)` | |
| `.scale(factor)` | `scale_by(factor)` / `scale_to(factor)` | |
| `.rotate(angle)` | `rotate(radians)` / `set_rotation(radians)` | |
| `.set_color(c)` | `set_color(Color)`（virtual） | `Surface3D` 覆写以重算各面明暗 |
| `.set_fill(color, opacity)` | `set_fill(bool)` / `set_opacity(float)` / `set_color()` | 填充开关与颜色/透明度分开 |
| `.set_stroke(color, width, opacity)` | `set_stroke(Color, float)` | |
| `.set_opacity(a)` | `set_opacity(float)` | 子对象继承父 opacity |
| `.apply_matrix(m)` | `apply_matrix(m00, m01, m10, m11)` / `map_points(fn)` | |
| `.get_center()` / `.get_width()` / `.get_height()` | `get_center()` / `get_width()` / `get_height()`（`world_bounds` 的便捷封装） | 也提供 `get_left/right/top/bottom`、`get_corner(dir)`、`set_x/set_y` |
| `.get_start()` / `.get_end()` / `.get_points()` | `get_start()` / `get_end()` / `get_points()` | 世界坐标；`MobjectHandle` 也可链式调用 |
| `VMobject.point_from_proportion(alpha)` | `point_from_proportion(alpha)` | 按累计弧长比例取点 |
| `.add_updater(fn)` / `.remove_updater(i)` | `add_updater(Updater, index)` / `remove_updater` / `clear_updaters` / `update_at(t)` | updater 签名 `(Mobject&, double t)` |
| `always_redraw(fn)` | `AlwaysRedraw`（配合 `ApplyFunction` /updater） | ◐ 是动画类而非返回对象的函数 |
| `.interpolate(m, alpha)` / `.become(m)` | `interpolate(other, alpha)` / `blend(a, b, alpha)` / `copy_state_from(other)` | 快照与确定性还原的基础 |
| `.copy()` | `clone()`（返回 `unique_ptr<Mobject>`） | |

---

## 2. 文字、公式与 LaTeX

对应 Manim 模块：`manim.mobject.text.text_mobject`、`manim.mobject.text.code_mobject`、`manim.mobject.table`

### 2.1 文本类与工厂（`text.hpp`、`table.hpp`、`value.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Text` | `Text` / `make_text(content, size, ...)` / `make_text(content, TextStyle, FontSet)` | 自研 TrueType（含 TTC），`TextStyle` + `FontFamily`（Serif/SansSerif/MathItalic） |
| `MathTex` | `MathText` / `make_math_text(latex, ...)` | 内置 LaTeX 子集 + TeX 盒模型，不依赖外部 LaTeX |
| `Tex` | — | ❌ 不调用外部 `latex`/`dvisvgm`；用 `MathText` 替代 |
| `Paragraph` / `MarkupText` | — | ❌ 见第 10 节 |
| `Code` | `Code`（等宽 + 背景板，`line_at(i)`） | ✅ |
| `Table` | `Table`（`cell(r, c)`） | ✅ |
| `MathTable` | `MathTable` | 每格用 `MathText` 排版 |
| `DecimalNumber` | `DecimalNumber` | 继承 `Text`，支持 `watch()` |
| `Integer` | `Integer` | 继承 `DecimalNumber` |

### 2.2 字体与排版能力（`truetype.hpp` / `src/truetype.cpp`）

| Python Manim（底层能力） | mathanim C++ | 说明 |
| --- | --- | --- |
| Pango / FreeType 字形轮廓 | `Font`、`FontSet::load_default()`、`GlyphOutline` | 二次 Bézier 自适应细分；自带 KaTeX 字体（MIT） |
| cmap / glyf / hmtx 解析 | `Font::glyph_id` / `glyph_outline` / `advance_em` | 含 TTC 集合字体 |
| OpenType GSUB 连字 | `Font::ligature_gid` / `has_gsub()` | ✅ `liga`/`rlig`，含 Extension type 7 |
| OpenType GPOS 字距 | `Font::kerning_em` | ✅ PairPos Format 1/2（含 Extension type 9）+ 旧式 `kern` 兜底 |
| 中文回退字体 | `Font::find_cjk_font()` / `set_fallback()` | 需显式设置回退 |
| 拉丁连字 / 阿拉伯连接形 / RTL | `Text::rebuild()` | ff/fi/fl/ffi/ffl、U+FE70..FEFF、基础双向重排 |
| OpenType `MATH` 表 | — | ❌ 见第 10 节 |

### 2.3 已支持的 LaTeX 语法（`MathText`）

| Python Manim / TeX | mathanim 支持情况 |
| --- | --- |
| 上下标 `^` `_`、分数 `\frac` `\dfrac` `\tfrac`、根号 `\sqrt` / `\sqrt[n]` | ✅ |
| `\left...\right` 自适应定界符、矩阵 `matrix`/`pmatrix`/`bmatrix`/`vmatrix` | ✅ |
| `cases`、`aligned`/`align`/`gather`/`gathered`/`split`/`eqnarray`/`equation`/`multline` | ✅（自动右侧编号 `(n)`） |
| `\tag{}` / `\tag*{}` / `\nonumber` / `\notag` | ✅ |
| `\binom`、重音 `hat/bar/vec/dot/tilde/overline/underline`、limits（`\sum`/`\lim`/`\prod`） | ✅ |
| `\mathbb` / `\mathcal` / `\mathbf` / `\mathtt` / `\text` | ✅ |
| `\overbrace` / `\underbrace` / `\substack` / `\xrightarrow` / `\xleftarrow` | ✅ |
| 数学减号自动转 U+2212、函数名用 Op 间距 | ✅ |
| `substrings_to_isolate`、`\colorbox`、任意宏包 | ❌ |

---

## 3. 坐标系、函数绘图与数值对象

对应 Manim 模块：`manim.mobject.graphing.coordinate_systems`、`manim.mobject.graphing.function_graph`、`manim.mobject.graphing.probability`、`manim.mobject.vector_field`、`manim.mobject.value_tracker`（`axes.hpp` / `value.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `NumberLine` | `NumberLine` | ✅ |
| `Axes` | `Axes` | ✅ |
| `NumberPlane` | `NumberPlane` | ✅ |
| `PolarPlane` | `PolarPlane` / `make_polar_plane` | ✅ |
| `ComplexPlane` | `ComplexPlane` / `make_complex_plane` | ✅ |
| `ThreeDAxes` | `Axes3D`（`space3d.hpp`） | ✅ |
| `FunctionGraph` | `Graph::from_function` | ✅ |
| `ParametricFunction` | `Graph::from_parametric` | ✅ |
| `ImplicitFunction` | `ImplicitCurve` | 等值线提取 |
| `VectorField` | `VectorField` / `make_vector_field` | ✅ |
| `StreamLines` | `StreamLines` / `make_stream_lines` | RK4 双向积分、弧长重采样 ≤160 点、按场强着色 |
| `BarChart` | `BarChart` / `make_bar_chart` | ✅ |
| `ValueTracker` | `ValueTracker` | ✅ |
| `DecimalNumber` / `Integer` | `DecimalNumber` / `Integer` | ✅，`watch()` 绑定 tracker |
| `Axes.plot` / `Axes.plot_point` 等坐标作图 | `Axes::plot_point/points/segment/line/arrow/vector/circle/polygon/rectangle/function/parametric/implicit/label` | ➕ 数学坐标直接作图并自动裁剪（见 README「在平面直角坐标系上表示图形」） |

---

## 4. 3D 对象与渲染

对应 Manim 模块：`manim.mobject.graphing.three_d`、`manim.mobject.three_d.three_dimensional`、`manim.scene.three_d_scene`（`space3d.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `ThreeDAxes` | `Axes3D` | x,y,z 三轴 + 可选网格 |
| `SpaceCurve` | `SpaceCurve` | 3D 参数曲线 |
| `Surface` | `Surface3D` | 参数曲面；画家算法 + 背面剔除 + Lambert 光照 + 4 种填充（`SurfaceFillMode`） |
| `Sphere` | `make_sphere(...)` | 返回 `Surface3D` |
| `Polyhedron` | `Polyhedron3D` | 任意顶点/面表；`set_auto_orient(false)` 支持非凸网格 |
| `Cube` / `Tetrahedron` / `Octahedron` / `Icosahedron` / `Dodecahedron` | `make_cube` / `make_tetrahedron` / `make_octahedron` / `make_icosahedron` / `make_dodecahedron` | ✅ |
| `Arrow3D` | `Arrow3D` / `make_arrow3d` | 主线 + 四翼 |
| `Text3D` | `Label3D` / `make_label3d` | ◐ 2D 文字贴合 3D 锚点投影，随相机自动重投影；非挤出 3D 字形 |
| `Orbit` | `Orbit` | 绑定场景级 `View3D`，同步写回视角 |
| `set_camera_orientation(phi, theta, gamma)` | `Scene::set_camera_orientation(yaw, pitch)` / `View3D` | 换算：`yaw = theta`，`pitch = 90° - phi` |
| `move_camera(...)` | `ThreeDScene::move_camera(yaw, pitch, duration)` | ✅ |
| `Primitive3D` 全局深度排序 | `Primitive3D` + `Object3D::collect_primitives_3d` | 跨对象遮挡正确 |
| 深度雾化 | `Scene::set_fog(near, far, strength)` / `clear_fog()` | 颜色向背景插值 + 透明度/线宽衰减 |
| 逐像素 z-buffer | `Scene::set_depth_buffer(bool)` + `Canvas::fill_contours_depth` | ➕ 透明面/相交几何精确遮挡；半透明面只测试不写深度 |

---

## 5. 动画类

对应 Manim 模块：`manim.animation.animation`、`creation`、`transform`、`fading`、`growing`、`movement`、`indication`、`updating`、`numeric`、`specialized`（`animation.hpp` / `camera.hpp` / `value.hpp`）

### 5.1 创建 / 擦除 / 显示

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `ShowCreation` / `Create` | `Create`（`using ShowCreation = Create`） | 按弧长描边生长 |
| `Write` | `Write` | 文字按字形区间逐字显示，不是整体淡入 |
| `Uncreate` / `Unwrite` | `Uncreate`（`using Unwrite = Uncreate`） | 沿路径缩回并淡出 |
| `FadeIn` / `FadeOut` | `FadeIn` / `FadeOut` | ✅，支持 `shift` 等目标位移 |
| `ShowPartial` | `ShowPartial(target, t1, t2, duration)` | 任意弧长区间 `[t1, t2]` |
| `ShowPassingFlash` | `ShowPassingFlash(target, width, duration)` | 滑动窗口高亮，首尾淡出 |
| `ShowIncreasingSubsets` | `ShowIncreasingSubsets` | 逐子对象显现 |

### 5.2 变换 / 运动 / 指示

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Transform` / `TransformMatchingShapes` | `Transform`（`using TransformMatchingShapes = Transform`） | 等弧长重采样 + Needleman-Wunsch 对齐；Bézier 同段数逐控制点插值 |
| `ReplacementTransform` | `ReplacementTransform` | ✅ |
| `TransformMatchingTex` | `TransformMatchingTex` | 按符号键 LCS 匹配 |
| `MoveAlongPath` | `MoveAlongPath` | ✅ |
| `GrowFromCenter` | `GrowFromCenter` | ✅ |
| `Shift` / `Rotate` / `ScaleTo` | `Shift` / `Rotate` / `ScaleTo` | ✅ |
| `ApplyFunction` / `ApplyComplexFunction` | `ApplyFunction`（`using ApplyComplexFunction = ApplyFunction`） | ✅ |
| `ApplyMethod` | `ApplyMethod` | 按方法名字符串分发 |
| `Indicate` / `CircleIndicate` / `Flash` / `Wiggle` | `Indicate` / `CircleIndicate` / `Flash` / `Wiggle` | ✅ |

### 5.3 数值 / 状态 / 相机动画

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `ChangeNumericValue` / `ChangeDecimalToValue` | `ChangeNumericValue`（`using ChangeDecimalToValue = ...`） | ✅ |
| `CountInFrom` | `CountInFrom` | 支持 `ValueTracker` 与 `DecimalNumber` |
| `UpdateFromAlphaFunc` | `UpdateFromAlphaFunc(target, fn, duration)` | `fn(Mobject&, float alpha)` |
| `AlwaysRedraw` | `AlwaysRedraw` | 安装常驻 updater，不随动画结束移除 |
| `Restore` | `Restore(target, duration=0)` | 快照还原 |
| `FocusOn` | `FocusOn(camera, target, buff, duration, aspect)` | ✅，`Scene::focus_on` 便捷入口 |
| `CameraToFunction` / 相机移动 | `CameraTo(camera, center, world_width, duration)` | 同时插值中心与可视宽度 |
| `MoveCamera` / `Orbit` | `Orbit`（场景级 3D 相机） | ✅ |

---

## 6. 组合动画与缓动函数

对应 Manim 模块：`manim.animation.composition`、`manim.utils.rate_functions`（`animation.hpp` / `easing.hpp` / `timeline.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Succession` | `Succession` / `succession(...)` | 顺序播放 |
| `AnimationGroup` | `AnimationGroup` / `animation_group(...)` | 同时播放 |
| `LaggedStart` | `LaggedStart` / `lagged_start(lag_ratio, ...)` / `Scene::play_lagged(lag, ...)` | 错开启动 |
| `LaggedStartMap` | `lagged_start_map(make, items, lag_ratio)` | 按子对象批量错开 |
| `SpeedModifier` | `SpeedModifier` | ✅ |
| `ThereAndBack` | `ThereAndBack` | ✅ |
| `Scene.play(a, b, ...)` 并行 | `Scene::play_parallel(...)` + `play(a, b, ...)` 重载 | ✅ |
| `Scene.wait(t)` | `Scene::wait(double)` | ✅ |
| `rate_functions.linear` | `easing::linear` | |
| `rate_functions.smooth` | `easing::smooth_step` | 默认缓动 |
| `rate_functions.ease_in_cubic` / `ease_out_cubic` / `ease_in_out_cubic` | 同名 | |
| `rate_functions.ease_in_out_sine` | `easing::ease_in_out_sine` | |
| `rate_functions.ease_out_back` / `ease_out_elastic` / `ease_out_bounce` | 同名 | 共 9 种，`set_easing` 可自定义 |

---

## 7. 场景、相机与分屏

对应 Manim 模块：`manim.scene.scene`、`moving_camera_scene`、`zoomed_scene`、`three_d_scene`、`interactive_scene`、`manim.camera.camera`（`scene.hpp` / `camera.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `Scene` | `Scene(width, height, fps)` | 声明式时间轴；`add` / `remove` / `clear_scene` / `play` / `wait` / `render` |
| `MovingCameraScene` | `MovingCameraScene` | `get_moving_camera()` / `move_camera(center, world_width, dur)` / `focus_on` / `reset_camera` |
| `ZoomedScene` | `ZoomedScene` | `get_zoomed_camera()` / `activate_zooming` / `set_zoom_factor`(默认 2.5) / `set_zoom_window` / `set_zoom_border` / `set_zoomed_camera` / `move_zoomed_camera` |
| `ThreeDScene` | `ThreeDScene` | 场景级共享 `View3D`，`set_camera_orientation` / `move_camera` |
| `InteractiveScene` | `InteractiveScene` | `on_key` / `on_mouse` / `run()`（需 `MATHANIM_ENABLE_SDL2=ON`） |
| `Camera` | `Camera` | 中心 `(0,0)`、可视宽默认 14 |
| `MovingCamera` | `Scene::camera()` + `CameraTo` | 相机本身就是 `Mobject`，可直接被 `Shift`/`ScaleTo` 驱动 |
| `MultiCamera` / `SplitScreen` | `Scene::add_viewport(...)` / `clear_viewports()` / `Viewport` | 每视口独立相机、对象子集、背景与边框 |

---

## 8. 配置、导出、音频与交互

对应 Manim 模块：`manim.config`、`manim.constants`、`manim.utils.file_ops`（`config.hpp` / `scene.hpp` / `audio.hpp` / `style.hpp`）

| Python Manim | mathanim C++ | 说明 |
| --- | --- | --- |
| `config.pixel_width/height/frame_rate` | `Scene(width, height, fps)` / `RenderConfig` | |
| `-ql` / `-qm` / `-qh` / `-qk` | `parse_cli(argc, argv)` + `RenderConfig::set_quality` | 854×480@15 / 1280×720@30 / 1920×1080@60 / 3840×2160@60 |
| `-p` / `-s` / `-o PATH` / `--fps` / `--resolution` | `parse_cli` 同款参数 | ✅ |
| `-f png` / `save_last_frame` | `Scene::render_frame(path, time)` | |
| 帧序列渲染 | `Scene::render_frames(dir, resume)` | ➕ 支持断点续渲 `set_resume_frames(true)` |
| MP4 / WebM / GIF / APNG / PNG 导出 | `Scene::render(path)` 按扩展名分发 | MP4/WebM 外部调 ffmpeg；APNG/GIF 自研编码 |
| 透明背景 | `Scene::set_background(Color{0,0,0,0})` | RGBA PNG/APNG |
| `Scene.add_sound` | `Scene::add_sound(path, start, volume)` | WAV 自研读写，MP4 混 AAC、WebM 混 Opus |
| 合成音 / 音效 | `Scene::add_sine_wave(freq, start, dur, volume, waveform)` | 正弦/方波/三角 + 5ms 包络；`render_audio()` / `audio_duration()` |
| `Scene.render` 实时预览 | `Scene::render_preview()` / `Scene::preview_available()` | 空格暂停、左右逐帧、Esc 退出；需 SDL2（可选，默认 OFF） |
| `WHITE` / `BLUE` / `RED` 等常量 | `color.hpp` 同款常量 + `Color` | |
| 主题/显示模式 | `Theme` + `DisplayMode{Dark, Light, Blueprint}` | ➕ `Scene::set_background(theme.background)` |

---

## 9. Python / C ABI 绑定对照

Python 包 `python/mathanim/__init__.py` 通过 `include/mathanim/capi.h`（`src/capi.cpp`）用 ctypes 调用动态库，无需 pybind11；Jupyter 提供 `%%manim` magic（`python/mathanim/magic.py`）。

### 9.1 Python `Scene` 方法对应

| Python Manim 写法 | mathanim Python 绑定 | C ABI 函数 |
| --- | --- | --- |
| `Scene()` | `Scene(width, height, fps)` | `ma_scene_create` / `ma_scene_destroy` |
| `Scene.add(...)` | 各 `scene.circle/square/...` 创建并登记 | `ma_scene_add_*` |
| `Circle` / `Square` / `Rectangle` / `Dot` / `Line` / `Arrow` / `Triangle` | `scene.circle/square/rectangle/dot/line/arrow/triangle` | `ma_scene_add_circle/square/rectangle/dot/line/arrow/triangle` |
| `Text` / `MathTex` | `scene.text` / `scene.math` | `ma_scene_add_text` / `ma_scene_add_math` |
| `ImageMobject` / `SVGMobject` | `scene.image` / `scene.svg` | `ma_scene_add_image` / `ma_scene_add_svg` |
| `StreamLines` | `scene.stream_lines` | `ma_scene_add_stream_lines` |
| `MultiCamera` | `scene.add_viewport` / `clear_viewports` | `ma_scene_add_viewport` / `ma_scene_clear_viewports` |
| `ThreeDScene` / `set_camera_orientation` | `scene.set_view3d(View3D(...))` | `ma_scene_set_view3d` |
| `ThreeDAxes` / `SpaceCurve` / `Surface` / `Polyhedron` | `scene.axes3d/space_curve/surface3d/polyhedron3d` | `ma_scene_add_axes3d/space_curve/surface3d/polyhedron3d` |
| `Sphere` / `Arrow3D` / `Text3D` | `scene.sphere/arrow3d/label3d` | `ma_scene_add_sphere/arrow3d/label3d` |
| `Orbit` | `scene.orbit(objects, to_yaw, to_pitch, dur)` | `ma_scene_play_orbit` |
| 逐像素 z-buffer | `scene.set_depth_buffer(True)` | `ma_scene_set_depth_buffer` |
| `Create` / `Write` / `FadeIn` / `FadeOut` / `GrowFromCenter` | `Create` / `Write` / `FadeIn` / `FadeOut` / `GrowFromCenter` | `ma_scene_play_create/write/fade_in/fade_out/grow` |
| `Shift` / `Rotate` / `Scale` | `Shift` / `Rotate` / `Scale` | `ma_scene_play_shift/rotate/scale` |
| `Scene.wait` / `Scene.play` / `Scene.render` | `scene.wait/play/render/render_frame` | `ma_scene_wait/play_*/render/render_frame` |
| `add_sound` / 音效 | `scene.add_sine_wave` / `scene.render_audio` | `ma_scene_add_sine_wave` / `ma_scene_render_audio` |
| 背景色 / 相机 | `scene.set_background` / `scene.set_camera` | `ma_scene_set_background` / `ma_scene_set_camera` |
| 错误查询 | 内部 `_error_message()`（失败自动附在异常信息中） | `ma_last_error()` |

`%%manim` magic 支持 `-ql/-qm/-qh/-qk/-s/-o/--format`，直接复用 `parse_cli` 的档位语义。

---

## 10. Python Manim 有、mathanim 暂未实现的常用函数

| Python Manim | 说明 / 替代方案 |
| --- | --- |
| `Tex(...)`（外部 LaTeX 编译） | 用内置 `MathText` 覆盖常用子集；不安装 TeX 发行版是有意取舍 |
| `.animate` 动画语法 / `AnimationBuilder` | 用 `scene.play(Shift(obj, ...))` 等显式动画对象 |
| `always_redraw(lambda: ...)` | 用 `UpdateFromAlphaFunc` / `AlwaysRedraw` + `add_updater` 手动维护 |
| `VGroup.arrange` / `Grid` / `BulletedList` / `Paragraph` / `MarkupText` | 可用 `Group` + 手工定位 / `Text` 拼装 |
| `Ellipse`、`Sector`、`AnnularSector`、`ArcBetweenPoints`、`CurvedArrow`、`DoubleArrow`、`Cross`、`ExMark` | 目前有 `Arc` / `make_bezier_ellipse` / `Angle` / `RightAngle` / `Arrow` |
| `Polygon` 的 `rounded_corners`、`PointCloud`、`PMobject`、`SurfaceMesh` | 未实现 |
| `Cone`、`Cylinder`、`Prism`、`ThreeDVMobject` 挤出文字 | `Polyhedron3D` 可手工构造任意多面体；`Label3D` 是贴附标签非挤出字形 |
| `FadeToColor`、`Bounce`、`Swim`、`Turn`、`Ripple`、`Vampire`、`Concentrate`、`TransformMatchingStrings` | 可用 `Transform` / `FadeOut`+`FadeIn` / `ApplyFunction` 组合近似 |
| `Axes.plot`、`Axes.get_graph`、`CoordinateSystem.c2p`/`p2c` | `Axes` 提供坐标映射与 `Graph`，但 method 名不完全一致 |
| `CameraFrame`、`Orientation`、`ThreeDCamera` 的 `add_spherical_coords` | `View3D` 球坐标 + `Orbit` 覆盖主要场景 |
| `InteractiveScene` 的拖拽 / `DragTo`、GUI 控件 | 仅有键鼠回调接口 |
| `OpenGL` / `Skia` 渲染后端 | `ICanvas` 抽象接口已就绪，默认软件光栅化；`MATHANIM_RENDER_BACKEND` 与真实后端未做 |
| OpenType `MATH` 表布局、`substrings_to_isolate` | 仅 GSUB 连字 + GPOS kerning |

---

## 11. 最小代码对照

**Python Manim**

```python
class Example(Scene):
    def construct(self):
        circle = Circle(radius=1, color=BLUE)
        formula = MathTex(r"a^2 + b^2 = c^2")
        self.play(Create(circle), Write(formula))
        self.play(Transform(circle, Square().move_to(circle)), run_time=1.5)
        self.wait()
        self.render()
```

**mathanim C++**

```cpp
#include <mathanim/mathanim.hpp>
using namespace mathanim;

int main() {
    Scene scene(1280, 720, 60);
    auto circle  = make_circle(1.0f).set_color(BLUE);
    auto formula = make_math_text(R"(a^2 + b^2 = c^2)");
    auto square  = make_square(2.0f);
    scene.add(circle, formula);
    scene.play(Create(circle), Write(formula));
    scene.play(Transform(circle, square), 1.5);
    scene.wait(1.0);
    scene.render("out.mp4");
}
```

---

## 12. 核验方式

```bash
# 构建与测试（E 盘工具链）
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

`tests/` 下 6 套 ctest 与 `tests/test_new_features.cpp`（455 checks）覆盖函数表中的新能力；`tests/ttf_crosscheck.cpp` 用 fontTools 对字体表解析做 673 项交叉校验。头文件公开 API 以 `include/mathanim/*.hpp` 为准，本清单按当前源码逐项核对。
