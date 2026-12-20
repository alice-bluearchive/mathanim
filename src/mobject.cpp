#include "mathanim/mobject.hpp"

#include <algorithm>
#include <cmath>

namespace mathanim {

// ---------------------------------------------------------------------------
// 弧长重采样：把折线按弧长等距切成 n 个点。
// 这是 Transform 能正确形变的前提（方案 §5.1）：
//   两个形状点数不同，必须先重采样到相同数量，否则插值会错乱。
// ---------------------------------------------------------------------------
std::vector<Vec2> resample_by_arclength(const std::vector<Vec2>& points, std::size_t n) {
    std::vector<Vec2> out;
    if (points.empty() || n == 0) return out;

    if (points.size() == 1 || n == 1) {
        out.assign(n, points.front());
        return out;
    }

    // 累计弧长
    std::vector<float> cum(points.size(), 0.0f);
    for (std::size_t i = 1; i < points.size(); ++i) {
        cum[i] = cum[i - 1] + (points[i] - points[i - 1]).length();
    }
    const float total = cum.back();
    if (total <= 1e-6f) {
        out.assign(n, points.front());
        return out;
    }

    out.resize(n);
    std::size_t seg = 0;
    const float denom = static_cast<float>(n - 1);
    for (std::size_t k = 0; k < n; ++k) {
        const float target = total * (static_cast<float>(k) / denom);
        while (seg + 1 < points.size() && cum[seg + 1] < target) ++seg;
        const float seg_len = cum[seg + 1] - cum[seg];
        const float t = (seg_len > 1e-9f) ? (target - cum[seg]) / seg_len : 0.0f;
        out[k] = lerp(points[seg], points[seg + 1], t);
    }
    return out;
}

namespace {

/// 在 to 的采样点里找一个循环位移，使 from / to 的对应距离平方和最小。
/// 圆 → 方 这种形变，不对齐起点会看到"扭转"。
std::size_t best_rotation_offset(const std::vector<Vec2>& from, const std::vector<Vec2>& to) {
    const std::size_t n = from.size();
    if (n < 4 || to.size() != n) return 0;

    // 抽样计算，n^2 在几百点规模完全够用
    const std::size_t step = std::max<std::size_t>(1, n / 16);
    std::size_t best = 0;
    float best_cost = -1.0f;
    for (std::size_t shift = 0; shift < n; ++shift) {
        float cost = 0.0f;
        for (std::size_t i = 0; i < n; i += step) {
            const Vec2 d = from[i] - to[(i + shift) % n];
            cost += d.dot(d);
        }
        if (best_cost < 0.0f || cost < best_cost) {
            best_cost = cost;
            best = shift;
        }
    }
    return best;
}

}  // namespace

std::vector<Vec2> morph_points(const std::vector<Vec2>& from, const std::vector<Vec2>& to,
                               float alpha) {
    if (from.empty() && to.empty()) return {};
    if (from.empty()) {
        return resample_by_arclength(to, std::max<std::size_t>(to.size(), 2));
    }
    if (to.empty()) {
        return resample_by_arclength(from, std::max<std::size_t>(from.size(), 2));
    }

    const std::size_t n =
        std::max<std::size_t>(2, std::max(from.size(), to.size()));
    std::vector<Vec2> a = resample_by_arclength(from, n);
    std::vector<Vec2> b = resample_by_arclength(to, n);

    const std::size_t shift = best_rotation_offset(a, b);
    if (shift != 0) {
        std::rotate(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(shift), b.end());
    }

    std::vector<Vec2> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = lerp(a[i], b[i], alpha);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Mobject
// ---------------------------------------------------------------------------

void Mobject::interpolate(const Mobject& other, float alpha) {
    color_ = lerp_color(color_, other.color_, alpha);
    opacity_ = lerp(opacity_, other.opacity_, alpha);
    position_ = lerp(position_, other.position_, alpha);
    scale_ = lerp(scale_, other.scale_, alpha);
    angle_ = lerp(angle_, other.angle_, alpha);
    stroke_width_ = lerp(stroke_width_, other.stroke_width_, alpha);
    stroke_color_ = lerp_color(stroke_color_, other.stroke_color_, alpha);
    filled_ = (alpha < 0.5f) ? filled_ : other.filled_;
}

void Mobject::blend(const Mobject& a, const Mobject& b, float alpha) {
    color_ = lerp_color(a.color_, b.color_, alpha);
    opacity_ = lerp(a.opacity_, b.opacity_, alpha);
    position_ = lerp(a.position_, b.position_, alpha);
    scale_ = lerp(a.scale_, b.scale_, alpha);
    angle_ = lerp(a.angle_, b.angle_, alpha);
    stroke_width_ = lerp(a.stroke_width_, b.stroke_width_, alpha);
    stroke_color_ = lerp_color(a.stroke_color_, b.stroke_color_, alpha);
    filled_ = (alpha < 0.5f) ? a.filled_ : b.filled_;
    draw_progress_ = lerp(a.draw_progress_, b.draw_progress_, alpha);
}

void Mobject::copy_state_from(const Mobject& other) {
    position_ = other.position_;
    scale_ = other.scale_;
    angle_ = other.angle_;
    color_ = other.color_;
    opacity_ = other.opacity_;
    filled_ = other.filled_;
    stroke_width_ = other.stroke_width_;
    stroke_color_ = other.stroke_color_;
    draw_progress_ = other.draw_progress_;
    points_ = other.points_;
    extra_paths_ = other.extra_paths_;
    fill_contours_ = other.fill_contours_;

    if (children_.size() != other.children_.size()) {
        children_.clear();
        for (const auto& child : other.children_) {
            children_.push_back(std::shared_ptr<Mobject>(child->clone().release()));
        }
        return;
    }
    for (std::size_t i = 0; i < children_.size(); ++i) {
        children_[i]->copy_state_from(*other.children_[i]);
    }
}

Mobject& Mobject::shift(const Vec2& delta) {
    position_ += delta;
    return *this;
}

Mobject& Mobject::move_to(const Vec2& p) {
    position_ = p;
    return *this;
}

Mobject& Mobject::scale_by(float factor) {
    scale_ *= factor;
    return *this;
}

Mobject& Mobject::scale_to(float factor) {
    scale_ = factor;
    return *this;
}

Mobject& Mobject::rotate(float radians) {
    angle_ += radians;
    return *this;
}

Mobject& Mobject::set_rotation(float radians) {
    angle_ = radians;
    return *this;
}

Mobject& Mobject::set_color(const Color& c) {
    color_ = c;
    return *this;
}

Mobject& Mobject::set_opacity(float a) {
    opacity_ = std::clamp(a, 0.0f, 1.0f);
    return *this;
}

Mobject& Mobject::set_fill(bool filled) {
    filled_ = filled;
    return *this;
}

Mobject& Mobject::set_stroke(const Color& c, float width) {
    stroke_color_ = c;
    stroke_width_ = width;
    return *this;
}

Mobject& Mobject::set_alignment(TextAlign align) {
    (void)align;  // 非文字对象没有对齐概念
    return *this;
}

Mobject& Mobject::set_draw_progress(float p) {
    draw_progress_ = std::clamp(p, 0.0f, 1.0f);
    return *this;
}

void Mobject::add_child(MobjectPtr child) {
    if (child) children_.push_back(std::move(child));
}

std::vector<Vec2> Mobject::world_points() const {
    std::vector<Vec2> out;
    out.reserve(points_.size());
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    for (const Vec2& p : points_) {
        const Vec2 scaled{p.x * scale_, p.y * scale_};
        out.push_back(Vec2{scaled.x * c - scaled.y * s, scaled.x * s + scaled.y * c} + position_);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Mobject::fill_groups
// ---------------------------------------------------------------------------

std::vector<ContourGroup> Mobject::fill_groups() const {
    if (fill_contours_.empty()) return {};
    return {fill_contours_};
}

// ---------------------------------------------------------------------------
// PathMobject
// ---------------------------------------------------------------------------

void PathMobject::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    if (const auto* p = dynamic_cast<const PathMobject*>(&other)) {
        points_ = morph_points(points_, p->points_, alpha);
    }
}

void PathMobject::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* pa = dynamic_cast<const PathMobject*>(&a);
    const auto* pb = dynamic_cast<const PathMobject*>(&b);
    if (pa && pb) {
        points_ = morph_points(pa->points_, pb->points_, alpha);
    }
}

std::unique_ptr<Mobject> PathMobject::clone() const {
    auto c = std::make_unique<PathMobject>();
    c->copy_state_from(*this);
    return c;
}

PathMobject& PathMobject::set_points(std::vector<Vec2> pts) {
    points_ = std::move(pts);
    return *this;
}

PathMobject& PathMobject::add_extra_path(std::vector<Vec2> pts) {
    extra_paths_.push_back(std::move(pts));
    return *this;
}

// ---------------------------------------------------------------------------
// Group
// ---------------------------------------------------------------------------

Group::Group(std::vector<MobjectPtr> children) {
    for (auto& c : children) {
        if (c) children_.push_back(c);
    }
}

std::unique_ptr<Mobject> Group::clone() const {
    auto g = std::make_unique<Group>();
    g->copy_state_from(*this);
    return g;
}

Group& Group::add(MobjectPtr child) {
    if (child) children_.push_back(std::move(child));
    return *this;
}

}  // namespace mathanim
