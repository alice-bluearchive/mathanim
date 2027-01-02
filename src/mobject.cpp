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
    draw_start_ = lerp(a.draw_start_, b.draw_start_, alpha);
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
    draw_start_ = other.draw_start_;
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
    draw_start_ = 0.0f;
    draw_progress_ = std::clamp(p, 0.0f, 1.0f);
    return *this;
}

Mobject& Mobject::set_draw_range(float start, float end) {
    float a = std::clamp(start, 0.0f, 1.0f);
    float b = std::clamp(end, 0.0f, 1.0f);
    if (a > b) std::swap(a, b);
    draw_start_ = a;
    draw_progress_ = b;
    return *this;
}

void Mobject::add_child(MobjectPtr child) {
    if (child) children_.push_back(std::move(child));
}

Mobject& Mobject::map_points(const std::function<Vec2(const Vec2&)>& fn) {
    if (!fn) return *this;
    for (Vec2& p : points_) p = fn(p);
    for (auto& sub : extra_paths_) {
        for (Vec2& p : sub) p = fn(p);
    }
    for (auto& group : fill_contours_) {
        for (Vec2& p : group) p = fn(p);
    }
    for (auto& child : children_) {
        if (child) child->map_points(fn);
    }
    return *this;
}

Mobject& Mobject::apply_matrix(float m00, float m01, float m10, float m11) {
    return map_points([=](const Vec2& p) {
        return Vec2{m00 * p.x + m01 * p.y, m10 * p.x + m11 * p.y};
    });
}

namespace {

/// 递归收集对象自身及各层子对象的几何点（先换算到世界坐标）
template <typename Emit>
bool collect_bounds(const Mobject& m, const Vec2& parent_pos, float parent_scale,
                    float parent_angle, Vec2& lo, Vec2& hi, Emit&& emit) {
    const float pc = std::cos(parent_angle);
    const float ps = std::sin(parent_angle);
    const Vec2 scaled_parent{parent_pos.x * parent_scale, parent_pos.y * parent_scale};
    const Vec2 eff_pos{scaled_parent.x * pc - scaled_parent.y * ps + m.position().x,
                       scaled_parent.x * ps + scaled_parent.y * pc + m.position().y};
    const float scale = parent_scale * m.scale_factor();
    const float angle = parent_angle + m.rotation();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    auto to_world = [&](const Vec2& p) {
        const Vec2 q{p.x * scale, p.y * scale};
        return Vec2{q.x * c - q.y * s + eff_pos.x, q.x * s + q.y * c + eff_pos.y};
    };

    bool any = false;
    auto add = [&](const Vec2& local) {
        emit(to_world(local));
        any = true;
    };
    for (const Vec2& p : m.points()) add(p);
    for (const auto& sub : m.extra_paths()) {
        for (const Vec2& p : sub) add(p);
    }
    for (const ContourGroup& group : m.fill_groups()) {
        for (const Contour& contour : group) {
            for (const Vec2& p : contour) add(p);
        }
    }
    for (const auto& child : m.children()) {
        if (child) {
            if (collect_bounds(*child, eff_pos, scale, angle, lo, hi, emit)) any = true;
        }
    }
    return any;
}

}  // namespace

bool Mobject::world_bounds(Vec2& lo, Vec2& hi) const {
    bool first = true;
    bool any = collect_bounds(*this, Vec2{0.0f, 0.0f}, 1.0f, 0.0f, lo, hi, [&](const Vec2& p) {
        if (first) {
            lo = hi = p;
            first = false;
        } else {
            lo.x = std::min(lo.x, p.x);
            lo.y = std::min(lo.y, p.y);
            hi.x = std::max(hi.x, p.x);
            hi.y = std::max(hi.y, p.y);
        }
    });
    // 无几何点的对象（ValueTracker 之类）用位置兜底
    if (!any) {
        lo = hi = position_;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Mobject 查询：包围盒关键点 / 路径上的点
// ---------------------------------------------------------------------------

Vec2 Mobject::get_center() const {
    Vec2 lo, hi;
    if (!world_bounds(lo, hi)) return position_;
    return Vec2{0.5f * (lo.x + hi.x), 0.5f * (lo.y + hi.y)};
}

float Mobject::get_width() const {
    Vec2 lo, hi;
    if (!world_bounds(lo, hi)) return 0.0f;
    return hi.x - lo.x;
}

float Mobject::get_height() const {
    Vec2 lo, hi;
    if (!world_bounds(lo, hi)) return 0.0f;
    return hi.y - lo.y;
}

Vec2 Mobject::get_left() const {
    Vec2 lo, hi;
    world_bounds(lo, hi);
    return Vec2{lo.x, 0.5f * (lo.y + hi.y)};
}

Vec2 Mobject::get_right() const {
    Vec2 lo, hi;
    world_bounds(lo, hi);
    return Vec2{hi.x, 0.5f * (lo.y + hi.y)};
}

Vec2 Mobject::get_top() const {
    Vec2 lo, hi;
    world_bounds(lo, hi);
    return Vec2{0.5f * (lo.x + hi.x), hi.y};
}

Vec2 Mobject::get_bottom() const {
    Vec2 lo, hi;
    world_bounds(lo, hi);
    return Vec2{0.5f * (lo.x + hi.x), lo.y};
}

Vec2 Mobject::get_corner(const Vec2& direction) const {
    Vec2 lo, hi;
    world_bounds(lo, hi);
    const float cx = 0.5f * (lo.x + hi.x);
    const float cy = 0.5f * (lo.y + hi.y);
    const float x = direction.x > 1e-6f ? hi.x : (direction.x < -1e-6f ? lo.x : cx);
    const float y = direction.y > 1e-6f ? hi.y : (direction.y < -1e-6f ? lo.y : cy);
    return Vec2{x, y};
}

Vec2 Mobject::get_start() const {
    const std::vector<Vec2> pts = world_points();
    return pts.empty() ? get_center() : pts.front();
}

Vec2 Mobject::get_end() const {
    const std::vector<Vec2> pts = world_points();
    return pts.empty() ? get_center() : pts.back();
}

Vec2 Mobject::point_from_proportion(float alpha) const {
    const std::vector<Vec2> pts = world_points();
    if (pts.empty()) return get_center();
    if (pts.size() == 1) return pts.front();

    const float a = std::clamp(alpha, 0.0f, 1.0f);
    std::vector<float> cum(pts.size(), 0.0f);
    for (std::size_t i = 1; i < pts.size(); ++i) {
        cum[i] = cum[i - 1] + (pts[i] - pts[i - 1]).length();
    }
    const float total = cum.back();
    if (total <= 1e-6f) return pts.front();

    const float target = total * a;
    for (std::size_t i = 1; i < pts.size(); ++i) {
        if (cum[i] >= target) {
            const float seg = cum[i] - cum[i - 1];
            const float t = seg > 1e-9f ? (target - cum[i - 1]) / seg : 0.0f;
            return lerp(pts[i - 1], pts[i], t);
        }
    }
    return pts.back();
}

Mobject& Mobject::add_updater(Updater fn, int index) {
    if (!fn) return *this;
    if (index < 0 || static_cast<std::size_t>(index) >= updaters_.size()) {
        updaters_.push_back(std::move(fn));
    } else {
        updaters_.insert(updaters_.begin() + index, std::move(fn));
    }
    return *this;
}

Mobject& Mobject::remove_updater(std::size_t index) {
    if (index < updaters_.size()) {
        updaters_.erase(updaters_.begin() + static_cast<std::ptrdiff_t>(index));
    }
    return *this;
}

Mobject& Mobject::clear_updaters() {
    updaters_.clear();
    return *this;
}

void Mobject::update_at(double t) {
    if (updaters_.empty()) return;
    // 拷贝一份再遍历：updater 里可能会 add_updater / clear_updaters
    const std::vector<Updater> snapshot = updaters_;
    for (const Updater& fn : snapshot) {
        if (fn) fn(*this, t);
    }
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

void Group::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    const auto* g = dynamic_cast<const Group*>(&other);
    if (g && g->children_.size() == children_.size()) {
        for (std::size_t i = 0; i < children_.size(); ++i) {
            if (children_[i] && g->children_[i]) children_[i]->interpolate(*g->children_[i], alpha);
        }
    }
}

void Group::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* ga = dynamic_cast<const Group*>(&a);
    const auto* gb = dynamic_cast<const Group*>(&b);
    if (ga && gb && ga->children_.size() == children_.size() &&
        gb->children_.size() == children_.size()) {
        for (std::size_t i = 0; i < children_.size(); ++i) {
            if (children_[i] && ga->children_[i] && gb->children_[i]) {
                children_[i]->blend(*ga->children_[i], *gb->children_[i], alpha);
            }
        }
    }
}

}  // namespace mathanim
