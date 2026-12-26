#include "mathanim/animation.hpp"

#include <algorithm>
#include <cmath>

#include "mathanim/shapes.hpp"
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
// Write：文字逐字形显现 / 路径沿弧长画出
// ---------------------------------------------------------------------------
Write::Write(MobjectPtr target, double duration) : Animation(std::move(target), duration) {
    if (!targets_.empty()) {
        const Mobject* t = targets_[0].get();
        base_opacity_ = t->opacity();
        per_glyph_ = dynamic_cast<const Text*>(t) != nullptr ||
                     dynamic_cast<const MathText*>(t) != nullptr;
    }
}

std::shared_ptr<Animation> Write::clone() const {
    return std::make_shared<Write>(*this);
}

void Write::interpolate(double alpha) {
    if (targets_.empty() || !targets_[0]) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    if (per_glyph_) {
        // 文字/公式：不整体淡入，由 fill_groups 按进度切出前若干个字形
        targets_[0]->set_draw_range(0.0f, a);
        targets_[0]->set_opacity(base_opacity_);
    } else {
        targets_[0]->set_draw_progress(a);
        targets_[0]->set_opacity(base_opacity_ * a);
    }
}

// ---------------------------------------------------------------------------
// ShowPartial / ShowPassingFlash
// ---------------------------------------------------------------------------
ShowPartial::ShowPartial(MobjectPtr target, float t1, float t2, double duration)
    : Animation(std::move(target), duration),
      t1_(std::clamp(std::min(t1, t2), 0.0f, 1.0f)),
      t2_(std::clamp(std::max(t1, t2), 0.0f, 1.0f)) {
    if (!targets_.empty() && targets_[0]) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> ShowPartial::clone() const {
    return std::make_shared<ShowPartial>(*this);
}

void ShowPartial::recapture_start() {
    if (!targets_.empty() && targets_[0]) base_opacity_ = targets_[0]->opacity();
}

void ShowPartial::interpolate(double alpha) {
    (void)alpha;
    if (targets_.empty() || !targets_[0]) return;
    targets_[0]->set_draw_range(t1_, t2_);
    targets_[0]->set_opacity(base_opacity_);
}

ShowPassingFlash::ShowPassingFlash(MobjectPtr target, float time_width, double duration)
    : Animation(std::move(target), duration),
      time_width_(std::clamp(time_width, 0.01f, 1.0f)) {
    if (!targets_.empty() && targets_[0]) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> ShowPassingFlash::clone() const {
    return std::make_shared<ShowPassingFlash>(*this);
}

void ShowPassingFlash::recapture_start() {
    if (!targets_.empty() && targets_[0]) base_opacity_ = targets_[0]->opacity();
}

void ShowPassingFlash::interpolate(double alpha) {
    if (targets_.empty() || !targets_[0]) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const float w = time_width_;
    // 滑动窗口 [a - w, a]，起点截在 0、终点截在 1
    const float t1 = std::max(0.0f, a - w);
    const float t2 = a;
    targets_[0]->set_draw_range(t1, t2);
    // 淡入淡出：窗口从起点滑出时淡入，滑到终点时淡出，动画结束完全消失
    float fade = 1.0f;
    if (w > 1e-6f) fade = std::min({1.0f, a / w, (1.0f - a) / w});
    targets_[0]->set_opacity(base_opacity_ * std::clamp(fade, 0.0f, 1.0f));
}

// ---------------------------------------------------------------------------
// UpdateFromAlphaFunc / AlwaysRedraw / Restore
// ---------------------------------------------------------------------------
UpdateFromAlphaFunc::UpdateFromAlphaFunc(MobjectPtr target, UpdateFn fn, double duration)
    : Animation(std::move(target), duration), fn_(std::move(fn)) {}

std::shared_ptr<Animation> UpdateFromAlphaFunc::clone() const {
    return std::make_shared<UpdateFromAlphaFunc>(*this);
}

void UpdateFromAlphaFunc::interpolate(double alpha) {
    if (targets_.empty() || !targets_[0] || !fn_) return;
    fn_(*targets_[0], static_cast<float>(std::clamp(alpha, 0.0, 1.0)));
}

AlwaysRedraw::AlwaysRedraw(MobjectPtr target, UpdateFn fn, double duration)
    : Animation(std::move(target), duration), fn_(std::move(fn)) {}

std::shared_ptr<Animation> AlwaysRedraw::clone() const {
    MobjectPtr target = targets_.empty() ? nullptr : targets_[0];
    return std::make_shared<AlwaysRedraw>(std::move(target), fn_, duration_);
}

void AlwaysRedraw::recapture_start() {
    if (installed_ || !fn_ || targets_.empty() || !targets_[0]) return;
    targets_[0]->add_updater(fn_);
    installed_ = true;
}

void AlwaysRedraw::interpolate(double alpha) {
    (void)alpha;  // 真正的更新由挂在目标上的每帧 updater 完成
}

Restore::Restore(MobjectPtr target, double duration) : Animation(std::move(target), duration) {
    if (!targets_.empty() && targets_[0]) start_snapshot_ = targets_[0]->clone();
}

std::shared_ptr<Animation> Restore::clone() const {
    return std::make_shared<Restore>(*this);
}

void Restore::interpolate(double alpha) {
    if (targets_.empty() || !targets_[0] || !start_snapshot_) return;
    if (alpha <= 0.0) return;
    targets_[0]->copy_state_from(*start_snapshot_);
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

// ---------------------------------------------------------------------------
// 组合动画（Composite / Succession / AnimationGroup / LaggedStart / ...）
// ---------------------------------------------------------------------------
namespace {

/// 子动画在局部进度 local（未缓动）处推进。
/// 还没开始的子动画：只有定义预状态的（Create / FadeIn 等）才写一次起始状态，
/// 其余保持沉默——否则后面的子动画会用旧快照把前面刚算出的位移覆盖回去。
void drive_child(const std::shared_ptr<Animation>& child, double local) {
    if (!child) return;
    if (local <= 0.0) {
        if (child->defines_prestate()) child->interpolate(0.0);
        return;
    }
    child->interpolate(child->eased(std::min(local, 1.0)));
}

}  // namespace

Composite::Composite(std::vector<std::shared_ptr<Animation>> children, double duration)
    : children_(std::move(children)) {
    duration_ = duration;
    easing_ = easing::linear;  // 子动画各自缓动，组合层不再二次缓动
    collect_targets();
}

void Composite::collect_targets() {
    targets_.clear();
    for (const auto& c : children_) {
        if (!c) continue;
        for (const auto& t : c->targets()) {
            if (!t) continue;
            bool seen = false;
            for (const auto& existing : targets_) {
                if (existing == t) {
                    seen = true;
                    break;
                }
            }
            if (!seen) targets_.push_back(t);
        }
    }
}

std::vector<std::shared_ptr<Animation>> Composite::clone_children() const {
    std::vector<std::shared_ptr<Animation>> out;
    out.reserve(children_.size());
    for (const auto& c : children_) out.push_back(c ? c->clone() : nullptr);
    return out;
}

void Composite::recapture_start() { recapture_children(false); }

void Composite::recapture_children(bool step_through) {
    for (const auto& c : children_) {
        if (!c) continue;
        c->recapture_start();
        // 顺序型组合：把前一个子动画推进到终点，下一个子动画的起点快照才抓得对
        if (step_through) c->interpolate(c->eased(1.0));
    }
}

bool Composite::defines_prestate() const {
    for (const auto& c : children_) {
        if (c && c->defines_prestate()) return true;
    }
    return false;
}

void Composite::finalize() {
    for (const auto& c : children_) {
        if (c) c->finalize();
    }
}

void Composite::for_each(const std::function<void(Animation&)>& fn) {
    if (fn) fn(*this);
    for (const auto& c : children_) {
        if (c) c->for_each(fn);
    }
}

// ---- Succession ----
Succession::Succession(std::vector<std::shared_ptr<Animation>> children, double duration)
    : Composite(std::move(children)) {
    double acc = 0.0;
    starts_.reserve(children_.size());
    for (const auto& c : children_) {
        starts_.push_back(acc);
        if (c) acc += std::max(0.0, c->duration());
    }
    total_ = acc;
    duration_ = (duration >= 0.0) ? duration : total_;
}

std::shared_ptr<Animation> Succession::clone() const {
    auto c = std::make_shared<Succession>(clone_children(), duration_);
    return c;
}

void Succession::recapture_start() { recapture_children(true); }

void Succession::interpolate(double alpha) {
    const double t = std::clamp(alpha, 0.0, 1.0) * total_;
    for (std::size_t i = 0; i < children_.size(); ++i) {
        const auto& c = children_[i];
        if (!c) continue;
        const double d = c->duration();
        const double local = (d > 1e-9) ? (t - starts_[i]) / d : (t >= starts_[i] ? 1.0 : 0.0);
        drive_child(c, local);
    }
}

// ---- AnimationGroup ----
AnimationGroup::AnimationGroup(std::vector<std::shared_ptr<Animation>> children, double duration)
    : Composite(std::move(children)) {
    double longest = 0.0;
    for (const auto& c : children_) {
        if (c) longest = std::max(longest, c->duration());
    }
    total_ = (duration >= 0.0) ? duration : longest;
    duration_ = total_;
}

std::shared_ptr<Animation> AnimationGroup::clone() const {
    return std::make_shared<AnimationGroup>(clone_children(), duration_);
}

void AnimationGroup::interpolate(double alpha) {
    const double t = std::clamp(alpha, 0.0, 1.0) * total_;
    for (const auto& c : children_) {
        if (!c) continue;
        const double d = c->duration();
        drive_child(c, (d > 1e-9) ? t / d : (alpha >= 1.0 ? 1.0 : 0.0));
    }
}

// ---- LaggedStart ----
LaggedStart::LaggedStart(std::vector<std::shared_ptr<Animation>> children, double lag_ratio)
    : Composite(std::move(children)), lag_ratio_(lag_ratio) {
    const double first_dur =
        (!children_.empty() && children_[0]) ? children_[0]->duration() : 0.0;
    const double lag = lag_ratio_ * first_dur;
    starts_.reserve(children_.size());
    double total = 0.0;
    for (std::size_t i = 0; i < children_.size(); ++i) {
        const double start = static_cast<double>(i) * lag;
        starts_.push_back(start);
        if (children_[i]) total = std::max(total, start + children_[i]->duration());
    }
    total_ = total;
    duration_ = total_;
}

std::shared_ptr<Animation> LaggedStart::clone() const {
    return std::make_shared<LaggedStart>(clone_children(), lag_ratio_);
}

void LaggedStart::recapture_start() { recapture_children(true); }

void LaggedStart::interpolate(double alpha) {
    const double t = std::clamp(alpha, 0.0, 1.0) * total_;
    for (std::size_t i = 0; i < children_.size(); ++i) {
        const auto& c = children_[i];
        if (!c) continue;
        const double d = c->duration();
        const double local = (d > 1e-9) ? (t - starts_[i]) / d : (t >= starts_[i] ? 1.0 : 0.0);
        drive_child(c, local);
    }
}

// ---- SpeedModifier / ThereAndBack ----
SpeedModifier::SpeedModifier(std::shared_ptr<Animation> anim, float speed_factor)
    : Composite({std::move(anim)}), speed_factor_(speed_factor) {
    if (speed_factor_ < 1e-3f) speed_factor_ = 1e-3f;
    duration_ = children_.empty() || !children_[0] ? 0.0 : children_[0]->duration() / speed_factor_;
}

std::shared_ptr<Animation> SpeedModifier::clone() const {
    auto child = (!children_.empty() && children_[0]) ? children_[0]->clone() : nullptr;
    return std::make_shared<SpeedModifier>(child, speed_factor_);
}

void SpeedModifier::interpolate(double alpha) {
    if (children_.empty() || !children_[0]) return;
    drive_child(children_[0], alpha);
}

ThereAndBack::ThereAndBack(std::shared_ptr<Animation> anim) : Composite({std::move(anim)}) {
    duration_ = children_.empty() || !children_[0] ? 0.0 : 2.0 * children_[0]->duration();
}

std::shared_ptr<Animation> ThereAndBack::clone() const {
    auto child = (!children_.empty() && children_[0]) ? children_[0]->clone() : nullptr;
    return std::make_shared<ThereAndBack>(child);
}

void ThereAndBack::interpolate(double alpha) {
    if (children_.empty() || !children_[0]) return;
    const double a = std::clamp(alpha, 0.0, 1.0);
    const double forward = (a <= 0.5) ? a * 2.0 : (1.0 - a) * 2.0;
    // 回程会回到 0：这里必须显式写回子动画的起点状态，不能按"未开始"跳过
    children_[0]->interpolate(children_[0]->eased(std::clamp(forward, 0.0, 1.0)));
}

// ---------------------------------------------------------------------------
// Uncreate / ShowIncreasingSubsets / ApplyFunction / ApplyMethod / Flash / CircleIndicate
// ---------------------------------------------------------------------------
Uncreate::Uncreate(MobjectPtr target, double duration) : Animation(target, duration) {
    if (!targets_.empty()) base_opacity_ = targets_[0]->opacity();
}

std::shared_ptr<Animation> Uncreate::clone() const { return std::make_shared<Uncreate>(*this); }

void Uncreate::interpolate(double alpha) {
    if (targets_.empty()) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->set_draw_progress(1.0f - a);
    targets_[0]->set_opacity(base_opacity_ * (1.0f - a));
}

ShowIncreasingSubsets::ShowIncreasingSubsets(MobjectPtr group, double duration)
    : Animation(std::move(group), duration) {
    capture();
}

void ShowIncreasingSubsets::capture() {
    base_opacities_.clear();
    has_base_ = !targets_.empty() && targets_[0] != nullptr;
    if (!has_base_) return;
    for (const auto& child : targets_[0]->children()) {
        base_opacities_.push_back(child ? child->opacity() : 0.0f);
    }
    if (base_opacities_.empty()) has_base_ = false;
}

void ShowIncreasingSubsets::recapture_start() { capture(); }

std::shared_ptr<Animation> ShowIncreasingSubsets::clone() const {
    return std::make_shared<ShowIncreasingSubsets>(*this);
}

void ShowIncreasingSubsets::interpolate(double alpha) {
    if (!has_base_ || targets_.empty() || !targets_[0]) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    const std::size_t n = base_opacities_.size();
    // 与 Manim 一致：alpha ∈ (0, 1] 时显示前 ceil(alpha * n) 个子对象
    const std::size_t visible =
        (a <= 0.0f) ? 0
                    : std::min(n, static_cast<std::size_t>(std::ceil(static_cast<float>(n) * a)));
    const auto& kids = targets_[0]->children();
    for (std::size_t i = 0; i < kids.size() && i < n; ++i) {
        if (kids[i]) kids[i]->set_opacity(i < visible ? base_opacities_[i] : 0.0f);
    }
}

ApplyFunction::ApplyFunction(MobjectPtr target, std::function<Vec2(const Vec2&)> fn,
                             double duration)
    : Animation(std::move(target), duration), fn_(std::move(fn)) {
    recapture_start();
}

std::shared_ptr<Animation> ApplyFunction::clone() const {
    return std::make_shared<ApplyFunction>(*this);
}

void ApplyFunction::recapture_start() {
    pointwise_ = false;
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    end_snapshot_ = targets_[0]->clone();
    if (fn_) end_snapshot_->map_points(fn_);
    // PathMobject 且点数一致时逐点插值：避免等弧长重采样把非均匀拉伸的
    // 多边形（比如横向拉宽的矩形）顶点磨圆
    if (auto* p = dynamic_cast<PathMobject*>(targets_[0].get())) {
        if (fn_ && p->extra_paths().empty()) {
            from_pts_ = p->points();
            to_pts_ = from_pts_;
            for (Vec2& pt : to_pts_) pt = fn_(pt);
            pointwise_ = from_pts_.size() == to_pts_.size();
        }
    }
}

void ApplyFunction::interpolate(double alpha) {
    if (targets_.empty() || !start_snapshot_ || !end_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    if (pointwise_) {
        if (auto* p = dynamic_cast<PathMobject*>(targets_[0].get())) {
            std::vector<Vec2> pts(from_pts_.size());
            for (std::size_t i = 0; i < pts.size(); ++i) pts[i] = lerp(from_pts_[i], to_pts_[i], a);
            p->set_points(std::move(pts));
            return;
        }
    }
    targets_[0]->blend(*start_snapshot_, *end_snapshot_, a);
}

ApplyMethod::ApplyMethod(MobjectPtr target, std::function<void(Mobject&)> method, double duration)
    : Animation(std::move(target), duration), method_(std::move(method)) {
    recapture_start();
}

std::shared_ptr<Animation> ApplyMethod::clone() const {
    return std::make_shared<ApplyMethod>(*this);
}

void ApplyMethod::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    start_snapshot_ = targets_[0]->clone();
    end_snapshot_ = targets_[0]->clone();
    if (method_) method_(*end_snapshot_);
}

void ApplyMethod::interpolate(double alpha) {
    if (targets_.empty() || !start_snapshot_ || !end_snapshot_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    targets_[0]->blend(*start_snapshot_, *end_snapshot_, a);
}

// ---- Flash / CircleIndicate ----
Flash::Flash(MobjectPtr target, const Color& color, float radius, double duration)
    : Animation(nullptr, duration), radius_(radius) {
    ring_ = std::make_shared<Circle>(1.0f);
    ring_->set_fill(false);
    ring_->set_stroke(color, 0.06f);
    ring_->set_opacity(0.0f);
    if (target) targets_.push_back(target);
    targets_.push_back(ring_);
}

std::shared_ptr<Animation> Flash::clone() const { return std::make_shared<Flash>(*this); }

void Flash::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    Vec2 lo{}, hi{};
    if (targets_[0]->world_bounds(lo, hi)) {
        center_ = (lo + hi) * 0.5f;
    } else {
        center_ = targets_[0]->position();
    }
}

void Flash::interpolate(double alpha) {
    if (targets_.size() < 2 || !ring_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    ring_->move_to(center_);
    ring_->scale_to(radius_ * (0.25f + 0.95f * a));
    ring_->set_opacity((a <= 0.0f || a >= 1.0f) ? 0.0f : (1.0f - a));
}

CircleIndicate::CircleIndicate(MobjectPtr target, const Color& color, double duration, float grow)
    : Animation(nullptr, duration), grow_(grow) {
    ring_ = std::make_shared<Circle>(1.0f);
    ring_->set_fill(false);
    ring_->set_stroke(color, 0.05f);
    ring_->set_opacity(0.0f);
    if (target) targets_.push_back(target);
    targets_.push_back(ring_);
}

std::shared_ptr<Animation> CircleIndicate::clone() const {
    return std::make_shared<CircleIndicate>(*this);
}

void CircleIndicate::recapture_start() {
    if (targets_.empty() || !targets_[0]) return;
    Vec2 lo{}, hi{};
    if (targets_[0]->world_bounds(lo, hi)) {
        center_ = (lo + hi) * 0.5f;
        base_radius_ = std::max(hi.x - lo.x, hi.y - lo.y) * 0.5f + 0.15f;
    } else {
        center_ = targets_[0]->position();
        base_radius_ = 1.0f;
    }
    if (base_radius_ < 0.1f) base_radius_ = 0.1f;
}

void CircleIndicate::interpolate(double alpha) {
    if (targets_.size() < 2 || !ring_) return;
    const float a = static_cast<float>(std::clamp(alpha, 0.0, 1.0));
    ring_->move_to(center_);
    ring_->scale_to(base_radius_ * (1.0f + grow_ * a));
    ring_->set_opacity((a <= 0.0f || a >= 1.0f) ? 0.0f : (1.0f - a));
}

}  // namespace mathanim
