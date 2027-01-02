#include "mathanim/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <string_view>
#include <unordered_map>

#include "paths.hpp"

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

namespace mathanim {

namespace {

// ---------------------------------------------------------------------------
// 工具
// ---------------------------------------------------------------------------

/// 轮廓组整体缩放
ContourGroup scale_group(const ContourGroup& g, float s) {
    ContourGroup out;
    out.reserve(g.size());
    for (const auto& contour : g) {
        std::vector<Vec2> c;
        c.reserve(contour.size());
        for (const Vec2& p : contour) c.push_back(Vec2{p.x * s, p.y * s});
        out.push_back(std::move(c));
    }
    return out;
}

/// 轮廓组按横纵不同倍率缩放（定界符纵向拉伸用）
ContourGroup scale_group_xy(const ContourGroup& g, float sx, float sy) {
    ContourGroup out;
    out.reserve(g.size());
    for (const auto& contour : g) {
        std::vector<Vec2> c;
        c.reserve(contour.size());
        for (const Vec2& p : contour) c.push_back(Vec2{p.x * sx, p.y * sy});
        out.push_back(std::move(c));
    }
    return out;
}

/// 轮廓组整体平移
ContourGroup translate_group(const ContourGroup& g, const Vec2& d) {
    ContourGroup out;
    out.reserve(g.size());
    for (const auto& contour : g) {
        std::vector<Vec2> c;
        c.reserve(contour.size());
        for (const Vec2& p : contour) c.push_back(p + d);
        out.push_back(std::move(c));
    }
    return out;
}

/// 一组轮廓的包围盒（用于算高度/深度）
void group_bounds(const ContourGroup& g, float& min_x, float& max_x, float& min_y, float& max_y) {
    min_x = 1e30f;
    max_x = -1e30f;
    min_y = 1e30f;
    max_y = -1e30f;
    for (const auto& contour : g) {
        for (const Vec2& p : contour) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    // 空组：给出 0 而不是 1e30，否则后续的高度/深度计算会算出天文数字
    if (min_x > max_x) {
        min_x = max_x = min_y = max_y = 0.0f;
    }
}

/// 一组轮廓组的整体墨迹包围盒（空组自动跳过）
bool ink_bounds(const std::vector<ContourGroup>& groups, float& min_x, float& max_x,
                float& min_y, float& max_y) {
    bool any = false;
    for (const ContourGroup& g : groups) {
        if (g.empty()) continue;
        float a = 0.0f, b = 0.0f, c = 0.0f, d = 0.0f;
        group_bounds(g, a, b, c, d);
        if (!any) {
            min_x = a;
            max_x = b;
            min_y = c;
            max_y = d;
            any = true;
        } else {
            min_x = std::min(min_x, a);
            max_x = std::max(max_x, b);
            min_y = std::min(min_y, c);
            max_y = std::max(max_y, d);
        }
    }
    if (!any) {
        min_x = max_x = min_y = max_y = 0.0f;
    }
    return any;
}

/// 按对齐方式平移整段文字的轮廓
///
/// 用的是墨迹（ink）范围而不是排版盒（advance）范围：TeX 的盒宽包含
/// 字形两侧的边距，若用它居中，最后一个字形的右侧边距会让文字看起来偏左。
void align_groups(std::vector<ContourGroup>& groups, TextAlign align) {
    if (groups.empty()) return;
    float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
    if (!ink_bounds(groups, min_x, max_x, min_y, max_y)) return;

    float shift = 0.0f;
    switch (align) {
        case TextAlign::Left:
            shift = -min_x;
            break;
        case TextAlign::Center:
            shift = -(min_x + max_x) * 0.5f;
            break;
        case TextAlign::Right:
            shift = -max_x;
            break;
    }
    if (shift != 0.0f) {
        for (ContourGroup& g : groups) g = translate_group(g, Vec2{shift, 0.0f});
    }
}

/// 两个轮廓组之间的形变（保留孔洞结构）
ContourGroup morph_group(const ContourGroup& a, const ContourGroup& b, float alpha) {
    ContourGroup out;
    const std::size_t n = std::max(a.size(), b.size());
    for (std::size_t j = 0; j < n; ++j) {
        if (j < a.size() && j < b.size()) {
            std::vector<Vec2> merged;
            const std::size_t na = a[j].size();
            const std::size_t nb = b[j].size();
            merged = morph_points(a[j], b[j], alpha);
            (void)na;
            (void)nb;
            out.push_back(std::move(merged));
        } else if (j < a.size()) {
            // 只在起点侧存在的轮廓：向自身中心收缩消失
            float cx = 0.0f, cy = 0.0f;
            for (const Vec2& p : a[j]) {
                cx += p.x;
                cy += p.y;
            }
            if (!a[j].empty()) {
                cx /= static_cast<float>(a[j].size());
                cy /= static_cast<float>(a[j].size());
            }
            std::vector<Vec2> c;
            c.reserve(a[j].size());
            const float k = 1.0f - alpha;
            for (const Vec2& p : a[j]) {
                c.push_back(Vec2{cx + (p.x - cx) * k, cy + (p.y - cy) * k});
            }
            out.push_back(std::move(c));
        } else {
            // 只在终点侧存在的轮廓：从中心长出来
            float cx = 0.0f, cy = 0.0f;
            for (const Vec2& p : b[j]) {
                cx += p.x;
                cy += p.y;
            }
            if (!b[j].empty()) {
                cx /= static_cast<float>(b[j].size());
                cy /= static_cast<float>(b[j].size());
            }
            std::vector<Vec2> c;
            c.reserve(b[j].size());
            for (const Vec2& p : b[j]) {
                c.push_back(Vec2{cx + (p.x - cx) * alpha, cy + (p.y - cy) * alpha});
            }
            out.push_back(std::move(c));
        }
    }
    return out;
}

/// 轮廓组的几何特征：用来判断两个组是不是"同一个符号"
struct GroupSig {
    float w{0.0f};
    float h{0.0f};
};

GroupSig signature_of(const ContourGroup& g) {
    float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
    bool first = true;
    for (const auto& c : g) {
        for (const Vec2& p : c) {
            if (first) {
                min_x = max_x = p.x;
                min_y = max_y = p.y;
                first = false;
                continue;
            }
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    if (first) return {};
    return GroupSig{max_x - min_x, max_y - min_y};
}

/// 两个组的相似度（只看尺寸：字形大小接近 ⇒ 可能是同一个符号）
float group_similarity(const GroupSig& a, const GroupSig& b) {
    constexpr float kEps = 1e-3f;
    if (a.w <= kEps || a.h <= kEps || b.w <= kEps || b.h <= kEps) return 0.0f;
    const float dw = std::fabs(std::log(a.w / b.w));
    const float dh = std::fabs(std::log(a.h / b.h));
    return std::exp(-(dw + dh));
}

/// 轮廓组向自身中心收缩（消失）
ContourGroup shrink_group(const ContourGroup& g, float alpha) {
    ContourGroup out;
    if (g.empty()) return out;
    double cx = 0.0, cy = 0.0;
    std::size_t n = 0;
    for (const auto& c : g) {
        for (const Vec2& p : c) {
            cx += p.x;
            cy += p.y;
            ++n;
        }
    }
    if (n) {
        cx /= static_cast<double>(n);
        cy /= static_cast<double>(n);
    }
    const float k = 1.0f - alpha;
    out.reserve(g.size());
    for (const auto& c : g) {
        std::vector<Vec2> cc;
        cc.reserve(c.size());
        for (const Vec2& p : c) {
            cc.push_back(Vec2{static_cast<float>(cx + (p.x - cx) * k),
                              static_cast<float>(cy + (p.y - cy) * k)});
        }
        out.push_back(std::move(cc));
    }
    return out;
}

/// 轮廓组从中心长出来（出现）
ContourGroup grow_group(const ContourGroup& g, float alpha) {
    ContourGroup out;
    if (g.empty()) return out;
    double cx = 0.0, cy = 0.0;
    std::size_t n = 0;
    for (const auto& c : g) {
        for (const Vec2& p : c) {
            cx += p.x;
            cy += p.y;
            ++n;
        }
    }
    if (n) {
        cx /= static_cast<double>(n);
        cy /= static_cast<double>(n);
    }
    const float k = alpha;
    out.reserve(g.size());
    for (const auto& c : g) {
        std::vector<Vec2> cc;
        cc.reserve(c.size());
        for (const Vec2& p : c) {
            cc.push_back(Vec2{static_cast<float>(cx + (p.x - cx) * k),
                              static_cast<float>(cy + (p.y - cy) * k)});
        }
        out.push_back(std::move(cc));
    }
    return out;
}

/// 按组形变
///
/// 两边的组数往往不一样（改一个公式会增删符号），如果按下标硬配对，
/// 就会把"+"变形成"="这种毫不相干的符号。这里先按尺寸相似度做一次
/// 保序对齐（Needleman-Wunsch）：配上的组互相形变，配不上的组
/// 一个收缩消失、一个从中心长出来。
std::vector<ContourGroup> morph_groups(const std::vector<ContourGroup>& a,
                                        const std::vector<ContourGroup>& b, float alpha) {
    const std::size_t na = a.size();
    const std::size_t nb = b.size();
    if (na == 0 && nb == 0) return {};

    constexpr float kMatchThreshold = 0.45f;  // 相似度低于此值不认为是同一个符号
    constexpr float kGapPenalty = 0.05f;      // 每个"配不上"的代价

    std::vector<GroupSig> sa(na), sb(nb);
    for (std::size_t i = 0; i < na; ++i) sa[i] = signature_of(a[i]);
    for (std::size_t j = 0; j < nb; ++j) sb[j] = signature_of(b[j]);

    // dp[i][j]：对齐 a 的前 i 个与 b 的前 j 个能拿到的最高分
    std::vector<std::vector<float>> dp(na + 1, std::vector<float>(nb + 1, 0.0f));
    // move[i][j]：回溯用的动作 0=配对 1=a 多出 2=b 多出
    std::vector<std::vector<int>> mv(na + 1, std::vector<int>(nb + 1, 0));
    for (std::size_t i = 1; i <= na; ++i) {
        dp[i][0] = dp[i - 1][0] - kGapPenalty;
        mv[i][0] = 1;
    }
    for (std::size_t j = 1; j <= nb; ++j) {
        dp[0][j] = dp[0][j - 1] - kGapPenalty;
        mv[0][j] = 2;
    }
    for (std::size_t i = 1; i <= na; ++i) {
        for (std::size_t j = 1; j <= nb; ++j) {
            float best = dp[i - 1][j] - kGapPenalty;
            int best_mv = 1;
            if (dp[i][j - 1] - kGapPenalty > best) {
                best = dp[i][j - 1] - kGapPenalty;
                best_mv = 2;
            }
            const float s = group_similarity(sa[i - 1], sb[j - 1]);
            if (s >= kMatchThreshold) {
                const float cand = dp[i - 1][j - 1] + s;
                if (cand > best) {
                    best = cand;
                    best_mv = 0;
                }
            }
            dp[i][j] = best;
            mv[i][j] = best_mv;
        }
    }

    // 回溯出对齐序列
    struct Op {
        int kind;       // 0=配对 1=a 多出 2=b 多出
        std::size_t ai; // a 的下标
        std::size_t bi; // b 的下标
    };
    std::vector<Op> ops;
    std::size_t i = na, j = nb;
    while (i > 0 || j > 0) {
        if (i == 0) {
            ops.push_back({2, 0, j - 1});
            --j;
            continue;
        }
        if (j == 0) {
            ops.push_back({1, i - 1, 0});
            --i;
            continue;
        }
        const int m = mv[i][j];
        if (m == 0) {
            ops.push_back({0, i - 1, j - 1});
            --i;
            --j;
        } else if (m == 1) {
            ops.push_back({1, i - 1, 0});
            --i;
        } else {
            ops.push_back({2, 0, j - 1});
            --j;
        }
    }
    std::reverse(ops.begin(), ops.end());

    std::vector<ContourGroup> out;
    out.reserve(ops.size());
    for (const Op& op : ops) {
        if (op.kind == 0) {
            out.push_back(morph_group(a[op.ai], b[op.bi], alpha));
        } else if (op.kind == 1) {
            out.push_back(shrink_group(a[op.ai], alpha));
        } else {
            out.push_back(grow_group(b[op.bi], alpha));
        }
    }
    return out;
}

/// 细长矩形（分数线、根号横杠用）
ContourGroup make_bar(float x0, float y0, float x1, float y1) {
    ContourGroup g;
    g.push_back({Vec2{x0, y0}, Vec2{x1, y0}, Vec2{x1, y1}, Vec2{x0, y1}});
    return g;
}

/// 把一组轮廓按 x <= xc 裁掉右边部分（Sutherland–Hodgman 半平面裁剪）。
/// 用于 Write 动画里横线（分数线/根号横杠/上划线）从左往右"画出来"。
ContourGroup clip_group_right(const ContourGroup& g, float xc) {
    ContourGroup out;
    for (const auto& c : g) {
        std::vector<Vec2> r;
        r.reserve(c.size() + 2);
        const std::size_t n = c.size();
        for (std::size_t i = 0; i < n; ++i) {
            const Vec2& a = c[i];
            const Vec2& b = c[(i + 1) % n];
            const bool a_in = a.x <= xc;
            const bool b_in = b.x <= xc;
            if (a_in) r.push_back(a);
            if (a_in != b_in) {
                const float t = (xc - a.x) / (b.x - a.x);
                r.push_back(Vec2{xc, a.y + (b.y - a.y) * t});
            }
        }
        if (r.size() >= 3) out.push_back(std::move(r));
    }
    return out;
}

// ---------------------------------------------------------------------------
// 排版盒模型
// ---------------------------------------------------------------------------

/// 一个排版单元：宽度、基线以上的高度、基线以下的深度，以及它自己的轮廓组
struct Box {
    float width{0.0f};
    float height{0.0f};  ///< 基线以上
    float depth{0.0f};   ///< 基线以下（正值）
    std::vector<ContourGroup> groups;
    /// 与 groups 平行的符号键：相同的键代表"同一个符号"，
    /// TransformMatchingTex 靠它决定哪些轮廓该原地保留、只做位移。
    std::vector<std::string> keys;
};

/// 符号键：字形 = 码位 + 字体偏好（正体/斜体/大算符是不同的符号）
std::string glyph_key(char32_t cp, int prefer) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "g:%04X:%d", static_cast<unsigned>(cp), prefer);
    return std::string(buf);
}

/// 往盒里放一组轮廓并记下它的符号键
void push_group(Box& out, ContourGroup g, std::string key) {
    if (g.empty()) return;
    out.groups.push_back(std::move(g));
    out.keys.push_back(std::move(key));
}

/// 把 src 的所有组平移后追加进 out（键一起带过去）
void append_shifted(Box& out, const Box& src, const Vec2& d) {
    for (std::size_t i = 0; i < src.groups.size(); ++i) {
        out.groups.push_back(translate_group(src.groups[i], d));
        out.keys.push_back(i < src.keys.size() ? src.keys[i] : std::string());
    }
}

/// 一条有粗细的线段（重音上的尖角、箭头杆等）
ContourGroup make_segment(const Vec2& a, const Vec2& b, float thick) {
    ContourGroup g;
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6f) return g;
    const float nx = -dy / len * thick * 0.5f;
    const float ny = dx / len * thick * 0.5f;
    g.push_back({Vec2{a.x + nx, a.y + ny}, Vec2{b.x + nx, b.y + ny},
                 Vec2{b.x - nx, b.y - ny}, Vec2{a.x - nx, a.y - ny}});
    return g;
}

/// 实心圆点（\dot 用）
ContourGroup make_dot_poly(float cx, float cy, float r) {
    ContourGroup g;
    constexpr int kSeg = 16;
    std::vector<Vec2> pts;
    pts.reserve(kSeg);
    for (int i = 0; i < kSeg; ++i) {
        const float a = static_cast<float>(i) / static_cast<float>(kSeg) * 2.0f * 3.14159265358979f;
        pts.push_back(Vec2{cx + r * std::cos(a), cy + r * std::sin(a)});
    }
    g.push_back(std::move(pts));
    return g;
}

// ---------------------------------------------------------------------------
// 定界符（\left \right 与矩阵边界共用）
//
// 候选字形按字号从 Main(1.0em) → Size1(1.2em) → Size2(1.8em) 依次尝试，
// 取第一个"够高"的；都不够就把最大的那个**纵向拉伸**（横向不变宽，
// 效果等同于 TeX 的堆叠式大定界符）。
// ---------------------------------------------------------------------------

/// 单个定界符的盒：内容纵向范围 [−bottom, top]（相对基线），
/// 返回的轮廓已平移到 x ∈ [0, …]，垂直方向以内容中心对齐
Box layout_delimiter(const FontSet& fonts, char32_t cp, float size, float top, float bottom) {
    Box out;
    if (cp == 0 || cp == U'.') return out;

    const float cx = (top - bottom) * 0.5f;             // 内容垂直中心
    const float need = (top + bottom) + 0.08f * size;   // 定界符至少要有这么高

    // 双竖线 ‖：主字体里没有现成的高字形，直接用两根细矩形画
    if (cp == 0x2016) {
        const float h = std::max(need, 1.0f * size);
        const float half = h * 0.5f;
        const float t = 0.045f * size;
        push_group(out, make_bar(0.04f * size, cx - half, 0.04f * size + t, cx + half),
                   "d:2016#0");
        push_group(out, make_bar(0.17f * size, cx - half, 0.17f * size + t, cx + half),
                   "d:2016#1");
        out.width = 0.30f * size;
        out.height = std::max(0.0f, cx + half);
        out.depth = std::max(0.0f, -(cx - half));
        return out;
    }

    const std::shared_ptr<Font> candidates[3] = {fonts.main(), fonts.size1(), fonts.size2()};
    const GlyphOutline* chosen = nullptr;
    const GlyphOutline* largest = nullptr;
    float largest_h = 0.0f;
    for (const std::shared_ptr<Font>& f : candidates) {
        if (!f) continue;
        const GlyphOutline* g = f->glyph(cp);
        if (!g || g->contours.empty()) continue;
        float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
        group_bounds({g->contours}, min_x, max_x, min_y, max_y);
        const float h = (max_y - min_y) * size;
        if (h <= 0.0f) continue;
        if (h >= need) {
            chosen = g;
            break;
        }
        if (h > largest_h) {
            largest_h = h;
            largest = g;
        }
    }
    if (!chosen) chosen = largest;
    if (!chosen) return out;  // 字体里没有这个定界符：当空定界符处理

    float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
    group_bounds({chosen->contours}, min_x, max_x, min_y, max_y);
    const float glyph_h = (max_y - min_y) * size;
    // 不够高就纵向拉伸（横纵倍率分开，保持笔画粗细）
    const float sy = (glyph_h >= need || glyph_h <= 1e-6f) ? 1.0f : (need / glyph_h);

    ContourGroup g = scale_group_xy({chosen->contours}, size, size * sy);
    const float ink_w = (max_x - min_x) * size;
    // 垂直方向：字形墨迹中心对到 cx
    const float glyph_cy = (min_y + max_y) * 0.5f * size * sy;
    g = translate_group(g, Vec2{-min_x * size, cx - glyph_cy});

    {
        char kb[24];
        std::snprintf(kb, sizeof(kb), "d:%04X", static_cast<unsigned>(cp));
        push_group(out, std::move(g), kb);
    }
    out.width = chosen->advance * size;
    const float half = glyph_h * 0.5f * sy;
    out.height = std::max(0.0f, cx + half);
    out.depth = std::max(0.0f, -(cx - half));
    (void)ink_w;
    return out;
}

/// 给内容两侧套上定界符（l / r 为 0 或 '.' 表示这一侧没有）
Box wrap_delimiters(const FontSet& fonts, const Box& content, char32_t l, char32_t r,
                    float size) {
    if ((l == 0 || l == U'.') && (r == 0 || r == U'.')) return content;

    Box left = layout_delimiter(fonts, l, size, content.height, content.depth);
    Box right = layout_delimiter(fonts, r, size, content.height, content.depth);
    const float gap = 0.02f * size;

    Box out;
    float x = 0.0f;
    // 左 / 右定界符加 L: / R: 前缀：左括号只和左括号配对，不会跟右括号互换
    for (std::size_t i = 0; i < left.groups.size(); ++i) {
        out.groups.push_back(translate_group(left.groups[i], Vec2{0.0f, 0.0f}));
        out.keys.push_back("L:" + (i < left.keys.size() ? left.keys[i] : std::string()));
    }
    x += left.width;
    if (left.width > 0.0f) x += gap;
    append_shifted(out, content, Vec2{x, 0.0f});
    x += content.width;
    if (right.width > 0.0f) x += gap;
    for (std::size_t i = 0; i < right.groups.size(); ++i) {
        out.groups.push_back(translate_group(right.groups[i], Vec2{x, 0.0f}));
        out.keys.push_back("R:" + (i < right.keys.size() ? right.keys[i] : std::string()));
    }
    x += right.width;

    out.width = x;
    out.height = std::max(content.height, std::max(left.height, right.height));
    out.depth = std::max(content.depth, std::max(left.depth, right.depth));
    return out;
}

// ---------------------------------------------------------------------------
// 原子的排版类别（决定间距）
// ---------------------------------------------------------------------------

enum class AtomClass { Ord, Op, Bin, Rel, Open, Close, Punct };

/// 函数名（正体，不斜）
const std::set<std::string>& function_names() {
    static const std::set<std::string> names = {
        "sin", "cos", "tan", "cot", "sec", "csc", "arcsin", "arccos", "arctan",
        "sinh", "cosh", "tanh", "log", "ln", "exp", "lim", "limsup", "liminf",
        "max", "min", "sup", "inf", "det", "dim", "ker", "deg", "gcd", "hom", "arg",
    };
    return names;
}

/// LaTeX 命令 → Unicode 码位
const std::map<std::string, char32_t>& command_table() {
    static const std::map<std::string, char32_t> table = {
        // 小写希腊字母
        {"alpha", 0x03B1},   {"beta", 0x03B2},    {"gamma", 0x03B3},  {"delta", 0x03B4},
        {"epsilon", 0x03B5}, {"zeta", 0x03B6},    {"eta", 0x03B7},    {"theta", 0x03B8},
        {"iota", 0x03B9},    {"kappa", 0x03BA},   {"lambda", 0x03BB}, {"mu", 0x03BC},
        {"nu", 0x03BD},      {"xi", 0x03BE},      {"omicron", 0x03BF}, {"pi", 0x03C0},
        {"rho", 0x03C1},     {"sigma", 0x03C3},   {"tau", 0x03C4},   {"upsilon", 0x03C5},
        {"phi", 0x03C6},     {"chi", 0x03C7},     {"psi", 0x03C8},    {"omega", 0x03C9},
        {"varphi", 0x03D5},  {"vartheta", 0x03D1},
        // 大写希腊字母
        {"Gamma", 0x0393},   {"Delta", 0x0394},   {"Theta", 0x0398},  {"Lambda", 0x039B},
        {"Xi", 0x039E},      {"Pi", 0x03A0},     {"Sigma", 0x03A3},  {"Upsilon", 0x03A5},
        {"Phi", 0x03A6},     {"Psi", 0x03A8},     {"Omega", 0x03A9},
        // 关系与算符
        {"times", 0x00D7},   {"div", 0x00F7},     {"pm", 0x00B1},     {"mp", 0x2213},
        {"cdot", 0x22C5},    {"leq", 0x2264},     {"geq", 0x2265},    {"neq", 0x2260},
        // LaTeX 常见别名（\le \ge \ne \mapsto …）
        {"le", 0x2264},      {"ge", 0x2265},      {"ne", 0x2260},
        {"lt", U'<'},        {"gt", U'>'},        {"gets", 0x2190},
        {"mapsto", 0x21A6},  {"longmapsto", 0x27FC},
        {"longrightarrow", 0x27F6}, {"longleftarrow", 0x27F5},
        {"longleftrightarrow", 0x27F7}, {"Longrightarrow", 0x27F9},
        {"Longleftarrow", 0x27F8}, {"Longleftrightarrow", 0x27FA},
        {"land", 0x2227},    {"lor", 0x2228},     {"mid", U'|'},      {"colon", U':'},
        {"approx", 0x2248},  {"equiv", 0x2261},   {"sim", 0x223C},    {"propto", 0x221D},
        {"infty", 0x221E},   {"emptyset", 0x2205},{"in", 0x2208},     {"notin", 0x2209},
        {"subset", 0x2282},  {"supset", 0x2283},  {"subseteq", 0x2286},{"supseteq", 0x2287},
        {"cup", 0x222A},     {"cap", 0x2229},    {"setminus", 0x2216},{"wedge", 0x2227},
        {"vee", 0x2228},     {"rightarrow", 0x2192},{"leftarrow", 0x2190},{"leftrightarrow", 0x2194},
        {"Rightarrow", 0x21D2},{"Leftarrow", 0x21D0},{"Leftrightarrow", 0x21D4},
        {"to", 0x2192},      {"implies", 0x21D2}, {"iff", 0x21D4},
        {"partial", 0x2202}, {"nabla", 0x2207},   {"forall", 0x2200}, {"exists", 0x2203},
        {"neg", 0x00AC},     {"lnot", 0x00AC},    {"perp", 0x22A5},    {"parallel", 0x2225},
        {"ll", 0x226A},      {"gg", 0x226B},      {"oplus", 0x2295},  {"otimes", 0x2297},
        {"ldots", 0x2026},   {"cdots", 0x22EF},   {"dots", 0x2026},   {"vdots", 0x22EE},
        {"ddots", 0x22F1},
        // 大算符（放在 Size1 字体里）
        {"sum", 0x2211},     {"prod", 0x220F},    {"int", 0x222B},    {"oint", 0x222E},
        {"bigcup", 0x22C3},  {"bigcap", 0x22C2},  {"coprod", 0x2210}, {"bigvee", 0x22C1},
        {"bigwedge", 0x22C0},
        // 杂项
        {"angle", 0x2220},   {"prime", 0x2032},   {"degree", 0x00B0}, {"star", 0x2217},
        {"bullet", 0x2219},  {"circ", 0x2218},   {"therefore", 0x2234},{"because", 0x2235},
        {"propto", 0x221D},
    };
    return table;
}

/// 在字体集合里找字形（按优先级回退）
/// 字体回退顺序表：
///   prefer = 0 主字体 / 1 数学斜体 / 2 Size1（大算符）/ 3 AMS（\mathbb 黑体）
///            4 Main-Bold（\mathbf）/ 5 Caligraphic（\mathcal）/ 6 Typewriter（\mathtt）
const int* font_order(int prefer) {
    static const int kOrder[7][7] = {
        {0, 3, 2, 1, 4, 5, 6},  // 主字体优先
        {1, 0, 3, 2, 4, 5, 6},  // 斜体优先
        {2, 3, 0, 1, 4, 5, 6},  // Size1 优先（求和 / 积分等大算符）
        {3, 0, 2, 1, 4, 5, 6},  // AMS 优先（黑板粗体）
        {4, 0, 3, 2, 1, 5, 6},  // 粗体优先
        {5, 0, 3, 2, 1, 4, 6},  // 花体优先
        {6, 0, 3, 2, 1, 4, 5},  // 等宽优先
    };
    return kOrder[std::clamp(prefer, 0, 6)];
}

/// 按回退顺序遍历全部字体（最后再试回退字体）
template <typename F>
void for_each_font(const FontSet& fonts, int prefer, F&& fn) {
    const std::shared_ptr<Font>* order[7] = {
        &fonts.main(),       &fonts.math_italic(), &fonts.size1(), &fonts.ams(),
        &fonts.bold(),       &fonts.caligraphic(), &fonts.typewriter()};
    const int* seq = font_order(prefer);
    for (int i = 0; i < 7; ++i) {
        const std::shared_ptr<Font>& f = *order[seq[i]];
        if (!f) continue;
        fn(*f);
    }
    // 回退字体：上面字体都没有的字符（比如中文）用它
    if (fonts.fallback()) fn(*fonts.fallback());
}

const GlyphOutline* find_glyph(const FontSet& fonts, char32_t cp, int prefer) {
    const GlyphOutline* found = nullptr;
    for_each_font(fonts, prefer, [&](const Font& f) {
        if (found) return;
        const GlyphOutline* g = f.glyph(cp);
        if (g && !g->contours.empty()) found = g;
    });
    return found;
}

/// 取字形的 advance（可能来自另一个字体）
float glyph_advance(const FontSet& fonts, char32_t cp, int prefer) {
    float adv = 0.0f;
    for_each_font(fonts, prefer, [&](const Font& f) {
        if (adv != 0.0f) return;
        const GlyphOutline* g = f.glyph(cp);
        if (g && !g->contours.empty()) adv = g->advance;
    });
    return adv;
}

/// 字符是否应该用数学斜体（变量）
bool is_variable(char32_t cp) {
    if (cp >= U'a' && cp <= U'z') return true;
    if (cp >= U'A' && cp <= U'Z') return true;
    if (cp >= 0x03B1 && cp <= 0x03C9) return true;  // 小写希腊
    return false;
}

// 前置声明（各布局函数互相递归调用）
struct Node;
Box layout_row(const FontSet& fonts, const Node& row, float size);
Box layout_script(const FontSet& fonts, const Node& node, float size);
Box layout_fraction(const FontSet& fonts, const Node& node, float size);
Box layout_radical(const FontSet& fonts, const Node& node, float size);
Box layout_matrix(const FontSet& fonts, const Node& node, float size);
Box layout_delimited(const FontSet& fonts, const Node& node, float size);
Box layout_accent(const FontSet& fonts, const Node& node, float size);
Box layout_binom(const FontSet& fonts, const Node& node, float size);
Box layout_brace(const FontSet& fonts, const Node& node, float size);
Box layout_xarrow(const FontSet& fonts, const Node& node, float size);

/// 排一个字符
Box layout_char(const FontSet& fonts, char32_t cp, float size, int prefer) {
    Box box;
    const GlyphOutline* g = find_glyph(fonts, cp, prefer);
    if (!g) {
        // 找不到就当空格
        box.width = 0.3f * size;
        return box;
    }
    ContourGroup group = scale_group({g->contours}, size);
    float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
    group_bounds(group, min_x, max_x, min_y, max_y);
    box.width = g->advance * size;
    box.height = max_y;
    box.depth = -min_y;
    push_group(box, std::move(group), glyph_key(cp, prefer));
    return box;
}

// ---------------------------------------------------------------------------
// LaTeX 子集解析
// ---------------------------------------------------------------------------

struct Node {
    enum class Kind {
        Row,
        Glyph,
        /// 上下标节点：children = {基底, 上标, 下标}（上标/下标可为空节点）
        Script,
        Frac,
        Radical,
        Space,
        /// \begin{...}...\end{...}：cells = rows×cols 个单元节点
        Matrix,
        /// \left<d> ... \right<d>：children = {内容}
        Delimited,
        /// \vec \hat \bar \overline \tilde \dot：children = {内容}
        Accent,
        /// \binom{n}{k}：children = {分子, 分母}
        Binom,
        /// \overbrace / \underbrace：children = {内容[, 标签]}
        Brace,
        /// \xrightarrow / \xleftarrow：children = {上方标签, 下方标签}
        XArrow
    } kind{Kind::Glyph};
    enum class AccentKind { Vec, Hat, Bar, Tilde, Dot } accent{AccentKind::Vec};
    char32_t cp{0};
    int prefer{0};                     ///< 字体偏好
    std::vector<Node> children;        ///< Row 的子项 / Script 的 base+sup+sub / Frac 的 num+den
    float spacing{0.0f};               ///< 该原子前要插入的间距（em）
    AtomClass cls{AtomClass::Ord};
    /// 显式标记"这里什么都没有"（如 Script 的空上标/空下标）
    bool empty{false};
    /// 大算符 / lim 类函数名：上下标排到正上正下（display limits）
    bool limits{false};
    /// Brace：上花括号 / 下花括号；是否带标签
    bool over{true};
    bool has_label{false};
    bool has_below{false};
    bool reverse{false};
    /// 多行环境每行右侧的编号文本（空表示不编号；如 "(1)" / "(*)"）
    std::vector<std::string> row_tags;
    // Matrix 环境
    std::string env;
    std::vector<Node> cells;
    int rows{0};
    int cols{0};
    // Delimited
    char32_t left_delim{0};
    char32_t right_delim{0};
};

/// 判断字符的排版类别
AtomClass classify(char32_t cp) {
    switch (cp) {
        case U'+': case U'-': case 0x2212: case 0x00B1: case 0x2213: case 0x00D7: case 0x00F7:
        case 0x22C5: case 0x2217:
            return AtomClass::Bin;
        case U'=': case U'<': case U'>': case 0x2264: case 0x2265: case 0x2260:
        case 0x2248: case 0x2261: case 0x223C: case 0x21D2: case 0x21D0:
        case 0x21D4: case 0x2192: case 0x2190: case 0x2194: case 0x221D:
            return AtomClass::Rel;
        case U'(': case U'[': case U'{':
            return AtomClass::Open;
        case U')': case U']': case U'}':
            return AtomClass::Close;
        case U',': case U';': case U':':
            return AtomClass::Punct;
        default:
            return AtomClass::Ord;
    }
}

// ---------------------------------------------------------------------------
// TeX 原子间距（TeXbook Chapter 18, Table 18-4）
//
// 间距是"两个相邻原子之间"的量，由左原子类别和右原子类别共同决定：
//   0 = 无空格
//   1 = 细空 thin space   = 3mu = 1/6 em
//   2 = 中空 medium space = 4mu = 2/9 em
//   3 = 粗空 thick space  = 5mu = 5/18 em
// ---------------------------------------------------------------------------

constexpr float kThinSpace = 1.0f / 6.0f;
constexpr float kMediumSpace = 2.0f / 9.0f;
constexpr float kThickSpace = 5.0f / 18.0f;

/// 两个相邻原子之间的间距（em）
float tex_space(AtomClass left, AtomClass right) {
    // 行 = 左原子，列 = 右原子，列序：Ord Op Bin Rel Open Close Punct
    static const int kTable[7][7] = {
        /* Ord   */ {0, 1, 2, 3, 0, 0, 0},
        /* Op    */ {1, 1, 0, 3, 0, 0, 0},
        /* Bin   */ {2, 2, 0, 0, 2, 0, 0},
        /* Rel   */ {3, 3, 0, 0, 3, 0, 0},
        /* Open  */ {0, 0, 0, 0, 0, 0, 0},
        /* Close */ {0, 1, 2, 3, 0, 0, 0},
        /* Punct */ {1, 1, 0, 1, 1, 1, 1},
    };
    const int code = kTable[static_cast<int>(left)][static_cast<int>(right)];
    switch (code) {
        case 1: return kThinSpace;
        case 2: return kMediumSpace;
        case 3: return kThickSpace;
        default: return 0.0f;
    }
}

/// Bin 原子的重分类：TeX 规定，列表首的 Bin，或紧跟在
/// Bin/Op/Rel/Open/Punct 之后的 Bin，都降级成 Ord（于是不再产生中空）。
void reclassify_bins(std::vector<AtomClass>& classes) {
    for (std::size_t i = 0; i < classes.size(); ++i) {
        if (classes[i] != AtomClass::Bin) continue;
        if (i == 0) {
            classes[i] = AtomClass::Ord;
            continue;
        }
        const AtomClass prev = classes[i - 1];
        if (prev == AtomClass::Bin || prev == AtomClass::Op || prev == AtomClass::Rel ||
            prev == AtomClass::Open || prev == AtomClass::Punct) {
            classes[i] = AtomClass::Ord;
        }
    }
}

/// 递归改一整个子树里所有字形的字体偏好（\mathrm / \mathbf 用）
void set_prefer(Node& node, int prefer) {
    node.prefer = prefer;
    for (Node& child : node.children) set_prefer(child, prefer);
}

// ---------------------------------------------------------------------------
// 多行环境行尾编号：\tag{...} / \tag*{...} / \nonumber / \notag
// ---------------------------------------------------------------------------

struct RowTagInfo {
    bool has_tag{false};
    bool suppressed{false};
    std::string text;
};

/// 跳过一对花括号，返回 '}' 之后的位置；inner 接收内部文本（不含外层括号）
std::size_t skip_braced_text(const std::string& s, std::size_t open, std::string& inner) {
    int depth = 1;
    std::size_t i = open + 1;
    inner.clear();
    while (i < s.size() && depth > 0) {
        const char c = s[i];
        if (c == '\\') {
            inner.push_back(c);
            ++i;
            if (i < s.size()) {
                inner.push_back(s[i]);
                ++i;
            }
            continue;
        }
        if (c == '{') {
            ++depth;
            if (depth > 1) inner.push_back(c);
            ++i;
            continue;
        }
        if (c == '}') {
            --depth;
            if (depth > 0) inner.push_back(c);
            ++i;
            continue;
        }
        inner.push_back(c);
        ++i;
    }
    return i;
}

std::string trim_copy(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\n' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

/// 从单元文本顶层剥离 \tag / \tag* / \nonumber / \notag / \label，
/// 并把编号信息汇总到 info（同行的多个单元共享同一个 info）。
void extract_row_tag_commands(std::string& text, RowTagInfo& info) {
    std::string out;
    out.reserve(text.size());
    int brace_depth = 0;
    std::size_t i = 0;
    auto boundary_at = [&](std::size_t p) {
        return p >= text.size() || !std::isalpha(static_cast<unsigned char>(text[p]));
    };
    while (i < text.size()) {
        const char c = text[i];
        if (c == '\\') {
            if (i + 1 < text.size() && !std::isalpha(static_cast<unsigned char>(text[i + 1]))) {
                // 转义字符（\{ \} \\ 等）原样保留，不参与括号深度与命令识别
                out.push_back(c);
                out.push_back(text[i + 1]);
                i += 2;
                continue;
            }
            const std::string_view tail(text.data() + i + 1, text.size() - i - 1);
            auto starts = [&](const char* cmd) {
                const std::size_t n = std::strlen(cmd);
                return tail.size() >= n && tail.compare(0, n, cmd) == 0 &&
                       boundary_at(i + 1 + n);
            };
            if (brace_depth == 0 && starts("tag")) {
                std::size_t j = i + 1 + 3;
                bool starred = false;
                if (j < text.size() && text[j] == '*') {
                    starred = true;
                    ++j;
                }
                while (j < text.size() && (text[j] == ' ' || text[j] == '\t' || text[j] == '\n' ||
                                           text[j] == '\r')) {
                    ++j;
                }
                if (j < text.size() && text[j] == '{') {
                    std::string inner;
                    const std::size_t end = skip_braced_text(text, j, inner);
                    inner = trim_copy(inner);
                    info.has_tag = true;
                    info.suppressed = false;
                    info.text = starred ? inner : ("(" + inner + ")");
                    i = end;
                    continue;
                }
            }
            if (brace_depth == 0 && (starts("nonumber") || starts("notag"))) {
                info.suppressed = true;
                i += 1 + (starts("nonumber") ? 8 : 5);
                continue;
            }
            if (brace_depth == 0 && starts("label")) {
                std::size_t j = i + 1 + 5;
                while (j < text.size() && (text[j] == ' ' || text[j] == '\t' || text[j] == '\n' ||
                                           text[j] == '\r')) {
                    ++j;
                }
                if (j < text.size() && text[j] == '{') {
                    std::string ignored;
                    i = skip_braced_text(text, j, ignored);
                    continue;
                }
            }
            out.push_back(c);
            ++i;
            continue;
        }
        if (c == '{') ++brace_depth;
        else if (c == '}' && brace_depth > 0) --brace_depth;
        out.push_back(c);
        ++i;
    }
    text.swap(out);
}

bool env_auto_numbered(const std::string& env) {
    return env == "aligned" || env == "align" || env == "gather" || env == "gathered" ||
           env == "split" || env == "eqnarray" || env == "equation" || env == "multline";
}

bool env_accepts_tags(const std::string& env) {
    return env_auto_numbered(env) || env == "align*" || env == "gather*" ||
           env == "eqnarray*" || env == "multline*" || env == "flalign" ||
           env == "flalign*";
}

class LatexParser {
public:
    explicit LatexParser(const std::string& src) : src_(src) {}

    Node parse() { return parse_list(false); }

private:
    const std::string& src_;
    std::size_t pos_{0};

    bool eof() const { return pos_ >= src_.size(); }
    char peek() const { return pos_ < src_.size() ? src_[pos_] : '\0'; }

    void skip_space() {
        while (pos_ < src_.size() && (src_[pos_] == ' ' || src_[pos_] == '\t' ||
                                      src_[pos_] == '\n' || src_[pos_] == '\r')) {
            ++pos_;
        }
    }

    /// 当前位置是不是 \right（后面必须接非字母，免得把 \rightarrow 当成 \right）
    bool at_right() const {
        if (src_.compare(pos_, 6, "\\right") != 0) return false;
        return pos_ + 6 >= src_.size() ||
               !std::isalpha(static_cast<unsigned char>(src_[pos_ + 6]));
    }

    /// 解析一段列表，直到 '}' 或结尾；stop_at_right = true 时遇到 \right 就停
    /// （内容留给调用方，调用方自己吃掉 \right）
    Node parse_list(bool in_group, bool stop_at_right = false) {
        Node row;
        row.kind = Node::Kind::Row;
        while (true) {
            skip_space();
            if (eof()) break;
            if (stop_at_right && at_right()) break;
            const char c = peek();
            if (c == '}') {
                if (in_group) break;  // 由调用方吃掉 '}'
                ++pos_;
                continue;
            }
            if (c == '^' || c == '_') {
                ++pos_;
                Node script = parse_script();

                // 基底：取上一个原子。
                // 若上一个已经是 Script 节点（x_a^b 的情况），复用它的基底，
                // 否则会把 a^b 串成嵌套，下标跑到上标后面。
                //
                // 注意：这里不能先 pop_back 再拿指针 —— 那会让 target 变成悬垂指针。
                const std::size_t last_idx = row.children.size() - 1;
                const bool has_last = !row.children.empty();
                const bool last_is_script =
                    has_last && row.children[last_idx].kind == Node::Kind::Script;

                if (last_is_script) {
                    // 已有 Script：补上另一侧（就地修改，不动容器）
                    Node& target = row.children[last_idx];
                    if (c == '^') {
                        target.children[1] = script;  // 上标
                    } else {
                        target.children[2] = script;  // 下标
                    }
                } else {
                    Node base;
                    if (has_last) {
                        base = row.children.back();
                        row.children.pop_back();
                    }
                    Node wrap;
                    wrap.kind = Node::Kind::Script;
                    wrap.children.push_back(base);       // 基底
                    // 上下标不改变原子的类别：\sum_{i=1}^n 仍然是大算符(Op)
                    wrap.cls = base.cls;
                    Node empty_sup;                      // 上标（可空）
                    Node empty_sub;                      // 下标（可空）
                    empty_sup.empty = true;
                    empty_sub.empty = true;
                    wrap.children.push_back(empty_sup);
                    wrap.children.push_back(empty_sub);
                    if (c == '^') {
                        wrap.children[1] = script;
                    } else {
                        wrap.children[2] = script;
                    }
                    row.children.push_back(wrap);
                }
                continue;
            }

            Node atom = parse_atom();
            if (atom.kind == Node::Kind::Space) {
                row.children.push_back(atom);
                continue;
            }
            row.children.push_back(atom);
        }
        return row;
    }

    /// 上下标的参数：{...} 或单个原子
    Node parse_script() {
        skip_space();
        if (!eof() && peek() == '{') {
            ++pos_;
            Node inner = parse_list(true);
            if (!eof() && peek() == '}') ++pos_;
            // 空组 {} → 标记为空
            if (inner.children.empty()) inner.empty = true;
            return inner;
        }
        return parse_atom();
    }

    Node parse_atom() {
        skip_space();
        Node node;
        if (eof()) {
            node.kind = Node::Kind::Space;
            return node;
        }
        const char c = peek();
        if (c == '{') {
            ++pos_;
            Node inner = parse_list(true);
            if (!eof() && peek() == '}') ++pos_;
            return inner;
        }
        if (c == '}') {
            ++pos_;
            node.kind = Node::Kind::Space;
            return node;
        }
        if (c == '\\') {
            return parse_command();
        }
        if (c == ' ') {
            ++pos_;
            node.kind = Node::Kind::Space;
            node.spacing = 0.33f;
            return node;
        }
        // UTF-8 多字节字符
        auto cp = next_codepoint();
        // 数学排版里的 "-" 是减号 U+2212（ASCII 连字符又短又低，不是减号）
        if (cp == U'-') cp = 0x2212;
        node.kind = Node::Kind::Glyph;
        node.cp = cp;
        node.prefer = is_variable(cp) ? 1 : 0;
        node.cls = classify(cp);
        return node;
    }

    Node parse_command() {
        ++pos_;  // 吃掉反斜杠
        Node node;
        if (eof()) {
            node.kind = Node::Kind::Space;
            return node;
        }
        // 单字符命令：\{ \} \% \, \: \; \! \\ 之类
        if (!std::isalpha(static_cast<unsigned char>(peek()))) {
            const auto cp = next_codepoint();
            if (cp == U',' || cp == U':' || cp == U';' || cp == U' ' || cp == U'\\' ||
                cp == U'!') {
                // \, = 3mu(1/6em)  \: = 4mu(2/9em)  \; = 5mu(5/18em)
                // \  = 0.33em（控制空格）  \\ = 环境外忽略  \! = 负细空（忽略）
                node.kind = Node::Kind::Space;
                node.spacing = (cp == U',')   ? kThinSpace
                               : (cp == U':') ? kMediumSpace
                               : (cp == U';') ? kThickSpace
                               : (cp == U' ') ? 0.33f
                                              : 0.0f;
                return node;
            }
            node.kind = Node::Kind::Glyph;
            node.cp = cp;
            node.prefer = 0;
            node.cls = classify(cp);
            return node;
        }

        std::string name;
        while (!eof() && std::isalpha(static_cast<unsigned char>(peek()))) {
            name.push_back(src_[pos_++]);
        }

        // ---- 间距命令 ----
        if (name == "quad") {
            node.kind = Node::Kind::Space;
            node.spacing = 1.0f;
            return node;
        }
        if (name == "qquad") {
            node.kind = Node::Kind::Space;
            node.spacing = 2.0f;
            return node;
        }
        if (name == "displaystyle" || name == "textstyle" || name == "scriptstyle" ||
            name == "limits" || name == "nolimits") {
            node.kind = Node::Kind::Space;
            node.spacing = 0.0f;
            return node;
        }

        // ---- 分数 / 二项式系数 / 根号 ----
        if (name == "frac" || name == "dfrac" || name == "tfrac") {
            node.kind = Node::Kind::Frac;
            node.children.push_back(parse_script());
            node.children.push_back(parse_script());
            return node;
        }
        if (name == "binom" || name == "dbinom" || name == "tbinom") {
            node.kind = Node::Kind::Binom;
            node.children.push_back(parse_script());
            node.children.push_back(parse_script());
            node.cls = AtomClass::Ord;
            return node;
        }
        if (name == "sqrt") {
            node.kind = Node::Kind::Radical;
            skip_space();
            if (!eof() && peek() == '[') {
                // \sqrt[n]{x}：可选根指数，扫描到同层的 ']' 后用子解析器排
                ++pos_;
                const std::size_t start = pos_;
                int depth = 0;
                while (!eof()) {
                    const char c = src_[pos_];
                    if (c == '{') {
                        ++depth;
                    } else if (c == '}') {
                        if (depth > 0) --depth;
                    } else if (c == ']' && depth == 0) {
                        break;
                    }
                    ++pos_;
                }
                std::string content = src_.substr(start, pos_ - start);
                if (!eof() && peek() == ']') ++pos_;
                LatexParser sub(content);
                node.children.push_back(sub.parse());  // children[0] = 根指数
            } else {
                Node no_index;
                no_index.kind = Node::Kind::Space;
                no_index.empty = true;
                node.children.push_back(no_index);
            }
            node.children.push_back(parse_script());  // children[1] = 被开方数
            return node;
        }

        // ---- 普通文字：保留空格、正体（\text{...}）----
        if (name == "text" || name == "textrm" || name == "mbox") {
            return parse_text_arg();
        }

        // ---- 重音 ----
        if (name == "vec" || name == "overrightarrow") {
            node.kind = Node::Kind::Accent;
            node.accent = Node::AccentKind::Vec;
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            return node;
        }
        if (name == "hat" || name == "widehat") {
            node.kind = Node::Kind::Accent;
            node.accent = Node::AccentKind::Hat;
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            return node;
        }
        if (name == "bar" || name == "overline") {
            node.kind = Node::Kind::Accent;
            node.accent = Node::AccentKind::Bar;
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            return node;
        }
        if (name == "tilde" || name == "widetilde") {
            node.kind = Node::Kind::Accent;
            node.accent = Node::AccentKind::Tilde;
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            return node;
        }
        if (name == "dot") {
            node.kind = Node::Kind::Accent;
            node.accent = Node::AccentKind::Dot;
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            return node;
        }

        // ---- \overbrace / \underbrace / \substack / \xrightarrow ----
        if (name == "overbrace" || name == "underbrace") {
            node.kind = Node::Kind::Brace;
            node.over = (name == "overbrace");
            node.cls = AtomClass::Ord;
            node.children.push_back(parse_script());
            skip_space();
            if (!eof() && ((node.over && peek() == '^') || (!node.over && peek() == '_'))) {
                ++pos_;
                node.children.push_back(parse_script());
                node.has_label = true;
            }
            return node;
        }
        if (name == "substack") {
            skip_space();
            std::string content;
            if (!eof() && peek() == '{') {
                ++pos_;
                int depth = 1;
                while (!eof()) {
                    const char ch = src_[pos_++];
                    if (ch == '{') ++depth;
                    else if (ch == '}') {
                        if (--depth == 0) break;
                    }
                    if (depth > 0) content.push_back(ch);
                }
            }
            // 注意：LatexParser 保存的是 const std::string&，这里必须先落到局部变量，
            // 不能把临时拼接串直接传进去（否则 parse 时引用已悬垂，排版结果为空）。
            const std::string wrapped = "\\begin{matrix}" + content + "\\end{matrix}";
            LatexParser sub(wrapped);
            Node m = sub.parse();
            if (m.kind == Node::Kind::Matrix) m.env = "substack";
            return m;
        }
        if (name == "xrightarrow" || name == "xleftarrow") {
            node.kind = Node::Kind::XArrow;
            node.reverse = (name == "xleftarrow");
            node.cls = AtomClass::Rel;
            skip_space();
            Node below;
            below.kind = Node::Kind::Space;
            below.empty = true;
            if (!eof() && peek() == '[') {
                ++pos_;
                std::string content;
                int depth = 0;
                while (!eof()) {
                    const char ch = src_[pos_++];
                    if (ch == '[') ++depth;
                    else if (ch == ']') {
                        if (depth == 0) break;
                        --depth;
                    }
                    if (!(ch == ']' && depth == 0)) content.push_back(ch);
                }
                LatexParser sub(content);
                below = sub.parse();
                node.has_below = true;
            }
            Node above;
            above.kind = Node::Kind::Space;
            above.empty = true;
            skip_space();
            if (!eof() && peek() == '{') {
                above = parse_script();
                node.has_label = true;
            } else if (!eof() && peek() != ']' && peek() != '}') {
                above = parse_atom();
                node.has_label = true;
            }
            node.children.push_back(above);
            node.children.push_back(below);
            return node;
        }
        if (name == "tag") {
            skip_space();
            if (!eof() && peek() == '{') {
                ++pos_;
                int depth = 1;
                while (!eof()) {
                    const char ch = src_[pos_++];
                    if (ch == '{') ++depth;
                    else if (ch == '}' && --depth == 0) break;
                }
            }
            node.kind = Node::Kind::Space;
            return node;
        }
        if (name == "nonumber" || name == "notag") {
            node.kind = Node::Kind::Space;
            return node;
        }

        // ---- 字体切换 ----
        // \mathbb → AMS 黑板粗体（KaTeX_AMS，R 等大写字母是双线体）
        // \mathbf → Main-Bold；\mathcal → Caligraphic 花体；\mathtt → Typewriter 等宽
        // \mathrm / \operatorname → 主字体正体；\mathit → 数学斜体
        if (name == "mathbb" || name == "mathbf" || name == "mathrm" || name == "mathit" ||
            name == "mathcal" || name == "mathtt" || name == "operatorname") {
            int prefer = 0;
            if (name == "mathit") {
                prefer = 1;
            } else if (name == "mathbb") {
                prefer = 3;  // AMS：双线黑板体
            } else if (name == "mathbf") {
                prefer = 4;  // Main-Bold
            } else if (name == "mathcal") {
                prefer = 5;  // Caligraphic
            } else if (name == "mathtt") {
                prefer = 6;  // Typewriter
            }
            Node inner = parse_script();
            set_prefer(inner, prefer);
            if (name == "operatorname") {
                inner.cls = AtomClass::Op;  // 和 \sin 一样是算符原子
                inner.limits = false;
            }
            return inner;
        }

        // ---- \left <定界符> ... \right <定界符> ----
        if (name == "left") {
            const char32_t l = read_delim();
            Node body = parse_list(false, true);
            char32_t r = 0;
            if (at_right()) {
                pos_ += 6;  // 吃掉 \right
                r = read_delim();
            }
            node.kind = Node::Kind::Delimited;
            node.left_delim = l;
            node.right_delim = r;
            node.cls = AtomClass::Ord;
            node.children.push_back(std::move(body));
            return node;
        }
        if (name == "right") {
            // 没有配对的 \right：当普通定界符字符排
            const char32_t cp = read_delim();
            node.kind = Node::Kind::Glyph;
            node.cp = cp;
            node.prefer = 0;
            node.cls = classify(cp);
            return node;
        }

        // ---- 矩阵 / 分段函数等环境 ----
        if (name == "begin") return parse_environment();
        if (name == "end") {
            // 孤立的 \end{...}：跳过参数
            skip_space();
            if (!eof() && peek() == '{') {
                while (!eof() && src_[pos_] != '}') ++pos_;
                if (!eof()) ++pos_;
            }
            node.kind = Node::Kind::Space;
            return node;
        }

        // ---- 函数名（正体，不斜）----
        if (function_names().count(name) > 0) {
            Node row;
            row.kind = Node::Kind::Row;
            // 函数名是 Op 原子：\sin x 之间才有细空（否则会挤成 "sinx"）
            row.cls = AtomClass::Op;
            for (char ch : name) {
                Node g;
                g.kind = Node::Kind::Glyph;
                g.cp = static_cast<char32_t>(ch);
                g.prefer = 0;
                g.cls = AtomClass::Ord;
                row.children.push_back(g);
            }
            // \lim_{x \to 0} 之类：上下标排在正上 / 正下
            if (name == "lim" || name == "limsup" || name == "liminf" || name == "max" ||
                name == "min" || name == "sup" || name == "inf" || name == "det" ||
                name == "gcd") {
                row.limits = true;
            }
            return row;
        }

        // ---- 符号表 ----
        const auto& table = command_table();
        auto it = table.find(name);
        if (it != table.end()) {
            node.kind = Node::Kind::Glyph;
            node.cp = it->second;
            node.prefer = (name == "sum" || name == "prod" || name == "int" ||
                           name == "oint" || name == "bigcup" || name == "bigcap" ||
                           name == "coprod" || name == "bigvee" || name == "bigwedge")
                              ? 2
                              : (is_variable(it->second) ? 1 : 0);
            node.cls = classify(it->second);
            if (node.prefer == 2) node.cls = AtomClass::Op;
            // 大算符：\sum \prod … 的上下标排在正上正下；
            // \int \oint 例外（TeX 默认 nolimits，上下标在右侧）
            node.limits = node.prefer == 2 && name != "int" && name != "oint";
            return node;
        }

        node.kind = Node::Kind::Space;
        return node;
    }

    /// 读 \left / \right 后面的定界符，返回 Unicode 码位（'.' 表示空定界符）
    char32_t read_delim() {
        skip_space();
        if (eof()) return U'.';
        if (peek() == '\\') {
            ++pos_;
            if (eof()) return U'.';
            if (!std::isalpha(static_cast<unsigned char>(peek()))) {
                const char32_t cp = next_codepoint();
                switch (cp) {
                    case U'{': return U'{';
                    case U'}': return U'}';
                    case U'|': return 0x2016;  // \| 双竖线
                    case U'\\': return U'.';
                    default: return cp;
                }
            }
            std::string name;
            while (!eof() && std::isalpha(static_cast<unsigned char>(peek()))) {
                name.push_back(src_[pos_++]);
            }
            static const std::map<std::string, char32_t> kDelims = {
                {"lbrace", U'{'},        {"rbrace", U'}'},
                {"lbrack", U'['},        {"rbrack", U']'},
                {"langle", 0x27E8},      {"rangle", 0x27E9},
                {"lvert", U'|'},         {"rvert", U'|'},      {"vert", U'|'},
                {"lVert", 0x2016},       {"rVert", 0x2016},    {"Vert", 0x2016},
                {"lfloor", 0x230A},      {"rfloor", 0x230B},
                {"lceil", 0x2308},       {"rceil", 0x2309},
                {"lgroup", 0x27EE},      {"rgroup", 0x27EF},
                {"backslash", U'\\'},    {"slash", U'/'},
                {"uparrow", 0x2191},     {"downarrow", 0x2193},
                {"updownarrow", 0x2195}, {"Uparrow", 0x21D1},
                {"Downarrow", 0x21D3},   {"Updownarrow", 0x21D5},
            };
            const auto it = kDelims.find(name);
            return it != kDelims.end() ? it->second : U'.';
        }
        return next_codepoint();
    }

    /// \text{...} 的参数：原样保留空格，全部用正体（主字体）排
    Node parse_text_arg() {
        skip_space();
        if (eof() || peek() != '{') return parse_atom();
        ++pos_;  // 吃掉 '{'
        Node row;
        row.kind = Node::Kind::Row;
        row.cls = AtomClass::Ord;
        int depth = 1;
        while (!eof()) {
            const char c = src_[pos_];
            if (c == '{') {
                ++depth;
                ++pos_;
                continue;
            }
            if (c == '}') {
                --depth;
                ++pos_;
                if (depth == 0) break;
                continue;
            }
            if (c == '\\') {
                ++pos_;
                if (!eof()) {
                    const char c2 = src_[pos_];
                    if (c2 == ' ' || c2 == ',') {
                        Node sp;
                        sp.kind = Node::Kind::Space;
                        sp.spacing = 0.33f;
                        row.children.push_back(sp);
                        ++pos_;
                    } else if (c2 == '\\' || c2 == '{' || c2 == '}' || c2 == '%' ||
                               c2 == '$' || c2 == '&' || c2 == '#') {
                        Node g;
                        g.kind = Node::Kind::Glyph;
                        g.cp = static_cast<char32_t>(c2);
                        g.prefer = 0;
                        g.cls = AtomClass::Ord;
                        row.children.push_back(g);
                        ++pos_;
                    }
                    // 其它命令：吞掉反斜杠，后面的字母按普通字符排
                }
                continue;
            }
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '~') {
                ++pos_;
                if (!row.children.empty() && row.children.back().kind == Node::Kind::Space) continue;
                Node sp;
                sp.kind = Node::Kind::Space;
                sp.spacing = 0.33f;
                row.children.push_back(sp);
                continue;
            }
            Node g;
            g.kind = Node::Kind::Glyph;
            g.cp = next_codepoint();
            g.prefer = 0;
            g.cls = AtomClass::Ord;
            row.children.push_back(g);
        }
        return row;
    }

    /// \begin{env} ... \end{env}
    Node parse_environment() {
        Node node;
        node.kind = Node::Kind::Matrix;
        skip_space();
        if (eof() || peek() != '{') {
            node.kind = Node::Kind::Space;
            return node;
        }
        ++pos_;
        std::string env;
        while (!eof() && peek() != '}') env.push_back(src_[pos_++]);
        if (!eof()) ++pos_;  // '}'

        // 找配对的 \end{env}（允许嵌套 \begin...\end）
        const std::size_t start = pos_;
        std::size_t i = pos_;
        int depth = 1;
        std::string content;
        bool found = false;
        while (i < src_.size()) {
            if (src_[i] != '\\') {
                ++i;
                continue;
            }
            if (src_.compare(i, 7, "\\begin{") == 0) {
                ++depth;
                i += 7;
                continue;
            }
            if (src_.compare(i, 5, "\\end{") == 0) {
                std::size_t j = i + 5;
                std::string other;
                while (j < src_.size() && src_[j] != '}') other.push_back(src_[j++]);
                if (j < src_.size()) ++j;  // '}'
                if (depth == 1) {
                    if (other == env) {
                        content = src_.substr(start, i - start);
                        pos_ = j;
                        found = true;
                        break;
                    }
                } else {
                    --depth;
                }
                i = j;
                continue;
            }
            i += 2;  // 跳过转义字符
        }
        if (!found) {
            content = src_.substr(start);
            pos_ = src_.size();
        }

        // 按顶层 `\\`（换行）与 `&`（分列）切分单元
        std::vector<std::vector<std::string>> raw(1);
        raw.back().push_back("");
        int brace = 0, nested = 0;
        for (std::size_t k = 0; k < content.size();) {
            const char c = content[k];
            if (c == '\\') {
                if (k + 1 < content.size() && content[k + 1] == '\\' && brace == 0 &&
                    nested == 0) {
                    raw.push_back({});
                    raw.back().push_back("");
                    k += 2;
                    continue;
                }
                if (content.compare(k, 7, "\\begin{") == 0) {
                    ++nested;
                    raw.back().back().append(content, k, 7);
                    k += 7;
                    continue;
                }
                if (content.compare(k, 5, "\\end{") == 0) {
                    if (nested > 0) --nested;
                    raw.back().back().append(content, k, 5);
                    k += 5;
                    continue;
                }
                raw.back().back().push_back(c);
                if (k + 1 < content.size()) raw.back().back().push_back(content[k + 1]);
                k += 2;
                continue;
            }
            if (c == '&' && brace == 0 && nested == 0) {
                raw.back().push_back("");
                ++k;
                continue;
            }
            if (c == '{') {
                ++brace;
            } else if (c == '}') {
                if (brace > 0) --brace;
            }
            raw.back().back().push_back(c);
            ++k;
        }
        // 末尾的空行（尾随 `\\`）与整行空白去掉
        auto is_blank_row = [](const std::vector<std::string>& r) {
            for (const std::string& s : r) {
                for (char ch : s) {
                    if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') return false;
                }
            }
            return true;
        };
        while (raw.size() > 1 && is_blank_row(raw.back())) raw.pop_back();

        node.env = env;
        node.rows = static_cast<int>(raw.size());
        node.cols = 1;
        for (const auto& r : raw) node.cols = std::max(node.cols, static_cast<int>(r.size()));

        // 行尾编号：先剥离并记录 \tag / \nonumber / \notag，再排单元格
        node.row_tags.assign(static_cast<std::size_t>(node.rows), std::string());
        if (env_accepts_tags(env)) {
            std::vector<RowTagInfo> info(static_cast<std::size_t>(node.rows));
            for (int r = 0; r < node.rows; ++r) {
                auto& cells = raw[static_cast<std::size_t>(r)];
                for (std::string& cell : cells) extract_row_tag_commands(cell, info[static_cast<std::size_t>(r)]);
            }
            int next_number = 1;
            for (int r = 0; r < node.rows; ++r) {
                const RowTagInfo& ri = info[static_cast<std::size_t>(r)];
                if (ri.has_tag) {
                    node.row_tags[static_cast<std::size_t>(r)] = ri.text;
                } else if (env_auto_numbered(env) && !ri.suppressed) {
                    node.row_tags[static_cast<std::size_t>(r)] =
                        "(" + std::to_string(next_number++) + ")";
                }
            }
        }

        node.cells.reserve(static_cast<std::size_t>(node.rows) *
                           static_cast<std::size_t>(node.cols));
        for (int r = 0; r < node.rows; ++r) {
            for (int c = 0; c < node.cols; ++c) {
                const std::string cell =
                    (c < static_cast<int>(raw[static_cast<std::size_t>(r)].size()))
                        ? raw[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]
                        : std::string();
                LatexParser sub(cell);
                node.cells.push_back(sub.parse());
            }
        }
        return node;
    }

    /// 取下一个 Unicode 码位（处理 UTF-8 多字节）
    char32_t next_codepoint() {
        const auto c0 = static_cast<unsigned char>(src_[pos_]);
        std::size_t extra = 0;
        char32_t cp = c0;
        if (c0 < 0x80) {
            extra = 0;
        } else if ((c0 & 0xE0) == 0xC0) {
            cp = c0 & 0x1Fu;
            extra = 1;
        } else if ((c0 & 0xF0) == 0xE0) {
            cp = c0 & 0x0Fu;
            extra = 2;
        } else {
            cp = c0 & 0x07u;
            extra = 3;
        }
        ++pos_;
        for (std::size_t i = 0; i < extra && pos_ < src_.size(); ++i) {
            const auto cc = static_cast<unsigned char>(src_[pos_++]);
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        return cp;
    }
};

// ---------------------------------------------------------------------------
// 布局
// ---------------------------------------------------------------------------

/// 把一个节点排成盒
Box layout_node(const FontSet& fonts, const Node& node, float size) {
    switch (node.kind) {
        case Node::Kind::Space: {
            Box b;
            b.width = node.spacing * size;
            return b;
        }
        case Node::Kind::Glyph:
            return layout_char(fonts, node.cp, size, node.prefer);
        case Node::Kind::Row:
            return layout_row(fonts, node, size);
        case Node::Kind::Script:
            return layout_script(fonts, node, size);
        case Node::Kind::Frac:
            return layout_fraction(fonts, node, size);
        case Node::Kind::Radical:
            return layout_radical(fonts, node, size);
        case Node::Kind::Matrix:
            return layout_matrix(fonts, node, size);
        case Node::Kind::Delimited:
            return layout_delimited(fonts, node, size);
        case Node::Kind::Accent:
            return layout_accent(fonts, node, size);
        case Node::Kind::Binom:
            return layout_binom(fonts, node, size);
        case Node::Kind::Brace:
            return layout_brace(fonts, node, size);
        case Node::Kind::XArrow:
            return layout_xarrow(fonts, node, size);
    }
    return {};
}

/// 横向排版一串节点（带间距）
Box layout_row(const FontSet& fonts, const Node& row, float size) {
    Box out;
    float x = 0.0f;

    // 先算每个原子类别，再决定间距（TeX 规则：间距取决于左右两个原子）
    std::vector<AtomClass> classes;
    classes.reserve(row.children.size());
    for (const Node& child : row.children) {
        AtomClass c = child.cls;
        if (child.kind == Node::Kind::Row && child.cls != AtomClass::Op) {
            // 用第一个非空格子项的类别（函数名的 Row 自己就是 Op，保留）
            c = AtomClass::Ord;
            for (const Node& g : child.children) {
                if (g.kind != Node::Kind::Space) {
                    c = g.cls;
                    break;
                }
            }
        }
        classes.push_back(c);
    }

    // Bin 重分类：列表开头的 "-" 不再当二元运算符（否则 "-b" 会多出空格）
    reclassify_bins(classes);

    for (std::size_t i = 0; i < row.children.size(); ++i) {
        const Node& child = row.children[i];
        const AtomClass cls = classes[i];

        // 间距属于"左原子 → 当前原子"这一段边界
        float space_before = 0.0f;
        if (i > 0) space_before = tex_space(classes[i - 1], cls);

        x += space_before * size;

        Box b = layout_node(fonts, child, size);
        append_shifted(out, b, Vec2{x, 0.0f});
        x += b.width;
        out.height = std::max(out.height, b.height);
        out.depth = std::max(out.depth, b.depth);
    }

    out.width = x;
    return out;
}

/// 上下标
///
/// children = {基底, 上标, 下标}；上标/下标是空节点表示没有。
/// 两者同时存在时，上标在右上、下标在右下，都不占据对方的横向位置。
Box layout_script(const FontSet& fonts, const Node& node, float size) {
    const Node& base_node = node.children[0];
    const Node& sup_node = node.children[1];
    const Node& sub_node = node.children[2];

    Box base = layout_node(fonts, base_node, size);
    const float script_size = size * 0.7f;

    const bool has_sup = !sup_node.empty;
    const bool has_sub = !sub_node.empty;

    Box out;
    out.groups = base.groups;
    out.keys = base.keys;
    out.width = base.width;
    out.height = base.height;
    out.depth = base.depth;

    // 基底本身是空的（例如只有上标没有主体）→ 整体当作空
    if (base.groups.empty()) return out;

    // ---- display limits：\sum / \prod / \lim 等，上下标排在正上 / 正下 ----
    if (base_node.limits) {
        Box sup_box;
        Box sub_box;
        if (has_sup) sup_box = layout_node(fonts, sup_node, script_size);
        if (has_sub) sub_box = layout_node(fonts, sub_node, script_size);
        const float gap_up = 0.14f * size;
        const float gap_dn = 0.12f * size;
        float w = base.width;
        if (has_sup) w = std::max(w, sup_box.width);
        if (has_sub) w = std::max(w, sub_box.width);

        Box lim;
        lim.width = w;
        lim.height = base.height;
        lim.depth = base.depth;
        const float bx = (w - base.width) * 0.5f;
        append_shifted(lim, base, Vec2{bx, 0.0f});
        if (has_sup) {
            const float sx = (w - sup_box.width) * 0.5f;
            const float dy = base.height + gap_up + sup_box.depth;
            append_shifted(lim, sup_box, Vec2{sx, dy});
            lim.height = std::max(lim.height, base.height + gap_up + sup_box.depth + sup_box.height);
        }
        if (has_sub) {
            const float sx = (w - sub_box.width) * 0.5f;
            const float dy = -(base.depth + gap_dn + sub_box.height);
            append_shifted(lim, sub_box, Vec2{sx, dy});
            lim.depth = std::max(lim.depth, base.depth + gap_dn + sub_box.height + sub_box.depth);
        }
        return lim;
    }

    // 斜体修正：f / j 这类斜体字母顶部会探出 advance，上标（下标）要再往右让一点，
    // 否则 2 会压到 f 的钩上。正体字母没有探出（overhang ≤ 0）→ 保持原来的 0.04em。
    float overhang = 0.0f;
    {
        float bx0 = 0.0f, bx1 = 0.0f, by0 = 0.0f, by1 = 0.0f;
        if (ink_bounds(base.groups, bx0, bx1, by0, by1)) overhang = bx1 - base.width;
    }
    const float dx = base.width + std::max(0.04f * size, overhang + 0.02f * size);

    if (has_sup) {
        Box sup = layout_node(fonts, sup_node, script_size);
        // 上标抬到基线之上
        const float dy = std::max(base.height - 0.30f * sup.height, 0.42f * base.height);
        append_shifted(out, sup, Vec2{dx, dy});
        out.width = dx + sup.width;
        for (const auto& g : out.groups) {
            float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
            group_bounds(g, min_x, max_x, min_y, max_y);
            out.height = std::max(out.height, max_y);
        }
    }

    if (has_sub) {
        Box sub = layout_node(fonts, sub_node, script_size);
        // 下标压到基线之下
        const float dy = -std::max(base.depth + 0.15f * sub.height, 0.18f * base.height);
        // 上下标都有时，下标从基底末尾起排（上标不影响它的位置）
        append_shifted(out, sub, Vec2{dx, dy});
        out.width = std::max(out.width, dx + sub.width);
        for (const auto& g : out.groups) {
            float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
            group_bounds(g, min_x, max_x, min_y, max_y);
            out.depth = std::max(out.depth, -min_y);
        }
    }

    return out;
}

/// 分数
Box layout_fraction(const FontSet& fonts, const Node& node, float size) {
    const float num_size = size * 0.8f;
    const float den_size = size * 0.8f;
    Box num = layout_node(fonts, node.children[0], num_size);
    Box den = layout_node(fonts, node.children[1], den_size);

    const float axis = 0.25f * size;      // 数学轴高度
    const float rule = 0.045f * size;     // 分数线粗细
    const float pad = 0.12f * size;       // 左右留白
    const float clear = 0.10f * size;     // 分子/分母与分数线之间的净空

    const float num_shift = axis + rule * 0.5f + clear + num.depth;
    // 分母基线要落在轴线下方：den_shift = 轴线 - 半个分数线 - 净空 - 分母自身高度
    const float den_shift = axis - rule * 0.5f - clear - den.height;

    const float inner = std::max(num.width, den.width);
    const float offset = (inner - num.width) * 0.5f;
    const float offset_den = (inner - den.width) * 0.5f;

    Box out;
    append_shifted(out, num, Vec2{pad + offset, num_shift});
    // 分数线：放在分子与分母之间，Write 逐组显出时阅读顺序更自然
    push_group(out, make_bar(pad, axis - rule * 0.5f, pad + inner, axis + rule * 0.5f), "bar:frac");
    append_shifted(out, den, Vec2{pad + offset_den, den_shift});

    out.width = inner + pad * 2.0f;
    out.height = num_shift + num.height;
    // 分母墨迹的最低点 = den_shift − den.depth（注意不是 den 盒的顶）
    out.depth = std::max(0.0f, -den_shift + den.depth);
    return out;
}

/// 根号
///
/// 做法：根号本体用 Size1 字体里的 U+221A 字形（自带勾和斜杠），
/// 横杠自己画一条细长矩形，压在被开方数的**上方**。
/// 注意不能把横杠和字形放进同一组轮廓 —— 同组走 even-odd，
/// 会被当成孔洞挖掉（之前横杠盖住内容就是这个原因）。
Box layout_radical(const FontSet& fonts, const Node& node, float size) {
    // children = {根指数（可空）, 被开方数}（老的单子节点也兼容）
    const Node* idx_node = nullptr;
    const Node* body_node = nullptr;
    if (node.children.size() >= 2) {
        idx_node = &node.children[0];
        body_node = &node.children[1];
    } else if (!node.children.empty()) {
        body_node = &node.children[0];
    }
    Box body;
    if (body_node) body = layout_node(fonts, *body_node, size);
    const bool has_idx = idx_node != nullptr && !idx_node->empty && idx_node->kind != Node::Kind::Space;
    Box idx;
    if (has_idx) idx = layout_node(fonts, *idx_node, size * 0.55f);

    const float gap = 0.06f * size;   // 根号与被开方数之间的空隙
    const float top = std::max(body.height, 0.65f * size) + 0.06f * size;
    const float bottom = -std::max(body.depth, 0.0f) - 0.04f * size;
    const float h = top - bottom;

    // 根号字形：按高度缩放，底部对齐 bottom
    Box out;
    const GlyphOutline* radical_glyph = find_glyph(fonts, 0x221A, 2);
    float sign_w = 0.0f;
    if (radical_glyph) {
        float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
        group_bounds({radical_glyph->contours}, min_x, max_x, min_y, max_y);
        const float glyph_h = max_y - min_y;
        const float glyph_w = max_x - min_x;
        const float scale = (glyph_h > 1e-6f) ? (h / glyph_h) : 1.0f;

        ContourGroup g = scale_group({radical_glyph->contours}, scale);
        // 平移：字形左边缘贴到 0，底部对齐 bottom
        const float dx = -min_x * scale;
        const float dy = bottom - min_y * scale;
        g = translate_group(g, Vec2{dx, dy});
        sign_w = glyph_w * scale;
        push_group(out, std::move(g), "sqrt:sign");
    } else {
        // 兜底：画一个简化的根号（没有字体时）
        sign_w = 0.5f * h;
        ContourGroup g;
        g.push_back({Vec2{0.0f, bottom + 0.3f * h}, Vec2{0.15f * h, bottom + 0.22f * h},
                     Vec2{0.45f * h, top}, Vec2{0.55f * h, top}});
        push_group(out, std::move(g), "sqrt:sign");
    }

    // 被开方数
    append_shifted(out, body, Vec2{sign_w + gap, 0.0f});

    // 横杠：压在内容上方，单独一组（不会被 even-odd 挖掉）。
    // 左端向左压过根号字形的钩尖，把横杠和根号连成一体（否则中间会有一道缝）；
    // 右端略超出被开方数一点，贴近 TeX 的排印习惯。
    const float bar_h = 0.045f * size;
    const float bar_x0 = std::max(0.0f, sign_w - 0.06f * size);
    push_group(out, make_bar(bar_x0, top - bar_h, sign_w + gap + body.width + 0.03f * size, top),
               "sqrt:bar");

    float out_h = top;
    // 根指数：压在根号上勾的左上角，基线与横杠齐平略抬
    if (has_idx) {
        const float ix = std::max(0.0f, sign_w - 0.10f * size - idx.width);
        const float iy = top + 0.05f * size;
        append_shifted(out, idx, Vec2{ix, iy});
        out_h = std::max(out_h, iy + idx.height);
    }

    out.width = sign_w + gap + body.width;
    out.height = out_h;
    out.depth = -bottom;
    return out;
}

/// 矩阵 / 分段函数 / 对齐环境
///
/// 单元用同一个字号排；行的基线间距取 max(上一行深度 + 本行高度 + 0.3em, 1.2em)，
/// 保证含分数的行不会互相压住。列对齐由环境名决定：
///   matrix / pmatrix / …        列居中
///   cases / rcases              全部左对齐
///   aligned / align / split     奇偶列右 / 左交替（等号对齐）
Box layout_matrix(const FontSet& fonts, const Node& node, float size) {
    const int rows = node.rows;
    const int cols = node.cols;
    if (rows <= 0 || cols <= 0 || node.cells.size() != static_cast<std::size_t>(rows * cols)) {
        return {};
    }

    // \substack 用更小的字号与更紧的行距（它通常出现在上下标里）
    const bool substack = (node.env == "substack");
    const float cell_size = substack ? size * 0.74f : size;

    std::vector<Box> boxes(static_cast<std::size_t>(rows * cols));
    std::vector<float> col_w(static_cast<std::size_t>(cols), 0.0f);
    std::vector<float> row_h(static_cast<std::size_t>(rows), 0.0f);
    std::vector<float> row_d(static_cast<std::size_t>(rows), 0.0f);
    for (int rr = 0; rr < rows; ++rr) {
        for (int c = 0; c < cols; ++c) {
            const std::size_t idx = static_cast<std::size_t>(rr * cols + c);
            boxes[idx] = layout_node(fonts, node.cells[idx], cell_size);
            const auto ci = static_cast<std::size_t>(c);
            const auto ri = static_cast<std::size_t>(rr);
            col_w[ci] = std::max(col_w[ci], boxes[idx].width);
            row_h[ri] = std::max(row_h[ri], boxes[idx].height);
            row_d[ri] = std::max(row_d[ri], boxes[idx].depth);
        }
    }

    // 环境风格 → 定界符与列对齐
    char32_t l = 0, r = 0;
    bool left_all = false;     // 所有列左对齐（cases）
    bool alternating = false;  // 奇偶列右 / 左交替（aligned）
    if (node.env == "pmatrix") {
        l = U'(';
        r = U')';
    } else if (node.env == "bmatrix") {
        l = U'[';
        r = U']';
    } else if (node.env == "Bmatrix") {
        l = U'{';
        r = U'}';
    } else if (node.env == "vmatrix") {
        l = U'|';
        r = U'|';
    } else if (node.env == "Vmatrix") {
        l = 0x2016;
        r = 0x2016;
    } else if (node.env == "cases") {
        l = U'{';
        left_all = true;
    } else if (node.env == "rcases") {
        r = U'}';
        left_all = true;
    } else if (node.env == "aligned" || node.env == "align" || node.env == "align*" ||
               node.env == "split") {
        alternating = true;
    }
    // 其余（matrix / gathered …）：无定界符、列居中

    // 行基线（第 0 行基线 = 0，往下为负）
    std::vector<float> y(static_cast<std::size_t>(rows), 0.0f);
    for (int rr = 1; rr < rows; ++rr) {
        const auto prev = static_cast<std::size_t>(rr - 1);
        const auto cur = static_cast<std::size_t>(rr);
        y[cur] = y[prev] - std::max(row_d[prev] + row_h[cur] +
                                       (substack ? 0.16f : 0.30f) * cell_size,
                                   (substack ? 0.82f : 1.2f) * cell_size);
    }

    // 列间距
    std::vector<float> gap_after(static_cast<std::size_t>(cols), 0.0f);
    for (int c = 0; c + 1 < cols; ++c) {
        if (alternating) {
            // 一对（右对齐 | 左对齐）紧挨着，对与对之间留 \qquad
            gap_after[static_cast<std::size_t>(c)] =
                (c % 2 == 0) ? 0.28f * cell_size : 1.3f * cell_size;
        } else if (left_all) {
            gap_after[static_cast<std::size_t>(c)] = 0.9f * cell_size;
        } else if (substack) {
            gap_after[static_cast<std::size_t>(c)] = 0.55f * cell_size;
        } else {
            gap_after[static_cast<std::size_t>(c)] = 0.95f * cell_size;
        }
    }

    std::vector<float> x(static_cast<std::size_t>(cols), 0.0f);
    for (int c = 1; c < cols; ++c) {
        const auto prev = static_cast<std::size_t>(c - 1);
        const auto cur = static_cast<std::size_t>(c);
        x[cur] = x[prev] + col_w[prev] + gap_after[prev];
    }
    float width = 0.0f;
    for (int c = 0; c < cols; ++c) {
        const auto ci = static_cast<std::size_t>(c);
        width = std::max(width, x[ci] + col_w[ci]);
    }

    Box content;
    content.width = width;
    for (int rr = 0; rr < rows; ++rr) {
        const auto ri = static_cast<std::size_t>(rr);
        content.height = std::max(content.height, y[ri] + row_h[ri]);
        content.depth = std::max(content.depth, -(y[ri] - row_d[ri]));
    }

    for (int rr = 0; rr < rows; ++rr) {
        for (int c = 0; c < cols; ++c) {
            const auto ci = static_cast<std::size_t>(c);
            const auto ri = static_cast<std::size_t>(rr);
            const Box& b = boxes[static_cast<std::size_t>(rr * cols + c)];
            float dx = x[ci];
            if (alternating) {
                if (c % 2 == 0) dx += col_w[ci] - b.width;  // 偶数列右对齐
            } else if (!left_all) {
                dx += (col_w[ci] - b.width) * 0.5f;         // 居中
            }
            append_shifted(content, b, Vec2{dx, y[ri]});
        }
    }

    // 多行公式编号：在内容右侧留出公共列，编号右对齐（\tag 也走这里）
    if (!node.row_tags.empty()) {
        const float tag_size = 0.88f * size;
        std::vector<Box> tag_boxes(static_cast<std::size_t>(rows));
        float tag_col_w = 0.0f;
        bool any_tag = false;
        for (int rr = 0; rr < rows; ++rr) {
            const auto ri = static_cast<std::size_t>(rr);
            if (ri >= node.row_tags.size() || node.row_tags[ri].empty()) continue;
            LatexParser tp(node.row_tags[ri]);
            tag_boxes[ri] = layout_node(fonts, tp.parse(), tag_size);
            tag_col_w = std::max(tag_col_w, tag_boxes[ri].width);
            any_tag = true;
        }
        if (any_tag) {
            const float gap = 0.45f * size;
            const float right_edge = content.width + gap + tag_col_w;
            for (int rr = 0; rr < rows; ++rr) {
                const auto ri = static_cast<std::size_t>(rr);
                if (tag_boxes[ri].groups.empty()) continue;
                Box& tb = tag_boxes[ri];
                const float dx = right_edge - tb.width;
                const float dy = y[ri];
                const std::size_t before = content.groups.size();
                append_shifted(content, tb, Vec2{dx, dy});
                const std::string prefix = "tag" + std::to_string(rr) + ":";
                for (std::size_t k = before; k < content.keys.size(); ++k) {
                    if (k - before < tb.keys.size() && !tb.keys[k - before].empty()) {
                        content.keys[k] = prefix + tb.keys[k - before];
                    } else {
                        content.keys[k] = prefix + "g";
                    }
                }
                content.height = std::max(content.height, dy + tb.height);
                content.depth = std::max(content.depth, -(dy - tb.depth));
            }
            content.width = right_edge;
        }
    }

    return wrap_delimiters(fonts, content, l, r, size);
}

/// \left ... \right
Box layout_delimited(const FontSet& fonts, const Node& node, float size) {
    Box inner;
    if (!node.children.empty()) inner = layout_node(fonts, node.children[0], size);
    return wrap_delimiters(fonts, inner, node.left_delim, node.right_delim, size);
}

/// \binom{n}{k}：无分数线的上下叠放，外加一对随高度伸缩的圆括号
Box layout_binom(const FontSet& fonts, const Node& node, float size) {
    const float part_size = size * 0.8f;
    Box num = layout_node(fonts, node.children[0], part_size);
    Box den = layout_node(fonts, node.children[1], part_size);
    const float gap = 0.08f * size;
    const float inner = std::max(num.width, den.width);
    const float num_shift = gap + num.depth;
    const float den_shift = -gap - den.height;

    Box content;
    append_shifted(content, num, Vec2{(inner - num.width) * 0.5f, num_shift});
    append_shifted(content, den, Vec2{(inner - den.width) * 0.5f, den_shift});
    content.width = inner;
    content.height = num_shift + num.height;
    content.depth = std::max(0.0f, -den_shift + den.depth);
    return wrap_delimiters(fonts, content, U'(', U')', size);
}

/// \overbrace{...}^{label} / \underbrace{...}_{label}
///
/// 花括号用矢量折线加粗绘制（不依赖字体自带的可伸长括号字形），
/// 两端朝内容弯回、中央尖角朝外；标签排到括号外侧。
Box layout_brace(const FontSet& fonts, const Node& node, float size) {
    Box out;
    if (!node.children.empty()) out = layout_node(fonts, node.children[0], size);

    const float half = 0.5f * 0.05f * size;  // 线宽的一半
    const float thick = 2.0f * half;
    const float amp = 0.11f * size;          // 中央尖角高度
    const float drop = 0.055f * size;        // 两端回弯深度
    const float gap = 0.07f * size;
    const float sgn = node.over ? 1.0f : -1.0f;

    const float w = std::max(out.width, 0.35f * size);
    // 内容比最小括号窄时居中
    if (w > out.width) {
        const float shift = (w - out.width) * 0.5f;
        for (ContourGroup& g : out.groups) g = translate_group(g, Vec2{shift, 0.0f});
    }

    auto cubic = [](const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3,
                    float t) {
        const float u = 1.0f - t;
        const float a = u * u * u;
        const float b = 3.0f * u * u * t;
        const float c = 3.0f * u * t * t;
        const float d = t * t * t;
        return Vec2{a * p0.x + b * p1.x + c * p2.x + d * p3.x,
                    a * p0.y + b * p1.y + c * p2.y + d * p3.y};
    };

    // 中心线：左端回弯 → 水平段 → 中央尖角 → 镜像右半
    std::vector<Vec2> line;
    auto add_cubic = [&](const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3,
                         int n, bool skip_first) {
        for (int i = skip_first ? 1 : 0; i <= n; ++i) {
            const Vec2 p = cubic(p0, p1, p2, p3, static_cast<float>(i) / static_cast<float>(n));
            line.push_back(Vec2{p.x, sgn * p.y});
        }
    };
    add_cubic(Vec2{0.0f, -drop}, Vec2{0.0f, 0.0f}, Vec2{0.06f * w, 0.0f}, Vec2{0.18f * w, 0.0f},
              8, false);
    add_cubic(Vec2{0.18f * w, 0.0f}, Vec2{0.26f * w, 0.0f}, Vec2{0.34f * w, 0.0f},
              Vec2{0.36f * w, 0.0f}, 3, true);
    add_cubic(Vec2{0.36f * w, 0.0f}, Vec2{0.45f * w, 0.0f}, Vec2{0.47f * w, amp},
              Vec2{0.5f * w, amp}, 12, true);
    const std::size_t left_count = line.size();
    for (std::size_t i = left_count - 1; i-- > 0;) {
        line.push_back(Vec2{w - line[i].x, line[i].y});
    }

    const float base_y = node.over ? (out.height + gap + drop)
                                   : -(out.depth + gap + drop);
    const std::string prefix = node.over ? "brace:over:seg:" : "brace:under:seg:";
    for (std::size_t i = 1; i < line.size(); ++i) {
        const Vec2 a{line[i - 1].x, base_y + line[i - 1].y};
        const Vec2 b{line[i].x, base_y + line[i].y};
        ContourGroup seg = make_segment(a, b, thick);
        if (!seg.empty()) push_group(out, std::move(seg), prefix + std::to_string(i));
    }
    out.width = w;
    const float local_top = node.over ? (amp + half) : (drop + half);
    const float local_bottom = node.over ? (-drop - half) : (-amp - half);
    out.height = std::max(out.height, base_y + local_top);
    out.depth = std::max(out.depth, -(base_y + local_bottom));

    if (node.has_label && node.children.size() > 1) {
        const float label_size = 0.7f * size;
        Box label = layout_node(fonts, node.children[1], label_size);
        if (!label.groups.empty()) {
            const float lx = (w - label.width) * 0.5f;
            const float gap2 = 0.05f * size;
            const float cusp_y = base_y + sgn * (amp + half);
            const float ly = node.over ? (cusp_y + gap2 + label.depth)
                                       : (cusp_y - gap2 - label.height);
            const std::size_t before = out.groups.size();
            append_shifted(out, label, Vec2{lx, ly});
            const std::string lprefix = node.over ? "brace:label:over:" : "brace:label:under:";
            for (std::size_t k = before; k < out.keys.size(); ++k) {
                const std::size_t j = k - before;
                out.keys[k] = lprefix + (j < label.keys.size() && !label.keys[j].empty()
                                              ? label.keys[j]
                                              : std::string("g"));
            }
            out.height = std::max(out.height, ly + label.height);
            out.depth = std::max(out.depth, -(ly - label.depth));
        }
    }
    return out;
}

/// \xrightarrow[below]{above} / \xleftarrow[below]{above}
Box layout_xarrow(const FontSet& fonts, const Node& node, float size) {
    Box above;
    Box below;
    const bool has_above = node.has_label && node.children.size() > 0 && !node.children[0].empty;
    const bool has_below = node.has_below && node.children.size() > 1 && !node.children[1].empty;
    const float label_size = 0.68f * size;
    if (has_above) above = layout_node(fonts, node.children[0], label_size);
    if (has_below) below = layout_node(fonts, node.children[1], label_size);

    float w = std::max(0.85f * size, 0.55f * size);
    if (has_above) w = std::max(w, above.width + 0.30f * size);
    if (has_below) w = std::max(w, below.width + 0.30f * size);

    const float yc = 0.30f * size;
    const float thick = 0.055f * size;
    const float head_half = 0.095f * size;
    const float head_len = std::min(0.18f * size, w * 0.35f);
    const float x_head = w - head_len;

    Vec2 pts[7] = {
        Vec2{0.0f, yc + thick * 0.5f},
        Vec2{x_head, yc + thick * 0.5f},
        Vec2{x_head, yc + head_half},
        Vec2{w, yc},
        Vec2{x_head, yc - head_half},
        Vec2{x_head, yc - thick * 0.5f},
        Vec2{0.0f, yc - thick * 0.5f},
    };
    if (node.reverse) {
        for (Vec2& p : pts) p.x = w - p.x;
    }
    ContourGroup body;
    body.push_back(std::vector<Vec2>(std::begin(pts), std::end(pts)));

    Box out;
    push_group(out, std::move(body), "xarrow:body");
    out.width = w;
    out.height = std::max(0.0f, yc + head_half);
    out.depth = std::max(0.0f, -(yc - head_half));

    const float gap = 0.06f * size;
    if (has_above && !above.groups.empty()) {
        const float ly = yc + head_half + gap + above.depth;
        const float lx = (w - above.width) * 0.5f;
        const std::size_t before = out.groups.size();
        append_shifted(out, above, Vec2{lx, ly});
        for (std::size_t k = before; k < out.keys.size(); ++k) {
            const std::size_t j = k - before;
            out.keys[k] = "xarrow:above:" +
                          (j < above.keys.size() && !above.keys[j].empty() ? above.keys[j]
                                                                            : std::string("g"));
        }
        out.height = std::max(out.height, ly + above.height);
    }
    if (has_below && !below.groups.empty()) {
        const float ly = yc - head_half - gap - below.height;
        const float lx = (w - below.width) * 0.5f;
        const std::size_t before = out.groups.size();
        append_shifted(out, below, Vec2{lx, ly});
        for (std::size_t k = before; k < out.keys.size(); ++k) {
            const std::size_t j = k - before;
            out.keys[k] = "xarrow:below:" +
                          (j < below.keys.size() && !below.keys[j].empty() ? below.keys[j]
                                                                            : std::string("g"));
        }
        out.depth = std::max(out.depth, -(ly - below.depth));
    }
    return out;
}

/// 重音：\vec \hat \bar \overline \tilde \dot
///
/// 全部用矢量轮廓自己画（不依赖字体里有没有组合变音符），
/// 每条笔画单独一组，避免 even-odd 把交叉处挖空。
Box layout_accent(const FontSet& fonts, const Node& node, float size) {
    Box out;
    if (!node.children.empty()) out = layout_node(fonts, node.children[0], size);
    const float w = out.width;
    const float top = out.height;
    const float t = 0.045f * size;

    auto push = [&out](ContourGroup g, const char* key) { push_group(out, std::move(g), key); };
    auto raise = [&out](float y) { out.height = std::max(out.height, y); };

    switch (node.accent) {
        case Node::AccentKind::Vec: {
            const float yb = top + 0.12f * size;
            const float yc = yb + t * 0.5f;
            const float head_len = std::min(0.18f * size, std::max(w * 0.45f, 0.05f * size));
            const float x0 = 0.03f * size;
            const float x1 = std::max(w - 0.02f * size, x0 + 0.10f * size);
            push(make_bar(x0, yb, std::max(x0, x1 - head_len * 0.7f), yb + t), "acc:vec:bar");
            ContourGroup tip;
            tip.push_back({Vec2{x1, yc}, Vec2{x1 - head_len, yc + 0.085f * size},
                           Vec2{x1 - head_len, yc - 0.085f * size}});
            push(std::move(tip), "acc:vec:head");
            raise(yb + std::max(t, 0.085f * size));
            break;
        }
        case Node::AccentKind::Hat: {
            const float base = top + 0.10f * size;
            const float apex = base + 0.20f * size;
            const float cx = w * 0.5f;
            const float hw = std::min(std::max(w * 0.34f, 0.10f * size), 0.24f * size);
            push(make_segment(Vec2{cx - hw, base}, Vec2{cx, apex}, t), "acc:hat:a");
            push(make_segment(Vec2{cx, apex}, Vec2{cx + hw, base}, t), "acc:hat:b");
            raise(apex + t * 0.5f);
            break;
        }
        case Node::AccentKind::Bar: {
            const float yb = top + 0.12f * size;
            push(make_bar(0.0f, yb, w, yb + t), "acc:bar");
            raise(yb + t);
            break;
        }
        case Node::AccentKind::Tilde: {
            const GlyphOutline* g = find_glyph(fonts, 0x02DC, 0);
            bool done = false;
            if (g && !g->contours.empty()) {
                float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
                group_bounds({g->contours}, min_x, max_x, min_y, max_y);
                const float gw = max_x - min_x;
                const float gh = max_y - min_y;
                if (gw > 1e-5f && gh > 1e-5f) {
                    const float target_w = std::max(w * 0.9f, 0.30f * size);
                    float s = target_w / (gw * size);
                    s = std::min(s, 0.20f / gh);  // 波浪高度不超过 0.20em
                    ContourGroup tg = scale_group_xy({g->contours}, s * size, s * size);
                    const float dx = (w - gw * s * size) * 0.5f - min_x * s * size;
                    const float dy = top + 0.10f * size - min_y * s * size;
                    push(translate_group(tg, Vec2{dx, dy}), "acc:tilde");
                    raise(top + 0.10f * size + gh * s * size);
                    done = true;
                }
            }
            if (!done) {
                // 字体里没有波浪符：用两段斜线拼一个
                const float yb = top + 0.14f * size;
                push(make_segment(Vec2{0.05f * w, yb}, Vec2{0.5f * w, yb + 0.07f * size}, t),
                     "acc:tilde:a");
                push(make_segment(Vec2{0.5f * w, yb + 0.07f * size}, Vec2{0.95f * w, yb}, t),
                     "acc:tilde:b");
                raise(yb + 0.07f * size + t * 0.5f);
            }
            break;
        }
        case Node::AccentKind::Dot: {
            const float r = 0.055f * size;
            const float cy = top + 0.16f * size + r;
            push(make_dot_poly(w * 0.5f, cy, r), "acc:dot");
            raise(cy + r);
            break;
        }
    }
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// 按符号键匹配的形变（TransformMatchingTex 的核心）
// ---------------------------------------------------------------------------
std::vector<ContourGroup> morph_groups_matched(const std::vector<ContourGroup>& from,
                                               const std::vector<std::string>& from_keys,
                                               const std::vector<ContourGroup>& to,
                                               const std::vector<std::string>& to_keys,
                                               float alpha, std::vector<std::string>* out_keys) {
    const std::size_t na = from.size();
    const std::size_t nb = to.size();
    if (na == 0 && nb == 0) {
        if (out_keys) out_keys->clear();
        return {};
    }
    if (from_keys.size() != na || to_keys.size() != nb) {
        // 没有键（理论上 MathText 总会带键）→ 退化成按尺寸相似度配对
        if (out_keys) out_keys->clear();
        return morph_groups(from, to, alpha);
    }

    // 带位置偏好的最长公共子序列：键相同才算"同一个符号"。
    // 配对得分 = 100 − 40·|归一化位置差|：先尽量多配，再偏好位置接近的配对，
    // 这样 `x^2+2x+1=0 → x^2+2x=-1` 里右边的 "1" 会滑过去，而不是把 "1" 和别的符号错配。
    constexpr double kMatchBase = 100.0;
    constexpr double kDistancePenalty = 40.0;
    const std::size_t stride = nb + 1;
    std::vector<double> dp((na + 1) * stride, 0.0);
    std::vector<std::uint8_t> choice((na + 1) * stride, 0);  // 0=配对 1=收缩 2=长出
    auto at = [&](std::size_t i, std::size_t j) -> double& { return dp[i * stride + j]; };
    for (std::size_t i = na; i-- > 0;) {
        for (std::size_t j = nb; j-- > 0;) {
            double best = at(i + 1, j);  // 起点这组配不上：收缩消失
            std::uint8_t ch = 1;
            if (at(i, j + 1) > best + 1e-9) {
                best = at(i, j + 1);  // 终点这组在起点没有：长出来
                ch = 2;
            }
            if (from_keys[i] == to_keys[j]) {
                const double pa = (static_cast<double>(i) + 0.5) / static_cast<double>(na);
                const double pb = (static_cast<double>(j) + 0.5) / static_cast<double>(nb);
                const double w = kMatchBase - kDistancePenalty * std::fabs(pa - pb);
                const double cand = at(i + 1, j + 1) + w;
                if (cand > best + 1e-9) {
                    best = cand;
                    ch = 0;
                }
            }
            at(i, j) = best;
            choice[i * stride + j] = ch;
        }
    }

    std::vector<ContourGroup> out;
    out.reserve(na + nb);
    if (out_keys) out_keys->reserve(na + nb);
    // 收缩掉的组用一个绝不会出现在任何公式里的死键标记（连续形变时它不再参与匹配）
    const std::string kDeadKey = "x:gone";
    auto emit = [&](ContourGroup g, const std::string& key) {
        out.push_back(std::move(g));
        if (out_keys) out_keys->push_back(key);
    };
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < na && j < nb) {
        const std::uint8_t ch = choice[i * stride + j];
        if (ch == 0) {
            emit(morph_group(from[i], to[j], alpha), from_keys[i]);  // 键相同
            ++i;
            ++j;
        } else if (ch == 1) {
            emit(shrink_group(from[i], alpha), kDeadKey);
            ++i;
        } else {
            emit(grow_group(to[j], alpha), to_keys[j]);
            ++j;
        }
    }
    while (i < na) emit(shrink_group(from[i++], alpha), kDeadKey);
    while (j < nb) emit(grow_group(to[j++], alpha), to_keys[j]);
    return out;
}

// ---------------------------------------------------------------------------
// FontSet
// ---------------------------------------------------------------------------

namespace {

using internal::exe_dir;
using internal::file_exists;

/// 字体搜索目录
std::vector<std::string> font_dirs() {
    std::vector<std::string> dirs;
    // 1) 运行时环境变量（最高优先级，方便临时换字体）
    if (const char* env = std::getenv("MATHANIM_FONT_DIR")) dirs.emplace_back(env);
    // 2) 程序启动时注册的目录（下游通过 CMake 包配置写入，最可靠）
    for (const std::string& d : Font::search_paths()) dirs.emplace_back(d);
    // 3) 编译期绝对路径（构建本库时固化的安装目录）
#if defined(MATHANIM_FONT_PATH)
    dirs.emplace_back(MATHANIM_FONT_PATH);
#endif
    // 4) 编译期默认目录（相对安装前缀，配合 exe 位置定位）
#if defined(MATHANIM_DEFAULT_FONT_DIR)
    dirs.emplace_back(MATHANIM_DEFAULT_FONT_DIR);
#endif
    // 5) 可执行文件旁边
    const std::string ed = exe_dir();
    if (!ed.empty()) {
        dirs.push_back(ed + "/fonts");
        dirs.push_back(ed + "/../fonts");
        dirs.push_back(ed + "/../third_party/fonts");
        dirs.push_back(ed + "/../share/mathanim/fonts");
    }
    // 6) 源码树（从工程根目录直接运行时）
    dirs.emplace_back("third_party/fonts");
    dirs.emplace_back("../third_party/fonts");
    return dirs;
}

std::shared_ptr<Font> find_font(const char* filename) {
    for (const std::string& dir : font_dirs()) {
        const std::string path = dir + "/" + filename;
        if (!file_exists(path)) continue;
        if (auto f = Font::load_cached(path)) return f;
    }
    return nullptr;
}

}  // namespace

std::shared_ptr<FontSet> FontSet::make(std::shared_ptr<Font> main, std::shared_ptr<Font> math_italic,
                                        std::shared_ptr<Font> size1, std::shared_ptr<Font> ams,
                                        std::shared_ptr<Font> size2,
                                        std::shared_ptr<Font> sans_serif,
                                        std::shared_ptr<Font> bold,
                                        std::shared_ptr<Font> caligraphic,
                                        std::shared_ptr<Font> typewriter) {
    auto set = std::shared_ptr<FontSet>(new FontSet());
    set->main_ = std::move(main);
    set->math_italic_ = std::move(math_italic);
    set->size1_ = std::move(size1);
    set->ams_ = std::move(ams);
    set->size2_ = std::move(size2);
    set->sans_serif_ = std::move(sans_serif);
    set->bold_ = std::move(bold);
    set->caligraphic_ = std::move(caligraphic);
    set->typewriter_ = std::move(typewriter);
    return set;
}

std::shared_ptr<FontSet> FontSet::load_default() {
    static std::mutex mtx;
    static std::weak_ptr<FontSet> cache;
    std::lock_guard<std::mutex> lock(mtx);
    if (auto sp = cache.lock()) return sp;

    auto set = make(find_font("KaTeX_Main-Regular.ttf"), find_font("KaTeX_Math-Italic.ttf"),
                    find_font("KaTeX_Size1-Regular.ttf"), find_font("KaTeX_AMS-Regular.ttf"),
                    find_font("KaTeX_Size2-Regular.ttf"),
                    find_font("KaTeX_SansSerif-Regular.ttf"),
                    find_font("KaTeX_Main-Bold.ttf"),
                    find_font("KaTeX_Caligraphic-Regular.ttf"),
                    find_font("KaTeX_Typewriter-Regular.ttf"));

    // 兜底：至少要有一个主字体
    if (!set->main_) {
        if (auto f = Font::default_font()) set->main_ = f;
    }
    if (!set->main_) return nullptr;

    cache = set;
    return set;
}

// ---------------------------------------------------------------------------
// 文字 shaping：基础双向排序 + 阿拉伯文连接形 + 拉丁连字
// ---------------------------------------------------------------------------
namespace {

struct ArabicFormInfo {
    char32_t cp;
    char32_t iso;
    char32_t fin;
    char32_t ini;
    char32_t med;
    int join;  ///< 0 不连写，1 只与前一个字母连（右连），2 双向连写
};

const std::vector<ArabicFormInfo>& arabic_forms() {
    static const std::vector<ArabicFormInfo> table = {
        {0x0622, 0xFE81, 0xFE82, 0, 0, 1},        // ALEF WITH MADDA
        {0x0623, 0xFE83, 0xFE84, 0, 0, 1},        // ALEF WITH HAMZA ABOVE
        {0x0624, 0xFE85, 0xFE86, 0, 0, 1},        // WAW WITH HAMZA
        {0x0625, 0xFE87, 0xFE88, 0, 0, 1},        // ALEF WITH HAMZA BELOW
        {0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C, 2},  // YEH WITH HAMZA
        {0x0627, 0xFE8D, 0xFE8E, 0, 0, 1},        // ALEF
        {0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92, 2},  // BEH
        {0x0629, 0xFE93, 0xFE94, 0, 0, 1},        // TEH MARBUTA
        {0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98, 2},  // TEH
        {0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C, 2},  // THEH
        {0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0, 2},  // JEEM
        {0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4, 2},  // HAH
        {0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8, 2},  // KHAH
        {0x062F, 0xFEA9, 0xFEAA, 0, 0, 1},        // DAL
        {0x0630, 0xFEAB, 0xFEAC, 0, 0, 1},        // THAL
        {0x0631, 0xFEAD, 0xFEAE, 0, 0, 1},        // REH
        {0x0632, 0xFEAF, 0xFEB0, 0, 0, 1},        // ZAIN
        {0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4, 2},  // SEEN
        {0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8, 2},  // SHEEN
        {0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC, 2},  // SAD
        {0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0, 2},  // DAD
        {0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4, 2},  // TAH
        {0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8, 2},  // ZAH
        {0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC, 2},  // AIN
        {0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0, 2},  // GHAIN
        {0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4, 2},  // FEH
        {0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8, 2},  // QAF
        {0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC, 2},  // KAF
        {0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0, 2},  // LAM
        {0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4, 2},  // MEEM
        {0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8, 2},  // NOON
        {0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC, 2},  // HEH
        {0x0648, 0xFEED, 0xFEEE, 0, 0, 1},        // WAW
        {0x0649, 0xFEEF, 0xFEF0, 0, 0, 1},        // ALEF MAKSURA
        {0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4, 2},  // YEH
        // 波斯 / 乌尔都常用扩展字母
        {0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59, 2},  // PEH
        {0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D, 2},  // TCHEH
        {0x0698, 0xFB8A, 0xFB8B, 0, 0, 1},        // JEH
        {0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91, 2},  // KEHEH
        {0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95, 2},  // GAF
        {0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF, 2},  // FARSI YEH
    };
    return table;
}

const ArabicFormInfo* find_arabic_form(char32_t cp) {
    static std::map<char32_t, const ArabicFormInfo*> lookup = [] {
        std::map<char32_t, const ArabicFormInfo*> m;
        for (const ArabicFormInfo& info : arabic_forms()) m[info.cp] = &info;
        return m;
    }();
    const auto it = lookup.find(cp);
    return it == lookup.end() ? nullptr : it->second;
}

int arabic_join_type(char32_t cp) {
    const ArabicFormInfo* info = find_arabic_form(cp);
    return info ? info->join : 0;
}

bool is_bidi_neutral(char32_t cp) {
    if (cp == U' ' || cp == U'\t' || cp == U'\n' || cp == U'\r') return true;
    if (cp < 0x80) return !std::isalnum(static_cast<unsigned char>(cp));
    // 常见标点 / 空白 / 数学分隔符当作中性；其余非 RTL 字符按 LTR 处理
    if (cp >= 0x2000 && cp <= 0x206F) return true;
    if (cp >= 0x3000 && cp <= 0x303F) return true;
    if (cp == 0x00A0 || cp == 0x00B7) return true;
    return false;
}

}  // namespace

bool is_rtl_codepoint(char32_t cp) {
    return (cp >= 0x0590 && cp <= 0x05FF) ||   // Hebrew
           (cp >= 0x0600 && cp <= 0x06FF) ||   // Arabic
           (cp >= 0x0700 && cp <= 0x074F) ||   // Syriac
           (cp >= 0x0750 && cp <= 0x077F) ||   // Arabic Supplement
           (cp >= 0x0780 && cp <= 0x07BF) ||   // Thaana
           (cp >= 0x07C0 && cp <= 0x08FF) ||   // NKo / Samaritan / Arabic Ext
           (cp >= 0xFB1D && cp <= 0xFDFF) ||   // Hebrew/Arabic presentation A
           (cp >= 0xFE70 && cp <= 0xFEFF);     // Arabic presentation B
}

std::vector<char32_t> bidi_reorder_codepoints(const std::vector<char32_t>& logical) {
    if (logical.empty()) return {};

    // 基础段落方向：第一个强方向字符
    bool base_rtl = false;
    for (char32_t cp : logical) {
        if (is_rtl_codepoint(cp)) {
            base_rtl = true;
            break;
        }
        if (!is_bidi_neutral(cp)) {
            base_rtl = false;
            break;
        }
    }

    struct Run {
        bool rtl{false};
        std::vector<char32_t> chars;
    };
    std::vector<Run> runs;
    for (char32_t cp : logical) {
        bool is_neutral = is_bidi_neutral(cp);
        bool rtl = is_neutral ? (runs.empty() ? base_rtl : runs.back().rtl)
                              : is_rtl_codepoint(cp);
        if (runs.empty() || runs.back().rtl != rtl) runs.push_back(Run{rtl, {}});
        runs.back().chars.push_back(cp);
    }
    if (base_rtl) std::reverse(runs.begin(), runs.end());
    for (Run& run : runs) {
        if (run.rtl) std::reverse(run.chars.begin(), run.chars.end());
    }
    std::vector<char32_t> out;
    out.reserve(logical.size());
    for (const Run& run : runs) out.insert(out.end(), run.chars.begin(), run.chars.end());
    return out;
}

char32_t arabic_presentation_form(char32_t cp, bool connect_prev, bool connect_next) {
    const ArabicFormInfo* info = find_arabic_form(cp);
    if (!info || info->join == 0) return 0;
    if (info->join == 1) return connect_prev ? info->fin : info->iso;
    if (connect_prev && connect_next) return info->med ? info->med : 0;
    if (connect_prev) return info->fin ? info->fin : 0;
    if (connect_next) return info->ini ? info->ini : 0;
    return info->iso ? info->iso : 0;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

Text::Text(std::string content, float font_size)
    : Text(std::move(content), font_size, FontSet::load_default()) {}

Text::Text(std::string content, float font_size, std::shared_ptr<FontSet> fonts)
    : content_(std::move(content)), font_size_(font_size), fonts_(std::move(fonts)) {
    rebuild();
}

void Text::rebuild() {
    groups_.clear();
    glyph_slots_.clear();
    width_ = 0.0f;
    height_ = 0.0f;
    if (!fonts_ || !fonts_->main()) return;

    // 字体族：Serif 主字体 / SansSerif 无衬线 / MathItalic 数学斜体
    std::shared_ptr<Font> base = fonts_->main();
    if (family_ == FontFamily::SansSerif && fonts_->sans_serif()) {
        base = fonts_->sans_serif();
    } else if (family_ == FontFamily::MathItalic && fonts_->math_italic()) {
        base = fonts_->math_italic();
    } else if (family_ == FontFamily::Typewriter && fonts_->typewriter()) {
        base = fonts_->typewriter();
    }

    // ---- shaping（逻辑序）：阿拉伯文连接形 → 拉丁连字 → 基础双向重排 ----
    const std::vector<char32_t> logical = utf8_decode(content_);
    std::vector<char32_t> shaped = logical;
    for (std::size_t i = 0; i < logical.size(); ++i) {
        const char32_t cp = logical[i];
        if (arabic_join_type(cp) == 0) continue;
        const bool connect_prev = i > 0 && arabic_join_type(logical[i - 1]) == 2;
        const bool connect_next =
            i + 1 < logical.size() && arabic_join_type(logical[i + 1]) != 0;
        const char32_t form = arabic_presentation_form(cp, connect_prev, connect_next);
        if (form != 0 && find_glyph(*fonts_, form, 0) != nullptr) shaped[i] = form;
    }

    // 拉丁连字：只有字体里真的有对应连字字形（如 U+FB01）才替换
    std::vector<char32_t> ligated;
    ligated.reserve(shaped.size());
    for (std::size_t i = 0; i < shaped.size();) {
        char32_t lig = 0;
        std::size_t consume = 1;
        auto has_lig = [&](char32_t cp) {
            const GlyphOutline* fg = find_glyph(*fonts_, cp, 0);
            return fg && !fg->contours.empty();
        };
        if (shaped[i] == U'f') {
            if (i + 2 < shaped.size() && shaped[i + 1] == U'f' && shaped[i + 2] == U'i' &&
                has_lig(0xFB03)) {
                lig = 0xFB03;
                consume = 3;
            } else if (i + 2 < shaped.size() && shaped[i + 1] == U'f' &&
                       shaped[i + 2] == U'l' && has_lig(0xFB04)) {
                lig = 0xFB04;
                consume = 3;
            } else if (i + 1 < shaped.size() && shaped[i + 1] == U'f' && has_lig(0xFB00)) {
                lig = 0xFB00;
                consume = 2;
            } else if (i + 1 < shaped.size() && shaped[i + 1] == U'i' && has_lig(0xFB01)) {
                lig = 0xFB01;
                consume = 2;
            } else if (i + 1 < shaped.size() && shaped[i + 1] == U'l' && has_lig(0xFB02)) {
                lig = 0xFB02;
                consume = 2;
            }
        }
        ligated.push_back(lig ? lig : shaped[i]);
        i += consume;
    }
    const std::vector<char32_t> bidi_visual = bidi_reorder_codepoints(ligated);
    std::vector<char32_t> visual = bidi_visual;

    // GSUB 连字（字形层，OpenType 'liga' / 'rlig' 规则）：字体带 GSUB 时在视觉序列上
    // 尝试最长连字匹配；命中的位置记录字形编号，绘制时绕过 cmap 直接取字形。
    std::vector<std::uint16_t> raw_gids;
    if (base && base->has_gsub()) {
        std::vector<char32_t> merged;
        merged.reserve(visual.size());
        for (std::size_t i = 0; i < visual.size();) {
            std::uint16_t lig = 0;
            std::size_t j = i + 1;
            if (base->has_glyph(visual[i])) {
                std::vector<std::uint16_t> seq{base->glyph_id(visual[i])};
                while (j < visual.size() && seq.size() < 3 && base->has_glyph(visual[j])) {
                    seq.push_back(base->glyph_id(visual[j]));
                    ++j;
                }
                if (seq.size() >= 2) lig = base->ligature_gid(seq);
            }
            merged.push_back(visual[i]);
            raw_gids.push_back(lig != 0 ? lig : 0);
            i = (lig != 0) ? j : i + 1;
        }
        visual = std::move(merged);
    }

    float x = 0.0f;
    std::uint16_t prev_gid = 0;  // 上一个"主字体"字形（GPOS kern 只在同字体相邻字形间生效）
    for (std::size_t gi = 0; gi < visual.size(); ++gi) {
        const std::uint16_t raw =
            gi < raw_gids.size() ? raw_gids[gi] : static_cast<std::uint16_t>(0);
        // 字形取所选字体族；缺字（例如中文、数字之于 MathItalic）退回主字体/回退字体
        const GlyphOutline* g = nullptr;
        std::uint16_t gid = 0;
        if (raw != 0) {
            g = base ? base->glyph_by_id(raw) : nullptr;
            gid = raw;
        } else {
            g = base ? base->glyph(visual[gi]) : nullptr;
            if (g) gid = base->glyph_id(visual[gi]);
        }
        if (!g) {
            prev_gid = 0;  // 换字体不做 kern
            // 所选字体没有就退到其它字体
            const GlyphOutline* alt = find_glyph(*fonts_, visual[gi], 0);
            if (!alt) {
                x += 0.3f * font_size_;
                continue;
            }
            ContourGroup group = scale_group({alt->contours}, font_size_);
            float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
            group_bounds(group, min_x, max_x, min_y, max_y);
            height_ = std::max(height_, max_y);
            groups_.push_back(translate_group(group, Vec2{x, 0.0f}));
            glyph_slots_.push_back(groups_.size() - 1);
            x += alt->advance * font_size_;
            continue;
        }
        // GPOS 'kern' 字距（负值 = 靠拢）；换行首/换字体后 prev_gid = 0 跳过
        if (prev_gid != 0 && base) {
            x += base->kerning_em(prev_gid, gid) * font_size_;
        }
        ContourGroup group = scale_group({g->contours}, font_size_);
        float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
        group_bounds(group, min_x, max_x, min_y, max_y);
        height_ = std::max(height_, max_y);
        groups_.push_back(translate_group(group, Vec2{x, 0.0f}));
        glyph_slots_.push_back(groups_.size() - 1);
        x += g->advance * font_size_;
        prev_gid = gid;
    }
    width_ = x;

    // 对齐：以**墨迹**包围盒为准（而不是 advance 宽度），
    // 否则最后一个字形的右侧边距会让"居中"看起来偏左。
    align_groups(groups_, align_);

    set_fill_contours({});
}

/// 按绘制区间 [draw_start, draw_progress] 决定显示多少字形 —— Create / Write 的"逐字写出"效果
std::vector<ContourGroup> Text::fill_groups() const {
    if (glyph_slots_.empty()) return groups_;
    const float lo = std::clamp(draw_start_, 0.0f, 1.0f);
    const float hi = std::clamp(draw_progress(), 0.0f, 1.0f);
    if (lo <= 1e-4f && hi >= 0.999f) return groups_;

    const std::size_t total = glyph_slots_.size();
    std::size_t first = static_cast<std::size_t>(std::floor(static_cast<float>(total) * lo));
    std::size_t last = static_cast<std::size_t>(std::ceil(static_cast<float>(total) * hi));
    if (last > total) last = total;
    if (first > last) first = last;

    std::vector<ContourGroup> out;
    out.reserve(last - first);
    for (std::size_t i = first; i < last; ++i) out.push_back(groups_[glyph_slots_[i]]);
    return out;
}

Text& Text::set_alignment(TextAlign align) {
    align_ = align;
    rebuild();
    return *this;
}

Text& Text::set_content(std::string content) {
    content_ = std::move(content);
    rebuild();
    return *this;
}

Text& Text::set_font_size(float size) {
    font_size_ = size;
    rebuild();
    return *this;
}

Text& Text::set_fonts(std::shared_ptr<FontSet> fonts) {
    fonts_ = std::move(fonts);
    rebuild();
    return *this;
}

Text& Text::set_family(FontFamily family) {
    family_ = family;
    rebuild();
    return *this;
}

void Text::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    if (const auto* t = dynamic_cast<const Text*>(&other)) {
        groups_ = morph_groups(groups_, t->groups_, alpha);
    }
}

void Text::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* ta = dynamic_cast<const Text*>(&a);
    const auto* tb = dynamic_cast<const Text*>(&b);
    if (ta && tb) {
        groups_ = morph_groups(ta->groups_, tb->groups_, alpha);
    }
}

std::unique_ptr<Mobject> Text::clone() const {
    auto c = std::make_unique<Text>();
    c->copy_state_from(*this);
    c->content_ = content_;
    c->font_size_ = font_size_;
    c->fonts_ = fonts_;
    c->width_ = width_;
    c->height_ = height_;
    c->align_ = align_;
    c->family_ = family_;
    c->groups_ = groups_;
    c->glyph_slots_ = glyph_slots_;
    return c;
}

void Text::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* t = dynamic_cast<const Text*>(&other)) {
        content_ = t->content_;
        groups_ = t->groups_;
        glyph_slots_ = t->glyph_slots_;
        width_ = t->width_;
        height_ = t->height_;
        family_ = t->family_;
    }
}

Mobject& Text::map_points(const std::function<Vec2(const Vec2&)>& fn) {
    if (!fn) return *this;
    Mobject::map_points(fn);
    for (ContourGroup& group : groups_) {
        for (Contour& contour : group) {
            for (Vec2& p : contour) p = fn(p);
        }
    }
    return *this;
}

// ---------------------------------------------------------------------------
// MathText
// ---------------------------------------------------------------------------

MathText::MathText(std::string latex, float font_size)
    : MathText(std::move(latex), font_size, FontSet::load_default()) {}

MathText::MathText(std::string latex, float font_size, std::shared_ptr<FontSet> fonts)
    : latex_(std::move(latex)), font_size_(font_size), fonts_(std::move(fonts)) {
    rebuild();
}

void MathText::rebuild() {
    groups_.clear();
    group_keys_.clear();
    width_ = 0.0f;
    height_ = 0.0f;
    if (!fonts_ || !fonts_->main()) return;

    LatexParser parser(latex_);
    const Node root = parser.parse();
    const Box box = layout_node(*fonts_, root, font_size_);

    groups_ = box.groups;
    // 符号键与轮廓组一一对应（排版里每个 push_group 都带一个键）
    group_keys_ = box.keys;
    group_keys_.resize(groups_.size());
    width_ = box.width;
    height_ = box.height;

    // 对齐（基于墨迹包围盒）
    align_groups(groups_, align_);

    set_fill_contours({});
}

MathText& MathText::set_alignment(TextAlign align) {
    align_ = align;
    rebuild();
    return *this;
}

/// MathText 的"逐段写出"：按绘制区间 [draw_start, draw_progress] 切出轮廓组
/// （数学排版里每组基本对应一个符号/分数线，所以效果接近逐符号写出）。
/// 横线类组（键含 "bar"：分数线 / 根号横杠 / \vec / \overline）不整条闪现，
/// 而是按本组的局部进度从左往右"画出来"。
std::vector<ContourGroup> MathText::fill_groups() const {
    if (groups_.empty()) return groups_;
    const float lo = std::clamp(draw_start_, 0.0f, 1.0f);
    const float hi = std::clamp(draw_progress(), 0.0f, 1.0f);
    if (lo <= 1e-4f && hi >= 0.999f) return groups_;

    const std::size_t total = groups_.size();
    std::size_t first = static_cast<std::size_t>(std::floor(static_cast<float>(total) * lo));
    std::size_t last = static_cast<std::size_t>(std::ceil(static_cast<float>(total) * hi));
    if (last > total) last = total;
    if (first > last) first = last;

    std::vector<ContourGroup> out;
    out.reserve(last - first);
    for (std::size_t i = first; i < last; ++i) {
        // 本组在总进度里占 [i/total, (i+1)/total)，算出它自己的局部进度
        const float g0 = static_cast<float>(i) / static_cast<float>(total);
        const float g1 = static_cast<float>(i + 1) / static_cast<float>(total);
        float local = (g1 > g0) ? (hi - g0) / (g1 - g0) : 1.0f;
        local = std::clamp(local, 0.0f, 1.0f);
        if (local <= 0.0f) continue;

        const std::string& key =
            i < group_keys_.size() ? group_keys_[i] : std::string();
        if (local >= 0.999f || key.find("bar") == std::string::npos) {
            out.push_back(groups_[i]);
            continue;
        }
        // 横线：按局部进度从左往右裁剪
        float mn_x = 0, mx_x = 0, mn_y = 0, mx_y = 0;
        group_bounds(groups_[i], mn_x, mx_x, mn_y, mx_y);
        const float xc = mn_x + (mx_x - mn_x) * local;
        ContourGroup clipped = clip_group_right(groups_[i], xc);
        if (!clipped.empty()) out.push_back(std::move(clipped));
    }
    return out;
}

MathText& MathText::set_latex(std::string latex) {
    latex_ = std::move(latex);
    rebuild();
    return *this;
}

MathText& MathText::set_font_size(float size) {
    font_size_ = size;
    rebuild();
    return *this;
}

MathText& MathText::set_fonts(std::shared_ptr<FontSet> fonts) {
    fonts_ = std::move(fonts);
    rebuild();
    return *this;
}

void MathText::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    if (const auto* t = dynamic_cast<const MathText*>(&other)) {
        groups_ = morph_groups(groups_, t->groups_, alpha);
    }
}

void MathText::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* ta = dynamic_cast<const MathText*>(&a);
    const auto* tb = dynamic_cast<const MathText*>(&b);
    if (ta && tb) {
        groups_ = morph_groups(ta->groups_, tb->groups_, alpha);
    }
}

void MathText::blend_matched(const MathText& a, const MathText& b, float alpha) {
    Mobject::blend(a, b, alpha);
    // 形变结果连同键一起更新：连续多次 TransformMatchingTex 还能接着匹配
    groups_ = morph_groups_matched(a.groups_, a.group_keys_, b.groups_, b.group_keys_, alpha,
                                   &group_keys_);
    group_keys_.resize(groups_.size());
}

std::unique_ptr<Mobject> MathText::clone() const {
    auto c = std::make_unique<MathText>();
    c->copy_state_from(*this);
    c->latex_ = latex_;
    c->font_size_ = font_size_;
    c->fonts_ = fonts_;
    c->width_ = width_;
    c->height_ = height_;
    c->align_ = align_;
    c->groups_ = groups_;
    c->group_keys_ = group_keys_;
    return c;
}

void MathText::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* t = dynamic_cast<const MathText*>(&other)) {
        groups_ = t->groups_;
        group_keys_ = t->group_keys_;
        width_ = t->width_;
        height_ = t->height_;
    }
}

Mobject& MathText::map_points(const std::function<Vec2(const Vec2&)>& fn) {
    if (!fn) return *this;
    Mobject::map_points(fn);
    for (ContourGroup& group : groups_) {
        for (Contour& contour : group) {
            for (Vec2& p : contour) p = fn(p);
        }
    }
    return *this;
}

// ---------------------------------------------------------------------------
// 工厂
// ---------------------------------------------------------------------------

MobjectHandle make_text(std::string content, float font_size, std::shared_ptr<FontSet> fonts) {
    if (!fonts) fonts = FontSet::load_default();
    return MobjectHandle(std::make_shared<Text>(std::move(content), font_size, std::move(fonts)));
}

MobjectHandle make_math_text(std::string latex, float font_size, std::shared_ptr<FontSet> fonts) {
    if (!fonts) fonts = FontSet::load_default();
    return MobjectHandle(std::make_shared<MathText>(std::move(latex), font_size, std::move(fonts)));
}

MobjectHandle make_text(std::string content, const TextStyle& style,
                        std::shared_ptr<FontSet> fonts) {
    if (!fonts) fonts = FontSet::load_default();
    auto t = std::make_shared<Text>(std::move(content), style.font_size, std::move(fonts));
    t->set_family(style.family);
    t->set_color(style.color);
    t->set_opacity(style.opacity);
    t->set_alignment(style.alignment);
    return MobjectHandle(std::move(t));
}

MobjectHandle make_math_text(std::string latex, const TextStyle& style,
                             std::shared_ptr<FontSet> fonts) {
    if (!fonts) fonts = FontSet::load_default();
    auto t = std::make_shared<MathText>(std::move(latex), style.font_size, std::move(fonts));
    t->set_color(style.color);
    t->set_opacity(style.opacity);
    t->set_alignment(style.alignment);
    return MobjectHandle(std::move(t));
}

}  // namespace mathanim
