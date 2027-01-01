#include "mathanim/space3d.hpp"

#include <algorithm>
#include <cmath>

#include "mathanim/text.hpp"

namespace mathanim {

namespace {

constexpr float kDegToRad = static_cast<float>(PI) / 180.0f;

/// 相机基向量：forward（视线）、right（屏幕右）、up（屏幕上）
struct Basis {
    Vec3 eye;
    Vec3 forward;
    Vec3 right;
    Vec3 up;
};

Basis view_basis(const View3D& v) {
    Basis b;
    const float yaw = v.yaw_deg * kDegToRad;
    const float pitch = std::clamp(v.pitch_deg, -85.0f, 85.0f) * kDegToRad;
    const float cp = std::cos(pitch);
    const float sp = std::sin(pitch);
    b.eye = Vec3{v.target.x + v.distance * cp * std::cos(yaw),
                 v.target.y + v.distance * cp * std::sin(yaw),
                 v.target.z + v.distance * sp};
    b.forward = (v.target - b.eye).normalized();
    // z 向上：right = forward × worldUp；俯视接近 90° 时退化，用 +x 兜底
    Vec3 r = b.forward.cross(Vec3{0.0f, 0.0f, 1.0f});
    if (r.length() < 1e-5f) r = Vec3{1.0f, 0.0f, 0.0f};
    b.right = r.normalized();
    b.up = b.right.cross(b.forward);
    return b;
}

/// 把对象的 2D 本地坐标变换到世界坐标（与 Canvas::draw_object 的 to_world 一致，父变换为空）
Vec2 to_world_point(const Mobject& m, const Vec2& p) {
    const float s = m.scale_factor();
    const float a = m.rotation();
    const float c = std::cos(a);
    const float sn = std::sin(a);
    const Vec2 q{p.x * s, p.y * s};
    return Vec2{q.x * c - q.y * sn, q.x * sn + q.y * c} + m.position();
}

/// 颜色乘上对象不透明度（图元收集时用）
Color scaled_alpha(Color c, float k) {
    c.a = std::clamp(c.a * k, 0.0f, 1.0f);
    return c;
}

}  // namespace

// ---------------------------------------------------------------------------
// View3D
// ---------------------------------------------------------------------------
Vec3 View3D::eye() const { return view_basis(*this).eye; }

float View3D::depth(const Vec3& p) const {
    const Basis b = view_basis(*this);
    return (p - b.eye).dot(b.forward);
}

Vec2 View3D::project(const Vec3& p) const {
    const Basis b = view_basis(*this);
    const Vec3 d = p - b.eye;
    const float x = d.dot(b.right);
    const float y = d.dot(b.up);
    // 相机背后的点不能真的除以负数（会翻折到画面另一侧）：夹一个最小深度
    const float z = std::max(d.dot(b.forward), 0.15f);
    const float focal = (viewport.y * 0.5f) / std::tan(std::max(fov_deg, 5.0f) * 0.5f * kDegToRad);
    Vec2 out{x / z * focal, y / z * focal};
    // 极远处的点也别让折线撑爆包围盒（光栅化按包围盒扫像素）
    const float lim = 1.0e4f;
    out.x = std::clamp(out.x, -lim, lim);
    out.y = std::clamp(out.y, -lim, lim);
    return out;
}

View3D View3D::with_angles(const View3D& base, float yaw_deg, float pitch_deg) {
    View3D v = base;
    v.yaw_deg = yaw_deg;
    v.pitch_deg = std::clamp(pitch_deg, -85.0f, 85.0f);
    return v;
}

// ---------------------------------------------------------------------------
// Axes3D
// ---------------------------------------------------------------------------
Axes3D::Axes3D(const View3D& view, float length, int grid_n, float grid_step,
               const Color& grid_color)
    : view_(view), length_(length), grid_n_(grid_n), grid_step_(grid_step),
      grid_color_(grid_color) {
    // 子对象顺序固定：0=x 轴、1=y 轴、2=z 轴、其余是网格线（clone / rebuild 依赖这个顺序）
    const Color axis_colors[3] = {RED, GREEN, BLUE};
    for (int i = 0; i < 3; ++i) {
        auto axis = std::make_shared<PathMobject>();
        axis->set_fill(false);
        axis->set_stroke(axis_colors[i], 0.028f);
        add_child(axis);
    }
    if (grid_n_ > 0 && grid_step_ > 1e-5f) {
        const float half = static_cast<float>(grid_n_) * grid_step_;
        for (int k = -grid_n_; k <= grid_n_; ++k) {
            const float c = static_cast<float>(k) * grid_step_;
            // 平行 y 轴的线
            grid_a_.push_back(Vec3{c, -half, 0.0f});
            grid_b_.push_back(Vec3{c, half, 0.0f});
            // 平行 x 轴的线
            grid_a_.push_back(Vec3{-half, c, 0.0f});
            grid_b_.push_back(Vec3{half, c, 0.0f});
        }
        for (std::size_t i = 0; i < grid_a_.size(); ++i) {
            auto line = std::make_shared<PathMobject>();
            line->set_fill(false);
            line->set_stroke(grid_color_, 0.008f);
            add_child(line);
        }
    }
    rebuild();
}

Axes3D& Axes3D::set_axis_colors(const Color& x, const Color& y, const Color& z) {
    if (children_.size() >= 3) {
        children_[0]->set_stroke(x, children_[0]->stroke_width());
        children_[1]->set_stroke(y, children_[1]->stroke_width());
        children_[2]->set_stroke(z, children_[2]->stroke_width());
    }
    return *this;
}

Axes3D& Axes3D::set_width(float width) {
    for (std::size_t i = 0; i < 3 && i < children_.size(); ++i) {
        children_[i]->set_stroke(children_[i]->stroke_color(), width);
    }
    return *this;
}

MobjectHandle Axes3D::axis_x() const {
    return children_.size() > 0 ? MobjectHandle(children_[0]) : MobjectHandle();
}
MobjectHandle Axes3D::axis_y() const {
    return children_.size() > 1 ? MobjectHandle(children_[1]) : MobjectHandle();
}
MobjectHandle Axes3D::axis_z() const {
    return children_.size() > 2 ? MobjectHandle(children_[2]) : MobjectHandle();
}

void Axes3D::rebuild() {
    if (children_.size() < 3) return;
    const Vec2 o = view_.project(Vec3{0.0f, 0.0f, 0.0f});
    const Vec3 ends[3] = {Vec3{length_, 0.0f, 0.0f}, Vec3{0.0f, length_, 0.0f},
                          Vec3{0.0f, 0.0f, length_}};
    for (int i = 0; i < 3; ++i) {
        if (auto* p = dynamic_cast<PathMobject*>(children_[static_cast<std::size_t>(i)].get())) {
            p->set_points({o, view_.project(ends[i])});
        }
    }
    for (std::size_t i = 0; i < grid_a_.size() && 3 + i < children_.size(); ++i) {
        if (auto* p = dynamic_cast<PathMobject*>(children_[3 + i].get())) {
            p->set_points({view_.project(grid_a_[i]), view_.project(grid_b_[i])});
        }
    }
}

void Axes3D::set_view(const View3D& view) {
    view_ = view;
    rebuild();
}

void Axes3D::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f || children_.size() < 3) return;
    auto push_line = [&](const PathMobject& line, float depth) {
        if (line.points().size() < 2 || line.stroke_width() <= 0.0f) return;
        Primitive3D p;
        p.depth = depth;
        p.points.reserve(line.points().size());
        for (const Vec2& q : line.points()) p.points.push_back(to_world_point(*this, q));
        p.stroke_width = line.stroke_width();
        p.stroke_color = scaled_alpha(line.stroke_color(), opacity_ * line.opacity());
        out.push_back(std::move(p));
    };
    const Vec3 origin{0.0f, 0.0f, 0.0f};
    const Vec3 ends[3] = {Vec3{length_, 0.0f, 0.0f}, Vec3{0.0f, length_, 0.0f},
                          Vec3{0.0f, 0.0f, length_}};
    for (int i = 0; i < 3; ++i) {
        const auto* line =
            dynamic_cast<const PathMobject*>(children_[static_cast<std::size_t>(i)].get());
        if (!line) continue;
        push_line(*line, 0.5f * (view_.depth(origin) + view_.depth(ends[i])));
    }
    for (std::size_t i = 0; i < grid_a_.size() && 3 + i < children_.size(); ++i) {
        const auto* line = dynamic_cast<const PathMobject*>(children_[3 + i].get());
        if (!line) continue;
        push_line(*line, 0.5f * (view_.depth(grid_a_[i]) + view_.depth(grid_b_[i])));
    }
}

std::unique_ptr<Mobject> Axes3D::clone() const {
    auto c = std::make_unique<Axes3D>(view_, length_, grid_n_, grid_step_, grid_color_);
    c->copy_state_from(*this);  // 子对象数量相同 → 逐个子对象拷贝（点 / 颜色 / 线宽）
    return c;
}

// ---------------------------------------------------------------------------
// SpaceCurve
// ---------------------------------------------------------------------------
SpaceCurve::SpaceCurve(std::function<Vec3(double)> f, double t0, double t1, int samples,
                       const View3D& view, const Color& color, float width)
    : f_(std::move(f)), t0_(t0), t1_(t1), samples_(samples > 1 ? samples : 2), view_(view) {
    set_fill(false).set_stroke(color, width);
    rebuild();
}

void SpaceCurve::rebuild() {
    points_.clear();
    sample_depths_.clear();
    points_.reserve(static_cast<std::size_t>(samples_));
    sample_depths_.reserve(static_cast<std::size_t>(samples_));
    if (!f_) return;
    const double span = t1_ - t0_;
    for (int i = 0; i < samples_; ++i) {
        const double t = t0_ + span * static_cast<double>(i) / static_cast<double>(samples_ - 1);
        const Vec3 p = f_(t);
        points_.push_back(view_.project(p));
        sample_depths_.push_back(view_.depth(p));
    }
}

void SpaceCurve::set_view(const View3D& view) {
    view_ = view;
    rebuild();
}

void SpaceCurve::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f) return;
    const std::size_t n = points_.size();
    if (n < 2 || sample_depths_.size() != n) return;
    const float progress = std::clamp(draw_progress_, 0.0f, 1.0f);
    if (progress <= 0.0f) return;

    float total = 0.0f;
    for (std::size_t i = 1; i < n; ++i) total += (points_[i] - points_[i - 1]).length();
    const float target = total * progress;
    if (target <= 1e-7f) return;

    const Color stroke = scaled_alpha(stroke_width_ > 0.0f ? stroke_color_ : color_, opacity_);
    const float width = stroke_width_ > 0.0f ? stroke_width_ : 0.02f;
    float acc = 0.0f;
    // 逐段拆成图元（每段用自己的深度）：曲线穿过其它 3D 对象时，
    // 前面的段排到面的后面、后面的段排到面的前面，才能正确互相遮挡
    for (std::size_t i = 1; i < n && acc < target; ++i) {
        const float seg = (points_[i] - points_[i - 1]).length();
        const float frac = seg > 1e-9f ? std::min(1.0f, (target - acc) / seg) : 1.0f;
        const Vec2 a = points_[i - 1];
        const Vec2 b = frac >= 1.0f ? points_[i] : lerp(points_[i - 1], points_[i], frac);
        const float da = sample_depths_[i - 1];
        const float db = da + (sample_depths_[i] - da) * frac;
        Primitive3D p;
        p.depth = 0.5f * (da + db);
        p.points = {to_world_point(*this, a), to_world_point(*this, b)};
        p.stroke_width = width;
        p.stroke_color = stroke;
        out.push_back(std::move(p));
        acc += seg;
    }
}

std::unique_ptr<Mobject> SpaceCurve::clone() const {
    auto c = std::make_unique<SpaceCurve>(f_, t0_, t1_, samples_, view_, stroke_color(),
                                          stroke_width());
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// Surface3D
// ---------------------------------------------------------------------------
Surface3D::Surface3D(std::function<Vec3(double, double)> f,
                     double u0, double u1, int nu,
                     double v0, double v1, int nv,
                     const View3D& view,
                     const Color& color,
                     float edge_width,
                     const Color& edge_color,
                     SurfaceFillMode fill_mode)
    : f_(std::move(f)), u0_(u0), u1_(u1), v0_(v0), v1_(v1),
      nu_(std::max(1, nu)), nv_(std::max(1, nv)), view_(view),
      edge_width_(std::max(0.0f, edge_width)), edge_color_(edge_color),
      fill_mode_(fill_mode) {
    color_ = color;
    build_geometry();
    rebuild();
}

void Surface3D::build_geometry() {
    const std::size_t cols = static_cast<std::size_t>(nu_ + 1);
    verts_.assign(cols * static_cast<std::size_t>(nv_ + 1), Vec3{});
    if (f_) {
        for (int j = 0; j <= nv_; ++j) {
            const double v = v0_ + (v1_ - v0_) * (static_cast<double>(j) / nv_);
            for (int i = 0; i <= nu_; ++i) {
                const double u = u0_ + (u1_ - u0_) * (static_cast<double>(i) / nu_);
                verts_[static_cast<std::size_t>(j) * cols + static_cast<std::size_t>(i)] = f_(u, v);
            }
        }
    }
    const std::size_t nfaces = static_cast<std::size_t>(nu_) * static_cast<std::size_t>(nv_);
    if (faces_.size() != nfaces) {
        faces_.clear();
        faces_.reserve(nfaces);
        for (std::size_t k = 0; k < nfaces; ++k) {
            auto face = std::make_shared<PathMobject>();
            face->set_fill(true);
            faces_.push_back(std::move(face));
        }
    }
}

void Surface3D::rebuild() {
    order_.clear();
    if (faces_.empty()) {
        children_.clear();
        return;
    }

    const std::size_t cols = static_cast<std::size_t>(nu_ + 1);
    const Vec3 eye = view_.eye();
    Vec3 light = light_.normalized();
    if (light.length() < 1e-6f) light = Vec3{0.0f, 0.0f, 1.0f};

    face_depths_.assign(faces_.size(), 0.0f);
    order_.reserve(faces_.size());
    for (int j = 0; j < nv_; ++j) {
        for (int i = 0; i < nu_; ++i) {
            const std::size_t id = static_cast<std::size_t>(j) * static_cast<std::size_t>(nu_) +
                                   static_cast<std::size_t>(i);
            const Vec3& a = verts_[static_cast<std::size_t>(j) * cols + static_cast<std::size_t>(i)];
            const Vec3& b = verts_[static_cast<std::size_t>(j) * cols + static_cast<std::size_t>(i + 1)];
            const Vec3& c =
                verts_[static_cast<std::size_t>(j + 1) * cols + static_cast<std::size_t>(i + 1)];
            const Vec3& d = verts_[static_cast<std::size_t>(j + 1) * cols + static_cast<std::size_t>(i)];
            const Vec3 center = (a + b + c + d) * 0.25f;

            // 面法向 ∝ ∂u × ∂v（四边形用对角线叉积，非平面四边形也有稳定结果）
            const Vec3 n_raw = (c - a).cross(d - b);
            const float n_len = n_raw.length();
            const Vec3 to_eye = eye - center;
            const bool front = n_raw.dot(to_eye) > 0.0f;
            // 背面剔除：退化面（法向为 0）不剔除，避免整格消失
            if (cull_backface_ && n_len > 1e-12f && !front) continue;

            float diffuse = 0.0f;
            if (n_len > 1e-12f) {
                Vec3 n = n_raw / n_len;
                // 双面绘制时把法向翻到朝向相机的一侧再受光
                if (!front) n = n * -1.0f;
                diffuse = std::max(0.0f, n.dot(light));
            }
            const float factor = shading_ ? (ambient_ + (1.0f - ambient_) * diffuse) : 1.0f;
            Color fc = color_;
            fc.r = std::clamp(color_.r * factor, 0.0f, 1.0f);
            fc.g = std::clamp(color_.g * factor, 0.0f, 1.0f);
            fc.b = std::clamp(color_.b * factor, 0.0f, 1.0f);

            // 填充方式：
            //   Solid          面填充（可选描边由 edge_width_ 决定）
            //   Translucent    面填充 + alpha = fill_alpha_
            //   Wireframe      不填充，只描线（线色默认取面的明暗色）
            //   SolidWireframe 面填充 + 网格线（没设网格线时自动 0.010 细线）
            const bool fill_face = (fill_mode_ != SurfaceFillMode::Wireframe);
            if (fill_mode_ == SurfaceFillMode::Translucent) {
                fc.a = std::clamp(color_.a * fill_alpha_, 0.0f, 1.0f);
            }
            float stroke_w = edge_width_;
            Color stroke_c = edge_color_;
            bool stroke_uses_face = false;
            if ((fill_mode_ == SurfaceFillMode::Wireframe ||
                 fill_mode_ == SurfaceFillMode::SolidWireframe) &&
                stroke_w <= 1e-6f) {
                stroke_w = 0.010f;
                stroke_uses_face = true;
            }

            PathMobject& face = *faces_[id];
            face.set_fill(fill_face);
            face.set_color(fc);
            if (stroke_w > 1e-6f) {
                face.set_stroke(stroke_uses_face ? fc : stroke_c, stroke_w);
            } else {
                face.set_stroke(stroke_c, 0.0f);
            }

            Vec2 p0 = view_.project(a), p1 = view_.project(b), p2 = view_.project(c),
                 p3 = view_.project(d);
            if (fill_face && stroke_w <= 1e-6f) {
                // 关闭描边时，相邻面共用的抗锯齿边界会各自只盖住半个像素，
                // 背景从缝里透出来形成网格状暗线。各面沿质心方向外扩 ~0.6px
                // （按投影框宽度取比例，与分辨率无关），相邻面互相压住就没缝了。
                const Vec2 mid = (p0 + p1 + p2 + p3) * 0.25f;
                const float pad = view_.viewport.x * 0.0012f;
                auto grow = [&](const Vec2& p) {
                    const Vec2 d = p - mid;
                    const float len = d.length();
                    return len > 1e-6f ? p + d * (pad / len) : p;
                };
                p0 = grow(p0);
                p1 = grow(p1);
                p2 = grow(p2);
                p3 = grow(p3);
            }
            face.set_points({p0, p1, p2, p3});

            face_depths_[id] = view_.depth(center);
            order_.push_back(id);
        }
    }

    // 画家算法：远的先画、近的后画（后画的近面盖住先画的远面）；
    // 同深度按面编号排序，保证每次重建结果完全一致（确定性渲染）
    std::stable_sort(order_.begin(), order_.end(), [&](std::size_t x, std::size_t y) {
        if (face_depths_[x] > face_depths_[y]) return true;
        if (face_depths_[x] < face_depths_[y]) return false;
        return x < y;
    });

    children_.clear();
    children_.reserve(order_.size());
    for (std::size_t id : order_) children_.push_back(faces_[id]);
}

void Surface3D::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f) return;
    out.reserve(out.size() + order_.size());
    const std::size_t cols = static_cast<std::size_t>(nu_ + 1);
    for (std::size_t id : order_) {
        if (id >= faces_.size() || id >= face_depths_.size()) continue;
        const PathMobject& face = *faces_[id];
        if (face.points().size() < 3) continue;
        const float op = opacity_ * face.opacity();
        if (op <= 0.001f) continue;
        Primitive3D p;
        p.depth = face_depths_[id];
        p.points.reserve(face.points().size());
        for (const Vec2& q : face.points()) p.points.push_back(to_world_point(*this, q));
        if (face.filled()) {
            p.fill = true;
            p.color = scaled_alpha(face.color(), op);
            p.contours.push_back(p.points);
            // 逐顶点深度（与面四点 p0..p3 一一对应），z-buffer 用
            const std::size_t j = id / static_cast<std::size_t>(nu_);
            const std::size_t i = id % static_cast<std::size_t>(nu_);
            p.vertex_depths = {
                view_.depth(verts_[j * cols + i]),          // a = (i, j)
                view_.depth(verts_[j * cols + i + 1]),      // b = (i+1, j)
                view_.depth(verts_[(j + 1) * cols + i + 1]),  // c = (i+1, j+1)
                view_.depth(verts_[(j + 1) * cols + i]),      // d = (i, j+1)
            };
        }
        if (face.stroke_width() > 0.0f) {
            p.stroke_width = face.stroke_width();
            p.stroke_color = scaled_alpha(face.stroke_color(), op);
        }
        if (p.fill || p.stroke_width > 0.0f) out.push_back(std::move(p));
    }
}

Surface3D& Surface3D::set_shading(bool enabled) {
    shading_ = enabled;
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_light(const Vec3& toward_light) {
    light_ = toward_light;
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_ambient(float ambient) {
    ambient_ = std::clamp(ambient, 0.0f, 1.0f);
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_cull_backface(bool cull) {
    cull_backface_ = cull;
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_edges(float width, const Color& color) {
    edge_width_ = std::max(0.0f, width);
    edge_color_ = color;
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_fill_mode(SurfaceFillMode mode) {
    fill_mode_ = mode;
    rebuild();
    return *this;
}

Surface3D& Surface3D::set_fill_alpha(float alpha) {
    fill_alpha_ = std::clamp(alpha, 0.0f, 1.0f);
    rebuild();
    return *this;
}

Mobject& Surface3D::set_color(const Color& c) {
    color_ = c;
    rebuild();
    return *this;
}

void Surface3D::set_view(const View3D& view) {
    view_ = view;
    rebuild();
}

void Surface3D::copy_state_from(const Mobject& other) {
    const auto* s = dynamic_cast<const Surface3D*>(&other);
    if (!s) return;
    position_ = s->position_;
    scale_ = s->scale_;
    angle_ = s->angle_;
    color_ = s->color_;
    opacity_ = s->opacity_;
    filled_ = s->filled_;
    stroke_width_ = s->stroke_width_;
    stroke_color_ = s->stroke_color_;
    draw_progress_ = s->draw_progress_;
    draw_start_ = s->draw_start_;

    f_ = s->f_;
    u0_ = s->u0_;
    u1_ = s->u1_;
    v0_ = s->v0_;
    v1_ = s->v1_;
    nu_ = s->nu_;
    nv_ = s->nv_;
    view_ = s->view_;
    shading_ = s->shading_;
    light_ = s->light_;
    ambient_ = s->ambient_;
    cull_backface_ = s->cull_backface_;
    edge_width_ = s->edge_width_;
    edge_color_ = s->edge_color_;
    fill_mode_ = s->fill_mode_;
    fill_alpha_ = s->fill_alpha_;
    // 面对象按网格重建后重新投影 + 重排（children 顺序随视角变，不能按位置逐个拷）
    build_geometry();
    rebuild();
}

std::unique_ptr<Mobject> Surface3D::clone() const {
    auto c = std::make_unique<Surface3D>(f_, u0_, u1_, nu_, v0_, v1_, nv_, view_, color_,
                                         edge_width_, edge_color_, fill_mode_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// Orbit
// ---------------------------------------------------------------------------
Orbit::Orbit(const std::vector<MobjectPtr>& objects, float to_yaw_deg, float to_pitch_deg,
             double duration)
    : to_yaw_(to_yaw_deg), to_pitch_(to_pitch_deg) {
    duration_ = duration;
    targets_ = objects;
    recapture_start();
}

std::shared_ptr<Animation> Orbit::clone() const {
    return std::make_shared<Orbit>(*this);
}

void Orbit::recapture_start() {
    has_view_ = false;
    // 绑定场景级 3D 相机后，以场景视角为起点（与 set_camera_orientation 无缝衔接）
    if (const auto sp = scene_view_.lock()) {
        base_view_ = *sp;
        from_yaw_ = base_view_.yaw_deg;
        from_pitch_ = base_view_.pitch_deg;
        has_view_ = true;
        return;
    }
    for (const MobjectPtr& t : targets_) {
        if (const auto* o = dynamic_cast<const Object3D*>(t.get())) {
            base_view_ = o->view();
            from_yaw_ = base_view_.yaw_deg;
            from_pitch_ = base_view_.pitch_deg;
            has_view_ = true;
            break;
        }
    }
}

void Orbit::interpolate(double alpha) {
    if (!has_view_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const View3D v = View3D::with_angles(base_view_, from_yaw_ + (to_yaw_ - from_yaw_) * a,
                                         from_pitch_ + (to_pitch_ - from_pitch_) * a);
    // 场景级视角同步写回（Scene 每帧再传播给所有 Object3D，包括未列入 targets 的标签）
    if (const auto sp = scene_view_.lock()) *sp = v;
    for (const MobjectPtr& t : targets_) {
        if (auto* o = dynamic_cast<Object3D*>(t.get())) o->set_view(v);
    }
}

// ---------------------------------------------------------------------------
// Polyhedron3D
// ---------------------------------------------------------------------------
Polyhedron3D::Polyhedron3D(std::vector<Vec3> vertices, std::vector<std::vector<int>> faces,
                           const View3D& view, const Color& color, float edge_width,
                           const Color& edge_color)
    : verts_(std::move(vertices)), face_ids_(std::move(faces)), view_(view),
      edge_width_(std::max(0.0f, edge_width)), edge_color_(edge_color) {
    color_ = color;
    build_faces();
    rebuild();
}

void Polyhedron3D::build_faces() {
    faces_.clear();
    faces_.reserve(face_ids_.size());
    for (std::size_t i = 0; i < face_ids_.size(); ++i) {
        auto face = std::make_shared<PathMobject>();
        face->set_fill(true);
        faces_.push_back(std::move(face));
    }
}

void Polyhedron3D::rebuild() {
    order_.clear();
    if (faces_.empty() || verts_.empty()) {
        children_.clear();
        return;
    }

    // 凸多面体几何中心：用来判断面的"外侧"方向
    Vec3 center0{0.0f, 0.0f, 0.0f};
    for (const Vec3& v : verts_) center0 = center0 + v;
    center0 = center0 / static_cast<float>(verts_.size());

    const Vec3 eye = view_.eye();
    Vec3 light = light_.normalized();
    if (light.length() < 1e-6f) light = Vec3{0.0f, 0.0f, 1.0f};

    face_depths_.assign(faces_.size(), 0.0f);
    for (std::size_t f = 0; f < faces_.size(); ++f) {
        const std::vector<int>& ids = face_ids_[f];
        const std::size_t m = ids.size();
        PathMobject& face = *faces_[f];
        if (m < 3) {
            face.set_points({});
            continue;
        }

        Vec3 centroid{0.0f, 0.0f, 0.0f};
        Vec3 normal{0.0f, 0.0f, 0.0f};
        for (std::size_t k = 0; k < m; ++k) {
            const Vec3& a = verts_[static_cast<std::size_t>(ids[k])];
            const Vec3& b = verts_[static_cast<std::size_t>(ids[(k + 1) % m])];
            centroid = centroid + a;
            normal.x += (a.y - b.y) * (a.z + b.z);
            normal.y += (a.z - b.z) * (a.x + b.x);
            normal.z += (a.x - b.x) * (a.y + b.y);
        }
        centroid = centroid / static_cast<float>(m);

        // 自动定向：面法向必须朝向几何中心的外侧（凸体假设）；
        // 任意（非凸）网格可关掉，让面的朝向完全遵循输入顶点顺序
        if (auto_orient_ && normal.dot(centroid - center0) < 0.0f) normal = normal * -1.0f;
        const float n_len = normal.length();
        const Vec3 to_eye = eye - centroid;
        if (n_len <= 1e-12f || normal.dot(to_eye) <= 0.0f) {
            face.set_points({});  // 背面：剔除
            continue;
        }

        const Vec3 n = normal / n_len;
        const float diffuse = std::max(0.0f, n.dot(light));
        const float factor = shading_ ? (ambient_ + (1.0f - ambient_) * diffuse) : 1.0f;
        Color fc = color_;
        fc.r = std::clamp(color_.r * factor, 0.0f, 1.0f);
        fc.g = std::clamp(color_.g * factor, 0.0f, 1.0f);
        fc.b = std::clamp(color_.b * factor, 0.0f, 1.0f);

        std::vector<Vec2> pts;
        pts.reserve(m);
        for (int id : ids) {
            pts.push_back(view_.project(verts_[static_cast<std::size_t>(id)]));
        }
        if (edge_width_ <= 1e-6f) {
            // 无描边时沿质心向外扩 ~0.6px，消除相邻面抗锯齿缝
            Vec2 mid{0.0f, 0.0f};
            for (const Vec2& p : pts) mid = mid + p;
            mid = mid / static_cast<float>(pts.size());
            const float pad = view_.viewport.x * 0.0012f;
            for (Vec2& p : pts) {
                const Vec2 d = p - mid;
                const float len = d.length();
                if (len > 1e-6f) p = p + d * (pad / len);
            }
        }

        face.set_fill(true);
        face.set_color(fc);
        if (edge_width_ > 1e-6f) {
            face.set_stroke(edge_color_, edge_width_);
        } else {
            face.set_stroke(fc, 0.0f);
        }
        face.set_points(std::move(pts));

        face_depths_[f] = view_.depth(centroid);
        order_.push_back(f);
    }

    std::stable_sort(order_.begin(), order_.end(), [&](std::size_t x, std::size_t y) {
        if (face_depths_[x] > face_depths_[y]) return true;
        if (face_depths_[x] < face_depths_[y]) return false;
        return x < y;
    });

    children_.clear();
    children_.reserve(order_.size());
    for (std::size_t id : order_) children_.push_back(faces_[id]);
}

void Polyhedron3D::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f) return;
    out.reserve(out.size() + order_.size());
    for (std::size_t id : order_) {
        if (id >= faces_.size() || id >= face_depths_.size()) continue;
        const PathMobject& face = *faces_[id];
        if (face.points().size() < 3) continue;
        const float op = opacity_ * face.opacity();
        if (op <= 0.001f) continue;
        Primitive3D p;
        p.depth = face_depths_[id];
        p.points.reserve(face.points().size());
        for (const Vec2& q : face.points()) p.points.push_back(to_world_point(*this, q));
        if (face.filled()) {
            p.fill = true;
            p.color = scaled_alpha(face.color(), op);
            p.contours.push_back(p.points);
            // 逐顶点深度（面顶点顺序即轮廓顶点顺序）
            if (id < face_ids_.size()) {
                const std::vector<int>& ids = face_ids_[id];
                if (ids.size() == face.points().size()) {
                    p.vertex_depths.reserve(ids.size());
                    for (int v : ids) {
                        if (v < 0 || static_cast<std::size_t>(v) >= verts_.size()) {
                            p.vertex_depths.clear();
                            break;
                        }
                        p.vertex_depths.push_back(view_.depth(verts_[static_cast<std::size_t>(v)]));
                    }
                }
            }
        }
        if (face.stroke_width() > 0.0f) {
            p.stroke_width = face.stroke_width();
            p.stroke_color = scaled_alpha(face.stroke_color(), op);
        }
        if (p.fill || p.stroke_width > 0.0f) out.push_back(std::move(p));
    }
}

Polyhedron3D& Polyhedron3D::set_shading(bool enabled) {
    shading_ = enabled;
    rebuild();
    return *this;
}

Polyhedron3D& Polyhedron3D::set_light(const Vec3& toward_light) {
    light_ = toward_light;
    rebuild();
    return *this;
}

Polyhedron3D& Polyhedron3D::set_ambient(float ambient) {
    ambient_ = std::clamp(ambient, 0.0f, 1.0f);
    rebuild();
    return *this;
}

Polyhedron3D& Polyhedron3D::set_edges(float width, const Color& color) {
    edge_width_ = std::max(0.0f, width);
    edge_color_ = color;
    rebuild();
    return *this;
}

Polyhedron3D& Polyhedron3D::set_auto_orient(bool enabled) {
    auto_orient_ = enabled;
    rebuild();
    return *this;
}

Mobject& Polyhedron3D::set_color(const Color& c) {
    color_ = c;
    rebuild();
    return *this;
}

void Polyhedron3D::set_view(const View3D& view) {
    view_ = view;
    rebuild();
}

void Polyhedron3D::copy_state_from(const Mobject& other) {
    const auto* p = dynamic_cast<const Polyhedron3D*>(&other);
    if (!p) return;
    position_ = p->position_;
    scale_ = p->scale_;
    angle_ = p->angle_;
    color_ = p->color_;
    opacity_ = p->opacity_;
    filled_ = p->filled_;
    stroke_width_ = p->stroke_width_;
    stroke_color_ = p->stroke_color_;
    draw_progress_ = p->draw_progress_;
    draw_start_ = p->draw_start_;

    verts_ = p->verts_;
    face_ids_ = p->face_ids_;
    view_ = p->view_;
    edge_width_ = p->edge_width_;
    auto_orient_ = p->auto_orient_;
    edge_color_ = p->edge_color_;
    shading_ = p->shading_;
    light_ = p->light_;
    ambient_ = p->ambient_;
    build_faces();
    rebuild();
}

std::unique_ptr<Mobject> Polyhedron3D::clone() const {
    auto c = std::make_unique<Polyhedron3D>(verts_, face_ids_, view_, color_, edge_width_,
                                            edge_color_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// Arrow3D
// ---------------------------------------------------------------------------
Arrow3D::Arrow3D(const Vec3& start, const Vec3& end, const View3D& view, const Color& color,
                 float width, float head_length, float head_width)
    : start_(start), end_(end), view_(view), head_length_(head_length), head_width_(head_width) {
    set_fill(false).set_stroke(color, width);
    rebuild();
}

void Arrow3D::rebuild() {
    points_.clear();
    extra_paths_.clear();
    line_depths_.clear();
    extra_depths_.clear();
    const Vec3 d = end_ - start_;
    const float L = d.length();
    points_ = {view_.project(start_), view_.project(end_)};
    line_depths_ = {view_.depth(start_), view_.depth(end_)};
    if (L < 1e-6f) return;

    const Vec3 dir = d / L;
    const Vec3 helper = std::fabs(dir.z) < 0.9f ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = dir.cross(helper).normalized();
    const Vec3 w = dir.cross(u).normalized();
    const Vec3 base = end_ - dir * std::min(head_length_, L * 0.6f);
    for (const Vec3& axis : {u, w}) {
        const Vec3 w1 = base + axis * head_width_;
        const Vec3 w2 = base - axis * head_width_;
        extra_paths_.push_back({view_.project(w1), view_.project(end_)});
        extra_depths_.push_back({view_.depth(w1), view_.depth(end_)});
        extra_paths_.push_back({view_.project(w2), view_.project(end_)});
        extra_depths_.push_back({view_.depth(w2), view_.depth(end_)});
    }
}

void Arrow3D::set_view(const View3D& view) {
    view_ = view;
    rebuild();
}

void Arrow3D::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f || points_.size() < 2 || line_depths_.size() != 2) return;
    const float progress = std::clamp(draw_progress_, 0.0f, 1.0f);
    if (progress <= 0.0f) return;
    const Color stroke = scaled_alpha(stroke_width_ > 0.0f ? stroke_color_ : color_, opacity_);
    const float width = stroke_width_ > 0.0f ? stroke_width_ : 0.02f;

    // 主线：按 draw_progress 截断
    {
        const Vec2 b = progress >= 1.0f ? points_[1] : lerp(points_[0], points_[1], progress);
        const float db = line_depths_[0] + (line_depths_[1] - line_depths_[0]) * progress;
        Primitive3D p;
        p.depth = 0.5f * (line_depths_[0] + db);
        p.points = {to_world_point(*this, points_[0]), to_world_point(*this, b)};
        p.stroke_width = width;
        p.stroke_color = stroke;
        out.push_back(std::move(p));
    }
    // 四翼箭头头部：与旧渲染一致，始终完整绘制（靠 opacity 淡入）
    for (std::size_t i = 0; i < extra_paths_.size(); ++i) {
        const auto& sub = extra_paths_[i];
        if (sub.size() < 2) continue;
        float depth = 0.0f;
        if (i < extra_depths_.size() && extra_depths_[i].size() == sub.size()) {
            for (float d : extra_depths_[i]) depth += d;
            depth /= static_cast<float>(extra_depths_[i].size());
        } else {
            depth = line_depths_[1];
        }
        Primitive3D p;
        p.depth = depth;
        p.points.reserve(sub.size());
        for (const Vec2& q : sub) p.points.push_back(to_world_point(*this, q));
        p.stroke_width = width;
        p.stroke_color = stroke;
        out.push_back(std::move(p));
    }
}

std::unique_ptr<Mobject> Arrow3D::clone() const {
    auto c = std::make_unique<Arrow3D>(start_, end_, view_, stroke_color(), stroke_width(),
                                       head_length_, head_width_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// 3D 工厂：球面、正多面体、3D 箭头、3D 标签
// ---------------------------------------------------------------------------
namespace {

std::vector<Vec3> cube_vertices() {
    return {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
            {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
}

std::vector<std::vector<int>> cube_faces() {
    return {{4, 5, 6, 7}, {0, 3, 2, 1}, {1, 2, 6, 5}, {0, 4, 7, 3}, {3, 7, 6, 2}, {0, 1, 5, 4}};
}

std::vector<Vec3> tetra_vertices() {
    return {{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}};
}

std::vector<std::vector<int>> tetra_faces() {
    return {{0, 1, 2}, {0, 1, 3}, {0, 2, 3}, {1, 2, 3}};
}

std::vector<Vec3> octa_vertices() {
    return {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
}

std::vector<std::vector<int>> octa_faces() {
    return {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4},
            {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
}

std::vector<Vec3> icosa_vertices() {
    const float p = 1.6180339887f;
    return {{0, 1, p},  {0, -1, p},  {0, 1, -p},  {0, -1, -p}, {1, p, 0},  {-1, p, 0},
            {1, -p, 0}, {-1, -p, 0}, {p, 0, 1},   {-p, 0, 1},  {p, 0, -1}, {-p, 0, -1}};
}

std::vector<std::vector<int>> icosa_faces() {
    return {{0, 11, 5}, {0, 5, 1},  {0, 1, 7},  {0, 7, 10},  {0, 10, 11},
            {1, 5, 9},  {5, 11, 4}, {11, 10, 2},{10, 7, 6},  {7, 1, 8},
            {3, 9, 4},  {3, 4, 2},  {3, 2, 6},  {3, 6, 8},   {3, 8, 9},
            {4, 9, 5},  {2, 4, 11}, {6, 2, 10}, {8, 6, 7},   {9, 8, 1}};
}

/// 把单位顶点缩放到外接球半径并平移到 center
std::vector<Vec3> scale_to_radius(std::vector<Vec3> verts, float radius, const Vec3& center) {
    for (Vec3& v : verts) {
        const float len = v.length();
        if (len > 1e-9f) v = v * (radius / len);
        v = v + center;
    }
    return verts;
}

}  // namespace

std::shared_ptr<Surface3D> make_sphere(const Vec3& center, float radius, const View3D& view,
                                       const Color& color, int nu, int nv, float edge_width) {
    auto f = [center, radius](double u, double v) {
        const double su = std::sin(u);
        return Vec3{static_cast<float>(su * std::cos(v) * radius) + center.x,
                    static_cast<float>(su * std::sin(v) * radius) + center.y,
                    static_cast<float>(std::cos(u) * radius) + center.z};
    };
    auto sphere = std::make_shared<Surface3D>(f, 0.0, PI, std::max(4, nu), 0.0, 2.0 * PI,
                                              std::max(3, nv), view, color, edge_width);
    sphere->set_cull_backface(true);
    return sphere;
}

std::shared_ptr<Polyhedron3D> make_cube(const Vec3& center, float size, const View3D& view,
                                        const Color& color, float edge_width) {
    std::vector<Vec3> verts = cube_vertices();
    const float h = size * 0.5f;
    for (Vec3& v : verts) v = v * h + center;
    return std::make_shared<Polyhedron3D>(std::move(verts), cube_faces(), view, color,
                                          edge_width);
}

std::shared_ptr<Polyhedron3D> make_tetrahedron(const Vec3& center, float radius,
                                               const View3D& view, const Color& color,
                                               float edge_width) {
    return std::make_shared<Polyhedron3D>(scale_to_radius(tetra_vertices(), radius, center),
                                          tetra_faces(), view, color, edge_width);
}

std::shared_ptr<Polyhedron3D> make_octahedron(const Vec3& center, float radius,
                                              const View3D& view, const Color& color,
                                              float edge_width) {
    return std::make_shared<Polyhedron3D>(scale_to_radius(octa_vertices(), radius, center),
                                          octa_faces(), view, color, edge_width);
}

std::shared_ptr<Polyhedron3D> make_icosahedron(const Vec3& center, float radius,
                                               const View3D& view, const Color& color,
                                               float edge_width) {
    return std::make_shared<Polyhedron3D>(scale_to_radius(icosa_vertices(), radius, center),
                                          icosa_faces(), view, color, edge_width);
}

std::shared_ptr<Polyhedron3D> make_dodecahedron(const Vec3& center, float radius,
                                                const View3D& view, const Color& color,
                                                float edge_width) {
    // 正十二面体是正二十面体的对偶：顶点 = 二十面体各面心，每个面 = 绕二十面体顶点
    // 的一圈相邻面心（按绕轴极角排序得到五边形顺序）
    const std::vector<Vec3> ico = icosa_vertices();
    const std::vector<std::vector<int>> ico_faces = icosa_faces();

    std::vector<Vec3> dodeca;
    dodeca.reserve(ico_faces.size());
    for (const auto& f : ico_faces) {
        Vec3 c{0.0f, 0.0f, 0.0f};
        for (int id : f) c = c + ico[static_cast<std::size_t>(id)];
        dodeca.push_back(c / static_cast<float>(f.size()));
    }

    std::vector<std::vector<int>> faces;
    faces.reserve(ico.size());
    for (std::size_t v = 0; v < ico.size(); ++v) {
        const Vec3 axis = ico[v].normalized();
        const Vec3 helper = std::fabs(axis.z) < 0.9f ? Vec3{0.0f, 0.0f, 1.0f}
                                                     : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 b1 = axis.cross(helper).normalized();
        const Vec3 b2 = axis.cross(b1).normalized();
        std::vector<std::pair<float, int>> ring;
        for (std::size_t fi = 0; fi < ico_faces.size(); ++fi) {
            const auto& f = ico_faces[fi];
            if (std::find(f.begin(), f.end(), static_cast<int>(v)) == f.end()) continue;
            const float ang = std::atan2(dodeca[fi].dot(b2), dodeca[fi].dot(b1));
            ring.emplace_back(ang, static_cast<int>(fi));
        }
        std::sort(ring.begin(), ring.end());
        std::vector<int> face;
        face.reserve(ring.size());
        for (const auto& item : ring) face.push_back(item.second);
        if (face.size() >= 3) faces.push_back(std::move(face));
    }

    return std::make_shared<Polyhedron3D>(scale_to_radius(dodeca, radius, center), faces, view,
                                          color, edge_width);
}

std::shared_ptr<Arrow3D> make_arrow3d(const Vec3& start, const Vec3& end, const View3D& view,
                                      const Color& color, float width) {
    return std::make_shared<Arrow3D>(start, end, view, color, width);
}

std::shared_ptr<Label3D> make_label3d(const std::string& text, const Vec3& pos,
                                      const View3D& view, const Color& color, float font_size) {
    return std::make_shared<Label3D>(text, pos, view, color, font_size);
}

// ---------------------------------------------------------------------------
// Label3D：跟随锚点投影的 3D 文字标签
// ---------------------------------------------------------------------------
Label3D::Label3D(const std::string& text, const Vec3& anchor, const View3D& view,
                 const Color& color, float font_size)
    : Text(text, font_size, FontSet::load_default()), anchor_(anchor), view_(view) {
    set_color(color);
    reposition();
}

Label3D& Label3D::set_anchor(const Vec3& anchor) {
    anchor_ = anchor;
    reposition();
    return *this;
}

Label3D& Label3D::set_offset(const Vec2& offset) {
    offset_ = offset;
    reposition();
    return *this;
}

void Label3D::reposition() { move_to(view_.project(anchor_) + offset_); }

void Label3D::set_view(const View3D& view) {
    view_ = view;
    reposition();
}

void Label3D::collect_primitives_3d(std::vector<Primitive3D>& out) const {
    if (opacity_ <= 0.001f) return;
    const float depth = view_.depth(anchor_);
    for (const ContourGroup& group : fill_groups()) {
        if (group.empty()) continue;
        Primitive3D p;
        p.depth = depth;
        p.fill = true;
        p.color = scaled_alpha(color_, opacity_);
        ContourGroup cg;
        cg.reserve(group.size());
        for (const Contour& contour : group) {
            Contour c;
            c.reserve(contour.size());
            for (const Vec2& q : contour) c.push_back(to_world_point(*this, q));
            cg.push_back(std::move(c));
        }
        p.contours = std::move(cg);
        out.push_back(std::move(p));
    }
}

std::unique_ptr<Mobject> Label3D::clone() const {
    auto c = std::make_unique<Label3D>(content(), anchor_, view_, color(), font_size());
    c->copy_state_from(*this);
    return c;
}

void Label3D::copy_state_from(const Mobject& other) {
    Text::copy_state_from(other);
    if (const auto* l = dynamic_cast<const Label3D*>(&other)) {
        anchor_ = l->anchor_;
        offset_ = l->offset_;
        view_ = l->view_;
    }
    reposition();
}

}  // namespace mathanim
