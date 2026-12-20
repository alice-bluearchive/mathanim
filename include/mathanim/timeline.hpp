#pragma once

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "mathanim/animation.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 时间轴（阶段 2-3）：把动画排成一条时间线，负责"时间 → 进度"的换算。
//
//   start_time_ = 动画在时间线上的起点
//   duration_   = 动画自身长度
//   局部进度 = (t - start_time) / duration
//
// 动画以 shared_ptr 存放，保证动态类型不被切片。
// ---------------------------------------------------------------------------
class MATHANIM_API Timeline {
public:
    using AnimationPtr = std::shared_ptr<Animation>;

    /// 追加动画；start_time < 0 表示接在当前游标后面
    Timeline& add(AnimationPtr anim, double start_time = -1.0);

    /// 追加动画（自动克隆，保留动态类型）
    template <typename A, typename = std::enable_if_t<
                              std::is_base_of_v<Animation, std::decay_t<A>>>>
    Timeline& add(A&& anim, double start_time = -1.0) {
        return add(anim.clone(), start_time);
    }

    /// 并行：所有动画同一时刻开始
    Timeline& add_parallel(std::vector<AnimationPtr> anims);
    template <typename... Args>
    Timeline& add_parallel(Args&&... anims) {
        std::vector<AnimationPtr> ptrs;
        (ptrs.push_back(anims.clone()), ...);
        return add_parallel(std::move(ptrs));
    }

    /// 错开启动：第 i 个动画在 start + i*lag 开始
    Timeline& add_lagged(std::vector<AnimationPtr> anims, double lag);
    template <typename... Args>
    Timeline& add_lagged(double lag, Args&&... anims) {
        std::vector<AnimationPtr> ptrs;
        (ptrs.push_back(anims.clone()), ...);
        return add_lagged(std::move(ptrs), lag);
    }

    /// 空出一段时间
    Timeline& wait(double seconds);

    /// 总时长（含末尾的等待）
    double duration() const;

    /// 把整条时间线推进到时刻 t（幂等：同一 t 反复调用结果一致）
    void apply(double t);

    const std::vector<AnimationPtr>& animations() const { return animations_; }
    double cursor() const { return cursor_; }

private:
    std::vector<AnimationPtr> animations_;
    double cursor_{0.0};
};

}  // namespace mathanim
