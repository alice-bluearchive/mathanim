# mathanim 待办清单（对照 Python Manim）

> 基准：2026-12-26（第二轮收尾）。12 项中 10 项已完成；P2-2 为**部分完成**（TeX 宏、RTL/CJK/阿拉伯连接形已做，GSUB/GPOS/MATH 表未做）；P3-2 仅软件后端（OpenGL/Skia 未实现）。
> 对照对象：Manim Community Edition（manimce）官方文档模块体系。
> 已完成的能力见文末「已实现，勿重复做」。每项给出**改动位置 / 做法 / 验收标准**，可直接照着推进。

## 总览

| 编号 | 事项 | 优先级 | 主要模块 | 难度 |
| --- | --- | --- | --- | --- |
| P0-1 | ✅ SDL2 实时预览窗口 / InteractiveScene（可选 `MATHANIM_ENABLE_SDL2`，本机无 SDL2 未编译该分支） | P0 | scene / config / CMake | 中 |
| ~~P0-2~~ | ✅ 场景级 3D 相机（ThreeDScene / set_camera_orientation） | P0 | space3d / scene | 中 |
| ~~P0-3~~ | ✅ 通用 3D 深度排序、深度雾化、线宽随深度 | P0 | space3d / renderer | 中高 |
| ~~P0-4~~ | ✅ 3D 标签随 Orbit 自动重投影 / 跟随对象 | P0 | space3d | 低 |
| ~~P1-1~~ | ✅ 真正的 `Write` / `ShowPartial` / `ShowPassingFlash` | P1 | animation / text / canvas | 中 |
| ~~P1-2~~ | ✅ 三次 Bézier 曲线表示（VMobject 化） | P1 | mobject / canvas | 高 |
| ~~P1-3~~ | ✅ SVG 导入与位图 `ImageMobject`（PNG 解码） | P1 | png / truetype / shapes | 高 |
| ~~P1-4~~ | ✅ MultiCamera / SplitScreen 分屏 | P1 | scene / camera / canvas | 中 |
| ~~P1-5~~ | ✅ 音频 / 配音 / 声效合成 | P1 | audio(新) / scene / ffmpeg | 中 |
| ~~P1-6~~ | ✅ 场景子类糖：MovingCameraScene / ZoomedScene | P1 | scene | 低 |
| ~~P1-7~~ | ✅ 数值与状态动画补齐：CountInFrom / UpdateFromAlphaFunc / Restore / AlwaysRedraw / FocusOn | P1 | animation / value | 低 |
| ~~P2-1~~ | ✅ 多行公式自动编号（align / gather） | P2 | text | 中 |
| P2-2 | ◐ 更完整 LaTeX 与复杂文字 shaping（宏 / RTL / 阿拉伯连接形已做；GSUB/GPOS/MATH 表未做） | P2 | text / truetype | 高 |
| ~~P2-3~~ | ✅ StreamLines 流线（基于 VectorField 积分） | P2 | axes | 中 |
| ~~P3-1~~ | ✅ macOS 平台适配代码 / CI / Homebrew（待 mac 机器或 CI 验证） | P3 | CMake / paths.hpp | 中 |
| P3-2 | ◐ 可选 OpenGL / Skia 渲染后端（已抽 `ICanvas` 抽象接口，`Canvas`/软件后端为默认实现；`MATHANIM_RENDER_BACKEND` 选项与 GL/Skia 后端未做） | P3 | canvas / renderer / CMake | 高 |
| ~~P3-3~~ | ✅ Python / Jupyter 生态（C ABI + ctypes + `%%manim` magic） | P3 | 新目录 / 打包 | 中高 |
| ~~P3-4~~ | ✅ 导出扩展：GIF / WebM、透明通道、帧序列断点续渲 | P3 | png / scene | 中 |

---

## P0：最影响可用性

### [x] P0-1　SDL2 实时预览窗口 / InteractiveScene
- **目标**：`scene.render_preview()` 或 `-p` 打开窗口实时播放，支持空格暂停/继续、左右键逐帧、拖动进度条、Esc 退出；`InteractiveScene` 支持鼠标/键盘回调。
- **改动位置**：`include/mathanim/config.hpp`（已有 `-p` 解析）、`include/mathanim/scene.hpp` / `src/scene.cpp`、`CMakeLists.txt`（新增 `MATHANIM_ENABLE_SDL2` 选项，**默认 OFF** 以保持零第三方依赖）。
- **做法**：
  1. 找到 SDL2 用 `find_package(SDL2 QUIET)` 或 FetchContent；只在开启选项时编 `src/preview.cpp`。
  2. 复用 `Scene::restore() + timeline_.apply(t) + apply_updaters(t) + apply_camera() + renderer_.render()`，把 `canvas_.pixels()`（RGBA8）经 `SDL_UpdateTexture` 送进窗口；不要另起一套渲染逻辑。
  3. 时间基准用 `SDL_GetTicks()` 与 fps 对齐，暂停时保留当前 `t`。
  4. 无 SDL2 时 `-p` 给出清晰提示并优雅退回离屏渲染，不中断构建。
- **验收**：`-p` 可弹出窗口并连续播放；按空格暂停后画面静止；Esc 退出返回 0；默认配置 `cmake -S . -B build` 不要求 SDL2，仍可零依赖构建。

### [x] P0-2　场景级 3D 相机（ThreeDScene / set_camera_orientation）
> ✅ 已完成：`Scene` 持有 `std::shared_ptr<View3D>`（`scene.hpp` / `scene.cpp`），`set_camera_orientation(yaw, pitch)`
> 与 `set_camera_orientation(View3D)` 立即作用于已有 3D 对象、后续 `add` 自动采用；未显式设置时采纳第一个
> 3D 对象的视角（旧示例行为不变）。`Orbit` 通过 `bind_scene_view` 绑定并同步写回，`play/play_parallel/play_lagged`
> 在 `recapture_start` 前调用 `bind_animation_view`；`restore()` 还原 3D 视角快照保证确定性；
> `ThreeDScene` + `move_camera(yaw, pitch, dur)`（空 targets 的 Orbit）已实现。
- **目标**：像 Manim 的 `ThreeDScene` 一样，相机是场景状态而非挂在单个 3D 对象上；`set_camera_orientation(phi, theta, gamma)` 与 `move_camera` 能一次驱动场景内所有 3D 对象。
- **改动位置**：`include/mathanim/space3d.hpp` / `src/space3d.cpp`、`include/mathanim/scene.hpp` / `src/scene.cpp`。
- **做法**：
  1. `Scene` 持有 `std::shared_ptr<View3D> view3d_`（与现有 `camera_` 并列）；`set_camera_orientation` 更新它。
  2. `Scene::add()` / `register_animation()` 遇到 `Object3D` 时自动 `set_view(view3d_)`；`Orbit` 改为同时更新 `view3d_` 与全部 3D 对象（或让 `Object3D::view()` 支持共享指针引用）。
  3. 提供 `ThreeDScene : Scene` 子类糖，构造时设好默认视角与光照。
- **验收**：`set_camera_orientation(75°, -45°)` 后新加入的 `Surface3D` / `Polyhedron3D` 自动按该视角渲染；`Orbit` 与 `set_camera_orientation` 可连续衔接不跳变；旧示例 `space3d.cpp` / `surface3d.cpp` 行为不变。

### [x] P0-3　通用 3D 深度排序、深度雾化、线宽随深度
> ✅ 已完成：`Primitive3D` + `Object3D::collect_primitives_3d()`（`space3d.hpp`）；`Renderer::render` 把连续的
> 3D 对象合成一个批次，按 `depth` 降序稳定排序后统一 `fill_contours` / `stroke_path`，遇到 2D 对象先 flush
> 保持前后层次。`Surface3D` / `Polyhedron3D` 存 `face_depths_` 每面一图元；`SpaceCurve` 逐段拆图元
> （`sample_depths_`）；`Arrow3D` 主线 + 四翼；`Axes3D` 每线；`Label3D` 每字形组。`Scene::set_fog(near, far, strength)`
> / `clear_fog()` 转发到 `Renderer`：颜色向背景插值 + 透明度乘 `1-k` + 线宽乘 `lerp(1,0.45,t)`。
- **目标**：不再只有 `Surface3D` 逐面排序；`Polyhedron3D`、`SpaceCurve`、`Arrow3D`、`Surface3D` 与 3D 标签可以混排，近处遮挡远处；远处线性/指数雾化变淡，线宽随深度缩放。
- **改动位置**：`include/mathanim/space3d.hpp` / `src/space3d.cpp`、`include/mathanim/renderer.hpp` / `src/renderer.cpp`（或新增 `src/depth3d.cpp`）。
- **做法**：
  1. 定义 `RenderPrimitive3D { depth, ContourGroup, color, opacity, stroke_width, is_fill }`；各类 `Object3D` 提供 `collect_primitives(view)`。
  2. 渲染前收集全部图元，按 `depth` 从远到近排序后统一送 `Canvas::fill_contours` / `stroke_path`；同类内部保持现有顺序。
  3. 雾化：`t = clamp((depth - fog_near)/(fog_far - fog_near), 0, 1)`，颜色向背景色插值、不透明度乘 `1 - fog_strength*t`；线宽乘 `lerp(1.0, 0.45, t)`。
  4. 保留 `SurfaceFillMode` 的 4 种填充与背面剔除；新增 `Scene::set_fog(near, far, strength)`。
- **验收**：立方体与穿过它的 `SpaceCurve` 正确互相遮挡；开启雾化后远处面明显变淡；`tests/test_extensions.cpp` 中 `depth_order()` 等既有断言不变；单帧渲染仍确定性。

### [x] P0-4　3D 标签随 Orbit 自动重投影 / 跟随对象
> ✅ 已完成：新增 `Label3D : Text, Object3D`（`space3d.hpp` / `space3d.cpp`）：`anchor_`、`offset_`、`view_`，
> `set_anchor / set_offset / set_view`，`reposition() = move_to(view.project(anchor)+offset)`；
> `collect_primitives_3d` 按锚点深度参与排序；`make_label3d` 返回 `std::shared_ptr<Label3D>`。
> 加入场景后跟随场景级 3D 相机：`Orbit` / `move_camera` / `set_camera_orientation` 期间自动重投影。
- **目标**：`make_label3d("A", pos, view)` 能绑定某个 3D 点或 `Object3D`，`Orbit` 期间标签自动跟到新的投影位置，不需要手工重算。
- **改动位置**：`include/mathanim/space3d.hpp` / `src/space3d.cpp`。
- **做法**：给 `Label3D` 增加 `anchor: Vec3` 与 `follow: MobjectPtr`；在 `Object3D::set_view()` 或 `Scene::apply_updaters()` 里调用 `view.project(world_anchor)`，再 `move_to()` 到像素→世界坐标对应位置（或直接用 `Canvas` 视口换算）。
- **验收**：`Orbit` 到任意角度，标签始终贴合立方体顶点；`tests/test_extensions.cpp` 新增一条角度变化前后标签中心与投影点距离 < 0.05 的断言。

---

## P1：Manim 常用能力补齐

### [x] P1-1　真正的 `Write` / `ShowPartial` / `ShowPassingFlash`
> ✅ 已完成：`Write` 不再是 `Create` 别名，而是独立动画（`animation.hpp` / `animation.cpp`）：对 `Text*` / `MathText*`
> 按字形区间调用 `set_draw_range(0, a)` 逐字形显示（不整体淡入）；普通路径退化为 `Create` 描边生长。
> `Mobject` 新增 `draw_start_` / `set_draw_range(t1, t2)` / `set_draw_progress(a)` / `is_partially_drawn()`，
> 快照与 `blend` 同步；`Canvas::draw_object` / `extra_paths` 按弧长区间裁剪折线（`partial_path_range`），
> 部分绘制时不执行填充；`Text::fill_groups()` / `MathText::fill_groups()` 按 `[floor(n·t1), ceil(n·t2)]` 取字形组。
> `ShowPartial(target, t1, t2, duration)` 恢复不透明并显示任意弧长区间；`ShowPassingFlash(target, w, duration)`
> 用窗口 `[max(0, a-w), a]` 滑动 + 首尾淡出（结束时不可见）。
- **目标**：当前 `using Write = Create` 只是整体轮廓描边，没有「逐字符 / 按笔画写出」；`ShowPartial(target, t1, t2)` 可按路径比例显示一段。
- **改动位置**：`include/mathanim/animation.hpp` / `src/animation.cpp`、`include/mathanim/canvas.hpp` / `src/canvas.cpp`。
- **做法**：
  1. `Canvas::draw_object` 支持 `draw_range: pair<float,float>`（按轮廓累计弧长裁剪折线段），`Create`/`ShowPartial` 传入 `[0, alpha]` 或 `[t1, t2]`。
  2. `Write` 对 `Text`/`MathText` 按 `glyph_slots_` 逐字形依次做 `Create`，组间错开；对普通 `PathMobject` 退化为 `Create`。
  3. `ShowPassingFlash` = 沿路径滑动的 `[alpha - w, alpha]` 窗口 + 淡入淡出。
- **验收**：`Write(MathText("E = mc^2"))` 在 t=0.3 时只有前几个字符可见，t=1 全部可见；`ShowPartial(circle, 0.25, 0.5)` 只画出四分之一圆弧；`t=0` 与 `t=1` 正好是空/满。

### [x] P1-2　三次 Bézier 曲线表示（VMobject 化）
- **目标**：当前 `PathMobject` 用折线多点表示路径；改用三次 Bézier 控制点可精确表示圆、椭圆、弧与字形轮廓，减少点数、提升缩放质量与形变精度。
- **改动位置**：`include/mathanim/mobject.hpp` / `src/mobject.cpp`、`include/mathanim/canvas.hpp` / `src/canvas.cpp`、`src/shapes.cpp`、`src/truetype.cpp`（现为二次 Bézier，可转成三次）。
- **做法**：
  1. 定义 `BezierPath { p0, c1, c2, p3 }` 列表；`PathMobject` 增加 `set_beziers()` / `beziers()`，保留 `points()` 兼容层（自适应细分采样）。
  2. `Canvas::stroke_path` 先细分再描边；`blend()` 按控制点逐点插值（要求两组点数一致，否则先重采样）。
  3. 圆/弧/Brace 等直接生成 Bézier；二次 Bézier 用 `c1 = p0 + 2/3(c-p0), c2 = p1 + 2/3(c-p1)` 升阶。
- **验收**：半径 5 的圆放大后边缘无折线感；`tests/test_math.cpp` / `test_objects.cpp` 现有 220+437 条断言全过；字形轮廓点数不变或更少。

### [x] P1-3　SVG 导入与位图 `ImageMobject`（PNG 解码）
- **目标**：`SVGMobject("logo.svg")` 解析 `<path>/<circle>/<rect>/<polygon>/<g>` 的 `d` 属性（M/L/H/V/C/S/Q/T/A/Z）为轮廓；`ImageMobject("photo.png")` 解码 PNG 贴到画布。
- **改动位置**：`include/mathanim/png.hpp` / `src/png.cpp`（新增 `decode_png`）、新增 `include/mathanim/image.hpp` + `src/image.cpp`、`include/mathanim/canvas.hpp`（新增 `draw_image`）。
- **做法**：
  1. 复用 `src/png.cpp` 已有的 zlib 解压实现写 inflate（需补动态 Huffman 解码 + 5 种 PNG filter 反滤波，支持 RGB/RGBA/灰度/调色板）。
  2. SVG 用极简 XML 词法扫描 + 路径命令解析器；`A` 弧命令转 Bézier；`transform` 用现有 `apply_matrix` 思路处理。
  3. `ImageMobject` 作为 `Mobject` 子类，记录像素与四边形顶点，`Canvas::draw_object` 双线性采样合成。
- **验收**：一张标准 RGBA PNG 解码后重新 `encode_png_rgb` 与原图像素一致（允许 filter 差异但 RGBA 相同）；Manim 官方示例 SVG 能导入并 `Create`；零第三方依赖不变。

### [x] P1-4　MultiCamera / SplitScreen 分屏
- **目标**：同一画面内多个独立视口，各自 `Camera` 中心/缩放/背景不同，用于「左图右公式」「局部放大」。
- **改动位置**：`include/mathanim/camera.hpp` / `src/camera.cpp`、`include/mathanim/canvas.hpp` / `src/canvas.cpp`、`include/mathanim/scene.hpp` / `src/scene.cpp`。
- **做法**：`Canvas` 增加 `set_scissor(x0,y0,x1,y1)` 与 `set_viewport` 组合；`Scene` 提供 `add_viewport(rect, camera, objects, background)`；每帧依次清空/设置视口/渲染对应对象子集，最后恢复全屏视口。
- **验收**：两个视口并排时内容与背景互不串扰；各自 `CameraTo` 独立生效；`render_frame` 与 `render` 结果一致。

### [x] P1-5　音频 / 配音 / 声效合成
- **目标**：`Scene::add_sound(path, start, volume)` 与 `add_sine_wave(freq, start, duration)`，MP4 导出时用 ffmpeg 混音；可选 SDL2 实时播放。
- **改动位置**：新增 `include/mathanim/audio.hpp` + `src/audio.cpp`、`src/scene.cpp`（MP4 分支）、`CMakeLists.txt`。
- **做法**：
  1. 自研 WAV 读写（PCM16 单/双声道）与正弦/方波/包络合成；外部音频可交给 ffmpeg 解码，不引入第三方库。
  2. `Scene` 维护音轨列表，MP4 导出时先出无声视频，再用 `MATHANIM_FFMPEG -i video -i audio -c:v copy -c:a aac -shortest` 合成。
  3. APNG/PNG 分支静默忽略音轨并给出提示。
- **验收**：`add_sine_wave(440, 0, 1)` 导出的 MP4 含 AAC 音轨且时长匹配；`ffprobe` 可查到音频流；无音轨时导出行为与现在完全一致。

### [x] P1-6　场景子类糖：MovingCameraScene / ZoomedScene
> ✅ 已完成：`Scene` 新增受保护虚钩子 `render_current_frame(t)`（恢复快照 → 时间轴 → 同步 3D 视角 → updater →
> 相机 → 清屏渲染 → `draw_overlays()`）与 `restore_extra()`，`render_frame` / `render_frames` / APNG 循环统一走它；
> `register_animation` 跳过任意 `Camera*` 目标，避免取景相机混入 `objects_`。
> `MovingCameraScene`：`get_moving_camera()`、`move_camera(center, world_width, duration)`（`CameraTo`）、
> `focus_on`、`reset_camera`。`ZoomedScene`：`get_zoomed_camera()`、`set_zoom_factor`（默认 2.5）、
> `set_zoom_window`（像素坐标，越界裁剪）、`set_zoom_border`、`activate_zooming/deactivate_zooming`、
> `set_zoomed_camera(center, width)`（直接设初始取景位置）、`move_zoomed_camera`；`draw_overlays()` 把同一场景
> 重画到独立小画布 `Canvas(ww, wh, background_)` 后 `Canvas::blit` 贴入并 `stroke_rect_px` 描边；取景相机
> 宽度 = `主画面宽度 × 窗口像素宽/画布宽 ÷ zoom_factor`，`restore_extra()` 还原始快照保证乱序渲染确定。
> `examples/motion_and_zoom.cpp` 演示；`tests/test_extensions.cpp` 的 `test_moving_and_zoomed_scene()` 覆盖。
- **目标**：`MovingCameraScene` 相机跟随某对象；`ZoomedScene` 在主画面角落显示放大取景框（与 P1-4 分屏复用）。
- **改动位置**：`include/mathanim/scene.hpp` / `src/scene.cpp`。
- **做法**：各加一个 `Scene` 派生类，构造/提供 `get_moving_camera()`、`get_zoomed_camera()`、`activate_zooming()`，在 `apply_camera()` 之后调整 `canvas_` 视口与取景框。
- **验收**：`MovingCameraScene` 中 `CameraTo` 能独立于对象坐标平移；`ZoomedScene` 放大框内线条按倍率放大且不溢出屏幕。

### [x] P1-7　数值与状态动画补齐
> ✅ 已完成：`CountInFrom`（`value.hpp` / `value.cpp`，支持 `ValueTracker` 与 `DecimalNumber`，`recapture_start`
> 记录目标当前值，`start → end` 插值）；`UpdateFromAlphaFunc(target, fn, duration)` 每帧 `fn(m, alpha)`；
> `AlwaysRedraw(target, fn)` 在 `recapture_start` 安装常驻 updater（不随动画结束移除）；`Restore(target, duration=0)`
> 构造时保存快照、`alpha > 0` 时 `copy_state_from` 瞬时还原；`FocusOn(camera, target, buff, duration, aspect)`
> 按 `world_bounds` + buff / 宽高比求目标中心与画面宽度并等比插值，`Scene::focus_on` 转调。
> 时间轴修复零时长动画在 `t < start_time` 时 `local_progress` 返回 `-1.0`，避免抢占正在播放动画的 `driver`。
> `tests/test_extensions.cpp` 的 `test_state_animations()` 覆盖。
- **目标**：`CountInFrom(tracker, start, duration)`、`UpdateFromAlphaFunc(target, fn)`、`Restore(target)`、`AlwaysRedraw(target)`、`FocusOn(target)`。
- **改动位置**：`include/mathanim/animation.hpp` / `src/animation.cpp`、`include/mathanim/mobject.hpp`。
- **做法**：
  1. `CountInFrom` 是 `ChangeNumericValue` 的特例：从 `start` 插值到 tracker 当前值。
  2. `UpdateFromAlphaFunc` 包装 `add_updater`，把 `alpha` 从 0→1 传给 `fn(m, alpha)`，结束时移除 updater；`AlwaysRedraw` 是永不移除的版本；`Restore` 记录 `start_snapshot_` 并在 alpha=1 时 `copy_state_from`。
  3. `FocusOn` 用 `CameraTo` 把相机缩放到目标包围盒 + buff，作为 `Animation` 子类以便放进 `Succession`。
- **验收**：`tests/test_extensions.cpp` 新增 5 组断言，检查中途 alpha、结束状态与 updater 清理；乱序渲染确定性不破坏。

---

## P2：排版、公式与数学对象增强

### [x] P2-1　多行公式自动编号（align / gather）
- **目标**：`\begin{aligned}` 等环境右侧自动出现 `(1)` `(2)` 编号，支持 `\tag{}` 自定义与 `\nonumber`。
- **改动位置**：`src/text.cpp`（`parse_env` 与 `Box` 布局）。
- **做法**：为每个环境行计算右边界 `max_width`，按行号生成 `(n)` 的 `Text` 字形组，右对齐到公共列；整行盒宽 = 内容宽 + 编号宽 + 间距；`group_keys()` 保持编号键稳定以支持 `TransformMatchingTex`。
- **验收**：`aligned` 两行公式编号 `(1)(2)` 垂直对齐到同一 x；`\tag{*}` 覆盖为 `(*)`；`\nonumber` 不产生编号。

### [~] P2-2　更完整 LaTeX 与复杂文字 shaping
- **目标**：补齐 `\overbrace/\underbrace`、`\substack`、`\xrightarrow`、大括号定界符拉伸；中文/阿拉伯文等 RTL 与连字 shaping；OpenType MATH 断连表。
- **改动位置**：`src/text.cpp`、`src/truetype.cpp`、`include/mathanim/truetype.hpp`（新增 GSUB/GPOS/MATH 表解析）。
- **做法**：分两步——先在 TeX 盒模型层补齐常见宏；再给 TrueType 解析器加 GSUB 连字/字形替换与 GPOS 字距调整，RTL 按 Unicode 双向算法做基础重排。
- **验收**：`tools/gen_ttf_reference.py` + `tests/ttf_crosscheck.cpp` 673 项交叉校验仍 0 不符；新增宏与 CJK 混排有截图回归。

### [x] P2-3　StreamLines 流线
- **目标**：`StreamLines(axes, func, ...)` 从种子点沿向量场 RK4 积分生成轨迹曲线。
- **改动位置**：`include/mathanim/axes.hpp` / `src/axes.cpp`（复用 `VectorField` 与 `Graph::from_parametric`）。
- **做法**：在 `x_min..x_max × y_min..y_max` 上均匀撒种子，双向 RK4 积分固定步数，按弧长重采样成 `PathMobject`；支持 `max_steps`、`step_size`、`color_by_magnitude`。
- **验收**：旋转场 `(-y, x)` 生成同心圆弧，误差 < 0.05；零向量点不产生 NaN；可用 `Create` 动画。

---

## P3：平台、后端与生态

### [x] P3-1　macOS 平台验证与打包
- **目标**：`src/paths.hpp` 补 macOS 应用包字体查找；CPack 增加 `productbuild`（dmg / pkg）与 Homebrew formula。
- **改动位置**：`src/paths.hpp`、`src/text.cpp`（`find_font` 搜索目录）、`CMakeLists.txt`、CI 工作流。
- **做法**：用 `#if defined(__APPLE__)` 走 `_NSGetExecutablePath` 与 `~/Library/Application Support/mathanim/fonts`；CI 加 `macos-latest` 跑 `cmake --build && ctest`。
- **验收**：macOS 上 5 套测试全过、示例能找到 KaTeX 字体；打出的 dmg 安装后下游 `find_package(mathanim)` 可用。

### [~] P3-2　可选 OpenGL / Skia 渲染后端
> 进展（本步）：已新增 `include/mathanim/icanvas.hpp`（`ICanvas` 纯虚接口：`width/height/clear/fill_contours/stroke_path/draw_mobject/pixels`），
> `Canvas : public ICanvas` 作默认软件实现，`Renderer::render` 改为接收 `ICanvas&`；已 `ctest` 6/6、`test_new_features` 391 checks 回归通过。
> **仍待做**：`MATHANIM_RENDER_BACKEND=software|skia|gl` 选项与真实 GL/Skia 后端实现。
- **目标**：把 `Canvas` 抽象成接口，允许切换 GPU / Skia 后端以提速高分辨率导出，默认仍为软件光栅化（零依赖）。
- **改动位置**：`include/mathanim/canvas.hpp`、`src/renderer.cpp`、`CMakeLists.txt`（`MATHANIM_RENDER_BACKEND=software|skia|gl`）。
- **做法**：抽 `ICanvas` 虚接口（clear / fill_contours / stroke_path / draw_image / pixels），`SoftwareCanvas` 为现有实现；`Renderer` 持 `unique_ptr<ICanvas>`；新增后端在独立 TU 中编译。
- **验收**：三种后端对同一场景输出的 PNG 视觉一致（允许 ±1 灰度抗锯齿差异）；`tests/` 与示例无需改动。

### [x] P3-3　Python / Jupyter 生态
- **目标**：让 Python 用户能调用 C++ 库：`import mathanim` 或 Jupyter `%%manim` magic。
- **改动位置**：新增 `python/`（pybind11 或 C ABI + ctypes）、`pyproject.toml`。
- **做法**：优先做轻量 C ABI 导出（`ma_scene_*` / `ma_render_*`）+ ctypes 封装，避免 pybind11 依赖；再提供 IPython magic 解析 `-ql/-qm/-s/-o` 并调用同一套 `parse_cli`。
- **验收**：`pip install .` 后 `from mathanim import Scene; ...` 能导出 MP4；Jupyter cell 内 `%%manim -s` 显示 PNG。

### [x] P3-4　导出扩展：GIF / WebM、透明通道、帧序列断点续渲
- **目标**：除 PNG/APNG/MP4 外支持 GIF、WebM；`set_background(Color(0,0,0,0))` 导出透明 PNG/APNG；`render_frames(dir)` 跳过已存在帧以便中断后续跑。
- **改动位置**：`src/png.cpp`（GIF LZW 编码器）、`src/scene.cpp`（ffmpeg 参数与帧循环）、`include/mathanim/canvas.hpp`（RGBA 合成保留 alpha）。
- **做法**：GIF 用 256 色量化 + LZW 自研；WebM 交给 ffmpeg `libvpx-vp9`；帧循环检查目标文件是否存在且大小 > 0；透明通道需在 `Canvas::composite` 里区分 premultiplied alpha。
- **验收**：透明背景 APNG 在浏览器显示半透明；中断 `render_frames` 后重跑跳过已有帧；GIF/WebM 可正常播放。

---

## 已实现，勿重复做（阶段 5 之后）

- **对象与几何**：`Mobject` / `PathMobject` / `Group`、`Circle`/`Square`/`Rectangle`/`Line`/`Arrow`/`Dot`/`Arc`/`Polygon`/`RegularPolygon`/`Triangle`/`Star`/`DashedLine`/`Brace`/`SurroundingRectangle`；`apply_matrix` / `map_points` / `world_bounds` / `add_updater`。
- **文字与 LaTeX**：`Text` / `MathText` + TeX 盒模型（上下标、分数、根号、`\left\right`、矩阵、cases、aligned、`\binom`、重音、limits）；`\mathbb`（AMS 双线）/`\mathcal`/`\mathbf`/`\mathtt`；CJK 回退字体；`group_keys()` + `TransformMatchingTex`；`Write` 逐字形显示、`fill_groups()` 绘制区间裁剪。
- **坐标绘图**：`NumberLine` / `Axes` / `Graph` / `ImplicitCurve` / `VectorField` / `PolarPlane` / `ComplexPlane` / `BarChart`。
- **动画**：`Create`/`Write`/`ShowPartial`/`ShowPassingFlash`/`FadeIn`/`FadeOut`/`Indicate`/`Wiggle`/`GrowFromCenter`/`MoveAlongPath`/`Transform`/`ReplacementTransform`/`TransformMatchingTex`/`Shift`/`Rotate`/`ScaleTo`/`Uncreate`(`Unwrite`)/`ShowIncreasingSubsets`/`ApplyFunction`/`ApplyMethod`/`Flash`/`CircleIndicate`/`ChangeNumericValue`；`CountInFrom`/`UpdateFromAlphaFunc`/`AlwaysRedraw`/`Restore`/`FocusOn`；组合 `Succession`/`AnimationGroup`/`LaggedStart`/`SpeedModifier`/`ThereAndBack`/`LaggedStartMap`；9 种缓动。
- **数值、表格与代码**：`ValueTracker` / `DecimalNumber` / `Integer`；`Table` / `MathTable` / `Code`（Typewriter 等宽）。
- **场景与相机**：`Scene`（声明式时间轴、确定性渲染）、`Camera` / `CameraTo`、`MovingCameraScene` / `ZoomedScene`（放大取景框叠加层、边框、裁剪）、`set_background`、`parse_cli`（`-ql/-qm/-qh/-qk/-p/-s/-o`）。
- **3D**：`Vec3` / `Mat4` / `View3D` / `Axes3D` / `SpaceCurve` / `Surface3D`（画家算法 + 背面剔除 + Lambert 光照 + 4 种填充模式）/ `Polyhedron3D`（正多面体 + 球面）/ `Arrow3D` / `Label3D`（自动跟随）/ `Orbit`；场景级 3D 相机 `Scene::set_camera_orientation` / `ThreeDScene::move_camera`；`Primitive3D` 全局深度排序；`Scene::set_fog` 深度雾化。
- **工程**：PNG/DEFLATE/APNG/MP4、静态库 + 动态库 + `find_package`、Windows DLL 自动部署、CPack WIX MSI / TGZ / DEB、Windows/Linux 路径适配、5 套测试 + fontTools 交叉校验。

---

## 本轮完成记录（2026-12-26 第二轮）

| 项 | 实际落点 | 验证 |
| --- | --- | --- |
| P0-1 | `src/preview.cpp`（SDL2 窗口：空格暂停、左右逐帧、Esc 退出、鼠标/按键回调）、`Scene::render_preview()`、`InteractiveScene`、`MATHANIM_ENABLE_SDL2`（默认 OFF） | 无 SDL2 分支已验证给出中文提示并返回 false；带 SDL2 分支本机无库未编译，待有 SDL2 的机器验证 |
| P1-2 | `bezier.hpp`/`bezier.cpp`：`CubicBezier`（求值/导数/分割/子段/自适应展平）、`VMobject : PathMobject`（同段数逐控制点插值形变）、`make_bezier_circle/ellipse/arc` | `test_new_features` bezier 段：分割/子段/展平/圆面积/形变 |
| P1-3 | `png.cpp` 自研 inflate + PNG 解码（RGB/RGBA/灰度/调色板，8/16 位，5 种 filter，非隔行）；`ImageMobject`（双线性采样 + 正确 alpha 合成）；`SVGMobject`（XML 扫描 + path `M/L/H/V/C/S/Q/T/A/Z` + `circle/ellipse/rect/line/polyline/polygon/g` + transform/fill/stroke/style） | `test_new_features`：PNG 解码往返、透明像素、SVG 路径与缩放 |
| P1-4 | `Scene::add_viewport` / `Viewport`（独立相机、对象快照、背景/边框、像素矩形）、`draw_viewports()` 子画布 `blit`、`restore`/`updater` 覆盖视口对象 | `test_new_features` 分屏隔离/独立 `CameraTo`/越界裁剪 |
| P1-5 | `audio.hpp`/`audio.cpp`：WAV 读写、正弦/方波/三角 + 5ms 包络合成、混音；`Scene::add_sound/add_sine_wave/render_audio/audio_duration`；MP4(AAC)/WebM(Opus) 二次混流 | `test_new_features` 音频波形/混音；`ffmpeg -i` 确认 h264+aac / vp9+opus 流 |
| P2-1 | `text.cpp`：`aligned/align/gather/gathered/split/eqnarray/equation/multline` 自动编号 `(n)`，`\tag{}`/`\tag*{}` 自定义、`\nonumber`/`\notag` 抑制；编号列右对齐 | `test_new_features` 编号宽度/实际渲染截图 |
| P2-2 | 宏：`\overbrace`/`\underbrace`（矢量折线花括号+上下标签）、`\substack`、`\xrightarrow`/`\xleftarrow`（箭头+上下标签）；shaping：阿拉伯连接形（U+FE70..FEFF）、拉丁连字（ff/fi/fl/ffi/ffl）、基础双向重排（RTL 段落） | `test_new_features` shaping 段 28 条断言；混排截图 |
| P2-3 | `axes.hpp`/`axes.cpp`：`StreamLines`/`make_stream_lines`（RK4 双向积分、归一化速度、弧长重采样 ≤160 点、可选按模长着色） | `test_new_features`：旋转场同心圆误差、静态场跳过、零场安全 |
| P3-1 | `paths.hpp` macOS `_NSGetExecutablePath`；`truetype.cpp` macOS 字体目录与 CJK 候选；`CMakeLists.txt` `APPLE` dmg/productbuild 变量；`.github/workflows/ci.yml`（ubuntu/macos/windows）；`packaging/homebrew/mathanim.rb`、`packaging/macos/README.md` | 本机为 Windows，仅静态检查/CI 配置，待 macOS runner 验证 |
| P3-3 | `include/mathanim/capi.h` + `src/capi.cpp` C ABI；`python/mathanim/__init__.py`（ctypes 封装 + Windows DLL 搜索路径修复）；`python/mathanim/magic.py`（Jupyter `%%manim`，`-ql/-qm/-qh/-qk/-s/-o/--format`）；`pyproject.toml`、`python/README.md` | 本机 Python 3.13：`import mathanim` 渲染 APNG/GIF/PNG、Jupyter magic 流程验证 |
| P3-4 | `gif.hpp`/`gif.cpp` 自研 GIF89a + LZW；`Scene::render` 支持 `.gif`；透明背景（`Canvas::transparent()`）导出 RGBA PNG/APNG；`render_frames(dir, resume)`/`set_resume_frames` 断点续渲；SVG/GIF 文件 I/O 走 UTF-8 安全路径 | `test_new_features` 导出段；GIF 用 ffmpeg 解码校验（修复 LZW 码宽加宽时机 off-by-one） |

**未完成 / 残留**

* **Python 绑定新增接口**：✅ 2026-12-31 已补 `image/svg/stream_lines/add_viewport/clear_viewports` 与 C ABI 对应函数，`test_new_features` 421 checks、ctest 6/6；同日补齐 3D 接口（set_view3d/axes3d/space_curve/surface3d/polyhedron3d/sphere/arrow3d/label3d/orbit）与标注对象 Angle/RightAngle/BraceText；同日完成 3D 逐像素深度缓冲（`Scene::set_depth_buffer` + `Canvas::fill_contours_depth`）与 `Polyhedron3D::set_auto_orient` 非凸网格支持，`test_new_features` 增至 455 checks、ctest 6/6。

* **P3-2 OpenGL / Skia 后端**：已抽 `ICanvas` 接口（`include/mathanim/icanvas.hpp`，2026-12-27）；仍缺 `MATHANIM_RENDER_BACKEND=software|skia|gl` 选项与真实 GL/Skia 后端实现（独立 TU 编译 + 三后端视觉一致性对比）。
* **P2-2 的 GSUB / GPOS / OpenType MATH 表**：✅ GSUB（'liga'/'rlig' 连字，含 Extension type 7）与 GPOS（'kern' PairPos Format 1/2，含 Extension type 9 + 旧式 kern 表兜底）已实现（2027-01-01），用 Windows 系统字体验证（Times AV = -264/2048 与 fontTools 一致）；OpenType MATH 表仍未做（自带 KaTeX 字体子集不含这些表）。
* **P0-1 / P3-1 的实机验证**：SDL2 窗口与 macOS 构建需要在有对应环境的机器或 GitHub Actions 上跑一遍。

## 建议执行顺序

1. ~~**P0-1 / P1-2 / P1-3 / P1-4 / P1-5 / P2-1 / P2-3 / P3-1 / P3-3 / P3-4**~~ ✅ 已完成（2026-12-26 第二轮）。
2. **剩余**：P3-2 剩余部分（`MATHANIM_RENDER_BACKEND` 选项 + OpenGL/Skia 后端实现，`ICanvas` 接口已抽好）；P2-2 的 GSUB/GPOS/MATH 表解析；在有 SDL2 / macOS 的环境实机验证 P0-1 / P3-1。
3. **发布状态（2026-12-31）**：Release `v0.1.0` 已换上含本轮新增能力的新 MSI 与 Linux TGZ/DEB（另附 `SHA256SUMS.linux`）；本地 `dist/` 已同步；清理后重建 `ctest` 6/6 通过。

每完成一项，请勾选对应 `- [ ]` 并在 `tests/` 补上验收断言；`ctest --test-dir build --output-on-failure` 全绿后再进入下一项。
