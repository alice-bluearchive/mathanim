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
#include "mathanim/space3d.hpp"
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
    /// 一次加入多个对象：scene.add(a, b, c)
    template <typename... Rest>
    Scene& add(MobjectPtr first, Rest&&... rest) {
        add(std::move(first));
        (add(std::forward<Rest>(rest)), ...);
        return *this;
    }
    Scene& remove(MobjectPtr m);
    Scene& clear_scene();
    const std::vector<MobjectPtr>& objects() const { return objects_; }

    /// 画布背景色（默认黑；配合 Theme::background 可切换浅色 / 蓝图等显示方式）
    Scene& set_background(const Color& c) {
        background_ = c;
        renderer_.set_background(c);
        return *this;
    }
    const Color& background() const { return background_; }

    // ---- 2D 相机 ----
    /// 场景相机（默认中心 (0,0)、可视宽 14）。
    /// 用已有动画驱动它：`Shift(camera, delta)` 平移，`ScaleTo(camera, factor)` 缩放（factor>1 拉近）。
    const std::shared_ptr<Camera>& camera() const { return camera_; }
    /// 设置初始镜头（同时刷新相机快照；之后的镜头运动请用动画）
    Scene& set_camera(const Vec2& center, float world_width);

    // ---- 3D 相机（场景级；场景内所有 Object3D 共享同一视角）----
    /// 设置 3D 相机朝向（yaw 方位角 / pitch 仰角，单位度）。立即作用于场景内所有 3D 对象，
    /// 之后新加入的 3D 对象（Surface3D / Polyhedron3D / SpaceCurve / Label3D …）自动采用。
    /// 与 Manim 球坐标的换算：yaw = theta，pitch = 90° - phi。
    Scene& set_camera_orientation(float yaw_deg, float pitch_deg);
    /// 设置完整 3D 视角（target / distance / fov / viewport 一并指定）
    Scene& set_camera_orientation(const View3D& view);
    /// 场景级 3D 视角（共享状态；Orbit 动画会同步写回这里）
    const std::shared_ptr<View3D>& view3d() const { return view3d_; }

    // ---- 3D 深度雾化 ----
    /// depth ≤ near 不受影响，depth ≥ far 按 strength 衰减：颜色向背景插值、
    /// 不透明度乘 1 - strength·t、描边线宽乘 lerp(1, 0.45, t)（t 为归一化深度）
    Scene& set_fog(float near_depth, float far_depth, float strength = 1.0f);
    Scene& clear_fog();

    // ---- 顺序播放（链式调用）----
    /// 顺序播放一个动画
    template <typename A, typename = std::enable_if_t<
                              std::is_base_of_v<Animation, std::decay_t<A>>>>
    Scene& play(A&& anim) {
        auto ptr = anim.clone();
        bind_animation_view(ptr);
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
        bind_animation_view(ptr);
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
        for (auto& p : ptrs) bind_animation_view(p);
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
        for (auto& p : ptrs) bind_animation_view(p);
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
    /// 每帧在时间轴推进之后调用所有对象的 updater（含子对象）
    void apply_updaters(double t);

    /// 场景级 3D 相机：把对象绑定到场景视角（首个 3D 对象的视角会被采纳为场景视角）
    void bind_view3d(MobjectPtr m);
    /// 把动画里的 Orbit 绑定到场景视角（在 recapture_start 之前调用）
    void bind_animation_view(const std::shared_ptr<Animation>& ptr);
    /// 把场景视角同步到场景内所有 3D 对象（每帧时间轴推进之后调用）
    void sync_view3d();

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
    std::shared_ptr<View3D> view3d_;             ///< 场景级 3D 视角（所有 Object3D 共享）
    std::shared_ptr<View3D> view3d_snapshot_;    ///< 3D 视角初始快照（确定性渲染）
    bool view3d_explicit_{false};  ///< 用户显式调用过 set_camera_orientation
    bool view3d_bound_{false};     ///< 已采纳过 3D 对象或显式设置的场景视角
};

// ---------------------------------------------------------------------------
// ThreeDScene：带场景级 3D 相机的场景（Manim ThreeDScene 的对应物）
//
//   ThreeDScene scene(1280, 720, 60);
//   scene.set_camera_orientation(75.0f, -45.0f);   // yaw, pitch（度）
//   auto cube = make_cube({0,0,0}, 2.0f, *scene.view3d());
//   cube->move_to({0, -0.2f});
//   scene.add(cube);
//   scene.move_camera(120.0f, 20.0f, 2.0);         // 场景内所有 3D 对象一起转
// ---------------------------------------------------------------------------
class MATHANIM_API ThreeDScene : public Scene {
public:
    explicit ThreeDScene(int width = 1280, int height = 720, int fps = 60);

    ThreeDScene& set_camera_orientation(float yaw_deg, float pitch_deg);
    ThreeDScene& set_camera_orientation(const View3D& view);
    /// 动画：把场景 3D 视角从当前角度转到 (yaw_deg, pitch_deg)
    ThreeDScene& move_camera(float yaw_deg, float pitch_deg, double duration = 1.0);
};

}  // namespace mathanim
