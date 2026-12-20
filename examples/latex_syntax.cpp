// ---------------------------------------------------------------------------
// LaTeX 语法速查表
//
// 一张"左列源码、右列结果"的对排版：每条语法左边是它本来的写法（普通文字），
// 右边是 mathanim 的 MathText 排出来的样子（矢量轮廓）。
//
// 覆盖：上下标 / 分数 / 根号 / 符号 / 函数名 / 大算符 limits / \left\right /
//       矩阵与分段函数环境 / aligned 对齐 / 重音 / \text / 字体切换 / 间距 / 别名
//
// 运行：
//   latex_syntax [输出目录]        默认输出到 output/
//   产出 output/latex_syntax.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/latex_syntax.mp4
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

/// 一行是什么
enum class Kind {
    Section,  ///< 小节标题（只有右列文字，按 \text 排）
    Row,      ///< 普通公式
    Tall,     ///< 高公式：矩阵 / 分段函数 / 多行对齐
    Limits    ///< 上下带 limits 的大算符
};

struct Entry {
    Kind kind;
    const char* code;   ///< 左列显示的 LaTeX 源码
    const char* latex;  ///< 右列交给 MathText 的 LaTeX
    float pitch;        ///< 到下一行的基线间距
};

// 版面：1400×2100 → 世界坐标 x ∈ [-7, 7]、y ∈ [-10.5, 10.5]
constexpr float kCodeX = -6.60f;     // 源码列左边缘
constexpr float kResultX = 3.05f;    // 结果列水平中心
constexpr float kDividerX = -0.65f;  // 两列之间的竖线
constexpr float kTopY = 8.05f;       // 第一条的基线
constexpr float kCodeSize = 0.205f;
constexpr float kResultSize = 0.31f;
constexpr float kSectionSize = 0.27f;

const Entry kEntries[] = {
    {Kind::Section, "", "\\text{1  基本：上下标 / 分数 / 根号 / 符号}", 0.52f},

    {Kind::Row, "x^2 + y_i", "x^2 + y_i", 0.46f},
    {Kind::Row, "\\frac{a}{b} + \\binom{n}{k}", "\\frac{a}{b} + \\binom{n}{k}", 0.52f},
    {Kind::Row, "\\sqrt{b^2 - 4ac}", "\\sqrt{b^2 - 4ac}", 0.48f},
    {Kind::Row, "\\alpha \\beta \\Gamma \\pi \\theta \\infty",
     "\\alpha \\beta \\Gamma \\pi \\theta \\infty", 0.46f},
    {Kind::Row, "\\sin x + \\cos^2 \\theta + \\log_2 n",
     "\\sin x + \\cos^2 \\theta + \\log_2 n", 0.52f},

    {Kind::Section, "", "\\text{2  大算符：上下标在正上 / 正下（∫ 例外，仍在右侧）}", 0.52f},

    {Kind::Limits, "\\sum_{i=1}^{n} i = \\frac{n(n+1)}{2}",
     "\\sum_{i=1}^{n} i = \\frac{n(n+1)}{2}", 0.80f},
    {Kind::Row, "\\int_0^1 x\\,dx = \\frac{1}{2}", "\\int_0^1 x\\,dx = \\frac{1}{2}", 0.56f},

    {Kind::Section, "", "\\text{3  定界符：自适应高度（left … right）}", 0.52f},

    {Kind::Row, "\\left( \\frac{a}{b} \\right)^2", "\\left( \\frac{a}{b} \\right)^2", 0.56f},
    {Kind::Row, "\\left[ \\sqrt{x} \\right] + \\left| \\frac{x}{y} \\right|",
     "\\left[ \\sqrt{x} \\right] + \\left| \\frac{x}{y} \\right|", 0.60f},
    {Kind::Row, "\\left\\{ a \\right\\}", "\\left\\{ a \\right\\}", 0.48f},
    {Kind::Row, "\\left. \\frac{dy}{dx} \\right|_{x=0}", "\\left. \\frac{dy}{dx} \\right|_{x=0}",
     0.56f},

    {Kind::Section, "", "\\text{4  环境：矩阵 / 分段函数 / 等号对齐}", 0.52f},

    {Kind::Tall, "\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}",
     "\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}", 0.84f},
    {Kind::Tall, "\\begin{bmatrix} 1 & 2 \\\\ 3 & 4 \\end{bmatrix}",
     "\\begin{bmatrix} 1 & 2 \\\\ 3 & 4 \\end{bmatrix}", 0.84f},
    {Kind::Tall, "\\begin{vmatrix} a & b \\\\ c & d \\end{vmatrix} = ad - bc",
     "\\begin{vmatrix} a & b \\\\ c & d \\end{vmatrix} = ad - bc", 0.84f},
    {Kind::Tall, "\\left| \\begin{matrix} a \\\\ b \\end{matrix} \\right|",
     "\\left| \\begin{matrix} a \\\\ b \\end{matrix} \\right|", 0.80f},
    {Kind::Tall, "\\begin{Vmatrix} 1 & 0 \\\\ 0 & 1 \\end{Vmatrix}",
     "\\begin{Vmatrix} 1 & 0 \\\\ 0 & 1 \\end{Vmatrix}", 0.84f},
    {Kind::Tall, "\\begin{cases} x & x \\ge 0 \\\\ -x & x < 0 \\end{cases}",
     "\\begin{cases} x & x \\ge 0 \\\\ -x & x < 0 \\end{cases}", 0.84f},
    {Kind::Tall, "\\begin{aligned} a &= b+c \\\\ &= d+e \\end{aligned}",
     "\\begin{aligned} a &= b+c \\\\ &= d+e \\end{aligned}", 0.80f},

    {Kind::Section, "", "\\text{5  重音：矢量 / 尖帽 / 横线 / 波浪 / 点}", 0.52f},

    {Kind::Row, "\\vec{a} \\cdot \\vec{b} = |\\vec{a}||\\vec{b}|\\cos\\theta",
     "\\vec{a} \\cdot \\vec{b} = |\\vec{a}||\\vec{b}|\\cos\\theta", 0.54f},
    {Kind::Row, "\\hat{x}\\ \\bar{x}\\ \\overline{AB}\\ \\tilde{x}\\ \\dot{x}",
     "\\hat{x}\\ \\bar{x}\\ \\overline{AB}\\ \\tilde{x}\\ \\dot{x}", 0.54f},

    {Kind::Section, "", "\\text{6  文字 / 字体切换 / 间距 / 关系符别名}", 0.52f},

    {Kind::Row, "\\text{当且仅当 } a \\ne 0 \\text{ 时}",
     "\\text{当且仅当 } a \\ne 0 \\text{ 时}", 0.48f},
    {Kind::Row, "\\mathrm{max}(x) \\quad \\mathit{abc}", "\\mathrm{max}(x) \\quad \\mathit{abc}",
     0.48f},
    {Kind::Row, "a\\,b \\quad a\\:b \\quad a\\;b \\quad a\\quad b",
     "a\\,b \\quad a\\:b \\quad a\\;b \\quad a\\quad b", 0.48f},
    {Kind::Row, "a < b \\le c \\ge d \\ne e \\approx f", "a < b \\le c \\ge d \\ne e \\approx f",
     0.48f},
};

constexpr int kEntryCount = static_cast<int>(sizeof(kEntries) / sizeof(kEntries[0]));

}  // namespace

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1400, 2100, 60);

    // KaTeX 字体没有汉字：小节标题、\text{} 和源码里的中文都靠回退字体
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    const Color kCodeColor{0.60f, 0.80f, 0.95f, 1.0f};   // 源码：浅蓝
    const Color kLineColor{0.22f, 0.26f, 0.32f, 1.0f};   // 分隔线：暗灰蓝

    // ---- 标题 ----
    auto title = make_math_text("\\text{mathanim LaTeX 语法速查}", 0.48f, fonts)
                     .set_color(WHITE)
                     .set_alignment(TextAlign::Left);
    title.move_to(Vec2{kCodeX, 9.13f});
    scene.add(title);

    auto subtitle =
        make_math_text("\\text{左列 = 源码写法   右列 = 排版结果（全部为矢量轮廓）}", 0.24f, fonts)
            .set_color(GREY)
            .set_alignment(TextAlign::Left);
    subtitle.move_to(Vec2{kCodeX, 8.55f});
    scene.add(subtitle);

    // ---- 两列之间的竖线 ----
    auto divider =
        make_line(Vec2{kDividerX, 8.28f}, Vec2{kDividerX, -9.72f}).set_stroke(kLineColor, 0.014f);
    scene.add(divider);

    // ---- 逐行排 ----
    struct Placed {
        Kind kind;
        MobjectHandle a;  ///< 小节标题 / 源码
        MobjectHandle b;  ///< 结果（小节标题为空）
    };
    std::vector<Placed> placed;

    float y = kTopY;
    for (int i = 0; i < kEntryCount; ++i) {
        const Entry& e = kEntries[i];
        if (e.kind == Kind::Section) {
            auto h = make_math_text(e.latex, kSectionSize, fonts)
                         .set_color(YELLOW)
                         .set_alignment(TextAlign::Left);
            h.move_to(Vec2{kCodeX, y});
            scene.add(h);
            placed.push_back({Kind::Section, h, {}});
        } else {
            // 源码：当普通文字排（保留空格，正体）
            auto c = make_text(e.code, kCodeSize, fonts)
                         .set_color(kCodeColor)
                         .set_alignment(TextAlign::Left);
            // 源码基线和公式的视觉中心对齐（高公式的视觉中心在基线下面）
            const float dy = (e.kind == Kind::Tall) ? -0.12f : 0.03f;
            c.move_to(Vec2{kCodeX, y + dy});
            scene.add(c);

            auto r = make_math_text(e.latex, kResultSize, fonts).set_color(WHITE);
            r.move_to(Vec2{kResultX, y});
            scene.add(r);
            placed.push_back({e.kind, c, r});
        }
        y -= e.pitch;
    }

    // ---- 动画：标题写出，然后逐行淡入（源码与结果同时）----
    scene.play_parallel(Create(title, 0.6), FadeIn(subtitle, 0.7), Create(divider, 0.9));
    for (const Placed& p : placed) {
        if (p.kind == Kind::Section) {
            scene.play(FadeIn(p.a, 0.3));
        } else {
            scene.play_parallel(FadeIn(p.a, 0.34), FadeIn(p.b, 0.34));
        }
    }
    scene.wait(1.5);

    // ---- 输出 ----
    const std::string png = out_dir + "/latex_syntax.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/latex_syntax.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
