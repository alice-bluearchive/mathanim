// ---------------------------------------------------------------------------
// 隐函数曲线 · 参数曲线 · 花括号 · 2D 相机
//
//   * ImplicitCurve：x^2 + y^2 = 4 的等值线（Marching Squares 提取）
//   * Graph::from_parametric：Lissajous 曲线 (2.25 sin 2t, 1.55 sin 3t)
//   * Brace：在 x 轴上圈出 0..2，label_point() 处放 "r = 2"
//   * Camera / CameraTo：先全景，再推近到 (1.25, 0.95)、画面宽度从 14 收到 6，
//     停留后拉回全景
//
// 运行：
//   curves_camera [输出目录]       默认输出到 output/
//   产出 output/curves_camera.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/curves_camera.mp4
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

    // ---- 标题 ----
    auto title = make_math_text("\\text{隐函数曲线 · 参数曲线 · 花括号 · 2D 相机}", 0.40f, fonts)
                     .set_color(WHITE);
    title.move_to(Vec2{0.0f, 3.18f});
    scene.add(title);

    // ---- 坐标系（先加网格再加轴与刻度，网格不会盖住轴线）----
    const Vec2 axes_pos{0.0f, -0.42f};
    auto axes = std::make_shared<Axes>(-3.0f, 3.0f, -2.2f, 2.2f, 9.4f, 5.4f);
    axes->add_grid(1.0f, Color{0.15f, 0.17f, 0.21f, 1.0f}, 0.010f);
    axes->add_axes_lines(WHITE, 0.030f);
    axes->add_ticks(1.0f, GREY, 0.075f);
    axes->move_to(axes_pos);
    scene.add(axes);

    // ---- 隐函数曲线：x^2 + y^2 = 4 ----
    auto circle = std::make_shared<ImplicitCurve>(ImplicitCurve::from_function(
        *axes, [](double x, double y) { return x * x + y * y - 4.0; }, 96, 96, CYAN, 0.045f));
    circle->move_to(axes_pos);
    scene.add(circle);

    // ---- 参数曲线：Lissajous ----
    auto lissajous = std::make_shared<Graph>(Graph::from_parametric(
        *axes,
        [](double t) {
            return Vec2{2.25f * static_cast<float>(std::sin(2.0 * t)),
                        1.55f * static_cast<float>(std::sin(3.0 * t))};
        },
        0.0, 2.0 * PI, 420, YELLOW, 0.040f));
    lissajous->move_to(axes_pos);
    scene.add(lissajous);

    // ---- 花括号：x 轴下方标出半径 0..2 ----
    const Vec2 b0 = axes_pos + axes->to_screen(0.0, -0.30);
    const Vec2 b1 = axes_pos + axes->to_screen(2.0, -0.30);
    auto brace = std::make_shared<Brace>(b0, b1, 0.26f, false, ORANGE, 0.040f);
    scene.add(brace);

    auto radius_label = make_math_text("r = 2", 0.30f, fonts).set_color(ORANGE);
    radius_label.move_to(brace->label_point(0.34f));
    scene.add(radius_label);

    // ---- 动画 ----
    auto cam = scene.camera();
    scene.play(Create(title, 0.7));
    scene.play_parallel(Create(axes, 1.2), Create(circle, 1.0));
    scene.wait(0.2);
    scene.play(Create(lissajous, 1.8));
    scene.play(Create(brace, 0.7));
    scene.play(FadeIn(radius_label, 0.5));
    scene.wait(0.3);

    // 推近到圆弧与 Lissajous 交错的区域（画面宽度 14 → 6）
    scene.play(CameraTo(cam, Vec2{1.25f, 0.95f}, 6.0f), 1.8);
    scene.wait(0.9);
    // 拉回全景
    scene.play(CameraTo(cam, Vec2{0.0f, 0.0f}, 14.0f), 1.6);
    scene.wait(0.6);

    // ---- 输出 ----
    const std::string png = out_dir + "/curves_camera.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/curves_camera.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
