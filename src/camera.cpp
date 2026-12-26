#include "mathanim/camera.hpp"

#include <algorithm>
#include <cmath>

namespace mathanim {

Camera::Camera(float base_width) : base_width_(base_width > 1e-6f ? base_width : 14.0f) {}

Camera& Camera::set_zoom(float zoom) {
    scale_ = zoom > 1e-6f ? zoom : 1e-6f;
    return *this;
}

Camera& Camera::set_world_width(float world_width) {
    if (world_width > 1e-6f) scale_ = base_width_ / world_width;
    return *this;
}

Camera& Camera::reset() {
    position_ = Vec2{0.0f, 0.0f};
    scale_ = 1.0f;
    return *this;
}

void Camera::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* c = dynamic_cast<const Camera*>(&other)) base_width_ = c->base_width_;
}

std::unique_ptr<Mobject> Camera::clone() const {
    auto c = std::make_unique<Camera>(base_width_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// CameraTo：同时插值画面中心与画面宽度
// ---------------------------------------------------------------------------
CameraTo::CameraTo(MobjectPtr camera, const Vec2& center, float world_width, double duration)
    : Animation(std::move(camera), duration), center_(center), world_width_(world_width) {
    recapture_start();
}

std::shared_ptr<Animation> CameraTo::clone() const {
    return std::make_shared<CameraTo>(*this);
}

void CameraTo::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
}

void CameraTo::interpolate(double alpha) {
    if (targets_.empty() || !targets_[0] || !start_snapshot_) return;
    auto* cam = dynamic_cast<Camera*>(targets_[0].get());
    const auto* start = dynamic_cast<const Camera*>(start_snapshot_.get());
    if (!cam || !start) return;

    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const Vec2 c0 = start->center();
    cam->move_to(Vec2{c0.x + (center_.x - c0.x) * a, c0.y + (center_.y - c0.y) * a});

    // 画面宽度按等比插值：视觉缩放速度均匀，不会先快后慢
    const float w0 = start->world_width();
    const float w1 = world_width_ > 1e-6f ? world_width_ : w0;
    if (w0 > 1e-6f && w1 > 1e-6f) {
        const float w = std::exp(std::log(w0) + (std::log(w1) - std::log(w0)) * a);
        cam->set_world_width(w);
    }
}

// ---------------------------------------------------------------------------
// FocusOn：按目标包围盒 + buff 聚焦（同时考虑视口比例）
// ---------------------------------------------------------------------------
FocusOn::FocusOn(MobjectPtr camera, MobjectPtr target, float buff, double duration,
                 float aspect)
    : Animation(std::move(camera), duration),
      focus_target_(std::move(target)),
      buff_(std::max(0.0f, buff)),
      aspect_(aspect > 1e-6f ? aspect : 16.0f / 9.0f) {
    recapture_start();
}

std::shared_ptr<Animation> FocusOn::clone() const {
    return std::make_shared<FocusOn>(*this);
}

void FocusOn::recapture_start() {
    has_target_ = false;
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    const auto* start = dynamic_cast<const Camera*>(start_snapshot_.get());
    if (!start) return;
    start_center_ = start->center();
    start_width_ = start->world_width();
    if (!focus_target_) return;

    Vec2 lo{0.0f, 0.0f}, hi{0.0f, 0.0f};
    focus_target_->world_bounds(lo, hi);
    const float w = (hi.x - lo.x) + 2.0f * buff_;
    const float h = (hi.y - lo.y) + 2.0f * buff_;
    target_center_ = Vec2{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f};
    target_width_ = std::max({1e-3f, w, h * aspect_});
    has_target_ = true;
}

void FocusOn::interpolate(double alpha) {
    if (!has_target_ || targets_.empty() || !targets_[0]) return;
    auto* cam = dynamic_cast<Camera*>(targets_[0].get());
    if (!cam) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    cam->move_to(Vec2{start_center_.x + (target_center_.x - start_center_.x) * a,
                      start_center_.y + (target_center_.y - start_center_.y) * a});
    const float w0 = start_width_ > 1e-6f ? start_width_ : 1e-6f;
    const float w1 = target_width_ > 1e-6f ? target_width_ : w0;
    const float w = std::exp(std::log(w0) + (std::log(w1) - std::log(w0)) * a);
    cam->set_world_width(w);
}

}  // namespace mathanim
