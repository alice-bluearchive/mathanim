#include "mathanim/bezier.hpp"

#include <algorithm>
#include <cmath>

namespace mathanim {

namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec2 lerp2(const Vec2& a, const Vec2& b, float t) {
    return Vec2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

float point_line_distance(const Vec2& p, const Vec2& a, const Vec2& b) {
    const Vec2 ab = b - a;
    const float len2 = ab.x * ab.x + ab.y * ab.y;
    if (len2 < 1e-12f) return (p - a).length();
    const float t = std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / len2, 0.0f, 1.0f);
    const Vec2 q{a.x + ab.x * t, a.y + ab.y * t};
    return (p - q).length();
}

}  // namespace

Vec2 CubicBezier::evaluate(float t) const {
    const float u = 1.0f - t;
    const float b0 = u * u * u;
    const float b1 = 3.0f * u * u * t;
    const float b2 = 3.0f * u * t * t;
    const float b3 = t * t * t;
    return Vec2{p0.x * b0 + c1.x * b1 + c2.x * b2 + p3.x * b3,
                p0.y * b0 + c1.y * b1 + c2.y * b2 + p3.y * b3};
}

Vec2 CubicBezier::derivative(float t) const {
    const float u = 1.0f - t;
    const float d0 = 3.0f * u * u;
    const float d1 = 6.0f * u * t;
    const float d2 = 3.0f * t * t;
    return Vec2{(c1.x - p0.x) * d0 + (c2.x - c1.x) * d1 + (p3.x - c2.x) * d2,
                (c1.y - p0.y) * d0 + (c2.y - c1.y) * d1 + (p3.y - c2.y) * d2};
}

void CubicBezier::split(float t, CubicBezier& left, CubicBezier& right) const {
    // 先把输入复制到局部变量：调用方可能写成 b.split(t, b, other)（输出别名 this），
    // 直接读成员会在给 left 赋值之后把 p3 覆盖掉。
    const Vec2 q0 = p0;
    const Vec2 q1 = c1;
    const Vec2 q2 = c2;
    const Vec2 q3 = p3;
    const Vec2 p01 = lerp2(q0, q1, t);
    const Vec2 p12 = lerp2(q1, q2, t);
    const Vec2 p23 = lerp2(q2, q3, t);
    const Vec2 p012 = lerp2(p01, p12, t);
    const Vec2 p123 = lerp2(p12, p23, t);
    const Vec2 p0123 = lerp2(p012, p123, t);
    left = CubicBezier{q0, p01, p012, p0123};
    right = CubicBezier{p0123, p123, p23, q3};
}

CubicBezier CubicBezier::subsegment(float t0, float t1) const {
    t0 = std::clamp(t0, 0.0f, 1.0f);
    t1 = std::clamp(t1, 0.0f, 1.0f);
    if (t1 < t0) std::swap(t0, t1);
    if (t1 - t0 < 1e-6f) {
        const Vec2 p = evaluate(t0);
        return CubicBezier{p, p, p, p};
    }
    CubicBezier left, mid, right;
    // 先按 t1 切：left = [0, t1]
    split(t1, left, right);
    if (t0 <= 1e-6f) return left;
    // 再把 left 按 t0/t1 切：mid 是 [t0, t1] 的缩放重参数化
    left.split(t0 / t1, left, mid);
    return mid;
}

void CubicBezier::flatten_into(std::vector<Vec2>& out, float tolerance, int max_depth) const {
    // 平坦度：两控制点到弦 p0-p3 的最大距离
    const float d1 = point_line_distance(c1, p0, p3);
    const float d2 = point_line_distance(c2, p0, p3);
    const float flat = std::max(d1, d2);
    if (flat <= tolerance || max_depth <= 0) {
        if (out.empty() || (out.back() - p3).length() > 1e-7f) out.push_back(p3);
        return;
    }
    CubicBezier left, right;
    split(0.5f, left, right);
    left.flatten_into(out, tolerance, max_depth - 1);
    right.flatten_into(out, tolerance, max_depth - 1);
}

VMobject::VMobject(std::vector<CubicBezier> segments, bool closed, float tolerance) {
    tolerance_ = tolerance > 1e-6f ? tolerance : 0.003f;
    set_beziers(std::move(segments), closed);
}

VMobject& VMobject::set_beziers(std::vector<CubicBezier> segments, bool closed) {
    beziers_ = std::move(segments);
    closed_ = closed;
    return flatten();
}

VMobject& VMobject::set_flatness_tolerance(float tolerance) {
    tolerance_ = std::max(1e-6f, tolerance);
    return flatten();
}

VMobject& VMobject::flatten() {
    if (beziers_.empty()) {
        points_.clear();
        return *this;
    }
    points_.clear();
    points_.reserve(beziers_.size() * 16 + 1);
    points_.push_back(beziers_[0].p0);
    for (const CubicBezier& b : beziers_) b.flatten_into(points_, tolerance_, 12);
    if (closed_ && points_.size() > 2 && (points_.front() - points_.back()).length() < 1e-5f) {
        points_.pop_back();
    }
    return *this;
}

void VMobject::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    const auto* vm = dynamic_cast<const VMobject*>(&other);
    if (!vm || vm->beziers_.size() != beziers_.size() || beziers_.empty()) {
        // 退化为按弧长重采样（与 PathMobject 一致）
        const auto* p = dynamic_cast<const PathMobject*>(&other);
        if (p) points_ = morph_points(points_, p->points(), alpha);
        return;
    }
    for (std::size_t i = 0; i < beziers_.size(); ++i) {
        const CubicBezier& b = vm->beziers_[i];
        beziers_[i].p0 = lerp(beziers_[i].p0, b.p0, alpha);
        beziers_[i].c1 = lerp(beziers_[i].c1, b.c1, alpha);
        beziers_[i].c2 = lerp(beziers_[i].c2, b.c2, alpha);
        beziers_[i].p3 = lerp(beziers_[i].p3, b.p3, alpha);
    }
    flatten();
}

void VMobject::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* va = dynamic_cast<const VMobject*>(&a);
    const auto* vb = dynamic_cast<const VMobject*>(&b);
    if (va && vb && va->beziers_.size() == vb->beziers_.size() && !va->beziers_.empty()) {
        beziers_.resize(va->beziers_.size());
        for (std::size_t i = 0; i < beziers_.size(); ++i) {
            const CubicBezier& x = va->beziers_[i];
            const CubicBezier& y = vb->beziers_[i];
            beziers_[i].p0 = lerp(x.p0, y.p0, alpha);
            beziers_[i].c1 = lerp(x.c1, y.c1, alpha);
            beziers_[i].c2 = lerp(x.c2, y.c2, alpha);
            beziers_[i].p3 = lerp(x.p3, y.p3, alpha);
        }
        closed_ = (alpha < 0.5f) ? va->closed_ : vb->closed_;
        flatten();
        return;
    }
    const auto* pa = dynamic_cast<const PathMobject*>(&a);
    const auto* pb = dynamic_cast<const PathMobject*>(&b);
    if (pa && pb) {
        beziers_.clear();
        points_ = morph_points(pa->points(), pb->points(), alpha);
    }
}

std::unique_ptr<Mobject> VMobject::clone() const {
    auto c = std::make_unique<VMobject>();
    c->copy_state_from(*this);
    return c;
}

void VMobject::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* vm = dynamic_cast<const VMobject*>(&other)) {
        beziers_ = vm->beziers_;
        closed_ = vm->closed_;
        tolerance_ = vm->tolerance_;
    } else {
        beziers_.clear();
    }
}

// ---------------------------------------------------------------------------
// Bézier 图元工厂
// ---------------------------------------------------------------------------
namespace {

/// 把 n 段椭圆弧段拼成封闭 Bézier（n ≥ 2）
std::shared_ptr<VMobject> build_ellipse(float rx, float ry, int n, float start, float sweep,
                                        bool closed) {
    n = std::max(2, n);
    std::vector<CubicBezier> segs;
    segs.reserve(static_cast<std::size_t>(n));
    const float step = sweep / static_cast<float>(n);
    const float k = 4.0f / 3.0f * std::tan(step * 0.25f);
    for (int i = 0; i < n; ++i) {
        const float a0 = start + step * static_cast<float>(i);
        const float a1 = a0 + step;
        const Vec2 p0{std::cos(a0) * rx, std::sin(a0) * ry};
        const Vec2 p3{std::cos(a1) * rx, std::sin(a1) * ry};
        // 椭圆上导数：(-rx sinθ, ry cosθ)
        const Vec2 t0{-std::sin(a0) * rx, std::cos(a0) * ry};
        const Vec2 t1{-std::sin(a1) * rx, std::cos(a1) * ry};
        const Vec2 c1{p0.x + k * t0.x, p0.y + k * t0.y};
        const Vec2 c2{p3.x - k * t1.x, p3.y - k * t1.y};
        segs.push_back(CubicBezier{p0, c1, c2, p3});
    }
    auto vm = std::make_shared<VMobject>(std::move(segs), closed);
    return vm;
}

}  // namespace

std::shared_ptr<VMobject> make_bezier_ellipse(float rx, float ry, int segments) {
    return build_ellipse(rx, ry, segments, 0.0f, 2.0f * kPi, true);
}

std::shared_ptr<VMobject> make_bezier_arc(float radius, float start_angle, float sweep,
                                          int segments) {
    const bool closed = std::fabs(std::fabs(sweep) - 2.0f * kPi) < 1e-4f;
    return build_ellipse(radius, radius, segments, start_angle, sweep, closed);
}

MobjectHandle make_bezier_circle(float radius, int segments) {
    auto vm = make_bezier_ellipse(radius > 1e-6f ? radius : 1.0f,
                                  radius > 1e-6f ? radius : 1.0f, segments);
    return MobjectHandle(vm);
}

}  // namespace mathanim
