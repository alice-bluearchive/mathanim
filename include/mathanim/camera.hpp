#pragma once

#include <memory>

#include "mathanim/animation.hpp"
#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 2D 相机
//
// 复用 Mobject 的位置 / 缩放两个属性：
//   position = 画面中心的世界坐标   → 已有的 Shift(camera, delta) 就是平移镜头
//   scale    = 放大倍率（>1 拉近）   → 已有的 ScaleTo(camera, factor) 就是缩放镜头
// 世界宽度 = base_width / scale，Scene 每帧按它调用 Canvas::set_viewport。
//
// Scene 自带一个默认相机（中心 (0,0)、宽 14，和以前的可视范围相同）。
// 想改初始镜头用 scene.set_camera(center, world_width)；之后用动画移动它：
//
//   scene.play(Shift(scene.camera(), Vec2{1.5f, 0.8f}), 1.2);   // 平移到 (1.5, 0.8)
//   scene.play(ScaleTo(scene.camera(), 2.0f), 1.2);             // 拉近 2 倍
// ---------------------------------------------------------------------------
class MATHANIM_API Camera : public Mobject {
public:
    explicit Camera(float base_width = 14.0f);

    float base_width() const { return base_width_; }
    /// 当前画面宽度（世界单位）：像素/世界单位 = 分辨率宽 / 这个值
    float world_width() const { return base_width_ / (scale_ > 1e-6f ? scale_ : 1.0f); }
    /// 当前画面中心（世界坐标）
    Vec2 center() const { return position_; }

    /// 直接设缩放倍率（>1 拉近）；用动画缩放请用 ScaleTo(camera, factor)
    Camera& set_zoom(float zoom);
    /// 直接设画面宽度（世界单位）
    Camera& set_world_width(float world_width);
    /// 回到默认：中心原点、倍率 1
    Camera& reset();

    void copy_state_from(const Mobject& other) override;
    std::unique_ptr<Mobject> clone() const override;

private:
    float base_width_{14.0f};
};

/// 相机运动：一个动画里同时把画面中心移到 center、画面宽度变到 world_width。
///
/// 为什么不直接 parallel(Shift(camera), ScaleTo(camera))：引擎里同一个对象同一时刻
/// 只由"最后一个开始的动画"驱动，两个动画会互相覆盖（平移会丢）。本类一次写全两个量。
/// 画面宽度按等比插值（视觉上缩放速度均匀）；world_width <= 0 表示保持当前宽度只平移。
///
///   scene.play(CameraTo(scene.camera(), Vec2{1.2f, 0.9f}, 6.0f), 1.8);  // 推近
///   scene.play(CameraTo(scene.camera(), Vec2{0.0f, 0.0f}, 14.0f), 1.6); // 拉回
class MATHANIM_API CameraTo : public Animation {
public:
    CameraTo(MobjectPtr camera, const Vec2& center, float world_width, double duration = 1.0);

    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    void recapture_start() override;

private:
    Vec2 center_;
    float world_width_{0.0f};
    std::shared_ptr<Mobject> start_snapshot_;
};

/// 镜头聚焦（Manim FocusOn）：把相机中心移到目标包围盒中心、画面宽度缩到恰好装下
/// 目标包围盒 + 两侧 buff（按视口宽高比 aspect = width/height 同时容纳高度）。
/// 画面宽度按等比插值，和 CameraTo 一致。
///
///   scene.play(FocusOn(scene.camera(), formula, 0.6f, 1.2));  // 或 scene.focus_on(formula)
///
/// 作为 Animation 子类，可以直接塞进 Succession / AnimationGroup。
class MATHANIM_API FocusOn : public Animation {
public:
    FocusOn(MobjectPtr camera, MobjectPtr target, float buff = 0.5f, double duration = 1.0,
            float aspect = 16.0f / 9.0f);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

    Vec2 focus_center() const { return target_center_; }
    float focus_world_width() const { return target_width_; }

private:
    MobjectPtr focus_target_;
    float buff_{0.5f};
    float aspect_{16.0f / 9.0f};
    std::shared_ptr<Mobject> start_snapshot_;
    Vec2 start_center_{0.0f, 0.0f};
    float start_width_{14.0f};
    Vec2 target_center_{0.0f, 0.0f};
    float target_width_{14.0f};
    bool has_target_{false};
};

}  // namespace mathanim
