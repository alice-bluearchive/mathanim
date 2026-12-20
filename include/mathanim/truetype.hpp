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

    /// 字体里是否有这个字符（可用于判断要不要切回退字体）
    bool has_glyph(char32_t codepoint) const;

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
