// ---------------------------------------------------------------------------
// LaTeX 排版能力展示
//
// 这个示例把阶段 4 新补上的排版能力排成一张"海报"，逐行写出：
//   * \left( ... \right) 自适应高度的定界符（圆括号 / 竖线 / 方括号 / 双竖线）
//   * 矩阵环境：pmatrix / bmatrix / vmatrix / Vmatrix / matrix
//   * 分段函数 cases（左对齐 + 大括号）
//   * 对齐环境 aligned（奇偶列右/左交替，等号对齐）
//   * 重音：\vec \hat \bar \overline \tilde \dot
//   * 大算符上下标：\sum_{i=1}^{n}、\lim_{x \to 0} 正上 / 正下
//   * \binom{n}{k} 二项式系数
//   * \text{...} 保留空格、正体；中文走回退字体
//
// 运行：
//   latex_showcase [输出目录]      默认输出到 output/
//   产出 output/latex_showcase.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/latex_showcase.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

namespace {

/// 一行展示：左侧中文标签 + 中间的例子
struct Row {
    const char* label;
    const char* latex;
    float y;        ///< 公式基线（也是标签基线）
    float dy_label; ///< 标签基线偏移（矩阵那几行公式视觉中心比基线低）
};

// 版面：1280×960 → 世界坐标 x ∈ [-7, 7]、y ∈ [-5.25, 5.25]
constexpr float kFormulaX = 0.85f;   // 公式水平中心
constexpr float kLabelX = -6.35f;    // 标签左边缘
constexpr float kFontSize = 0.36f;
constexpr float kLabelSize = 0.24f;
constexpr float kTitleY = 4.62f;

const Row kRows[] = {
    {"自适应定界符", "\\left( \\frac{a}{b} \\right)^2 + \\left| \\frac{x}{y} \\right| + \\left[ \\frac{1}{2} \\right]",
     3.72f, 0.0f},
    {"矩阵乘法", "\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix} \\begin{pmatrix} x \\\\ y \\end{pmatrix} = \\begin{pmatrix} ax+by \\\\ cx+dy \\end{pmatrix}",
     2.52f, -0.16f},
    {"行列式与范数矩阵", "\\left| \\begin{matrix} a & b \\\\ c & d \\end{matrix} \\right| = ad - bc \\qquad \\begin{Vmatrix} 1 & 2 \\\\ 3 & 4 \\end{Vmatrix}",
     1.34f, -0.16f},
    {"分段函数 cases", "|x| = \\begin{cases} x & x \\ge 0 \\\\ -x & x < 0 \\end{cases}",
     0.22f, -0.10f},
    {"对齐环境 aligned", "\\begin{aligned} (a+b)^2 &= a^2 + 2ab + b^2 \\\\ &= a^2 + b^2 + 2ab \\end{aligned}",
     -0.98f, -0.18f},
    {"重音与向量", "\\vec{a} \\cdot \\vec{b} = |\\vec{a}||\\vec{b}|\\cos\\theta \\quad \\hat{x} \\ \\bar{x} \\ \\overline{AB} \\ \\tilde{x} \\ \\dot{x}",
     -2.22f, 0.0f},
    {"极限、求和、二项式", "\\lim_{x \\to 0} \\frac{\\sin x}{x} = 1 \\qquad \\sum_{i=1}^{n} i = \\frac{n(n+1)}{2} \\qquad \\binom{n}{k} = \\frac{n!}{k!(n-k)!}",
     -3.22f, 0.02f},
    {"普通文字与中文", "\\text{当且仅当 } a \\ne 0 \\text{ 时，} x = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}",
     -4.42f, 0.0f},
};

constexpr int kRowCount = static_cast<int>(sizeof(kRows) / sizeof(kRows[0]));

}  // namespace

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 960, 60);

    // KaTeX 字体没有汉字，标签和 \text{} 里的中文靠回退字体
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    auto title =
        make_math_text("\\text{LaTeX 排版能力展示}", 0.46f, fonts).set_color(WHITE);
    title.move_to(Vec2{0.0f, kTitleY});
    scene.add(title);

    std::vector<MobjectHandle> labels;
    std::vector<MobjectHandle> formulas;

    for (int i = 0; i < kRowCount; ++i) {
        const Row& r = kRows[i];
        auto label = make_math_text(std::string("\\text{") + r.label + "}", kLabelSize, fonts)
                         .set_color(CYAN)
                         .set_alignment(TextAlign::Left);
        label.move_to(Vec2{kLabelX, r.y + r.dy_label});
        scene.add(label);
        labels.push_back(label);

        auto formula = make_math_text(r.latex, kFontSize, fonts).set_color(WHITE);
        formula.move_to(Vec2{kFormulaX, r.y});
        scene.add(formula);
        formulas.push_back(formula);
    }

    // ------------------------------------------------------------------
    // 动画：标题淡入，然后逐行"写出"（Create 按轮廓组顺序显现）
    // ------------------------------------------------------------------
    scene.play(FadeIn(title, 0.7));
    for (int i = 0; i < kRowCount; ++i) {
        scene.play(Create(labels[static_cast<std::size_t>(i)], 0.35));
        scene.play(Create(formulas[static_cast<std::size_t>(i)], 0.8));
        scene.wait(0.12);
    }
    scene.wait(1.0);

    // ------------------------------------------------------------------
    // 输出
    // ------------------------------------------------------------------
    const std::string png = out_dir + "/latex_showcase.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    // MP4：需要外部 ffmpeg（用 MATHANIM_FFMPEG 指定路径）
    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/latex_showcase.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
