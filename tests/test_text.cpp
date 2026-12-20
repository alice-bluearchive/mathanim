#include <mathanim/mathanim.hpp>

#include <cmath>
#include <filesystem>
#include <string>

#include "test_util.hpp"

using namespace mathanim;

namespace {

/// 所有轮廓组的总点数
std::size_t total_points(const std::vector<ContourGroup>& groups) {
    std::size_t n = 0;
    for (const auto& g : groups) {
        for (const auto& c : g) n += c.size();
    }
    return n;
}

bool has_content(const Mobject& m) {
    const auto groups = m.fill_groups();
    return total_points(groups) > 0;
}

/// 墨迹包围盒（世界单位）
struct InkBox {
    float min_x{0.0f}, max_x{0.0f}, min_y{0.0f}, max_y{0.0f};
    bool valid{false};
};

InkBox ink_box(const Mobject& m) {
    InkBox b;
    for (const ContourGroup& g : m.fill_groups()) {
        for (const Contour& c : g) {
            for (const Vec2& p : c) {
                if (!b.valid) {
                    b.min_x = b.max_x = p.x;
                    b.min_y = b.max_y = p.y;
                    b.valid = true;
                } else {
                    b.min_x = std::min(b.min_x, p.x);
                    b.max_x = std::max(b.max_x, p.x);
                    b.min_y = std::min(b.min_y, p.y);
                    b.max_y = std::max(b.max_y, p.y);
                }
            }
        }
    }
    return b;
}

/// 单个轮廓组的墨迹包围盒（空组返回全 0）
void group_box(const ContourGroup& g, float& min_x, float& max_x, float& min_y, float& max_y) {
    min_x = min_y = 1e9f;
    max_x = max_y = -1e9f;
    for (const Contour& c : g) {
        for (const Vec2& p : c) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    if (min_x > max_x) min_x = max_x = min_y = max_y = 0.0f;
}

/// 单个轮廓组的墨迹宽度
float group_box_width(const ContourGroup& g) {
    float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
    group_box(g, min_x, max_x, min_y, max_y);
    return max_x - min_x;
}

}  // namespace

int main() {
    std::printf("== truetype ==\n");

    // ---- UTF-8 编解码 ----
    {
        const auto cps = utf8_decode("A\xCE\xB1\xE4\xB8\xAD");
        CHECK(cps.size() == 3);
        CHECK(cps[0] == U'A');
        CHECK(cps[1] == 0x03B1);   // α
        CHECK(cps[2] == 0x4E2D);   // 中
        CHECK(utf8_encode(0x4E2D) == "\xE4\xB8\xAD");
        // 往返一致
        CHECK(utf8_decode(utf8_encode(0x03B1)).size() == 1);
    }

    // ---- 字体加载 ----
    auto fonts = FontSet::load_default();
    CHECK(fonts != nullptr);
    if (!fonts) return mathanim_test::summary("text");

    CHECK(fonts->main() != nullptr);
    CHECK(fonts->main()->valid());
    CHECK(fonts->main()->units_per_em() > 0.0f);
    CHECK(fonts->main()->ascender() > 0.0f);
    CHECK(fonts->main()->descender() < 0.0f);

    // ---- 字形轮廓 ----
    {
        const GlyphOutline* a = fonts->main()->glyph(U'A');
        CHECK(a != nullptr);
        if (a) {
            CHECK(a->contours.size() >= 2);  // 外轮廓 + 三角孔洞
            CHECK(a->advance > 0.5f && a->advance < 1.0f);
            // 包围盒：'A' 的高度应接近 cap height
            float max_y = -1e9f;
            for (const auto& contour : a->contours) {
                for (const Vec2& p : contour) max_y = std::max(max_y, p.y);
            }
            CHECK(max_y > 0.6f && max_y < 0.8f);
        }

        // 空格没有轮廓但有宽度
        const GlyphOutline* sp = fonts->main()->glyph(U' ');
        CHECK(sp != nullptr);
        if (sp) {
            CHECK(sp->contours.empty());
            CHECK(sp->advance > 0.0f);
        }

        // 宽度可测量
        const float w = Font::measure("ABC", *fonts->main());
        CHECK(w > 1.5f && w < 3.0f);
    }

    // ---- 希腊字母落在数学斜体字体里 ----
    {
        const GlyphOutline* alpha = fonts->math_italic()->glyph(0x03B1);
        CHECK(alpha != nullptr);
        if (alpha) CHECK(!alpha->contours.empty());
    }

    // ---- 大算符落在 Size1 字体里 ----
    {
        const GlyphOutline* sum = fonts->size1()->glyph(0x2211);
        CHECK(sum != nullptr);
        if (sum) CHECK(!sum->contours.empty());
    }

    std::printf("== text ==\n");

    // ---- 普通文字 ----
    {
        Text t("Hello", 1.0f, fonts);
        CHECK(t.width() > 0.0f);
        CHECK(t.height() > 0.0f);
        CHECK(has_content(t));
        CHECK(t.fill_groups().size() == 5);  // 每个字形一组

        // 字号放大 → 宽度同比放大
        Text t2("Hello", 2.0f, fonts);
        CHECK_NEAR(t2.width(), t.width() * 2.0, 1e-4);

        // 更长的字符串更宽
        Text t3("Hello world", 1.0f, fonts);
        CHECK(t3.width() > t.width());
    }

    // ---- 文字克隆 ----
    {
        Text t("ABC", 1.0f, fonts);
        auto c = t.clone();
        CHECK(c != nullptr);
        if (c) {
            CHECK(total_points(c->fill_groups()) == total_points(t.fill_groups()));
        }
    }

    // ---- 数学排版 ----
    {
        MathText m("x^2", 1.0f, fonts);
        CHECK(m.width() > 0.0f);
        CHECK(has_content(m));

        // 上标比基线高：整体高度应大于单字符
        MathText plain("x", 1.0f, fonts);
        CHECK(m.height() > plain.height());

        // 下标：深度更大
        MathText sub("x_i", 1.0f, fonts);
        CHECK(sub.width() > plain.width());
    }

    // ---- 分数：分数线必须存在 ----
    {
        MathText frac("\\frac{a}{b}", 1.0f, fonts);
        CHECK(frac.width() > 0.0f);
        // 分子分母用 scriptstyle（0.8 倍），所以比同行 "ab" 窄
        MathText ab("ab", 1.0f, fonts);
        CHECK(frac.width() < ab.width());
        // 但要容纳分子 + 留白，比单个字符宽
        MathText a("a", 1.0f, fonts);
        CHECK(frac.width() > a.width());
        // 三组轮廓：分子 + 分母 + 分数线
        CHECK(frac.fill_groups().size() >= 3);
    }

    // ---- 根号 ----
    {
        MathText rad("\\sqrt{x}", 1.0f, fonts);
        CHECK(rad.width() > 0.0f);
        CHECK(has_content(rad));
    }

    // ---- 希腊字母命令 ----
    {
        MathText g("\\alpha + \\beta", 1.0f, fonts);
        CHECK(g.width() > 0.0f);
        CHECK(has_content(g));
    }

    // ---- 大算符 ----
    {
        MathText s("\\sum_{i=1}^{n} i", 1.0f, fonts);
        CHECK(s.width() > 0.0f);
        CHECK(has_content(s));
    }

    // ---- 形变：文字之间可插值 ----
    {
        MathText a("x", 1.0f, fonts);
        MathText b("y", 1.0f, fonts);
        a.interpolate(b, 0.5f);
        CHECK(has_content(a));
    }

    // ---- 未知命令不应崩溃 ----
    {
        MathText weird("\\thiscommanddoesnotexist{}[]", 1.0f, fonts);
        CHECK(weird.width() >= 0.0f);
    }

    // ---- TeX 间距规则 ----
    {
        MathText a_only("a", 1.0f, fonts);
        MathText b_only("b", 1.0f, fonts);
        MathText minus_only("-", 1.0f, fonts);
        MathText plus_only("+", 1.0f, fonts);
        MathText eq_only("=", 1.0f, fonts);

        // 列表开头的二元运算符会降级成 Ord，所以 "-b" == "-" + "b"（中间不留空）
        MathText minus_b("-b", 1.0f, fonts);
        CHECK_NEAR(minus_b.width(), minus_only.width() + b_only.width(), 1e-3);

        // 中间的二元运算符两侧各有中空（2/9 em ≈ 0.222），所以明显更宽
        MathText a_plus_b("a+b", 1.0f, fonts);
        CHECK(a_plus_b.width() >
              a_only.width() + plus_only.width() + b_only.width() + 0.3f);

        // 关系符两侧各有粗空（5/18 em ≈ 0.278）
        MathText eq("a=b", 1.0f, fonts);
        CHECK(eq.width() > a_only.width() + eq_only.width() + b_only.width() + 0.4f);
    }

    // ---- 对齐 ----
    {
        // 默认居中：墨迹左右对称于 x = 0
        MathText m("\\alpha + \\beta", 1.0f, fonts);
        const InkBox c = ink_box(m);
        CHECK(c.valid);
        CHECK_NEAR(c.min_x + c.max_x, 0.0f, 1e-3);

        // 左对齐：墨迹左边缘落在 x = 0
        MathText left("\\alpha + \\beta", 1.0f, fonts);
        left.set_alignment(TextAlign::Left);
        const InkBox l = ink_box(left);
        CHECK(l.valid);
        CHECK_NEAR(l.min_x, 0.0f, 1e-3);

        // 右对齐：墨迹右边缘落在 x = 0
        MathText right("\\alpha + \\beta", 1.0f, fonts);
        right.set_alignment(TextAlign::Right);
        const InkBox r = ink_box(right);
        CHECK(r.valid);
        CHECK_NEAR(r.max_x, 0.0f, 1e-3);

        // 基线约定：y = 0 是基线，所以下标会伸到基线以下
        MathText sub("x_i", 1.0f, fonts);
        const InkBox s = ink_box(sub);
        CHECK(s.valid);
        CHECK(s.min_y < -0.05f);
    }

    // ---- 含非 ASCII 字符的路径也必须能打开 ----
    //
    // Windows 的窄字符文件 API 按系统 ANSI 代码页解释路径，
    // 中文路径会被误解码（表现为"字体找不到"）。这里做一次回归测试。
    {
        const std::string src = fonts->main()->path();
        CHECK(!src.empty());
        if (!src.empty()) {
            const std::filesystem::path dir =
                std::filesystem::path(".") / "字体测试";
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            const std::filesystem::path dst = dir / "KaTeX_Main-Regular.ttf";
            std::filesystem::copy_file(src, dst, ec);
            CHECK(!ec);

            auto f = Font::load(dst.u8string());
            CHECK(f != nullptr);
            if (f) {
                CHECK(f->valid());
                CHECK(f->family() == "KaTeX_Main");
            }
            std::filesystem::remove_all(dir, ec);
        }
    }

    // ---- 回退字体：KaTeX 字体没有中文，配一个系统中文字体就能显示 ----
    {
        auto cjk = Font::find_cjk_font();
        // 找不到中文字体不算失败（换个机器就没有），有的话必须能正常用
        if (cjk) {
            CHECK(cjk->valid());
            CHECK(cjk->has_glyph(U'中'));
            CHECK(cjk->has_glyph(U'文'));

            auto set = FontSet::load_default();
            CHECK(set != nullptr);
            if (set) {
                // 默认（没有回退字体）时中文是缺字形
                auto plain = make_math_text("中文", 1.0f, set);
                CHECK(plain->fill_groups().empty());

                // 挂上回退字体之后就能排出来了
                set->set_fallback(cjk);
                auto with_cjk = make_math_text("中文", 1.0f, set);
                CHECK(with_cjk->fill_groups().size() == 2);
                CHECK(!with_cjk->fill_groups().empty());
            }
        } else {
            std::printf("  (no CJK font found, skipping)\n");
        }
    }

    // ---- 新排版能力：定界符 / 矩阵 / 分段函数 / 对齐 / 重音 / limits / 间距 ----
    {
        // Size2 字体（1.8em 大定界符）随库加载
        CHECK(fonts->size2() != nullptr);
        if (fonts->size2()) {
            const GlyphOutline* big_paren = fonts->size2()->glyph(U'(');
            CHECK(big_paren != nullptr && !big_paren->contours.empty());
        }

        // \left( \frac{a}{b} \right)：括号要像分数那么高
        const InkBox frac_only = ink_box(MathText("\\frac{a}{b}", 1.0f, fonts));
        const InkBox frac_paren =
            ink_box(MathText("\\left( \\frac{a}{b} \\right)", 1.0f, fonts));
        CHECK(frac_only.valid && frac_paren.valid);
        CHECK(frac_paren.max_y - frac_paren.min_y > frac_only.max_y - frac_only.min_y);
        // 分数 3 组（分子/分母/分数线）+ 左右括号 2 组
        CHECK(MathText("\\left( \\frac{a}{b} \\right)", 1.0f, fonts).fill_groups().size() == 5);
        // 空定界符 \left. ... \right. 不画东西
        CHECK(MathText("\\left. x \\right.", 1.0f, fonts).fill_groups().size() == 1);
        // \left. 只留右边
        CHECK(MathText("\\left. x \\right|", 1.0f, fonts).fill_groups().size() == 2);

        // 矩阵：4 个字母 + 2 个括号；两行不能重叠，整体明显高于单行
        {
            MathText pm("\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}", 1.0f, fonts);
            CHECK(pm.fill_groups().size() == 6);
            const InkBox pmb = ink_box(pm);
            CHECK(pmb.valid);
            CHECK(pmb.max_y - pmb.min_y > 1.5f);
            // 第一行 a/b 的墨迹在 y ∈ [0, 0.45] 附近，第二行 c/d 在 y ≈ [-1.2, -0.75]
            // （括号高 ~2，靠高度把它们排除）
            int upper = 0, lower = 0;
            for (const ContourGroup& g : pm.fill_groups()) {
                float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
                group_box(g, min_x, max_x, min_y, max_y);
                if (max_y - min_y < 0.9f) {  // 字母，不算括号
                    if (max_y > 0.0f) ++upper;
                    if (min_y < -0.5f) ++lower;
                }
            }
            CHECK(upper == 2 && lower == 2);
        }
        // 不同环境给不同定界符
        CHECK(MathText("\\begin{bmatrix} a & b \\\\ c & d \\end{bmatrix}", 1.0f, fonts)
                  .fill_groups().size() == 6);
        CHECK(MathText("\\begin{vmatrix} a & b \\\\ c & d \\end{vmatrix}", 1.0f, fonts)
                  .fill_groups().size() == 6);
        // Vmatrix 的双竖线是自己画的两条细矩形
        {
            MathText vm("\\begin{Vmatrix} a \\\\ b \\end{Vmatrix}", 1.0f, fonts);
            CHECK(vm.fill_groups().size() == 6);  // 2 字母 + 左右各 2 根竖线
        }

        // cases：大括号 + 两行；\ge 有别名（以前只认 \geq）
        {
            MathText cs(
                "|x| = \\begin{cases} x & x \\ge 0 \\\\ -x & x < 0 \\end{cases}", 1.0f, fonts);
            const InkBox b = ink_box(cs);
            CHECK(b.valid);
            CHECK(b.max_y - b.min_y > 1.8f);
            MathText ge("a \\ge b", 1.0f, fonts);
            MathText ab("ab", 1.0f, fonts);
            CHECK(ge.width() > ab.width() + 0.8f);
            MathText ne("a \\ne b", 1.0f, fonts);
            CHECK(ne.width() > ab.width() + 0.8f);
        }

        // aligned：两行的 "=" 必须落在同一个 x 上（等号对齐）
        {
            MathText al("\\begin{aligned} x &= 1 \\\\ -y &= 2 \\end{aligned}", 1.0f, fonts);
            const InkBox b = ink_box(al);
            CHECK(b.valid);
            CHECK(b.max_y - b.min_y > 1.2f);
            std::vector<float> eq_x;
            for (const ContourGroup& g : al.fill_groups()) {
                float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
                group_box(g, min_x, max_x, min_y, max_y);
                // "=" 的特征：宽 ~0.66、高 ~0.24
                if (max_x - min_x > 0.55f && max_x - min_x < 0.75f &&
                    max_y - min_y > 0.15f && max_y - min_y < 0.35f) {
                    eq_x.push_back(min_x);
                }
            }
            CHECK(eq_x.size() == 2);
            if (eq_x.size() == 2) CHECK_NEAR(eq_x[0], eq_x[1], 1e-3f);
        }

        // 大算符 / lim 的上下标排在正上正下
        {
            MathText sum("\\sum_{i=1}^{n}", 1.0f, fonts);
            const InkBox sb = ink_box(sum);
            CHECK(sb.valid);
            CHECK(sb.max_y > 0.95f);  // 上标 n 在 ∑ 正上方
            CHECK(sum.width() < 1.9f);  // 横向没有把上下标挤到右边

            MathText lim("\\lim_{x \\to 0}", 1.0f, fonts);
            MathText lim_plain("\\lim", 1.0f, fonts);
            CHECK(lim.width() < lim_plain.width() + 1.0f);  // 下标在正下方，不加宽
            const InkBox lb = ink_box(lim);
            CHECK(lb.valid);
            CHECK(lb.min_y < -0.4f);
        }

        // \binom：n 压 k，外加圆括号
        {
            MathText bn("\\binom{n}{k}", 1.0f, fonts);
            CHECK(bn.fill_groups().size() == 4);
            const InkBox b = ink_box(bn);
            CHECK(b.valid);
            CHECK(b.max_y - b.min_y > 1.0f);
        }

        // 重音：\vec \hat \bar \overline \tilde \dot 都会在字身上方加东西
        {
            const InkBox plain = ink_box(MathText("a", 1.0f, fonts));
            for (const char* cmd : {"\\vec{a}", "\\hat{a}", "\\bar{a}", "\\dot{a}"}) {
                const InkBox b = ink_box(MathText(cmd, 1.0f, fonts));
                CHECK(b.valid);
                CHECK(b.max_y > plain.max_y + 0.08f);
            }
            // \overline 横跨整个内容
            MathText ov("\\overline{AB}", 1.0f, fonts);
            MathText ab("AB", 1.0f, fonts);
            CHECK_NEAR(ov.width(), ab.width(), 1e-3);
            CHECK(ink_box(ov).max_y > ink_box(ab).max_y + 0.08f);
            // \tilde 用字体里的波浪字形
            CHECK(ink_box(MathText("\\tilde{a}", 1.0f, fonts)).max_y > plain.max_y + 0.05f);
        }

        // \text{...}：保留空格、正体
        {
            MathText spaced("\\text{a b}", 1.0f, fonts);
            MathText joined("ab", 1.0f, fonts);
            CHECK(spaced.width() > joined.width() + 0.2f);
            // 正体：和普通 Text（主字体）同宽；数学模式里 AB 是斜体，宽度不同
            MathText upright("\\text{AB}", 1.0f, fonts);
            Text upright_ref("AB", 1.0f, fonts);
            CHECK_NEAR(upright.width(), upright_ref.width(), 1e-3);
            CHECK(upright.fill_groups().size() == 2);
            // \mathrm{AB} 也是正体
            MathText roman("\\mathrm{AB}", 1.0f, fonts);
            CHECK_NEAR(roman.width(), upright_ref.width(), 1e-3);
            // \mathrm 不带大括号时也要作用于后面的原子（\mathrm d）
            MathText single("\\mathrm d", 1.0f, fonts);
            Text d_ref("d", 1.0f, fonts);
            CHECK_NEAR(single.width(), d_ref.width(), 1e-3);
        }

        // 间距命令
        {
            MathText ab("ab", 1.0f, fonts);
            MathText thin("a\\,b", 1.0f, fonts);
            MathText quad("a\\quad b", 1.0f, fonts);
            CHECK(thin.width() > ab.width() + 0.1f);
            CHECK(quad.width() > thin.width() + 0.6f);
        }

        // 数学里的 "-" 是减号 U+2212（在数学轴上），不是贴基线的连字符
        {
            const InkBox minus_box = ink_box(MathText("-", 1.0f, fonts));
            CHECK(minus_box.valid);
            CHECK(minus_box.min_y > 0.15f);
        }

        // 函数名与后面的变量之间有细空：\sin x 不会挤成 "sinx"
        {
            MathText sin_x("\\sin x", 1.0f, fonts);
            MathText sin("\\sin", 1.0f, fonts);
            MathText x("x", 1.0f, fonts);
            CHECK(sin_x.width() > sin.width() + x.width() + 0.1f);
            // 但 a\sin x 的这类函数名不该被当成 Ord 贴着前面
            MathText two("2\\sin x", 1.0f, fonts);
            MathText two_sin("2\\sin", 1.0f, fonts);
            CHECK(two.width() > two_sin.width() + x.width() + 0.1f);
        }
    }

    // ---- 符号键与按符号匹配的形变（TransformMatchingTex 的基础）----
    {
        MathText a("x^2 + 2x + 1 = 0", 0.5f, fonts);
        MathText b("x^2 + 2x = -1", 0.5f, fonts);
        CHECK(a.group_keys().size() == a.fill_groups().size());
        CHECK(b.group_keys().size() == b.fill_groups().size());
        // 同一个符号在不同公式里键相同
        MathText x_only("x", 0.5f, fonts);
        CHECK(x_only.group_keys().size() == 1);
        CHECK(x_only.group_keys()[0] == a.group_keys()[0]);
        // 正体 x（\mathrm）和斜体 x 是两个不同的符号
        MathText upright_x("\\mathrm{x}", 0.5f, fonts);
        CHECK(upright_x.group_keys().size() == 1);
        CHECK(upright_x.group_keys()[0] != x_only.group_keys()[0]);

        const auto ga = a.fill_groups();
        const auto gb = b.fill_groups();
        const std::size_t na = ga.size();
        const std::size_t nb = gb.size();
        CHECK(na == 9 && nb == 8);
        const auto r = morph_groups_matched(ga, a.group_keys(), gb, b.group_keys(), 0.5f);
        CHECK(r.size() >= std::max(na, nb) && r.size() <= na + nb);
        CHECK(r.size() == 11);  // 配对 6 组（x,2,+,2,x,=）：9+8−6
        // 同一个 alpha 重复调用结果一致
        const auto r2 = morph_groups_matched(ga, a.group_keys(), gb, b.group_keys(), 0.5f);
        CHECK(r2.size() == r.size());
        // 可以顺手拿到结果组的键（长度与组数一致；收缩的组是死键）
        std::vector<std::string> rk;
        const auto r3 = morph_groups_matched(ga, a.group_keys(), gb, b.group_keys(), 0.5f, &rk);
        CHECK(r3.size() == r.size());
        CHECK(rk.size() == r.size());

        // 只共享 "a" 的 "ab" → "ad"：a 保留并平移，b 收缩、d 长出
        MathText ab("ab", 0.5f, fonts);
        MathText ad("ad", 0.5f, fonts);
        const auto m0 = morph_groups_matched(ab.fill_groups(), ab.group_keys(), ad.fill_groups(),
                                             ad.group_keys(), 0.0f);
        const auto m1 = morph_groups_matched(ab.fill_groups(), ab.group_keys(), ad.fill_groups(),
                                             ad.group_keys(), 1.0f);
        CHECK(m0.size() == 3 && m1.size() == 3);
        // alpha=0：a 完整、b 还是完整的（接下来才收缩）、d 还没长出来
        CHECK(group_box_width(m0[0]) > 0.1f);
        CHECK(group_box_width(m0[1]) > 0.1f);
        CHECK(group_box_width(m0[2]) < 1e-3f);
        // alpha=1：反过来，d 完整、b 已缩成点
        CHECK(group_box_width(m1[2]) > 0.1f);
        CHECK(group_box_width(m1[1]) < 1e-3f);

        // 定界符的键区分左右：\left( x \right) 的左右括号键不同
        MathText del("\\left( x \\right)", 0.5f, fonts);
        CHECK(del.group_keys().size() == 3);
        CHECK(del.group_keys().front()[0] == 'L');
        CHECK(del.group_keys().back()[0] == 'R');
        CHECK(del.group_keys().front() != del.group_keys().back());
        // 左括号只和左括号配对：\left(x\right) → \left(y\right) 只配 2 个括号
        MathText dey("\\left( y \\right)", 0.5f, fonts);
        const auto dm = morph_groups_matched(del.fill_groups(), del.group_keys(),
                                             dey.fill_groups(), dey.group_keys(), 0.5f);
        CHECK(dm.size() == 4);  // 2 括号配对 + x 收缩 + y 长出

        // 矩阵：每个单元字形都有键，左右定界符带 L/R 前缀
        MathText pm("\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}", 0.5f, fonts);
        CHECK(pm.group_keys().size() == pm.fill_groups().size());
        CHECK(pm.group_keys().size() == 6);
        CHECK(pm.group_keys().front()[0] == 'L' && pm.group_keys().back()[0] == 'R');

        // 键数量对不上时退化成普通（尺寸相似度）配对：组数 = max(na, nb)
        const auto fb = morph_groups_matched(ab.fill_groups(), {}, ad.fill_groups(), {}, 0.5f);
        CHECK(fb.size() == 2);
    }

    // ---- 字体/排版优化：\sqrt[n] 根指数、斜体修正、自适应细分 ----
    {
        // \sqrt[3]{x}：根指数 3 压在根号左上角，整体比 \sqrt{x} 高
        MathText sq("\\sqrt{x}", 1.0f, fonts);
        MathText cb("\\sqrt[3]{x}", 1.0f, fonts);
        CHECK(cb.fill_groups().size() == sq.fill_groups().size() + 1);  // 多一个 3
        CHECK_NEAR(cb.width(), sq.width(), 1e-3);  // 指数收在根号上勾里，不撑宽
        const InkBox bq = ink_box(sq);
        const InkBox bc = ink_box(cb);
        CHECK(bq.valid && bc.valid);
        CHECK(bc.max_y > bq.max_y + 0.05f);
        // 指数确实在左边（在根号上勾附近）：最左墨迹不比 \sqrt{x} 更靠右
        CHECK(bc.min_x <= bq.min_x + 1e-3f);

        // 斜体修正：f^2 的上标 2 不能压到斜体 f 探出的钩上
        MathText f2("f^2", 1.0f, fonts);
        CHECK(f2.fill_groups().size() == 2);
        float f_max_x = 0.0f;
        float two_min_x = 0.0f;
        {
            float x0 = 0, x1 = 0, y0 = 0, y1 = 0;
            group_box(f2.fill_groups()[0], x0, x1, y0, y1);
            f_max_x = x1;
            group_box(f2.fill_groups()[1], x0, x1, y0, y1);
            two_min_x = x0;
        }
        CHECK(two_min_x >= f_max_x - 0.01f);
        // 上标与斜体 f 之间要留出可见空隙（修正后约 0.05em，修正前会贴住甚至压上）
        const float f_gap = two_min_x - f_max_x;
        CHECK(f_gap > 0.02f);

        // 自适应细分：曲线字形点数合理（弯的不过稀、直边不浪费）
        const auto* paren = fonts->main()->glyph(U'(');
        CHECK(paren != nullptr && !paren->contours.empty());
        if (paren && !paren->contours.empty()) {
            const std::size_t n = paren->contours[0].size();
            CHECK(n >= 6 && n <= 90);
        }
        const auto* oval = fonts->main()->glyph(U'o');
        CHECK(oval != nullptr && !oval->contours.empty());
        if (oval && !oval->contours.empty()) {
            std::size_t total = 0;
            for (const auto& c : oval->contours) total += c.size();
            CHECK(total >= 8 && total <= 200);
        }
    }

    // ---- 文字样式（TextStyle）与字体族（FontFamily） ----
    {
        // 字体集合自带无衬线字体（用户可选 SansSerif）
        CHECK(fonts->sans_serif() != nullptr);

        const TextStyle st = TextStyle::title(0.5f)
                                 .with_color(RED)
                                 .with_opacity(0.6f)
                                 .with_alignment(TextAlign::Left)
                                 .with_family(FontFamily::SansSerif);
        CHECK_NEAR(st.font_size, 0.5f, 1e-6);
        CHECK(st.color == RED);
        CHECK_NEAR(st.opacity, 0.6f, 1e-6);
        CHECK(st.alignment == TextAlign::Left);
        CHECK(st.family == FontFamily::SansSerif);
        CHECK_NEAR(TextStyle::body().font_size, 0.30f, 1e-6);
        CHECK_NEAR(TextStyle::caption().font_size, 0.26f, 1e-6);
        CHECK(TextStyle::caption().color == GREY);

        auto styled = make_text("Hello", st, fonts);
        CHECK(styled != nullptr);
        const auto* txt = dynamic_cast<const Text*>(styled.get());
        CHECK(txt != nullptr);
        if (txt) {
            CHECK(txt->content() == "Hello");
            CHECK(txt->family() == FontFamily::SansSerif);
            CHECK(txt->color() == RED);
            CHECK_NEAR(txt->opacity(), 0.6f, 1e-6);
            CHECK(!txt->fill_groups().empty());
        }

        // 三种字体族的 'a' 轮廓互不相同（Serif 衬线 / Sans 无衬线 / Math 斜体）
        Text serif("a", 1.0f, fonts);
        Text sans("a", 1.0f, fonts);
        sans.set_family(FontFamily::SansSerif);
        Text ital("a", 1.0f, fonts);
        ital.set_family(FontFamily::MathItalic);
        CHECK(serif.family() == FontFamily::Serif);
        CHECK(sans.family() == FontFamily::SansSerif);
        CHECK(ital.family() == FontFamily::MathItalic);
        CHECK(serif.fill_groups() != sans.fill_groups());
        CHECK(sans.fill_groups() != ital.fill_groups());
        CHECK(serif.fill_groups() != ital.fill_groups());

        // 缺字回退：MathItalic 没有中文 → 走回退字体（仍然排得出字形）
        if (auto cjk_font = Font::find_cjk_font()) {
            auto f2 = FontSet::make(fonts->main(), fonts->math_italic(), fonts->size1(),
                                    fonts->ams(), fonts->size2(), fonts->sans_serif());
            f2->set_fallback(cjk_font);
            Text mixed("a\xE4\xB8\xAD", 0.6f, f2);
            mixed.set_family(FontFamily::MathItalic);
            CHECK(mixed.fill_groups().size() == 2);
        }

        // clone 保留字体族
        auto sans_copy = sans.clone();
        const auto* sans2 = dynamic_cast<const Text*>(sans_copy.get());
        CHECK(sans2 != nullptr && sans2->family() == FontFamily::SansSerif);
        CHECK(sans2 != nullptr && sans2->fill_groups() == sans.fill_groups());

        // MathText 也接受 TextStyle（字号 / 颜色 / 对齐；family 忽略）
        auto mt = make_math_text("\\frac{a}{b}", TextStyle::body(0.5f).with_color(CYAN), fonts);
        const auto* m = dynamic_cast<const MathText*>(mt.get());
        CHECK(m != nullptr);
        if (m) {
            CHECK_NEAR(m->font_size(), 0.5f, 1e-6);
            CHECK(m->color() == CYAN);
            MathText plain("\\frac{a}{b}", 0.5f, fonts);
            CHECK_NEAR(m->width(), plain.width(), 1e-4);
            CHECK(m->fill_groups().size() == plain.fill_groups().size());
        }
    }

    return mathanim_test::summary("text");
}
