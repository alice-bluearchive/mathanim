// ---------------------------------------------------------------------------
// 扩展能力单元测试：组合动画、updater、数值对象、ApplyFunction/Unapply、
// 新几何、向量场 / 极坐标 / 复平面 / 柱状图、3D 多面体、表格 / 代码、字体切换
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

#include "test_util.hpp"

using namespace mathanim;

namespace {

const std::string kTmp = "tmp";

bool render_ok(Scene& s, double t = -1.0) {
    std::filesystem::create_directories(kTmp);
    return s.render_frame(kTmp + "/ext_test.png", t);
}

/// 统计像素矩形 [x0,x1]×[y0,y1]（闭区间）里亮度超过阈值的像素数
int bright_in(const Canvas& c, int x0, int y0, int x1, int y1, int threshold = 128) {
    int count = 0;
    const int W = c.width();
    const int H = c.height();
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(W - 1, x1);
    y1 = std::min(H - 1, y1);
    const auto& px = c.pixels();
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * W + x) * 4;
            if (px[i] > threshold) ++count;
        }
    }
    return count;
}

// ---------------------------------------------------------------------------
// 组合动画
// ---------------------------------------------------------------------------
void test_composite() {
    std::printf("[composite]\n");

    // Succession：两个 Shift 各 1 秒，总时长 2 秒
    auto circle = make_circle(0.5f);
    auto seq = succession(Shift(circle, Vec2{1.0f, 0.0f}, 1.0),
                          Shift(circle, Vec2{1.0f, 0.0f}, 1.0));
    CHECK_NEAR(seq.duration(), 2.0, 1e-9);
    seq.recapture_start();  // 顺序组合：逐个推进后重抓起点（Scene::play 会自动做）
    seq.interpolate(0.25);  // t = 0.5 → 第一个子动画走一半（smooth_step(0.5)=0.5）
    CHECK_NEAR(circle->position().x, 0.5, 1e-4);
    seq.interpolate(0.75);  // t = 1.5 → 第一个完成、第二个走一半
    CHECK_NEAR(circle->position().x, 1.5, 1e-4);
    seq.interpolate(1.0);
    CHECK_NEAR(circle->position().x, 2.0, 1e-4);

    // 深拷贝：克隆出来的组合不共享子动画对象
    auto seq_clone = seq.clone();
    auto* cseq = dynamic_cast<Succession*>(seq_clone.get());
    CHECK(cseq != nullptr);
    if (cseq) CHECK(cseq->children().size() == 2 && cseq->children()[0] != seq.children()[0]);

    // AnimationGroup：并行，总时长取最长子动画
    auto a = make_dot(0.1f);
    auto b = make_dot(0.1f);
    auto grp = animation_group(Shift(a, Vec2{2.0f, 0.0f}, 2.0), Shift(b, Vec2{0.0f, 2.0f}, 1.0));
    CHECK_NEAR(grp.duration(), 2.0, 1e-9);
    grp.interpolate(0.5);  // t = 1.0：a 走一半，b 完成
    CHECK_NEAR(a->position().x, 1.0, 1e-4);
    CHECK_NEAR(b->position().y, 2.0, 1e-4);

    // LaggedStart：lag_ratio 0.5 × 首个子动画 1 秒 = 0.5 秒间隔，总时长 1.5
    auto c = make_dot(0.1f);
    auto d = make_dot(0.1f);
    auto lag = lagged_start(0.5, Shift(c, Vec2{1.0f, 0.0f}, 1.0),
                            Shift(d, Vec2{1.0f, 0.0f}, 1.0));
    CHECK_NEAR(lag.duration(), 1.5, 1e-9);
    lag.interpolate(1.0 / 1.5);  // t = 1.0：c 完成，d 走一半
    CHECK_NEAR(c->position().x, 1.0, 1e-4);
    CHECK_NEAR(d->position().x, 0.5, 1e-4);

    // SpeedModifier：2 倍速 → 时长减半
    auto e = make_dot(0.1f);
    auto fast = SpeedModifier(std::make_shared<Shift>(Shift(e, Vec2{1.0f, 0.0f}, 1.0)), 2.0f);
    CHECK_NEAR(fast.duration(), 0.5, 1e-6);
    fast.interpolate(1.0);
    CHECK_NEAR(e->position().x, 1.0, 1e-4);

    // ThereAndBack：总时长 2 倍，中途到终点、结束回起点
    auto f = make_dot(0.1f);
    auto back = ThereAndBack(std::make_shared<Shift>(Shift(f, Vec2{1.0f, 0.0f}, 1.0)));
    CHECK_NEAR(back.duration(), 2.0, 1e-9);
    back.interpolate(0.5);
    CHECK_NEAR(f->position().x, 1.0, 1e-4);
    back.interpolate(1.0);
    CHECK_NEAR(f->position().x, 0.0, 1e-4);

    // LaggedStartMap：按子对象批量错开
    auto group = std::make_shared<Group>();
    for (int i = 0; i < 3; ++i) {
        auto dot = make_dot(0.1f);
        dot->move_to(Vec2{static_cast<float>(i), 0.0f});
        group->add(dot);
    }
    auto mapped = lagged_start_map(
        [](const MobjectPtr& m) { return Shift(m, Vec2{0.0f, 1.0f}, 1.0); }, group->children(), 0.5);
    CHECK_NEAR(mapped.duration(), 2.0, 1e-6);  // 1 + 2×0.5
    mapped.interpolate(0.5);                   // t = 1.0：第 0 个完成，第 1 个走一半，第 2 个未动
    CHECK_NEAR(group->children()[0]->position().y, 1.0, 1e-4);
    CHECK_NEAR(group->children()[1]->position().y, 0.5, 1e-4);
    CHECK_NEAR(group->children()[2]->position().y, 0.0, 1e-4);

    // 组合串起来再渲染：Create 后接 Transform，场景能正常出帧
    Scene scene(160, 90, 30);
    auto shape = make_circle(0.6f);
    auto target = make_square(1.2f);
    scene.play(succession(Create(shape, 0.5), Transform(shape, target, 0.5)));
    CHECK(scene.duration() > 0.99 && scene.duration() < 1.01);
    CHECK(render_ok(scene, 0.7));
}

// ---------------------------------------------------------------------------
// updater / ValueTracker / DecimalNumber / ChangeNumericValue
// ---------------------------------------------------------------------------
void test_updaters_and_numbers() {
    std::printf("[updaters]\n");
    Scene scene(160, 90, 30);
    auto circle = make_circle(0.4f);
    int calls = 0;
    double last_t = -1.0;
    circle->add_updater([&](Mobject& m, double t) {
        ++calls;
        last_t = t;
        m.move_to(Vec2{static_cast<float>(t), 0.0f});
    });
    CHECK(circle->has_updaters() && circle->updater_count() == 1u);
    scene.add(circle);
    scene.wait(1.0);

    CHECK(render_ok(scene, 0.5));
    CHECK_NEAR(circle->position().x, 0.5, 1e-5);
    CHECK(calls >= 1 && last_t == 0.5);

    // 乱序渲染（先 0.8 再 0.2）：updater 用绝对时间，状态仍然确定
    CHECK(render_ok(scene, 0.8));
    CHECK_NEAR(circle->position().x, 0.8, 1e-5);
    CHECK(render_ok(scene, 0.2));
    CHECK_NEAR(circle->position().x, 0.2, 1e-5);

    circle->clear_updaters();
    CHECK(!circle->has_updaters());

    // ValueTracker + DecimalNumber + ChangeNumericValue
    Scene s2(160, 90, 30);
    auto tracker = std::make_shared<ValueTracker>(0.0);
    auto num = std::make_shared<DecimalNumber>(0.0, 2);
    num->watch(tracker);
    s2.add(tracker, num);
    auto anim = ChangeNumericValue(tracker, 10.0, 1.0);
    anim.set_easing(easing::linear);
    s2.play(anim);

    CHECK(render_ok(s2, 0.5));
    CHECK_NEAR(tracker->get_value(), 5.0, 1e-6);
    CHECK(num->content() == "5.00");

    CHECK(render_ok(s2, 1.0));
    CHECK_NEAR(tracker->get_value(), 10.0, 1e-6);
    CHECK(num->content() == "10.00");

    // 回到较早时刻仍然正确（确定性渲染）
    CHECK(render_ok(s2, 0.25));
    CHECK(num->content() == "2.50");

    Integer integer(7);
    CHECK(integer.content() == "7");
    integer.set_int_value(-3);
    CHECK(integer.content() == "-3");
    CHECK_NEAR(integer.get_int_value(), -3.0, 1e-9);

    auto tracker2 = std::make_shared<ValueTracker>(2.0);
    ChangeNumericValue fixed(tracker2, 4.0, 6.0, 1.0);  // 显式起点 4 → 6
    fixed.interpolate(0.5);
    CHECK_NEAR(tracker2->get_value(), 5.0, 1e-6);
    CHECK(fixed.start_value() == 4.0 && fixed.target_value() == 6.0);
}

// ---------------------------------------------------------------------------
// ApplyFunction / ApplyMethod / Uncreate / ShowIncreasingSubsets / Flash
// ---------------------------------------------------------------------------
void test_apply_and_effects() {
    std::printf("[apply_and_effects]\n");

    // ApplyFunction：横坐标拉伸 2 倍
    auto square = make_square(2.0f);
    Scene scene(160, 160, 30);
    scene.add(square);
    scene.play(ApplyFunction(square, [](const Vec2& p) { return Vec2{p.x * 2.0f, p.y}; }, 1.0));
    CHECK(render_ok(scene, 1.0));
    Vec2 lo{}, hi{};
    CHECK(square->world_bounds(lo, hi));
    CHECK_NEAR(hi.x - lo.x, 4.0, 1e-3);
    CHECK_NEAR(hi.y - lo.y, 2.0, 1e-3);

    // ApplyMethod：改颜色 + 平移
    auto dot = make_dot(0.2f);
    Scene s2(160, 160, 30);
    s2.add(dot);
    s2.play(ApplyMethod(dot, [](Mobject& o) { o.set_color(RED); o.shift(Vec2{1.0f, 1.0f}); }, 1.0));
    CHECK(render_ok(s2, 1.0));
    CHECK_NEAR(dot->position().x, 1.0, 1e-4);
    CHECK_NEAR(dot->color().r, RED.r, 1e-4);
    CHECK_NEAR(dot->color().g, RED.g, 1e-4);

    // Group 逐子对象插值
    auto g1 = std::make_shared<Group>();
    auto g2 = std::make_shared<Group>();
    auto d1 = make_dot(0.2f);
    auto d2 = make_dot(0.2f);
    d2->move_to(Vec2{2.0f, 0.0f});
    g1->add(d1);
    g2->add(d2);
    g1->blend(*g1, *g2, 0.5f);
    CHECK_NEAR(g1->children()[0]->position().x, 1.0, 1e-4);

    // Uncreate：反向擦除
    Scene s3(160, 160, 30);
    auto sq = make_square(1.0f);
    s3.add(sq);
    auto un = Uncreate(sq, 1.0);
    un.set_easing(easing::linear);
    s3.play(un);
    CHECK(render_ok(s3, 0.5));
    CHECK_NEAR(sq->draw_progress(), 0.5, 1e-3);
    CHECK_NEAR(sq->opacity(), 0.5, 1e-3);

    // ShowIncreasingSubsets：alpha 0.5 时显示前一半子对象
    Scene s4(160, 160, 30);
    auto group = std::make_shared<Group>();
    for (int i = 0; i < 4; ++i) group->add(make_dot(0.15f));
    s4.add(group);
    auto show = ShowIncreasingSubsets(group, 1.0);
    show.set_easing(easing::linear);
    s4.play(show);
    CHECK(render_ok(s4, 0.5));
    CHECK_NEAR(group->children()[0]->opacity(), 1.0, 1e-4);
    CHECK_NEAR(group->children()[1]->opacity(), 1.0, 1e-4);
    CHECK_NEAR(group->children()[2]->opacity(), 0.0, 1e-4);
    CHECK_NEAR(group->children()[3]->opacity(), 0.0, 1e-4);

    // Flash：场景里多出一个扩散环，中段可见、结束时透明
    Scene s5(160, 160, 30);
    auto center = make_dot(0.2f);
    center->move_to(Vec2{1.0f, -0.5f});
    s5.add(center);
    CHECK(s5.objects().size() == 1u);
    auto flash = Flash(center, YELLOW, 1.0f, 1.0);
    flash.set_easing(easing::linear);
    s5.play(flash);
    CHECK(s5.objects().size() == 2u);
    CHECK(render_ok(s5, 0.5));
    if (s5.objects().size() == 2u) {
        const MobjectPtr& ring = s5.objects()[1];
        CHECK_NEAR(ring->opacity(), 0.5, 1e-3);
        CHECK_NEAR(ring->position().x, 1.0, 1e-3);
        CHECK_NEAR(ring->position().y, -0.5, 1e-3);
    }
    CHECK(render_ok(s5, 1.0));
    if (s5.objects().size() == 2u) CHECK_NEAR(s5.objects()[1]->opacity(), 0.0, 1e-4);

    // CircleIndicate：环大小跟随目标包围盒
    Scene s6(160, 160, 30);
    auto wide = make_rectangle(2.0f, 1.0f);
    s6.add(wide);
    auto ind = CircleIndicate(wide, ORANGE, 1.0, 0.25f);
    ind.set_easing(easing::linear);
    s6.play(ind);
    CHECK(render_ok(s6, 0.5));
    if (s6.objects().size() == 2u) {
        const MobjectPtr& ring = s6.objects()[1];
        CHECK(ring->scale_factor() > 1.0f);  // 包围半径约 1.15，扩散中
        CHECK_NEAR(ring->opacity(), 0.5, 1e-3);
    }
}

// ---------------------------------------------------------------------------
// 新几何：DashedLine / Star / Triangle / SurroundingRectangle / apply_matrix
// ---------------------------------------------------------------------------
void test_geometry() {
    std::printf("[geometry]\n");
    DashedLine dashed(Vec2{0.0f, 0.0f}, Vec2{2.0f, 0.0f}, 0.3f, 0.1f);
    CHECK(dashed.dash_count() == 5u);  // 0, 0.4, 0.8, 1.2, 1.6
    CHECK(dashed.filled() == false && dashed.stroke_width() > 0.0f);

    Star star(5, 1.0f, 0.45f);
    CHECK(star.point_count() == 5);
    CHECK(star.points().size() == 10u);

    Triangle tri(2.0f);
    CHECK(tri.sides() == 3);
    CHECK_NEAR(tri.radius(), 2.0 / 1.7320508, 1e-4);

    auto square = make_square(2.0f);
    SurroundingRectangle box(square, 0.25f, YELLOW, 0.04f);
    Vec2 lo{}, hi{};
    CHECK(box.world_bounds(lo, hi));
    CHECK_NEAR(lo.x, -1.25, 1e-4);
    CHECK_NEAR(hi.x, 1.25, 1e-4);
    CHECK_NEAR(hi.y, 1.25, 1e-4);
    CHECK(box.filled() == false);

    auto rect = make_square(1.0f);
    rect->apply_matrix(2.0f, 0.0f, 0.0f, 3.0f);
    CHECK(rect->world_bounds(lo, hi));
    CHECK_NEAR(hi.x - lo.x, 2.0, 1e-4);
    CHECK_NEAR(hi.y - lo.y, 3.0, 1e-4);
}

// ---------------------------------------------------------------------------
// 向量场 / 极坐标 / 复平面 / 柱状图
// ---------------------------------------------------------------------------
void test_math_objects() {
    std::printf("[math_objects]\n");
    Axes axes(-2.0f, 2.0f, -2.0f, 2.0f, 6.0f, 6.0f);
    VectorField field(axes, [](double x, double y) { return Vec2{static_cast<float>(y), static_cast<float>(-x)}; },
                      1.0, 1.0, 0.6);
    CHECK(field.arrow_count() == 24u);  // 5×5 格点，原点处向量为 0 不画

    PolarPlane polar(3.0f, 3, 12);
    CHECK(polar.ring_count() == 3 && polar.spoke_count() == 12);
    CHECK(polar.children().size() == 15u);

    ComplexPlane plane(3.0f, 2.0f);
    CHECK(plane.children().size() == 10u);  // 2 轴 + 4 实标签 + 4 虚标签

    BarChart chart({1.0f, 2.0f, 3.0f}, 0.7f, 0.2f, BLUE, 4.0f);
    CHECK(chart.bar_count() == 3u);
    CHECK_NEAR(chart.bar_height(2), 4.0, 1e-4);
    CHECK_NEAR(chart.bar_height(0), 4.0 / 3.0, 1e-4);
    CHECK(chart.bar_at(1) != nullptr);
    CHECK(chart.bar_at(9) == nullptr);
    Vec2 lo{}, hi{};
    CHECK(chart.world_bounds(lo, hi));
    CHECK_NEAR(hi.y - lo.y, 4.0, 1e-3);  // 最高的柱子撑满 max_height

    Scene scene(160, 120, 30);
    scene.add(std::make_shared<VectorField>(field), std::make_shared<PolarPlane>(polar),
              std::make_shared<BarChart>(chart), std::make_shared<ComplexPlane>(plane));
    CHECK(render_ok(scene, 0.0));
}

// ---------------------------------------------------------------------------
// 3D：球面、正多面体、3D 箭头、3D 标签
// ---------------------------------------------------------------------------
void test_3d_objects() {
    std::printf("[3d_objects]\n");
    const View3D view;

    auto sphere = make_sphere(Vec3{0.0f, 0.0f, 0.0f}, 1.5f, view);
    CHECK(sphere->face_count() == 28u * 18u);
    CHECK(sphere->visible_face_count() > 0u && sphere->visible_face_count() < sphere->face_count());

    auto cube = make_cube(Vec3{0.0f, 0.0f, 0.0f}, 2.0f, view);
    CHECK(cube->face_count() == 6u);
    CHECK(cube->visible_face_count() == 3u);  // 默认视角看到 3 个面
    CHECK(cube->depth_order().size() == 3u);

    CHECK(make_tetrahedron(Vec3{0, 0, 0}, 1.0f, view)->face_count() == 4u);
    CHECK(make_octahedron(Vec3{0, 0, 0}, 1.0f, view)->face_count() == 8u);
    CHECK(make_icosahedron(Vec3{0, 0, 0}, 1.0f, view)->face_count() == 20u);
    auto dodeca = make_dodecahedron(Vec3{0, 0, 0}, 1.0f, view);
    CHECK(dodeca->face_count() == 12u);
    CHECK(dodeca->visible_face_count() > 0u && dodeca->visible_face_count() < 12u);

    // Orbit 驱动多面体重投影
    Orbit orbit({cube}, 70.0f, 35.0f, 1.0);
    orbit.recapture_start();
    orbit.interpolate(1.0);
    CHECK_NEAR(cube->view().yaw_deg, 70.0, 1e-4);
    CHECK_NEAR(cube->view().pitch_deg, 35.0, 1e-4);
    CHECK(cube->visible_face_count() >= 1u && cube->visible_face_count() <= 4u);

    Arrow3D arrow(Vec3{0.0f, 0.0f, 0.0f}, Vec3{1.0f, 0.0f, 1.0f}, view);
    CHECK(arrow.extra_paths().size() == 4u);  // 四翼箭头
    CHECK(arrow.points().size() == 2u);

    auto label = make_label3d("A", Vec3{1.0f, 0.5f, 0.0f}, view);
    CHECK(bool(label));
    const Vec2 p = view.project(Vec3{1.0f, 0.5f, 0.0f});
    CHECK_NEAR(label->position().x, p.x, 1e-4);
    CHECK_NEAR(label->position().y, p.y, 1e-4);

    Scene scene(160, 120, 30);
    scene.add(cube);
    scene.add(sphere);
    scene.add(std::make_shared<Arrow3D>(arrow));
    CHECK(render_ok(scene, 0.0));
}

// ---------------------------------------------------------------------------
// 场景级 3D 相机（P0-2）与 ThreeDScene
// ---------------------------------------------------------------------------
void test_scene3d_camera() {
    std::printf("[scene3d]\n");
    const View3D default_view;

    // set_camera_orientation 立即作用于已有对象与新加入对象
    Scene scene(200, 150, 30);
    scene.set_camera_orientation(75.0f, -45.0f);
    CHECK_NEAR(scene.view3d()->yaw_deg, 75.0, 1e-4);
    CHECK_NEAR(scene.view3d()->pitch_deg, -45.0, 1e-4);

    auto cube = make_cube(Vec3{0, 0, 0}, 2.0f, default_view);
    scene.add(cube);
    CHECK_NEAR(cube->view().yaw_deg, 75.0, 1e-4);  // 加入即采用场景视角
    CHECK_NEAR(cube->view().pitch_deg, -45.0, 1e-4);

    auto sphere = make_sphere(Vec3{0, 0, 0}, 1.0f, default_view, BLUE, 12, 8);
    scene.add(sphere);
    CHECK_NEAR(sphere->view().yaw_deg, 75.0, 1e-4);
    CHECK_NEAR(sphere->view().pitch_deg, -45.0, 1e-4);

    // 再次修改：已有对象立刻跟着变
    scene.set_camera_orientation(20.0f, 30.0f);
    CHECK_NEAR(cube->view().yaw_deg, 20.0, 1e-4);
    CHECK_NEAR(cube->view().pitch_deg, 30.0, 1e-4);
    CHECK_NEAR(sphere->view().yaw_deg, 20.0, 1e-4);
    CHECK(render_ok(scene, 0.0));

    // 旧写法兼容：场景采纳第一个 3D 对象的视角，后来的对象自动对齐
    View3D custom;
    custom.yaw_deg = -52.0f;
    custom.pitch_deg = 24.0f;
    custom.viewport = Vec2{12.0f, 7.0f};
    Scene s2(160, 120, 30);
    auto c2 = make_cube(Vec3{0, 0, 0}, 1.0f, custom);
    auto c3 = make_cube(Vec3{1, 0, 0}, 1.0f, default_view);
    s2.add(c2);
    CHECK_NEAR(s2.view3d()->yaw_deg, -52.0, 1e-4);
    CHECK_NEAR(s2.view3d()->viewport.x, 12.0, 1e-4);
    s2.add(c3);
    CHECK_NEAR(c3->view().yaw_deg, -52.0, 1e-4);
    CHECK_NEAR(c3->view().viewport.x, 12.0, 1e-4);

    // Orbit 与 set_camera_orientation 连续衔接：Orbit 从当前场景视角出发
    Scene s3(160, 120, 30);
    auto c4 = make_cube(Vec3{0, 0, 0}, 1.0f, default_view);
    s3.add(c4);
    s3.set_camera_orientation(10.0f, 15.0f);
    s3.play(Orbit({c4}, 60.0f, 40.0f, 1.0));
    CHECK(render_ok(s3, 0.5));  // 默认缓动 smooth_step(0.5)=0.5 → 中途 yaw=35
    CHECK_NEAR(c4->view().yaw_deg, 35.0, 1e-3);
    CHECK_NEAR(c4->view().pitch_deg, 27.5, 1e-3);
    CHECK(render_ok(s3, 0.0));  // 起点不跳变：正好回到 set_camera_orientation 的角度
    CHECK_NEAR(c4->view().yaw_deg, 10.0, 1e-3);
    CHECK(render_ok(s3, 1.0));
    CHECK_NEAR(c4->view().yaw_deg, 60.0, 1e-3);
    CHECK_NEAR(c4->view().pitch_deg, 40.0, 1e-3);
    CHECK_NEAR(s3.view3d()->yaw_deg, 60.0, 1e-3);

    // ThreeDScene：move_camera 驱动场景里全部 3D 对象
    ThreeDScene tds(160, 120, 30);
    auto cube_t = make_cube(Vec3{0, 0, 0}, 1.5f, *tds.view3d());
    auto label_t = make_label3d("A", Vec3{1.0f, 0.0f, 0.0f}, *tds.view3d());
    tds.add(cube_t, label_t);
    tds.set_camera_orientation(30.0f, 20.0f);
    tds.move_camera(70.0f, 35.0f, 1.0);
    CHECK(render_ok(tds, 0.0));
    CHECK_NEAR(cube_t->view().yaw_deg, 30.0, 1e-3);
    CHECK_NEAR(label_t->position().x, cube_t->view().project(Vec3{1.0f, 0.0f, 0.0f}).x, 1e-3);
    CHECK(render_ok(tds, 1.0));
    CHECK_NEAR(cube_t->view().yaw_deg, 70.0, 1e-3);
    CHECK_NEAR(cube_t->view().pitch_deg, 35.0, 1e-3);
    const Vec2 pj = cube_t->view().project(Vec3{1.0f, 0.0f, 0.0f});
    CHECK_NEAR(label_t->position().x, pj.x, 1e-3);
    CHECK_NEAR(label_t->position().y, pj.y, 1e-3);
}

// ---------------------------------------------------------------------------
// Label3D 随 Orbit 自动重投影（P0-4）
// ---------------------------------------------------------------------------
void test_label3d_follow() {
    std::printf("[label3d]\n");
    const View3D view{};
    const Vec3 anchor{1.0f, 0.5f, 0.0f};

    auto handle = make_label3d("A", anchor, view);
    auto* label = dynamic_cast<Label3D*>(handle.get());
    CHECK(label != nullptr);
    if (label) {
        const Vec2 p0 = view.project(anchor);
        CHECK_NEAR(label->position().x, p0.x, 1e-4);
        CHECK_NEAR(label->position().y, p0.y, 1e-4);
        CHECK_NEAR(label->anchor().x, anchor.x, 1e-6);

        // 屏幕偏移
        label->set_offset(Vec2{0.2f, -0.1f});
        CHECK_NEAR(label->position().x, p0.x + 0.2f, 1e-4);
        CHECK_NEAR(label->position().y, p0.y - 0.1f, 1e-4);

        // 换视角：叠加偏移后重新投影
        View3D v2 = view;
        v2.yaw_deg = 80.0f;
        v2.pitch_deg = 30.0f;
        label->set_view(v2);
        const Vec2 p2 = v2.project(anchor);
        CHECK_NEAR(label->position().x, p2.x + 0.2f, 1e-4);
        CHECK_NEAR(label->position().y, p2.y - 0.1f, 1e-4);
        label->set_offset(Vec2{0.0f, 0.0f});
    }

    // 场景里：Orbit 只列出立方体，标签自动跟随锚点（无需列入 Orbit）
    Scene scene(200, 150, 30);
    auto cube = make_cube(Vec3{0, 0, 0}, 2.0f, view);
    auto lbl = make_label3d("V", Vec3{1.0f, 1.0f, 1.0f}, view);
    scene.add(cube, lbl);
    CHECK_NEAR(scene.view3d()->yaw_deg, view.yaw_deg, 1e-6);
    scene.play(Orbit({cube}, 80.0f, 30.0f, 1.0));
    CHECK(render_ok(scene, 1.0));
    CHECK_NEAR(cube->view().yaw_deg, 80.0, 1e-3);
    CHECK_NEAR(cube->view().pitch_deg, 30.0, 1e-3);
    const View3D& now = cube->view();
    const Vec2 pv = now.project(Vec3{1.0f, 1.0f, 1.0f});
    CHECK_NEAR(lbl->position().x, pv.x, 1e-3);
    CHECK_NEAR(lbl->position().y, pv.y, 1e-3);

    // 中途时刻同样贴合；且同一时刻重复渲染结果一致（确定性）
    CHECK(render_ok(scene, 0.4));
    CHECK(cube->view().yaw_deg > 35.0 && cube->view().yaw_deg < 80.0);
    const Vec2 pm = cube->view().project(Vec3{1.0f, 1.0f, 1.0f});
    CHECK_NEAR(lbl->position().x, pm.x, 1e-3);
    CHECK_NEAR(lbl->position().y, pm.y, 1e-3);
    const Vec2 pa = lbl->position();
    CHECK(render_ok(scene, 0.4));
    CHECK_NEAR(lbl->position().x, pa.x, 1e-6);
    CHECK_NEAR(lbl->position().y, pa.y, 1e-6);
}

// ---------------------------------------------------------------------------
// 通用 3D 深度排序与深度雾化（P0-3）
// ---------------------------------------------------------------------------
void test_depth_sort_and_fog() {
    std::printf("[depth3d]\n");
    const View3D view;

    // 多面体：每个可见面一个图元（填充 + 描边合并在一起）
    auto cube = make_cube(Vec3{0, 0, 0}, 2.0f, view);
    std::vector<Primitive3D> prims;
    cube->collect_primitives_3d(prims);
    CHECK(prims.size() == cube->visible_face_count());
    CHECK(!prims.empty() && prims[0].fill && !prims[0].contours.empty());
    CHECK(!prims.empty() && prims[0].stroke_width > 0.0f);
    float face_min = 1e9f, face_max = -1e9f;
    for (const auto& p : prims) {
        face_min = std::min(face_min, p.depth);
        face_max = std::max(face_max, p.depth);
    }
    CHECK(face_max - face_min > 0.1f);

    // 曲面：图元数 = 可见面数（背面剔除生效）
    auto sphere = make_sphere(Vec3{0, 0, 0}, 1.0f, view, BLUE, 10, 6);
    std::vector<Primitive3D> sprims;
    sphere->collect_primitives_3d(sprims);
    CHECK(sprims.size() == sphere->visible_face_count());

    // 空间曲线：逐段拆图元，深度覆盖前后范围
    auto ring = std::make_shared<SpaceCurve>(
        [](double t) {
            return Vec3{static_cast<float>(std::cos(t)), static_cast<float>(std::sin(t)), 0.0f};
        },
        0.0, 2.0 * PI, 33, view, YELLOW, 0.04f);
    std::vector<Primitive3D> cprims;
    ring->collect_primitives_3d(cprims);
    CHECK(cprims.size() == 32u);
    float cmin = cprims[0].depth, cmax = cprims[0].depth;
    for (const auto& p : cprims) {
        cmin = std::min(cmin, p.depth);
        cmax = std::max(cmax, p.depth);
        CHECK(!p.fill && p.points.size() == 2u);
    }
    CHECK(cmax - cmin > 0.5f);

    // 穿过立方体的直线：有的段在最近面之前、有的段在最远面之后 → 可以正确互相遮挡
    auto through = std::make_shared<SpaceCurve>(
        [](double t) { return Vec3{static_cast<float>(t), 0.0f, 0.0f}; }, -2.0, 2.0, 17, view,
        CYAN, 0.05f);
    std::vector<Primitive3D> tprims;
    through->collect_primitives_3d(tprims);
    bool in_front = false, behind = false;
    for (const auto& p : tprims) {
        if (p.depth < face_min) in_front = true;
        if (p.depth > face_max) behind = true;
    }
    CHECK(in_front && behind);

    // 箭头：主线 + 四翼 = 5 个图元
    Arrow3D arrow(Vec3{0, 0, 0}, Vec3{1, 0, 1}, view);
    std::vector<Primitive3D> aprims;
    arrow.collect_primitives_3d(aprims);
    CHECK(aprims.size() == 5u);

    // 雾化改变画面（与无雾对比）；关闭后恢复
    Scene scene(160, 120, 30);
    scene.add(cube, through);
    CHECK(render_ok(scene, 0.0));
    const auto plain = scene.canvas().pixels();
    scene.set_fog(4.0f, 12.0f, 1.0f);
    CHECK(render_ok(scene, 0.0));
    const auto fogged = scene.canvas().pixels();
    CHECK(fogged != plain);
    scene.clear_fog();
    CHECK(render_ok(scene, 0.0));
    CHECK(scene.canvas().pixels() == plain);
}

// ---------------------------------------------------------------------------
// Table / MathTable / Code
// ---------------------------------------------------------------------------
void test_table_and_code() {
    std::printf("[table_and_code]\n");
    Table table({{"a", "b"}, {"c", "d"}});
    CHECK(table.rows() == 2u && table.cols() == 2u);
    CHECK(table.children().size() == 3u + 3u + 4u);  // 横线 3 + 竖线 3 + 文本 4
    CHECK(bool(table.cell(0, 0)) && bool(table.cell(1, 1)));
    CHECK(!table.cell(5, 5));

    MathTable mtable({{"x^2", "\\frac{1}{2}"}, {"\\sqrt{3}", "\\pi"}});
    CHECK(mtable.rows() == 2u && bool(mtable.cell(1, 0)));
    CHECK(mtable.cell(0, 1) != nullptr);

    Code code("for (int i = 0; i < n; ++i) {\n    sum += i;\n}");
    CHECK(code.line_count() == 3u);
    CHECK(code.children().size() == 4u);  // 背景 + 3 行
    CHECK(bool(code.line_at(1)));
    CHECK(code.block_width() > 0.0f && code.block_height() > 0.0f);

    Scene scene(200, 150, 30);
    scene.add(std::make_shared<Table>(table), std::make_shared<MathTable>(mtable),
              std::make_shared<Code>(code));
    CHECK(render_ok(scene, 0.0));
}

// ---------------------------------------------------------------------------
// 字体切换：\mathbb / \mathcal / \mathbf / \mathtt
// ---------------------------------------------------------------------------
void test_font_switches() {
    std::printf("[fonts]\n");
    auto plain = std::make_shared<MathText>("R", 1.0f);
    auto blackboard = std::make_shared<MathText>("\\mathbb{R}", 1.0f);
    const auto g0 = plain->fill_groups();
    const auto g1 = blackboard->fill_groups();
    CHECK(!g0.empty() && !g1.empty());
    if (!g0.empty() && !g1.empty()) {
        // KaTeX_AMS 的双线体 R 比普通 R 的轮廓更多（双线字形有更多孔洞）
        CHECK(g1[0].size() > g0[0].size());
    }

    auto cal = std::make_shared<MathText>("\\mathcal{F}", 1.0f);
    auto bold = std::make_shared<MathText>("\\mathbf{x}", 1.0f);
    auto mono = std::make_shared<MathText>("\\mathtt{a}", 1.0f);
    CHECK(!cal->fill_groups().empty());
    CHECK(!bold->fill_groups().empty());
    CHECK(!mono->fill_groups().empty());
    CHECK(cal->group_keys().size() == cal->fill_groups().size());

    // Text 的等宽字体族
    auto tt = std::make_shared<Text>("ab", 0.5f);
    tt->set_family(FontFamily::Typewriter);
    CHECK(tt->family() == FontFamily::Typewriter);
    CHECK(!tt->fill_groups().empty());
}

// ---------------------------------------------------------------------------
// 命令行配置
// ---------------------------------------------------------------------------
void test_config() {
    std::printf("[config]\n");
    const char* args[] = {"prog", "-ql", "-p", "-o", "out.mp4", "--fps", "24", "scene"};
    std::vector<char*> argv;
    for (const char* a : args) argv.push_back(const_cast<char*>(a));
    const RenderConfig cfg = parse_cli(static_cast<int>(argv.size()), argv.data());
    CHECK(cfg.width == 854 && cfg.height == 480);
    CHECK(cfg.fps == 24);  // --fps 覆盖档位
    CHECK(cfg.preview);
    CHECK(cfg.output == "out.mp4");

    RenderConfig c2;
    CHECK(c2.set_quality("-qh"));
    CHECK(c2.width == 1920 && c2.height == 1080 && c2.fps == 60);
    CHECK(!c2.set_quality("-qx"));
    CHECK(c2.fps == 60);  // 未知档位不改动

    const char* args2[] = {"prog", "--resolution", "640x360", "--save_last_frame"};
    std::vector<char*> argv2;
    for (const char* a : args2) argv2.push_back(const_cast<char*>(a));
    const RenderConfig c3 = parse_cli(static_cast<int>(argv2.size()), argv2.data());
    CHECK(c3.width == 640 && c3.height == 360 && c3.save_last_frame);
    CHECK(c3.quality == "-qm");  // 默认档位
}

// ---------------------------------------------------------------------------
// P1-7 数值与状态动画：CountInFrom / UpdateFromAlphaFunc / AlwaysRedraw / Restore / FocusOn
// ---------------------------------------------------------------------------
void test_state_animations() {
    std::printf("[state animations]\n");

    // CountInFrom（ValueTracker）：从 start 数到目标当前值
    auto tracker = std::make_shared<ValueTracker>(12.0);
    CountInFrom cf(tracker, 0.0, 1.0);
    CHECK_NEAR(cf.target_value(), 12.0, 1e-9);
    cf.interpolate(0.0);
    CHECK_NEAR(tracker->get_value(), 0.0, 1e-9);
    cf.interpolate(0.5);
    CHECK_NEAR(tracker->get_value(), 6.0, 1e-9);
    cf.interpolate(1.0);
    CHECK_NEAR(tracker->get_value(), 12.0, 1e-9);

    // CountInFrom（DecimalNumber）：显示文字同步刷新
    auto dn = std::make_shared<DecimalNumber>(10.0, 2);
    CountInFrom cnd(dn, 3.0, 0.8);
    CHECK_NEAR(cnd.start_value(), 3.0, 1e-9);
    CHECK_NEAR(cnd.target_value(), 10.0, 1e-9);
    cnd.interpolate(0.5);
    CHECK_NEAR(dn->get_value(), 6.5, 1e-9);
    CHECK(dn->content() == "6.50");
    cnd.interpolate(1.0);
    CHECK(dn->content() == "10.00");

    // Scene 驱动 + 乱序渲染确定性
    Scene cs(160, 120, 30);
    auto tr = std::make_shared<ValueTracker>(12.0);
    cs.add(tr);
    cs.play(CountInFrom(tr, 0.0, 1.0));
    CHECK(render_ok(cs, 1.0));
    CHECK_NEAR(tr->get_value(), 12.0, 1e-6);
    CHECK(render_ok(cs, 0.5));
    CHECK_NEAR(tr->get_value(), 6.0, 1e-6);
    CHECK(render_ok(cs, 0.0));
    CHECK_NEAR(tr->get_value(), 0.0, 1e-6);
    CHECK(render_ok(cs, 0.5));
    CHECK_NEAR(tr->get_value(), 6.0, 1e-6);

    // UpdateFromAlphaFunc：每帧按 alpha 原地更新，幂等可复现
    auto uc = make_circle(0.5f);
    UpdateFromAlphaFunc upd(
        uc,
        [](Mobject& m, float a) {
            m.move_to(Vec2{a * 4.0f, 0.0f});
            m.set_opacity(a);
        },
        2.0);
    upd.interpolate(0.0);
    CHECK_NEAR(uc->position().x, 0.0, 1e-5);
    CHECK_NEAR(uc->opacity(), 0.0, 1e-5);
    upd.interpolate(0.5);
    CHECK_NEAR(uc->position().x, 2.0, 1e-5);
    CHECK_NEAR(uc->opacity(), 0.5, 1e-5);
    upd.interpolate(1.0);
    CHECK_NEAR(uc->position().x, 4.0, 1e-5);
    CHECK_NEAR(uc->opacity(), 1.0, 1e-5);
    CHECK(uc->updater_count() == 0);  // 声明式实现不残留 updater

    Scene us(160, 120, 30);
    auto uc2 = make_circle(0.4f);
    us.add(uc2);
    us.play(UpdateFromAlphaFunc(uc2, [](Mobject& m, float a) {
        m.move_to(Vec2{a * 3.0f, 0.0f});
    }, 1.0));
    CHECK(render_ok(us, 1.0));
    CHECK_NEAR(uc2->position().x, 3.0, 1e-4);
    CHECK(render_ok(us, 0.5));
    CHECK_NEAR(uc2->position().x, 1.5, 1e-4);
    CHECK(render_ok(us, 1.0));
    CHECK_NEAR(uc2->position().x, 3.0, 1e-4);

    // AlwaysRedraw：常驻 updater 用场景绝对时间更新，永不移除
    auto ac = make_circle(0.5f);
    AlwaysRedraw ar(ac, [](Mobject& m, double t) { m.move_to(Vec2{static_cast<float>(t * 2.0), 0.0f}); });
    CHECK(ar.clone() != nullptr);
    Scene as(160, 120, 30);
    as.add(ac);
    as.play(ar);
    CHECK(ac->updater_count() == 1);
    CHECK(render_ok(as, 0.75));
    CHECK_NEAR(ac->position().x, 1.5, 1e-4);
    CHECK(render_ok(as, 0.25));
    CHECK_NEAR(ac->position().x, 0.5, 1e-4);
    CHECK(render_ok(as, 0.75));
    CHECK_NEAR(ac->position().x, 1.5, 1e-4);
    CHECK(ac->updater_count() == 1);  // 永不移除

    // Restore：恢复构造时的快照（位置 / 缩放 / 颜色）
    auto rc = make_circle(1.0f);
    const Color original_color = rc->color();
    auto back = Restore(rc);
    CHECK(bool(back.snapshot()));
    rc->move_to(Vec2{5.0f, 2.0f});
    rc->scale_by(2.0f);
    rc->set_color(Color{0.9f, 0.1f, 0.1f, 1.0f});
    back.interpolate(0.0);
    CHECK_NEAR(rc->position().x, 5.0, 1e-4);  // 未开始不改
    back.interpolate(1.0);
    CHECK_NEAR(rc->position().x, 0.0, 1e-4);
    CHECK_NEAR(rc->scale_factor(), 1.0, 1e-5);
    CHECK_NEAR(rc->color().r, original_color.r, 1e-5);
    CHECK_NEAR(rc->color().g, original_color.g, 1e-5);

    // Restore 接在 UpdateFromAlphaFunc 后面：动画播完把对象拉回原来的位置
    Scene rs(160, 120, 30);
    auto sq = make_square(0.6f);
    rs.add(sq);
    auto rb = Restore(sq);
    rs.play(UpdateFromAlphaFunc(sq, [](Mobject& m, float a) {
        m.move_to(Vec2{a * 4.0f, 0.0f});
    }, 1.0));
    rs.play(rb, 0.0);
    CHECK(render_ok(rs, 0.5));
    CHECK_NEAR(sq->position().x, 2.0, 1e-4);
    CHECK(render_ok(rs, 1.0));
    CHECK_NEAR(sq->position().x, 0.0, 1e-4);

    // FocusOn：把相机中心 / 宽度对准目标包围盒 + buff（按宽高比容纳高度）
    Scene fs(320, 180, 30);  // 16:9
    auto sq2 = make_square(2.0f);
    sq2->move_to(Vec2{3.0f, 1.0f});
    fs.add(sq2);
    FocusOn fo(fs.camera(), sq2, 0.5f, 1.0);
    CHECK_NEAR(fo.focus_center().x, 3.0, 1e-4);
    CHECK_NEAR(fo.focus_center().y, 1.0, 1e-4);
    // 宽 2+1=3，高 2+1=3，16:9 下要装下高 3 需要宽度 3*16/9
    CHECK_NEAR(fo.focus_world_width(), 3.0 * 16.0 / 9.0, 1e-3);
    fs.play(fo, 1.0);
    CHECK(render_ok(fs, 0.5));
    CHECK_NEAR(fs.camera()->center().x, 1.5, 1e-3);
    const float expect_mid = std::sqrt(14.0f * (3.0f * 16.0f / 9.0f));
    CHECK_NEAR(fs.camera()->world_width(), expect_mid, 1e-2);
    CHECK(render_ok(fs, 1.0));
    CHECK_NEAR(fs.camera()->center().x, 3.0, 1e-4);
    CHECK_NEAR(fs.camera()->center().y, 1.0, 1e-4);
    CHECK_NEAR(fs.camera()->world_width(), 3.0 * 16.0 / 9.0, 1e-3);
    CHECK(render_ok(fs, 0.0));
    CHECK_NEAR(fs.camera()->center().x, 0.0, 1e-4);
    CHECK_NEAR(fs.camera()->world_width(), 14.0, 1e-3);

    // 便捷方法 Scene::focus_on
    Scene fs2(320, 180, 30);
    auto d = make_circle(1.0f);
    fs2.add(d);
    fs2.focus_on(d, 0.2f, 0.5);
    CHECK(render_ok(fs2, 0.5));
    CHECK_NEAR(fs2.camera()->world_width(), 2.4f * 16.0f / 9.0f, 1e-3);
    // 可放进 Succession
    auto seq = succession(FocusOn(fs2.camera(), d, 0.2f, 1.0, 16.0f / 9.0f),
                          CameraTo(fs2.camera(), Vec2{0.0f, 0.0f}, 14.0f, 1.0));
    CHECK_NEAR(seq.duration(), 2.0, 1e-6);
}

// ---------------------------------------------------------------------------
// P1-6 MovingCameraScene / ZoomedScene
// ---------------------------------------------------------------------------
void test_moving_and_zoomed_scene() {
    std::printf("[moving/zoomed scene]\n");

    MovingCameraScene ms(320, 180, 30);
    auto cam = ms.get_moving_camera();
    CHECK(cam != nullptr && cam == ms.camera());
    auto sq = make_square(1.0f);
    sq->move_to(Vec2{2.0f, 0.0f});
    ms.add(sq);
    ms.move_camera(Vec2{2.0f, 0.0f}, 4.0f, 1.0);
    CHECK_NEAR(ms.duration(), 1.0, 1e-6);
    CHECK(render_ok(ms, 0.5));
    CHECK_NEAR(cam->center().x, 1.0, 1e-4);
    CHECK_NEAR(cam->world_width(), std::sqrt(14.0f * 4.0f), 1e-2);
    CHECK_NEAR(sq->position().x, 2.0, 1e-5);  // 对象坐标不受相机影响
    CHECK(render_ok(ms, 0.0));
    CHECK_NEAR(cam->center().x, 0.0, 1e-4);
    CHECK_NEAR(cam->world_width(), 14.0, 1e-3);
    CHECK(render_ok(ms, 1.0));
    CHECK_NEAR(cam->center().x, 2.0, 1e-4);
    CHECK_NEAR(cam->world_width(), 4.0, 1e-4);

    ms.reset_camera();
    CHECK_NEAR(cam->center().x, 0.0, 1e-5);
    CHECK_NEAR(cam->world_width(), 14.0, 1e-4);

    // focus_on
    MovingCameraScene fs(320, 180, 30);
    auto sq2 = make_square(1.0f);
    sq2->move_to(Vec2{-2.0f, 1.0f});
    fs.add(sq2);
    fs.focus_on(sq2, 0.5f, 0.5);
    CHECK(render_ok(fs, 0.5));
    CHECK_NEAR(fs.camera()->center().x, -2.0, 1e-4);
    CHECK_NEAR(fs.camera()->center().y, 1.0, 1e-4);
    // 宽 2、高 2，16:9 下宽 = 2*16/9
    CHECK_NEAR(fs.camera()->world_width(), 2.0 * 16.0 / 9.0, 1e-3);

    // ZoomedScene：设置窗口 → 激活 → 取景相机宽度按放大倍率计算
    ZoomedScene zs(240, 160, 30);
    auto small = make_square(0.6f);
    small->set_color(WHITE);
    zs.add(small);
    zs.set_zoom_window(150, 90, 60, 50);
    zs.set_zoom_border(WHITE, 2.0f);
    zs.activate_zooming();
    CHECK(zs.zooming_active());
    auto zcam = zs.get_zoomed_camera();
    CHECK(zcam != nullptr);
    const float expect_zoom_w = 14.0f * (60.0f / 240.0f) / 2.5f;  // 1.4
    CHECK_NEAR(zcam->world_width(), expect_zoom_w, 1e-3);
    CHECK_NEAR(zcam->center().x, 0.0, 1e-6);
    CHECK(render_ok(zs, 0.0));
    const int zoom_bright_inside = bright_in(zs.canvas(), 154, 94, 206, 136, 200);
    CHECK(zoom_bright_inside > 250);  // 0.6 世界单位在放大框里约 26px 宽
    const auto on_pixels = zs.canvas().pixels();

    // 关闭放大框重画同一帧：窗口外像素必须完全一致，窗口内因放大而不同
    zs.deactivate_zooming();
    CHECK(!zs.zooming_active());
    CHECK(render_ok(zs, 0.0));
    const auto off_pixels = zs.canvas().pixels();
    int diff_inside = 0;
    int diff_outside = 0;
    for (int y = 0; y < 160; ++y) {
        for (int x = 0; x < 240; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * 240 + x) * 4;
            bool differs = false;
            for (int k = 0; k < 3; ++k) differs = differs || on_pixels[i + k] != off_pixels[i + k];
            const bool inside = (x >= 150 && x <= 209 && y >= 90 && y <= 139);
            if (!differs) continue;
            if (inside) ++diff_inside; else ++diff_outside;
        }
    }
    CHECK(diff_outside == 0);
    CHECK(diff_inside > 800);
    // 重新开启放大框后测边框
    zs.activate_zooming();
    CHECK(render_ok(zs, 0.0));
    CHECK(zs.canvas().pixels()[ (static_cast<std::size_t>(90)*240 + 150)*4 ] > 200);

    // 取景相机动画 + 乱序渲染确定性
    ZoomedScene zs2(240, 160, 30);
    auto sq3 = make_square(0.6f);
    sq3->set_color(WHITE);
    zs2.add(sq3);
    zs2.set_zoom_window(150, 90, 60, 50);
    zs2.activate_zooming();
    zs2.move_zoomed_camera(Vec2{1.0f, 0.5f}, 2.0f, 1.0);
    CHECK_NEAR(zs2.duration(), 1.0, 1e-6);
    auto zc2 = zs2.get_zoomed_camera();
    const float w0 = 14.0f * (60.0f / 240.0f) / 2.5f;
    CHECK(render_ok(zs2, 0.5));
    CHECK_NEAR(zc2->center().x, 0.5, 1e-3);
    CHECK_NEAR(zc2->center().y, 0.25, 1e-3);
    CHECK_NEAR(zc2->world_width(), std::sqrt(w0 * 2.0f), 1e-2);
    CHECK(render_ok(zs2, 0.0));
    CHECK_NEAR(zc2->center().x, 0.0, 1e-4);
    CHECK_NEAR(zc2->world_width(), w0, 1e-3);
    CHECK(render_ok(zs2, 1.0));
    CHECK_NEAR(zc2->center().x, 1.0, 1e-3);
    CHECK_NEAR(zc2->world_width(), 2.0, 1e-3);

    // 窗口越界自动裁剪，绝不溢出屏幕
    ZoomedScene zs3(240, 160, 30);
    auto sq4 = make_square(0.6f);
    sq4->set_color(WHITE);
    zs3.add(sq4);
    zs3.set_zoom_window(220, 140, 80, 80);  // 右下角越界 → 裁成 20×20
    zs3.activate_zooming();
    CHECK(render_ok(zs3, 0.0));
    const auto clipped = zs3.canvas().pixels();
    zs3.deactivate_zooming();
    CHECK(render_ok(zs3, 0.0));
    const auto plain = zs3.canvas().pixels();
    int outside_diff = 0;
    for (int y = 0; y < 160; ++y) {
        for (int x = 0; x < 240; ++x) {
            const bool inside = (x >= 220 && x <= 239 && y >= 140 && y <= 159);
            if (inside) continue;
            const std::size_t i = (static_cast<std::size_t>(y) * 240 + x) * 4;
            if (clipped[i] != plain[i] || clipped[i + 1] != plain[i + 1] ||
                clipped[i + 2] != plain[i + 2]) {
                ++outside_diff;
            }
        }
    }
    CHECK(outside_diff == 0);
    CHECK(clipped[(static_cast<std::size_t>(141) * 240 + 221) * 4] > 200);  // 边框落到裁剪后的区域

    // set_zoomed_camera：直接设取景位置 / 宽度，初始快照同步（渲染还原不回跳）
    ZoomedScene zs4(240, 160, 30);
    zs4.add(sq4);
    zs4.set_zoom_window(150, 90, 60, 50);
    zs4.activate_zooming();
    zs4.set_zoomed_camera(Vec2{1.0f, -0.5f}, 3.0f);
    auto zc4 = zs4.get_zoomed_camera();
    CHECK_NEAR(zc4->center().x, 1.0, 1e-5);
    CHECK_NEAR(zc4->center().y, -0.5, 1e-5);
    CHECK_NEAR(zc4->world_width(), 3.0, 1e-4);
    CHECK(render_ok(zs4, 0.0));
    CHECK_NEAR(zc4->center().x, 1.0, 1e-5);
    CHECK_NEAR(zc4->world_width(), 3.0, 1e-4);
    zs4.move_zoomed_camera(Vec2{2.0f, 0.0f}, 2.0f, 1.0);
    CHECK(render_ok(zs4, 0.5));
    CHECK_NEAR(zc4->center().x, 1.5, 1e-3);
    CHECK_NEAR(zc4->center().y, -0.25, 1e-3);
    CHECK_NEAR(zc4->world_width(), std::sqrt(6.0f), 1e-2);
}

// ---------------------------------------------------------------------------
// P1-1 Write / ShowPartial / ShowPassingFlash
// ---------------------------------------------------------------------------
void test_partial_write() {
    std::printf("[write/partial]\n");

    // Write：文字逐字形显现（t=0 空，中途只有前几个字，t=1 全满）
    auto formula = std::make_shared<MathText>("E = mc^2", 1.0f);
    const std::size_t total = formula->fill_groups().size();
    CHECK(total > 4);
    Write w(formula, 1.0);
    CHECK(w.per_glyph());
    w.interpolate(0.0);
    CHECK(formula->fill_groups().empty());
    CHECK_NEAR(formula->draw_progress(), 0.0, 1e-6);
    w.interpolate(0.3);
    const std::size_t part = formula->fill_groups().size();
    CHECK(part > 0 && part < total);
    CHECK_NEAR(formula->draw_progress(), 0.3, 1e-6);
    w.interpolate(1.0);
    CHECK(formula->fill_groups().size() == total);
    CHECK_NEAR(formula->opacity(), 1.0, 1e-6);

    // Write 对普通路径退化成 Create
    auto circle = make_circle(0.8f);
    Write wc(circle, 1.0);
    CHECK(!wc.per_glyph());
    wc.interpolate(0.5);
    CHECK_NEAR(circle->draw_progress(), 0.5, 1e-6);
    CHECK_NEAR(circle->opacity(), 0.5, 1e-6);

    // 场景中渲染：t=0 全黑，t=0.5 有字，t=1 字数更多（字节数/亮像素增加）
    Scene ws(240, 120, 30);
    auto ft = std::make_shared<MathText>("E = mc^2", 1.0f);
    ws.add(ft);
    ws.play(Write(ft, 1.0));
    CHECK(ws.render_frame(kTmp + "/write_0.png", 0.0));
    const int px0 = bright_in(ws.canvas(), 0, 0, 239, 119);
    CHECK(px0 == 0);
    CHECK(ws.render_frame(kTmp + "/write_mid.png", 0.5));
    const int pxm = bright_in(ws.canvas(), 0, 0, 239, 119);
    CHECK(pxm > 0);
    const std::size_t groups_mid = ft->fill_groups().size();
    CHECK(groups_mid > 0 && groups_mid < total);
    CHECK(ws.render_frame(kTmp + "/write_1.png", 1.0));
    const int px1 = bright_in(ws.canvas(), 0, 0, 239, 119);
    CHECK(px1 > pxm);
    CHECK(ft->fill_groups().size() == total);

    // ShowPartial：只画 25%~50% 那一段圆弧（圆心 (0,0) r=1，对应第二象限）
    Scene ss(200, 200, 30);
    auto arc = make_circle(1.0f);
    arc->set_fill(false);
    arc->set_stroke(WHITE, 0.12f);
    ss.add(arc);
    ss.play(ShowPartial(arc, 0.25f, 0.5f), 1.0);
    CHECK(ss.render_frame(kTmp + "/partial.png", 0.5));
    CHECK_NEAR(arc->draw_start(), 0.25, 1e-6);
    CHECK_NEAR(arc->draw_progress(), 0.5, 1e-6);
    CHECK(arc->is_partially_drawn());
    // 圆心像素 (100,100)，半径约 14.3px；第二象限弧：x<96,y<96 有像素
    const int q2 = bright_in(ss.canvas(), 84, 84, 96, 96);
    const int q1 = bright_in(ss.canvas(), 104, 84, 118, 96);
    const int q3 = bright_in(ss.canvas(), 84, 104, 96, 118);
    const int q4 = bright_in(ss.canvas(), 104, 104, 118, 118);
    CHECK(q2 > 0);
    CHECK(q1 == 0);
    CHECK(q3 == 0);
    CHECK(q4 == 0);

    // ShowPassingFlash：滑动窗口 + 淡入淡出（t=0 不可见，中途一段可见，结束消失）
    Scene ps(200, 200, 30);
    auto flash = make_circle(1.0f);
    flash->set_fill(false);
    flash->set_stroke(WHITE, 0.12f);
    ps.add(flash);
    ps.play(ShowPassingFlash(flash, 0.1f, 1.0));
    CHECK(ps.render_frame(kTmp + "/flash_0.png", 0.0));
    CHECK(bright_in(ps.canvas(), 0, 0, 199, 199) == 0);  // t=0 空
    CHECK(ps.render_frame(kTmp + "/flash_mid.png", 0.5));
    CHECK_NEAR(flash->draw_start(), 0.4, 1e-5);
    CHECK_NEAR(flash->draw_progress(), 0.5, 1e-5);
    CHECK_NEAR(flash->opacity(), 1.0, 1e-5);
    const int mid_px = bright_in(ps.canvas(), 0, 0, 199, 199);
    CHECK(mid_px > 0);
    CHECK(ps.render_frame(kTmp + "/flash_1.png", 1.0));
    CHECK(bright_in(ps.canvas(), 0, 0, 199, 199) == 0);  // 结束淡出
    CHECK(ps.render_frame(kTmp + "/flash_mid2.png", 0.5));
    CHECK(bright_in(ps.canvas(), 0, 0, 199, 199) == mid_px);  // 乱序渲染确定性
}

}  // namespace

int main() {
    test_composite();
    test_updaters_and_numbers();
    test_apply_and_effects();
    test_geometry();
    test_math_objects();
    test_3d_objects();
    test_scene3d_camera();
    test_label3d_follow();
    test_depth_sort_and_fog();
    test_table_and_code();
    test_font_switches();
    test_config();
    test_state_animations();
    test_moving_and_zoomed_scene();
    test_partial_write();
    return mathanim_test::summary("test_extensions");
}
