"""mathanim Python bindings (ctypes over the C ABI).

Examples
--------
>>> from mathanim import Scene, Create
>>> s = Scene(640, 360, 30)
>>> c = s.circle(x=0, y=0, radius=1, color="blue")
>>> s.play(Create(c, 1.0))
>>> s.render_frame("frame.png", 0.5)  # doctest: +SKIP

The compiled shared library is located via ``MATHANIM_LIB`` (full path) or
``MATHANIM_LIB_DIR`` (directory), then next to this package, then in a
``build/`` directory of the source tree.  Build it with CMake first::

    cmake -S . -B build && cmake --build build
    pip install .
"""

from __future__ import annotations

import ctypes
import ctypes.util
import os
import sys
from pathlib import Path
from typing import Iterable, Sequence, Tuple

__version__ = "0.1.0"
__all__ = [
    "Scene",
    "Mobject",
    "Create",
    "Write",
    "FadeIn",
    "FadeOut",
    "GrowFromCenter",
    "Shift",
    "Rotate",
    "Scale",
    "Animation",
    "Color",
]

Color = Tuple[float, float, float, float]

# ---------------------------------------------------------------------------
# Library loading
# ---------------------------------------------------------------------------


def _lib_filenames() -> list[str]:
    if sys.platform.startswith("win"):
        return ["mathanim.dll", "libmathanim.dll"]
    if sys.platform == "darwin":
        return ["libmathanim.dylib", "libmathanim.0.1.0.dylib"]
    return ["libmathanim.so", "libmathanim.so.0.1.0", "libmathanim.so.0.1"]


def _library_candidates() -> list[Path]:
    names = _lib_filenames()
    out: list[Path] = []

    explicit = os.environ.get("MATHANIM_LIB")
    if explicit:
        out.append(Path(explicit))

    lib_dir = os.environ.get("MATHANIM_LIB_DIR")
    if lib_dir:
        for name in names:
            out.append(Path(lib_dir) / name)

    here = Path(__file__).resolve().parent
    for base in [here, here.parent, here.parent.parent]:
        for name in names:
            out.append(base / name)
    # 源码树 / 当前目录下的 build 产物
    roots = [here.parent.parent, Path.cwd()]
    for root in roots:
        for name in names:
            out.append(root / "build" / name)
        for name in names:
            out.append(root / "dist" / name)
    return out


_dll_dir_handles: list = []


def _prepare_windows_dll_search() -> None:
    """Make MinGW runtime DLLs (libstdc++-6.dll etc.) discoverable on Windows."""
    if not sys.platform.startswith("win"):
        return
    import shutil

    dirs: list[Path] = []
    for env_name in ("MATHANIM_MINGW_BIN", "MINGW_BIN"):
        value = os.environ.get(env_name)
        if value:
            dirs.append(Path(value))
    for tool in ("g++", "gcc"):
        found = shutil.which(tool)
        if found:
            dirs.append(Path(found).resolve().parent)
    dirs.extend(
        [
            Path("D:/mingw64/bin"),
            Path("C:/msys64/mingw64/bin"),
            Path("C:/msys64/ucrt64/bin"),
            Path("C:/mingw64/bin"),
            Path("C:/TDM-GCC-64/bin"),
        ]
    )
    path_entries = os.environ.get("PATH", "").split(os.pathsep)
    for directory in dirs:
        if not directory.is_dir():
            continue
        try:
            _dll_dir_handles.append(os.add_dll_directory(str(directory)))
        except (AttributeError, OSError):  # pragma: no cover
            pass
        if str(directory) not in path_entries:
            path_entries.insert(0, str(directory))
    os.environ["PATH"] = os.pathsep.join(path_entries)


_prepare_windows_dll_search()


def _load_library() -> ctypes.CDLL:
    errors: list[str] = []
    for path in _library_candidates():
        if not path.is_file():
            continue
        try:
            return ctypes.CDLL(str(path))
        except OSError as exc:  # pragma: no cover - platform specific
            errors.append(f"{path}: {exc}")
    found = ctypes.util.find_library("mathanim")
    if found:
        try:
            return ctypes.CDLL(found)
        except OSError as exc:
            errors.append(f"{found}: {exc}")
    detail = "\n".join(errors) if errors else "no candidate file found"
    raise ImportError(
        "无法加载 mathanim 共享库。请先运行 `cmake -S . -B build && cmake --build build`，"
        "并设置环境变量 MATHANIM_LIB 为 libmathanim 的完整路径。\n" + detail
    )


_lib = _load_library()

# ---------------------------------------------------------------------------
# ctypes signatures
# ---------------------------------------------------------------------------
_c_void_p = ctypes.c_void_p
_c_int = ctypes.c_int
_c_float = ctypes.c_float
_c_double = ctypes.c_double
_c_char_p = ctypes.c_char_p


def _sig(name: str, restype, argtypes: Sequence[object]):
    fn = getattr(_lib, name)
    fn.restype = restype
    fn.argtypes = list(argtypes)
    return fn


_ma_scene_create = _sig("ma_scene_create", _c_void_p, [_c_int, _c_int, _c_int])
_ma_scene_destroy = _sig("ma_scene_destroy", None, [_c_void_p])
_ma_add_font_dir = _sig("ma_add_font_dir", None, [_c_char_p])
_ma_last_error = _sig("ma_last_error", _c_char_p, [])

_ma_scene_set_background = _sig(
    "ma_scene_set_background", None, [_c_void_p, _c_float, _c_float, _c_float, _c_float]
)
_ma_scene_set_camera = _sig(
    "ma_scene_set_camera", None, [_c_void_p, _c_float, _c_float, _c_float]
)

_ma_scene_add_circle = _sig(
    "ma_scene_add_circle",
    _c_int,
    [_c_void_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_square = _sig(
    "ma_scene_add_square",
    _c_int,
    [_c_void_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_rectangle = _sig(
    "ma_scene_add_rectangle",
    _c_int,
    [_c_void_p, _c_float, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_dot = _sig(
    "ma_scene_add_dot",
    _c_int,
    [_c_void_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_line = _sig(
    "ma_scene_add_line",
    _c_int,
    [_c_void_p] + [_c_float] * 4 + [_c_float] * 4 + [_c_float],
)
_ma_scene_add_arrow = _sig(
    "ma_scene_add_arrow",
    _c_int,
    [_c_void_p] + [_c_float] * 4 + [_c_float] * 4 + [_c_float],
)
_ma_scene_add_triangle = _sig(
    "ma_scene_add_triangle",
    _c_int,
    [_c_void_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_text = _sig(
    "ma_scene_add_text",
    _c_int,
    [_c_void_p, _c_char_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_ma_scene_add_math = _sig(
    "ma_scene_add_math",
    _c_int,
    [_c_void_p, _c_char_p, _c_float, _c_float, _c_float] + [_c_float] * 4,
)
_int_p = ctypes.POINTER(ctypes.c_int)
_ma_scene_add_image = _sig(
    "ma_scene_add_image",
    _c_int,
    [_c_void_p, _c_char_p, _c_float, _c_float, _c_float],
)
_ma_scene_add_svg = _sig(
    "ma_scene_add_svg",
    _c_int,
    [_c_void_p, _c_char_p, _c_float, _c_float, _c_float],
)
_ma_scene_add_stream_lines = _sig(
    "ma_scene_add_stream_lines",
    _c_int,
    [_c_void_p]
    + [_c_float] * 6
    + [_c_double] * 4
    + [_c_int] * 2
    + [_c_double] * 2
    + [_c_float] * 5
    + [_c_int]
    + [_c_float] * 4,
)
_ma_scene_add_viewport = _sig(
    "ma_scene_add_viewport",
    _c_int,
    [_c_void_p, _c_int, _c_int, _c_int, _c_int, _c_float, _c_float, _c_float, _int_p, _c_int]
    + [_c_float] * 9,
)
_ma_scene_clear_viewports = _sig("ma_scene_clear_viewports", _c_int, [_c_void_p])

# ---- 3D ----
class View3D(ctypes.Structure):
    """3D 相机视角（球坐标：相机在 target 的 (cos yaw, sin yaw) 方向，z 向上）。"""

    _fields_ = [
        ("target", _c_float * 3),
        ("yaw_deg", _c_float),
        ("pitch_deg", _c_float),
        ("distance", _c_float),
        ("fov_deg", _c_float),
        ("viewport", _c_float * 2),
    ]

    def __init__(self, target=(0.0, 0.0, 0.0), yaw=35.0, pitch=22.0, distance=9.0,
                 fov=38.0, viewport=(10.0, 6.0)):
        super().__init__()
        self.target[0], self.target[1], self.target[2] = (float(v) for v in target)
        self.yaw_deg = float(yaw)
        self.pitch_deg = float(pitch)
        self.distance = float(distance)
        self.fov_deg = float(fov)
        self.viewport[0], self.viewport[1] = (float(v) for v in viewport)


# C 回调：曲线 f(t) -> (x,y,z)；曲面 f(u,v) -> (x,y,z)。
# 注意：传入的 Python 函数必须保持引用存活（渲染期间 C 侧会再次调用）。
CURVE3D_FN = ctypes.CFUNCTYPE(None, _c_double, ctypes.POINTER(_c_float))
SURFACE_FN = ctypes.CFUNCTYPE(None, _c_double, _c_double, ctypes.POINTER(_c_float))


def curve3d_fn(f):
    """把返回 (x, y, z) 的 Python 函数包成 C 回调。"""

    def _wrap(t, out):
        x, y, z = f(t)
        out[0], out[1], out[2] = float(x), float(y), float(z)

    return CURVE3D_FN(_wrap)


def surface3d_fn(f):
    """把返回 (x, y, z) 的 Python 函数 f(u, v) 包成 C 回调。"""

    def _wrap(u, v, out):
        x, y, z = f(u, v)
        out[0], out[1], out[2] = float(x), float(y), float(z)

    return SURFACE_FN(_wrap)


_ma_scene_set_view3d = _sig("ma_scene_set_view3d", _c_int, [_c_void_p, ctypes.POINTER(View3D)])
_ma_scene_add_axes3d = _sig(
    "ma_scene_add_axes3d",
    _c_int,
    [_c_void_p, ctypes.POINTER(View3D), _c_float, _c_int, _c_float] + [_c_float] * 4,
)
_ma_scene_add_space_curve = _sig(
    "ma_scene_add_space_curve",
    _c_int,
    [_c_void_p, CURVE3D_FN, _c_double, _c_double, _c_int, ctypes.POINTER(View3D)] + [_c_float] * 5,
)
_ma_scene_add_surface3d = _sig(
    "ma_scene_add_surface3d",
    _c_int,
    [_c_void_p, SURFACE_FN, _c_double, _c_double, _c_int, _c_double, _c_double, _c_int,
     ctypes.POINTER(View3D)] + [_c_float] * 9 + [_c_int] * 3,
)
_ma_scene_add_polyhedron3d = _sig(
    "ma_scene_add_polyhedron3d",
    _c_int,
    [_c_void_p, ctypes.POINTER(_c_float), _c_int, ctypes.POINTER(_c_int), ctypes.POINTER(_c_int),
     _c_int, ctypes.POINTER(View3D)] + [_c_float] * 9,
)
_ma_scene_add_arrow3d = _sig(
    "ma_scene_add_arrow3d",
    _c_int,
    [_c_void_p] + [_c_float] * 6 + [ctypes.POINTER(View3D)] + [_c_float] * 5,
)
_ma_scene_add_label3d = _sig(
    "ma_scene_add_label3d",
    _c_int,
    [_c_void_p, _c_char_p] + [_c_float] * 3 + [ctypes.POINTER(View3D)] + [_c_float] * 5,
)
_ma_scene_add_sphere = _sig(
    "ma_scene_add_sphere",
    _c_int,
    [_c_void_p] + [_c_float] * 4 + [ctypes.POINTER(View3D)] + [_c_float] * 4 + [_c_int] * 2
    + [_c_float],
)
_ma_scene_play_orbit = _sig(
    "ma_scene_play_orbit",
    _c_int,
    [_c_void_p, _int_p, _c_int, _c_float, _c_float, _c_double],
)
_ma_scene_set_depth_buffer = _sig("ma_scene_set_depth_buffer", _c_int, [_c_void_p, _c_int])

_ma_scene_wait = _sig("ma_scene_wait", None, [_c_void_p, _c_double])
_ma_scene_duration = _sig("ma_scene_duration", _c_double, [_c_void_p])

for _name in ["create", "write", "fade_in", "fade_out", "grow"]:
    globals()[f"_ma_scene_play_{_name}"] = _sig(
        f"ma_scene_play_{_name}", _c_int, [_c_void_p, _c_int, _c_double]
    )
_ma_scene_play_shift = _sig(
    "ma_scene_play_shift", _c_int, [_c_void_p, _c_int, _c_float, _c_float, _c_double]
)
_ma_scene_play_rotate = _sig(
    "ma_scene_play_rotate", _c_int, [_c_void_p, _c_int, _c_float, _c_double]
)
_ma_scene_play_scale = _sig(
    "ma_scene_play_scale", _c_int, [_c_void_p, _c_int, _c_float, _c_double]
)

_ma_scene_add_sine_wave = _sig(
    "ma_scene_add_sine_wave", _c_int, [_c_void_p, _c_double, _c_double, _c_double, _c_double]
)
_ma_scene_render_audio = _sig("ma_scene_render_audio", _c_int, [_c_void_p, _c_char_p])
_ma_scene_render = _sig("ma_scene_render", _c_int, [_c_void_p, _c_char_p])
_ma_scene_render_frame = _sig(
    "ma_scene_render_frame", _c_int, [_c_void_p, _c_char_p, _c_double]
)


def _auto_register_font_dirs() -> None:
    env = os.environ.get("MATHANIM_FONT_DIR")
    if env and Path(env).is_dir():
        _ma_add_font_dir(str(Path(env)).encode("utf-8"))
    here = Path(__file__).resolve().parent
    candidates = [
        here.parent.parent / "build" / "fonts",
        Path.cwd() / "build" / "fonts",
        Path(sys.prefix) / "share" / "mathanim" / "fonts",
        Path("/usr/share/mathanim/fonts"),
        Path("/usr/local/share/mathanim/fonts"),
    ]
    for path in candidates:
        if path.is_dir():
            _ma_add_font_dir(str(path).encode("utf-8"))


_auto_register_font_dirs()

# ---------------------------------------------------------------------------
# Colors
# ---------------------------------------------------------------------------
_NAMED_COLORS: dict[str, Color] = {
    "black": (0.0, 0.0, 0.0, 1.0),
    "white": (1.0, 1.0, 1.0, 1.0),
    "red": (0.85, 0.18, 0.18, 1.0),
    "green": (0.18, 0.75, 0.25, 1.0),
    "blue": (0.20, 0.45, 0.85, 1.0),
    "yellow": (1.0, 0.85, 0.15, 1.0),
    "orange": (1.0, 0.55, 0.1, 1.0),
    "purple": (0.55, 0.25, 0.75, 1.0),
    "cyan": (0.1, 0.8, 0.85, 1.0),
    "teal": (0.1, 0.6, 0.6, 1.0),
    "gray": (0.5, 0.5, 0.5, 1.0),
    "grey": (0.5, 0.5, 0.5, 1.0),
}


def _parse_color(color) -> Color:
    if color is None:
        return (1.0, 1.0, 1.0, 1.0)
    if isinstance(color, str):
        key = color.strip().lower()
        if key in _NAMED_COLORS:
            return _NAMED_COLORS[key]
        if key.startswith("#"):
            h = key[1:]
            if len(h) == 3:
                h = "".join(ch * 2 for ch in h)
            if len(h) == 6:
                return (
                    int(h[0:2], 16) / 255.0,
                    int(h[2:4], 16) / 255.0,
                    int(h[4:6], 16) / 255.0,
                    1.0,
                )
            if len(h) == 8:
                return (
                    int(h[0:2], 16) / 255.0,
                    int(h[2:4], 16) / 255.0,
                    int(h[4:6], 16) / 255.0,
                    int(h[6:8], 16) / 255.0,
                )
        raise ValueError(f"unknown color: {color!r}")
    vals = list(color)
    if len(vals) == 3:
        vals.append(1.0)
    if len(vals) != 4:
        raise ValueError("color must be (r,g,b) or (r,g,b,a)")
    return tuple(float(max(0.0, min(1.0, v))) for v in vals)  # type: ignore[return-value]


def _error_message() -> str:
    raw = _ma_last_error()
    return raw.decode("utf-8", "replace") if raw else "unknown error"


def _encode(text: str) -> bytes:
    return str(text).encode("utf-8")


# ---------------------------------------------------------------------------
# Scene / Mobject / Animation
# ---------------------------------------------------------------------------


class Mobject:
    """Handle to an object already added to a Scene."""

    def __init__(self, scene: "Scene", obj_id: int):
        self.scene = scene
        self.id = obj_id

    def __repr__(self) -> str:
        return f"Mobject(id={self.id})"


class Animation:
    """Description of one animation; pass it to Scene.play()."""

    def __init__(self, kind: str, obj: Mobject, *args):
        self.kind = kind
        self.obj = obj
        self.args = args

    def __repr__(self) -> str:
        return f"{self.__class__.__name__}({self.obj!r}, {self.args!r})"


class Create(Animation):
    def __init__(self, obj: Mobject, duration: float = 1.0):
        super().__init__("create", obj, float(duration))


class Write(Animation):
    def __init__(self, obj: Mobject, duration: float = 1.0):
        super().__init__("write", obj, float(duration))


class FadeIn(Animation):
    def __init__(self, obj: Mobject, duration: float = 1.0):
        super().__init__("fade_in", obj, float(duration))


class FadeOut(Animation):
    def __init__(self, obj: Mobject, duration: float = 1.0):
        super().__init__("fade_out", obj, float(duration))


class GrowFromCenter(Animation):
    def __init__(self, obj: Mobject, duration: float = 1.0):
        super().__init__("grow", obj, float(duration))


class Shift(Animation):
    def __init__(self, obj: Mobject, dx: float, dy: float = 0.0, duration: float = 1.0):
        super().__init__("shift", obj, float(dx), float(dy), float(duration))


class Rotate(Animation):
    def __init__(self, obj: Mobject, degrees: float, duration: float = 1.0):
        super().__init__("rotate", obj, float(degrees), float(duration))


class Scale(Animation):
    def __init__(self, obj: Mobject, factor: float, duration: float = 1.0):
        super().__init__("scale", obj, float(factor), float(duration))


class Scene:
    """A math animation scene backed by the C++ engine."""

    #: 最近创建的 Scene（Jupyter magic 用它找 cell 里的场景）
    last_created: "Scene | None" = None
    #: %%manim 传入的质量预设（width, height, fps）
    _magic_quality: tuple[int, int, int] | None = None

    def __init__(self, width: int | None = None, height: int | None = None, fps: int | None = None):
        if self._magic_quality is not None:
            qw, qh, qf = self._magic_quality
            width = qw if width is None else width
            height = qh if height is None else height
            fps = qf if fps is None else fps
        width = 854 if width is None else int(width)
        height = 480 if height is None else int(height)
        fps = 30 if fps is None else int(fps)
        self._ptr = _ma_scene_create(width, height, fps)
        if not self._ptr:
            raise RuntimeError(_error_message())
        self.width = width
        self.height = height
        self.fps = fps
        self._keepalive: list[object] = []  # 3D C 回调等：防 GC（C 侧渲染期间还会调用）
        self._view3d: View3D | None = None  # 最近一次 set_view3d 的视角
        Scene.last_created = self

    def close(self) -> None:
        ptr = getattr(self, "_ptr", None)
        if ptr:
            _ma_scene_destroy(ptr)
            self._ptr = None
            if Scene.last_created is self:
                Scene.last_created = None

    def __del__(self):  # pragma: no cover - interpreter shutdown ordering
        try:
            self.close()
        except Exception:
            pass

    def __enter__(self) -> "Scene":
        return self

    def __exit__(self, *exc_info) -> None:
        self.close()

    # ---- setup ----
    def set_background(self, color="black") -> "Scene":
        r, g, b, a = _parse_color(color)
        _ma_scene_set_background(self._ptr, r, g, b, a)
        return self

    def set_camera(self, x: float = 0.0, y: float = 0.0, world_width: float = 14.0) -> "Scene":
        _ma_scene_set_camera(self._ptr, float(x), float(y), float(world_width))
        return self

    # ---- object factories ----
    def _check_id(self, obj_id: int, what: str) -> int:
        if obj_id < 0:
            raise RuntimeError(f"cannot add {what}: {_error_message()}")
        return obj_id

    def circle(self, x: float = 0.0, y: float = 0.0, radius: float = 1.0, color="blue") -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_circle(self._ptr, x, y, radius, r, g, b, a)
        return Mobject(self, self._check_id(oid, "circle"))

    def square(self, x: float = 0.0, y: float = 0.0, side: float = 1.5, color="blue") -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_square(self._ptr, x, y, side, r, g, b, a)
        return Mobject(self, self._check_id(oid, "square"))

    def rectangle(
        self, x: float = 0.0, y: float = 0.0, width: float = 2.0, height: float = 1.0,
        color="blue",
    ) -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_rectangle(self._ptr, x, y, width, height, r, g, b, a)
        return Mobject(self, self._check_id(oid, "rectangle"))

    def dot(self, x: float = 0.0, y: float = 0.0, radius: float = 0.1, color="white") -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_dot(self._ptr, x, y, radius, r, g, b, a)
        return Mobject(self, self._check_id(oid, "dot"))

    def line(
        self, x1: float, y1: float, x2: float, y2: float, color="white",
        stroke_width: float = 0.04,
    ) -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_line(self._ptr, x1, y1, x2, y2, r, g, b, a, stroke_width)
        return Mobject(self, self._check_id(oid, "line"))

    def arrow(
        self, x1: float, y1: float, x2: float, y2: float, color="white",
        stroke_width: float = 0.05,
    ) -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_arrow(self._ptr, x1, y1, x2, y2, r, g, b, a, stroke_width)
        return Mobject(self, self._check_id(oid, "arrow"))

    def triangle(self, x: float = 0.0, y: float = 0.0, side: float = 1.5, color="green") -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_triangle(self._ptr, x, y, side, r, g, b, a)
        return Mobject(self, self._check_id(oid, "triangle"))

    def text(
        self, content: str, x: float = 0.0, y: float = 0.0, font_size: float = 1.0,
        color="white",
    ) -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_text(
            self._ptr, _encode(content), x, y, font_size, r, g, b, a
        )
        return Mobject(self, self._check_id(oid, "text"))

    def math(
        self, latex: str, x: float = 0.0, y: float = 0.0, font_size: float = 1.0,
        color="white",
    ) -> Mobject:
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_math(self._ptr, _encode(latex), x, y, font_size, r, g, b, a)
        return Mobject(self, self._check_id(oid, "math"))

    # ---- image / svg / stream lines / viewports ----
    def image(self, path: str, x: float = 0.0, y: float = 0.0,
              width: float | None = None) -> Mobject:
        """Add a PNG image (decoded by the bundled PNG decoder)."""
        w = -1.0 if width is None else float(width)
        oid = _ma_scene_add_image(self._ptr, _encode(path), x, y, w)
        return Mobject(self, self._check_id(oid, "image"))

    def svg(self, path: str, x: float = 0.0, y: float = 0.0,
            height: float | None = None) -> Mobject:
        """Add an SVG vector graphic (scaled to ``height`` world units)."""
        h = -1.0 if height is None else float(height)
        oid = _ma_scene_add_svg(self._ptr, _encode(path), x, y, h)
        return Mobject(self, self._check_id(oid, "svg"))

    def stream_lines(
        self,
        a: float = 0.0, b: float = -1.0, c: float = 1.0, d: float = 0.0,
        x_range: tuple[float, float] = (-2.0, 2.0),
        y_range: tuple[float, float] = (-2.0, 2.0),
        axes_width: float = 6.0, axes_height: float = 6.0,
        x_seeds: int = 10, y_seeds: int = 7,
        max_steps: float = 120, step_size: float = 0.045,
        color="cyan", width: float = 0.025,
        color_by_magnitude: bool = False, color_high="yellow",
    ) -> Mobject:
        """Add RK4 stream lines of the linear field F(x,y) = (a*x+b*y, c*x+d*y)."""
        r, g, bl, al = _parse_color(color)
        hr, hg, hb, ha = _parse_color(color_high)
        oid = _ma_scene_add_stream_lines(
            self._ptr,
            float(x_range[0]), float(x_range[1]), float(y_range[0]), float(y_range[1]),
            float(axes_width), float(axes_height),
            float(a), float(b), float(c), float(d),
            int(x_seeds), int(y_seeds), float(max_steps), float(step_size),
            r, g, bl, al, float(width),
            1 if color_by_magnitude else 0, hr, hg, hb, ha,
        )
        return Mobject(self, self._check_id(oid, "stream_lines"))

    def add_viewport(
        self, x: int, y: int, width: int, height: int,
        camera: Sequence[float] | None = None,
        objects: Iterable[Mobject] = (),
        background="black", border="white", border_width: float = 0.0,
    ) -> "Scene":
        """Add a split-screen viewport (pixel rect + independent camera + objects)."""
        if camera is None:
            cx, cy, cw = 0.0, 0.0, 14.0
        else:
            vals = tuple(float(v) for v in camera)
            if len(vals) == 2:
                cx, cy, cw = vals[0], vals[1], 14.0
            elif len(vals) == 3:
                cx, cy, cw = vals
            else:
                raise ValueError("camera must be (cx, cy) or (cx, cy, world_width)")
        ids: list[int] = []
        for obj in objects:
            if not isinstance(obj, Mobject) or obj.scene is not self:
                raise ValueError("viewport objects must belong to this Scene")
            ids.append(obj.id)
        arr = (ctypes.c_int * len(ids))(*ids) if ids else None
        bg = _parse_color(background)
        bd = _parse_color(border)
        ok = _ma_scene_add_viewport(
            self._ptr, int(x), int(y), int(width), int(height),
            cx, cy, cw, arr, len(ids), *bg, *bd, float(border_width),
        )
        if not ok:
            raise RuntimeError(_error_message())
        return self

    def clear_viewports(self) -> "Scene":
        if not _ma_scene_clear_viewports(self._ptr):
            raise RuntimeError(_error_message())
        return self

    # ---- 3D ----
    def set_view3d(self, view: View3D | None = None, **kw) -> View3D:
        """设置场景级 3D 视角；不传 view 时按关键字参数新建。返回生效的 View3D。"""
        v = view or View3D(**kw)
        if not _ma_scene_set_view3d(self._ptr, ctypes.byref(v)):
            raise RuntimeError(_error_message())
        self._view3d = v
        return v

    def _resolve_view(self, view: View3D | None) -> View3D:
        if view is not None:
            return view
        if getattr(self, "_view3d", None) is not None:
            return self._view3d
        return View3D()

    def axes3d(self, length: float = 2.4, grid_n: int = 0, grid_step: float = 0.5,
               color="white", view: View3D | None = None) -> Mobject:
        """添加 3D 坐标系（可选 xy 网格）。"""
        v = self._resolve_view(view)
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_axes3d(self._ptr, ctypes.byref(v), float(length), int(grid_n),
                                   float(grid_step), r, g, b, a)
        return Mobject(self, self._check_id(oid, "axes3d"))

    def space_curve(self, f, t0: float = 0.0, t1: float = 6.283185307179586,
                    samples: int = 96, color="yellow", width: float = 0.04,
                    view: View3D | None = None) -> Mobject:
        """添加 3D 参数曲线 f(t) -> (x, y, z)；f 在渲染期间会被再次调用。"""
        v = self._resolve_view(view)
        cb = curve3d_fn(f)
        self._keepalive.append(cb)  # 防 GC：C 侧渲染时还会调用
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_space_curve(self._ptr, cb, float(t0), float(t1), int(samples),
                                        ctypes.byref(v), r, g, b, a, float(width))
        return Mobject(self, self._check_id(oid, "space_curve"))

    def surface3d(self, f, u0: float = -1.5, u1: float = 1.5, nu: int = 16,
                  v0: float = -1.5, v1: float = 1.5, nv: int = 16,
                  color="blue", edge_width: float = 0.0, edge_color=None,
                  fill_mode: str = "solid", shading: bool = True,
                  cull_backface: bool = False, view: View3D | None = None) -> Mobject:
        """添加 3D 参数曲面 f(u, v) -> (x, y, z)；fill_mode: solid/translucent/wireframe/solid_wireframe。"""
        v = self._resolve_view(view)
        modes = {"solid": 0, "translucent": 1, "wireframe": 2, "solid_wireframe": 3}
        if fill_mode not in modes:
            raise ValueError(f"fill_mode must be one of {sorted(modes)}")
        cb = surface3d_fn(f)
        self._keepalive.append(cb)
        r, g, b, a = _parse_color(color)
        er, eg, eb, ea = _parse_color(edge_color or (1.0, 1.0, 1.0, 0.35))
        oid = _ma_scene_add_surface3d(
            self._ptr, cb, float(u0), float(u1), int(nu), float(v0), float(v1), int(nv),
            ctypes.byref(v), r, g, b, a, float(edge_width), er, eg, eb, ea,
            modes[fill_mode], 1 if shading else 0, 1 if cull_backface else 0,
        )
        return Mobject(self, self._check_id(oid, "surface3d"))

    def polyhedron3d(self, vertices, faces, color="blue", edge_width: float = 0.012,
                     edge_color=None, view: View3D | None = None) -> Mobject:
        """添加凸多面体：vertices 为 [(x,y,z), ...]；faces 为每面顶点下标列表的列表。"""
        v = self._resolve_view(view)
        flat_v = (ctypes.c_float * (3 * len(vertices)))(
            *[float(c) for p in vertices for c in p])
        sizes = [len(fc) for fc in faces]
        offsets, acc = [], 0
        for n in sizes:
            offsets.append(acc)
            acc += n
        offsets.append(acc)
        flat_f = (ctypes.c_int * acc)(*[int(i) for fc in faces for i in fc])
        off_arr = (ctypes.c_int * len(offsets))(*offsets)
        r, g, b, a = _parse_color(color)
        er, eg, eb, ea = _parse_color(edge_color or (1.0, 1.0, 1.0, 0.35))
        oid = _ma_scene_add_polyhedron3d(
            self._ptr, flat_v, len(vertices), flat_f, off_arr, len(faces),
            ctypes.byref(v), r, g, b, a, float(edge_width), er, eg, eb, ea,
        )
        return Mobject(self, self._check_id(oid, "polyhedron3d"))

    def arrow3d(self, start, end, color="yellow", width: float = 0.04,
                view: View3D | None = None) -> Mobject:
        """添加 3D 箭头（start/end 为 (x, y, z)）。"""
        v = self._resolve_view(view)
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_arrow3d(self._ptr, float(start[0]), float(start[1]), float(start[2]),
                                    float(end[0]), float(end[1]), float(end[2]),
                                    ctypes.byref(v), r, g, b, a, float(width))
        return Mobject(self, self._check_id(oid, "arrow3d"))

    def label3d(self, text: str, pos, color="white", font_size: float = 0.4,
                view: View3D | None = None) -> Mobject:
        """添加 3D 文字标签（贴在 3D 锚点投影位置，随视角自动重投影）。"""
        v = self._resolve_view(view)
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_label3d(self._ptr, _encode(text), float(pos[0]), float(pos[1]),
                                    float(pos[2]), ctypes.byref(v), r, g, b, a,
                                    float(font_size))
        return Mobject(self, self._check_id(oid, "label3d"))

    def sphere(self, center, radius: float, color="blue", nu: int = 28, nv: int = 18,
               edge_width: float = 0.0, view: View3D | None = None) -> Mobject:
        """添加球面（经纬参数化 + Lambert 光照 + 可选背面剔除）。"""
        v = self._resolve_view(view)
        r, g, b, a = _parse_color(color)
        oid = _ma_scene_add_sphere(self._ptr, float(center[0]), float(center[1]),
                                   float(center[2]), float(radius), ctypes.byref(v),
                                   r, g, b, a, int(nu), int(nv), float(edge_width))
        return Mobject(self, self._check_id(oid, "sphere"))

    def set_depth_buffer(self, on: bool = True) -> "Scene":
        """开启 / 关闭 3D 逐像素深度缓冲（相交几何、透明面的精确遮挡）。"""
        if not _ma_scene_set_depth_buffer(self._ptr, 1 if on else 0):
            raise RuntimeError(_error_message())
        return self

    def orbit(self, objects, to_yaw: float, to_pitch: float, duration: float = 1.0) -> "Scene":
        """环绕视角动画：把列出的 3D 对象一起从当前角度转到 (to_yaw, to_pitch)。"""
        ids: list[int] = []
        for obj in objects:
            if not isinstance(obj, Mobject) or obj.scene is not self:
                raise ValueError("orbit objects must belong to this Scene")
            ids.append(obj.id)
        arr = (ctypes.c_int * len(ids))(*ids)
        if not _ma_scene_play_orbit(self._ptr, arr, len(ids), float(to_yaw), float(to_pitch),
                                    float(duration)):
            raise RuntimeError(_error_message())
        return self

    # ---- timeline ----
    def wait(self, seconds: float) -> "Scene":
        _ma_scene_wait(self._ptr, float(seconds))
        return self

    @property
    def duration(self) -> float:
        return float(_ma_scene_duration(self._ptr))

    def play(self, *animations: Animation) -> "Scene":
        if not animations:
            return self
        for anim in animations:
            self._play_one(anim)
        return self

    def _play_one(self, anim: Animation) -> None:
        if not isinstance(anim, Animation):
            raise TypeError(f"expected an Animation, got {type(anim)!r}")
        if anim.obj.scene is not self:
            raise ValueError("animation object belongs to another Scene")
        oid = anim.obj.id
        kind = anim.kind
        args = anim.args
        if kind == "create":
            ok = _ma_scene_play_create(self._ptr, oid, args[0])
        elif kind == "write":
            ok = _ma_scene_play_write(self._ptr, oid, args[0])
        elif kind == "fade_in":
            ok = _ma_scene_play_fade_in(self._ptr, oid, args[0])
        elif kind == "fade_out":
            ok = _ma_scene_play_fade_out(self._ptr, oid, args[0])
        elif kind == "grow":
            ok = _ma_scene_play_grow(self._ptr, oid, args[0])
        elif kind == "shift":
            ok = _ma_scene_play_shift(self._ptr, oid, args[0], args[1], args[2])
        elif kind == "rotate":
            ok = _ma_scene_play_rotate(self._ptr, oid, args[0], args[1])
        elif kind == "scale":
            ok = _ma_scene_play_scale(self._ptr, oid, args[0], args[1])
        else:
            raise ValueError(f"unknown animation kind: {kind!r}")
        if not ok:
            raise RuntimeError(_error_message())

    # ---- audio ----
    def add_sine_wave(
        self, freq: float, start_time: float = 0.0, duration: float = 1.0, volume: float = 0.5
    ) -> "Scene":
        ok = _ma_scene_add_sine_wave(self._ptr, freq, start_time, duration, volume)
        if not ok:
            raise RuntimeError(_error_message())
        return self

    def render_audio(self, path: str) -> str:
        if not _ma_scene_render_audio(self._ptr, _encode(path)):
            raise RuntimeError(_error_message())
        return path

    # ---- output ----
    def render(self, path: str) -> str:
        if not _ma_scene_render(self._ptr, _encode(path)):
            raise RuntimeError(_error_message())
        return path

    def render_frame(self, path: str, time: float = -1.0) -> str:
        if not _ma_scene_render_frame(self._ptr, _encode(path), float(time)):
            raise RuntimeError(_error_message())
        return path
