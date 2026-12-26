// ---------------------------------------------------------------------------
// 交互/状态补齐演示：Write 逐字写出 · CountInFrom · ShowPassingFlash ·
// UpdateFromAlphaFunc · Restore · ZoomedScene 放大取景框
//
//   * Write(MathText)：按字形逐字显现（t=0 空、t=1 完整），不是整体描边淡入
//   * CountInFrom(tracker, 0)：数字从 0 数到 tracker 当前值，DecimalNumber 同步刷新
//   * ShowPassingFlash：一段窗口沿圆环滑过，头尾淡入淡出
//   * UpdateFromAlphaFunc：每帧按 alpha 原地旋转/平移方块 → Restore 瞬移回原位
//   * ZoomedScene：右下角放大取景框（放大 2.5 倍），取景相机动画到圆周细节
//
// 运行：motion_and_zoom [-ql|-qm|-qh] [-o out.apng|out.mp4|out.png] [-s] [--time T]
// 默认输出 output/motion_and_zoom.apng
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const RenderConfig cfg = parse_cli(argc, argv);
    const std::string out =
        cfg.output.empty() ? "output/motion_and_zoom.apng" : cfg.output;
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

    ZoomedScene scene(cfg.width, cfg.height, cfg.fps);
    const auto fonts = FontSet::load_default();

    // 标题
    auto title = make_text("Write / CountInFrom / ShowPassingFlash / ZoomedScene",
                           TextStyle::heading().with_family(FontFamily::SansSerif), fonts);
    title->move_to(Vec2{0.0f, 2.75f});

    // 左上：逐字写出的公式
    auto formula = std::make_shared<MathText>("E = mc^2", 1.25f, fonts);
    formula->set_color(WHITE);
    formula->move_to(Vec2{-3.3f, 0.95f});

    // 右上：圆环 + 滑过闪光
    auto circle = make_circle(1.15f);
    circle->set_fill(false);
    circle->set_stroke(CYAN, 0.05f);
    circle->move_to(Vec2{3.4f, 0.45f});

    // 左下：数值追踪 + DecimalNumber 联动计数
    auto tracker = std::make_shared<ValueTracker>(6.2832);
    auto number = std::make_shared<DecimalNumber>(6.2832, 3, 0.62f, fonts);
    number->set_color(YELLOW);
    number->watch(tracker);
    number->move_to(Vec2{-3.15f, -1.65f});
    auto caption = make_text("CountInFrom: 0 -> 6.283", TextStyle::body(), fonts);
    caption->set_color(GREY);
    caption->move_to(Vec2{-3.15f, -2.55f});

    // 中下：UpdateFromAlphaFunc 推走 / Restore 拉回
    auto square = make_square(0.72f);
    square->set_color(GREEN);
    square->set_stroke(GREEN, 0.03f);
    square->move_to(Vec2{0.55f, -1.70f});
    auto square_back = Restore(square);  // 快照 = 方块初始位置 / 角度

    scene.add(title, formula, circle, tracker, number, caption, square);

    // 右下角放大取景框（放大 2.5 倍）
    scene.set_zoom_window(static_cast<int>(cfg.width * 0.70f),
                          static_cast<int>(cfg.height * 0.64f),
                          static_cast<int>(cfg.width * 0.27f),
                          static_cast<int>(cfg.height * 0.31f));
    scene.set_zoom_border(WHITE, 2.0f);
    scene.activate_zooming();
    const float main_world_w = scene.camera()->world_width();
    float zoom_w = main_world_w * 0.27f / 2.5f;
    if (zoom_w <= 0.0f) zoom_w = 1.5f;
    auto zoom_cam = scene.get_zoomed_camera();

    // ---- 第一段：标题淡入 + 公式逐字写出 + 计数 + 圆环画出 ----
    // 取景相机一开始就对准圆周右上角，圆环画出的同时放大框里能看到弧线细节
    scene.set_zoomed_camera(Vec2{4.15f, 0.78f}, zoom_w);
    scene.play(FadeIn(title, 0.4), Write(formula, 1.2), CountInFrom(tracker, 0.0, 1.2),
               Create(circle, 1.0));

    // ---- 第二段：圆环闪光（单独副本，主圆环保持可见）+ 方块转动平移 + 取景相机沿弧滑动 ----
    auto flash = make_circle(1.15f);
    flash->set_fill(false);
    flash->set_stroke(YELLOW, 0.09f);
    flash->move_to(Vec2{3.4f, 0.45f});
    scene.add(flash);
    scene.play(ShowPassingFlash(flash, 0.18f, 1.2),
               UpdateFromAlphaFunc(square, [](Mobject& m, float a) {
                   m.set_rotation(a * static_cast<float>(PI));
                   m.move_to(Vec2{0.55f + a * 1.35f, -1.70f});
               }, 1.2),
               CameraTo(zoom_cam, Vec2{4.32f, 0.18f}, zoom_w, 1.2));

    // ---- 第三段：Restore 瞬时拉回方块，停留展示取景结果 ----
    scene.play(square_back);
    scene.wait(1.2);

    // ---- 收尾淡出 ----
    scene.play_parallel(FadeOut(title, 0.45), FadeOut(formula, 0.45), FadeOut(circle, 0.45),
                        FadeOut(number, 0.45), FadeOut(caption, 0.45), FadeOut(square, 0.45));

    const bool static_frame = cfg.save_last_frame || still_time >= 0.0;
    const bool ok = static_frame ? scene.render_frame(out, still_time) : scene.render(out);
    return ok ? 0 : 1;
}
