#include "mathanim/truetype.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "paths.hpp"

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

namespace mathanim {

namespace {

using internal::exe_dir;
using internal::file_exists;
using internal::to_path;

// ---------------------------------------------------------------------------
// 大端读取工具
// ---------------------------------------------------------------------------

std::uint16_t rd_u16(const std::vector<std::uint8_t>& d, std::size_t off) {
    if (off + 2 > d.size()) return 0;
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(d[off]) << 8) | d[off + 1]);
}

std::int16_t rd_i16(const std::vector<std::uint8_t>& d, std::size_t off) {
    return static_cast<std::int16_t>(rd_u16(d, off));
}

std::uint32_t rd_u32(const std::vector<std::uint8_t>& d, std::size_t off) {
    if (off + 4 > d.size()) return 0;
    return (static_cast<std::uint32_t>(d[off]) << 24) |
           (static_cast<std::uint32_t>(d[off + 1]) << 16) |
           (static_cast<std::uint32_t>(d[off + 2]) << 8) |
           static_cast<std::uint32_t>(d[off + 3]);
}

/// F2Dot14 定点数 → float
float rd_f2dot14(const std::vector<std::uint8_t>& d, std::size_t off) {
    return static_cast<float>(rd_i16(d, off)) / 16384.0f;
}

/// 二次贝塞尔上的点
Vec2 quad_point(const Vec2& p0, const Vec2& c, const Vec2& p1, float t) {
    const float mt = 1.0f - t;
    return Vec2{mt * mt * p0.x + 2.0f * mt * t * c.x + t * t * p1.x,
                mt * mt * p0.y + 2.0f * mt * t * c.y + t * t * p1.y};
}


/// 二次 Bézier 自适应细分：按"控制点到弦的偏差"选段数（容差 0.0006 em）。
/// 平缓的曲线只给 1~3 段（点更少 → 光栅化更快），弯得厉害的最多 24 段
/// （相机推近 2~3 倍也看不到折线）。
inline void append_quadratic(std::vector<Vec2>& poly, const Vec2& p0, const Vec2& c,
                             const Vec2& p1) {
    const Vec2 d2 = p0 - c * 2.0f + p1;
    const float dev = d2.length();  // 弦高偏差 = dev/4，均匀 n 段后 ≈ dev/(4 n²)
    constexpr float kTol = 6e-4f;
    int n = static_cast<int>(std::ceil(std::sqrt(dev / (4.0f * kTol))));
    n = std::max(1, std::min(n, 24));
    for (int s = 1; s <= n; ++s) {
        poly.push_back(quad_point(p0, c, p1, static_cast<float>(s) / static_cast<float>(n)));
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// UTF-8
// ---------------------------------------------------------------------------

std::vector<char32_t> utf8_decode(const std::string& s) {
    std::vector<char32_t> out;
    out.reserve(s.size());
    std::size_t i = 0;
    while (i < s.size()) {
        const auto c0 = static_cast<unsigned char>(s[i]);
        char32_t cp = 0xFFFD;
        std::size_t extra = 0;
        if (c0 < 0x80) {
            cp = c0;
            extra = 0;
        } else if ((c0 & 0xE0) == 0xC0) {
            cp = c0 & 0x1Fu;
            extra = 1;
        } else if ((c0 & 0xF0) == 0xE0) {
            cp = c0 & 0x0Fu;
            extra = 2;
        } else if ((c0 & 0xF8) == 0xF0) {
            cp = c0 & 0x07u;
            extra = 3;
        } else {
            out.push_back(0xFFFD);
            ++i;
            continue;
        }
        if (i + extra >= s.size()) {
            out.push_back(0xFFFD);
            break;
        }
        bool ok = true;
        for (std::size_t k = 1; k <= extra; ++k) {
            const auto cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) {
                ok = false;
                break;
            }
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if (!ok) {
            out.push_back(0xFFFD);
            ++i;
            continue;
        }
        out.push_back(cp);
        i += extra + 1;
    }
    return out;
}

std::string utf8_encode(char32_t cp) {
    std::string out;
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    return out;
}

// ---------------------------------------------------------------------------
// Font
// ---------------------------------------------------------------------------

Font::~Font() = default;

std::shared_ptr<Font> Font::load(const std::string& path) {
    auto font = std::shared_ptr<Font>(new Font());
    if (!font->parse(path)) return nullptr;
    return font;
}

std::shared_ptr<Font> Font::load_cached(const std::string& path) {
    static std::mutex mtx;
    static std::unordered_map<std::string, std::weak_ptr<Font>> cache;

    std::lock_guard<std::mutex> lock(mtx);
    auto it = cache.find(path);
    if (it != cache.end()) {
        if (auto sp = it->second.lock()) return sp;
    }
    auto font = load(path);
    if (font) cache[path] = font;
    return font;
}

bool Font::parse(const std::string& path) {
    std::ifstream in(to_path(path), std::ios::binary);
    if (!in) return false;

    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size <= 0) return false;
    in.seekg(0, std::ios::beg);

    data_.resize(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(data_.data()), size);
    if (!in) return false;

    path_ = path;
    return parse_tables(data_);
}

bool Font::parse_tables(const std::vector<std::uint8_t>& data) {
    if (data.size() < 12) return false;

    const std::uint32_t tag = rd_u32(data, 0);
    const bool is_ttf = (tag == 0x00010000u) || (tag == 0x74727565u);  // 1.0 / 'true'
    const bool is_otf = (tag == 0x4F54544Fu);                          // 'OTTO'
    const bool is_ttc = (tag == 0x74746366u);                          // 'ttcf'

    // sfnt 头的位置：普通 TTF 是 0，TTC 里是各字体在文件中的偏移。
    // 表目录项在 sfnt 头之后 12 字节处。
    std::size_t header_base = 0;
    if (is_ttc) {
        // 字体集合（TrueType Collection）：ttcf 头 + 各字体的表目录偏移
        if (data.size() < 16) return false;
        const std::uint32_t num_fonts = rd_u32(data, 8);
        if (num_fonts == 0 || data.size() < 12 + num_fonts * 4ull) return false;
        // 取第一个字体（通常是"宋体"而非"新宋体"，更适合做正文）
        header_base = rd_u32(data, 12);
        if (header_base + 12 > data.size()) return false;
        if (rd_u32(data, header_base) != 0x00010000u && rd_u32(data, header_base) != 0x74727565u) {
            return false;
        }
    } else if (!is_ttf) {
        // CFF 轮廓不在本解析器支持范围内
        (void)is_otf;
        return false;
    }
    dir_base_ = header_base;

    const std::uint16_t num_tables = rd_u16(data, header_base + 4);
    std::size_t dir = header_base + 12;
    std::size_t head = 0, maxp = 0, hhea = 0, hmtx = 0, loca = 0, glyf = 0;
    std::size_t cmap = 0, name = 0, gsub = 0, gpos = 0, kern = 0;
    std::size_t loca_len = 0, glyf_len = 0, hmtx_len = 0;

    for (std::uint16_t i = 0; i < num_tables; ++i) {
        if (dir + 16 > data.size()) break;
        char tag4[5] = {0};
        std::memcpy(tag4, data.data() + dir, 4);
        const std::uint32_t off = rd_u32(data, dir + 8);
        const std::uint32_t len = rd_u32(data, dir + 12);
        const std::string t(tag4);

        if (t == "head") head = off;
        else if (t == "maxp") maxp = off;
        else if (t == "hhea") hhea = off;
        else if (t == "hmtx") { hmtx = off; hmtx_len = len; }
        else if (t == "loca") { loca = off; loca_len = len; }
        else if (t == "glyf") { glyf = off; glyf_len = len; }
        else if (t == "cmap") cmap = off;
        else if (t == "name") name = off;
        else if (t == "GSUB") gsub = off;
        else if (t == "GPOS") gpos = off;
        else if (t == "kern") kern = off;

        dir += 16;
    }
    (void)name;

    if (head == 0 || maxp == 0 || loca == 0 || glyf == 0) return false;

    head_off_ = head;
    maxp_off_ = maxp;
    hhea_off_ = hhea;
    hmtx_off_ = hmtx;
    hmtx_len_ = hmtx_len;
    loca_off_ = loca;
    loca_len_ = loca_len;
    glyf_off_ = glyf;
    glyf_len_ = glyf_len;
    gsub_off_ = gsub;
    gpos_off_ = gpos;
    kern_off_ = kern;

    units_per_em_ = static_cast<float>(rd_u16(data, head + 18));
    if (units_per_em_ <= 0.0f) units_per_em_ = 1000.0f;
    index_to_loc_format_ = rd_i16(data, head + 50);

    num_glyphs_ = rd_u16(data, maxp + 4);

    if (hhea != 0) {
        ascender_ = static_cast<float>(rd_i16(data, hhea + 4)) / units_per_em_;
        descender_ = static_cast<float>(rd_i16(data, hhea + 6)) / units_per_em_;
        number_of_h_metrics_ = rd_u16(data, hhea + 34);
    }
    if (number_of_h_metrics_ == 0) number_of_h_metrics_ = num_glyphs_;

    if (cmap != 0 && !parse_cmap(data, cmap)) return false;
    if (name != 0) parse_names(data);

    valid_ = true;
    return true;
}

bool Font::parse_cmap(const std::vector<std::uint8_t>& data, std::size_t cmap_off) {
    if (cmap_off + 4 > data.size()) return false;
    const std::uint16_t num_sub = rd_u16(data, cmap_off + 2);

    // 优先级：Windows UCS-4 > Windows BMP > Unicode > Mac
    int best_rank = -1;
    std::size_t best_off = 0;
    for (std::uint16_t i = 0; i < num_sub; ++i) {
        const std::size_t rec = cmap_off + 4 + static_cast<std::size_t>(i) * 8;
        if (rec + 8 > data.size()) break;
        const std::uint16_t plat = rd_u16(data, rec);
        const std::uint16_t enc = rd_u16(data, rec + 2);
        const std::uint32_t sub_off = rd_u32(data, rec + 4);

        int rank = -1;
        if (plat == 3 && enc == 10) rank = 4;
        else if (plat == 3 && enc == 1) rank = 3;
        else if (plat == 0) rank = 2;
        else if (plat == 1 && enc == 0) rank = 1;

        if (rank > best_rank) {
            best_rank = rank;
            best_off = cmap_off + sub_off;
        }
    }
    if (best_rank < 0 || best_off + 4 > data.size()) return false;

    const std::uint16_t fmt = rd_u16(data, best_off);
    cmap_subtable_off_ = best_off;

    if (fmt == 4) {
        cmap_format_ = 4;
        seg_count_ = static_cast<std::uint16_t>(rd_u16(data, best_off + 6) / 2);
        seg_end_code_off_ = best_off + 14;
        seg_start_code_off_ = seg_end_code_off_ + static_cast<std::size_t>(seg_count_) * 2 + 2;
        seg_id_delta_off_ = seg_start_code_off_ + static_cast<std::size_t>(seg_count_) * 2;
        seg_id_range_off_ = seg_id_delta_off_ + static_cast<std::size_t>(seg_count_) * 2;
        glyph_id_array_off_ = seg_id_range_off_ + static_cast<std::size_t>(seg_count_) * 2;
        return true;
    }
    if (fmt == 12) {
        cmap_format_ = 12;
        group_count_ = rd_u32(data, best_off + 12);
        group_off_ = best_off + 16;
        return true;
    }
    return false;
}

bool Font::parse_names(const std::vector<std::uint8_t>& data) {
    // name 表偏移在 parse_tables 里没有单独保存，这里通过遍历目录重新找一次
    const std::uint16_t num_tables = rd_u16(data, dir_base_ + 4);
    std::size_t dir = dir_base_ + 12;
    std::size_t name_off = 0;
    for (std::uint16_t i = 0; i < num_tables; ++i) {
        if (dir + 16 > data.size()) break;
        if (std::memcmp(data.data() + dir, "name", 4) == 0) {
            name_off = rd_u32(data, dir + 8);
            break;
        }
        dir += 16;
    }
    if (name_off == 0 || name_off + 6 > data.size()) return false;

    const std::uint16_t count = rd_u16(data, name_off + 2);
    const std::uint16_t str_off = rd_u16(data, name_off + 4);

    for (std::uint16_t i = 0; i < count; ++i) {
        const std::size_t rec = name_off + 6 + static_cast<std::size_t>(i) * 12;
        if (rec + 12 > data.size()) break;
        const std::uint16_t plat = rd_u16(data, rec);
        const std::uint16_t enc = rd_u16(data, rec + 2);
        const std::uint16_t name_id = rd_u16(data, rec + 6);
        const std::uint16_t len = rd_u16(data, rec + 8);
        const std::uint16_t off = rd_u16(data, rec + 10);
        if (name_id != 1) continue;  // 只取 family name

        const std::size_t str = name_off + str_off + off;
        if (str + len > data.size()) continue;

        std::string value;
        if (plat == 3 && (enc == 1 || enc == 0 || enc == 10)) {
            // UTF-16BE
            for (std::size_t k = 0; k + 1 < len; k += 2) {
                const char32_t cp = static_cast<char32_t>(rd_u16(data, str + k));
                value += utf8_encode(cp);
            }
        } else {
            value.assign(reinterpret_cast<const char*>(data.data() + str), len);
        }
        if (!value.empty()) {
            family_ = value;
            return true;
        }
    }
    return false;
}

std::uint16_t Font::lookup_glyph(char32_t codepoint) const {
    auto it = char_cache_.find(codepoint);
    if (it != char_cache_.end()) return it->second;
    if (codepoint > 0xFFFF) return 0;

    std::uint16_t glyph = 0;
    if (cmap_format_ == 4) {
        const std::uint16_t cp = static_cast<std::uint16_t>(codepoint);
        // 二分查找 seg
        std::size_t lo = 0, hi = seg_count_;
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            if (rd_u16(data_, seg_end_code_off_ + mid * 2) < cp) lo = mid + 1;
            else hi = mid;
        }
        if (lo < seg_count_) {
            const std::uint16_t end = rd_u16(data_, seg_end_code_off_ + lo * 2);
            const std::uint16_t start = rd_u16(data_, seg_start_code_off_ + lo * 2);
            if (cp >= start && cp <= end) {
                const std::int16_t delta = rd_i16(data_, seg_id_delta_off_ + lo * 2);
                const std::uint16_t range = rd_u16(data_, seg_id_range_off_ + lo * 2);
                if (range == 0) {
                    glyph = static_cast<std::uint16_t>((cp + delta) & 0xFFFF);
                } else {
                    const std::size_t addr = seg_id_range_off_ + lo * 2 + range +
                                             static_cast<std::size_t>(cp - start) * 2;
                    const std::uint16_t g = rd_u16(data_, addr);
                    if (g != 0) glyph = static_cast<std::uint16_t>((g + delta) & 0xFFFF);
                }
            }
        }
    } else if (cmap_format_ == 12) {
        std::size_t lo = 0, hi = group_count_;
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            const std::size_t rec = group_off_ + mid * 12;
            const std::uint32_t end = rd_u32(data_, rec + 4);
            if (codepoint > end) lo = mid + 1;
            else hi = mid;
        }
        if (lo < group_count_) {
            const std::size_t rec = group_off_ + lo * 12;
            const std::uint32_t start = rd_u32(data_, rec);
            const std::uint32_t end = rd_u32(data_, rec + 4);
            const std::uint32_t start_glyph = rd_u32(data_, rec + 8);
            if (codepoint >= start && codepoint <= end) {
                glyph = static_cast<std::uint16_t>(start_glyph + (codepoint - start));
            }
        }
    }

    char_cache_[codepoint] = glyph;
    return glyph;
}

std::size_t Font::glyph_offset(std::uint16_t index) const {
    // loca 表有 numGlyphs+1 项，所以 index == numGlyphs 是合法的
    //（用于算最后一个字形的长度）
    if (static_cast<std::size_t>(index) > static_cast<std::size_t>(num_glyphs_)) return 0;
    if (index_to_loc_format_ == 0) {
        const std::size_t off = loca_off_ + static_cast<std::size_t>(index) * 2;
        if (off + 4 > data_.size()) return 0;
        return static_cast<std::size_t>(rd_u16(data_, off)) * 2;
    }
    const std::size_t off = loca_off_ + static_cast<std::size_t>(index) * 4;
    if (off + 4 > data_.size()) return 0;
    return rd_u32(data_, off);
}

std::size_t Font::glyph_size(std::uint16_t index) const {
    if (static_cast<std::size_t>(index) >= static_cast<std::size_t>(num_glyphs_)) return 0;
    const std::size_t a = glyph_offset(index);
    const std::size_t b = glyph_offset(static_cast<std::uint16_t>(index + 1));
    if (b <= a) return 0;
    return b - a;
}

float Font::advance_of(std::uint16_t index) const {
    if (hmtx_off_ == 0 || number_of_h_metrics_ == 0) return 0.0f;
    const std::uint16_t i = index < number_of_h_metrics_ ? index
                                                         : static_cast<std::uint16_t>(number_of_h_metrics_ - 1);
    const std::size_t off = hmtx_off_ + static_cast<std::size_t>(i) * 4;
    return static_cast<float>(rd_u16(data_, off)) / units_per_em_;
}

// ---------------------------------------------------------------------------
// 字形编号访问 + GSUB 连字 + GPOS/kern 字距
// ---------------------------------------------------------------------------

const GlyphOutline* Font::glyph_by_id(std::uint16_t gid) const {
    if (gid == 0 || gid >= num_glyphs_) return nullptr;
    auto it = glyph_cache_.find(gid);
    if (it != glyph_cache_.end()) return &it->second;
    GlyphOutline outline;
    outline.advance = advance_of(gid);
    if (!build_glyph(gid, outline, 0)) return nullptr;
    auto res = glyph_cache_.emplace(gid, std::move(outline));
    return &res.first->second;
}

std::uint16_t Font::glyph_id(char32_t codepoint) const { return lookup_glyph(codepoint); }

/// Coverage 表：字形 → 下标（-1 = 不在）
int Font::coverage_index(std::size_t off, std::uint16_t gid) const {
    if (off == 0 || off + 4 > data_.size()) return -1;
    const std::uint16_t fmt = rd_u16(data_, off);
    const std::uint16_t n = rd_u16(data_, off + 2);
    if (fmt == 1) {
        // glyphCount + glyphArray（升序）
        std::size_t lo = 0, hi = n;
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            const std::uint16_t g = rd_u16(data_, off + 4 + mid * 2);
            if (g < gid) lo = mid + 1;
            else hi = mid;
        }
        if (lo < n && rd_u16(data_, off + 4 + lo * 2) == gid)
            return static_cast<int>(lo);
        return -1;
    }
    if (fmt == 2) {
        // RangeRecords：start, end, startCoverageIndex（升序、不重叠）
        std::size_t lo = 0, hi = n;
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            const std::size_t rec = off + 4 + mid * 6;
            if (rd_u16(data_, rec + 2) < gid) lo = mid + 1;  // end < gid
            else hi = mid;
        }
        if (lo < n) {
            const std::size_t rec = off + 4 + lo * 6;
            const std::uint16_t start = rd_u16(data_, rec);
            const std::uint16_t end = rd_u16(data_, rec + 2);
            if (gid >= start && gid <= end)
                return static_cast<int>(rd_u16(data_, rec + 4)) + static_cast<int>(gid - start);
        }
        return -1;
    }
    return -1;
}

/// ClassDef 表：字形 → 类（0 = 默认）
std::uint16_t Font::class_of(std::size_t off, std::uint16_t gid) const {
    if (off == 0 || off + 4 > data_.size()) return 0;
    const std::uint16_t fmt = rd_u16(data_, off);
    if (fmt == 1) {
        const std::uint16_t start = rd_u16(data_, off + 2);
        const std::uint16_t n = rd_u16(data_, off + 4);
        if (gid >= start && gid < static_cast<std::uint32_t>(start) + n)
            return rd_u16(data_, off + 6 + static_cast<std::size_t>(gid - start) * 2);
        return 0;
    }
    if (fmt == 2) {
        const std::uint16_t n = rd_u16(data_, off + 2);
        std::size_t lo = 0, hi = n;
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            const std::size_t rec = off + 4 + mid * 6;
            if (rd_u16(data_, rec + 2) < gid) lo = mid + 1;
            else hi = mid;
        }
        if (lo < n) {
            const std::size_t rec = off + 4 + lo * 6;
            if (gid >= rd_u16(data_, rec) && gid <= rd_u16(data_, rec + 2))
                return rd_u16(data_, rec + 4);
        }
        return 0;
    }
    return 0;
}

/// ValueRecord 里某个 bit 对应字段的字节偏移（每字段 2 字节，按 bit 序排布）
static std::size_t value_field_offset(std::uint16_t format, int bit) {
    const std::uint16_t mask = static_cast<std::uint16_t>((1u << bit) - 1u);
    int count = 0;
    for (int b = 0; b < bit && b < 16; ++b) {
        if (format & (1u << b)) ++count;
    }
    (void)mask;
    return static_cast<std::size_t>(count) * 2;
}

static std::size_t value_record_size(std::uint16_t format) {
    std::size_t n = 0;
    for (int b = 0; b < 16; ++b) {
        if (format & (1u << b)) ++n;
    }
    return n * 2;
}

/// GPOS PairPos Format 1：从 PairSet 里二分查 second 字形
static std::int16_t pairpos_fmt1_value(const std::vector<std::uint8_t>& d, std::size_t sub,
                                       std::uint16_t cov_idx, std::uint16_t right) {
    const std::uint16_t vf1 = rd_u16(d, sub + 4);
    const std::uint16_t vf2 = rd_u16(d, sub + 6);
    const std::uint16_t pair_set_count = rd_u16(d, sub + 8);
    if (cov_idx >= pair_set_count) return 0;
    const std::size_t pair_set =
        sub + rd_u16(d, sub + 10 + static_cast<std::size_t>(cov_idx) * 2);
    const std::uint16_t n = rd_u16(d, pair_set);
    const std::size_t rec_len = 2 + value_record_size(vf1) + value_record_size(vf2);
    std::size_t lo = 0, hi = n;
    while (lo < hi) {
        const std::size_t mid = (lo + hi) / 2;
        const std::uint16_t g = rd_u16(d, pair_set + 2 + mid * rec_len);
        if (g < right) lo = mid + 1;
        else hi = mid;
    }
    if (lo >= n || rd_u16(d, pair_set + 2 + lo * rec_len) != right) return 0;
    // xAdvance 是 valueFormat1 的 bit 2；bit 2 没设就没有水平字距
    if (!(vf1 & 0x0004)) return 0;
    return rd_i16(d, pair_set + 2 + lo * rec_len + 2 + value_field_offset(vf1, 2));
}

void Font::build_lig_table() const {
    lig_built_ = true;
    if (gsub_off_ == 0 || gsub_off_ + 10 > data_.size()) return;
    const std::size_t script_list = gsub_off_ + rd_u16(data_, gsub_off_ + 4);
    const std::size_t feature_list = gsub_off_ + rd_u16(data_, gsub_off_ + 6);
    const std::size_t lookup_list = gsub_off_ + rd_u16(data_, gsub_off_ + 8);

    // 收集 'liga' / 'rlig' 特征引用的查找（遍历所有语言系统，脚本不限）
    std::vector<std::uint16_t> lookups;
    {
        const std::uint16_t feature_count = rd_u16(data_, feature_list);
        for (std::uint16_t fi = 0; fi < feature_count; ++fi) {
            const std::size_t rec = feature_list + 2 + static_cast<std::size_t>(fi) * 6;
            const char tag[5] = {static_cast<char>(data_[rec]), static_cast<char>(data_[rec + 1]),
                                 static_cast<char>(data_[rec + 2]), static_cast<char>(data_[rec + 3]),
                                 0};
            const bool is_liga = std::memcmp(tag, "liga", 4) == 0 ||
                                 std::memcmp(tag, "rlig", 4) == 0;
            if (!is_liga) continue;
            const std::size_t feature = feature_list + rd_u16(data_, rec + 4);
            const std::uint16_t count = rd_u16(data_, feature + 2);
            for (std::uint16_t k = 0; k < count; ++k) {
                lookups.push_back(rd_u16(data_, feature + 4 + static_cast<std::size_t>(k) * 2));
            }
        }
    }

    const std::uint16_t lookup_count = rd_u16(data_, lookup_list);
    for (std::uint16_t li : lookups) {
        if (li >= lookup_count) continue;
        const std::size_t lookup = lookup_list + rd_u16(data_, lookup_list + 2 + static_cast<std::size_t>(li) * 2);
        std::uint16_t type = rd_u16(data_, lookup);
        const std::uint16_t sub_count = rd_u16(data_, lookup + 4);
        if (type != 4 && type != 7) continue;  // 4 = LigatureSubst，7 = Extension 包装
        for (std::uint16_t si = 0; si < sub_count; ++si) {
            std::size_t sub = lookup + rd_u16(data_, lookup + 6 + static_cast<std::size_t>(si) * 2);
            std::uint16_t inner_type = type;  // 不污染外层 type（每个子表独立解包）
            if (inner_type == 7) {
                // ExtensionSubstFormat1：extensionLookupType + 32 位偏移（相对子表头）
                if (rd_u16(data_, sub) != 1) continue;
                inner_type = rd_u16(data_, sub + 2);
                if (inner_type != 4) continue;
                sub += rd_u32(data_, sub + 4);
            }
            const std::size_t cov = sub + rd_u16(data_, sub + 2);
            const std::uint16_t set_count = rd_u16(data_, sub + 4);
            // Coverage 表第 idx 个字形（format 1 直取；format 2 走 RangeRecord）
            auto cov_glyph = [&](std::size_t off, std::uint16_t idx) -> std::uint16_t {
                if (off + 4 > data_.size()) return 0;
                const std::uint16_t fmt = rd_u16(data_, off);
                const std::uint16_t n = rd_u16(data_, off + 2);
                if (fmt == 1) return idx < n ? rd_u16(data_, off + 4 + static_cast<std::size_t>(idx) * 2) : 0;
                if (fmt == 2) {
                    for (std::uint16_t r = 0; r < n; ++r) {
                        const std::size_t rec = off + 4 + static_cast<std::size_t>(r) * 6;
                        const std::uint16_t start = rd_u16(data_, rec);
                        const std::uint16_t end = rd_u16(data_, rec + 2);
                        const std::uint32_t base = rd_u16(data_, rec + 4);
                        if (idx >= base && idx - base <= end - start)
                            return static_cast<std::uint16_t>(start + (idx - base));
                        if (base > idx) break;
                    }
                }
                return 0;
            };
            for (std::uint16_t st = 0; st < set_count; ++st) {
                const std::size_t set = sub + rd_u16(data_, sub + 6 + static_cast<std::size_t>(st) * 2);
                // 标准规定：LigatureSet 第 st 个对应 Coverage 第 st 个字形（连字首成分）
                const std::uint16_t first = cov_glyph(cov, st);
                if (first == 0) continue;
                // LigatureSet = ligatureCount + Ligature 偏移数组；Ligature = ligGlyph +
                // compCount + 剩余成分（compCount - 1 个）
                const std::uint16_t lig_count = rd_u16(data_, set);
                for (std::uint16_t lgi = 0; lgi < lig_count; ++lgi) {
                    const std::size_t lig = set + rd_u16(data_, set + 2 + static_cast<std::size_t>(lgi) * 2);
                    const std::uint16_t lig_glyph = rd_u16(data_, lig);
                    const std::uint16_t comp = rd_u16(data_, lig + 2);
                    if (comp < 2 || lig_glyph == 0) continue;
                    LigEntry entry;
                    entry.lig = lig_glyph;
                    for (std::uint16_t k = 1; k < comp; ++k) {
                        entry.rest.push_back(
                            rd_u16(data_, lig + 4 + static_cast<std::size_t>(k - 1) * 2));
                    }
                    lig_table_[first].push_back(std::move(entry));
                }
            }
        }
    }
    // 每个首字形的候选按"剩余成分数"降序 → ligature_gid 先试最长匹配
    for (auto& kv : lig_table_) {
        std::stable_sort(kv.second.begin(), kv.second.end(),
                         [](const LigEntry& a, const LigEntry& b) {
                             return a.rest.size() > b.rest.size();
                         });
    }
}

std::uint16_t Font::ligature_gid(const std::vector<std::uint16_t>& seq) const {
    if (!lig_built_) build_lig_table();
    if (seq.size() < 2) return 0;
    auto it = lig_table_.find(seq[0]);
    if (it == lig_table_.end()) return 0;
    for (const LigEntry& e : it->second) {
        if (seq.size() < 1 + e.rest.size()) continue;
        bool ok = true;
        for (std::size_t k = 0; k < e.rest.size(); ++k) {
            if (seq[1 + k] != e.rest[k]) {
                ok = false;
                break;
            }
        }
        if (ok) return e.lig;
    }
    return 0;
}

void Font::build_kern_table() const {
    kern_built_ = true;
    // ---- GPOS 'kern' 特征（PairPositioning type 2）----
    if (gpos_off_ != 0 && gpos_off_ + 10 <= data_.size()) {
        const std::size_t feature_list = gpos_off_ + rd_u16(data_, gpos_off_ + 6);
        const std::size_t lookup_list = gpos_off_ + rd_u16(data_, gpos_off_ + 8);
        std::vector<std::uint16_t> lookups;
        const std::uint16_t feature_count = rd_u16(data_, feature_list);
        for (std::uint16_t fi = 0; fi < feature_count; ++fi) {
            const std::size_t rec = feature_list + 2 + static_cast<std::size_t>(fi) * 6;
            const char tag[5] = {static_cast<char>(data_[rec]), static_cast<char>(data_[rec + 1]),
                                 static_cast<char>(data_[rec + 2]), static_cast<char>(data_[rec + 3]),
                                 0};
            if (std::memcmp(tag, "kern", 4) != 0) continue;
            const std::size_t feature = feature_list + rd_u16(data_, rec + 4);
            const std::uint16_t count = rd_u16(data_, feature + 2);
            for (std::uint16_t k = 0; k < count; ++k) {
                lookups.push_back(rd_u16(data_, feature + 4 + static_cast<std::size_t>(k) * 2));
            }
        }
        const std::uint16_t lookup_count = rd_u16(data_, lookup_list);
        for (std::uint16_t li : lookups) {
            if (li >= lookup_count) continue;
            const std::size_t lookup =
                lookup_list + rd_u16(data_, lookup_list + 2 + static_cast<std::size_t>(li) * 2);
            std::uint16_t type = rd_u16(data_, lookup);
            const std::uint16_t sub_count = rd_u16(data_, lookup + 4);
            if (type != 2 && type != 9) continue;  // 2 = PairPositioning，9 = Extension 包装
            for (std::uint16_t si = 0; si < sub_count; ++si) {
                std::size_t sub =
                    lookup + rd_u16(data_, lookup + 6 + static_cast<std::size_t>(si) * 2);
                std::uint16_t inner_type = type;  // 不污染外层 type（每个子表独立解包）
                if (inner_type == 9) {
                    // ExtensionPosFormat1：extensionLookupType + 32 位偏移（相对子表头）
                    if (rd_u16(data_, sub) != 1) continue;
                    inner_type = rd_u16(data_, sub + 2);
                    if (inner_type != 2) continue;
                    sub += rd_u32(data_, sub + 4);
                }
                if (rd_u16(data_, sub) == 1) {
                    kern_fmt1_.push_back(sub);
                } else if (rd_u16(data_, sub) == 2) {
                    KernFmt2 k2;
                    k2.sub_off = sub;
                    k2.cov_off = sub + rd_u16(data_, sub + 2);
                    // PairPosFormat2 头：format coverage vf1 vf2 classDef1 classDef2
                    //                     class1Count(+12) class2Count(+14)
                    k2.cd1_off = sub + rd_u16(data_, sub + 8);
                    k2.cd2_off = sub + rd_u16(data_, sub + 10);
                    k2.class2_count = rd_u16(data_, sub + 14);
                    const std::uint16_t vf1 = rd_u16(data_, sub + 4);
                    const std::uint16_t vf2 = rd_u16(data_, sub + 6);
                    k2.vf1_len = value_record_size(vf1);
                    k2.stride = k2.vf1_len + value_record_size(vf2);
                    kern_fmt2_.push_back(k2);
                }
            }
        }
    }
    // ---- 旧式 kern 表（format 0，水平子表）----
    if (kern_off_ != 0 && kern_fmt1_.empty() && kern_fmt2_.empty()) {
        const std::uint16_t n_tables = rd_u16(data_, kern_off_ + 2);
        std::size_t sub = kern_off_ + 4;
        for (std::uint16_t t = 0; t < n_tables && sub + 6 <= data_.size(); ++t) {
            const std::uint16_t length = rd_u16(data_, sub);
            const std::uint16_t coverage = rd_u16(data_, sub + 4);
            if ((coverage & 0x0001) && rd_u16(data_, sub + 2) == 0) {
                const std::uint16_t n_pairs = rd_u16(data_, sub + 6);
                for (std::uint16_t p = 0; p < n_pairs; ++p) {
                    const std::size_t rec = sub + 14 + static_cast<std::size_t>(p) * 6;
                    if (rec + 6 > data_.size()) break;
                    const std::uint32_t key = (static_cast<std::uint32_t>(rd_u16(data_, rec)) << 16) |
                                              rd_u16(data_, rec + 2);
                    kern_pairs_[key] = rd_i16(data_, rec + 4);
                }
            }
            sub += length ? length : 6;  // length 为 0 时防死循环
        }
    }
}

float Font::kerning_em(std::uint16_t left, std::uint16_t right) const {
    if (left == 0 || right == 0) return 0.0f;
    if (!kern_built_) build_kern_table();
    // GPOS Format 1：coverage 定位 PairSet，再按 second 字形二分
    for (std::size_t sub : kern_fmt1_) {
        const int cov_idx = coverage_index(sub + rd_u16(data_, sub + 2), left);
        if (cov_idx >= 0) {
            return static_cast<float>(pairpos_fmt1_value(data_, sub,
                                                         static_cast<std::uint16_t>(cov_idx),
                                                         right)) /
                   units_per_em_;
        }
    }
    // GPOS Format 2：双 class 定位记录
    for (const KernFmt2& k2 : kern_fmt2_) {
        if (coverage_index(k2.cov_off, left) < 0) continue;
        const std::uint16_t c1 = class_of(k2.cd1_off, left);
        const std::uint16_t c2 = class_of(k2.cd2_off, right);
        if (c1 >= rd_u16(data_, k2.sub_off + 12) || c2 >= k2.class2_count) continue;
        const std::uint16_t vf1 = rd_u16(data_, k2.sub_off + 4);
        if (!(vf1 & 0x0004)) continue;  // valueFormat1 没有 xAdvance
        const std::size_t rec = k2.sub_off + 16 +
                                static_cast<std::size_t>(c1) * k2.class2_count * k2.stride +
                                static_cast<std::size_t>(c2) * k2.stride + value_field_offset(vf1, 2);
        return static_cast<float>(rd_i16(data_, rec)) / units_per_em_;
    }
    // 旧式 kern 表
    auto it = kern_pairs_.find((static_cast<std::uint32_t>(left) << 16) | right);
    if (it != kern_pairs_.end()) return static_cast<float>(it->second) / units_per_em_;
    return 0.0f;
}

const GlyphOutline* Font::glyph(char32_t codepoint) const {
    const std::uint16_t index = lookup_glyph(codepoint);
    if (index == 0) return nullptr;

    auto it = glyph_cache_.find(index);
    if (it != glyph_cache_.end()) return &it->second;

    GlyphOutline outline;
    outline.advance = advance_of(index);
    if (!build_glyph(index, outline, 0)) return nullptr;

    auto res = glyph_cache_.emplace(index, std::move(outline));
    return &res.first->second;
}

bool Font::has_glyph(char32_t codepoint) const {
    const GlyphOutline* g = glyph(codepoint);
    return g != nullptr && !g->contours.empty();
}

bool Font::build_glyph(std::uint16_t index, GlyphOutline& out, int depth) const {
    if (depth > 5) return true;

    const std::size_t rel = glyph_offset(index);
    if (rel == 0) return true;  // 空字形
    // 字形在 glyf 表里的实际字节数：0 表示空字形（如空格）
    // 不检查这一条会越界读到相邻字形的数据
    if (glyph_size(index) < 10) return true;
    const std::size_t base = glyf_off_ + rel;
    if (base + 10 > data_.size()) return false;

    const std::int16_t num_contours = rd_i16(data_, base);

    if (num_contours >= 0) {
        // ---- 简单字形 ----
        const std::size_t end_pts_off = base + 10;
        const std::size_t num_points =
            num_contours > 0 ? static_cast<std::size_t>(rd_u16(data_, end_pts_off + (num_contours - 1) * 2)) + 1
                             : 0;
        if (num_points == 0) return true;

        const std::size_t ins_len_off = end_pts_off + static_cast<std::size_t>(num_contours) * 2;
        const std::uint16_t ins_len = rd_u16(data_, ins_len_off);
        std::size_t p = ins_len_off + 2 + ins_len;

        // 轮廓终点
        std::vector<std::uint16_t> ends(num_contours);
        for (std::int16_t i = 0; i < num_contours; ++i) {
            ends[static_cast<std::size_t>(i)] = rd_u16(data_, end_pts_off + static_cast<std::size_t>(i) * 2);
        }

        // 标志位
        std::vector<std::uint8_t> flags;
        flags.reserve(num_points);
        while (flags.size() < num_points && p < data_.size()) {
            const std::uint8_t f = data_[p++];
            flags.push_back(f);
            if (f & 0x08) {  // REPEAT
                if (p >= data_.size()) break;
                const std::uint8_t repeat = data_[p++];
                for (std::uint8_t r = 0; r < repeat && flags.size() < num_points; ++r) {
                    flags.push_back(f);
                }
            }
        }
        if (flags.size() < num_points) return false;

        // x 坐标
        std::vector<int> xs(num_points);
        int x = 0;
        for (std::size_t i = 0; i < num_points; ++i) {
            const std::uint8_t f = flags[i];
            if (f & 0x02) {  // X_SHORT
                if (p >= data_.size()) return false;
                const int v = data_[p++];
                x += (f & 0x10) ? v : -v;
            } else if (!(f & 0x10)) {  // X_IS_SAME_OR_POSITIVE 未置位 → 差值
                x += rd_i16(data_, p);
                p += 2;
            }
            xs[i] = x;
        }
        // y 坐标
        std::vector<int> ys(num_points);
        int y = 0;
        for (std::size_t i = 0; i < num_points; ++i) {
            const std::uint8_t f = flags[i];
            if (f & 0x04) {  // Y_SHORT
                if (p >= data_.size()) return false;
                const int v = data_[p++];
                y += (f & 0x20) ? v : -v;
            } else if (!(f & 0x20)) {
                y += rd_i16(data_, p);
                p += 2;
            }
            ys[i] = y;
        }

        const float inv_em = 1.0f / units_per_em_;
        std::size_t first = 0;
        for (std::int16_t ci = 0; ci < num_contours; ++ci) {
            const std::size_t last = ends[static_cast<std::size_t>(ci)];
            const std::size_t count = last - first + 1;
            if (count < 2) {
                first = last + 1;
                continue;
            }

            struct Pt {
                Vec2 p;
                bool on_curve;
            };
            std::vector<Pt> pts(count);
            for (std::size_t i = 0; i < count; ++i) {
                pts[i].p = Vec2{static_cast<float>(xs[first + i]) * inv_em,
                                static_cast<float>(ys[first + i]) * inv_em};
                pts[i].on_curve = (flags[first + i] & 0x01) != 0;
            }

            // 选起点
            std::size_t start_idx = 0;
            Vec2 start_pt{};
            if (pts[0].on_curve) {
                start_idx = 0;
                start_pt = pts[0].p;
            } else if (pts[count - 1].on_curve) {
                start_idx = count - 1;
                start_pt = pts[count - 1].p;
            } else {
                start_idx = 0;
                start_pt = (pts[count - 1].p + pts[0].p) * 0.5f;
            }

            // 顺序遍历：从 start_idx 的下一个点开始，绕一圈
            std::vector<Vec2> poly;
            poly.push_back(start_pt);
            Vec2 cur = start_pt;
            bool have_ctrl = false;
            Vec2 ctrl{};

            const std::size_t total = count;
            for (std::size_t k = 1; k <= total; ++k) {
                const std::size_t idx = (start_idx + k) % total;
                if (k == total && start_idx != count - 1) {
                    // 收尾：回到起点
                }
                const Pt& pt = pts[idx];
                if (pt.on_curve) {
                    if (have_ctrl) {
                        append_quadratic(poly, cur, ctrl, pt.p);
                        have_ctrl = false;
                    } else {
                        poly.push_back(pt.p);
                    }
                    cur = pt.p;
                } else {
                    if (have_ctrl) {
                        const Vec2 mid = (ctrl + pt.p) * 0.5f;
                        append_quadratic(poly, cur, ctrl, mid);
                        cur = mid;
                    }
                    ctrl = pt.p;
                    have_ctrl = true;
                }
            }
            if (have_ctrl) {
                append_quadratic(poly, cur, ctrl, start_pt);
            }

            if (poly.size() >= 3) out.contours.push_back(std::move(poly));
            first = last + 1;
        }
        return true;
    }

    // ---- 复合字形 ----
    std::size_t p = base + 10;
    bool have_scale = false;
    bool have_xy_scale = false;
    bool have_2x2 = false;
    float xx = 1.0f, xy = 0.0f, yx = 0.0f, yy = 1.0f;

    while (true) {
        if (p + 4 > data_.size()) return false;
        const std::uint16_t flags = rd_u16(data_, p);
        const std::uint16_t sub_index = rd_u16(data_, p + 2);
        p += 4;

        float dx = 0.0f, dy = 0.0f;
        if (flags & 0x0001) {  // ARG_1_AND_2_ARE_WORDS
            if (p + 4 > data_.size()) return false;
            dx = static_cast<float>(rd_i16(data_, p));
            dy = static_cast<float>(rd_i16(data_, p + 2));
            p += 4;
        } else {
            if (p + 2 > data_.size()) return false;
            dx = static_cast<float>(static_cast<std::int8_t>(data_[p]));
            dy = static_cast<float>(static_cast<std::int8_t>(data_[p + 1]));
            p += 2;
        }

        if (flags & 0x0008) {  // WE_HAVE_A_SCALE
            have_scale = true;
            have_xy_scale = false;
            have_2x2 = false;
            if (p + 2 > data_.size()) return false;
            xx = yy = rd_f2dot14(data_, p);
            xy = yx = 0.0f;
            p += 2;
        } else if (flags & 0x0040) {  // WE_HAVE_AN_X_AND_Y_SCALE
            have_scale = false;
            have_xy_scale = true;
            have_2x2 = false;
            if (p + 4 > data_.size()) return false;
            xx = rd_f2dot14(data_, p);
            yy = rd_f2dot14(data_, p + 2);
            xy = yx = 0.0f;
            p += 4;
        } else if (flags & 0x0080) {  // WE_HAVE_A_TWO_BY_TWO
            have_scale = false;
            have_xy_scale = false;
            have_2x2 = true;
            if (p + 8 > data_.size()) return false;
            xx = rd_f2dot14(data_, p);
            xy = rd_f2dot14(data_, p + 2);
            yx = rd_f2dot14(data_, p + 4);
            yy = rd_f2dot14(data_, p + 6);
            p += 8;
        }
        (void)have_scale;
        (void)have_xy_scale;
        (void)have_2x2;

        GlyphOutline sub;
        if (!build_glyph(sub_index, sub, depth + 1)) return false;

        // 复合字形的偏移量是否受变换影响
        const bool scaled_offset = (flags & 0x0800) != 0;      // SCALED_COMPONENT_OFFSET
        const bool unscaled_offset = (flags & 0x1000) != 0;    // UNSCALED_COMPONENT_OFFSET
        float ox = dx, oy = dy;
        if (!unscaled_offset) {
            const bool apply = scaled_offset || (!scaled_offset && !unscaled_offset);
            if (apply) {
                ox = xx * dx + xy * dy;
                oy = yx * dx + yy * dy;
            }
        }

        for (auto& contour : sub.contours) {
            std::vector<Vec2> transformed;
            transformed.reserve(contour.size());
            for (const Vec2& pt : contour) {
                transformed.push_back(Vec2{xx * pt.x + xy * pt.y + ox, yx * pt.x + yy * pt.y + oy});
            }
            out.contours.push_back(std::move(transformed));
        }
        if (flags & 0x0020) continue;  // MORE_COMPONENTS
        break;
    }
    return true;
}

float Font::measure(const std::string& utf8, const Font& font) {
    float width = 0.0f;
    for (char32_t cp : utf8_decode(utf8)) {
        const GlyphOutline* g = font.glyph(cp);
        if (g) width += g->advance;
    }
    return width;
}

// ---------------------------------------------------------------------------
// 默认字体查找
// ---------------------------------------------------------------------------

namespace {

// exe_dir / file_exists 见 src/paths.hpp

/// 已注册的字体搜索目录（add_search_path 写、search_paths 读，必须是同一份）
struct FontSearchStore {
    std::mutex mtx;
    std::vector<std::string> paths;
};

FontSearchStore& search_store() {
    static FontSearchStore store;
    return store;
}

}  // namespace

void Font::add_search_path(const std::string& dir) {
    if (dir.empty()) return;
    FontSearchStore& store = search_store();
    std::lock_guard<std::mutex> lock(store.mtx);
    for (const std::string& p : store.paths) {
        if (p == dir) return;
    }
    store.paths.push_back(dir);
}

std::vector<std::string> Font::search_paths() {
    FontSearchStore& store = search_store();
    std::lock_guard<std::mutex> lock(store.mtx);
    return store.paths;
}

std::shared_ptr<Font> Font::default_font() {
    // 1) 显式指定
    if (const char* env = std::getenv("MATHANIM_FONT")) {
        if (auto f = load_cached(env)) return f;
    }

    // 2) 字体目录
    std::vector<std::string> dirs;
    // 2a) 程序启动时注册的目录（下游通过 CMake 包配置写入，最可靠）
    for (const std::string& d : search_paths()) dirs.emplace_back(d);
    if (const char* env = std::getenv("MATHANIM_FONT_DIR")) dirs.emplace_back(env);
#if defined(MATHANIM_FONT_PATH)
    // 编译期绝对路径（导出的 CMake 目标会把安装后的字体目录写进来）
    dirs.emplace_back(MATHANIM_FONT_PATH);
#endif
#if defined(MATHANIM_DEFAULT_FONT_DIR)
    dirs.emplace_back(MATHANIM_DEFAULT_FONT_DIR);
#endif
    {
        const std::string ed = exe_dir();
        if (!ed.empty()) {
            dirs.push_back(ed + "/fonts");
            dirs.push_back(ed + "/../fonts");
            dirs.push_back(ed + "/../share/mathanim/fonts");
#if defined(__APPLE__)
            dirs.push_back(ed + "/../Resources/fonts");
#endif
        }
    }
    // 用户级字体目录（macOS Application Support / Linux XDG / HOME 下自建目录）
    if (const char* home = std::getenv("HOME")) {
        const std::string h(home);
#if defined(__APPLE__)
        dirs.push_back(h + "/Library/Application Support/mathanim/fonts");
        dirs.push_back(h + "/Library/Fonts");
#else
        dirs.push_back(h + "/.local/share/mathanim/fonts");
#endif
    }
#if defined(__APPLE__)
    dirs.emplace_back("/Library/Fonts");
    dirs.emplace_back("/System/Library/Fonts");
    dirs.emplace_back("/System/Library/Fonts/Supplemental");
#endif

    static const char* kPreferred[] = {
        "KaTeX_Main-Regular.ttf",
        "DejaVuSans.ttf",
        "segoeui.ttf",
        "arial.ttf",
    };

    for (const std::string& dir : dirs) {
        for (const char* name : kPreferred) {
            const std::string path = dir + "/" + name;
            if (!file_exists(path)) continue;
            if (auto f = load_cached(path)) return f;
        }
    }

    // 3) 系统字体目录兜底
    static const char* kSystemDirs[] = {
        "/c/Windows/Fonts",
        "C:/Windows/Fonts",
        "/usr/share/fonts/truetype/dejavu",
        "/usr/share/fonts/TTF",
        "/usr/share/fonts/truetype",
        "/usr/share/fonts/truetype/noto",
        "/usr/local/share/fonts",
        "/System/Library/Fonts",
    };
    for (const char* dir : kSystemDirs) {
        for (const char* name : kPreferred) {
            const std::string path = std::string(dir) + "/" + name;
            if (!file_exists(path)) continue;
            if (auto f = load_cached(path)) return f;
        }
    }
    return nullptr;
}

std::shared_ptr<Font> Font::find_cjk_font() {
    // 1) 显式指定
    if (const char* env = std::getenv("MATHANIM_CJK_FONT")) {
        if (auto f = load_cached(env)) return f;
    }

    // 2) 系统里常见的中文字体（按观感排序：黑体 > 雅黑 > 宋体 > 等线）
    static const char* kCjkFiles[] = {
        "C:/Windows/Fonts/msyh.ttc",       // 微软雅黑
        "C:/Windows/Fonts/msyhbd.ttc",     // 微软雅黑 Bold
        "C:/Windows/Fonts/simhei.ttf",     // 黑体
        "C:/Windows/Fonts/simsun.ttc",     // 宋体
        "C:/Windows/Fonts/simkai.ttf",     // 楷体
        "C:/Windows/Fonts/Deng.ttf",       // 等线
        "/System/Library/Fonts/PingFang.ttc",
        "/System/Library/Fonts/STHeiti Light.ttc",
        "/System/Library/Fonts/STHeiti Medium.ttc",
        "/System/Library/Fonts/Hiragino Sans GB.ttc",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/Library/Fonts/Arial Unicode.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
        "/usr/share/fonts/wenquanyi/wqy-zenhei/wqy-zenhei.ttc",
    };

    std::vector<std::string> cjk_paths;
    for (const char* p : kCjkFiles) cjk_paths.emplace_back(p);
#if defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        cjk_paths.push_back(std::string(home) + "/Library/Fonts/Arial Unicode.ttf");
        cjk_paths.push_back(std::string(home) + "/Library/Fonts/NotoSansCJK-Regular.ttc");
    }
#endif
    for (const std::string& path : cjk_paths) {
        if (!file_exists(path)) continue;
        auto f = load_cached(path);
        if (!f) continue;
        // 确认真的有中文字形（有些字体集合的第一个字体不含汉字）
        if (f->has_glyph(U'中')) return f;
    }
    return nullptr;
}

}  // namespace mathanim
