#include "mathanim/space3d.hpp"

#include <algorithm>
#include <cmath>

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
    points_.reserve(static_cast<std::size_t>(samples_));
    if (!f_) return;
    const double span = t1_ - t0_;
    for (int i = 0; i < samples_; ++i) {
        const double t = t0_ + span * static_cast<double>(i) / static_cast<double>(samples_ - 1);
        points_.push_back(view_.project(f_(t)));
    }
}

void SpaceCurve::set_view(const View3D& view) {
    view_ = view;
    rebuild();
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

    std::vector<float> depths(faces_.size(), 0.0f);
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
                const float pad = view_.viewport.x * 0.0006f;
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

            depths[id] = view_.depth(center);
            order_.push_back(id);
        }
    }

    // 画家算法：远的先画、近的后画（后画的近面盖住先画的远面）；
    // 同深度按面编号排序，保证每次重建结果完全一致（确定性渲染）
    std::stable_sort(order_.begin(), order_.end(), [&](std::size_t x, std::size_t y) {
        if (depths[x] > depths[y]) return true;
        if (depths[x] < depths[y]) return false;
        return x < y;
    });

    children_.clear();
    children_.reserve(order_.size());
    for (std::size_t id : order_) children_.push_back(faces_[id]);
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
    for (const MobjectPtr& t : targets_) {
        if (auto* o = dynamic_cast<Object3D*>(t.get())) o->set_view(v);
    }
}

}  // namespace mathanim
