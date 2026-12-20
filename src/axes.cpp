#include "mathanim/axes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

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

}  // namespace mathanim
