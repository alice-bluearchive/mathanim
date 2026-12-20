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

}  // namespace mathanim
