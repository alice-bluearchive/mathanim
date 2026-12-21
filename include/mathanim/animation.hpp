#pragma once

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "mathanim/easing.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 动画抽象（阶段 2）
//
//   interpolate(alpha)：alpha ∈ [0,1]，由 Timeline 按时间推进后传入。
//   必须是"幂等"的：同一 alpha 重复调用结果一致，这样任意时刻都能复现画面。
//
//   注意（重要的 C++ 细节）：动画对象以 shared_ptr 存放，靠 clone() 保留动态类型。
//   如果直接按值存放基类，ReplacementTransform 之类会被"对象切片"，
//   派生类的行为将丢失。
// ---------------------------------------------------------------------------
class MATHANIM_API Animation {
public:
    using EasingFn = easing::Function;

    Animation() = default;
    explicit Animation(MobjectPtr target, double duration = 1.0);

    virtual ~Animation() = default;

    /// 复制并保留动态类型（避免对象切片）
    virtual std::shared_ptr<Animation> clone() const = 0;

    /// 把动画推进到 alpha（0~1）。基类默认空实现，具体动画覆写。
    virtual void interpolate(double alpha) { (void)alpha; }

    /// 动画播放完毕后的收尾（ReplacementTransform 用它做"换人"）
    virtual void finalize() {}

    double duration() const { return duration_; }
    void set_duration(double d) { duration_ = d; }

    double start_time() const { return start_time_; }
    void set_start_time(double t) { start_time_ = t; }

    const std::vector<MobjectPtr>& targets() const { return targets_; }

    void set_easing(EasingFn fn) { easing_ = std::move(fn); }
    /// 缓动后的进度
    double eased(double raw_alpha) const { return easing::apply(easing_, raw_alpha); }

    /// 结束回调（由 Scene 注册，例如 ReplacementTransform 换掉场景里的对象）
    void set_on_finish(std::function<void()> fn) { on_finish_ = std::move(fn); }
    void run_on_finish() {
        if (on_finish_) {
            auto fn = on_finish_;
            on_finish_ = nullptr;  // 只触发一次，保证幂等
            fn();
        }
    }

    /// 重新捕获起点状态
    ///
    /// 场景在把动画加入时间轴之前，会先把对象推进到"当前时刻"（也就是
    /// 前面所有动画播完后的状态），然后调用本函数重新抓一次起点快照。
    /// 没有这一步的话，同一条链上连续 Transform 时，第二个 Transform 的
    /// 起点还是最初的样子，形变就会从错误的状态开始。
    virtual void recapture_start() {}

    /// 动画开始之前是否需要预设起始状态
    ///
    /// Create / FadeIn / FadeOut 需要（否则对象会在动画开始前就出现在
    /// 画面上）；形变类动画不需要（它们的起点就是上一个动画的终点）。
    virtual bool defines_prestate() const { return false; }

protected:
    std::vector<MobjectPtr> targets_;
    double duration_{1.0};
    double start_time_{0.0};
    /// 默认缓动：smooth_step（缓入缓出，类 Manim 的 smooth）。
    /// 需要匀速请显式 set_easing(easing::linear)
    EasingFn easing_{easing::smooth_step};
    std::function<void()> on_finish_;
};

/// 出现（沿路径逐渐画出 + 淡入）
class MATHANIM_API Create : public Animation {
public:
    explicit Create(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    float base_opacity_{1.0f};
};

/// Manim 对照：`Write`（文字 / 公式写出）、`ShowCreation`（旧名）
using Write = Create;
using ShowCreation = Create;

class MATHANIM_API FadeIn : public Animation {
public:
    explicit FadeIn(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    float base_opacity_{1.0f};
};

class MATHANIM_API FadeOut : public Animation {
public:
    explicit FadeOut(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    float base_opacity_{1.0f};
};

/// 强调（Manim Indicate）：短暂放大并染成高亮色再复原（0→1→0 脉冲，可重复调用）
class MATHANIM_API Indicate : public Animation {
public:
    explicit Indicate(MobjectPtr target, const Color& highlight = YELLOW,
                      float scale_factor = 1.2f, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    void capture();
    Color highlight_{YELLOW};
    float scale_factor_{1.2f};
    float base_scale_{1.0f};
    Color base_color_{WHITE};
    bool has_base_{false};
};

/// 晃动（Manim Wiggle）：绕中心左右摆动（幅度渐衰）+ 轻微放大，结束精确复原
class MATHANIM_API Wiggle : public Animation {
public:
    explicit Wiggle(MobjectPtr target, float scale_value = 1.1f,
                    float rotation_angle = 5.0f * DEGREES, int n_wiggles = 6,
                    double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    void capture();
    float scale_value_{1.1f};
    float rotation_angle_{5.0f * DEGREES};
    int n_wiggles_{6};
    float base_scale_{1.0f};
    float base_angle_{0.0f};
    bool has_base_{false};
};

/// 从中心长出来（Manim GrowFromCenter）：缩放 0→原大小 + 淡入
class MATHANIM_API GrowFromCenter : public Animation {
public:
    explicit GrowFromCenter(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    void capture();
    float base_scale_{1.0f};
    float base_opacity_{1.0f};
    bool has_base_{false};
};

/// 沿折线弧长取点（t ∈ [0,1]）
MATHANIM_API Vec2 sample_polyline(const std::vector<Vec2>& path, float t);

/// 沿路径移动（Manim MoveAlongPath）：target 的中心沿 path 按弧长移动。
/// path 可以是世界坐标折线，也可以是一个路径对象（每次 recapture 取它的 world_points，
/// 例如 Graph / Circle / Line —— 路径被移动或缩放后重新播放也能跟上）。
class MATHANIM_API MoveAlongPath : public Animation {
public:
    MoveAlongPath(MobjectPtr target, std::vector<Vec2> path, double duration = 2.0);
    MoveAlongPath(MobjectPtr target, MobjectPtr path, double duration = 2.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::vector<Vec2> path_;
    MobjectPtr path_obj_;
};

/// 形变：target 逐渐变成 source 的样子（点数会自动重采样对齐，见方案 §5.1）
class MATHANIM_API Transform : public Animation {
public:
    Transform(MobjectPtr target, MobjectPtr source, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    void recapture_start() override;

protected:
    MobjectPtr source_;
    std::shared_ptr<Mobject> start_snapshot_;
};

/// Manim 对照：`TransformMatchingShapes`（本库的 Transform 按尺寸相似度配对，
/// 公式推导更推荐 TransformMatchingTex 按符号键匹配）
using TransformMatchingShapes = Transform;

/// 替换式形变：播放结束后场景里的 target 被 source 取代（身份也换掉）
class MATHANIM_API ReplacementTransform : public Transform {
public:
    ReplacementTransform(MobjectPtr target, MobjectPtr source, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void finalize() override;

    const MobjectPtr& source() const { return source_; }
};

/// 按符号匹配的形变（MathText → MathText）
///
/// 和 Transform 的区别：Transform 按轮廓尺寸相似度把两组字形整排重配对；
/// 本类比较两式的**符号键**（字形码位 + 字体、分数线、定界符、重音…），
/// 键相同的符号只在原地滑动 / 伸缩，只有一边出现的符号收缩消失或从中心长出。
///
/// 例：`x^2 + 2x + 1 = 0` → `x^2 + 2x = -1` 时 `x^2 + 2x` 纹丝不动，
/// 右边的 `1` 滑到等号右侧，`+` 缩掉、`−` 长出来。
/// 任何一边不是 MathText（或不是同类文字）时自动退化成普通 Transform。
class MATHANIM_API TransformMatchingTex : public Transform {
public:
    TransformMatchingTex(MobjectPtr target, MobjectPtr source, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
};

/// 平移
class MATHANIM_API Shift : public Animation {
public:
    Shift(MobjectPtr target, const Vec2& delta, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    void recapture_start() override;

private:
    std::shared_ptr<Mobject> start_snapshot_;
    std::shared_ptr<Mobject> end_snapshot_;
    Vec2 delta_{0.0f, 0.0f};
};

/// 旋转（弧度）
class MATHANIM_API Rotate : public Animation {
public:
    Rotate(MobjectPtr target, float radians, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    void recapture_start() override;

private:
    std::shared_ptr<Mobject> start_snapshot_;
    std::shared_ptr<Mobject> end_snapshot_;
    float radians_{0.0f};
};

/// 缩放到目标倍率
class MATHANIM_API ScaleTo : public Animation {
public:
    ScaleTo(MobjectPtr target, float factor, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    void recapture_start() override;

private:
    std::shared_ptr<Mobject> start_snapshot_;
    std::shared_ptr<Mobject> end_snapshot_;
    float factor_{1.0f};
};

}  // namespace mathanim
