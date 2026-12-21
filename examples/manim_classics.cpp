// ---------------------------------------------------------------------------
// Manim 经典动画合集：Write / Indicate / Wiggle / GrowFromCenter / MoveAlongPath
//
//   * 坐标系 + sin 曲线：Dot 用 MoveAlongPath 沿曲线滑动
//   * 公式 a² + b² = c²：Write 写出 → Indicate 高亮脉冲
//   * 正六边形：GrowFromCenter 从中心长出 → Wiggle 晃动 → Indicate
//   * 语法糖：scene.play(a, b) 并行、UP/LEFT/TAU/DEGREES、Polygon/RegularPolygon
//
// 运行：manim_classics [输出目录]  产出 output/manim_classics.png
//       设了 MATHANIM_FFMPEG 时再产出 output/manim_classics.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    auto title = make_math_text("\\text{Manim 经典动画}", 0.40f, fonts).set_color(WHITE);
    title.move_to(Vec2{0.0f, 3.18f});
    scene.add(title);
    auto subtitle = make_math_text(
                        "\\text{Write · Indicate · Wiggle · GrowFromCenter · MoveAlongPath}",
                        0.23f, fonts)
                        .set_color(GREY);
    subtitle.move_to(Vec2{0.0f, 2.66f});
    scene.add(subtitle);

    // ---- 左：坐标系 + sin 曲线 + 沿曲线移动的点 ----
    auto axes = std::make_shared<Axes>(-2.0f, 2.0f, -1.1f, 1.2f, 5.8f, 4.4f);
    axes->add_axes_lines(WHITE, 0.028f);
    axes->add_ticks(1.0f, GREY, 0.07f);
    axes->move_to(Vec2{-3.4f, -0.42f});
    scene.add(axes);

    auto graph = std::make_shared<Graph>(Graph::from_function(
        *axes, [](double x) { return 0.75 * std::sin(1.6 * x); }, 240, YELLOW, 0.045f));
    graph->move_to(axes->position());
    scene.add(graph);

    auto dot = make_dot(0.085f).set_color(ORANGE);
    dot.move_to(graph->world_points().front());
    scene.add(dot);

    auto left_cap = make_math_text("\\text{MoveAlongPath：沿曲线按弧长滑动}", 0.25f, fonts)
                        .set_color(GREY);
    left_cap.move_to(Vec2{-3.4f, -3.02f});
    scene.add(left_cap);

    // ---- 右上：公式 Write → Indicate ----
    auto formula = make_math_text("a^2 + b^2 = c^2", 0.58f, fonts).set_color(WHITE);
    formula.move_to(Vec2{3.35f, 1.35f});
    scene.add(formula);

    auto formula_cap = make_math_text("\\text{Write 写出 → Indicate 高亮}", 0.25f, fonts)
                           .set_color(GREY);
    formula_cap.move_to(Vec2{3.35f, 0.72f});
    scene.add(formula_cap);

    // ---- 右下：正六边形 GrowFromCenter → Wiggle → Indicate ----
    auto hex = make_regular_polygon(6, 0.88f);
    hex->set_fill(false);
    hex->set_stroke(CYAN, 0.055f);
    hex.move_to(Vec2{3.35f, -1.02f});
    scene.add(hex);

    auto hex_cap = make_math_text("\\text{GrowFromCenter → Wiggle}", 0.25f, fonts)
                       .set_color(GREY);
    hex_cap.move_to(Vec2{3.35f, -2.42f});
    scene.add(hex_cap);

    auto foot = make_math_text("\\text{scene.play(a, b) 并行 · UP / LEFT / TAU / DEGREES}",
                               0.22f, fonts)
                    .set_color(GREY);
    foot.move_to(Vec2{0.0f, -3.48f});
    scene.add(foot);

    // ---- 动画（Manim 写法：scene.play(a, b) 同时开始）----
    scene.play(Create(title, 0.6));
    scene.play(Create(axes, 0.7), Create(graph, 0.7), FadeIn(subtitle, 0.7));
    scene.play(FadeIn(dot, 0.3), FadeIn(left_cap, 0.3));
    scene.play(MoveAlongPath(dot, graph, 2.2));
    scene.play(Write(formula, 1.0));
    scene.play(Indicate(formula, YELLOW, 1.18f, 0.9));
    scene.play(FadeIn(formula_cap, 0.3));
    scene.play(GrowFromCenter(hex, 0.7));
    scene.play(FadeIn(hex_cap, 0.3));
    scene.play(Wiggle(hex, 1.10f, 8.0f * DEGREES, 5, 1.0));
    scene.wait(0.2);
    scene.play(Indicate(hex, ORANGE, 1.12f, 0.8), FadeIn(foot, 0.4));
    scene.wait(0.8);

    // ---- 输出 ----
    const std::string png = out_dir + "/manim_classics.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/manim_classics.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
        return (ok && ok_mp4) ? 0 : 1;
    }
    return ok ? 0 : 1;
}
