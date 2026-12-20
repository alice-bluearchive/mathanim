// ---------------------------------------------------------------------------
// Transform vs TransformMatchingTex：同一组公式、两种形变方式
//
//   x^2 + 2x + 1 = 0   →   x^2 + 2x = -1
//
// 第一行用普通 Transform：按轮廓尺寸相似度把两组字形整排重配对，
//   于是 "+" 会去变形成 "="、1 会变形成 "−"……
// 第二行用 TransformMatchingTex：按**符号键**匹配，
//   x^2 + 2x 原地不动，右边的 1 平滑滑到等号右侧，
//   多出来的 "+" 收缩消失、新的 "−" 从中心长出来。
//
// 运行：
//   matching_tex [输出目录]        默认输出到 output/
//   产出 output/matching_tex.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/matching_tex.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

namespace {

const char* const kFrom = "x^2 + 2x + 1 = 0";
const char* const kTo = "x^2 + 2x = -1";

// 版面：1280×720 → 世界坐标 x ∈ [-7, 7]、y ∈ [-3.9375, 3.9375]
constexpr float kFormulaSize = 0.46f;
constexpr float kLabelSize = 0.25f;
constexpr float kRowA = 1.02f;   ///< 普通 Transform 那行的基线
constexpr float kRowB = -1.22f;  ///< TransformMatchingTex 那行的基线

}  // namespace

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    // ---- 标题 ----
    auto title = make_math_text("\\text{同一组公式，两种形变方式}", 0.40f, fonts).set_color(WHITE);
    title.move_to(Vec2{0.0f, 3.12f});
    scene.add(title);

    // ---- 第一行：普通 Transform ----
    auto label_a =
        make_math_text("\\text{Transform：按轮廓尺寸相似度整排重配对}", kLabelSize, fonts)
            .set_color(CYAN);
    label_a.move_to(Vec2{0.0f, 2.02f});

    auto a = make_math_text(kFrom, kFormulaSize, fonts).set_color(WHITE);
    a.move_to(Vec2{0.0f, kRowA});

    // 形变终点（不进场景）：放在同一行，位置保持不变
    auto target_a = make_math_text(kTo, kFormulaSize, fonts).set_color(WHITE);
    target_a.move_to(Vec2{0.0f, kRowA});

    // ---- 第二行：TransformMatchingTex ----
    auto label_b =
        make_math_text("\\text{TransformMatchingTex：相同符号保留/滑动，差异符号缩长}", kLabelSize,
                       fonts)
            .set_color(CYAN);
    label_b.move_to(Vec2{0.0f, 0.02f});

    auto b = make_math_text(kFrom, kFormulaSize, fonts).set_color(WHITE);
    b.move_to(Vec2{0.0f, kRowB});

    auto target_b = make_math_text(kTo, kFormulaSize, fonts).set_color(YELLOW);
    target_b.move_to(Vec2{0.0f, kRowB});

    // ---- 底部说明 ----
    auto note = make_math_text("\\text{起点与终点相同： } x^2 + 2x + 1 = 0 \\rightarrow x^2 + 2x = -1",
                               0.24f, fonts)
                    .set_color(GREY);
    note.move_to(Vec2{0.0f, -2.62f});

    scene.add(label_a).add(label_b).add(a).add(b).add(note);

    // ---- 动画 ----
    scene.play_parallel(Create(a, 0.8), Create(b, 0.8), FadeIn(label_a, 0.7),
                        FadeIn(label_b, 0.7));
    scene.play_parallel(Transform(a, target_a, 1.8), TransformMatchingTex(b, target_b, 1.8));
    scene.play(FadeIn(note, 0.6));
    scene.wait(1.2);

    // ---- 输出 ----
    const std::string png = out_dir + "/matching_tex.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/matching_tex.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
