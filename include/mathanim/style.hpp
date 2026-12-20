#pragma once

#include "mathanim/color.hpp"
#include "mathanim/export.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 显示方式（主题预设）
//
// 把"背景 + 前景 / 注释 / 强调 / 次强调 / 网格 / 面网格线"打包成一套配色，
// 用户用 DisplayMode 选预设，或者直接拿 Theme 的字段给对象/场景上色：
//
//   const Theme theme = Theme::for_mode(DisplayMode::Light);
//   scene.set_background(theme.background);
//   auto title = make_text("标题", TextStyle::title().with_color(theme.foreground), fonts);
//   auto tone  = make_surface3d(..., theme.accent, ...);
//
// 这是纯数据（header-only），不依赖 Scene / 文字 / 3D 对象。
// ---------------------------------------------------------------------------

/// 显示方式：内置的三种视觉预设
enum class DisplayMode {
    Dark,       ///< 暗底亮字（默认，适合视频/演示）
    Light,      ///< 暖纸白底 + 深色字（适合讲义、论文插图、打印）
    Blueprint,  ///< 蓝图：深蓝底 + 青色强调 + 浅色字
};

/// 一套显示配色
struct MATHANIM_API Theme {
    Color background{BLACK};      ///< 画布背景
    Color foreground{WHITE};      ///< 标题 / 正文
    Color muted{GREY};            ///< 注释 / 次要文字
    Color accent{0.36f, 0.55f, 0.94f, 1.0f};   ///< 强调色（第一个曲面等）
    Color secondary{0.95f, 0.65f, 0.25f, 1.0f}; ///< 次强调色（第二个曲面等）
    Color grid{0.16f, 0.18f, 0.22f, 1.0f};     ///< 坐标网格 / 辅助线
    Color edge{1.0f, 1.0f, 1.0f, 0.22f};       ///< 3D 曲面的面网格线

    static Theme dark() {
        Theme t;
        t.background = BLACK;
        t.foreground = WHITE;
        t.muted = Color::hex(0x9aa3af);
        t.accent = Color::hex(0x5b8def);
        t.secondary = Color::hex(0xf2a541);
        t.grid = Color::hex(0x2a2f3a);
        t.edge = Color{1.0f, 1.0f, 1.0f, 0.22f};
        return t;
    }

    static Theme light() {
        Theme t;
        t.background = Color::hex(0xf5f2ea);        // 暖纸白
        t.foreground = Color::hex(0x1d2433);
        t.muted = Color::hex(0x5c6470);
        t.accent = Color::hex(0x2563eb);
        t.secondary = Color::hex(0xc9781a);
        t.grid = Color::hex(0xd4cfc2);
        t.edge = Color::hex(0x1d2433, 0.28f);
        return t;
    }

    static Theme blueprint() {
        Theme t;
        t.background = Color::hex(0x0b2545);        // 深蓝
        t.foreground = Color::hex(0xe8f4ff);
        t.muted = Color::hex(0x8fb8dd);
        t.accent = Color::hex(0x4fd1ff);
        t.secondary = Color::hex(0xffd166);
        t.grid = Color::hex(0x1d4b7a);
        t.edge = Color{0.75f, 0.92f, 1.0f, 0.28f};
        return t;
    }

    static Theme for_mode(DisplayMode mode) {
        switch (mode) {
            case DisplayMode::Light:
                return light();
            case DisplayMode::Blueprint:
                return blueprint();
            case DisplayMode::Dark:
            default:
                return dark();
        }
    }
};

}  // namespace mathanim
