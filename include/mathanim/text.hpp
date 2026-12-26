#pragma once

#include <memory>
#include <string>
#include <vector>

#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/truetype.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 文字排版（方案阶段 4）
//
// 方案 §5.6 的建议是"先用 FreeType 做普通文字，LaTeX 拖到阶段 4"。
// 本库不引入 FreeType（会破坏零依赖 + 跨平台构建），改成自带 TrueType
// 轮廓解析器（见 truetype.hpp），好处是：
//   - 字形是矢量轮廓，能直接参与 Transform 形变动画（位图做不到）
//   - 不依赖系统字体，任何机器上渲染结果一致（方案 §5.7 确定性渲染）
//
// 提供两级排版：
//   Text     —— 普通字符串（可含 UTF-8），逐字排版
//   MathText —— LaTeX 风格的轻量子集：^ 上标、_ 下标、\frac{}{} 分数、
//               \sqrt{} 根号、\alpha 等希腊字母命令
// ---------------------------------------------------------------------------

/// 字体集合：把"数学排版需要的几种字体"打包，方便一次加载
class MATHANIM_API FontSet {
public:
    /// 载入默认字体集合（从 third_party/fonts 或系统字体目录）
    static std::shared_ptr<FontSet> load_default();

    /// 手动指定各字体（size2 及之后的字体均可省略：没有 size2 时更大的定界符直接纵向拉伸，
    /// 没有 sans_serif 时 FontFamily::SansSerif 退化成主字体，没有 bold / caligraphic /
    /// typewriter 时 \mathbf / \mathcal / \mathtt 退化成主字体）
    static std::shared_ptr<FontSet> make(std::shared_ptr<Font> main,
                                         std::shared_ptr<Font> math_italic,
                                         std::shared_ptr<Font> size1,
                                         std::shared_ptr<Font> ams,
                                         std::shared_ptr<Font> size2 = nullptr,
                                         std::shared_ptr<Font> sans_serif = nullptr,
                                         std::shared_ptr<Font> bold = nullptr,
                                         std::shared_ptr<Font> caligraphic = nullptr,
                                         std::shared_ptr<Font> typewriter = nullptr);

    const std::shared_ptr<Font>& main() const { return main_; }
    const std::shared_ptr<Font>& math_italic() const { return math_italic_; }
    const std::shared_ptr<Font>& size1() const { return size1_; }
    const std::shared_ptr<Font>& ams() const { return ams_; }
    /// 大号字体（KaTeX_Size2）：\left \right 与矩阵定界符的第二档候选
    const std::shared_ptr<Font>& size2() const { return size2_; }
    /// 无衬线字体（KaTeX_SansSerif）：Text 的 FontFamily::SansSerif 使用
    const std::shared_ptr<Font>& sans_serif() const { return sans_serif_; }
    /// 粗体（KaTeX_Main-Bold）：\mathbf 使用
    const std::shared_ptr<Font>& bold() const { return bold_; }
    /// 花体（KaTeX_Caligraphic）：\mathcal 使用
    const std::shared_ptr<Font>& caligraphic() const { return caligraphic_; }
    /// 等宽字体（KaTeX_Typewriter）：\mathtt 与 FontFamily::Typewriter 使用
    const std::shared_ptr<Font>& typewriter() const { return typewriter_; }

    /// 回退字体：上面四种字体里都没有的字符（例如中文）用它
    ///
    /// 随库安装的 KaTeX 字体只覆盖拉丁字母和希腊字母，做中文标签时
    /// 需要额外指定一个中文字体：
    ///
    ///   auto fonts = FontSet::load_default();
    ///   fonts->set_fallback(Font::find_cjk_font());   // 找不到时自动忽略
    ///
    /// 不设置回退字体时行为和以前完全一样（缺字形就当空格），
    /// 所以默认不自动开启 —— 渲染结果保持确定性。
    const std::shared_ptr<Font>& fallback() const { return fallback_; }
    FontSet& set_fallback(std::shared_ptr<Font> font) {
        fallback_ = std::move(font);
        return *this;
    }

private:
    std::shared_ptr<Font> main_;
    std::shared_ptr<Font> math_italic_;
    std::shared_ptr<Font> size1_;
    std::shared_ptr<Font> ams_;
    std::shared_ptr<Font> size2_;
    std::shared_ptr<Font> sans_serif_;
    std::shared_ptr<Font> bold_;
    std::shared_ptr<Font> caligraphic_;
    std::shared_ptr<Font> typewriter_;
    std::shared_ptr<Font> fallback_;
};

/// 文字字体族（用户可选的"文字样式"之一）
enum class FontFamily {
    Serif,       ///< KaTeX_Main：带衬线正体（默认）
    SansSerif,   ///< KaTeX_SansSerif：无衬线正体
    MathItalic,  ///< KaTeX_Math-Italic：数学斜体（字母倾斜，数字回退正体）
    Typewriter,  ///< KaTeX_Typewriter：等宽字体（代码块 / 表格对齐）
};

/// 文字样式：字号 / 颜色 / 不透明度 / 对齐 / 字体族。
///
/// 配合重载工厂使用（也可以自己把字段搬到 Text/MathText 上）：
///
///   auto title = make_text("Surface Style", TextStyle::title().with_family(FontFamily::SansSerif),
///                          fonts);
///   auto note  = make_text("说明", TextStyle::caption().with_color(theme.muted), fonts);
struct TextStyle {
    float font_size{1.0f};
    Color color{WHITE};
    float opacity{1.0f};
    TextAlign alignment{TextAlign::Center};
    FontFamily family{FontFamily::Serif};

    /// 预设：标题 / 小标题 / 正文 / 注释（默认都是主字体、居中、白色；注释为灰色）
    static TextStyle title(float font_size = 0.42f) {
        TextStyle s;
        s.font_size = font_size;
        return s;
    }
    static TextStyle heading(float font_size = 0.34f) {
        TextStyle s;
        s.font_size = font_size;
        return s;
    }
    static TextStyle body(float font_size = 0.30f) {
        TextStyle s;
        s.font_size = font_size;
        return s;
    }
    static TextStyle caption(float font_size = 0.26f) {
        TextStyle s;
        s.font_size = font_size;
        s.color = GREY;
        return s;
    }

    // 链式微调（返回值，方便套在预设后面）
    TextStyle with_size(float v) const {
        TextStyle s = *this;
        s.font_size = v;
        return s;
    }
    TextStyle with_color(const Color& c) const {
        TextStyle s = *this;
        s.color = c;
        return s;
    }
    TextStyle with_opacity(float v) const {
        TextStyle s = *this;
        s.opacity = v;
        return s;
    }
    TextStyle with_alignment(TextAlign a) const {
        TextStyle s = *this;
        s.alignment = a;
        return s;
    }
    TextStyle with_family(FontFamily f) const {
        TextStyle s = *this;
        s.family = f;
        return s;
    }
};

/// 普通文字：一串 UTF-8 字符，按字宽依次排开
///
/// 坐标系：y = 0 是基线（x 向右，y 向上），与 TeX 的基线约定一致；
/// x = 0 默认落在文字的**水平中心**（和 Circle/Square 等其它 Mobject
/// 一样，move_to 会把文字摆在目标位置），需要左对齐/右对齐时用
/// set_alignment(TextAlign::Left / Right) 切换。
class MATHANIM_API Text : public Mobject {
public:
    explicit Text(std::string content = "", float font_size = 1.0f);
    Text(std::string content, float font_size, std::shared_ptr<FontSet> fonts);

    /// 内容（UTF-8）
    const std::string& content() const { return content_; }
    /// 字号（相对 em，1.0 = 一个 em 高）
    float font_size() const { return font_size_; }
    /// 排版后的总宽度（世界单位）
    float width() const { return width_; }
    /// 排版后的总高度（世界单位，从基线往上）
    float height() const { return height_; }
    /// 字体族（Serif / SansSerif / MathItalic / Typewriter）
    FontFamily family() const { return family_; }
    /// 使用的字体集合（DecimalNumber 克隆 / 重建时需要）
    const std::shared_ptr<FontSet>& fonts() const { return fonts_; }

    Text& set_content(std::string content);
    Text& set_font_size(float size);
    Text& set_fonts(std::shared_ptr<FontSet> fonts);
    Text& set_family(FontFamily family);
    Text& set_alignment(TextAlign align) override;

    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
    std::unique_ptr<Mobject> clone() const override;
    /// 连字形轮廓一起还原（场景快照/还原需要它，否则每帧起点不一致）
    void copy_state_from(const Mobject& other) override;

    /// 每个字形是一组轮廓（组内 even-odd，字形之间互不影响）
    std::vector<ContourGroup> fill_groups() const override;
    /// 字形轮廓逐点变形（ApplyFunction / apply_matrix 对文字生效）
    Mobject& map_points(const std::function<Vec2(const Vec2&)>& fn) override;

private:
    void rebuild();

    std::string content_;
    float font_size_{1.0f};
    std::shared_ptr<FontSet> fonts_;
    float width_{0.0f};
    float height_{0.0f};
    TextAlign align_{TextAlign::Center};
    FontFamily family_{FontFamily::Serif};
    std::vector<ContourGroup> groups_;
    /// 每个字形在 groups_ 里的下标（用于"逐字写出"）
    std::vector<std::size_t> glyph_slots_;
};

/// LaTeX 风格数学排版（轻量子集）
///
/// 支持：
///   ^ {..}   上标        _ {..}   下标
///   \frac{a}{b}          分数          \binom{n}{k}   二项式系数
///   \sqrt{x}             根号
///   \alpha \beta \gamma \pi \sum \int 等命令（希腊字母 + 常用符号）
///   { }                   分组
///   \mathbb{R} \mathbf{x} 字体切换（\mathbf 用主字体加粗替代）
///   \text{..}             普通文字（保留空格、不斜）
///   \left( .. \right)     自适应高度的定界符（( ) [ ] \{ \} | \| ⟨ ⟩ ⌊ ⌋ ⌈ ⌉）
///   \begin{pmatrix} a & b \\ c & d \end{pmatrix} 等矩阵环境
///                         （matrix / pmatrix / bmatrix / Bmatrix / vmatrix /
///                           Vmatrix / cases / aligned / align / split / gathered）
///   \vec{v} \hat{x} \bar{x} \overline{AB} \tilde{x} \dot{x}  重音
///   \sum_{i=1}^{n} \lim_{x \to 0}  上下标排在正上 / 正下（大算符与 lim 类函数名）
///   \, \: \; \! \quad \qquad 间距命令
///
/// 排版结果同样是矢量轮廓，可以参与形变动画。
class MATHANIM_API MathText : public Mobject {
public:
    explicit MathText(std::string latex = "", float font_size = 1.0f);
    MathText(std::string latex, float font_size, std::shared_ptr<FontSet> fonts);

    const std::string& latex() const { return latex_; }
    float font_size() const { return font_size_; }
    float width() const { return width_; }
    float height() const { return height_; }

    MathText& set_latex(std::string latex);
    MathText& set_font_size(float size);
    MathText& set_fonts(std::shared_ptr<FontSet> fonts);
    /// 对齐（默认 Center：原点在基线上的水平中心）
    MathText& set_alignment(TextAlign align) override;

    /// 每个轮廓组的符号键（与 fill_groups() 一一对应）：
    /// 同一个符号在不同公式里键相同，TransformMatchingTex 靠它配对
    const std::vector<std::string>& group_keys() const { return group_keys_; }

    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
    /// 按符号键匹配的形变：键相同的组互相形变（只移动/伸缩），
    /// 只在起点有的组收缩消失、只在终点有的组从中心长出来。
    /// TransformMatchingTex 用它替代普通 blend。
    void blend_matched(const MathText& a, const MathText& b, float alpha);
    std::unique_ptr<Mobject> clone() const override;
    /// 连字形轮廓一起还原（场景快照/还原需要它，否则每帧起点不一致）
    void copy_state_from(const Mobject& other) override;

    std::vector<ContourGroup> fill_groups() const override;
    Mobject& map_points(const std::function<Vec2(const Vec2&)>& fn) override;

private:
    void rebuild();

    std::string latex_;
    float font_size_{1.0f};
    std::shared_ptr<FontSet> fonts_;
    float width_{0.0f};
    float height_{0.0f};
    TextAlign align_{TextAlign::Center};
    std::vector<ContourGroup> groups_;
    /// 与 groups_ 平行的符号键（由排版时的 Box::keys 传下来）
    std::vector<std::string> group_keys_;
};

/// 按符号键作形变（TransformMatchingTex 的核心）：
/// 用带位置偏好的最长公共子序列把两边键序列对齐，键相同的组互相形变、
/// 配不上的收缩消失 / 从中心长出。键数量与组数量对不上时退化成按尺寸相似度配对。
/// out_keys 非空时写出形变结果里每个组的键（收缩掉的组标记为不会再匹配的死键），
/// 这样连续多次 TransformMatchingTex 也能正确衔接。
MATHANIM_API std::vector<ContourGroup> morph_groups_matched(
    const std::vector<ContourGroup>& from, const std::vector<std::string>& from_keys,
    const std::vector<ContourGroup>& to, const std::vector<std::string>& to_keys, float alpha,
    std::vector<std::string>* out_keys = nullptr);

// ---------------------------------------------------------------------------
// 文字 shaping（RTL 重排 / 阿拉伯文连接形）
//
// Text::rebuild 内部会调用这些工具；也公开出来方便测试与自定义排版。
// ---------------------------------------------------------------------------

/// 是否属于 RTL 文字（希伯来 / 阿拉伯 / 叙利亚 / 塔纳 / 阿拉伯呈现形）
MATHANIM_API bool is_rtl_codepoint(char32_t cp);

/// 基础双向算法：把逻辑顺序码位转成视觉顺序（RTL 段内部反转；整段以首个强方向
/// 字符为准，RTL 段落按 run 逆序；数字 / 拉丁字母保持内部 LTR）。
MATHANIM_API std::vector<char32_t> bidi_reorder_codepoints(
    const std::vector<char32_t>& logical);

/// 阿拉伯字母是否参与连写，以及取哪种呈现形（U+FE70..U+FEFF）。
/// connect_prev 表示与前一个字母相连（右侧），connect_next 表示与后一个字母相连（左侧）。
/// 非阿拉伯连写字母返回 0；字母没有对应形时也返回 0（调用方回退到原码位）。
MATHANIM_API char32_t arabic_presentation_form(char32_t cp, bool connect_prev,
                                                bool connect_next);

/// 便捷工厂
MATHANIM_API MobjectHandle make_text(std::string content, float font_size = 1.0f,
                                     std::shared_ptr<FontSet> fonts = nullptr);
MATHANIM_API MobjectHandle make_math_text(std::string latex, float font_size = 1.0f,
                                           std::shared_ptr<FontSet> fonts = nullptr);

/// 按文字样式创建（字号 / 颜色 / 不透明度 / 对齐 / 字体族 一次套好）。
/// MathText 用数学字体（family 只对普通 Text 生效，MathText 忽略）。
MATHANIM_API MobjectHandle make_text(std::string content, const TextStyle& style,
                                     std::shared_ptr<FontSet> fonts = nullptr);
MATHANIM_API MobjectHandle make_math_text(std::string latex, const TextStyle& style,
                                           std::shared_ptr<FontSet> fonts = nullptr);

}  // namespace mathanim
