// ---------------------------------------------------------------------------
// 数学对象与相机单元测试（NumberLine / Brace / 参数曲线 / 隐函数曲线 / Camera）
// ---------------------------------------------------------------------------
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

#include "test_util.hpp"

using namespace mathanim;

namespace {

/// 统计画布中"亮"像素（RGB 都超过阈值）
int bright_pixels(const Canvas& c, int threshold = 200) {
    const auto& px = c.pixels();
    int n = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4) {
        if (px[i] > threshold && px[i + 1] > threshold && px[i + 2] > threshold) ++n;
    }
    return n;
}

int pixel_r(const Canvas& c, int x, int y) {
    return c.pixels()[(static_cast<std::size_t>(y) * static_cast<std::size_t>(c.width()) +
                       static_cast<std::size_t>(x)) *
                          4];
}

void test_number_line() {
    std::printf("[number_line]\n");
    auto nl = std::make_shared<NumberLine>(-2.0f, 2.0f, 8.0f);
    CHECK(nl->x_min() == -2.0f && nl->x_max() == 2.0f && nl->length() == 8.0f);
    CHECK_NEAR(nl->unit_length(), 2.0, 1e-5);

    // 数学值 → 世界坐标：范围端点落在轴的两端
    CHECK_NEAR(nl->point(-2.0).x, -4.0, 1e-5);
    CHECK_NEAR(nl->point(2.0).x, 4.0, 1e-5);
    CHECK_NEAR(nl->point(0.0).x, 0.0, 1e-5);
    CHECK_NEAR(nl->point(1.0).y, 0.0, 1e-5);

    nl->add_ticks(1.0f, 0.15f).add_labels(1.0f, 0.3f).add_arrow();
    CHECK(nl->tick_count() == 5);   // -2, -1, 0, 1, 2
    CHECK(nl->label_count() == 5);
    CHECK(nl->children().size() == 5u + 5u + 1u);
    CHECK(nl->tick_at(0) != nullptr && nl->label_at(0) != nullptr);
    CHECK(nl->tick_at(99) == nullptr && nl->label_at(99) == nullptr);

    // 标签文本：负数用 U+2212 减号，不是 ASCII 连字符
    if (const auto* t = dynamic_cast<const Text*>(nl->label_at(0).get())) {
        CHECK(t->content() == "\xE2\x88\x92" "2");
    } else {
        CHECK(false);
    }
    if (const auto* t = dynamic_cast<const Text*>(nl->label_at(4).get())) {
        CHECK(t->content() == "2");
    } else {
        CHECK(false);
    }

    // 位置 / 缩放 / 旋转都体现在 point() 里
    nl->move_to(Vec2{1.0f, -2.0f});
    CHECK_NEAR(nl->point(2.0).x, 5.0, 1e-5);
    CHECK_NEAR(nl->point(2.0).y, -2.0, 1e-5);
    nl->scale_to(2.0f);
    CHECK_NEAR(nl->point(2.0).x, 1.0 + 8.0, 1e-4);
    nl->scale_to(1.0f);
    nl->rotate(static_cast<float>(PI / 2.0));  // +x 转到 +y
    CHECK_NEAR(nl->point(2.0).x, 1.0, 1e-4);
    CHECK_NEAR(nl->point(2.0).y, -2.0 + 4.0, 1e-4);
    nl->rotate(-static_cast<float>(PI / 2.0));

    // 克隆保留子对象、槽位与变换
    auto cloned = nl->clone();
    auto* nl2 = dynamic_cast<NumberLine*>(cloned.get());
    CHECK(nl2 != nullptr);
    if (nl2) {
        CHECK(nl2->tick_count() == 5 && nl2->label_count() == 5);
        CHECK(nl2->children().size() == nl->children().size());
        CHECK(nl2->label_at(0) != nullptr);
        CHECK_NEAR(nl2->point(2.0).x, nl->point(2.0).x, 1e-4);
    }

    // 非整数区间：只取范围内的刻度倍数；step ≤ 0 忽略
    NumberLine small(0.3f, 1.7f, 7.0f);
    small.add_ticks(0.5f);
    CHECK(small.tick_count() == 3);  // 0.5, 1.0, 1.5
    small.add_ticks(0.0f);
    CHECK(small.tick_count() == 3);
}

void test_opacity_propagation() {
    std::printf("[opacity propagation]\n");
    Canvas canvas(200, 200);
    canvas.clear(BLACK);

    auto parent = std::make_shared<Group>();
    auto child = std::make_shared<Square>(4.0f);
    child->set_color(WHITE);
    parent->add_child(child);

    // 父对象半透明：子对象也要一起变暗（0.5 白 ≈ 128）
    parent->set_opacity(0.5f);
    canvas.clear(BLACK);
    canvas.draw_mobject(*parent);
    const int half = pixel_r(canvas, 100, 100);
    CHECK(half > 110 && half < 145);

    // 父对象完全透明：子对象完全不画
    parent->set_opacity(0.0f);
    canvas.clear(BLACK);
    canvas.draw_mobject(*parent);
    CHECK(pixel_r(canvas, 100, 100) == 0);

    // 子对象自己的不透明度也会和父对象相乘
    parent->set_opacity(1.0f);
    child->set_opacity(0.5f);
    canvas.clear(BLACK);
    canvas.draw_mobject(*parent);
    const int child_half = pixel_r(canvas, 100, 100);
    CHECK(child_half > 110 && child_half < 145);

    // 两者都 0.5 → 0.25 白 ≈ 64
    parent->set_opacity(0.5f);
    canvas.clear(BLACK);
    canvas.draw_mobject(*parent);
    const int quarter = pixel_r(canvas, 100, 100);
    CHECK(quarter > 45 && quarter < 85);
}

void test_brace() {
    std::printf("[brace]\n");
    Brace b(Vec2{0.0f, 0.0f}, Vec2{4.0f, 0.0f}, 0.4f, true, YELLOW, 0.05f);
    CHECK(b.points().size() > 10);
    CHECK_NEAR(b.points().front().x, 0.0, 1e-4);
    CHECK_NEAR(b.points().front().y, 0.0, 1e-4);
    CHECK_NEAR(b.points().back().x, 4.0, 1e-4);
    CHECK_NEAR(b.points().back().y, 0.0, 1e-4);

    float max_y = 0.0f;
    for (const Vec2& p : b.points()) max_y = std::max(max_y, p.y);
    CHECK_NEAR(max_y, 0.4, 1e-4);

    // 尖端在中间正上方；label_point 再往外留 pad
    const Vec2 tip = b.label_point(0.0f);
    CHECK_NEAR(tip.x, 2.0, 1e-4);
    CHECK_NEAR(tip.y, 0.4, 1e-4);
    CHECK_NEAR(b.label_point(0.2f).y, 0.6, 1e-4);

    // up=false → 向下鼓出
    Brace down(Vec2{0.0f, 0.0f}, Vec2{4.0f, 0.0f}, 0.4f, false);
    float min_y = 0.0f;
    for (const Vec2& p : down.points()) min_y = std::min(min_y, p.y);
    CHECK_NEAR(min_y, -0.4, 1e-4);
    CHECK_NEAR(down.label_point(0.0f).y, -0.4, 1e-4);

    // 平移 / 缩放后 label_point 也跟着变换
    b.move_to(Vec2{1.0f, 2.0f});
    const Vec2 moved = b.label_point(0.0f);
    CHECK_NEAR(moved.x, 3.0, 1e-4);
    CHECK_NEAR(moved.y, 2.4, 1e-4);

    // 很短的括号：半径受限，仍然能生成点
    Brace tiny(Vec2{0.0f, 0.0f}, Vec2{0.3f, 0.0f}, 0.4f, true);
    CHECK(tiny.points().size() > 4);
    auto c = b.clone();
    CHECK(c != nullptr);
}

void test_parametric_and_implicit() {
    std::printf("[parametric / implicit]\n");
    Axes axes(-3.0f, 3.0f, -2.0f, 2.0f, 9.0f, 5.0f);

    // 参数圆：(1 + cos t, sin t)
    Graph circle = Graph::from_parametric(
        axes,
        [](double t) { return Vec2{1.0f + static_cast<float>(std::cos(t)),
                                   static_cast<float>(std::sin(t))}; },
        0.0, 2.0 * PI, 65, YELLOW, 0.03f);
    CHECK(circle.points().size() == 65);
    for (const Vec2& p : circle.points()) {
        const Vec2 w = axes.to_world(p);
        const double r2 = (w.x - 1.0) * (w.x - 1.0) + w.y * w.y;
        CHECK(std::fabs(r2 - 1.0) < 0.02);
    }

    // 隐函数圆 x² + y² = 2.25（r = 1.5）
    ImplicitCurve ic = ImplicitCurve::from_function(
        axes, [](double x, double y) { return x * x + y * y - 2.25; }, 60, 60, CYAN, 0.03f);
    CHECK(!ic.extra_paths().empty());
    int seg = 0;
    double max_err = 0.0;
    for (const auto& sp : ic.extra_paths()) {
        CHECK(sp.size() == 2);
        for (const Vec2& p : sp) {
            const Vec2 w = axes.to_world(p);
            const double rr = std::sqrt(w.x * w.x + w.y * w.y);
            max_err = std::max(max_err, std::fabs(rr - 1.5));
        }
        ++seg;
    }
    CHECK(seg > 30);
    CHECK(max_err < 0.06);
    auto icc = ic.clone();
    CHECK(icc != nullptr);
}

void test_camera() {
    std::printf("[camera]\n");
    Scene scene(320, 240, 30);
    CHECK(scene.camera() != nullptr);
    CHECK_NEAR(scene.camera()->center().x, 0.0, 1e-6);
    CHECK_NEAR(scene.camera()->world_width(), 14.0, 1e-5);
    CHECK_NEAR(scene.camera()->base_width(), 14.0, 1e-6);

    scene.add(make_square(2.0f).set_color(WHITE));

    const std::string tmp = "objects_camera_test.png";
    CHECK(scene.render_frame(tmp, 0.0));
    const int base_px = bright_pixels(scene.canvas());
    CHECK(base_px > 100);
    CHECK(scene.objects().size() == 1);  // 相机不会被当成画面对象塞进 objects_

    // 相机拉近 2 倍：白色方块像素面积约 4 倍，世界宽度减半
    scene.play(ScaleTo(scene.camera(), 2.0f), 1.0);
    CHECK(scene.render_frame(tmp, 1.0));
    const int zoom_px = bright_pixels(scene.canvas());
    CHECK(zoom_px > base_px * 3);
    CHECK_NEAR(scene.camera()->world_width(), 7.0, 1e-4);
    CHECK(scene.objects().size() == 1);

    // 回头渲染 t=0：相机必须还原到初始快照（确定性渲染）
    CHECK(scene.render_frame(tmp, 0.0));
    const int back_px = bright_pixels(scene.canvas());
    CHECK(back_px == base_px);
    CHECK_NEAR(scene.camera()->world_width(), 14.0, 1e-4);

    // 平移镜头：方块离开画面
    Scene scene2(160, 120, 30);
    scene2.add(make_square(2.0f).set_color(WHITE));
    scene2.play(Shift(scene2.camera(), Vec2{20.0f, 0.0f}), 1.0);
    CHECK(scene2.render_frame(tmp, 1.0));
    CHECK(bright_pixels(scene2.canvas()) == 0);
    CHECK_NEAR(scene2.camera()->center().x, 20.0, 1e-4);

    // 直接设初始镜头
    Scene scene3(160, 120, 30);
    scene3.set_camera(Vec2{1.0f, -1.0f}, 7.0f);
    CHECK_NEAR(scene3.camera()->center().x, 1.0, 1e-5);
    CHECK_NEAR(scene3.camera()->center().y, -1.0, 1e-5);
    CHECK_NEAR(scene3.camera()->world_width(), 7.0, 1e-4);

    // CameraTo：平移 + 缩放一个动画完成（宽度等比插值）
    Scene scene4(160, 120, 30);
    scene4.play(CameraTo(scene4.camera(), Vec2{2.0f, -2.0f}, 7.0f), 1.0);
    CHECK(scene4.render_frame(tmp, 0.5));
    CHECK_NEAR(scene4.camera()->center().x, 1.0, 1e-4);
    CHECK_NEAR(scene4.camera()->center().y, -1.0, 1e-4);
    CHECK_NEAR(scene4.camera()->world_width(), std::sqrt(14.0 * 7.0), 1e-3);  // 几何平均
    CHECK(scene4.render_frame(tmp, 1.0));
    CHECK_NEAR(scene4.camera()->center().x, 2.0, 1e-4);
    CHECK_NEAR(scene4.camera()->world_width(), 7.0, 1e-4);
    CHECK(scene4.render_frame(tmp, 0.0));
    CHECK_NEAR(scene4.camera()->world_width(), 14.0, 1e-4);
    CHECK_NEAR(scene4.camera()->center().x, 0.0, 1e-5);

    std::error_code ec;
    std::filesystem::remove(tmp, ec);
}


void test_space3d() {
    std::printf("[space3d]\n");
    View3D view;
    view.yaw_deg = 30.0f;
    view.pitch_deg = 20.0f;
    view.distance = 10.0f;
    view.fov_deg = 40.0f;
    view.viewport = Vec2{10.0f, 6.0f};

    // 视线中心（target）投影到原点
    const Vec2 c = view.project(Vec3{0.0f, 0.0f, 0.0f});
    CHECK_NEAR(c.x, 0.0, 1e-4);
    CHECK_NEAR(c.y, 0.0, 1e-4);
    const Vec3 eye = view.eye();
    CHECK_NEAR((eye - view.target).length(), 10.0, 1e-4);
    CHECK_NEAR(view.depth(Vec3{0.0f, 0.0f, 0.0f}), 10.0, 1e-3);

    // 透视：同样 +x 偏移，离相机越远投影越小
    const Vec3 fwd = (view.target - eye).normalized();
    const Vec2 near_off = view.project(Vec3{1.0f, 0.0f, 0.0f});
    const Vec3 away = Vec3{0.0f, 0.0f, 0.0f} + fwd * 6.0f;  // 越过 target 再远 6
    const Vec2 far_off = view.project(away + Vec3{1.0f, 0.0f, 0.0f}) - view.project(away);
    CHECK(far_off.length() < near_off.length() - 0.05f);

    // 旋转视角后同一 3D 点的投影改变
    const View3D v2 = View3D::with_angles(view, view.yaw_deg + 90.0f, view.pitch_deg);
    const Vec2 px = view.project(Vec3{2.0f, 0.0f, 0.0f});
    const Vec2 px2 = v2.project(Vec3{2.0f, 0.0f, 0.0f});
    CHECK(std::fabs(px.x - px2.x) + std::fabs(px.y - px2.y) > 0.1f);

    // Axes3D：3 根轴 + 网格线 2*(2*2+1)=10 个子对象
    Axes3D axes(view, 2.0f, 2, 0.5f);
    CHECK(axes.children().size() == 3u + 10u);
    CHECK(axes.axis_x() && axes.axis_y() && axes.axis_z());
    const auto* axp = dynamic_cast<const PathMobject*>(axes.children()[0].get());
    CHECK(axp != nullptr && axp->points().size() == 2);
    Vec2 before{0.0f, 0.0f};
    if (axp) {
        CHECK_NEAR(axp->points()[0].x, c.x, 1e-4);  // 轴起点 = 原点投影
        CHECK_NEAR(axp->points()[0].y, c.y, 1e-4);
        before = axp->points()[1];
    }
    axes.set_view(View3D::with_angles(view, 120.0f, 35.0f));
    const auto* axp2 = dynamic_cast<const PathMobject*>(axes.children()[0].get());
    CHECK(axp2 != nullptr);
    if (axp2) {
        CHECK(std::fabs(axp2->points()[1].x - before.x) + std::fabs(axp2->points()[1].y - before.y) >
              0.1f);
    }
    CHECK_NEAR(axes.view().yaw_deg, 120.0, 1e-4);

    // SpaceCurve：采样数 = samples；投影与 view.project 一致；set_view 后更新
    auto f = [](double t) {
        return Vec3{static_cast<float>(std::cos(t)) * 2.0f,
                    static_cast<float>(std::sin(t)) * 2.0f,
                    static_cast<float>(0.2 * t)};
    };
    SpaceCurve curve(f, 0.0, 2.0 * PI, 65, view, YELLOW, 0.04f);
    CHECK(curve.points().size() == 65);
    const Vec2 expect = view.project(f(0.0));
    CHECK_NEAR(curve.points()[0].x, expect.x, 1e-4);
    CHECK_NEAR(curve.points()[0].y, expect.y, 1e-4);
    const Vec2 p_end = curve.points()[64];
    curve.set_view(v2);
    CHECK(std::fabs(curve.points()[64].x - p_end.x) > 0.05f);
    CHECK_NEAR(curve.view().yaw_deg, v2.yaw_deg, 1e-4);

    // Orbit：一次驱动 axes + curve；中点、终点、幂等
    auto axes_ptr = std::make_shared<Axes3D>(view, 2.0f);
    auto curve_ptr = std::make_shared<SpaceCurve>(f, 0.0, 2.0 * PI, 33, view, CYAN, 0.03f);
    Orbit orbit({axes_ptr, curve_ptr}, 160.0f, 40.0f, 2.0);
    orbit.interpolate(0.0);
    CHECK_NEAR(axes_ptr->view().yaw_deg, view.yaw_deg, 1e-4);
    orbit.interpolate(0.5);
    CHECK_NEAR(axes_ptr->view().yaw_deg, view.yaw_deg + (160.0f - view.yaw_deg) * 0.5f, 1e-3);
    CHECK_NEAR(curve_ptr->view().yaw_deg, axes_ptr->view().yaw_deg, 1e-4);
    orbit.interpolate(1.0);
    CHECK_NEAR(axes_ptr->view().yaw_deg, 160.0, 1e-3);
    CHECK_NEAR(axes_ptr->view().pitch_deg, 40.0, 1e-3);
    const Vec2 pt = curve_ptr->points()[0];
    orbit.interpolate(1.0);
    CHECK_NEAR(curve_ptr->points()[0].x, pt.x, 1e-6);

    // clone 保留 3D 对象状态
    auto cloned = axes_ptr->clone();
    CHECK(cloned != nullptr);
    auto cc = curve_ptr->clone();
    CHECK(cc != nullptr);
}

void test_surface3d() {
    std::printf("[surface3d]\n");
    View3D view;
    view.yaw_deg = -40.0f;
    view.pitch_deg = 25.0f;
    view.distance = 9.0f;
    view.fov_deg = 36.0f;
    view.viewport = Vec2{10.0f, 6.0f};

    auto plane_f = [](double u, double v) {
        return Vec3{static_cast<float>(u), static_cast<float>(v), 0.0f};
    };

    // ---- 平面 z = 0：2×2 面，默认双面绘制 ----
    Surface3D plane(plane_f, -1.0, 1.0, 2, -1.0, 1.0, 2, view, BLUE, 0.01f);
    CHECK(plane.face_count() == 4u);
    CHECK(plane.visible_face_count() == 4u);
    CHECK(plane.children().size() == 4u);
    CHECK(plane.depth_order().size() == 4u);

    // 画家算法：绘制顺序从远到近（深度递减），且 children 首位就是最远的面
    {
        std::vector<float> depth(4, 0.0f);
        for (int j = 0; j < 2; ++j) {
            for (int i = 0; i < 2; ++i) {
                depth[static_cast<std::size_t>(j * 2 + i)] =
                    view.depth(Vec3{static_cast<float>(i) - 0.5f,
                                    static_cast<float>(j) - 0.5f, 0.0f});
            }
        }
        const auto& ord = plane.depth_order();
        bool sorted_far_to_near = true;
        for (std::size_t k = 1; k < ord.size(); ++k) {
            if (depth[ord[k - 1]] < depth[ord[k]] - 1e-6f) sorted_far_to_near = false;
        }
        CHECK(sorted_far_to_near);

        // 子对象 0 的四个投影点 = 最远那个面的四角投影（开描边时没有外扩）
        const auto* face0 = dynamic_cast<const PathMobject*>(plane.children()[0].get());
        CHECK(face0 != nullptr && face0->points().size() == 4u);
        if (face0) {
            const std::size_t id = ord[0];
            const int i = static_cast<int>(id % 2u);
            const int j = static_cast<int>(id / 2u);
            const Vec3 a{static_cast<float>(i - 1), static_cast<float>(j - 1), 0.0f};
            const Vec3 b{static_cast<float>(i), static_cast<float>(j - 1), 0.0f};
            const Vec3 c{static_cast<float>(i), static_cast<float>(j), 0.0f};
            const Vec3 d{static_cast<float>(i - 1), static_cast<float>(j), 0.0f};
            const Vec2 expect[4] = {view.project(a), view.project(b), view.project(c),
                                    view.project(d)};
            for (int k = 0; k < 4; ++k) {
                CHECK_NEAR(face0->points()[static_cast<std::size_t>(k)].x, expect[k].x, 1e-4);
                CHECK_NEAR(face0->points()[static_cast<std::size_t>(k)].y, expect[k].y, 1e-4);
            }
        }
    }

    // ---- Lambert 光照：法向 +z 的平面 ----
    Surface3D lit(plane_f, -1.0, 1.0, 1, -1.0, 1.0, 1, view, BLUE, 0.01f);
    lit.set_light(Vec3{0.0f, 0.0f, 1.0f}).set_ambient(0.2f);
    {
        const Color c = lit.children()[0]->color();
        CHECK_NEAR(c.r, BLUE.r, 1e-3);
        CHECK_NEAR(c.g, BLUE.g, 1e-3);
        CHECK_NEAR(c.b, BLUE.b, 1e-3);
    }
    // 光从侧面（与法向垂直）→ 只剩环境光 0.2 倍
    lit.set_light(Vec3{1.0f, 0.0f, 0.0f});
    {
        const Color c = lit.children()[0]->color();
        CHECK_NEAR(c.r, BLUE.r * 0.2f, 1e-3);
        CHECK_NEAR(c.g, BLUE.g * 0.2f, 1e-3);
        CHECK_NEAR(c.b, BLUE.b * 0.2f, 1e-3);
    }
    // 关掉光照 → 回到基色
    lit.set_shading(false);
    {
        const Color c = lit.children()[0]->color();
        CHECK_NEAR(c.b, BLUE.b, 1e-4);
    }
    // set_color 是虚函数：改基色后各面带着明暗重新着色（此处 shading 仍关，光在 +x 侧不参与）
    lit.set_color(RED);
    {
        const Color c = lit.children()[0]->color();
        CHECK_NEAR(c.r, RED.r, 1e-4);
        CHECK_NEAR(c.b, RED.b, 1e-4);
    }
    lit.set_shading(true);
    lit.set_color(BLUE);
    {
        const Color c = lit.children()[0]->color();
        CHECK(c.b > c.r);  // 侧光下仍是蓝色占优
        CHECK(c.b < BLUE.b + 1e-4f);
    }

    // ---- 球面：背面剔除只留下朝向相机的面 ----
    auto sphere_f = [](double phi, double theta) {
        const float sp = static_cast<float>(std::sin(phi));
        return Vec3{sp * static_cast<float>(std::cos(theta)),
                    sp * static_cast<float>(std::sin(theta)),
                    static_cast<float>(std::cos(phi))};
    };
    const int nu = 8, nv = 6;  // u = phi (0..π), v = theta (0..2π)
    Surface3D sphere(sphere_f, 0.0, PI, nu, 0.0, 2.0 * PI, nv, view, CYAN, 0.01f);
    const std::size_t total = static_cast<std::size_t>(nu * nv);
    CHECK(sphere.face_count() == total);
    CHECK(sphere.visible_face_count() == total);  // 默认双面
    sphere.set_cull_backface(true);
    CHECK(sphere.visible_face_count() > 0u);
    CHECK(sphere.visible_face_count() < total);
    CHECK(sphere.children().size() == sphere.visible_face_count());
    {
        bool all_front = true;
        const double du = PI / nu, dv = 2.0 * PI / nv;
        for (std::size_t id : sphere.depth_order()) {
            const int i = static_cast<int>(id % static_cast<std::size_t>(nu));
            const int j = static_cast<int>(id / static_cast<std::size_t>(nu));
            const Vec3 a = sphere_f(i * du, j * dv);
            const Vec3 b = sphere_f((i + 1) * du, j * dv);
            const Vec3 c = sphere_f((i + 1) * du, (j + 1) * dv);
            const Vec3 d = sphere_f(i * du, (j + 1) * dv);
            const Vec3 n = (c - a).cross(d - b);
            const Vec3 center = (a + b + c + d) * 0.25f;
            if (n.length() > 1e-6f && n.dot(view.eye() - center) <= 0.0f) all_front = false;
        }
        CHECK(all_front);
    }
    // 绕到背面：可见集合不变（球对称），但远→近的顺序变了
    const auto order_before = sphere.depth_order();
    const View3D flipped = View3D::with_angles(view, view.yaw_deg + 180.0f, view.pitch_deg);
    sphere.set_view(flipped);
    CHECK_NEAR(sphere.view().yaw_deg, view.yaw_deg + 180.0f, 1e-4);
    CHECK(sphere.depth_order() != order_before);
    CHECK(sphere.children().size() == sphere.visible_face_count());

    // 关掉剔除 → 所有面都进绘制列表（双面）
    sphere.set_cull_backface(false);
    CHECK(sphere.visible_face_count() == total);
    CHECK(sphere.children().size() == total);
    sphere.set_cull_backface(true);

    // ---- 快照还原：children 顺序随视角变，copy_state_from 必须整体重建 ----
    {
        auto snap = sphere.clone();
        CHECK(snap != nullptr);
        const auto saved_order = sphere.depth_order();
        sphere.set_view(View3D::with_angles(flipped, 75.0f, 10.0f));
        CHECK_NEAR(sphere.view().yaw_deg, 75.0, 1e-4);
        sphere.copy_state_from(*snap);
        CHECK_NEAR(sphere.view().yaw_deg, flipped.yaw_deg, 1e-4);
        CHECK(sphere.depth_order() == saved_order);
        bool same = sphere.children().size() == snap->children().size();
        for (std::size_t k = 0; same && k < sphere.children().size(); ++k) {
            const Mobject& a = *sphere.children()[k];
            const Mobject& b = *snap->children()[k];
            same = (a.points() == b.points()) && (a.color() == b.color()) &&
                   (a.stroke_width() == b.stroke_width());
        }
        CHECK(same);
    }

    // ---- Orbit 驱动 Surface3D ----
    {
        auto surf = std::make_shared<Surface3D>(plane_f, -1.0, 1.0, 2, -1.0, 1.0, 2, view, GREEN,
                                                0.01f);
        Orbit orbit2({surf}, view.yaw_deg + 80.0f, 35.0f, 2.0);
        orbit2.interpolate(0.5);
        CHECK_NEAR(surf->view().yaw_deg, view.yaw_deg + 40.0f, 1e-3);
        CHECK_NEAR(surf->view().pitch_deg, (view.pitch_deg + 35.0f) * 0.5f, 1e-3);
        CHECK(surf->children().size() == 4u);
    }

    // ---- 场景确定性：Orbit 中途 / 回头渲染更早时刻，快照还原后逐像素一致 ----
    {
        Scene scene(200, 140, 30);
        auto s = std::make_shared<Surface3D>(plane_f, -1.0, 1.0, 4, -1.0, 1.0, 4, view, PURPLE);
        s->set_cull_backface(true);
        scene.add(s);
        scene.play(Orbit({s}, view.yaw_deg + 90.0f, 40.0f, 1.0));
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::u8path("build/test_out"), ec);
        const std::string png = "build/test_out/surface3d_det.png";
        CHECK(scene.render_frame(png, 0.6));
        const std::vector<std::uint8_t> later1 = scene.canvas().pixels();
        CHECK(scene.render_frame(png, 0.2));
        const std::vector<std::uint8_t> early = scene.canvas().pixels();
        CHECK(scene.render_frame(png, 0.6));
        const std::vector<std::uint8_t> later2 = scene.canvas().pixels();
        CHECK(later1 == later2);
        CHECK(later1 != early);
    }

    // ---- 填充方式：Solid / Translucent / Wireframe / SolidWireframe ----
    {
        Surface3D s(plane_f, -1.0, 1.0, 2, -1.0, 1.0, 2, view, BLUE);  // 无边线
        CHECK(s.fill_mode() == SurfaceFillMode::Solid);
        CHECK(s.children()[0]->filled());
        CHECK_NEAR(s.children()[0]->stroke_width(), 0.0, 1e-6);

        s.set_fill_mode(SurfaceFillMode::Wireframe);
        CHECK(s.fill_mode() == SurfaceFillMode::Wireframe);
        CHECK(s.visible_face_count() == 4u);  // 线框不改可见面集合
        CHECK(!s.children()[0]->filled());
        CHECK(s.children()[0]->stroke_width() > 0.005f);  // 自动细线
        CHECK(s.children()[0]->stroke_color() == s.children()[0]->color());  // 线色 = 面明暗色

        s.set_fill_mode(SurfaceFillMode::SolidWireframe);
        CHECK(s.children()[0]->filled());
        CHECK(s.children()[0]->stroke_width() > 0.005f);

        s.set_fill_mode(SurfaceFillMode::Translucent);
        CHECK(s.children()[0]->filled());
        CHECK_NEAR(s.children()[0]->color().a, 0.5f, 1e-4);  // 默认 fill_alpha = 0.5
        s.set_fill_alpha(0.25f);
        CHECK_NEAR(s.fill_alpha(), 0.25f, 1e-6);
        CHECK_NEAR(s.children()[0]->color().a, 0.25f, 1e-4);

        // clone / copy_state_from 保留填充方式与半透明度
        auto cp = s.clone();
        auto* cps = dynamic_cast<Surface3D*>(cp.get());
        CHECK(cps != nullptr);
        if (cps) {
            CHECK(cps->fill_mode() == SurfaceFillMode::Translucent);
            CHECK_NEAR(cps->fill_alpha(), 0.25f, 1e-6);
            CHECK_NEAR(cps->children()[0]->color().a, 0.25f, 1e-4);
        }
        // 显式给了网格线的 Wireframe：用网格线色描边，而不是面的明暗色
        Surface3D wf(plane_f, -1.0, 1.0, 1, -1.0, 1.0, 1, view, BLUE, 0.02f, GREEN,
                     SurfaceFillMode::Wireframe);
        CHECK(!wf.children()[0]->filled());
        CHECK(wf.children()[0]->stroke_color() == GREEN);
        CHECK_NEAR(wf.children()[0]->stroke_width(), 0.02f, 1e-6);
        // 显式网格线 + SolidWireframe：填充和描边都有
        Surface3D sw(plane_f, -1.0, 1.0, 1, -1.0, 1.0, 1, view, BLUE, 0.02f, GREEN,
                     SurfaceFillMode::SolidWireframe);
        CHECK(sw.children()[0]->filled());
        CHECK(sw.children()[0]->stroke_color() == GREEN);
        CHECK_NEAR(sw.children()[0]->stroke_width(), 0.02f, 1e-6);
    }
}

void test_display_theme() {
    std::printf("[theme]\n");
    const Theme dark = Theme::for_mode(DisplayMode::Dark);
    const Theme light = Theme::for_mode(DisplayMode::Light);
    const Theme bp = Theme::for_mode(DisplayMode::Blueprint);

    // 三种显示方式的背景互不相同；前景与背景亮度相反（可读）
    CHECK(dark.background != light.background);
    CHECK(dark.background != bp.background);
    CHECK(light.background != bp.background);
    auto lum = [](const Color& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; };
    CHECK(lum(dark.background) < 0.1f);
    CHECK(lum(dark.foreground) > 0.8f);
    CHECK(lum(light.background) > 0.8f);
    CHECK(lum(light.foreground) < 0.2f);
    CHECK(lum(bp.background) < 0.2f);
    CHECK(lum(bp.foreground) > 0.7f);
    CHECK(dark.accent != dark.secondary);
    CHECK(light.accent != light.secondary);
    CHECK(dark.edge.a > 0.0f && dark.edge.a < 1.0f);
    CHECK(dark.grid != dark.background);

    // Scene::set_background：背景色确实作用到渲染结果
    {
        Scene scene(64, 48, 30);
        scene.set_background(light.background);
        CHECK(scene.background() == light.background);
        scene.wait(0.1);
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::u8path("build/test_out"), ec);
        CHECK(scene.render_frame("build/test_out/theme_bg.png", 0.05));
        const auto& px = scene.canvas().pixels();
        const std::size_t idx = (static_cast<std::size_t>(1) * 64u + 1u) * 4u;
        auto to8 = [](float v) {
            return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f);
        };
        CHECK(static_cast<int>(px[idx + 0]) == to8(light.background.r));
        CHECK(static_cast<int>(px[idx + 1]) == to8(light.background.g));
        CHECK(static_cast<int>(px[idx + 2]) == to8(light.background.b));
        // 默认暗色场景是黑底
        Scene dark_scene(32, 24, 30);
        dark_scene.wait(0.1);
        CHECK(dark_scene.render_frame("build/test_out/theme_bg_dark.png", 0.05));
        CHECK(dark_scene.canvas().pixels()[0] < 10);
    }
}

void test_polygon_shapes() {
    std::printf("[polygon]\n");
    auto poly = make_polygon({Vec2{0.0f, 0.0f}, Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}});
    const auto* p = dynamic_cast<const Polygon*>(poly.get());
    CHECK(p != nullptr);
    CHECK(poly->points().size() == 3u);
    if (p) CHECK(p->vertices().size() == 3u);
    CHECK(poly->filled());              // 和 Circle 等一致：默认填充
    CHECK(poly->stroke_width() == 0.0f);

    // 正六边形：全部顶点在外接圆上、首顶点在正上方、边长 = 半径
    auto hex = make_regular_polygon(6, 2.0f);
    CHECK(hex->points().size() == 6u);
    CHECK_NEAR(hex->points()[0].x, 0.0, 1e-4);
    CHECK_NEAR(hex->points()[0].y, 2.0, 1e-4);
    for (const Vec2& q : hex->points()) CHECK_NEAR(q.length(), 2.0, 1e-4);
    CHECK_NEAR((hex->points()[1] - hex->points()[0]).length(), 2.0, 1e-3);

    // 五边形描边 + clone 保留参数
    auto h = std::make_shared<RegularPolygon>(5, 1.5f);
    h->set_stroke(CYAN, 0.04f).set_fill(false);
    CHECK(h->sides() == 5);
    CHECK_NEAR(h->radius(), 1.5, 1e-6);
    auto cp = h->clone();
    const auto* hp = dynamic_cast<const RegularPolygon*>(cp.get());
    CHECK(hp != nullptr && hp->sides() == 5);
    CHECK(cp->points().size() == 5u);
    CHECK(!cp->filled());
    CHECK_NEAR(cp->stroke_width(), 0.04f, 1e-6);
    CHECK(cp->stroke_color() == CYAN);

    // 三角形默认朝上（首顶点 (0, 1)）
    RegularPolygon tri(3, 1.0f);
    CHECK(tri.points().size() == 3u);
    CHECK_NEAR(tri.points()[0].x, 0.0, 1e-4);
    CHECK_NEAR(tri.points()[0].y, 1.0, 1e-4);
}

}  // namespace

int main() {
    std::printf("== mathanim objects tests ==\n");
    test_number_line();
    test_opacity_propagation();
    test_brace();
    test_parametric_and_implicit();
    test_camera();
    test_space3d();
    test_surface3d();
    test_display_theme();
    test_polygon_shapes();
    return mathanim_test::summary("test_objects");
}
