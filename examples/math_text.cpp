#include <mathanim/mathanim.hpp>

#include <cstdio>
#include <filesystem>
#include <iostream>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    // 960x540 的画布，世界坐标 x ∈ [-7, 7]、y ∈ [-3.94, 3.94]
    // 文字原点在基线（y=0），水平方向按墨迹居中，所以下面的 y 都是基线位置。
    Scene scene(960, 540, 60);

    // ---- 普通文字 ----
    auto title = make_text("mathanim", 1.4f).set_color(WHITE);
    title.move_to(Vec2{0.0f, 2.88f});
    scene.add(title);

    auto subtitle = make_text("TrueType vector text, zero dependencies", 0.42f).set_color(GREY);
    subtitle.move_to(Vec2{0.0f, 2.22f});
    scene.add(subtitle);

    // ---- 数学排版 ----
    auto formula = make_math_text("f(x) = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}", 0.8f)
                       .set_color(YELLOW);
    formula.move_to(Vec2{0.0f, 0.84f});
    scene.add(formula);

    auto greek = make_math_text("\\alpha + \\beta = \\gamma, \\sum_{i=1}^{n} i = \\frac{n(n+1)}{2}",
                                0.62f)
                     .set_color(CYAN);
    greek.move_to(Vec2{0.0f, -0.42f});
    scene.add(greek);

    auto radical = make_math_text("\\sqrt{x^2 + y^2} \\leq \\sqrt{2}\\max(x, y)", 0.62f)
                       .set_color(GREEN);
    radical.move_to(Vec2{0.0f, -1.49f});
    scene.add(radical);

    // ---- 文字也能参与形变动画（矢量轮廓 → 可 morph）----
    // big 只是形变终点，不需要单独加进场景
    auto big = make_math_text("x^2", 1.5f).set_color(PURPLE);
    big.move_to(Vec2{-4.1f, -2.55f});

    auto growing = make_math_text("x^2", 0.45f).set_color(PURPLE);
    growing.move_to(Vec2{-4.1f, -2.55f});
    scene.add(growing);

    auto note = make_text("outline morph", 0.34f).set_color(GREY);
    note.move_to(Vec2{-4.1f, -3.35f});
    scene.add(note);

    scene.play(Create(title), 0.8)
        .play(Create(subtitle), 0.6)
        .play(Create(formula), 1.0)
        .play(Create(greek), 1.0)
        .play(Create(radical), 0.8)
        .play(Transform(growing, big), 1.0)
        .wait(0.3);

    const std::string png = out_dir + "/math_text.png";
    const bool ok = scene.render_frame(png);
    std::cout << "mathanim " << version() << "\n  written: " << png
              << (ok ? "  [OK]" : "  [FAILED]") << "\n";

    return ok ? 0 : 1;
}
