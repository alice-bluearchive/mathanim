#include "mathanim/animation.hpp"

#include <algorithm>
#include <cmath>

#include "mathanim/text.hpp"

namespace mathanim {

Animation::Animation(MobjectPtr target, double duration) : duration_(duration) {
    if (target) targets_.push_back(std::move(target));
}

// ---------------------------------------------------------------------------
// Create：沿路径逐渐画出 + 淡入
// ---------------------------------------------------------------------------
Create::Create(MobjectPtr target, double duration) : Animation(target, duration) {
    if (!targets_.empty()) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> Create::clone() const {
    return std::make_shared<Create>(*this);
}

void Create::interpolate(double alpha) {
    if (targets_.empty()) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->set_draw_progress(a);
    targets_[0]->set_opacity(base_opacity_ * a);
}

// ---------------------------------------------------------------------------
// FadeIn / FadeOut
// ---------------------------------------------------------------------------
FadeIn::FadeIn(MobjectPtr target, double duration) : Animation(target, duration) {
    if (!targets_.empty()) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> FadeIn::clone() const {
    return std::make_shared<FadeIn>(*this);
}

void FadeIn::interpolate(double alpha) {
    if (targets_.empty()) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->set_opacity(base_opacity_ * a);
}

FadeOut::FadeOut(MobjectPtr target, double duration) : Animation(target, duration) {
    if (!targets_.empty()) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> FadeOut::clone() const {
    return std::make_shared<FadeOut>(*this);
}

void FadeOut::interpolate(double alpha) {
    if (targets_.empty()) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->set_opacity(base_opacity_ * (1.0f - a));
}

// ---------------------------------------------------------------------------
// Indicate / Wiggle / GrowFromCenter / MoveAlongPath（Manim 经典动画）
// ---------------------------------------------------------------------------
namespace {

/// 0 → 1 → 0 脉冲（端点精确为 0，保证动画首尾完全复原）
float pulse01(float a) {
    if (a <= 0.0f || a >= 1.0f) return 0.0f;
    return std::sin(a * static_cast<float>(PI));
}

}  // namespace

Indicate::Indicate(MobjectPtr target, const Color& highlight, float scale_factor,
                   double duration)
    : Animation(std::move(target), duration), highlight_(highlight),
      scale_factor_(scale_factor) {
    capture();
}

void Indicate::capture() {
    has_base_ = !targets_.empty() && targets_[0] != nullptr;
    if (!has_base_) return;
    base_scale_ = targets_[0]->scale_factor();
    base_color_ = targets_[0]->color();
}

void Indicate::recapture_start() { capture(); }

std::shared_ptr<Animation> Indicate::clone() const {
    return std::make_shared<Indicate>(*this);
}

void Indicate::interpolate(double alpha) {
    if (targets_.empty() || !has_base_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const float p = pulse01(a);
    Mobject& t = *targets_[0];
    t.scale_to(base_scale_ * (1.0f + (scale_factor_ - 1.0f) * p));
    t.set_color(lerp_color(base_color_, highlight_, p));
}

Wiggle::Wiggle(MobjectPtr target, float scale_value, float rotation_angle, int n_wiggles,
               double duration)
    : Animation(std::move(target), duration), scale_value_(scale_value),
      rotation_angle_(rotation_angle), n_wiggles_(n_wiggles > 0 ? n_wiggles : 1) {
    capture();
}

void Wiggle::capture() {
    has_base_ = !targets_.empty() && targets_[0] != nullptr;
    if (!has_base_) return;
    base_scale_ = targets_[0]->scale_factor();
    base_angle_ = targets_[0]->rotation();
}

void Wiggle::recapture_start() { capture(); }

std::shared_ptr<Animation> Wiggle::clone() const {
    return std::make_shared<Wiggle>(*this);
}

void Wiggle::interpolate(double alpha) {
    if (targets_.empty() || !has_base_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const float p = pulse01(a);
    const float fade = 1.0f - a;
    const float rot =
        (a <= 0.0f || a >= 1.0f) ? 0.0f
                                 : rotation_angle_ * std::sin(TAU * static_cast<float>(n_wiggles_) * a) *
                                       fade;
    Mobject& t = *targets_[0];
    t.scale_to(base_scale_ * (1.0f + (scale_value_ - 1.0f) * p));
    t.set_rotation(base_angle_ + rot);
}

GrowFromCenter::GrowFromCenter(MobjectPtr target, double duration)
    : Animation(std::move(target), duration) {
    capture();
}

void GrowFromCenter::capture() {
    has_base_ = !targets_.empty() && targets_[0] != nullptr;
    if (!has_base_) return;
    base_scale_ = targets_[0]->scale_factor();
    base_opacity_ = targets_[0]->opacity();
}

void GrowFromCenter::recapture_start() { capture(); }

std::shared_ptr<Animation> GrowFromCenter::clone() const {
    return std::make_shared<GrowFromCenter>(*this);
}

void GrowFromCenter::interpolate(double alpha) {
    if (targets_.empty() || !has_base_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    Mobject& t = *targets_[0];
    t.scale_to(base_scale_ * a);
    t.set_opacity(base_opacity_ * a);
}

Vec2 sample_polyline(const std::vector<Vec2>& path, float t) {
    if (path.empty()) return Vec2{0.0f, 0.0f};
    if (path.size() == 1) return path.front();
    const float frac = std::clamp(t, 0.0f, 1.0f);

    float total = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i) total += (path[i] - path[i - 1]).length();
    if (total <= 1e-6f) return path.front();

    const float target = total * frac;
    float acc = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i) {
        const Vec2 d = path[i] - path[i - 1];
        const float seg = d.length();
        if (acc + seg >= target && seg > 1e-9f) {
            return lerp(path[i - 1], path[i], (target - acc) / seg);
        }
        acc += seg;
    }
    return path.back();
}

MoveAlongPath::MoveAlongPath(MobjectPtr target, std::vector<Vec2> path, double duration)
    : Animation(std::move(target), duration), path_(std::move(path)) {}

MoveAlongPath::MoveAlongPath(MobjectPtr target, MobjectPtr path, double duration)
    : Animation(std::move(target), duration), path_obj_(std::move(path)) {
    if (path_obj_) path_ = path_obj_->world_points();
}

void MoveAlongPath::recapture_start() {
    if (path_obj_) path_ = path_obj_->world_points();
}

std::shared_ptr<Animation> MoveAlongPath::clone() const {
    return std::make_shared<MoveAlongPath>(*this);
}

void MoveAlongPath::interpolate(double alpha) {
    if (targets_.empty() || targets_[0] == nullptr || path_.empty()) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->move_to(sample_polyline(path_, a));
}

// ---------------------------------------------------------------------------
// Transform：target 逐渐变成 source 的样子
//
// 关键点（方案 §5.1）：两点数可能不同，morph_points 会先按弧长重采样对齐。
// 起点用构造时的快照，保证逐帧调用幂等。
// ---------------------------------------------------------------------------
Transform::Transform(MobjectPtr target, MobjectPtr source, double duration)
    : Animation(target, duration), source_(std::move(source)) {
    if (!targets_.empty()) start_snapshot_ = targets_[0]->clone();
}

std::shared_ptr<Animation> Transform::clone() const {
    return std::make_shared<Transform>(*this);
}

void Transform::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
}

void Transform::interpolate(double alpha) {
    if (targets_.empty() || !source_ || !start_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->blend(*start_snapshot_, *source_, a);
}

ReplacementTransform::ReplacementTransform(MobjectPtr target, MobjectPtr source, double duration)
    : Transform(target, source, duration) {}

std::shared_ptr<Animation> ReplacementTransform::clone() const {
    return std::make_shared<ReplacementTransform>(*this);
}

void ReplacementTransform::finalize() { run_on_finish(); }

// ---------------------------------------------------------------------------
// TransformMatchingTex：按符号键匹配的形变
// ---------------------------------------------------------------------------
TransformMatchingTex::TransformMatchingTex(MobjectPtr target, MobjectPtr source, double duration)
    : Transform(std::move(target), std::move(source), duration) {}

std::shared_ptr<Animation> TransformMatchingTex::clone() const {
    return std::make_shared<TransformMatchingTex>(*this);
}

void TransformMatchingTex::interpolate(double alpha) {
    if (targets_.empty() || !source_ || !start_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    auto* dst = dynamic_cast<MathText*>(targets_[0].get());
    const auto* start = dynamic_cast<const MathText*>(start_snapshot_.get());
    const auto* src = dynamic_cast<const MathText*>(source_.get());
    if (dst && start && src) {
        dst->blend_matched(*start, *src, a);
    } else {
        targets_[0]->blend(*start_snapshot_, *source_, a);  // 非公式：退化成普通形变
    }
}

// ---------------------------------------------------------------------------
// Shift / Rotate / ScaleTo：一律用"起点快照 → 终点快照"的方式插值
// ---------------------------------------------------------------------------
Shift::Shift(MobjectPtr target, const Vec2& delta, double duration)
    : Animation(target, duration), delta_(delta) {
    if (!targets_.empty()) {
        start_snapshot_ = targets_[0]->clone();
        end_snapshot_ = targets_[0]->clone();
        end_snapshot_->shift(delta);
    }
}

std::shared_ptr<Animation> Shift::clone() const {
    return std::make_shared<Shift>(*this);
}

void Shift::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    end_snapshot_ = targets_[0]->clone();
    end_snapshot_->shift(delta_);
}

void Shift::interpolate(double alpha) {
    if (targets_.empty() || !start_snapshot_ || !end_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->blend(*start_snapshot_, *end_snapshot_, a);
}

Rotate::Rotate(MobjectPtr target, float radians, double duration)
    : Animation(target, duration), radians_(radians) {
    if (!targets_.empty()) {
        start_snapshot_ = targets_[0]->clone();
        end_snapshot_ = targets_[0]->clone();
        end_snapshot_->rotate(radians);
    }
}

std::shared_ptr<Animation> Rotate::clone() const {
    return std::make_shared<Rotate>(*this);
}

void Rotate::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    end_snapshot_ = targets_[0]->clone();
    end_snapshot_->rotate(radians_);
}

void Rotate::interpolate(double alpha) {
    if (targets_.empty() || !start_snapshot_ || !end_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->blend(*start_snapshot_, *end_snapshot_, a);
}

ScaleTo::ScaleTo(MobjectPtr target, float factor, double duration)
    : Animation(target, duration), factor_(factor) {
    if (!targets_.empty()) {
        start_snapshot_ = targets_[0]->clone();
        end_snapshot_ = targets_[0]->clone();
        end_snapshot_->scale_to(factor);
    }
}

std::shared_ptr<Animation> ScaleTo::clone() const {
    return std::make_shared<ScaleTo>(*this);
}

void ScaleTo::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    end_snapshot_ = targets_[0]->clone();
    end_snapshot_->scale_to(factor_);
}

void ScaleTo::interpolate(double alpha) {
    if (targets_.empty() || !start_snapshot_ || !end_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->blend(*start_snapshot_, *end_snapshot_, a);
}

}  // namespace mathanim
