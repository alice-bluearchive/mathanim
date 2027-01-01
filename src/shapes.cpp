#include "mathanim/shapes.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "mathanim/text.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// Circle
// ---------------------------------------------------------------------------
Circle::Circle(float radius, int segments) : radius_(radius), segments_(segments) {
    rebuild();
}

void Circle::rebuild() {
    points_.clear();
    points_.reserve(static_cast<std::size_t>(segments_));
    const float step = 2.0f * static_cast<float>(PI) / static_cast<float>(segments_);
    for (int i = 0; i < segments_; ++i) {
        const float a = step * static_cast<float>(i);
        points_.emplace_back(radius_ * std::cos(a), radius_ * std::sin(a));
    }
}

void Circle::set_radius(float r) {
    radius_ = r;
    rebuild();
}

std::unique_ptr<Mobject> Circle::clone() const {
    auto c = std::make_unique<Circle>(radius_, segments_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// Square
// ---------------------------------------------------------------------------
Square::Square(float side) : side_(side) {
    rebuild();
}

void Square::rebuild() {
    const float h = side_ * 0.5f;
    points_ = {Vec2(-h, -h), Vec2(h, -h), Vec2(h, h), Vec2(-h, h)};
}

void Square::set_side(float s) {
    side_ = s;
    rebuild();
}

std::unique_ptr<Mobject> Square::clone() const {
    auto s = std::make_unique<Square>(side_);
    s->copy_state_from(*this);
    return s;
}

// ---------------------------------------------------------------------------
// Rectangle
// ---------------------------------------------------------------------------
Rectangle::Rectangle(float width, float height) : width_(width), height_(height) {
    rebuild();
}

void Rectangle::rebuild() {
    const float hw = width_ * 0.5f;
    const float hh = height_ * 0.5f;
    points_ = {Vec2(-hw, -hh), Vec2(hw, -hh), Vec2(hw, hh), Vec2(-hw, hh)};
}

std::unique_ptr<Mobject> Rectangle::clone() const {
    auto r = std::make_unique<Rectangle>(width_, height_);
    r->copy_state_from(*this);
    return r;
}

// ---------------------------------------------------------------------------
// Line
// ---------------------------------------------------------------------------
Line::Line(const Vec2& start, const Vec2& end) : start_(start), end_(end) {
    points_ = {start, end};
}

std::unique_ptr<Mobject> Line::clone() const {
    auto l = std::make_unique<Line>(start_, end_);
    l->copy_state_from(*this);
    return l;
}

// ---------------------------------------------------------------------------
// Arrow
// ---------------------------------------------------------------------------
Arrow::Arrow(const Vec2& start, const Vec2& end, float head_length, float head_width)
    : start_(start), end_(end), head_length_(head_length), head_width_(head_width) {
    const Vec2 delta = end - start;
    const float len = delta.length();
    if (len > 1e-6f) {
        const Vec2 dir = delta / len;
        const float hl = std::min(head_length, len * 0.5f);
        const Vec2 base = end - dir * hl;
        const Vec2 normal = dir.perp() * (head_width * 0.5f);
        points_ = {start, base};
        extra_paths_.clear();
        extra_paths_.push_back({base + normal, end, base - normal});
    } else {
        points_ = {start, end};
    }
}

std::unique_ptr<Mobject> Arrow::clone() const {
    auto a = std::make_unique<Arrow>(start_, end_, head_length_, head_width_);
    a->copy_state_from(*this);
    return a;
}

// ---------------------------------------------------------------------------
// Dot
// ---------------------------------------------------------------------------
Dot::Dot(float radius, int segments) : radius_(radius), segments_(segments) {
    points_.reserve(static_cast<std::size_t>(segments));
    const float step = 2.0f * static_cast<float>(PI) / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        const float a = step * static_cast<float>(i);
        points_.emplace_back(radius_ * std::cos(a), radius_ * std::sin(a));
    }
}

std::unique_ptr<Mobject> Dot::clone() const {
    auto d = std::make_unique<Dot>(radius_, segments_);
    d->copy_state_from(*this);
    return d;
}

// ---------------------------------------------------------------------------
// Arc
// ---------------------------------------------------------------------------
Arc::Arc(float radius, float start_angle, float sweep, int segments)
    : radius_(radius), start_angle_(start_angle), sweep_(sweep), segments_(segments) {
    rebuild();
}

void Arc::rebuild() {
    points_.clear();
    points_.reserve(static_cast<std::size_t>(segments_));
    const float step = sweep_ / static_cast<float>(segments_);
    for (int i = 0; i <= segments_; ++i) {
        const float a = start_angle_ + step * static_cast<float>(i);
        points_.emplace_back(radius_ * std::cos(a), radius_ * std::sin(a));
    }
}

std::unique_ptr<Mobject> Arc::clone() const {
    auto a = std::make_unique<Arc>(radius_, start_angle_, sweep_, segments_);
    a->copy_state_from(*this);
    return a;
}

// ---------------------------------------------------------------------------
// Brace：花括号标注
// ---------------------------------------------------------------------------
namespace {

/// 在 (沿轴 s, 法向 h) 局部坐标里铺一段圆弧，再映射到 start + dir*s + normal*h
void brace_arc(std::vector<Vec2>& out, float cx, float cy, float r, float a0, float a1, int n,
               const Vec2& start, const Vec2& dir, const Vec2& normal) {
    for (int i = 0; i <= n; ++i) {
        const float a = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(n);
        const float s = cx + r * std::cos(a);
        const float h = cy + r * std::sin(a);
        out.push_back(start + dir * s + normal * h);
    }
}

}  // namespace

Brace::Brace(const Vec2& start, const Vec2& end, float height, bool up, const Color& color,
             float width)
    : start_(start), end_(end), height_(height), up_(up) {
    set_fill(false).set_stroke(color, width);

    const Vec2 d = end - start;
    const float L = d.length();
    if (L < 1e-6f) return;
    const Vec2 dir = d * (1.0f / L);
    Vec2 normal = dir.perp();
    if (!up) normal = Vec2{-normal.x, -normal.y};
    local_normal_ = normal;

    // 两端、中间各两个四分之一圆弧（半径 r = height/2），中间夹水平段：
    //   ╭──────╮
    //   │      │  ← 其实是这样：端部向上卷、中间向上收成尖端
    // 取 r 不超过 L*0.18，短括号也不会自交
    float r = std::min(std::max(height_, 0.02f) * 0.5f, L * 0.18f);
    if (r < 1e-5f) r = L * 0.1f;
    const float half = static_cast<float>(PI) * 0.5f;

    points_.clear();
    points_.reserve(40);
    constexpr int kArc = 6;
    // 左端向上卷
    brace_arc(points_, r, 0.0f, r, 2.0f * half, half, kArc, start, dir, normal);
    // 左半水平段 → 中间左半弧到尖端
    points_.push_back(start + dir * (L * 0.5f - r) + normal * r);
    brace_arc(points_, L * 0.5f - r, 2.0f * r, r, -half, 0.0f, kArc, start, dir, normal);
    // 尖端 → 右半弧下到水平段
    brace_arc(points_, L * 0.5f + r, 2.0f * r, r, static_cast<float>(PI),
              static_cast<float>(PI) * 1.5f, kArc, start, dir, normal);
    // 右半水平段 → 右端向下卷
    points_.push_back(start + dir * (L - r) + normal * r);
    brace_arc(points_, L - r, 0.0f, r, half, 0.0f, kArc, start, dir, normal);

    local_tip_ = start + dir * (L * 0.5f) + normal * (2.0f * r);
}

Vec2 Brace::label_point(float pad) const {
    const Vec2 scaled{local_tip_.x * scale_, local_tip_.y * scale_};
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    const Vec2 tip{scaled.x * c - scaled.y * s + position_.x,
                   scaled.x * s + scaled.y * c + position_.y};
    const Vec2 n{local_normal_.x * c - local_normal_.y * s,
                 local_normal_.x * s + local_normal_.y * c};
    return tip + n * pad;
}

std::unique_ptr<Mobject> Brace::clone() const {
    auto b = std::make_unique<Brace>(start_, end_, height_, up_);
    b->copy_state_from(*this);
    b->local_tip_ = local_tip_;
    b->local_normal_ = local_normal_;
    return b;
}

// ---------------------------------------------------------------------------
// Angle / RightAngle / BraceText
// ---------------------------------------------------------------------------

Angle::Angle(const Vec2& vertex, const Vec2& p1, const Vec2& p2, float radius, bool other_angle,
             const Color& color, float width, int segments)
    : Arc(radius, 0.0f, 1e-6f, segments),  // 参数随后修正；避免无效 sweep 时的空弧
      vertex_(vertex),
      p1_(p1),
      p2_(p2),
      radius_(radius),
      other_angle_(other_angle) {
    set_fill(false).set_stroke(color, width);

    const float a1 = std::atan2(p1.y - vertex.y, p1.x - vertex.x);
    const float a2 = std::atan2(p2.y - vertex.y, p2.x - vertex.x);
    constexpr float kTwoPi = static_cast<float>(PI) * 2.0f;
    // p1 → p2 的逆时针角，归一到 (0, 2π]
    float sweep = std::fmod(a2 - a1 + kTwoPi, kTwoPi);
    if (sweep <= 1e-6f) sweep = kTwoPi;
    float start = a1;
    float bisector = a1 + sweep * 0.5f;
    if (other_angle) {
        // 另一侧：从 a2 逆时针到 a1
        sweep = kTwoPi - sweep;
        start = a2;
        bisector = a2 + sweep * 0.5f;
    }
    bisector_angle_ = bisector;

    // Arc 的弧心在原点：重建弧线后把对象平移到 vertex
    points_.clear();
    const int n = std::max(2, segments);
    for (int i = 0; i <= n; ++i) {
        const float t = start + sweep * static_cast<float>(i) / static_cast<float>(n);
        points_.push_back(Vec2{std::cos(t) * radius, std::sin(t) * radius});
    }
    move_to(vertex);
}

Vec2 Angle::label_point(float frac) const {
    const Vec2 local{std::cos(bisector_angle_) * radius_ * frac,
                     std::sin(bisector_angle_) * radius_ * frac};
    const Vec2 scaled{local.x * scale_, local.y * scale_};
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    return Vec2{scaled.x * c - scaled.y * s + position_.x,
                scaled.x * s + scaled.y * c + position_.y};
}

std::unique_ptr<Mobject> Angle::clone() const {
    auto a = std::make_unique<Angle>(vertex_, p1_, p2_, radius_, other_angle_);
    a->copy_state_from(*this);
    a->points_ = points_;
    a->bisector_angle_ = bisector_angle_;
    return a;
}

RightAngle::RightAngle(const Vec2& vertex, const Vec2& p1, const Vec2& p2, float size,
                       const Color& color, float width)
    : vertex_(vertex), p1_(p1), p2_(p2), size_(size) {
    set_fill(false).set_stroke(color, width);
    Vec2 u = p1 - vertex;
    Vec2 v = p2 - vertex;
    const float lu = u.length();
    const float lv = v.length();
    if (lu > 1e-6f) u = u * (size / lu);
    if (lv > 1e-6f) v = v * (size / lv);
    points_.clear();
    points_.push_back(vertex + u);
    points_.push_back(vertex + u + v);
    points_.push_back(vertex + v);
}

std::unique_ptr<Mobject> RightAngle::clone() const {
    auto r = std::make_unique<RightAngle>(vertex_, p1_, p2_, size_);
    r->copy_state_from(*this);
    r->points_ = points_;
    return r;
}

BraceText::BraceText(const Vec2& start, const Vec2& end, const std::string& text,
                     float brace_height, bool up, const Color& color, float font_size,
                     float pad) {
    auto brace = std::make_shared<Brace>(start, end, brace_height, up, color);
    auto label = std::make_shared<Text>(text, font_size);
    label->set_color(color);
    label->move_to(brace->label_point(pad));
    brace_ = brace.get();
    label_ = label.get();
    children_.push_back(std::move(brace));
    children_.push_back(std::move(label));
}

// ---------------------------------------------------------------------------
// Polygon / RegularPolygon
// ---------------------------------------------------------------------------
Polygon::Polygon(std::vector<Vec2> vertices) { points_ = std::move(vertices); }

std::unique_ptr<Mobject> Polygon::clone() const {
    auto p = std::make_unique<Polygon>(points_);
    p->copy_state_from(*this);
    return p;
}

RegularPolygon::RegularPolygon(int n, float radius, float start_angle)
    : n_(std::max(3, n)), radius_(radius), start_angle_(start_angle) {
    rebuild();
}

void RegularPolygon::rebuild() {
    points_.clear();
    points_.reserve(static_cast<std::size_t>(n_));
    const float step = static_cast<float>(PI) * 2.0f / static_cast<float>(n_);
    for (int i = 0; i < n_; ++i) {
        const float a = start_angle_ + step * static_cast<float>(i);
        points_.emplace_back(radius_ * std::cos(a), radius_ * std::sin(a));
    }
}

std::unique_ptr<Mobject> RegularPolygon::clone() const {
    auto p = std::make_unique<RegularPolygon>(n_, radius_, start_angle_);
    p->copy_state_from(*this);
    return p;
}

// ---------------------------------------------------------------------------
// DashedLine / Star / Triangle / SurroundingRectangle
// ---------------------------------------------------------------------------
DashedLine::DashedLine(const Vec2& start, const Vec2& end, float dash, float gap,
                       const Color& color, float width)
    : start_(start), end_(end), dash_(std::max(1e-3f, dash)), gap_(std::max(0.0f, gap)) {
    set_fill(false).set_stroke(color, width);

    const Vec2 d = end_ - start_;
    const float L = d.length();
    if (L < 1e-6f) return;
    const Vec2 dir = d * (1.0f / L);
    const float step = dash_ + gap_;
    for (float pos = 0.0f; pos < L - 1e-5f; pos += step) {
        const float a = pos;
        const float b = std::min(L, pos + dash_);
        extra_paths_.push_back({start_ + dir * a, start_ + dir * b});
    }
}

std::unique_ptr<Mobject> DashedLine::clone() const {
    auto c = std::make_unique<DashedLine>(start_, end_, dash_, gap_, stroke_color(),
                                          stroke_width());
    c->copy_state_from(*this);
    return c;
}

Star::Star(int points, float outer_radius, float inner_radius, float start_angle)
    : spikes_(std::max(3, points)), outer_radius_(outer_radius),
      inner_radius_(inner_radius > 0.0f ? inner_radius : outer_radius * 0.45f),
      start_angle_(start_angle) {
    rebuild();
}

void Star::rebuild() {
    points_.clear();
    const int n = spikes_ * 2;
    points_.reserve(static_cast<std::size_t>(n));
    const float step = static_cast<float>(PI) * 2.0f / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        const float r = (i % 2 == 0) ? outer_radius_ : inner_radius_;
        const float a = start_angle_ + step * static_cast<float>(i);
        points_.emplace_back(r * std::cos(a), r * std::sin(a));
    }
}

std::unique_ptr<Mobject> Star::clone() const {
    auto s = std::make_unique<Star>(spikes_, outer_radius_, inner_radius_, start_angle_);
    s->copy_state_from(*this);
    return s;
}

Triangle::Triangle(float side)
    : RegularPolygon(3, side / 1.7320508f, 1.5707963f), side_(side) {}

std::unique_ptr<Mobject> Triangle::clone() const {
    auto t = std::make_unique<Triangle>(side_);
    t->copy_state_from(*this);
    return t;
}

SurroundingRectangle::SurroundingRectangle(MobjectPtr target, float buff, const Color& color,
                                           float width)
    : buff_(buff) {
    set_fill(false).set_stroke(color, width);

    Vec2 lo{-buff, -buff};
    Vec2 hi{buff, buff};
    if (target) {
        Vec2 tlo{}, thi{};
        if (target->world_bounds(tlo, thi)) {
            lo = Vec2{tlo.x - buff, tlo.y - buff};
            hi = Vec2{thi.x + buff, thi.y + buff};
        } else {
            const Vec2 p = target->position();
            lo = Vec2{p.x - buff, p.y - buff};
            hi = Vec2{p.x + buff, p.y + buff};
        }
    }
    lo_ = lo;
    hi_ = hi;
    points_ = {{lo.x, lo.y}, {hi.x, lo.y}, {hi.x, hi.y}, {lo.x, hi.y}, {lo.x, lo.y}};
}

std::unique_ptr<Mobject> SurroundingRectangle::clone() const {
    auto r = std::make_unique<SurroundingRectangle>(nullptr, buff_, stroke_color(),
                                                    stroke_width());
    r->lo_ = lo_;
    r->hi_ = hi_;
    r->points_ = points_;
    r->copy_state_from(*this);
    return r;
}

// ---------------------------------------------------------------------------
// 便捷工厂
// ---------------------------------------------------------------------------

MobjectHandle make_circle(float radius) {
    return MobjectHandle(std::make_shared<Circle>(radius));
}
MobjectHandle make_square(float side) { return MobjectHandle(std::make_shared<Square>(side)); }
MobjectHandle make_rectangle(float width, float height) {
    return MobjectHandle(std::make_shared<Rectangle>(width, height));
}
MobjectHandle make_line(const Vec2& start, const Vec2& end) {
    return MobjectHandle(std::make_shared<Line>(start, end));
}
MobjectHandle make_arrow(const Vec2& start, const Vec2& end) {
    return MobjectHandle(std::make_shared<Arrow>(start, end));
}
MobjectHandle make_dot(float radius) { return MobjectHandle(std::make_shared<Dot>(radius)); }
MobjectHandle make_polygon(std::vector<Vec2> vertices) {
    return MobjectHandle(std::make_shared<Polygon>(std::move(vertices)));
}
MobjectHandle make_regular_polygon(int n, float radius) {
    return MobjectHandle(std::make_shared<RegularPolygon>(n, radius));
}
MobjectHandle make_brace(const Vec2& start, const Vec2& end, float height, bool up,
                         const Color& color, float width) {
    return MobjectHandle(std::make_shared<Brace>(start, end, height, up, color, width));
}
MobjectHandle make_dashed_line(const Vec2& start, const Vec2& end, float dash, float gap,
                               const Color& color, float width) {
    return MobjectHandle(std::make_shared<DashedLine>(start, end, dash, gap, color, width));
}
MobjectHandle make_star(int points, float outer_radius, float inner_radius) {
    return MobjectHandle(std::make_shared<Star>(points, outer_radius, inner_radius));
}
MobjectHandle make_triangle(float side) {
    return MobjectHandle(std::make_shared<Triangle>(side));
}
MobjectHandle make_surrounding_rectangle(MobjectPtr target, float buff, const Color& color,
                                         float width) {
    return MobjectHandle(
        std::make_shared<SurroundingRectangle>(std::move(target), buff, color, width));
}

// MobjectHandle::set_radius 需要知道 Circle 的定义，放在这里实现
MobjectHandle MobjectHandle::set_radius(float r) const {
    if (auto* c = dynamic_cast<Circle*>(get())) c->set_radius(r);
    return *this;
}

}  // namespace mathanim
