#pragma once

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "mathanim/animation.hpp"
#include "mathanim/camera.hpp"
#include "mathanim/canvas.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/png.hpp"
#include "mathanim/renderer.hpp"
#include "mathanim/timeline.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 场景：用户直接操作的对象（方案 §1.3 的 API）
//
//   Scene scene;
//   scene.play(Create(circle))
//        .play(Transform(circle, square), 1.5)
//        .wait(0.5)
//        .play(FadeOut(circle));
//   scene.render("output.mp4");
//
// 渲染是确定性的：每次渲染前都会把场景恢复到初始快照，再按时间推进，
// 保证"同一个 alpha 一定渲染出同样的画面"（方案 §5.7）。
// ---------------------------------------------------------------------------
class MATHANIM_API Scene {
public:
    explicit Scene(int width = 1280, int height = 720, int fps = 60);

    // ---- 场景内容 ----
    Scene& add(MobjectPtr m);
    Scene& remove(MobjectPtr m);
    Scene& clear_scene();
    const std::vector<MobjectPtr>& objects() const { return objects_; }

    /// 画布背景色（默认黑；配合 Theme::background 可切换浅色 / 蓝图等显示方式）
    Scene& set_background(const Color& c) {
        background_ = c;
        return *this;
    }
    const Color& background() const { return background_; }

    // ---- 2D 相机 ----
    /// 场景相机（默认中心 (0,0)、可视宽 14）。
    /// 用已有动画驱动它：`Shift(camera, delta)` 平移，`ScaleTo(camera, factor)` 缩放（factor>1 拉近）。
    const std::shared_ptr<Camera>& camera() const { return camera_; }
    /// 设置初始镜头（同时刷新相机快照；之后的镜头运动请用动画）
    Scene& set_camera(const Vec2& center, float world_width);

    // ---- 顺序播放（链式调用）----
    /// 顺序播放一个动画
    template <typename A, typename = std::enable_if_t<
                              std::is_base_of_v<Animation, std::decay_t<A>>>>
    Scene& play(A&& anim) {
        auto ptr = anim.clone();
        settle();
        ptr->recapture_start();
        register_animation(ptr);
        timeline_.add(std::move(ptr));
        return *this;
    }

    /// 顺序播放一个动画，并指定时长
    template <typename A, typename = std::enable_if_t<
                              std::is_base_of_v<Animation, std::decay_t<A>>>>
    Scene& play(A&& anim, double duration) {
        auto ptr = anim.clone();
        ptr->set_duration(duration);
        settle();
        ptr->recapture_start();
        register_animation(ptr);
        timeline_.add(std::move(ptr));
        return *this;
    }

    /// Manim 写法：`scene.play(Create(a), FadeIn(b), ...)` —— 多个动画同时开始。
    /// 等价于 play_parallel；每个动画的时长用构造参数（如 Create(a, 0.6)）指定。
    template <typename A, typename B, typename... Rest,
              typename = std::enable_if_t<
                  std::is_base_of_v<Animation, std::decay_t<A>> &&
                  std::is_base_of_v<Animation, std::decay_t<B>> &&
                  (std::is_base_of_v<Animation, std::decay_t<Rest>> && ...)>>
    Scene& play(A&& first, B&& second, Rest&&... rest) {
        return play_parallel(std::forward<A>(first), std::forward<B>(second),
                             std::forward<Rest>(rest)...);
    }

    /// 并行播放（同一时刻开始）
    template <typename... Args>
    Scene& play_parallel(Args&&... anims) {
        std::vector<std::shared_ptr<Animation>> ptrs;
        (ptrs.push_back(anims.clone()), ...);
        settle();
        for (auto& p : ptrs) p->recapture_start();
        for (auto& p : ptrs) register_animation(p);
        timeline_.add_parallel(std::move(ptrs));
        return *this;
    }

    /// 错开启动：相邻动画相差 lag 秒
    template <typename... Args>
    Scene& play_lagged(double lag, Args&&... anims) {
        std::vector<std::shared_ptr<Animation>> ptrs;
        (ptrs.push_back(anims.clone()), ...);
        settle();
        for (auto& p : ptrs) p->recapture_start();
        for (auto& p : ptrs) register_animation(p);
        timeline_.add_lagged(std::move(ptrs), lag);
        return *this;
    }

    /// 停顿
    Scene& wait(double seconds) {
        timeline_.wait(seconds);
        return *this;
    }

    double duration() const { return timeline_.duration(); }
    int fps() const { return fps_; }
    Timeline& timeline() { return timeline_; }
    const Timeline& timeline() const { return timeline_; }

    // ---- 输出 ----
    /// 渲染整段动画：.mp4 走 ffmpeg，.apng 由库直接生成，.png 输出最后一帧
    bool render(const std::string& path);
    /// 渲染单帧 PNG（time < 0 表示最后一帧）
    bool render_frame(const std::string& path, double time = -1.0);
    /// 渲染 PNG 序列到目录
    bool render_frames(const std::string& dir);

    Canvas& canvas() { return canvas_; }
    const Renderer& renderer() const { return renderer_; }

private:
    void restore() const;
    void ensure_in_scene(MobjectPtr m);
    void register_animation(const std::shared_ptr<Animation>& ptr);
    /// 把相机状态应用到画布视口（每帧渲染前调用）
    void apply_camera();
    /// 把场景推进到"当前时刻"：已加入时间轴的动画全部算作播完。
    ///
    /// 场景是声明式的 —— play() 只是把动画排进时间轴，真正的推进发生在
    /// 渲染时。为了让下一个动画的起点快照抓对（尤其是同一条链上连续
    /// Transform 的场景），加入新动画前先结算一次。
    void settle();

    int fps_{60};
    Color background_{BLACK};
    Canvas canvas_;
    Renderer renderer_;
    Timeline timeline_;
    std::vector<MobjectPtr> objects_;
    std::vector<std::unique_ptr<Mobject>> snapshots_;  ///< 入场时的状态快照
    std::size_t settled_count_{0};  ///< 已结算过的动画条数（settle 增量推进用）
    std::shared_ptr<Camera> camera_;
    std::shared_ptr<Mobject> camera_snapshot_;  ///< 相机初始快照（保证逐帧渲染确定性）
};

}  // namespace mathanim
