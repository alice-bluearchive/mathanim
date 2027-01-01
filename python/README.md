# mathanim Python / Jupyter 绑定

零第三方依赖的 C ABI（`include/mathanim/capi.h`）+ `ctypes` 封装。
先构建 C++ 共享库（`mathanim.dll` / `libmathanim.so` / `libmathanim.dylib`）：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
pip install .                 # 或 PYTHONPATH=python 直接使用
```

Python 会自动在 `build/`、包目录、`MATHANIM_LIB_DIR`、`MATHANIM_LIB` 中找共享库，
并注册 `build/fonts` 作为字体目录。正式安装后如库不在默认位置，可设置：

```bash
export MATHANIM_LIB=/path/to/libmathanim.so
```

## 基本用法

```python
from mathanim import Scene, Create, FadeIn, Shift

s = Scene(854, 480, 30).set_background("black")
c = s.circle(x=-2, y=0, radius=1.0, color="blue")
t = s.math(r"E = mc^2", x=1.5, y=0, font_size=1.2, color="yellow")
s.play(Create(c, 1.0))
s.play(FadeIn(t, 0.6))
s.play(Shift(c, 1.0, 0.0, 0.8))
s.render("out/demo.mp4")          # 需要 ffmpeg；也可导出 .apng / .gif / .png
s.render_frame("out/frame.png", -1)  # 最后一帧 PNG
s.close()
```

对象的构造参数：

- `Scene(width=854, height=480, fps=30)`，`set_background(color)`、`set_camera(x, y, world_width)`
- `circle(x, y, radius, color)` / `square` / `rectangle` / `dot` / `triangle`
- `line(x1, y1, x2, y2, color, stroke_width)` / `arrow(...)`
- `text(content, x, y, font_size, color)` / `math(latex, x, y, font_size, color)`
- 动画：`Create` / `Write` / `FadeIn` / `FadeOut` / `GrowFromCenter` /
  `Shift(obj, dx, dy, duration)` / `Rotate(obj, degrees, duration)` / `Scale(obj, factor, duration)`
- 音频：`s.add_sine_wave(freq, start_time, duration, volume)`，`s.render_audio("out/a.wav")`
- 颜色：命名颜色（`red`/`blue`/`yellow`…）、`#RRGGBB`、`#RRGGBBAA`、`(r,g,b)` 或 `(r,g,b,a)`（0–1）
- 图像 / SVG：`s.image("photo.png", x, y, width=2.0)`、`s.svg("logo.svg", x, y, height=1.2)`
- 流线：`s.stream_lines(a=0, b=-1, c=1, d=0, x_range=(-2,2), y_range=(-2,2), color="cyan", color_by_magnitude=True)`
  表示线性向量场 `F(x,y) = (a*x + b*y, c*x + d*y)`（旋转场默认 `(0,-1,1,0)`）
- 分屏视口：`s.add_viewport(x, y, w, h, camera=(cx, cy, world_width), objects=[obj, ...], background="black", border="white", border_width=1.5)`，
  `s.clear_viewports()`
- 3D：`s.set_view3d(yaw=45, pitch=25, distance=10)` 设置场景视角（返回 `View3D`，后续 3D 方法缺省复用）；
  `s.axes3d(length, grid_n, grid_step, color)`、`s.space_curve(f, t0, t1, samples, color, width)`
  （`f(t) -> (x,y,z)`，渲染期间会被再次调用）、`s.surface3d(f, u0, u1, nu, v0, v1, nv, fill_mode="solid|translucent|wireframe|solid_wireframe", shading=True, cull_backface=...)`、
  `s.polyhedron3d(vertices, faces)`、`s.sphere(center, radius)`、`s.arrow3d(start, end)`、`s.label3d(text, pos)`、
  `s.orbit(objects, to_yaw, to_pitch, duration)` 环绕视角

```python
# 示例：3D 马鞍面 + 四面体 + 环绕视角
import math
with Scene(640, 360, 30) as s:
    s.set_view3d(yaw=45, pitch=25, distance=10)
    axes = s.axes3d(length=2.4, grid_n=8, grid_step=0.5, color=(0.7, 0.7, 0.7, 1.0))
    surf = s.surface3d(lambda u, v: (u, v, 0.35*(u*u - v*v)), -2, 2, 14, -2, 2, 14,
                       color="#3d6fd6", fill_mode="translucent")
    tetra = s.polyhedron3d([(0,0,1.2),(1.06,0,-0.4),(-0.53,0.92,-0.4),(-0.53,-0.92,-0.4)],
                           [[0,1,2],[0,2,3],[0,3,1],[1,3,2]], color="#e04646")
    s.play(FadeIn(axes, 0.5))
    s.orbit([axes, surf, tetra], 110.0, 35.0, 2.0)
    s.render("out/orbit.mp4")
```

```python
# 示例：位图 + SVG + 流线 + 分屏
with Scene(640, 360, 30) as s:
    dot = s.circle(-3, 0.5, 0.6, color="blue")
    img = s.image("out/dot.png", -1.0, -0.8, width=0.8)
    logo = s.svg("logo.svg", 0.0, 0.0, height=1.0)
    flow = s.stream_lines(0, -1, 1, 0, color_by_magnitude=True)
    s.add_viewport(0, 0, 180, 140, camera=(0, 0, 5.0), objects=[dot, logo],
                   background=(0, 0, 0.1, 1), border="white", border_width=1.5)
    s.render_frame("out/split.png", 0.0)
```

## Jupyter `%%manim` magic

```python
%load_ext mathanim.magic
```

```python
%%manim -ql -s
s = Scene()
c = s.circle(color="blue")
s.play(Create(c, 1.0))
```

- `-ql/-qm/-qh/-qk`：画质预设（854×480@15 / 1280×720@30 / 1920×1080@60 / 3840×2160@60）
- `-s`：保存并显示最后一帧 PNG（默认 `media/images/manim_cell.png`）
- `-o path`：指定输出路径（视频按扩展名，`-s` 时为图片）
- `--format png`：强制最后一帧 PNG

不带 `-s/-o` 时默认渲染 `media/videos/manim_cell.mp4`；环境没有 ffmpeg 时自动退化为
最后一帧 PNG 并在 notebook 中显示。

> 说明：`Scene.play(a, b)` 目前按顺序调用 C API 逐个加入时间轴（不是并行）；
> 如需并行或更复杂的组合动画，可直接使用 C++ API 或通过 C ABI 扩展。
