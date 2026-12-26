"""IPython / Jupyter ``%%manim`` cell magic.

Usage inside a notebook::

    %load_ext mathanim.magic

    %%manim -ql -s
    s = Scene()
    c = s.circle(color="blue")
    s.play(Create(c, 1.0))

Flags
-----
``-ql / -qm / -qh / -qk`` : quality presets (854x480@15 / 1280x720@30 /
                            1920x1080@60 / 3840x2160@60).
``-s``                    : save & display the last frame as PNG.
``-o PATH``               : output path (video by extension or PNG with -s).
``--format png``          : force PNG output of the last frame.

Without ``-s``/``-o`` the cell renders ``media/videos/manim_cell.mp4``;
if ffmpeg is unavailable it falls back to a last-frame PNG.
"""

from __future__ import annotations

import os
import shlex
from pathlib import Path

from . import (
    Create,
    FadeIn,
    FadeOut,
    GrowFromCenter,
    Mobject,
    Rotate,
    Scale,
    Scene,
    Shift,
    Write,
)

__all__ = ["manim_magic", "run_cell", "load_ipython_extension", "unload_ipython_extension"]

_PRESETS = {
    "-ql": (854, 480, 15),
    "-qm": (1280, 720, 30),
    "-qh": (1920, 1080, 60),
    "-qk": (3840, 2160, 60),
}


class _MagicArgs:
    def __init__(self) -> None:
        self.quality = "-qm"
        self.save_last_frame = False
        self.output: str | None = None
        self.format: str | None = None


def _parse_args(line: str) -> _MagicArgs:
    args = _MagicArgs()
    tokens = shlex.split(line)
    i = 0
    while i < len(tokens):
        tok = tokens[i]
        if tok in _PRESETS:
            args.quality = tok
        elif tok in ("-s", "--save_last_frame", "--save_last_frame_"):
            args.save_last_frame = True
        elif tok in ("-o", "--output_file"):
            i += 1
            if i >= len(tokens):
                raise ValueError(f"{tok} requires a path")
            args.output = tokens[i]
        elif tok.startswith("--output_file="):
            args.output = tok.split("=", 1)[1]
        elif tok == "--format":
            i += 1
            if i >= len(tokens):
                raise ValueError("--format requires a value")
            args.format = tokens[i].lower()
        elif tok.startswith("--format="):
            args.format = tok.split("=", 1)[1].lower()
        elif tok in ("-h", "--help"):
            raise ValueError(
                "%%manim [-ql|-qm|-qh|-qk] [-s] [-o OUTPUT] [--format png|mp4|apng|gif]"
            )
        else:
            raise ValueError(f"unknown %%manim option: {tok}")
        i += 1
    return args


def _namespace() -> dict:
    return {
        "Scene": Scene,
        "Mobject": Mobject,
        "Create": Create,
        "Write": Write,
        "FadeIn": FadeIn,
        "FadeOut": FadeOut,
        "GrowFromCenter": GrowFromCenter,
        "Shift": Shift,
        "Rotate": Rotate,
        "Scale": Scale,
    }


def _display_png(path: str, display: bool):
    if not display:
        return path
    try:
        from IPython.display import Image, display as ipy_display
    except Exception:  # pragma: no cover - plain Python
        return path
    return ipy_display(Image(filename=path))


def _find_scene(ns: dict) -> Scene | None:
    for name in ("scene", "s"):
        candidate = ns.get(name)
        if isinstance(candidate, Scene):
            return candidate
    # cell 中可能把场景命名为别的变量：取本次 cell 创建的最新 Scene
    return Scene.last_created


def run_cell(code: str, line: str = "", display: bool = True):
    """Execute one ``%%manim`` cell; returns the produced file path (or display object)."""
    args = _parse_args(line)
    quality = _PRESETS[args.quality]
    ns = _namespace()
    old_quality = Scene._magic_quality
    old_last = Scene.last_created
    Scene._magic_quality = quality
    Scene.last_created = None
    try:
        exec(compile(code, "<%%manim>", "exec"), ns)
        scene = _find_scene(ns)
        if scene is None:
            raise RuntimeError("%%manim cell did not create a Scene instance")
        scene._magic_quality = None

        save_png = args.save_last_frame or args.format == "png"
        if args.format == "png":
            save_png = True
        if save_png:
            out = args.output or str(Path("media") / "images" / "manim_cell.png")
            Path(out).parent.mkdir(parents=True, exist_ok=True)
            scene.render_frame(out, -1.0)
            return _display_png(out, display)

        out = args.output or str(Path("media") / "videos" / "manim_cell.mp4")
        if args.format and not out.lower().endswith("." + args.format):
            out = out + "." + args.format
        Path(out).parent.mkdir(parents=True, exist_ok=True)
        try:
            scene.render(out)
            return out
        except RuntimeError as exc:
            # 没装 ffmpeg 或格式不支持时退化为最后一帧 PNG，保证 notebook 里能看到结果
            fallback = str(Path(out).with_suffix(".png"))
            if fallback == out and not out.lower().endswith(".png"):
                fallback = str(Path(out).with_name(Path(out).stem + ".png"))
            Path(fallback).parent.mkdir(parents=True, exist_ok=True)
            scene.render_frame(fallback, -1.0)
            if display:
                print(f"[mathanim] {exc}; saved last frame instead: {fallback}")
            return _display_png(fallback, display)
    finally:
        Scene._magic_quality = old_quality
        Scene.last_created = old_last


def manim_magic(line: str, cell: str):
    """IPython cell magic implementation (also callable as a normal function)."""
    try:
        from IPython import get_ipython
    except Exception:  # pragma: no cover
        get_ipython = None  # type: ignore[assignment]
    shell = get_ipython() if get_ipython else None
    return run_cell(cell, line, display=shell is not None)


def load_ipython_extension(ipython) -> None:
    ipython.register_magic_function(manim_magic, magic_kind="cell", magic_name="manim")


def unload_ipython_extension(ipython) -> None:  # pragma: no cover - compatibility hook
    try:
        ipython.magics_manager.registry["ManimMagics"]
    except Exception:
        pass
