#pragma once

#include <cmath>
#include <cstdint>

#include "mathanim/export.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 颜色：RGBA，各通道 0~1。
// ---------------------------------------------------------------------------
struct MATHANIM_API Color {
    float r{1.0f};
    float g{1.0f};
    float b{1.0f};
    float a{1.0f};

    constexpr Color() = default;
    constexpr Color(float r_, float g_, float b_, float a_ = 1.0f)
        : r(r_), g(g_), b(b_), a(a_) {}

    static constexpr Color rgb(float r_, float g_, float b_) { return Color(r_, g_, b_, 1.0f); }
    static constexpr Color rgba(float r_, float g_, float b_, float a_) {
        return Color(r_, g_, b_, a_);
    }
    static Color hex(std::uint32_t v, float a_ = 1.0f) {
        return Color(static_cast<float>((v >> 16) & 0xFF) / 255.0f,
                     static_cast<float>((v >> 8) & 0xFF) / 255.0f,
                     static_cast<float>(v & 0xFF) / 255.0f, a_);
    }
    static Color from_bytes(std::uint8_t r_, std::uint8_t g_, std::uint8_t b_,
                            std::uint8_t a_ = 255) {
        return Color(r_ / 255.0f, g_ / 255.0f, b_ / 255.0f, a_ / 255.0f);
    }

    constexpr bool operator==(const Color& o) const {
        return r == o.r && g == o.g && b == o.b && a == o.a;
    }
    constexpr bool operator!=(const Color& o) const { return !(*this == o); }
};

constexpr Color WHITE{1.0f, 1.0f, 1.0f, 1.0f};
constexpr Color BLACK{0.0f, 0.0f, 0.0f, 1.0f};
constexpr Color RED{0.86f, 0.18f, 0.18f, 1.0f};
constexpr Color GREEN{0.16f, 0.72f, 0.28f, 1.0f};
constexpr Color BLUE{0.18f, 0.36f, 0.86f, 1.0f};
constexpr Color YELLOW{0.95f, 0.84f, 0.16f, 1.0f};
constexpr Color ORANGE{0.95f, 0.55f, 0.10f, 1.0f};
constexpr Color PURPLE{0.50f, 0.28f, 0.82f, 1.0f};
constexpr Color CYAN{0.20f, 0.80f, 0.85f, 1.0f};
constexpr Color GREY{0.50f, 0.50f, 0.50f, 1.0f};
constexpr Color DARK_GREY{0.25f, 0.25f, 0.25f, 1.0f};
constexpr Color TRANSPARENT{0.0f, 0.0f, 0.0f, 0.0f};

inline Color lerp_color(const Color& x, const Color& y, float t) {
    return Color(x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t,
                 x.a + (y.a - x.a) * t);
}

}  // namespace mathanim
