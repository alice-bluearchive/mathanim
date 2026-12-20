// ---------------------------------------------------------------------------
// 一元二次方程求根公式的推导
//
// 这是 mathanim 的一个完整小例子，演示了：
//   * MathText 的 LaTeX 子集排版（分数、根号、上下标、关系符）
//   * Transform 在矢量文字之间的形变：符号会平滑地滑动、生长、消失
//     （因为字形是矢量轮廓，不是位图）
//   * 连续形变：同一个对象一路形变下去，起点状态由场景在加入动画时结算
//   * 中文标签 —— 通过 FontSet 的"回退字体"补上 KaTeX 字体缺的中文字形
//   * Create / FadeIn / FadeOut 的组合编排
//
// 运行：
//   quadratic_formula [输出目录]      默认输出到 output/
//   产出 output/quadratic_formula.png（最后一帧）
// ---------------------------------------------------------------------------

#include <mathanim/mathanim.hpp>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace mathanim;

namespace {

/// 推导的一步：左边是"这一步在做什么"，右边是"这一步得到的式子"
struct Step {
    const char* label;
    const char* latex;
};

const Step kSteps[] = {
    {"起点：一元二次方程的一般式", "ax^2 + bx + c = 0"},
    {"第一步：移项，把常数项挪到等号右边", "ax^2 + bx = -c"},
    {"第二步：两边同除以 a", "x^2 + \\frac{b}{a}x = -\\frac{c}{a}"},
    {"第三步：配方，两边同加 \\frac{b^2}{4a^2}",
     "x^2 + \\frac{b}{a}x + \\frac{b^2}{4a^2} = -\\frac{c}{a} + \\frac{b^2}{4a^2}"},
    {"第四步：左边并成完全平方，右边通分", "(x + \\frac{b}{2a})^2 = \\frac{b^2 - 4ac}{4a^2}"},
    {"第五步：两边开平方", "x + \\frac{b}{2a} = \\pm\\frac{\\sqrt{b^2 - 4ac}}{2a}"},
    {"第六步：移项即得求根公式", "x = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}"},
};

constexpr int kStepCount = static_cast<int>(sizeof(kSteps) / sizeof(kSteps[0]));

// 版面参数（960x540 → 世界坐标 x ∈ [-7, 7]、y ∈ [-3.94, 3.94]）
//
// 行距 kSlotGap 要容得下"分数的上伸 + 下伸"：0.42 号字的墨迹最高到基线上
// 0.495、最低到基线下 0.165，相邻两行至少要留 0.66，这里取 0.74 留点余量。
constexpr float kTitleY = 3.30f;
constexpr float kLabelY = 2.62f;
constexpr float kSlot0Y = 1.88f;   ///< 推导清单第一行的基线
constexpr float kSlotGap = 0.74f;  ///< 行距
constexpr float kFormulaSize = 0.42f;
constexpr float kLabelSize = 0.34f;

}  // namespace

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(960, 540, 60);

    // ------------------------------------------------------------------
    // 字体：KaTeX 数学字体 + 一个中文回退字体
    //
    // 随库安装的 KaTeX 字体只有拉丁字母和希腊字母，做中文标签要另找
    // 一个系统字体兜底（找不到就只是中文显示不出来，不会出错）。
    // ------------------------------------------------------------------
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    // 已经写好的推导记录用暗一点的颜色，正在推的那一行用亮色
    const Color kDone{0.62f, 0.66f, 0.76f, 1.0f};

    // ------------------------------------------------------------------
    // 对象
    // ------------------------------------------------------------------
    auto title = make_math_text("一元二次方程求根公式的推导", 0.44f, fonts).set_color(WHITE);
    title.move_to(Vec2{0.0f, kTitleY});
    scene.add(title);

    // 每一步的式子：既作为形变的终点（src），也作为抄写到下方的记录（rec）
    std::vector<MobjectPtr> src;   // 形变终点，不进场景
    std::vector<MobjectPtr> rec;   // 推导记录，逐行淡入
    std::vector<MobjectPtr> labels;

    for (int i = 0; i < kStepCount; ++i) {
        const float y = kSlot0Y - static_cast<float>(i) * kSlotGap;

        auto s = make_math_text(kSteps[i].latex, kFormulaSize, fonts).set_color(WHITE);
        s.move_to(Vec2{0.0f, y});
        src.push_back(s);

        // 最后一行由"正在推的那个对象"担任，不需要单独再抄一份
        if (i + 1 < kStepCount) {
            auto r = make_math_text(kSteps[i].latex, kFormulaSize, fonts).set_color(kDone);
            r.move_to(Vec2{0.0f, y});
            rec.push_back(r);
        }

        auto label = make_math_text(kSteps[i].label, kLabelSize, fonts).set_color(CYAN);
        label.move_to(Vec2{0.0f, kLabelY});
        labels.push_back(label);
    }
    // 最后一行的式子染成黄色：形变时颜色会跟着插值过去
    src.back()->set_color(YELLOW);

    // 正在推的那一行：从第一行开始，往下逐行移动
    auto work = make_math_text(kSteps[0].latex, kFormulaSize, fonts).set_color(WHITE);
    work.move_to(Vec2{0.0f, kSlot0Y});
    scene.add(work);

    // 结论外面画的框（对准最后一行的墨迹中心）
    const float lastY = kSlot0Y - static_cast<float>(kStepCount - 1) * kSlotGap;
    auto box = make_rectangle(3.4f, 0.78f).set_fill(false).set_stroke(YELLOW, 0.026f);
    box.move_to(Vec2{0.0f, lastY + 0.165f});

    // 数值验证
    auto note = make_math_text("验证：a=1,b=-5,c=6 \\Rightarrow x_1=2,x_2=3", 0.30f, fonts)
                    .set_color(GREY);
    note.move_to(Vec2{0.0f, -3.25f});

    // ------------------------------------------------------------------
    // 动画
    // ------------------------------------------------------------------
    scene.play_parallel(Create(title, 0.7))
        .play_parallel(Create(labels[0], 0.9), Create(work, 0.9));

    for (int i = 1; i < kStepCount; ++i) {
        // ① 式子形变：相同的符号滑动过去，多出来的长出来，消失的缩回去。
        //    形变终点放在下一行，于是公式一边变形一边往下挪（Transform 会
        //    连位置一起插值，这正好省掉一个单独的 Shift）。
        scene.play(Transform(work, src[i]), 0.9);
        // ② 把刚推完的那一行抄写下来，同时换说明
        scene.play_parallel(FadeOut(labels[i - 1], 0.25), FadeIn(labels[i], 0.35),
                            FadeIn(rec[i - 1], 0.4));
    }

    // 结论：框住最后一行的求根公式
    scene.play(Create(box), 0.55);
    scene.play(FadeIn(note), 0.6);

    // ------------------------------------------------------------------
    // 输出
    // ------------------------------------------------------------------
    const std::string png = out_dir + "/quadratic_formula.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    // MP4：需要外部 ffmpeg（用 MATHANIM_FFMPEG 指定路径）
    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/quadratic_formula.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
