// ---------------------------------------------------------------------------
// 阶段 5 补齐能力展示：
//   第一章 2D —— ValueTracker / DecimalNumber / ChangeNumericValue（updater）、
//                \mathbb \mathcal \mathbf \mathtt、Star / DashedLine /
//                SurroundingRectangle、BarChart、CircleIndicate / Flash / Uncreate
//   第二章 3D —— Polyhedron3D 立方体 / 四面体、Surface3D 球面、Arrow3D、Orbit
//   第三章 表格与代码 —— Table / MathTable / Code（等宽字体）、Indicate、组合动画
//
// 用法：extensions [-ql | -qm | -qh] [-o out.mp4|out.apng] [-s]
// 默认输出 output/extensions.apng（库内编码，无需 ffmpeg）
// ---------------------------------------------------------------------------
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const RenderConfig cfg = parse_cli(argc, argv);
    const std::string out = cfg.output.empty() ? "output/extensions.apng" : cfg.output;
    // 额外支持 --time T：只渲染时刻 T 的单帧（调试排版 / 封面截图用）
    double still_time = -1.0;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--time") still_time = std::atof(argv[i + 1]);
    }
    {
        const std::filesystem::path p = std::filesystem::u8path(out);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
    }

    Scene scene(cfg.width, cfg.height, cfg.fps);
    const auto fonts = FontSet::load_default();

    // =====================================================================
    // 第一章：2D 数值追踪 + 字体切换 + 新几何 + 柱状图
    // =====================================================================
    auto title = make_text("Stage 5 - Manim parity extras",
                           TextStyle::title().with_family(FontFamily::SansSerif), fonts);
    title.move_to(Vec2{0.0f, 3.05f});

    // 数值追踪：tracker 只存数值，number 通过 updater 每帧跟随
    auto tracker = std::make_shared<ValueTracker>(0.0);
    auto number = std::make_shared<DecimalNumber>(0.0, 2, 1.0f, fonts);
    number->set_color(YELLOW);
    number->watch(tracker);
    number->move_to(Vec2{0.0f, 2.15f});

    auto formula = make_math_text("\\mathbb{R} \\subset \\mathcal{C}, \\quad "
                                  "\\mathbf{v} = \\mathtt{x}",
                                  0.62f, fonts);
    formula.move_to(Vec2{0.0f, 1.32f});

    auto star = make_star(5, 0.62f, 0.27f).set_color(YELLOW);
    star.move_to(Vec2{-4.7f, 0.2f});
    auto dashed = std::make_shared<DashedLine>(Vec2{-5.4f, -0.68f}, Vec2{-4.0f, -0.68f}, 0.2f,
                                               0.12f, GREY, 0.04f);
    auto box = make_surrounding_rectangle(star, 0.22f, RED, 0.045f);

    auto chart = std::make_shared<BarChart>(std::vector<float>{1.2f, 2.1f, 1.6f, 2.7f}, 0.55f,
                                            0.22f, BLUE, 2.2f);
    chart->move_to(Vec2{4.5f, 0.1f});
    auto chart_caption = make_text("BarChart", TextStyle::caption().with_color(GREY), fonts);
    chart_caption.move_to(Vec2{4.5f, -1.32f});

    scene.add(title, number, star, dashed, chart, chart_caption);
    scene.play(Create(title, 0.5), Create(number, 0.5), Create(dashed, 0.5),
               GrowFromCenter(star, 0.6), FadeIn(chart, 0.6), FadeIn(chart_caption, 0.4));

    // 强调：圆圈强调 + 闪光，再画上包围框
    scene.play(CircleIndicate(star, YELLOW, 0.8, 0.3), Flash(star, ORANGE, 0.8f, 0.8));
    scene.add(box);
    scene.play(Create(box, 0.45));

    // 数值爬到 2π，同时字体切换公式逐字写出（并行）
    scene.add(formula);
    auto count = ChangeNumericValue(tracker, 6.2832, 1.8);
    count.set_easing(easing::ease_in_out_cubic);
    scene.play(count, Create(formula, 0.9));

    // 反向擦除包围框，然后把整章淡出
    scene.play(Uncreate(box, 0.4));
    scene.play_parallel(FadeOut(title), FadeOut(number), FadeOut(formula), FadeOut(star),
                        FadeOut(dashed), FadeOut(chart), FadeOut(chart_caption));

    // =====================================================================
    // 第二章：3D 多面体 / 球面 / 箭头 + Orbit 环绕
    // =====================================================================
    View3D view;
    view.yaw_deg = 30.0f;
    view.pitch_deg = 22.0f;
    view.distance = 10.5f;
    view.viewport = Vec2{9.0f, 5.2f};

    auto cube = make_cube(Vec3{0.0f, 0.0f, 0.0f}, 1.7f, view, BLUE, 0.014f);
    cube->set_ambient(0.5f).set_light(Vec3{0.5f, -0.7f, 0.7f});
    cube->move_to(Vec2{-4.3f, 0.1f});
    auto sphere = make_sphere(Vec3{0.0f, 0.0f, 0.0f}, 1.15f, view, RED, 28, 18);
    sphere->set_ambient(0.5f).set_light(Vec3{0.5f, -0.7f, 0.7f});
    sphere->move_to(Vec2{0.0f, 0.1f});
    auto tetra = make_tetrahedron(Vec3{0.0f, 0.0f, 0.0f}, 1.35f, view, GREEN, 0.014f);
    tetra->set_ambient(0.5f).set_light(Vec3{0.5f, -0.7f, 0.7f});
    tetra->move_to(Vec2{4.3f, 0.1f});
    auto arrow3d = make_arrow3d(Vec3{-2.0f, 0.0f, -0.3f}, Vec3{2.0f, 1.2f, 1.5f}, view,
                                YELLOW, 0.06f);
    arrow3d->scale_to(0.9f);
    arrow3d->move_to(Vec2{0.0f, -1.8f});

    auto title3d = make_text("3D - Polyhedron3D + Surface3D + Arrow3D + Orbit",
                             TextStyle::heading().with_family(FontFamily::SansSerif), fonts);
    title3d.move_to(Vec2{0.0f, 3.05f});

    scene.add(title3d, cube, sphere, tetra, arrow3d);
    scene.play(FadeIn(title3d, 0.4), FadeIn(cube, 0.6), GrowFromCenter(sphere, 0.6),
               FadeIn(tetra, 0.6), FadeIn(arrow3d, 0.6));
    scene.play(Orbit({cube, sphere, tetra, arrow3d}, -55.0f, 34.0f, 2.6));
    scene.play(Flash(cube, YELLOW, 1.3f, 0.7));
    scene.play_parallel(FadeOut(title3d), FadeOut(cube), FadeOut(sphere), FadeOut(tetra),
                        FadeOut(arrow3d));

    // =====================================================================
    // 第三章：Table / MathTable / Code
    // =====================================================================
    auto table_title = make_text("Table", TextStyle::heading(), fonts);
    table_title.move_to(Vec2{-3.7f, 2.0f});
    auto table = std::make_shared<Table>(
        std::vector<std::vector<std::string>>{{"x", "f(x)"}, {"0", "0"}, {"1", "1"}, {"2", "4"}},
        1.5f, 0.58f, 0.34f, GREY, WHITE);
    table->move_to(Vec2{-3.7f, 0.15f});

    auto mtable = std::make_shared<MathTable>(
        std::vector<std::vector<std::string>>{{"\\alpha", "\\beta"},
                                              {"\\frac{1}{2}", "\\sqrt{2}"}},
        1.6f, 0.9f, 0.42f, GREY, WHITE);
    mtable->move_to(Vec2{-3.7f, -2.25f});

    auto code_title = make_text("Code - Typewriter", TextStyle::heading(), fonts);
    code_title.move_to(Vec2{2.7f, 2.0f});
    auto code = std::make_shared<Code>(
        "double f(double x) {\n    return x * x;\n}\n\n// KaTeX_Typewriter", 0.34f, WHITE);
    code->move_to(Vec2{2.7f, 0.2f});

    // 组合动画演示：先并行淡入，再串行强调表格与标题
    scene.add(table_title, table, mtable, code_title, code);
    scene.play(Create(table_title, 0.35), Create(code_title, 0.35), FadeIn(table, 0.6),
               FadeIn(mtable, 0.6), FadeIn(code, 0.6));
    scene.play(Indicate(table, CYAN, 1.06f, 0.7), Indicate(code, YELLOW, 1.05f, 0.7));
    scene.wait(0.4);

    const bool static_frame = cfg.save_last_frame || still_time >= 0.0;
    const bool ok = static_frame ? scene.render_frame(out, still_time) : scene.render(out);
    return ok ? 0 : 1;
}
