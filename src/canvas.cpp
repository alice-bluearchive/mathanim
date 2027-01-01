#include "mathanim/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "mathanim/png.hpp"
#include "mathanim/image.hpp"

namespace mathanim {

namespace {
constexpr int kSubSamples = 4;  // 每个像素行 4 条子扫描线（垂直抗锯齿）
}

Canvas::Canvas(int width, int height, const Color& background)
    : width_(width), height_(height) {
    pixels_.assign(static_cast<std::size_t>(width_) * height_ * 4, 0);
    coverage_.assign(static_cast<std::size_t>(width_) * height_, 0.0f);
    clear(background);
    set_viewport(center_, world_width_);
}

void Canvas::clear(const Color& background) {
    transparent_ = background.a < 0.999f;
    const auto r = static_cast<std::uint8_t>(std::clamp(background.r, 0.0f, 1.0f) * 255.0f);
    const auto g = static_cast<std::uint8_t>(std::clamp(background.g, 0.0f, 1.0f) * 255.0f);
    const auto b = static_cast<std::uint8_t>(std::clamp(background.b, 0.0f, 1.0f) * 255.0f);
    const auto a = static_cast<std::uint8_t>(std::clamp(background.a, 0.0f, 1.0f) * 255.0f);
    for (std::size_t i = 0; i < pixels_.size(); i += 4) {
        pixels_[i + 0] = r;
        pixels_[i + 1] = g;
        pixels_[i + 2] = b;
        pixels_[i + 3] = a;
    }
    if (depth_enabled_) {
        zbuf_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_),
                     std::numeric_limits<float>::max());
    } else {
        zbuf_.clear();
    }
}

void Canvas::enable_depth_buffer(bool on) {
    depth_enabled_ = on;
    if (on) {
        zbuf_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_),
                     std::numeric_limits<float>::max());
    } else {
        zbuf_.clear();
    }
}

// ---------------------------------------------------------------------------
// 逐像素深度缓冲填充（3D z-buffer）
// ---------------------------------------------------------------------------

/// 单个三角形的光栅化 + 深度插值 + 深度测试（小深度 = 更近 = 通过测试）
static void raster_triangle_z(std::vector<float>& zbuf, std::vector<std::uint8_t>& pixels,
                              int w, int h, Vec2 a, Vec2 b, Vec2 c, float da, float db,
                              float dc, const Color& color, bool write_depth) {
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::abs(area) < 1e-9f) return;  // 退化三角形
    const float inv_area = 1.0f / area;

    float min_x = std::min(a.x, std::min(b.x, c.x));
    float max_x = std::max(a.x, std::max(b.x, c.x));
    float min_y = std::min(a.y, std::min(b.y, c.y));
    float max_y = std::max(a.y, std::max(b.y, c.y));
    int x0 = std::max(0, static_cast<int>(std::floor(min_x)));
    int x1 = std::min(w - 1, static_cast<int>(std::ceil(max_x)));
    int y0 = std::max(0, static_cast<int>(std::floor(min_y)));
    int y1 = std::min(h - 1, static_cast<int>(std::ceil(max_y)));
    if (x0 > x1 || y0 > y1) return;

    constexpr float kEps = -1e-4f;  // 边界上（共享边/顶点）的像素允许通过
    const float sa = color.a;
    const bool opaque = sa >= 0.999f;
    const auto sr = static_cast<float>(color.r * 255.0f);
    const auto sg = static_cast<float>(color.g * 255.0f);
    const auto sb = static_cast<float>(color.b * 255.0f);

    for (int y = y0; y <= y1; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            // 重心坐标（edge function，面积归一）：
            // 内点的 cross(b-p, c-p) 与 cross(b-a, c-a) 同号，所以除法后天然 > 0，
            // winding 方向（含像素坐标 y 向下的翻转）不需要额外处理
            const float e_a = (b.x - px) * (c.y - py) - (b.y - py) * (c.x - px);
            const float e_b = (c.x - px) * (a.y - py) - (c.y - py) * (a.x - px);
            const float e_c = (a.x - px) * (b.y - py) - (a.y - py) * (b.x - px);
            const float w_a = e_a * inv_area;
            const float w_b = e_b * inv_area;
            const float w_c = e_c * inv_area;
            if (w_a < kEps || w_b < kEps || w_c < kEps) continue;

            const float depth = w_a * da + w_b * db + w_c * dc;
            const std::size_t zi = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + x;
            if (depth >= zbuf[zi]) continue;  // 在已画像素的后面：被深度测试剔除

            const std::size_t idx = zi * 4;
            if (opaque || sa <= 0.0f) {
                // 不透明：直接覆盖
                pixels[idx + 0] = static_cast<std::uint8_t>(std::clamp(sr, 0.0f, 255.0f));
                pixels[idx + 1] = static_cast<std::uint8_t>(std::clamp(sg, 0.0f, 255.0f));
                pixels[idx + 2] = static_cast<std::uint8_t>(std::clamp(sb, 0.0f, 255.0f));
                pixels[idx + 3] = 255;
            } else {
                // 半透明：alpha over 合成，不写深度（后面的半透明层仍可叠加）
                const float da_px = static_cast<float>(pixels[idx + 3]) / 255.0f;
                const float out_a = sa + da_px * (1.0f - sa);
                const float src_w = sa / out_a;
                const float dst_w = da_px * (1.0f - sa) / out_a;
                const float dr = static_cast<float>(pixels[idx + 0]);
                const float dg = static_cast<float>(pixels[idx + 1]);
                const float db_px = static_cast<float>(pixels[idx + 2]);
                pixels[idx + 0] = static_cast<std::uint8_t>(
                    std::clamp(sr * src_w + dr * dst_w, 0.0f, 255.0f));
                pixels[idx + 1] = static_cast<std::uint8_t>(
                    std::clamp(sg * src_w + dg * dst_w, 0.0f, 255.0f));
                pixels[idx + 2] = static_cast<std::uint8_t>(
                    std::clamp(sb * src_w + db_px * dst_w, 0.0f, 255.0f));
                pixels[idx + 3] = static_cast<std::uint8_t>(
                    std::clamp(out_a * 255.0f, 0.0f, 255.0f));
            }
            if (write_depth) zbuf[zi] = depth;
        }
    }
}

void Canvas::fill_contours_depth(const ContourGroup& contours, const std::vector<float>& depths,
                                 const Color& color, bool write_depth) {
    if (!depth_enabled_ || contours.empty() || contours[0].size() < 3 ||
        depths.size() < contours[0].size()) {
        fill_contours(contours, color);  // 不支持深度 / 数据不齐时退化为普通填充
        return;
    }
    // 顶点换算到像素坐标
    std::vector<Vec2> px;
    px.reserve(contours[0].size());
    for (const Vec2& q : contours[0]) px.push_back(world_to_pixel(q));
    // 扇形三角化（凸多边形 / 参数曲面四边形面都适用）
    const std::size_t n = px.size();
    for (std::size_t k = 1; k + 1 < n; ++k) {
        raster_triangle_z(zbuf_, pixels_, width_, height_, px[0], px[k], px[k + 1], depths[0],
                          depths[k], depths[k + 1], color, write_depth);
    }
}

void Canvas::set_viewport(const Vec2& center, float world_width) {
    center_ = center;
    world_width_ = world_width > 1e-6f ? world_width : 1.0f;
    px_per_unit_ = static_cast<float>(width_) / world_width_;
}

Vec2 Canvas::world_to_pixel(const Vec2& p) const {
    return Vec2{(p.x - center_.x) * px_per_unit_ + static_cast<float>(width_) * 0.5f,
                static_cast<float>(height_) * 0.5f - (p.y - center_.y) * px_per_unit_};
}

Vec2 Canvas::pixel_to_world(const Vec2& p) const {
    return Vec2{(p.x - static_cast<float>(width_) * 0.5f) / px_per_unit_ + center_.x,
                (static_cast<float>(height_) * 0.5f - p.y) / px_per_unit_ + center_.y};
}

namespace {

/// 取路径上弧长区间 [t0, t1]（0~1）对应的一段，用于逐渐画出 / 局部显示 / 滑过闪光
std::vector<Vec2> partial_path_range(const std::vector<Vec2>& points, float t0, float t1) {
    if (points.size() < 2) return {};
    t0 = std::clamp(t0, 0.0f, 1.0f);
    t1 = std::clamp(t1, 0.0f, 1.0f);
    if (t1 <= t0 + 1e-6f) return {};
    if (t0 <= 1e-6f && t1 >= 1.0f - 1e-6f) return points;

    float total = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i) {
        total += (points[i] - points[i - 1]).length();
    }
    if (total <= 1e-9f) return {};
    const float a = total * t0;
    const float b = total * t1;

    std::vector<Vec2> out;
    out.reserve(points.size() + 2);
    float acc = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const Vec2& p0 = points[i - 1];
        const Vec2& p1 = points[i];
        const float seg = (p1 - p0).length();
        if (seg <= 1e-12f) continue;
        const float s0 = acc;
        const float s1 = acc + seg;
        acc = s1;
        if (s1 < a) continue;
        if (s0 > b) break;
        const float u0 = std::max(a, s0);
        const float u1 = std::min(b, s1);
        if (u1 < u0) continue;
        const Vec2 q0 = lerp(p0, p1, (u0 - s0) / seg);
        const Vec2 q1 = lerp(p0, p1, (u1 - s0) / seg);
        if (out.empty() || (q0 - out.back()).length() > 1e-9f) out.push_back(q0);
        if ((q1 - out.back()).length() > 1e-9f) out.push_back(q1);
    }
    return out;
}

}  // namespace

namespace {

/// 像素包围盒 → 画布内的整数矩形（外扩 1 像素留给抗锯齿边缘）；完全落在画布外返回 false
bool clip_bounds(float min_x, float min_y, float max_x, float max_y, int width, int height,
                 int& x0, int& y0, int& x1, int& y1) {
    x0 = static_cast<int>(std::floor(min_x)) - 1;
    y0 = static_cast<int>(std::floor(min_y)) - 1;
    x1 = static_cast<int>(std::ceil(max_x)) + 1;
    y1 = static_cast<int>(std::ceil(max_y)) + 1;
    if (x1 < 0 || y1 < 0 || x0 >= width || y0 >= height) return false;
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(width - 1, x1);
    y1 = std::min(height - 1, y1);
    return x0 <= x1 && y0 <= y1;
}

/// 只清矩形内的覆盖率缓冲（不再每次整幅 memset）
void clear_rect(std::vector<float>& coverage, int width, int x0, int y0, int x1, int y1) {
    for (int y = y0; y <= y1; ++y) {
        float* row = coverage.data() + static_cast<std::size_t>(y) * width;
        std::fill(row + x0, row + x1 + 1, 0.0f);
    }
}

}  // namespace

void Canvas::rasterize(const std::vector<Vec2>& pixel_pts, float* coverage, bool additive) const {
    if (pixel_pts.size() < 3) return;

    float min_x = pixel_pts[0].x, max_x = pixel_pts[0].x;
    float min_y = pixel_pts[0].y, max_y = pixel_pts[0].y;
    for (const Vec2& p : pixel_pts) {
        min_x = std::min(min_x, p.x);
        max_x = std::max(max_x, p.x);
        min_y = std::min(min_y, p.y);
        max_y = std::max(max_y, p.y);
    }
    const int y0 = std::max(0, static_cast<int>(std::floor(min_y)));
    const int y1 = std::min(height_ - 1, static_cast<int>(std::ceil(max_y)));
    if (y0 > y1) return;

    std::vector<float> crossings;
    crossings.reserve(pixel_pts.size());

    for (int y = y0; y <= y1; ++y) {
        for (int s = 0; s < kSubSamples; ++s) {
            const float sy = static_cast<float>(y) + (static_cast<float>(s) + 0.5f) /
                                                        static_cast<float>(kSubSamples);
            crossings.clear();
            for (std::size_t i = 0; i < pixel_pts.size(); ++i) {
                const Vec2& a = pixel_pts[i];
                const Vec2& b = pixel_pts[(i + 1) % pixel_pts.size()];
                if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                    const float t = (sy - a.y) / (b.y - a.y);
                    crossings.push_back(a.x + t * (b.x - a.x));
                }
            }
            if (crossings.size() < 2) continue;
            std::sort(crossings.begin(), crossings.end());

            for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
                float xa = crossings[k];
                float xb = crossings[k + 1];
                xa = std::max(xa, 0.0f);
                xb = std::min(xb, static_cast<float>(width_));
                if (xb <= xa) continue;

                const int ia = static_cast<int>(std::floor(xa));
                int ib = static_cast<int>(std::floor(xb - 1e-6f));
                if (ib < ia) ib = ia;
                if (ia >= width_) continue;
                if (ib >= width_) ib = width_ - 1;

                const float inv_k = 1.0f / static_cast<float>(kSubSamples);
                auto add = [&](int px, float value) {
                    if (px < 0 || px >= width_) return;
                    const float v = value * inv_k;
                    float& c = coverage[static_cast<std::size_t>(y) * width_ + px];
                    c = additive ? (c + v) : std::max(c, v);
                };

                if (ia == ib) {
                    add(ia, xb - xa);
                } else {
                    add(ia, static_cast<float>(ia + 1) - xa);
                    for (int px = ia + 1; px < ib; ++px) add(px, 1.0f);
                    add(ib, xb - static_cast<float>(ib));
                }
            }
        }
    }
}

void Canvas::rasterize_multi(const std::vector<std::vector<Vec2>>& pixel_contours,
                              float* coverage) const {
    if (pixel_contours.empty()) return;

    // 所有轮廓的包围盒
    float min_x = pixel_contours[0][0].x, max_x = pixel_contours[0][0].x;
    float min_y = pixel_contours[0][0].y, max_y = pixel_contours[0][0].y;
    for (const auto& contour : pixel_contours) {
        for (const Vec2& p : contour) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    const int y0 = std::max(0, static_cast<int>(std::floor(min_y)));
    const int y1 = std::min(height_ - 1, static_cast<int>(std::ceil(max_y)));
    if (y0 > y1) return;

    std::vector<float> crossings;
    for (int y = y0; y <= y1; ++y) {
        for (int s = 0; s < kSubSamples; ++s) {
            const float sy = static_cast<float>(y) + (static_cast<float>(s) + 0.5f) /
                                                        static_cast<float>(kSubSamples);
            crossings.clear();
            // 整组轮廓的交点一起收集 → 偶奇规则天然挖出孔洞
            for (const auto& contour : pixel_contours) {
                const std::size_t n = contour.size();
                if (n < 2) continue;
                for (std::size_t i = 0; i < n; ++i) {
                    const Vec2& a = contour[i];
                    const Vec2& b = contour[(i + 1) % n];
                    if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                        const float t = (sy - a.y) / (b.y - a.y);
                        crossings.push_back(a.x + t * (b.x - a.x));
                    }
                }
            }
            if (crossings.size() < 2) continue;
            std::sort(crossings.begin(), crossings.end());

            for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
                float xa = crossings[k];
                float xb = crossings[k + 1];
                xa = std::max(xa, 0.0f);
                xb = std::min(xb, static_cast<float>(width_));
                if (xb <= xa) continue;

                const int ia = static_cast<int>(std::floor(xa));
                int ib = static_cast<int>(std::floor(xb - 1e-6f));
                if (ib < ia) ib = ia;
                if (ia >= width_) continue;
                if (ib >= width_) ib = width_ - 1;

                const float inv_k = 1.0f / static_cast<float>(kSubSamples);
                auto add = [&](int px, float value) {
                    if (px < 0 || px >= width_) return;
                    const float v = value * inv_k;
                    float& c = coverage[static_cast<std::size_t>(y) * width_ + px];
                    c = std::min(1.0f, c + v);
                };

                if (ia == ib) {
                    add(ia, xb - xa);
                } else {
                    add(ia, static_cast<float>(ia + 1) - xa);
                    for (int px = ia + 1; px < ib; ++px) add(px, 1.0f);
                    add(ib, xb - static_cast<float>(ib));
                }
            }
        }
    }
}

void Canvas::fill_contours(const ContourGroup& contours, const Color& color) {
    std::vector<std::vector<Vec2>> px;
    px.reserve(contours.size());
    for (const auto& contour : contours) {
        if (contour.size() < 3) continue;
        std::vector<Vec2> p;
        p.reserve(contour.size());
        for (const Vec2& q : contour) p.push_back(world_to_pixel(q));
        px.push_back(std::move(p));
    }
    if (px.empty()) return;

    // 只清空 / 只合成这些轮廓实际覆盖的像素矩形。
    // 以前每次调用都整幅 memset + 全画布扫描：一张 1000+ 字形的海报
    // （1400×2100）每帧要约 30 亿次像素操作，慢到 6 秒/帧；字形实际只占
    // 几十×几十像素，改成按包围盒处理后结果逐像素一致、速度提升两个数量级。
    float min_x = px[0][0].x, max_x = min_x;
    float min_y = px[0][0].y, max_y = min_y;
    for (const auto& contour : px) {
        for (const Vec2& p : contour) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!clip_bounds(min_x, min_y, max_x, max_y, width_, height_, x0, y0, x1, y1)) return;

    clear_rect(coverage_, width_, x0, y0, x1, y1);
    rasterize_multi(px, coverage_.data());
    composite(coverage_.data(), color, x0, y0, x1, y1);
}

void Canvas::composite(const float* coverage, const Color& color, int x0, int y0, int x1, int y1) {
    const float alpha_scale = std::clamp(color.a, 0.0f, 1.0f);
    if (alpha_scale <= 0.0f) return;

    const auto sr = static_cast<int>(std::clamp(color.r, 0.0f, 1.0f) * 255.0f + 0.5f);
    const auto sg = static_cast<int>(std::clamp(color.g, 0.0f, 1.0f) * 255.0f + 0.5f);
    const auto sb = static_cast<int>(std::clamp(color.b, 0.0f, 1.0f) * 255.0f + 0.5f);

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float c = coverage[static_cast<std::size_t>(y) * width_ + x];
            if (c <= 0.001f) continue;
            const float a = std::min(1.0f, c) * alpha_scale;
            const std::size_t idx = (static_cast<std::size_t>(y) * width_ + x) * 4;
            const float da = static_cast<float>(pixels_[idx + 3]) / 255.0f;
            const float out_a = a + da * (1.0f - a);
            if (out_a <= 1e-6f) {
                pixels_[idx + 0] = pixels_[idx + 1] = pixels_[idx + 2] = pixels_[idx + 3] = 0;
                continue;
            }
            const float inv = 1.0f - a;
            const float dst_w = da * inv / out_a;
            const float src_w = a / out_a;
            pixels_[idx + 0] = static_cast<std::uint8_t>(std::clamp(
                sr * src_w + pixels_[idx + 0] * dst_w, 0.0f, 255.0f));
            pixels_[idx + 1] = static_cast<std::uint8_t>(std::clamp(
                sg * src_w + pixels_[idx + 1] * dst_w, 0.0f, 255.0f));
            pixels_[idx + 2] = static_cast<std::uint8_t>(std::clamp(
                sb * src_w + pixels_[idx + 2] * dst_w, 0.0f, 255.0f));
            pixels_[idx + 3] = static_cast<std::uint8_t>(
                std::clamp(out_a * 255.0f + 0.5f, 0.0f, 255.0f));
        }
    }
}

void Canvas::fill_polygon(const std::vector<Vec2>& pts, const Color& color) {
    if (pts.size() < 3) return;

    std::vector<Vec2> px;
    px.reserve(pts.size());
    for (const Vec2& p : pts) px.push_back(world_to_pixel(p));

    float min_x = px[0].x, max_x = px[0].x;
    float min_y = px[0].y, max_y = px[0].y;
    for (const Vec2& p : px) {
        min_x = std::min(min_x, p.x);
        max_x = std::max(max_x, p.x);
        min_y = std::min(min_y, p.y);
        max_y = std::max(max_y, p.y);
    }
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!clip_bounds(min_x, min_y, max_x, max_y, width_, height_, x0, y0, x1, y1)) return;

    clear_rect(coverage_, width_, x0, y0, x1, y1);
    rasterize(px, coverage_.data(), true);
    composite(coverage_.data(), color, x0, y0, x1, y1);
}

void Canvas::stroke_path(const std::vector<Vec2>& pts, float width, const Color& color,
                          bool closed) {
    if (pts.size() < 2 || width <= 0.0f) return;

    const float half = width * 0.5f;

    // 包围盒：整条折线的像素范围 + 半个线宽（外扩后只用合成这一块）
    float min_x = 1e30f, max_x = -1e30f;
    float min_y = 1e30f, max_y = -1e30f;
    for (const Vec2& p : pts) {
        const Vec2 q = world_to_pixel(p);
        min_x = std::min(min_x, q.x);
        max_x = std::max(max_x, q.x);
        min_y = std::min(min_y, q.y);
        max_y = std::max(max_y, q.y);
    }
    const float pad = half * px_per_unit_ + 1.0f;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!clip_bounds(min_x - pad, min_y - pad, max_x + pad, max_y + pad, width_, height_, x0, y0,
                     x1, y1)) {
        return;
    }

    clear_rect(coverage_, width_, x0, y0, x1, y1);

    const std::size_t n = pts.size();
    const std::size_t seg_count = closed ? n : n - 1;
    for (std::size_t i = 0; i < seg_count; ++i) {
        const Vec2& a = pts[i];
        const Vec2& b = pts[(i + 1) % n];
        const Vec2 delta = b - a;
        const float len = delta.length();
        if (len < 1e-6f) continue;
        const Vec2 dir = delta / len;
        const Vec2 normal = dir.perp() * half;

        std::vector<Vec2> quad = {world_to_pixel(a + normal), world_to_pixel(b + normal),
                                  world_to_pixel(b - normal), world_to_pixel(a - normal)};
        rasterize(quad, coverage_.data(), true);
    }

    composite(coverage_.data(), color, x0, y0, x1, y1);
}

void Canvas::draw_mobject(const Mobject& m) {
    draw_object(m, Vec2{0.0f, 0.0f}, 1.0f, 0.0f, 1.0f);
}

void Canvas::draw_object(const Mobject& m, const Vec2& parent_pos, float parent_scale,
                         float parent_angle, float parent_opacity) {
    // 组合体的不透明度向下传递：整组 FadeIn/FadeOut（或 Create 时的淡入）才能作用于子对象
    const float opacity = m.opacity() * parent_opacity;
    if (opacity <= 0.001f) return;

    // 父变换 ∘ 自身变换
    const float pc = std::cos(parent_angle);
    const float ps = std::sin(parent_angle);
    const Vec2 scaled_parent_pos{parent_pos.x * parent_scale, parent_pos.y * parent_scale};
    const Vec2 rotated_parent_pos{scaled_parent_pos.x * pc - scaled_parent_pos.y * ps,
                                  scaled_parent_pos.x * ps + scaled_parent_pos.y * pc};
    const Vec2 effective_pos = rotated_parent_pos + m.position();

    const float scale = parent_scale * m.scale_factor();
    const float angle = parent_angle + m.rotation();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    auto to_world = [&](const Vec2& p) {
        const Vec2 scaled{p.x * scale, p.y * scale};
        return Vec2{scaled.x * c - scaled.y * s, scaled.x * s + scaled.y * c} + effective_pos;
    };

    // 位图对象：按逆变换逐像素双线性采样（支持缩放 / 旋转 / 子像素位置）
    if (const auto* imgm = dynamic_cast<const ImageMobject*>(&m)) {
        const png::PngImage& im = imgm->image();
        if (!im.valid() || scale <= 1e-6f) return;
        const float iw = static_cast<float>(im.width);
        const float ih = static_cast<float>(im.height);
        const float hw = imgm->width() * 0.5f;
        const float hh = imgm->height() * 0.5f;
        // 四角求像素包围盒
        const Vec2 corners[4] = {to_world({-hw, -hh}), to_world({hw, -hh}),
                                 to_world({hw, hh}),   to_world({-hw, hh})};
        float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
        for (const Vec2& q : corners) {
            const Vec2 px = world_to_pixel(q);
            minx = std::min(minx, px.x);
            maxx = std::max(maxx, px.x);
            miny = std::min(miny, px.y);
            maxy = std::max(maxy, px.y);
        }
        const int x0 = std::max(0, static_cast<int>(std::floor(minx)) - 1);
        const int y0 = std::max(0, static_cast<int>(std::floor(miny)) - 1);
        const int x1 = std::min(width_ - 1, static_cast<int>(std::ceil(maxx)) + 1);
        const int y1 = std::min(height_ - 1, static_cast<int>(std::ceil(maxy)) + 1);
        const float inv_scale = 1.0f / scale;
        for (int py = y0; py <= y1; ++py) {
            for (int px = x0; px <= x1; ++px) {
                const Vec2 w = pixel_to_world(Vec2{static_cast<float>(px) + 0.5f,
                                                   static_cast<float>(py) + 0.5f});
                const Vec2 d = w - effective_pos;
                const float lx = (d.x * c + d.y * s) * inv_scale;
                const float ly = (-d.x * s + d.y * c) * inv_scale;
                if (lx < -hw - 1e-4f || lx > hw + 1e-4f || ly < -hh - 1e-4f || ly > hh + 1e-4f)
                    continue;
                // 世界本地坐标 → 图像像素坐标（图像 y 向下）
                const float u = (lx + hw) / imgm->width() * iw - 0.5f;
                const float v = (hh - ly) / imgm->height() * ih - 0.5f;
                const int ix0 = static_cast<int>(std::floor(u));
                const int iy0 = static_cast<int>(std::floor(v));
                const float fx = u - static_cast<float>(ix0);
                const float fy = v - static_cast<float>(iy0);
                float acc[4] = {0, 0, 0, 0};
                for (int j = 0; j < 2; ++j) {
                    for (int i = 0; i < 2; ++i) {
                        const int sx = std::clamp(ix0 + i, 0, im.width - 1);
                        const int sy = std::clamp(iy0 + j, 0, im.height - 1);
                        const float wgt = (i ? fx : 1.0f - fx) * (j ? fy : 1.0f - fy);
                        const std::uint8_t* sp = &im.rgba[(static_cast<std::size_t>(sy) * im.width +
                                                           static_cast<std::size_t>(sx)) * 4];
                        for (int k = 0; k < 4; ++k) acc[k] += sp[k] * wgt;
                    }
                }
                const float sa = (acc[3] / 255.0f) * opacity;
                if (sa <= 0.001f) continue;
                const std::size_t di = (static_cast<std::size_t>(py) * width_ + px) * 4;
                const float da = static_cast<float>(pixels_[di + 3]) / 255.0f;
                const float out_a = sa + da * (1.0f - sa);
                if (out_a <= 1e-6f) continue;
                const float src_w = sa / out_a;
                const float dst_w = da * (1.0f - sa) / out_a;
                for (int k = 0; k < 3; ++k) {
                    pixels_[di + k] = static_cast<std::uint8_t>(std::clamp(
                        acc[k] * opacity * src_w + pixels_[di + k] * dst_w, 0.0f, 255.0f));
                }
                pixels_[di + 3] = static_cast<std::uint8_t>(
                    std::clamp(out_a * 255.0f + 0.5f, 0.0f, 255.0f));
            }
        }
        return;
    }

    std::vector<Vec2> pts;
    pts.reserve(m.points().size());
    for (const Vec2& p : m.points()) pts.push_back(to_world(p));

    const float draw_lo = m.draw_start();
    const float draw_hi = m.draw_progress();
    const bool partial = draw_lo > 1e-4f || draw_hi < 0.999f;

    // 轮廓组（文字字形等）：每组内部 even-odd 填充，组间互不影响
    // Text / MathText 的 fill_groups() 已按 [draw_lo, draw_hi] 切好要显示的字形
    const std::vector<ContourGroup> groups = m.fill_groups();
    if (!groups.empty()) {
        for (const auto& group : groups) {
            ContourGroup gp;
            gp.reserve(group.size());
            for (const auto& contour : group) {
                std::vector<Vec2> cp;
                cp.reserve(contour.size());
                for (const Vec2& q : contour) cp.push_back(to_world(q));
                gp.push_back(std::move(cp));
            }
            if (gp.empty()) continue;
            Color fill_color = m.color();
            fill_color.a = fill_color.a * opacity;
            fill_contours(gp, fill_color);
        }
        // 轮廓组对象（文字）不再走下面的折线描边分支
        for (const auto& child : m.children()) {
            if (child) draw_object(*child, effective_pos, scale, angle, opacity);
        }
        return;
    }

    if (m.filled() && !partial) {
        Color fill_color = m.color();
        fill_color.a = fill_color.a * opacity;
        fill_polygon(pts, fill_color);
    }

    if (m.stroke_width() > 0.0f || partial) {
        Color stroke_color = m.stroke_width() > 0.0f ? m.stroke_color() : m.color();
        stroke_color.a = stroke_color.a * opacity;
        const float stroke_w =
            m.stroke_width() > 0.0f ? m.stroke_width() : std::max(0.015f, 0.01f);
        if (partial) {
            // 局部区间：开折线描边（避免把首尾错误连一条弦）
            const std::vector<Vec2> sub = partial_path_range(pts, draw_lo, draw_hi);
            if (sub.size() >= 2) stroke_path(sub, stroke_w, stroke_color, false);
        } else {
            stroke_path(pts, stroke_w, stroke_color, true);
        }
    }

    // 附加子路径（例如箭头头部）
    for (const auto& sub : m.extra_paths()) {
        std::vector<Vec2> sp;
        sp.reserve(sub.size());
        for (const Vec2& p : sub) sp.push_back(to_world(p));
        if (sp.size() < 2) continue;
        Color stroke_color = m.stroke_width() > 0.0f ? m.stroke_color() : m.color();
        stroke_color.a = stroke_color.a * opacity;
        const float w = std::max(m.stroke_width(), 0.015f);
        if (partial) {
            const std::vector<Vec2> seg = partial_path_range(sp, draw_lo, draw_hi);
            if (seg.size() >= 2) stroke_path(seg, w, stroke_color, false);
        } else {
            stroke_path(sp, w, stroke_color, false);
        }
    }

    for (const auto& child : m.children()) {
        if (child) draw_object(*child, effective_pos, scale, angle, opacity);
    }
}

void Canvas::blit(const Canvas& src, int dst_x, int dst_y) {
    if (src.width_ <= 0 || src.height_ <= 0) return;
    for (int sy = 0; sy < src.height_; ++sy) {
        const int dy = dst_y + sy;
        if (dy < 0 || dy >= height_) continue;
        const int sx0 = std::max(0, -dst_x);
        const int sx1 = std::min(src.width_, width_ - dst_x);
        if (sx1 <= sx0) continue;
        const std::uint8_t* srow =
            src.pixels_.data() + (static_cast<std::size_t>(sy) * src.width_ + sx0) * 4;
        std::uint8_t* drow =
            pixels_.data() + (static_cast<std::size_t>(dy) * width_ + (dst_x + sx0)) * 4;
        std::copy(srow, srow + static_cast<std::size_t>(sx1 - sx0) * 4, drow);
    }
}

void Canvas::stroke_rect_px(int x0, int y0, int x1, int y1, float thickness,
                            const Color& color) {
    if (thickness <= 0.0f) return;
    const float a = std::clamp(color.a, 0.0f, 1.0f);
    if (a <= 0.0f) return;
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    const int t = std::max(1, static_cast<int>(std::lround(thickness)));
    const float cr = std::clamp(color.r, 0.0f, 1.0f) * 255.0f;
    const float cg = std::clamp(color.g, 0.0f, 1.0f) * 255.0f;
    const float cb = std::clamp(color.b, 0.0f, 1.0f) * 255.0f;
    const float inv = 1.0f - a;

    auto blend_rect = [&](int rx0, int ry0, int rx1, int ry1) {
        rx0 = std::max(rx0, 0);
        ry0 = std::max(ry0, 0);
        rx1 = std::min(rx1, width_ - 1);
        ry1 = std::min(ry1, height_ - 1);
        for (int y = ry0; y <= ry1; ++y) {
            for (int x = rx0; x <= rx1; ++x) {
                const std::size_t idx = (static_cast<std::size_t>(y) * width_ + x) * 4;
                const float da = static_cast<float>(pixels_[idx + 3]) / 255.0f;
                const float out_a = a + da * inv;
                if (out_a <= 1e-6f) continue;
                const float sw = a / out_a;
                const float dw = da * inv / out_a;
                pixels_[idx + 0] = static_cast<std::uint8_t>(
                    std::clamp(cr * sw + pixels_[idx + 0] * dw, 0.0f, 255.0f));
                pixels_[idx + 1] = static_cast<std::uint8_t>(
                    std::clamp(cg * sw + pixels_[idx + 1] * dw, 0.0f, 255.0f));
                pixels_[idx + 2] = static_cast<std::uint8_t>(
                    std::clamp(cb * sw + pixels_[idx + 2] * dw, 0.0f, 255.0f));
                pixels_[idx + 3] = static_cast<std::uint8_t>(
                    std::clamp(out_a * 255.0f + 0.5f, 0.0f, 255.0f));
            }
        }
    };
    blend_rect(x0, y0, x1, y0 + t - 1);
    blend_rect(x0, y1 - t + 1, x1, y1);
    blend_rect(x0, y0, x0 + t - 1, y1);
    blend_rect(x1 - t + 1, y0, x1, y1);
}

std::vector<std::uint8_t> Canvas::to_png_bytes() const {
    if (transparent_) return png::encode_png_rgba(pixels_, width_, height_);
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(width_) * height_ * 3);
    for (std::size_t i = 0, j = 0; i < pixels_.size(); i += 4, j += 3) {
        rgb[j + 0] = pixels_[i + 0];
        rgb[j + 1] = pixels_[i + 1];
        rgb[j + 2] = pixels_[i + 2];
    }
    return png::encode_png_rgb(rgb, width_, height_);
}

std::vector<std::uint8_t> Canvas::to_idat_zlib() const {
    if (transparent_) return png::compress_scanlines_rgba(pixels_, width_, height_);
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(width_) * height_ * 3);
    for (std::size_t i = 0, j = 0; i < pixels_.size(); i += 4, j += 3) {
        rgb[j + 0] = pixels_[i + 0];
        rgb[j + 1] = pixels_[i + 1];
        rgb[j + 2] = pixels_[i + 2];
    }
    return png::compress_scanlines(rgb, width_, height_);
}

bool Canvas::save_png(const std::string& path) const {
    return png::write_file(path, to_png_bytes());
}

}  // namespace mathanim
