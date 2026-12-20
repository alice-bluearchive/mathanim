#pragma once

#include <array>
#include <cmath>
#include <cstddef>

#include "mathanim/math/vec.hpp"

// ---------------------------------------------------------------------------
// 4x4 矩阵（列主序，和 OpenGL 一致），header-only。
// 阶段 1 验收要求：矩阵乘法顺序、逆矩阵必须用 numpy 对照验证。
// ---------------------------------------------------------------------------

namespace mathanim {

template <typename T>
struct Mat4 {
    // m[row][col]，row-major 语义，存储顺序同样是 row-major（方便人读）。
    std::array<T, 16> m{};

    constexpr Mat4() = default;

    static Mat4 identity() {
        Mat4 r;
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = T(1);
        return r;
    }

    static Mat4 translation(T x, T y, T z = T(0)) {
        Mat4 r = identity();
        r.m[3] = x;
        r.m[7] = y;
        r.m[11] = z;
        return r;
    }

    static Mat4 scale(T sx, T sy, T sz = T(1)) {
        Mat4 r = identity();
        r.m[0] = sx;
        r.m[5] = sy;
        r.m[10] = sz;
        return r;
    }

    static Mat4 rotation_z(T angle) {
        Mat4 r = identity();
        const T c = std::cos(angle), s = std::sin(angle);
        r.m[0] = c;
        r.m[1] = -s;
        r.m[4] = s;
        r.m[5] = c;
        return r;
    }

    static Mat4 rotation_x(T angle) {
        Mat4 r = identity();
        const T c = std::cos(angle), s = std::sin(angle);
        r.m[5] = c;
        r.m[6] = -s;
        r.m[9] = s;
        r.m[10] = c;
        return r;
    }

    static Mat4 rotation_y(T angle) {
        Mat4 r = identity();
        const T c = std::cos(angle), s = std::sin(angle);
        r.m[2] = c;
        r.m[3] = s;
        r.m[6] = -s;
        r.m[7] = c;
        return r;
    }

    /// 观察矩阵（右手系，相机沿 -z 看；z 向上的世界用 up=(0,0,1) 即可）
    static Mat4 look_at(const Vec3T<T>& eye, const Vec3T<T>& target, const Vec3T<T>& up) {
        const Vec3T<T> f = (target - eye).normalized();
        const Vec3T<T> s = f.cross(up).normalized();
        const Vec3T<T> u = s.cross(f);
        Mat4 r = identity();
        r.m[0] = s.x;  r.m[1] = s.y;  r.m[2] = s.z;  r.m[3] = -s.dot(eye);
        r.m[4] = u.x;  r.m[5] = u.y;  r.m[6] = u.z;  r.m[7] = -u.dot(eye);
        r.m[8] = -f.x; r.m[9] = -f.y; r.m[10] = -f.z; r.m[11] = f.dot(eye);
        return r;
    }

    /// 透视投影矩阵（fov_y 为垂直视场角，弧度；OpenGL 约定 NDC z ∈ [-1,1]）
    static Mat4 perspective(T fov_y, T aspect, T near, T far) {
        const T f = T(1) / std::tan(fov_y * T(0.5));
        Mat4 r{};
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (far + near) / (near - far);
        r.m[11] = T(2) * far * near / (near - far);
        r.m[14] = T(-1);
        return r;
    }

    T& at(std::size_t row, std::size_t col) { return m[row * 4 + col]; }
    const T& at(std::size_t row, std::size_t col) const { return m[row * 4 + col]; }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (std::size_t i = 0; i < 4; ++i) {
            for (std::size_t j = 0; j < 4; ++j) {
                T sum = T(0);
                for (std::size_t k = 0; k < 4; ++k) {
                    sum += at(i, k) * o.at(k, j);
                }
                r.at(i, j) = sum;
            }
        }
        return r;
    }

    Vec3T<T> transform_point(const Vec3T<T>& p) const {
        const T x = at(0, 0) * p.x + at(0, 1) * p.y + at(0, 2) * p.z + at(0, 3);
        const T y = at(1, 0) * p.x + at(1, 1) * p.y + at(1, 2) * p.z + at(1, 3);
        const T z = at(2, 0) * p.x + at(2, 1) * p.y + at(2, 2) * p.z + at(2, 3);
        const T w = at(3, 0) * p.x + at(3, 1) * p.y + at(3, 2) * p.z + at(3, 3);
        if (w != T(1) && w != T(0)) {
            return Vec3T<T>(x / w, y / w, z / w);
        }
        return Vec3T<T>(x, y, z);
    }

    Vec2T<T> transform_point(const Vec2T<T>& p) const {
        const Vec3T<T> r = transform_point(Vec3T<T>(p.x, p.y, T(0)));
        return Vec2T<T>(r.x, r.y);
    }

    /// 高斯-约当消元求逆；奇异矩阵返回 identity()。
    Mat4 inverse() const {
        Mat4 a = *this;
        Mat4 inv = Mat4::identity();
        for (std::size_t col = 0; col < 4; ++col) {
            // 找主元
            std::size_t pivot = col;
            T best = std::abs(a.at(col, col));
            for (std::size_t row = col + 1; row < 4; ++row) {
                const T v = std::abs(a.at(row, col));
                if (v > best) {
                    best = v;
                    pivot = row;
                }
            }
            if (best == T(0)) return Mat4::identity();  // 奇异
            if (pivot != col) {
                for (std::size_t k = 0; k < 4; ++k) {
                    std::swap(a.at(col, k), a.at(pivot, k));
                    std::swap(inv.at(col, k), inv.at(pivot, k));
                }
            }
            const T d = a.at(col, col);
            for (std::size_t k = 0; k < 4; ++k) {
                a.at(col, k) /= d;
                inv.at(col, k) /= d;
            }
            for (std::size_t row = 0; row < 4; ++row) {
                if (row == col) continue;
                const T f = a.at(row, col);
                if (f == T(0)) continue;
                for (std::size_t k = 0; k < 4; ++k) {
                    a.at(row, k) -= f * a.at(col, k);
                    inv.at(row, k) -= f * inv.at(col, k);
                }
            }
        }
        return inv;
    }

    /// 2D 仿射变换封装（左上 3x3 部分）
    Vec2T<T> apply_2d(const Vec2T<T>& p) const {
        const T x = at(0, 0) * p.x + at(0, 1) * p.y + at(0, 3);
        const T y = at(1, 0) * p.x + at(1, 1) * p.y + at(1, 3);
        return Vec2T<T>(x, y);
    }
};

using Mat4f = Mat4<float>;
using Mat4d = Mat4<double>;

}  // namespace mathanim
