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
