// ---------------------------------------------------------------------------
// 数轴 NumberLine
//
// 演示：
//   * 主刻度 / 次刻度、数字标签（负数用 U+2212）、右端箭头
//   * 刻度与标签是子对象：Create(number_line) 时父对象的不透明度传给子对象，
//     整条数轴（轴、刻度、标签、箭头）一起长出来 / 淡入
//   * point(v)：数学值 → 世界坐标，用了它 Dot 的位置永远贴着数轴
//   * Dot 沿数轴滑动（Shift）到 x = 2，并给出对应公式标签
//
// 运行：
//   number_line [输出目录]        默认输出到 output/
//   产出 output/number_line.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/number_line.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

namespace {

constexpr float kTopLineY = 0.72f;   ///< 上方整数数轴的 y
constexpr float kBotLineY = -1.72f;  ///< 下方带点滑动的数轴的 y

}  // namespace

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    // ---- 标题 ----
    auto title = make_math_text("\\text{数轴 NumberLine}", 0.46f, fonts).set_color(WHITE);
    title.move_to(Vec2{0.0f, 2.11f});
    scene.add(title);

    // ---- 第一条：整数刻度 ----
    auto top_line = std::make_shared<NumberLine>(-3.0f, 4.0f, 10.4f);
    top_line->add_ticks(1.0f, 0.17f, WHITE, 0.035f)
        .add_labels(1.0f, 0.32f, WHITE)
        .add_arrow(0.30f, 0.22f, WHITE, 0.035f);
    top_line->move_to(Vec2{0.0f, kTopLineY});
    scene.add(top_line);

    auto top_note = make_math_text("\\text{整数刻度 + 标签 + 箭头}", 0.26f, fonts).set_color(CYAN);
    top_note.move_to(Vec2{0.0f, kTopLineY + 0.70f});
    scene.add(top_note);

    // ---- 第二条：半步长刻度，1 的整数倍标数字 ----
    auto bot_line = std::make_shared<NumberLine>(-1.0f, 2.5f, 10.4f);
    bot_line->add_ticks(0.5f, 0.15f, GREY, 0.028f)
        .add_labels(1.0f, 0.32f, WHITE)
        .add_arrow(0.30f, 0.22f, WHITE, 0.035f);
    bot_line->move_to(Vec2{0.0f, kBotLineY});
    scene.add(bot_line);

    auto bot_note = make_math_text("\\text{次刻度 0.5 / 标签 1.0：点从 } x=-1 \\text{ 滑到 } x=2",
                                   0.26f, fonts)
                        .set_color(CYAN);
    bot_note.move_to(Vec2{0.0f, kBotLineY + 1.25f});
    scene.add(bot_note);

    // ---- 沿数轴滑动的点 ----
    const Vec2 p_start = bot_line->point(-1.0);
    const Vec2 p_end = bot_line->point(2.0);

    auto dot = make_dot(0.10f).set_color(YELLOW);
    dot.move_to(p_start);
    scene.add(dot);

    auto value_label = make_math_text("x = 2", 0.36f, fonts).set_color(YELLOW);
    value_label.move_to(Vec2{p_end.x, kBotLineY + 0.62f});
    scene.add(value_label);

    // 从 x=0 到 x=2 的箭头（沿数轴的向量）
    const Vec2 p_zero = bot_line->point(0.0);
    auto span = make_arrow(p_zero, p_end);
    span.set_fill(false).set_stroke(ORANGE, 0.040f);
    scene.add(span);

    // ---- 动画 ----
    scene.play(Create(title, 0.7));
    scene.play_parallel(Create(top_line, 1.3), FadeIn(top_note, 0.7));
    scene.wait(0.2);
    scene.play_parallel(Create(bot_line, 1.3), FadeIn(bot_note, 0.7));
    scene.wait(0.2);
    scene.play(FadeIn(dot, 0.4));
    scene.play(Shift(dot, p_end - p_start), 1.6);
    scene.play_parallel(FadeIn(span, 0.6), FadeIn(value_label, 0.6));
    scene.wait(1.2);

    // ---- 输出 ----
    const std::string png = out_dir + "/number_line.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/number_line.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
