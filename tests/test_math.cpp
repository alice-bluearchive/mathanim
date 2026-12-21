// ---------------------------------------------------------------------------
// 数学库单元测试
//
// 矩阵逆的参考值由 Python 的 fractions 精确求解生成（tools/gen_math_reference.py），
// 并与 numpy 的结果对拍过；这里验证 C++ 实现与之一致。
// ---------------------------------------------------------------------------
#include <cmath>

#include <mathanim/mathanim.hpp>

#include "test_util.hpp"

using namespace mathanim;

namespace {

Mat4f make_test_matrix() {
    Mat4f m;
    const float rows[4][4] = {{2, 1, 0, 3}, {1, 4, 2, 0}, {0, 2, 5, 1}, {1, 0, 1, 2}};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            m.at(r, c) = rows[r][c];
        }
    }
    return m;
}

void test_vec2() {
    std::printf("[vec2]\n");

    const Vec2 v34{3.0f, 4.0f};
    const Vec2 v10{1.0f, 0.0f};
    const Vec2 v01{0.0f, 1.0f};
    const Vec2 v12{1.0f, 2.0f};
    const Vec2 v00{0.0f, 0.0f};

    CHECK_NEAR(v34.length(), 5.0, 1e-6);
    CHECK_NEAR(v34.dot(v10), 3.0, 1e-6);
    CHECK_NEAR(v10.cross(v01), 1.0, 1e-6);
    CHECK_NEAR(v10.rotated(static_cast<float>(PI / 2.0)).y, 1.0, 1e-6);
    CHECK_NEAR(v12.normalized().length(), 1.0, 1e-6);
    CHECK_NEAR(v00.normalized().length(), 0.0, 1e-6);

    const Vec2 a{1.0f, 2.0f};
    const Vec2 b{3.0f, 4.0f};
    CHECK_NEAR(lerp(a, b, 0.5).x, 2.0, 1e-6);
    CHECK_NEAR(lerp(a, b, 0.25).y, 2.5, 1e-6);

    // 三维向量
    const Vec3f p3{2.0f, 3.0f, 4.0f};
    CHECK_NEAR(p3.length(), std::sqrt(29.0), 1e-6);
    // 叉积 / 归一化（右手系，z 向上）
    const Vec3 x{1.0f, 0.0f, 0.0f};
    const Vec3 y{0.0f, 1.0f, 0.0f};
    const Vec3 z = x.cross(y);
    CHECK_NEAR(z.x, 0.0, 1e-6);
    CHECK_NEAR(z.y, 0.0, 1e-6);
    CHECK_NEAR(z.z, 1.0, 1e-6);
    const Vec3 n34 = Vec3{3.0f, 4.0f, 0.0f}.normalized();
    const Vec3 n0 = Vec3{0.0f, 0.0f, 0.0f}.normalized();
    CHECK_NEAR(n34.length(), 1.0, 1e-6);
    CHECK_NEAR(n0.length(), 0.0, 1e-6);
    CHECK_NEAR(x.cross(y).dot(x), 0.0, 1e-6);
}

void test_mat4() {
    std::printf("[mat4]\n");

    // 矩阵乘法顺序：A * B 表示先应用 B
    Mat4f t = Mat4f::translation(1.0f, 2.0f, 3.0f);
    Mat4f s = Mat4f::scale(2.0f, 2.0f, 2.0f);
    const Vec3f origin{0.0f, 0.0f, 0.0f};
    const Vec3f moved = (t * s).transform_point(origin);
    CHECK_NEAR(moved.x, 1.0, 1e-6);
    CHECK_NEAR(moved.y, 2.0, 1e-6);
    CHECK_NEAR(moved.z, 3.0, 1e-6);

    // 逆矩阵：与 Python fractions / numpy 的参考值逐项对照
    const Mat4f a = make_test_matrix();
    const Mat4f inv = a.inverse();

    const float expect_inv[4][4] = {
        {-3.111111111f, 1.666666667f, -1.777777778f, 5.555555556f},
        {1.222222222f, -0.333333333f, 0.555555556f, -2.111111111f},
        {-0.888888889f, 0.333333333f, -0.222222222f, 1.444444444f},
        {2.000000000f, -1.000000000f, 1.000000000f, -3.000000000f},
    };
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            CHECK_NEAR(inv.at(r, c), expect_inv[r][c], 1e-5);
        }
    }

    // A * A 的参考值
    const Mat4f prod = a * a;
    const float expect_prod[4][4] = {
        {8.0f, 6.0f, 5.0f, 12.0f},  {6.0f, 21.0f, 18.0f, 5.0f},
        {3.0f, 18.0f, 30.0f, 7.0f}, {4.0f, 3.0f, 7.0f, 8.0f},
    };
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            CHECK_NEAR(prod.at(r, c), expect_prod[r][c], 1e-5);
        }
    }

    // A * A^-1 = I
    const Mat4f identity = a * inv;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            CHECK_NEAR(identity.at(r, c), (r == c) ? 1.0 : 0.0, 1e-4);
        }
    }

    // 奇异矩阵求逆要安全返回
    const Mat4f singular = Mat4f::scale(0.0f, 0.0f, 0.0f);
    CHECK_NEAR(singular.inverse().at(0, 0), 1.0, 1e-6);
}

void test_resample() {
    std::printf("[resample]\n");

    // 直线等距重采样
    const std::vector<Vec2> line = {Vec2{0, 0}, Vec2{10, 0}};
    const auto sampled = resample_by_arclength(line, 5);
    CHECK(sampled.size() == 5);
    CHECK_NEAR(sampled[0].x, 0.0, 1e-5);
    CHECK_NEAR(sampled[2].x, 5.0, 1e-5);
    CHECK_NEAR(sampled[4].x, 10.0, 1e-5);

    // 圆周重采样后仍是圆（半径不变）
    Circle circle(2.0f, 64);
    const auto circle_pts = resample_by_arclength(circle.points(), 64);
    for (const Vec2& p : circle_pts) {
        CHECK_NEAR(p.length(), 2.0, 1e-4);
    }

    // morph：两端点必须精确落在起止形状上
    Circle c1(1.0f, 32);
    Circle c2(2.0f, 32);
    const auto mid = morph_points(c1.points(), c2.points(), 0.5f);
    CHECK(mid.size() == 32);
    for (const Vec2& p : mid) {
        CHECK_NEAR(p.length(), 1.5, 1e-3);
    }
    const auto end = morph_points(c1.points(), c2.points(), 1.0f);
    for (const Vec2& p : end) {
        CHECK_NEAR(p.length(), 2.0, 1e-3);
    }
}

}  // namespace

int main() {
    std::printf("== mathanim math tests ==\n");
    test_vec2();
    test_mat4();
    test_resample();
    // look_at / perspective（为 3D 准备的相机矩阵）
    {
        // 相机在 -y 处朝原点看，up = +z（z 向上的世界）
        const Mat4f view = Mat4f::look_at(Vec3f{0.0f, -5.0f, 0.0f}, Vec3f{0.0f, 0.0f, 0.0f},
                                          Vec3f{0.0f, 0.0f, 1.0f});
        // 原点（视线中心）变换到相机空间的 (0, 0, -5)
        const Vec3f c = view.transform_point(Vec3f{0.0f, 0.0f, 0.0f});
        CHECK_NEAR(c.x, 0.0, 1e-5);
        CHECK_NEAR(c.y, 0.0, 1e-5);
        CHECK_NEAR(c.z, -5.0, 1e-5);
        // 世界 +x 仍在屏幕右
        const Vec3f rx = view.transform_point(Vec3f{1.0f, 0.0f, 0.0f});
        CHECK(rx.x > 0.5f);
        CHECK_NEAR(rx.z, -5.0, 1e-5);

        // 透视：近处显得更大；相机轴上投影后 x = 0
        const Mat4f proj = Mat4f::perspective(static_cast<float>(PI / 3.0), 1.5f, 0.1f, 100.0f);
        const Vec3f near_pt = proj.transform_point(Vec3f{0.0f, 0.0f, -5.0f});
        const Vec3f far_pt = proj.transform_point(Vec3f{0.0f, 0.0f, -10.0f});
        CHECK_NEAR(near_pt.x, 0.0, 1e-6);
        CHECK_NEAR(near_pt.y, 0.0, 1e-6);
        CHECK(std::fabs(far_pt.z) > 0.0f);
        const Vec3f off = proj.transform_point(Vec3f{1.0f, 0.0f, -5.0f});
        CHECK(off.x > 0.0f);
        // 同一个 +x 偏移，距离越远 NDC x 越小
        const Vec3f off_far = proj.transform_point(Vec3f{1.0f, 0.0f, -10.0f});
        CHECK(off_far.x < off.x);
    }

    // Manim 风格方向 / 角度常量
    CHECK(ORIGIN == Vec2(0.0f, 0.0f));
    CHECK_NEAR(UP.x, 0.0, 1e-6);
    CHECK_NEAR(UP.y, 1.0, 1e-6);
    CHECK_NEAR(DOWN.y, -1.0, 1e-6);
    CHECK_NEAR((LEFT + RIGHT).length(), 0.0, 1e-6);
    CHECK_NEAR((UP + DOWN).length(), 0.0, 1e-6);
    CHECK_NEAR((UP + RIGHT).length(), std::sqrt(2.0), 1e-6);
    CHECK_NEAR(TAU, 2.0 * PI, 1e-5);
    CHECK_NEAR(90.0f * DEGREES, static_cast<float>(PI) * 0.5f, 1e-6);
    CHECK_NEAR(180.0f * DEGREES, static_cast<float>(PI), 1e-5);

    return mathanim_test::summary("test_math");
}
