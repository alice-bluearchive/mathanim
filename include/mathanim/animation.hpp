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

    /// 递归访问自身及其子动画（组合动画覆写；Scene 用它给嵌套的
    /// ReplacementTransform 注册身份替换回调，并统一登记目标对象）
    virtual void for_each(const std::function<void(Animation&)>& fn) {
        if (fn) fn(*this);
    }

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

/// Manim 对照：`ShowCreation`（旧名）
using ShowCreation = Create;

/// 真正的写出（Manim Write）：
///   * Text / MathText：按字形（glyph_slots_ / 轮廓组）逐字显现，不整体淡入；
///   * 普通 PathMobject（圆 / 线 / 多边形…）：退化为 Create —— 沿路径逐渐画出。
/// 两种情况下 t=0 完全不可见、t=1 完整显示。
class MATHANIM_API Write : public Animation {
public:
    explicit Write(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }
    /// 目标是否为文字对象（逐字形显现而不是沿路径画）
    bool per_glyph() const { return per_glyph_; }

private:
    float base_opacity_{1.0f};
    bool per_glyph_{false};
};

/// Manim 对照：`ShowPartial` —— 只显示路径/文字组中弧长区间 [t1, t2] 的一段。
/// 区间内的部分按描边画出（不填充），适合展示"圆的一小段弧 / 公式的后半段"。
class MATHANIM_API ShowPartial : public Animation {
public:
    ShowPartial(MobjectPtr target, float t1, float t2, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

    float from_progress() const { return t1_; }
    float to_progress() const { return t2_; }

private:
    float t1_{0.0f};
    float t2_{1.0f};
    float base_opacity_{1.0f};
};

/// Manim 对照：`ShowPassingFlash` —— 一段窗口 [alpha - time_width, alpha] 沿路径滑过，
/// 头尾淡入淡出（动画结束完全消失）。
class MATHANIM_API ShowPassingFlash : public Animation {
public:
    explicit ShowPassingFlash(MobjectPtr target, float time_width = 0.1f,
                              double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }
    float time_width() const { return time_width_; }

private:
    float time_width_{0.1f};
    float base_opacity_{1.0f};
};

/// Manim 对照：`UpdateFromAlphaFunc` —— 每帧把缓动后的进度 alpha ∈ [0,1] 交给回调，
/// 在回调里原地修改对象（位置 / 颜色 / 参数…）。
/// 声明式时间轴下等价于"每帧重算"，幂等可复现，不需要额外挂 updater。
class MATHANIM_API UpdateFromAlphaFunc : public Animation {
public:
    using UpdateFn = std::function<void(Mobject&, float)>;
    UpdateFromAlphaFunc(MobjectPtr target, UpdateFn fn, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;

private:
    UpdateFn fn_;
};

/// Manim 对照：`always_redraw` 的常驻更新器版本 —— 用场景绝对时间 t 每帧回调，
/// 永不自动移除（需要清除请对目标对象调用 clear_updaters()）。
class MATHANIM_API AlwaysRedraw : public Animation {
public:
    using UpdateFn = std::function<void(Mobject&, double)>;
    explicit AlwaysRedraw(MobjectPtr target, UpdateFn fn, double duration = 0.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    UpdateFn fn_;
    bool installed_{false};
};

/// Manim 对照：`Restore` —— 把对象恢复到构造该动画时的状态。
/// 默认零时长瞬时恢复；构造后对象被其它动画/更新器改动，动画开始后即可还原。
class MATHANIM_API Restore : public Animation {
public:
    explicit Restore(MobjectPtr target, double duration = 0.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    const std::shared_ptr<Mobject>& snapshot() const { return start_snapshot_; }

private:
    std::shared_ptr<Mobject> start_snapshot_;
};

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

// ===========================================================================
// 组合动画（Manim Composition）
//
// 把若干子动画包成单个 Animation：可以再交给 Scene::play（含嵌套），
// 也可以用 scene.play_lagged、Orbit 等与之混排。组合自身默认线性缓动，
// 各子动画仍按自己的缓动（默认 smooth_step）推进，不会双重缓动。
// ===========================================================================
class MATHANIM_API Composite : public Animation {
public:
    explicit Composite(std::vector<std::shared_ptr<Animation>> children = {},
                       double duration = 0.0);
    void recapture_start() override;
    bool defines_prestate() const override;
    void finalize() override;
    void for_each(const std::function<void(Animation&)>& fn) override;
    const std::vector<std::shared_ptr<Animation>>& children() const { return children_; }

protected:
    /// 子动画目标并集写入 targets_（去重、保序）
    void collect_targets();
    /// 重新捕获子动画起点；step_through=true 时逐个推进到结尾（顺序型组合用）
    void recapture_children(bool step_through);
    std::vector<std::shared_ptr<Animation>> clone_children() const;

    std::vector<std::shared_ptr<Animation>> children_;
};

/// 串行组合：依次播完每个子动画，总时长默认等于各子动画时长之和
class MATHANIM_API Succession : public Composite {
public:
    explicit Succession(std::vector<std::shared_ptr<Animation>> children,
                        double duration = -1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::vector<double> starts_;
    double total_{0.0};
};

/// 并行组合：同一时刻开始，总时长默认取最长子动画
class MATHANIM_API AnimationGroup : public Composite {
public:
    explicit AnimationGroup(std::vector<std::shared_ptr<Animation>> children,
                            double duration = -1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;

private:
    double total_{0.0};
};

/// 错开启动：第 i 个子动画在 i × lag_ratio × 首个子动画时长 处开始
class MATHANIM_API LaggedStart : public Composite {
public:
    explicit LaggedStart(std::vector<std::shared_ptr<Animation>> children,
                         double lag_ratio = 0.05);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    double lag_ratio() const { return lag_ratio_; }

private:
    double lag_ratio_{0.05};
    std::vector<double> starts_;
    double total_{0.0};
};

/// 变速包装：speed_factor > 1 更快（总时长 = 子动画时长 / speed_factor）
class MATHANIM_API SpeedModifier : public Composite {
public:
    explicit SpeedModifier(std::shared_ptr<Animation> anim, float speed_factor = 1.0f);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    float speed_factor() const { return speed_factor_; }

private:
    float speed_factor_{1.0f};
};

/// 往返包装：正放一遍再倒放回来（总时长 = 2 × 子动画时长）
class MATHANIM_API ThereAndBack : public Composite {
public:
    explicit ThereAndBack(std::shared_ptr<Animation> anim);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
};

/// 便捷构造：把按值传入的动画克隆成指针列表
template <typename... Args>
std::vector<std::shared_ptr<Animation>> animation_list(Args&&... anims) {
    std::vector<std::shared_ptr<Animation>> v;
    v.reserve(sizeof...(Args));
    (v.push_back(std::forward<Args>(anims).clone()), ...);
    return v;
}

/// Manim 对照：Succession(a, b, c) / AnimationGroup(a, b) / LaggedStart(0.1, a, b)
template <typename... Args>
Succession succession(Args&&... anims) {
    return Succession(animation_list(std::forward<Args>(anims)...));
}
template <typename... Args>
AnimationGroup animation_group(Args&&... anims) {
    return AnimationGroup(animation_list(std::forward<Args>(anims)...));
}
template <typename... Args>
LaggedStart lagged_start(double lag_ratio, Args&&... anims) {
    return LaggedStart(animation_list(std::forward<Args>(anims)...), lag_ratio);
}

/// 按子对象批量错开（Manim LaggedStartMap）：make(item) 必须返回可 clone 的动画
template <typename MakeFn>
LaggedStart lagged_start_map(MakeFn&& make, const std::vector<MobjectPtr>& items,
                             double lag_ratio = 0.1) {
    std::vector<std::shared_ptr<Animation>> anims;
    anims.reserve(items.size());
    for (const MobjectPtr& item : items) {
        if (item) anims.push_back(make(item).clone());
    }
    return LaggedStart(std::move(anims), lag_ratio);
}

/// 反向写出 / 擦除：Create 的逆过程（沿路径缩回并淡出）
class MATHANIM_API Uncreate : public Animation {
public:
    explicit Uncreate(MobjectPtr target, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    float base_opacity_{1.0f};
};

/// Manim 对照：`Unwrite`
using Unwrite = Uncreate;

/// 逐子对象显现：把组合体的子对象按顺序依次显示出来
class MATHANIM_API ShowIncreasingSubsets : public Animation {
public:
    explicit ShowIncreasingSubsets(MobjectPtr group, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

private:
    void capture();
    std::vector<float> base_opacities_;
    bool has_base_{false};
};

/// 把目标几何点按函数逐点变形（Manim ApplyFunction）：起点 → 逐点映射后的终点
class MATHANIM_API ApplyFunction : public Animation {
public:
    ApplyFunction(MobjectPtr target, std::function<Vec2(const Vec2&)> fn, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::function<Vec2(const Vec2&)> fn_;
    std::shared_ptr<Mobject> start_snapshot_;
    std::shared_ptr<Mobject> end_snapshot_;
    std::vector<Vec2> from_pts_;
    std::vector<Vec2> to_pts_;
    bool pointwise_{false};
};

/// Manim 对照：`ApplyComplexFunction`（数学上就是把 f(z) 作用在每个点 (x, y) 上）
using ApplyComplexFunction = ApplyFunction;

/// 把任意"对象 → 原地修改"的方法做成动画（Manim ApplyMethod）
/// 例：ApplyMethod(circle, [](Mobject& m) { m.shift({1, 0}).set_color(RED); }, 1.0)
class MATHANIM_API ApplyMethod : public Animation {
public:
    ApplyMethod(MobjectPtr target, std::function<void(Mobject&)> method, double duration = 1.0);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::function<void(Mobject&)> method_;
    std::shared_ptr<Mobject> start_snapshot_;
    std::shared_ptr<Mobject> end_snapshot_;
};

class Circle;

/// 闪光（Manim Flash）：在目标位置扩散一个圆环并淡出
class MATHANIM_API Flash : public Animation {
public:
    Flash(MobjectPtr target, const Color& color = YELLOW, float radius = 1.0f,
          double duration = 0.8);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::shared_ptr<Circle> ring_;
    Vec2 center_{0.0f, 0.0f};
    float radius_{1.0f};
};

/// 圆圈强调（Manim CircleIndicate）：在目标外围画一圈包围环，扩散并淡出
class MATHANIM_API CircleIndicate : public Animation {
public:
    CircleIndicate(MobjectPtr target, const Color& color = YELLOW, double duration = 1.0,
                   float grow = 0.25f);
    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    std::shared_ptr<Circle> ring_;
    Vec2 center_{0.0f, 0.0f};
    float base_radius_{1.0f};
    float grow_{0.25f};
};

}  // namespace mathanim
