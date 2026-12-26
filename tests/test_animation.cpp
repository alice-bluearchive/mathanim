// ---------------------------------------------------------------------------
// 动画引擎单元测试
//
// 重点覆盖方案 §5 的两个头号坑：
//   1. Transform 点数对齐
//   2. Transform 之后的 replacement 语义
// ---------------------------------------------------------------------------
#include <array>
#include <cmath>
#include <filesystem>
#include <type_traits>

#include <mathanim/mathanim.hpp>

#include "test_util.hpp"

using namespace mathanim;

namespace {

void test_create_and_fade() {
    std::printf("[create/fade]\n");

    auto circle = make_circle(1.0f);
    Create create(circle, 1.0);

    create.interpolate(0.0);
    CHECK_NEAR(circle->opacity(), 0.0, 1e-6);
    CHECK_NEAR(circle->draw_progress(), 0.0, 1e-6);

    create.interpolate(0.5);
    CHECK_NEAR(circle->opacity(), 0.5, 1e-6);
    CHECK_NEAR(circle->draw_progress(), 0.5, 1e-6);

    create.interpolate(1.0);
    CHECK_NEAR(circle->opacity(), 1.0, 1e-6);
    CHECK_NEAR(circle->draw_progress(), 1.0, 1e-6);

    auto dot = make_dot(0.1f);
    FadeIn fade_in(dot, 1.0);
    // 默认缓动是 smooth_step（缓入缓出），要匀速需显式 set_easing(linear)
    CHECK_NEAR(fade_in.eased(0.25), easing::smooth_step(0.25), 1e-9);
    fade_in.interpolate(0.25);
    CHECK_NEAR(dot->opacity(), 0.25, 1e-6);
    fade_in.set_easing(easing::linear);
    CHECK_NEAR(fade_in.eased(0.25), 0.25, 1e-9);

    auto dot2 = make_dot(0.1f);
    FadeOut fade_out(dot2, 1.0);
    fade_out.interpolate(0.25);
    CHECK_NEAR(dot2->opacity(), 0.75, 1e-6);
}

void test_transform_alignment() {
    std::printf("[transform]\n");

    auto circle = make_circle(1.0f);   // 72 个点
    auto square = make_square(2.0f);   // 4 个点

    const std::size_t circle_pts = circle->points().size();
    const std::size_t square_pts = square->points().size();
    CHECK(circle_pts == 72);
    CHECK(square_pts == 4);

    Transform transform(circle, square, 1.0);

    // 半程：点数必须已经对齐（两边的最大点数）
    transform.interpolate(0.5);
    CHECK(circle->points().size() == std::max(circle_pts, square_pts));

    // 结束：形状完全变成方块 —— 每个点都要落在方块边界上
    transform.interpolate(1.0);
    CHECK(circle->points().size() == std::max(circle_pts, square_pts));
    for (const Vec2& p : circle->points()) {
        const bool on_edge = std::fabs(std::fabs(p.x) - 1.0f) < 1e-3 ||
                             std::fabs(std::fabs(p.y) - 1.0f) < 1e-3;
        CHECK(on_edge);
    }

    // 幂等：重复调用同一个 alpha，结果必须一致
    const Vec2 first = circle->points().front();
    transform.interpolate(1.0);
    CHECK_NEAR(circle->points().front().x, first.x, 1e-6);
    CHECK_NEAR(circle->points().front().y, first.y, 1e-6);
}

void test_transform_start_point() {
    std::printf("[transform start point]\n");

    auto circle = make_circle(1.0f);
    auto square = make_square(2.0f);
    Transform transform(circle, square, 1.0);

    // 起点必须是"构造动画时"的状态，不能是当前状态
    transform.interpolate(0.0);
    for (const Vec2& p : circle->points()) {
        CHECK_NEAR(p.length(), 1.0, 1e-4);
    }
}

void test_shift_rotate_scale() {
    std::printf("[shift/rotate/scale]\n");

    auto circle = make_circle(1.0f);
    circle->shift(Vec2{1.0f, 0.0f});
    Shift shift(circle, Vec2{2.0f, 0.0f}, 1.0);
    shift.interpolate(0.5);
    CHECK_NEAR(circle->position().x, 2.0, 1e-5);
    shift.interpolate(1.0);
    CHECK_NEAR(circle->position().x, 3.0, 1e-5);

    Rotate rotate(circle, static_cast<float>(PI / 2.0), 1.0);
    rotate.interpolate(1.0);
    CHECK_NEAR(circle->rotation(), static_cast<float>(PI / 2.0), 1e-5);

    ScaleTo scale(circle, 2.0f, 1.0);
    scale.interpolate(0.5);
    CHECK_NEAR(circle->scale_factor(), 1.5, 1e-5);
}

void test_timeline() {
    std::printf("[timeline]\n");

    Timeline tl;
    auto a = make_circle(1.0f);
    auto b = make_square(1.0f);

    tl.add(Create(a, 1.0));
    tl.add(Create(b, 2.0));
    CHECK_NEAR(tl.duration(), 3.0, 1e-6);
    CHECK_NEAR(tl.animations()[0]->start_time(), 0.0, 1e-6);
    CHECK_NEAR(tl.animations()[1]->start_time(), 1.0, 1e-6);

    tl.wait(0.5);
    tl.add(Create(a, 1.0));
    CHECK_NEAR(tl.animations()[2]->start_time(), 3.5, 1e-6);

    // 并行：同一时刻开始
    Timeline tl2;
    tl2.add_parallel(Create(a, 1.0), Create(b, 1.0));
    CHECK_NEAR(tl2.animations()[0]->start_time(), 0.0, 1e-6);
    CHECK_NEAR(tl2.animations()[1]->start_time(), 0.0, 1e-6);
    CHECK_NEAR(tl2.duration(), 1.0, 1e-6);

    // 错开启动
    Timeline tl3;
    tl3.add_lagged(0.5, Create(a, 1.0), Create(b, 1.0));
    CHECK_NEAR(tl3.animations()[0]->start_time(), 0.0, 1e-6);
    CHECK_NEAR(tl3.animations()[1]->start_time(), 0.5, 1e-6);
    CHECK_NEAR(tl3.duration(), 1.5, 1e-6);
}

void test_easing() {
    std::printf("[easing]\n");

    CHECK_NEAR(easing::smooth_step(0.5), 0.5, 1e-6);
    CHECK_NEAR(easing::ease_in_cubic(1.0), 1.0, 1e-6);
    CHECK_NEAR(easing::ease_out_cubic(0.0), 0.0, 1e-6);
    CHECK_NEAR(easing::ease_in_out_cubic(0.5), 0.5, 1e-6);
    CHECK_NEAR(easing::ease_out_back(1.0), 1.0, 1e-6);
    CHECK(easing::ease_out_bounce(1.0) <= 1.0001);

    // 缓动要作用在动画进度上
    auto circle = make_circle(1.0f);
    Create create(circle, 1.0);
    create.set_easing(easing::smooth_step);
    create.interpolate(0.5);
    CHECK_NEAR(circle->draw_progress(), 0.5, 1e-6);
}

void test_scene_determinism() {
    std::printf("[scene]\n");

    Scene scene(320, 240, 30);
    auto circle = make_circle(1.0f);
    circle->set_color(RED);
    scene.play(Create(circle), 1.0).wait(0.2);

    CHECK_NEAR(scene.duration(), 1.2, 1e-6);
    CHECK(scene.objects().size() == 1);

    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path("build/test_out"), ec);

    const std::string png = "build/test_out/determinism.png";
    CHECK(scene.render_frame(png, 0.5));
    const std::vector<std::uint8_t> first = scene.canvas().pixels();

    CHECK(scene.render_frame(png, 0.5));
    const std::vector<std::uint8_t> second = scene.canvas().pixels();

    CHECK(first == second);  // 同一时刻必须渲染出同样的画面（方案 §5.7）

    // PNG 文件头合法
    std::vector<std::uint8_t> bytes;
    {
        std::FILE* f = std::fopen(png.c_str(), "rb");
        CHECK(f != nullptr);
        if (f) {
            std::uint8_t buf[8] = {0};
            const std::size_t n = std::fread(buf, 1, 8, f);
            bytes.assign(buf, buf + n);
            std::fclose(f);
        }
    }
    CHECK(bytes.size() == 8);
    CHECK(bytes[0] == 137 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G');
}

void test_replacement_semantics() {
    std::printf("[replacement]\n");

    Scene scene(320, 240, 30);
    auto circle = make_circle(1.0f);
    auto square = make_square(1.0f);

    scene.add(circle);
    scene.play(ReplacementTransform(circle, square), 1.0);

    CHECK(scene.objects().size() == 1);
    CHECK(scene.objects()[0] == circle);  // 还没播完

    scene.timeline().apply(0.5);
    CHECK(scene.objects()[0] == circle);

    scene.timeline().apply(1.0);  // 播完 → 场景里换成方块
    CHECK(scene.objects()[0] == square);
    CHECK(scene.objects().size() == 1);
}

// ---------------------------------------------------------------------------
// 链式形变：同一个对象连续被 Transform 时，后一个动画的起点必须是
// "前一个动画的终点"，而不是对象最初的样子。
//
// 这是阶段 2 引擎的一个真实缺陷：动画的起点快照在录制时就抓好了，
// 于是第二步形变会从最初的形状开始，公式每一步都跳回原样。
// ---------------------------------------------------------------------------
void test_chained_transform() {
    std::printf("[chained transform]\n");

    Scene scene(320, 240, 30);
    auto a = make_circle(1.0f);
    auto b = make_square(2.0f);
    auto c = make_square(3.0f);

    scene.add(a);
    scene.play(Transform(a, b), 1.0);
    scene.play(Transform(a, c), 1.0);

    // 播完之后，a 应该变成边长 3 的方块，而不是边长 2 的方块。
    // （形变会按弧长重采样，点数与原图元不同，所以按几何判定。）
    scene.timeline().apply(2.0);
    CHECK(!a->points().empty());
    bool all_on_square = true;
    for (const Vec2& p : a->points()) {
        const bool on_edge = std::fabs(std::fabs(p.x) - 1.5f) < 1e-3 ||
                             std::fabs(std::fabs(p.y) - 1.5f) < 1e-3;
        if (!on_edge) all_on_square = false;
    }
    CHECK(all_on_square);

    // 中间那一帧也必须是"从边长 2 的方块往边长 3 的方块走"，
    // 而不是从最初的圆出发。
    scene.timeline().apply(1.5);
    const auto mid = a->points();
    bool halfway = false;
    for (const Vec2& p : mid) {
        const float d2 = std::fabs(std::fabs(p.x) - 1.0f);
        const float d3 = std::fabs(std::fabs(p.x) - 1.5f);
        if (d2 < 0.2f && d3 > 0.2f) halfway = true;
    }
    CHECK(halfway);
}

// ---------------------------------------------------------------------------
// 淡入 / 淡出的预状态
//
// 一个对象先淡入、后淡出时，两个动画都会预设起始状态。淡出的预状态是
// "完全可见"，如果它排在后面，就会把淡入的预状态（不可见）覆盖掉，
// 于是对象在淡入开始前就已经出现在画面上。
// ---------------------------------------------------------------------------
void test_fade_prestate() {
    std::printf("[fade prestate]\n");

    Scene scene(320, 240, 30);
    auto dot = make_dot(0.1f);

    scene.wait(0.5);
    scene.play(FadeIn(dot, 0.4), 0.4);   // 0.5 ~ 0.9
    scene.play(FadeOut(dot, 0.4), 0.4);  // 0.9 ~ 1.3
    scene.wait(0.2);                     // 1.3 ~ 1.5（空窗）
    scene.play(FadeIn(dot, 0.4), 0.4);   // 1.5 ~ 1.9

    // 第一个动画还没开始：对象必须不可见。
    // （淡出的预状态是"完全可见"，如果它排在后面就会把这里顶成 1.0。）
    scene.timeline().apply(0.25);
    CHECK_NEAR(dot->opacity(), 0.0, 1e-6);

    // 淡入进行到一半
    scene.timeline().apply(0.7);
    CHECK_NEAR(dot->opacity(), 0.5, 1e-6);

    // 淡出进行到一半
    scene.timeline().apply(1.1);
    CHECK_NEAR(dot->opacity(), 0.5, 1e-6);

    // 淡出结束
    scene.timeline().apply(1.3);
    CHECK_NEAR(dot->opacity(), 0.0, 1e-6);

    // 空窗期：最后一段淡入还没开始，对象必须保持不可见
    // （这正是"淡出的预状态覆盖淡入的预状态"那个 bug 的现场）
    scene.timeline().apply(1.4);
    CHECK_NEAR(dot->opacity(), 0.0, 1e-6);

    // 淡入结束
    scene.timeline().apply(1.9);
    CHECK_NEAR(dot->opacity(), 1.0, 1e-6);
}

// ---------------------------------------------------------------------------
// 文字形变：同一个 MathText 连续形变两次，第二次的起点必须是第一次的
// 终点（这是"推导过程"这类动画的基本要求）。
// ---------------------------------------------------------------------------
void test_chained_text_transform() {
    std::printf("[chained text transform]\n");

    auto fonts = FontSet::load_default();
    if (!fonts) {
        std::printf("  (skip: no fonts)\n");
        return;
    }

    // 墨迹宽度（世界单位）
    // 形变后，原先有、现在没有的符号会收缩成一个点（退化轮廓），
    // 测量时要跳过它们，否则包围盒会被这些残留点撑大。
    const auto ink_width = [](const Mobject& m) {
        float min_x = 0.0f, max_x = 0.0f;
        bool first = true;
        for (const auto& g : m.fill_groups()) {
            float g_min = 0.0f, g_max = 0.0f;
            bool g_first = true;
            for (const auto& c : g) {
                for (const Vec2& p : c) {
                    if (g_first) {
                        g_min = g_max = p.x;
                        g_first = false;
                        continue;
                    }
                    g_min = std::min(g_min, p.x);
                    g_max = std::max(g_max, p.x);
                }
            }
            if (g_first || (g_max - g_min) < 1e-4f) continue;  // 退化组
            if (first) {
                min_x = g_min;
                max_x = g_max;
                first = false;
                continue;
            }
            min_x = std::min(min_x, g_min);
            max_x = std::max(max_x, g_max);
        }
        return first ? 0.0f : (max_x - min_x);
    };

    Scene scene(320, 240, 30);
    auto t0 = make_math_text("x", 1.0f, fonts);
    auto t1 = make_math_text("xxxx", 1.0f, fonts);
    auto t2 = make_math_text("xx", 1.0f, fonts);

    scene.add(t0);
    scene.play(Transform(t0, t1), 0.5);
    scene.play(Transform(t0, t2), 0.5);

    // 播完之后应完全变成 t2（两个 x），而不是 t1（四个 x）
    scene.timeline().apply(1.0);
    CHECK_NEAR(ink_width(*t0), ink_width(*t2), 1e-3);
    CHECK(std::fabs(ink_width(*t0) - ink_width(*t1)) > 0.1f);
}

void test_matching_tex() {
    std::printf("[transform_matching_tex]\n");

    auto fonts = FontSet::load_default();
    if (!fonts) {
        std::printf("  (skip: no fonts)\n");
        return;
    }

    // "ab" → "ad"：a 键相同（保留并平移），b 收缩消失、d 从中心长出
    auto work = make_math_text("ab", 1.0f, fonts);
    auto target = std::make_shared<MathText>("ad", 1.0f, fonts);
    TransformMatchingTex anim(work, target, 1.0);

    anim.interpolate(0.5);
    CHECK(work->fill_groups().size() == 3);  // a 配对 + b 收缩 + d 长出

    // 幂等：同一 alpha 重复调用结果一致
    const auto mid = work->fill_groups();
    anim.interpolate(0.5);
    CHECK(work->fill_groups().size() == mid.size());

    // 结束时 a 与 d 的轮廓就是目标里的样子
    anim.interpolate(1.0);
    const auto gi = work->fill_groups();
    const auto gt = target->fill_groups();
    CHECK(gi.size() == 3 && gt.size() == 2);
    if (gi.size() == 3 && gt.size() == 2) {
        auto gbox = [](const ContourGroup& g) {
            float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
            for (const auto& c : g) {
                for (const Vec2& p : c) {
                    min_x = std::min(min_x, p.x);
                    max_x = std::max(max_x, p.x);
                    min_y = std::min(min_y, p.y);
                    max_y = std::max(max_y, p.y);
                }
            }
            return std::array<float, 4>{min_x, max_x, min_y, max_y};
        };
        // 第 1 组 = 目标里的 a（目标第 0 组）
        const auto a0 = gbox(gi[0]);
        const auto ta = gbox(gt[0]);
        // 轮廓重采样后包围盒有 ~0.002 的重心漂移（自适应细分的段数变了），放宽容差
        for (int k = 0; k < 4; ++k) CHECK_NEAR(a0[k], ta[k], 5e-3);
        // 第 3 组 = 目标里的 d（目标第 1 组）
        const auto d0 = gbox(gi[2]);
        const auto td = gbox(gt[1]);
        for (int k = 0; k < 4; ++k) CHECK_NEAR(d0[k], td[k], 5e-3);
        // 第 2 组是收缩掉的 b：退化成一个点
        const auto b0 = gbox(gi[1]);
        CHECK(b0[1] - b0[0] < 1e-3f);
    }

    // 连续两次 TransformMatchingTex：第一次形变后的键要继续可用
    // （收缩掉的组带"死键"，新一轮匹配时不会乱配）
    auto target2 = std::make_shared<MathText>("ae", 1.0f, fonts);
    TransformMatchingTex anim2(work, target2, 1.0);
    anim2.interpolate(1.0);
    const auto g2 = work->fill_groups();
    const auto gt2 = target2->fill_groups();
    CHECK(g2.size() == 4);  // a 配对 + 两个死组（b、d 缩成点）+ e 长出
    CHECK(gt2.size() == 2);
    if (g2.size() == 4 && gt2.size() == 2) {
        auto gbox = [](const ContourGroup& g) {
            float min_x = 1e9f, max_x = -1e9f;
            for (const auto& c : g) {
                for (const Vec2& p : c) {
                    min_x = std::min(min_x, p.x);
                    max_x = std::max(max_x, p.x);
                }
            }
            return std::array<float, 2>{min_x, max_x};
        };
        const auto a2 = gbox(g2[0]);
        const auto ta2 = gbox(gt2[0]);
        CHECK_NEAR(a2[0], ta2[0], 5e-3);
        CHECK_NEAR(a2[1], ta2[1], 5e-3);
        const auto e2 = gbox(g2[3]);
        const auto te2 = gbox(gt2[1]);
        CHECK_NEAR(e2[0], te2[0], 5e-3);
        CHECK_NEAR(e2[1], te2[1], 5e-3);
        // 中间两个死组退化成点
        CHECK(gbox(g2[1])[1] - gbox(g2[1])[0] < 1e-3f);
        CHECK(gbox(g2[2])[1] - gbox(g2[2])[0] < 1e-3f);
    }

    // 任何一边不是 MathText → 自动退化成普通 Transform
    auto c1 = make_circle(1.0f);
    auto s1 = make_square(2.0f);
    TransformMatchingTex fallback(c1, s1, 1.0);
    fallback.interpolate(0.5);
    CHECK(c1->points().size() == std::max<std::size_t>(72, 4));
}

void test_manim_syntax() {
    std::printf("[manim syntax]\n");
    // 别名与 Manim 一致
    static_assert(!std::is_same_v<Write, Create>);  // Write 已是独立的逐字形写出动画
    static_assert(std::is_same_v<ShowCreation, Create>);
    static_assert(std::is_same_v<TransformMatchingShapes, Transform>);

    // scene.play(a, b) = 同时开始（Manim 写法），不是串行
    Scene scene(160, 120, 30);
    auto a = make_circle(0.5f);
    a->move_to(Vec2{-1.0f, 0.0f});
    scene.add(a);
    auto b = make_square(0.8f);
    b->move_to(Vec2{1.0f, 0.0f});
    scene.add(b);
    scene.play(Create(a, 1.0), FadeIn(b, 1.0));
    CHECK_NEAR(scene.duration(), 1.0, 1e-6);  // 并行时长 = max，不是 2.0
    CHECK(scene.timeline().animations().size() == 2u);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path("build/test_out"), ec);
    CHECK(scene.render_frame("build/test_out/manim_syntax.png", 0.5));
    CHECK_NEAR(a->draw_progress(), 0.5f, 0.05f);
    CHECK_NEAR(b->opacity(), 0.5f, 0.05f);

    // Write 别名可直接 play
    Scene scene2(160, 120, 30);
    auto c = make_circle(0.4f);
    scene2.add(c);
    scene2.play(Write(c, 0.5));
    CHECK_NEAR(scene2.duration(), 0.5, 1e-6);
    CHECK(scene2.render_frame("build/test_out/write.png", 0.25));
    CHECK_NEAR(c->draw_progress(), 0.5f, 0.06f);

    // 旧的 play(anim, duration) 重载仍然生效（不被 variadic 抢走）
    Scene scene3(160, 120, 30);
    auto d = make_circle(0.4f);
    scene3.add(d);
    scene3.play(Create(d), 0.75);
    CHECK_NEAR(scene3.duration(), 0.75, 1e-6);

    // 三动画并行
    Scene scene4(160, 120, 30);
    auto e1 = make_circle(0.3f);
    auto e2 = make_square(0.3f);
    auto e3 = make_dot(0.1f);
    scene4.add(e1);
    scene4.add(e2);
    scene4.add(e3);
    scene4.play(Create(e1, 0.4), FadeIn(e2, 0.6), FadeIn(e3, 0.5));
    CHECK_NEAR(scene4.duration(), 0.6, 1e-6);
    CHECK(scene4.timeline().animations().size() == 3u);
}

void test_manim_animations() {
    std::printf("[manim animations]\n");
    // ---- MoveAlongPath：弧长参数化（折线总长 4，(2,0) 是弧长中点）----
    {
        const std::vector<Vec2> path = {{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}};
        CHECK_NEAR(sample_polyline(path, 0.0f).x, 0.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 0.25f).x, 1.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 0.25f).y, 0.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 0.5f).x, 2.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 0.5f).y, 0.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 0.75f).y, 1.0, 1e-5);
        CHECK_NEAR(sample_polyline(path, 1.0f).y, 2.0, 1e-5);
        CHECK((sample_polyline({}, 0.5f) == Vec2{0.0f, 0.0f}));

        auto dot = make_dot(0.05f);
        dot.move_to(Vec2{-1.0f, -1.0f});
        MoveAlongPath move(dot, path, 2.0);
        move.interpolate(0.0);
        CHECK_NEAR(dot->position().x, 0.0, 1e-5);
        CHECK_NEAR(dot->position().y, 0.0, 1e-5);
        move.interpolate(0.25);
        CHECK_NEAR(dot->position().x, 1.0, 1e-5);
        move.interpolate(0.5);
        CHECK_NEAR(dot->position().x, 2.0, 1e-5);
        move.interpolate(0.5);
        CHECK_NEAR(dot->position().x, 2.0, 1e-5);  // 幂等
        move.interpolate(1.0);
        CHECK_NEAR(dot->position().y, 2.0, 1e-5);

        // 路径对象：取 world_points；对象移动后 recapture_start 跟上
        auto line = std::make_shared<Line>(Vec2{0.0f, 0.0f}, Vec2{4.0f, 0.0f});
        line->move_to(Vec2{0.0f, 3.0f});
        auto d2 = make_dot(0.05f);
        MoveAlongPath move2(d2, line, 1.0);
        move2.interpolate(0.5);
        CHECK_NEAR(d2->position().x, 2.0, 1e-4);
        CHECK_NEAR(d2->position().y, 3.0, 1e-4);
        line->move_to(Vec2{0.0f, -1.0f});
        move2.recapture_start();
        move2.interpolate(0.5);
        CHECK_NEAR(d2->position().y, -1.0, 1e-4);
    }

    // ---- Indicate：0→1→0 脉冲，首尾精确复原 ----
    {
        auto c = make_circle(1.0f).set_color(WHITE);
        Indicate ind(c, YELLOW, 1.2f, 1.0);
        ind.interpolate(0.0);
        CHECK_NEAR(c->scale_factor(), 1.0, 1e-6);
        CHECK(c->color() == WHITE);
        ind.interpolate(0.5);
        CHECK_NEAR(c->scale_factor(), 1.2, 1e-5);
        CHECK_NEAR(c->color().r, YELLOW.r, 1e-5);
        CHECK_NEAR(c->color().g, YELLOW.g, 1e-5);
        ind.interpolate(0.25);
        CHECK(c->scale_factor() > 1.0f && c->scale_factor() < 1.2f);
        ind.interpolate(1.0);
        CHECK_NEAR(c->scale_factor(), 1.0, 1e-6);
        CHECK(c->color() == WHITE);
        ind.interpolate(0.5);
        const float s1 = c->scale_factor();
        ind.interpolate(0.5);
        CHECK_NEAR(c->scale_factor(), s1, 1e-6);
    }

    // ---- Wiggle：衰减摆动 + 放大，绕原角度基准，首尾复原 ----
    {
        auto s = make_square(1.0f);
        Wiggle wig(s, 1.1f, 10.0f * DEGREES, 4, 1.0);
        wig.interpolate(0.0);
        CHECK_NEAR(s->scale_factor(), 1.0, 1e-6);
        CHECK_NEAR(s->rotation(), 0.0, 1e-6);
        wig.interpolate(0.0625);  // sin(TAU*4*0.0625)=1
        CHECK(s->rotation() > 1e-3f);
        CHECK(s->scale_factor() > 1.0f);
        wig.interpolate(1.0);
        CHECK_NEAR(s->rotation(), 0.0, 1e-6);
        CHECK_NEAR(s->scale_factor(), 1.0, 1e-6);
        s->set_rotation(0.3f);
        wig.recapture_start();
        wig.interpolate(0.0625);  // 摆动峰值处
        CHECK(std::fabs(s->rotation() - 0.3f) > 1e-4f);
        wig.interpolate(1.0);
        CHECK_NEAR(s->rotation(), 0.3, 1e-6);
    }

    // ---- GrowFromCenter：缩放 / 透明度 0→1，定义预状态 ----
    {
        auto c = make_circle(1.0f);
        GrowFromCenter g(c, 1.0);
        CHECK(g.defines_prestate());
        g.interpolate(0.0);
        CHECK_NEAR(c->scale_factor(), 0.0, 1e-6);
        CHECK_NEAR(c->opacity(), 0.0, 1e-6);
        g.interpolate(0.5);
        CHECK_NEAR(c->scale_factor(), 0.5, 1e-6);
        CHECK_NEAR(c->opacity(), 0.5, 1e-6);
        g.interpolate(1.0);
        CHECK_NEAR(c->scale_factor(), 1.0, 1e-6);
        CHECK_NEAR(c->opacity(), 1.0, 1e-6);
    }

    // ---- 场景集成：Indicate 中途高亮、结束后颜色/缩放复原 ----
    {
        Scene scene(160, 120, 30);
        auto c = make_circle(0.5f);
        c->set_color(WHITE);
        scene.add(c);
        scene.play(FadeIn(c, 0.3));
        scene.play(Indicate(c, YELLOW, 1.2f, 1.0));
        CHECK_NEAR(scene.duration(), 1.3, 1e-6);
        CHECK(scene.render_frame("build/test_out/indicate_mid.png", 0.8));
        CHECK_NEAR(c->scale_factor(), 1.2, 0.02);
        CHECK(c->color().r > 0.9f && c->color().g > 0.7f);
        CHECK(scene.render_frame("build/test_out/indicate_end.png", 1.4));
        CHECK_NEAR(c->scale_factor(), 1.0, 1e-4);
        CHECK(c->color() == WHITE);
    }

    // ---- GrowFromCenter 预状态：动画开始前不可见（t=0 即起始）----
    {
        Scene scene(160, 120, 30);
        auto c = make_circle(0.5f);
        scene.add(c);
        scene.play(GrowFromCenter(c, 0.5));
        CHECK(scene.render_frame("build/test_out/grow_pre.png", 0.0));
        CHECK_NEAR(c->opacity(), 0.0, 1e-4);
        CHECK_NEAR(c->scale_factor(), 0.0, 1e-4);
        CHECK(scene.render_frame("build/test_out/grow_mid.png", 0.25));
        CHECK_NEAR(c->opacity(), 0.5, 0.03);
    }
}

}  // namespace

int main() {
    std::printf("== mathanim animation tests ==\n");
    test_create_and_fade();
    test_transform_alignment();
    test_transform_start_point();
    test_shift_rotate_scale();
    test_timeline();
    test_easing();
    test_scene_determinism();
    test_replacement_semantics();
    test_chained_transform();
    test_fade_prestate();
    test_chained_text_transform();
    test_matching_tex();
    test_manim_syntax();
    test_manim_animations();
    return mathanim_test::summary("test_animation");
}
