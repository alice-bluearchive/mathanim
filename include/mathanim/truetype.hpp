#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "mathanim/export.hpp"
#include "mathanim/math/vec.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 极简 TrueType 字体解析器
//
// 方案 §5.6 的建议是"先用 FreeType 做普通文字"，但引入 FreeType 会给这个
// 零依赖的库拖上一个 C 库 + 平台差异。这里改成自己解析 TrueType 表格，
// 只取渲染真正需要的部分：
//
//   head    —— unitsPerEm、indexToLocFormat
//   maxp    —— numGlyphs
//   hhea    —— ascender、descender、numberOfHMetrics
//   hmtx    —— 每个字形的 advance width
//   loca    —— 字形偏移表
//   glyf    —— 字形轮廓（二次贝塞尔）
//   cmap    —— Unicode → 字形编号
//
// 只支持 TrueType（glyf）轮廓，不支持 CFF/OTF。
//
// 坐标约定：输出统一归一化到 em = 1，y 轴向上，基线在 y = 0。
// ---------------------------------------------------------------------------

/// 一个字形的轮廓：若干闭合子轮廓（外轮廓 + 孔洞），已离散成折线
struct GlyphOutline {
    /// 每个子轮廓是一串折线点（首尾相接闭合）
    std::vector<std::vector<Vec2>> contours;
    /// 前进宽度（em 单位）
    float advance{0.0f};
};

class MATHANIM_API Font {
public:
    ~Font();

    /// 解析字体文件；失败返回 nullptr
    static std::shared_ptr<Font> load(const std::string& path);

    /// 同一路径只解析一次，命中缓存直接复用
    static std::shared_ptr<Font> load_cached(const std::string& path);

    /// 查找"可用的默认字体"，依次尝试：
    ///   1) 环境变量 MATHANIM_FONT 指定的文件
    ///   2) 已注册的搜索目录（见 add_search_path）
    ///   3) 环境变量 MATHANIM_FONT_DIR 目录下的 KaTeX_Main-Regular.ttf
    ///   4) 可执行文件所在目录的 fonts/KaTeX_Main-Regular.ttf
    ///   5) 系统字体目录（Windows: C:/Windows/Fonts）
    static std::shared_ptr<Font> default_font();

    /// 注册额外的字体搜索目录（优先级仅次于环境变量）
    ///
    /// 下游通过 find_package 引入本库时，CMake 会把字体目录写进
    /// MATHANIM_FONT_PATH 宏；mathanim.hpp 里的注册器在程序启动时调用本函数，
    /// 于是字体路径不依赖"配置期安装前缀"，安装时换 --prefix 也不会失效。
    static void add_search_path(const std::string& dir);

    /// 已注册的搜索目录（按注册顺序）
    static std::vector<std::string> search_paths();

    /// 在系统里找一个能显示中文的字体（宋体/黑体/雅黑等）
    ///
    /// 随库安装的 KaTeX 字体只有拉丁字母和希腊字母，做中文标签时需要额外
    /// 找一个中文字体来兜底（见 FontSet::set_fallback）。查找顺序：
    ///   1) 环境变量 MATHANIM_CJK_FONT 指定的文件
    ///   2) Windows 系统字体目录里的常见中文字体
    ///   3) Linux / macOS 下的常见路径
    /// 找不到返回 nullptr（不会因此报错，只是中文显示不出来）。
    static std::shared_ptr<Font> find_cjk_font();

    bool valid() const { return valid_; }
    const std::string& path() const { return path_; }
    const std::string& family() const { return family_; }

    float units_per_em() const { return units_per_em_; }
    float ascender() const { return ascender_; }
    float descender() const { return descender_; }
    /// 行高（ascender - descender，em 单位）
    float line_height() const { return ascender_ - descender_; }

    /// 取字形轮廓；字符不存在时返回 nullptr
    const GlyphOutline* glyph(char32_t codepoint) const;

    /// 按字形编号取轮廓（GSUB 连字结果没有 cmap 映射时用）；编号非法返回 nullptr
    const GlyphOutline* glyph_by_id(std::uint16_t gid) const;

    /// 字体里是否有这个字符（可用于判断要不要切回退字体）
    bool has_glyph(char32_t codepoint) const;

    /// Unicode → 字形编号（0 = 无映射）
    std::uint16_t glyph_id(char32_t codepoint) const;

    /// 字体是否带 GSUB 表（OpenType 连字 / 替换规则）
    bool has_gsub() const { return gsub_off_ != 0; }

    /// GSUB 连字查找（特征 'liga' / 'rlig'）：seq 为字形编号序列（先取最长匹配），
    /// 返回连字字形编号；无匹配返回 0。表在首次调用时惰性解析。
    std::uint16_t ligature_gid(const std::vector<std::uint16_t>& seq) const;

    /// GPOS 'kern' 字距（em 单位，负值 = 两字靠拢；无 GPOS kern 时查旧式 kern 表，
    /// 都没有返回 0）。表在首次调用时惰性解析。
    float kerning_em(std::uint16_t left, std::uint16_t right) const;

    /// 量一段 UTF-8 文本的宽度（em 单位）
    static float measure(const std::string& utf8, const Font& font);

private:
    Font() = default;

    bool parse(const std::string& path);
    bool parse_tables(const std::vector<std::uint8_t>& data);
    bool parse_cmap(const std::vector<std::uint8_t>& data, std::size_t cmap_off);
    bool parse_glyf(const std::vector<std::uint8_t>& data);
    bool parse_names(const std::vector<std::uint8_t>& data);

    /// 字形编号 → 字形数据在 glyf 表中的相对偏移
    std::size_t glyph_offset(std::uint16_t index) const;
    /// 字形编号 → 字形在 glyf 表中的字节数（0 = 空字形）
    std::size_t glyph_size(std::uint16_t index) const;
    /// 解析一个字形的轮廓（递归处理复合字形）
    bool build_glyph(std::uint16_t index, GlyphOutline& out, int depth) const;

    /// Unicode → 字形编号
    std::uint16_t lookup_glyph(char32_t codepoint) const;
    /// 字形编号 → advance width（em 单位）
    float advance_of(std::uint16_t index) const;

    // ---- GSUB / GPOS / kern（惰性解析，见 truetype.cpp）----
    /// Coverage 表 → 字形所在下标（-1 = 不在）
    int coverage_index(std::size_t off, std::uint16_t gid) const;
    /// ClassDef 表 → 字形的类（0 = 默认）
    std::uint16_t class_of(std::size_t off, std::uint16_t gid) const;
    /// 解析 GSUB 'liga'/'rlig' 查找表到 lig_table_
    void build_lig_table() const;
    /// 解析 GPOS 'kern' 对间距（Format 1 / 2 子表）与旧式 kern 表
    void build_kern_table() const;

    /// GSUB 连字：first 字形 → {剩余成分序列, 连字字形}（按剩余成分数降序存放）
    struct LigEntry {
        std::vector<std::uint16_t> rest;
        std::uint16_t lig{0};
    };
    std::size_t gsub_off_{0};
    std::size_t gpos_off_{0};
    std::size_t kern_off_{0};  // 旧式 kern 表（部分字体没有 GPOS）
    mutable bool lig_built_{false};
    mutable bool kern_built_{false};
    mutable std::map<std::uint16_t, std::vector<LigEntry>> lig_table_;
    /// GPOS PairPositioning Format 2（类基）子表
    struct KernFmt2 {
        std::size_t sub_off{0};
        std::size_t cov_off{0};
        std::size_t cd1_off{0};
        std::size_t cd2_off{0};
        std::uint16_t class2_count{0};
        std::size_t vf1_len{0};   ///< valueFormat1 的字节数
        std::size_t stride{0};    ///< vf1_len + vf2_len
    };
    mutable std::vector<KernFmt2> kern_fmt2_;
    /// GPOS PairPositioning Format 1 子表（sub_off 指向子表头）
    mutable std::vector<std::size_t> kern_fmt1_;
    /// 旧式 kern 表：key = (left << 16) | right → 字体单位的水平字距
    mutable std::map<std::uint32_t, std::int16_t> kern_pairs_;

    std::string path_;
    std::string family_;
    bool valid_{false};

    float units_per_em_{1000.0f};
    float ascender_{0.8f};
    float descender_{-0.2f};
    int index_to_loc_format_{0};
    std::uint16_t num_glyphs_{0};
    std::uint16_t number_of_h_metrics_{0};

    std::size_t head_off_{0}, maxp_off_{0}, hhea_off_{0}, hmtx_off_{0};
    std::size_t loca_off_{0}, loca_len_{0}, glyf_off_{0}, glyf_len_{0};
    std::size_t hmtx_len_{0};
    /// 表目录在文件中的起始位置（TTC 里不是 12）
    std::size_t dir_base_{12};

    /// cmap 子表（format 4 / format 12）
    std::uint16_t cmap_format_{0};
    std::size_t cmap_subtable_off_{0};
    // format 4
    std::uint16_t seg_count_{0};
    std::size_t seg_end_code_off_{0};
    std::size_t seg_start_code_off_{0};
    std::size_t seg_id_delta_off_{0};
    std::size_t seg_id_range_off_{0};
    std::size_t glyph_id_array_off_{0};
    // format 12
    std::uint32_t group_count_{0};
    std::size_t group_off_{0};

    std::vector<std::uint8_t> data_;

    /// 字形缓存：index → outline
    mutable std::map<std::uint16_t, GlyphOutline> glyph_cache_;
    mutable std::map<char32_t, std::uint16_t> char_cache_;
};

/// UTF-8 字符串 → Unicode 码位序列（非法字节按 U+FFFD 处理）
MATHANIM_API std::vector<char32_t> utf8_decode(const std::string& s);

/// Unicode 码位 → UTF-8 字符串
MATHANIM_API std::string utf8_encode(char32_t cp);

}  // namespace mathanim
