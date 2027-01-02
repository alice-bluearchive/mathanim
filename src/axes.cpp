#include "mathanim/axes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

#include "mathanim/text.hpp"

namespace mathanim {

namespace {

/// 数字标签的文本：整数尽量按整数写，负数用 U+2212（真正的减号，不是连字符）
std::string format_number(double v) {
    if (std::fabs(v) < 1e-9) return "0";
    char buf[32];
    if (std::fabs(v) < 1e9 && std::fabs(v - std::round(v)) < 1e-6) {
        std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(std::llround(v)));
    } else {
        std::snprintf(buf, sizeof(buf), "%g", v);
    }
    std::string s(buf);
    if (!s.empty() && s[0] == '-') s.replace(0, 1, "\xE2\x88\x92");
    return s;
}

/// 区间内 step 的整数倍（用整数倍 k*step 算，避免浮点累积误差）
template <typename F>
void for_each_step(double lo, double hi, double step, F&& fn) {
    if (step <= 0.0) return;
    const long long k0 = static_cast<long long>(std::ceil(lo / step - 1e-9));
    const long long k1 = static_cast<long long>(std::floor(hi / step + 1e-9));
    for (long long k = k0; k <= k1; ++k) fn(static_cast<double>(k) * step);
}

}  // namespace

Axes::Axes(float x_min, float x_max, float y_min, float y_max, float width, float height)
    : x_min_(x_min),
      x_max_(x_max),
      y_min_(y_min),
      y_max_(y_max),
      width_(width),
      height_(height) {}

Vec2 Axes::to_screen(double x, double y) const {
    const double span_x = (x_max_ - x_min_) != 0.0 ? (x_max_ - x_min_) : 1.0;
    const double span_y = (y_max_ - y_min_) != 0.0 ? (y_max_ - y_min_) : 1.0;
    const double u = (x - x_min_) / span_x;
    const double v = (y - y_min_) / span_y;
    return Vec2{static_cast<float>(u * width_ - width_ * 0.5) + offset_.x,
                static_cast<float>(v * height_ - height_ * 0.5) + offset_.y};
}

Vec2 Axes::to_world(const Vec2& screen) const {
    const float u = (screen.x - offset_.x + width_ * 0.5f) / width_;
    const float v = (screen.y - offset_.y + height_ * 0.5f) / height_;
    const float span_x = (x_max_ - x_min_);
    const float span_y = (y_max_ - y_min_);
    return Vec2{x_min_ + u * span_x, y_min_ + v * span_y};
}

Axes& Axes::add_axes_lines(const Color& color, float width) {
    auto x_axis = std::make_shared<Line>(to_screen(x_min_, 0.0), to_screen(x_max_, 0.0));
    x_axis->set_fill(false).set_stroke(color, width);
    auto y_axis = std::make_shared<Line>(to_screen(0.0, y_min_), to_screen(0.0, y_max_));
    y_axis->set_fill(false).set_stroke(color, width);
    add_child(x_axis);
    add_child(y_axis);
    return *this;
}

Axes& Axes::add_ticks(double step, const Color& color, float size) {
    if (step <= 0.0) return *this;
    for (double x = std::ceil(x_min_ / step) * step; x <= x_max_ + 1e-6; x += step) {
        const Vec2 base = to_screen(x, 0.0);
        auto tick = std::make_shared<Line>(Vec2{base.x, base.y - size},
                                          Vec2{base.x, base.y + size});
        tick->set_fill(false).set_stroke(color, size * 0.25f);
        add_child(tick);
    }
    for (double y = std::ceil(y_min_ / step) * step; y <= y_max_ + 1e-6; y += step) {
        const Vec2 base = to_screen(0.0, y);
        auto tick = std::make_shared<Line>(Vec2{base.x - size, base.y},
                                          Vec2{base.x + size, base.y});
        tick->set_fill(false).set_stroke(color, size * 0.25f);
        add_child(tick);
    }
    return *this;
}

Axes& Axes::add_grid(double step, const Color& color, float width) {
    if (step <= 0.0) return *this;
    for (double x = std::ceil(x_min_ / step) * step; x <= x_max_ + 1e-6; x += step) {
        auto line = std::make_shared<Line>(to_screen(x, y_min_), to_screen(x, y_max_));
        line->set_fill(false).set_stroke(color, width);
        add_child(line);
    }
    for (double y = std::ceil(y_min_ / step) * step; y <= y_max_ + 1e-6; y += step) {
        auto line = std::make_shared<Line>(to_screen(x_min_, y), to_screen(x_max_, y));
        line->set_fill(false).set_stroke(color, width);
        add_child(line);
    }
    return *this;
}

std::unique_ptr<Mobject> Axes::clone() const {
    auto a = std::make_unique<Axes>(x_min_, x_max_, y_min_, y_max_, width_, height_);
    a->copy_state_from(*this);
    return a;
}

// ---------------------------------------------------------------------------
// Axes 作图辅助：参数用数学坐标，返回已按 axes.position() 定位的世界坐标对象
// ---------------------------------------------------------------------------

namespace {

/// Liang–Barsky：把线段 (x0,y0)-(x1,y1) 裁剪到矩形；返回 false 表示完全在范围外
bool clip_segment_rect(double x0, double y0, double x1, double y1, double xmin, double xmax,
                       double ymin, double ymax, double& ax, double& ay, double& bx, double& by) {
    double t0 = 0.0, t1 = 1.0;
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {x0 - xmin, xmax - x0, y0 - ymin, ymax - y0};
    for (int i = 0; i < 4; ++i) {
        if (std::fabs(p[i]) < 1e-12) {
            if (q[i] < 0.0) return false;
        } else {
            const double r = q[i] / p[i];
            if (p[i] < 0.0) {
                if (r > t1) return false;
                if (r > t0) t0 = r;
            } else {
                if (r < t0) return false;
                if (r < t1) t1 = r;
            }
        }
    }
    ax = x0 + t0 * dx;
    ay = y0 + t0 * dy;
    bx = x0 + t1 * dx;
    by = y0 + t1 * dy;
    return true;
}

/// 把裁剪后的可见线段（数学坐标）接成折线并映射成世界坐标 PathMobject：
/// 第一段放主路径（Create 可沿它生长），其余分段放 extra_paths_
MobjectHandle make_clipped_path(const Axes& axes, const std::vector<std::pair<Vec2, Vec2>>& segs,
                                const Color& color, float width) {
    std::vector<std::vector<Vec2>> polys;
    for (const auto& seg : segs) {
        if (polys.empty() || (polys.back().back() - seg.first).length() > 1e-4f) {
            polys.push_back({seg.first, seg.second});
        } else {
            polys.back().push_back(seg.second);
        }
    }
    auto path = std::make_shared<PathMobject>();
    path->set_fill(false).set_stroke(color, width);
    if (polys.empty()) return MobjectHandle(path);
    auto to_world = [&axes](const std::vector<Vec2>& poly) {
        std::vector<Vec2> out;
        out.reserve(poly.size());
        for (const Vec2& p : poly) out.push_back(axes.point(p.x, p.y));
        return out;
    };
    path->set_points(to_world(polys.front()));
    for (std::size_t i = 1; i < polys.size(); ++i) path->add_extra_path(to_world(polys[i]));
    return MobjectHandle(path);
}

}  // namespace

MobjectHandle Axes::plot_point(double x, double y, const Color& color, float radius) const {
    auto dot = std::make_shared<Dot>(radius);
    dot->move_to(point(x, y));
    dot->set_color(color);
    return MobjectHandle(dot);
}

MobjectHandle Axes::plot_points(const std::vector<Vec2>& points, const Color& color,
                                float radius) const {
    auto group = std::make_shared<Group>();
    for (const Vec2& p : points) {
        auto dot = std::make_shared<Dot>(radius);
        dot->move_to(point(p.x, p.y));
        dot->set_color(color);
        group->add(dot);
    }
    return MobjectHandle(group);
}

MobjectHandle Axes::plot_segment(double x1, double y1, double x2, double y2,
                                 const Color& color, float width) const {
    auto line = std::make_shared<Line>(point(x1, y1), point(x2, y2));
    line->set_fill(false).set_stroke(color, width);
    return MobjectHandle(line);
}

MobjectHandle Axes::plot_line(double x1, double y1, double x2, double y2, const Color& color,
                              float width) const {
    const double dx = x2 - x1;
    const double dy = y2 - y1;
    if (std::hypot(dx, dy) < 1e-9) return MobjectHandle();
    // 两点确定一条无限直线：先把线段向两端大幅延长，再裁剪到坐标系矩形
    const double k = 1e4;
    double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
    if (!clip_segment_rect(x1 - dx * k, y1 - dy * k, x2 + dx * k, y2 + dy * k, x_min_, x_max_,
                           y_min_, y_max_, ax, ay, bx, by)) {
        return MobjectHandle();
    }
    if (std::hypot(bx - ax, by - ay) < 1e-6) return MobjectHandle();
    auto line = std::make_shared<Line>(point(ax, ay), point(bx, by));
    line->set_fill(false).set_stroke(color, width);
    return MobjectHandle(line);
}

MobjectHandle Axes::plot_arrow(double x1, double y1, double x2, double y2, const Color& color,
                               float width) const {
    auto arrow = std::make_shared<Arrow>(point(x1, y1), point(x2, y2));
    arrow->set_fill(false).set_stroke(color, width);
    return MobjectHandle(arrow);
}

MobjectHandle Axes::plot_circle(double cx, double cy, double r, const Color& color, float width,
                                bool filled, int samples) const {
    const int n = std::max(8, samples);
    auto path = std::make_shared<PathMobject>();
    std::vector<Vec2> pts;
    pts.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double a = 2.0 * PI * static_cast<double>(i) / static_cast<double>(n);
        pts.push_back(point(cx + r * std::cos(a), cy + r * std::sin(a)));
    }
    path->set_points(std::move(pts));
    path->set_fill(filled).set_stroke(color, width);
    if (filled) path->set_color(color);
    return MobjectHandle(path);
}

MobjectHandle Axes::plot_polygon(const std::vector<Vec2>& vertices, const Color& color,
                                 float width, bool filled) const {
    auto path = std::make_shared<PathMobject>();
    std::vector<Vec2> pts;
    pts.reserve(vertices.size());
    for (const Vec2& v : vertices) pts.push_back(point(v.x, v.y));
    path->set_points(std::move(pts));
    path->set_fill(filled).set_stroke(color, width);
    if (filled) path->set_color(color);
    return MobjectHandle(path);
}

MobjectHandle Axes::plot_rectangle(double x0, double y0, double x1, double y1,
                                   const Color& color, float width, bool filled,
                                   float fill_opacity) const {
    const double xa = std::min(x0, x1);
    const double xb = std::max(x0, x1);
    const double ya = std::min(y0, y1);
    const double yb = std::max(y0, y1);
    auto path = std::make_shared<PathMobject>();
    path->set_points({point(xa, ya), point(xb, ya), point(xb, yb), point(xa, yb)});
    Color fill = color;
    fill.a = color.a * std::clamp(fill_opacity, 0.0f, 1.0f);
    path->set_color(fill).set_fill(filled).set_stroke(color, width);
    return MobjectHandle(path);
}

MobjectHandle Axes::plot_function(std::function<double(double)> f, double x0, double x1,
                                  const Color& color, float width, int samples) const {
    if (!f) return MobjectHandle();
    const int n = std::max(2, samples);
    const double xa = std::max<double>(x0, x_min_);
    const double xb = std::min<double>(x1, x_max_);
    if (!(xb > xa)) return MobjectHandle();

    const double jump_limit = 4.0 * (y_max_ - y_min_);
    std::vector<std::pair<Vec2, Vec2>> segs;
    double prev_x = xa;
    double prev_y = f(xa);
    for (int i = 1; i < n; ++i) {
        const double x =
            xa + (xb - xa) * static_cast<double>(i) / static_cast<double>(n - 1);
        const double y = f(x);
        // 非有限值或相邻采样跨度过大（渐近线 / 间断）时断开
        if (std::isfinite(prev_y) && std::isfinite(y) && std::fabs(y - prev_y) <= jump_limit) {
            double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
            if (clip_segment_rect(prev_x, prev_y, x, y, x_min_, x_max_, y_min_, y_max_, ax, ay,
                                  bx, by)) {
                segs.push_back({Vec2{static_cast<float>(ax), static_cast<float>(ay)},
                                Vec2{static_cast<float>(bx), static_cast<float>(by)}});
            }
        }
        prev_x = x;
        prev_y = y;
    }
    return make_clipped_path(*this, segs, color, width);
}

MobjectHandle Axes::plot_parametric(std::function<Vec2(double)> f, double t0, double t1,
                                    const Color& color, float width, int samples) const {
    if (!f) return MobjectHandle();
    const int n = std::max(2, samples);
    std::vector<std::pair<Vec2, Vec2>> segs;
    Vec2 prev = f(t0);
    for (int i = 1; i < n; ++i) {
        const double t =
            t0 + (t1 - t0) * static_cast<double>(i) / static_cast<double>(n - 1);
        const Vec2 cur = f(t);
        const bool ok = std::isfinite(prev.x) && std::isfinite(prev.y) &&
                        std::isfinite(cur.x) && std::isfinite(cur.y);
        if (ok) {
            double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
            if (clip_segment_rect(prev.x, prev.y, cur.x, cur.y, x_min_, x_max_, y_min_, y_max_,
                                  ax, ay, bx, by)) {
                segs.push_back({Vec2{static_cast<float>(ax), static_cast<float>(ay)},
                                Vec2{static_cast<float>(bx), static_cast<float>(by)}});
            }
        }
        prev = cur;
    }
    return make_clipped_path(*this, segs, color, width);
}

MobjectHandle Axes::plot_implicit(std::function<double(double, double)> f, const Color& color,
                                  float width, int samples, double level) const {
    if (!f) return MobjectHandle();
    const int n = std::max(2, samples);
    auto curve = std::make_shared<ImplicitCurve>(ImplicitCurve::from_function(
        *this, std::move(f), n, n, color, width, level));
    curve->move_to(position_);  // from_function 用的是不含 axes 位置的 to_screen
    return MobjectHandle(curve);
}

MobjectHandle Axes::plot_label(const std::string& text, double x, double y, float font_size,
                               const Color& color) const {
    auto label = std::make_shared<Text>(text, font_size);
    label->set_color(color);
    label->move_to(point(x, y));
    return MobjectHandle(label);
}

// ---------------------------------------------------------------------------
// NumberPlane
// ---------------------------------------------------------------------------
NumberPlane::NumberPlane(float x_min, float x_max, float y_min, float y_max, float width,
                         float height)
    : Axes(x_min, x_max, y_min, y_max, width, height) {
    add_grid(1.0f, DARK_GREY, 0.012f);
}

// ---------------------------------------------------------------------------
// NumberLine
// ---------------------------------------------------------------------------
NumberLine::NumberLine(float x_min, float x_max, float length)
    : x_min_(x_min), x_max_(x_max > x_min ? x_max : x_min + 1.0f),
      length_(length > 1e-6f ? length : 1.0f) {
    // 轴本身就是 PathMobject 的路径：Create(number_line) 能沿它"画出来"
    set_points({Vec2{-length_ * 0.5f, 0.0f}, Vec2{length_ * 0.5f, 0.0f}});
    set_fill(false).set_stroke(WHITE, 0.03f);
}

Vec2 NumberLine::local_point(double value) const {
    const double t = (value - x_min_) / (x_max_ - x_min_);
    return Vec2{static_cast<float>(-length_ * 0.5 + t * length_), 0.0f};
}

Vec2 NumberLine::point(double value) const {
    const Vec2 l = local_point(value);
    const Vec2 sc{l.x * scale_, l.y * scale_};
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    return Vec2{sc.x * c - sc.y * s, sc.x * s + sc.y * c} + position_;
}

NumberLine& NumberLine::add_ticks(double step, float height, const Color& color, float width) {
    last_tick_height_ = height;
    for_each_step(x_min_, x_max_, step, [&](double v) {
        const Vec2 base = local_point(v);
        auto tick = std::make_shared<Line>(Vec2{base.x, 0.0f}, Vec2{base.x, -height});
        tick->set_fill(false).set_stroke(color, width);
        tick_slots_.push_back(children_.size());
        add_child(tick);
    });
    return *this;
}

NumberLine& NumberLine::add_labels(double step, float font_size, const Color& color,
                                   float tick_height) {
    const float th = tick_height < 0.0f ? last_tick_height_ : tick_height;
    // Text 的原点在基线：数字（高约 0.67em）整体挂在刻度下方，留 0.10 的空隙
    const float baseline = -(th + 0.10f + 0.68f * font_size);
    for_each_step(x_min_, x_max_, step, [&](double v) {
        const Vec2 base = local_point(v);
        MobjectPtr label = make_text(format_number(v), font_size);
        if (!label) return;
        label->set_color(color);
        label->move_to(Vec2{base.x, baseline});
        label_slots_.push_back(children_.size());
        add_child(label);
    });
    return *this;
}

NumberLine& NumberLine::add_arrow(float head_length, float head_width, const Color& color,
                                  float width) {
    const float tip_len = head_length + 0.10f;  // 箭杆伸出轴端一点
    auto arrow = std::make_shared<Arrow>(Vec2{length_ * 0.5f, 0.0f},
                                         Vec2{length_ * 0.5f + tip_len, 0.0f}, head_length,
                                         head_width);
    arrow->set_fill(false).set_stroke(color, width);
    add_child(arrow);
    return *this;
}

MobjectPtr NumberLine::tick_at(std::size_t i) const {
    if (i >= tick_slots_.size() || tick_slots_[i] >= children_.size()) return nullptr;
    return children_[tick_slots_[i]];
}

MobjectPtr NumberLine::label_at(std::size_t i) const {
    if (i >= label_slots_.size() || label_slots_[i] >= children_.size()) return nullptr;
    return children_[label_slots_[i]];
}

std::unique_ptr<Mobject> NumberLine::clone() const {
    auto n = std::make_unique<NumberLine>(x_min_, x_max_, length_);
    n->copy_state_from(*this);
    n->last_tick_height_ = last_tick_height_;
    n->tick_slots_ = tick_slots_;
    n->label_slots_ = label_slots_;
    return n;
}

// ---------------------------------------------------------------------------
// Graph
// ---------------------------------------------------------------------------
Graph Graph::from_function(const Axes& axes, std::function<double(double)> f, int samples,
                           const Color& color, float width) {
    Graph g;
    g.set_fill(false).set_stroke(color, width);

    const int n = samples > 2 ? samples : 2;
    std::vector<Vec2> pts;
    pts.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(n - 1);
        const double x = axes.x_min() + t * (axes.x_max() - axes.x_min());
        const double y = f(x);
        pts.push_back(axes.to_screen(x, y));
    }
    g.set_points(std::move(pts));
    return g;
}

Graph Graph::from_parametric(const Axes& axes, std::function<Vec2(double)> f, double t0, double t1,
                             int samples, const Color& color, float width) {
    Graph g;
    g.set_fill(false).set_stroke(color, width);

    const int n = samples > 2 ? samples : 2;
    std::vector<Vec2> pts;
    pts.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double t = t0 + (t1 - t0) * static_cast<double>(i) / static_cast<double>(n - 1);
        const Vec2 p = f(t);
        pts.push_back(axes.to_screen(p.x, p.y));
    }
    g.set_points(std::move(pts));
    return g;
}

std::unique_ptr<Mobject> Graph::clone() const {
    auto g = std::make_unique<Graph>();
    g->copy_state_from(*this);
    return g;
}

// ---------------------------------------------------------------------------
// ImplicitCurve：Marching Squares
// ---------------------------------------------------------------------------
ImplicitCurve ImplicitCurve::from_function(const Axes& axes, std::function<double(double, double)> f,
                                           int samples_x, int samples_y, const Color& color,
                                           float width, double level) {
    ImplicitCurve curve;
    curve.set_fill(false).set_stroke(color, width);

    const int nx = std::max(2, samples_x);
    const int ny = std::max(2, samples_y);
    const double x0 = axes.x_min();
    const double x1 = axes.x_max();
    const double y0 = axes.y_min();
    const double y1 = axes.y_max();

    // 采样网格 f(x, y) − level
    std::vector<double> val(static_cast<std::size_t>(nx + 1) * (ny + 1), 0.0);
    auto at = [&](int i, int j) -> double& {
        return val[static_cast<std::size_t>(j) * (nx + 1) + static_cast<std::size_t>(i)];
    };
    for (int j = 0; j <= ny; ++j) {
        const double y = y0 + (y1 - y0) * static_cast<double>(j) / static_cast<double>(ny);
        for (int i = 0; i <= nx; ++i) {
            const double x = x0 + (x1 - x0) * static_cast<double>(i) / static_cast<double>(nx);
            at(i, j) = f(x, y) - level;
        }
    }

    // 单元 (i,j) 的四角：v0=(i,j) 左下、v1=(i+1,j) 右下、v2=(i+1,j+1) 右上、v3=(i,j+1) 左上
    // 边：0=下(v0-v1) 1=右(v1-v2) 2=上(v2-v3) 3=左(v3-v0)
    for (int j = 0; j < ny; ++j) {
        const double ya = y0 + (y1 - y0) * static_cast<double>(j) / static_cast<double>(ny);
        const double yb = y0 + (y1 - y0) * static_cast<double>(j + 1) / static_cast<double>(ny);
        for (int i = 0; i < nx; ++i) {
            const double xa = x0 + (x1 - x0) * static_cast<double>(i) / static_cast<double>(nx);
            const double xb = x0 + (x1 - x0) * static_cast<double>(i + 1) / static_cast<double>(nx);
            const double v0 = at(i, j);
            const double v1 = at(i + 1, j);
            const double v2 = at(i + 1, j + 1);
            const double v3 = at(i, j + 1);

            const bool in0 = v0 < 0.0;
            const bool in1 = v1 < 0.0;
            const bool in2 = v2 < 0.0;
            const bool in3 = v3 < 0.0;
            const int code = (in0 ? 1 : 0) | (in1 ? 2 : 0) | (in2 ? 4 : 0) | (in3 ? 8 : 0);
            if (code == 0 || code == 15) continue;

            // 每条边上的交点（线性插值）
            auto lerp_x = [&](double va, double vb, double fa, double fb) {
                const double t = (std::fabs(va - vb) > 1e-12) ? (va / (va - vb)) : 0.5;
                return Vec2{static_cast<float>(fa + t * (fb - fa)), 0.0f};
            };
            auto lerp_y = [&](double va, double vb, double fa, double fb) {
                const double t = (std::fabs(va - vb) > 1e-12) ? (va / (va - vb)) : 0.5;
                return Vec2{0.0f, static_cast<float>(fa + t * (fb - fa))};
            };
            auto edge_point = [&](int e) -> Vec2 {
                switch (e) {
                    case 0: return Vec2{static_cast<float>(lerp_x(v0, v1, xa, xb).x), static_cast<float>(ya)};
                    case 1: return Vec2{static_cast<float>(xb), static_cast<float>(lerp_y(v1, v2, ya, yb).y)};
                    case 2: return Vec2{static_cast<float>(lerp_x(v3, v2, xa, xb).x), static_cast<float>(yb)};
                    default: return Vec2{static_cast<float>(xa), static_cast<float>(lerp_y(v0, v3, ya, yb).y)};
                }
            };

            bool cross[4] = {in0 != in1, in1 != in2, in2 != in3, in3 != in0};
            int edges[4];
            int ne = 0;
            for (int e = 0; e < 4; ++e) {
                if (cross[e]) edges[ne++] = e;
            }
            if (ne == 2) {
                curve.add_extra_path({axes.to_screen(edge_point(edges[0]).x, edge_point(edges[0]).y),
                                      axes.to_screen(edge_point(edges[1]).x, edge_point(edges[1]).y)});
            } else if (ne == 4) {
                // 鞍点：用中心值决定连法（中心在负区就把两个流出角的边界连起来）
                const bool center_in = (v0 + v1 + v2 + v3) < 0.0;
                int a = 0, b = 1, c = 2, d = 3;
                if (center_in) {
                    // （边 0,1）围住角 v1；边 2,3 围住角 v3
                    a = 0; b = 1; c = 2; d = 3;
                } else {
                    // （边 3,0）围住角 v0；（边 1,2）围住角 v2
                    a = 3; b = 0; c = 1; d = 2;
                }
                const Vec2 p0 = edge_point(a);
                const Vec2 p1 = edge_point(b);
                const Vec2 p2 = edge_point(c);
                const Vec2 p3 = edge_point(d);
                curve.add_extra_path(
                    {axes.to_screen(p0.x, p0.y), axes.to_screen(p1.x, p1.y)});
                curve.add_extra_path(
                    {axes.to_screen(p2.x, p2.y), axes.to_screen(p3.x, p3.y)});
            }
        }
    }
    return curve;
}

std::unique_ptr<Mobject> ImplicitCurve::clone() const {
    auto c = std::make_unique<ImplicitCurve>();
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// VectorField
// ---------------------------------------------------------------------------
VectorField::VectorField(const Axes& axes, std::function<Vec2(double, double)> field,
                         double x_step, double y_step, double scale, const Color& color,
                         float width, float head_length)
    : axes_(axes), field_(std::move(field)), x_step_(x_step > 1e-6 ? x_step : 0.6),
      y_step_(y_step > 1e-6 ? y_step : 0.6), scale_(scale), color_(color), width_(width),
      head_length_(head_length) {
    regenerate();
}

void VectorField::regenerate() {
    children_.clear();
    if (!field_) return;
    for_each_step(axes_.x_min(), axes_.x_max(), x_step_, [&](double x) {
        for_each_step(axes_.y_min(), axes_.y_max(), y_step_, [&](double y) {
            const Vec2 f = field_(x, y);
            if (f.length() < 1e-6f) return;
            const Vec2 p0 = axes_.point(x, y);
            const Vec2 p1 = axes_.point(x + static_cast<double>(f.x) * scale_,
                                        y + static_cast<double>(f.y) * scale_);
            if ((p1 - p0).length() < 1e-4f) return;
            auto arrow = std::make_shared<Arrow>(p0, p1, head_length_, head_length_ * 0.7f);
            arrow->set_fill(false).set_stroke(color_, width_);
            add_child(arrow);
        });
    });
}

std::unique_ptr<Mobject> VectorField::clone() const {
    auto c = std::make_unique<VectorField>(axes_, field_, x_step_, y_step_, scale_, color_, width_,
                                           head_length_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// PolarPlane
// ---------------------------------------------------------------------------
PolarPlane::PolarPlane(float radius, int rings, int spokes, const Color& color, float width)
    : radius_(radius > 1e-4f ? radius : 1.0f), rings_(std::max(1, rings)),
      spokes_(std::max(1, spokes)), color_(color), width_(width) {
    rebuild();
}

void PolarPlane::rebuild() {
    children_.clear();
    for (int k = 1; k <= rings_; ++k) {
        const float r = radius_ * static_cast<float>(k) / static_cast<float>(rings_);
        auto ring = std::make_shared<Circle>(r);
        ring->set_fill(false).set_stroke(color_, width_);
        add_child(ring);
    }
    for (int k = 0; k < spokes_; ++k) {
        const float a = static_cast<float>(PI) * 2.0f * static_cast<float>(k) /
                        static_cast<float>(spokes_);
        const Vec2 end{radius_ * std::cos(a), radius_ * std::sin(a)};
        auto ray = std::make_shared<Line>(Vec2{0.0f, 0.0f}, end);
        ray->set_fill(false).set_stroke(color_, width_);
        add_child(ray);
    }
}

std::unique_ptr<Mobject> PolarPlane::clone() const {
    auto c = std::make_unique<PolarPlane>(radius_, rings_, spokes_, color_, width_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// ComplexPlane
// ---------------------------------------------------------------------------
ComplexPlane::ComplexPlane(float real_range, float imag_range, float width, float height,
                           const Color& real_color, const Color& imag_color, float font_size)
    : Axes(-real_range, real_range, -imag_range, imag_range, width, height),
      real_range_(real_range), imag_range_(imag_range), width_(width), height_(height),
      real_color_(real_color), imag_color_(imag_color), font_size_(font_size) {
    auto r_axis = std::make_shared<Line>(to_screen(-real_range, 0.0),
                                         to_screen(real_range, 0.0));
    r_axis->set_fill(false).set_stroke(real_color_, 0.035f);
    auto i_axis = std::make_shared<Line>(to_screen(0.0, -imag_range),
                                         to_screen(0.0, imag_range));
    i_axis->set_fill(false).set_stroke(imag_color_, 0.035f);
    add_child(r_axis);
    add_child(i_axis);

    const auto fonts = FontSet::load_default();
    if (!fonts || !fonts->main()) return;

    auto add_real = [&](const std::string& s, double v) {
        auto t = std::make_shared<Text>(s, font_size_, fonts);
        t->set_color(real_color_);
        t->move_to(to_screen(v, 0.0) + Vec2{0.0f, -0.28f});
        add_child(t);
    };
    auto add_imag = [&](const std::string& s, double v) {
        auto t = std::make_shared<Text>(s, font_size_, fonts);
        t->set_color(imag_color_);
        t->move_to(to_screen(0.0, v) + Vec2{0.36f, 0.0f});
        add_child(t);
    };

    add_real(format_number(1.0), 1.0);
    add_real(format_number(-1.0), -1.0);
    if (real_range_ >= 2.0f) {
        add_real(format_number(2.0), 2.0);
        add_real(format_number(-2.0), -2.0);
    }
    add_imag("i", 1.0);
    add_imag(std::string("\xE2\x88\x92") + "i", -1.0);
    if (imag_range_ >= 2.0f) {
        add_imag("2i", 2.0);
        add_imag(std::string("\xE2\x88\x92") + "2i", -2.0);
    }
}

std::unique_ptr<Mobject> ComplexPlane::clone() const {
    auto c = std::make_unique<ComplexPlane>(real_range_, imag_range_, width_, height_,
                                            real_color_, imag_color_, font_size_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// BarChart
// ---------------------------------------------------------------------------
BarChart::BarChart(std::vector<float> values, float bar_width, float gap, const Color& color,
                   float max_height)
    : values_(std::move(values)), bar_width_(bar_width > 1e-4f ? bar_width : 0.7f),
      gap_(gap < 0.0f ? 0.0f : gap), max_height_(max_height > 1e-4f ? max_height : 4.0f),
      color_(color) {
    rebuild();
}

float BarChart::bar_height(std::size_t i) const {
    if (i >= values_.size()) return 0.0f;
    float max_v = 0.0f;
    for (float v : values_) max_v = std::max(max_v, v);
    if (max_v <= 1e-6f) return 0.0f;
    const float v = std::max(0.0f, values_[i]);
    return v / max_v * max_height_;
}

void BarChart::rebuild() {
    children_.clear();
    const std::size_t n = values_.size();
    if (n == 0) return;
    const float total_w = static_cast<float>(n) * bar_width_ +
                          static_cast<float>(n - 1) * gap_;
    for (std::size_t i = 0; i < n; ++i) {
        const float h = bar_height(i);
        auto bar = std::make_shared<Rectangle>(bar_width_, std::max(h, 1e-3f));
        bar->set_color(color_);
        const float x = -total_w * 0.5f + bar_width_ * 0.5f +
                        static_cast<float>(i) * (bar_width_ + gap_);
        const float y = -max_height_ * 0.5f + std::max(h, 1e-3f) * 0.5f;
        bar->move_to(Vec2{x, y});
        add_child(bar);
    }
}

MobjectHandle BarChart::bar_at(std::size_t i) const {
    if (i >= children_.size()) return MobjectHandle();
    return MobjectHandle(children_[i]);
}

std::unique_ptr<Mobject> BarChart::clone() const {
    auto c = std::make_unique<BarChart>(values_, bar_width_, gap_, color_, max_height_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// 工厂
// ---------------------------------------------------------------------------
MobjectHandle make_vector_field(const Axes& axes, std::function<Vec2(double, double)> field,
                                double x_step, double y_step, double scale, const Color& color,
                                float width) {
    return MobjectHandle(std::make_shared<VectorField>(axes, std::move(field), x_step, y_step,
                                                       scale, color, width));
}
MobjectHandle make_polar_plane(float radius, int rings, int spokes, const Color& color,
                               float width) {
    return MobjectHandle(std::make_shared<PolarPlane>(radius, rings, spokes, color, width));
}
MobjectHandle make_complex_plane(float real_range, float imag_range, float width, float height) {
    return MobjectHandle(std::make_shared<ComplexPlane>(real_range, imag_range, width, height));
}
MobjectHandle make_bar_chart(std::vector<float> values, float bar_width, float gap,
                             const Color& color, float max_height) {
    return MobjectHandle(std::make_shared<BarChart>(std::move(values), bar_width, gap, color,
                                                    max_height));
}

// ---------------------------------------------------------------------------
// StreamLines
// ---------------------------------------------------------------------------
StreamLines::StreamLines(const Axes& axes, std::function<Vec2(double, double)> field,
                         int x_seeds, int y_seeds, double max_steps, double step_size,
                         const Color& color, float width, bool color_by_magnitude,
                         const Color& color_high)
    : axes_(axes),
      field_(std::move(field)),
      x_seeds_(std::max(1, x_seeds)),
      y_seeds_(std::max(1, y_seeds)),
      max_steps_(std::max(1.0, max_steps)),
      step_size_(step_size > 1e-4 ? step_size : 0.045),
      color_(color),
      width_(width > 0.0f ? width : 0.025f),
      color_by_magnitude_(color_by_magnitude),
      color_high_(color_high) {
    rebuild();
}

void StreamLines::rebuild() {
    children_.clear();
    if (!field_) return;
    const double x0 = axes_.x_min(), x1 = axes_.x_max();
    const double y0 = axes_.y_min(), y1 = axes_.y_max();
    if (!(x1 > x0) || !(y1 > y0)) return;
    const double margin = 0.04 * std::max(x1 - x0, y1 - y0);
    auto inside = [&](const Vec2& p) {
        return p.x >= x0 - margin && p.x <= x1 + margin && p.y >= y0 - margin &&
               p.y <= y1 + margin;
    };
    auto field_at = [&](const Vec2& p) -> Vec2 {
        Vec2 v = field_(p.x, p.y);
        if (!std::isfinite(v.x) || !std::isfinite(v.y)) return Vec2{0.0f, 0.0f};
        return v;
    };
    auto unit = [&](const Vec2& p) -> Vec2 {
        const Vec2 v = field_at(p);
        const float len = v.length();
        if (!(len > 1e-7f)) return Vec2{0.0f, 0.0f};
        return v / len;
    };
    auto rk4_step = [&](const Vec2& p, float h) -> Vec2 {
        const Vec2 k1 = unit(p);
        const Vec2 k2 = unit(p + k1 * (h * 0.5f));
        const Vec2 k3 = unit(p + k2 * (h * 0.5f));
        const Vec2 k4 = unit(p + k3 * h);
        Vec2 sum = k1 + k2 * 2.0f + k3 * 2.0f + k4;
        const float len = sum.length();
        if (!(len > 1e-7f)) return p;
        return p + (sum / len) * h;
    };

    const double sx = (x1 - x0) / static_cast<double>(x_seeds_ + 1);
    const double sy = (y1 - y0) / static_cast<double>(y_seeds_ + 1);
    const float h = static_cast<float>(step_size_);

    for (int iy = 0; iy < y_seeds_; ++iy) {
        for (int ix = 0; ix < x_seeds_; ++ix) {
            const Vec2 seed{static_cast<float>(x0 + sx * (ix + 1)),
                            static_cast<float>(y0 + sy * (iy + 1))};
            if (unit(seed).length() < 0.5f) continue;  // 零向量 / 奇异点不撒线

            std::vector<Vec2> math_pts;
            // 正向积分
            std::vector<Vec2> fwd;
            Vec2 p = seed;
            for (int k = 0; k < static_cast<int>(max_steps_); ++k) {
                const Vec2 q = rk4_step(p, h);
                if (!std::isfinite(q.x) || !std::isfinite(q.y)) break;
                if ((q - p).length() < h * 0.15f) break;  // 停滞
                if (!inside(q)) break;
                fwd.push_back(q);
                p = q;
            }
            // 反向积分
            std::vector<Vec2> bwd;
            p = seed;
            for (int k = 0; k < static_cast<int>(max_steps_); ++k) {
                const Vec2 q = rk4_step(p, -h);
                if (!std::isfinite(q.x) || !std::isfinite(q.y)) break;
                if ((q - p).length() < h * 0.15f) break;
                if (!inside(q)) break;
                bwd.push_back(q);
                p = q;
            }
            if (fwd.size() + bwd.size() < 2) continue;
            math_pts.reserve(bwd.size() + 1 + fwd.size());
            for (auto it = bwd.rbegin(); it != bwd.rend(); ++it) math_pts.push_back(*it);
            math_pts.push_back(seed);
            math_pts.insert(math_pts.end(), fwd.begin(), fwd.end());

            // 按弧长重采样（固定点密度，让 Create 生长速度均匀、形态稳定）
            std::vector<Vec2> world;
            world.reserve(math_pts.size());
            double sum_mag = 0.0;
            for (const Vec2& mp : math_pts) {
                world.push_back(axes_.to_screen(mp.x, mp.y));
                sum_mag += field_at(mp).length();
            }
            const std::size_t resample_n =
                std::max<std::size_t>(2, std::min<std::size_t>(160, math_pts.size()));
            auto pts = resample_by_arclength(world, resample_n);
            if (pts.size() < 2) continue;

            Color c = color_;
            if (color_by_magnitude_) {
                const double avg = sum_mag / static_cast<double>(math_pts.size());
                const float t = static_cast<float>(1.0 - std::exp(-avg * 0.8));
                c.r = color_.r + (color_high_.r - color_.r) * t;
                c.g = color_.g + (color_high_.g - color_.g) * t;
                c.b = color_.b + (color_high_.b - color_.b) * t;
                c.a = color_.a + (color_high_.a - color_.a) * t;
            }
            auto line = std::make_shared<PathMobject>();
            line->set_points(std::move(pts));
            line->set_fill(false);
            line->set_stroke(c, width_);
            add_child(line);
        }
    }
}

MobjectHandle StreamLines::line_at(std::size_t i) const {
    if (i >= children_.size()) return MobjectHandle();
    return MobjectHandle(children_[i]);
}

std::size_t StreamLines::point_count() const {
    std::size_t n = 0;
    for (const auto& c : children_) {
        if (c) n += c->points().size();
    }
    return n;
}

std::unique_ptr<Mobject> StreamLines::clone() const {
    auto c = std::make_unique<StreamLines>(axes_, field_, x_seeds_, y_seeds_, max_steps_,
                                           step_size_, color_, width_, color_by_magnitude_,
                                           color_high_);
    c->copy_state_from(*this);
    return c;
}

MobjectHandle make_stream_lines(const Axes& axes, std::function<Vec2(double, double)> field,
                                int x_seeds, int y_seeds, double max_steps, double step_size,
                                const Color& color, float width, bool color_by_magnitude,
                                const Color& color_high) {
    return MobjectHandle(std::make_shared<StreamLines>(
        axes, std::move(field), x_seeds, y_seeds, max_steps, step_size, color, width,
        color_by_magnitude, color_high));
}

}  // namespace mathanim
