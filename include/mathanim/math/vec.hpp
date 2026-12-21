#pragma once

#include <algorithm>
#include <cmath>

// ---------------------------------------------------------------------------
// 模板数学库（header-only —— 方案 §2.3：模板天然适合内联，用户直接 include）
// ---------------------------------------------------------------------------

namespace mathanim {

/// π 常量（严格 C++17 下 M_PI 不可移植）
inline constexpr double PI = 3.14159265358979323846;

/// 二维向量模板
template <typename T>
struct Vec2T {
    T x{};
    T y{};

    constexpr Vec2T() = default;
    constexpr Vec2T(T x_, T y_) : x(x_), y(y_) {}

    constexpr Vec2T operator+(const Vec2T& o) const { return Vec2T(x + o.x, y + o.y); }
    constexpr Vec2T operator-(const Vec2T& o) const { return Vec2T(x - o.x, y - o.y); }
    constexpr Vec2T operator-() const { return Vec2T(-x, -y); }
    constexpr Vec2T operator*(T s) const { return Vec2T(x * s, y * s); }
    constexpr Vec2T operator*(const Vec2T& o) const { return Vec2T(x * o.x, y * o.y); }
    constexpr Vec2T operator/(T s) const { return Vec2T(x / s, y / s); }
    constexpr Vec2T& operator+=(const Vec2T& o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2T& operator-=(const Vec2T& o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2T& operator*=(T s) { x *= s; y *= s; return *this; }
    constexpr Vec2T& operator/=(T s) { x /= s; y /= s; return *this; }

    constexpr bool operator==(const Vec2T& o) const { return x == o.x && y == o.y; }
    constexpr bool operator!=(const Vec2T& o) const { return !(*this == o); }

    constexpr T dot(const Vec2T& o) const { return x * o.x + y * o.y; }
    constexpr T cross(const Vec2T& o) const { return x * o.y - y * o.x; }

    T length_squared() const { return x * x + y * y; }
    T length() const { return std::sqrt(length_squared()); }

    Vec2T normalized() const {
        const T len = length();
        if (len == T(0)) return Vec2T();
        return Vec2T(x / len, y / len);
    }

    /// 绕原点旋转 angle 弧度
    Vec2T rotated(T angle) const {
        const T c = std::cos(angle), s = std::sin(angle);
        return Vec2T(x * c - y * s, x * s + y * c);
    }

    /// 逆时针 90°
    Vec2T perp() const { return Vec2T(-y, x); }

    static constexpr Vec2T zero() { return Vec2T(T(0), T(0)); }
};

template <typename T>
constexpr Vec2T<T> operator*(T s, const Vec2T<T>& v) {
    return Vec2T<T>(v.x * s, v.y * s);
}

template <typename T>
constexpr Vec2T<T> lerp_vec(const Vec2T<T>& a, const Vec2T<T>& b, T t) {
    return Vec2T<T>(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

using Vec2f = Vec2T<float>;
using Vec2d = Vec2T<double>;

// 数学动画里统一使用 float（与像素坐标一致），模板保留是为了可扩展性。
using Vec2 = Vec2f;

/// Manim 风格的方向常量：`dot.move_to(LEFT * 2 + UP)`
inline constexpr Vec2 ORIGIN{0.0f, 0.0f};
inline constexpr Vec2 UP{0.0f, 1.0f};
inline constexpr Vec2 DOWN{0.0f, -1.0f};
inline constexpr Vec2 LEFT{-1.0f, 0.0f};
inline constexpr Vec2 RIGHT{1.0f, 0.0f};

/// Manim 风格的角度常量：`TAU = 2π`、`DEGREES = π/180`（写 `90 * DEGREES`）
inline constexpr float TAU = static_cast<float>(PI) * 2.0f;
inline constexpr float DEGREES = static_cast<float>(PI) / 180.0f;

/// 标量线性插值
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

/// 向量线性插值
inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) { return lerp_vec(a, b, t); }

/// 三维向量模板
template <typename T>
struct Vec3T {
    T x{};
    T y{};
    T z{};

    constexpr Vec3T() = default;
    constexpr Vec3T(T x_, T y_, T z_ = T(0)) : x(x_), y(y_), z(z_) {}

    constexpr Vec3T operator+(const Vec3T& o) const { return Vec3T(x + o.x, y + o.y, z + o.z); }
    constexpr Vec3T operator-(const Vec3T& o) const { return Vec3T(x - o.x, y - o.y, z - o.z); }
    constexpr Vec3T operator*(T s) const { return Vec3T(x * s, y * s, z * s); }
    constexpr Vec3T& operator+=(const Vec3T& o) { x += o.x; y += o.y; z += o.z; return *this; }

    constexpr Vec3T operator/(T s) const { return Vec3T(x / s, y / s, z / s); }

    constexpr T dot(const Vec3T& o) const { return x * o.x + y * o.y + z * o.z; }
    T length() const { return std::sqrt(x * x + y * y + z * z); }
    /// 右手系叉积（注意 z 向上的数学坐标系自然也适用）
    constexpr Vec3T cross(const Vec3T& o) const {
        return Vec3T(y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x);
    }
    Vec3T normalized() const {
        const T len = length();
        return len > T(1e-9) ? (*this) / len : Vec3T{};
    }
};

using Vec3f = Vec3T<float>;
using Vec3d = Vec3T<double>;
using Vec3 = Vec3f;  // 和 Vec2 一样默认单精度

}  // namespace mathanim
