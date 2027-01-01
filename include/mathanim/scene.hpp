#pragma once

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "mathanim/animation.hpp"
#include "mathanim/audio.hpp"
#include "mathanim/camera.hpp"
#include "mathanim/canvas.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/png.hpp"
#include "mathanim/renderer.hpp"
#include "mathanim/space3d.hpp"
#include "mathanim/timeline.hpp"

namespace mathanim {

/// 分屏视口：在画布像素矩形 (x,y,width,height) 内用独立相机重绘一组对象
struct MATHANIM_API Viewport {
    int x{0};
    int y{0};
    int width{0};
    int height{0};
    Color background{BLACK};
    Color border{WHITE};
    float border_width{0.0f};
    std::shared_ptr<Camera> camera;
    std::shared_ptr<Mobject> camera_snapshot;
    std::vector<MobjectPtr> objects;
    std::vector<std::unique_ptr<Mobject>> snapshots;
};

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
    /// 镜头聚焦到目标包围盒 + buff（FocusOn 的便捷调用；aspect 取画布宽高比）
    Scene& focus_on(MobjectPtr target, float buff = 0.5f, double duration = 1.0);

    // ---- 分屏 / 多相机视口 ----
    /// 添加一个分屏视口：独立相机 + 独立对象列表 + 背景；可设边框
    Scene& add_viewport(int x, int y, int width, int height, std::shared_ptr<Camera> camera,
                        std::vector<MobjectPtr> objects, const Color& background = BLACK,
                        const Color& border = WHITE, float border_width = 0.0f);
    Scene& clear_viewports();
    std::size_t viewport_count() const { return viewports_.size(); }
    Viewport* viewport_at(std::size_t i) {
        return i < viewports_.size() ? &viewports_[i] : nullptr;
    }

    // ---- 音频（配音 / 声效）----
    /// 加入 WAV 音频片段（start_time 秒处开始，volume 为线性增益）
    Scene& add_sound(const std::string& path, double start_time = 0.0, double volume = 1.0);
    /// 合成正弦 / 方波 / 三角波（waveform: 0 正弦 1 方波 2 三角）
    Scene& add_sine_wave(double freq, double start_time, double duration, double volume = 0.5,
                         int waveform = 0);
    Scene& clear_audio();
    bool has_audio() const { return !audio_.empty(); }
    double audio_duration() const;
    /// 把所有音频混成 WAV 写文件（MP4/WebM 导出时内部也调用它）
    bool render_audio(const std::string& path) const;

    // ---- 实时预览（需 MATHANIM_ENABLE_SDL2=ON；否则 render_preview 返回 false 并提示）----
    static bool preview_available();
    /// 打开窗口播放当前场景：空格暂停/继续、左右键逐帧、Esc 退出
    bool render_preview();
    using KeyCallback = std::function<void(const std::string& key, bool down)>;
    using MouseCallback = std::function<void(float x, float y, int button, bool down)>;
    Scene& set_key_callback(KeyCallback cb);
    Scene& set_mouse_callback(MouseCallback cb);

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

    // ---- 3D 逐像素深度缓冲 ----
    /// 开启后 3D 填充图元走逐像素 z-test：透明面 / 相交几何的遮挡关系逐像素精确，
    /// 不再依赖画家算法的面级排序。半透明面只测试不写深度（面间叠加顺序不变）。
    Scene& set_depth_buffer(bool on);
    bool depth_buffer() const { return renderer_.depth_buffer(); }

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
    /// 渲染 PNG 序列到目录；resume=true 时跳过已存在且非空的帧（断点续渲）
    bool render_frames(const std::string& dir, bool resume = false);
    /// render() 导出 MP4/WebM 时是否对帧序列启用断点续渲（默认 false）
    Scene& set_resume_frames(bool resume) {
        resume_frames_ = resume;
        return *this;
    }
    bool resume_frames() const { return resume_frames_; }

    Canvas& canvas() { return canvas_; }
    const Renderer& renderer() const { return renderer_; }

private:
    void restore();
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
    bool in_viewport(const Mobject* m) const;
    void draw_viewports();

protected:
    /// 每帧公共流程：恢复快照 → 推进时间轴 → 同步视角 → updater → 相机 → 清屏 → 绘制 → 叠加层
    void render_current_frame(double t);
    /// 主画面画完后的叠加层钩子（ZoomedScene 用它画放大取景框；默认空）
    virtual void draw_overlays() {}
    /// restore() 末尾回调：派生场景可在这里还原额外相机状态（ZoomedScene 的取景相机）
    virtual void restore_extra() {}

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
    std::vector<Viewport> viewports_;  ///< 分屏视口（每帧主画面后依次绘制）
    std::vector<AudioClip> audio_;     ///< 音轨片段
    KeyCallback key_callback_;
    MouseCallback mouse_callback_;
    bool resume_frames_{false};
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

// ---------------------------------------------------------------------------
// MovingCameraScene：可移动 2D 相机场景（Manim MovingCameraScene）
//
// 相机本来就能用 Shift / ScaleTo / CameraTo 驱动；这里提供 Manim 风格的入口：
//   auto cam = scene.get_moving_camera();
//   scene.move_camera({1.5f, 0.5f}, 7.0f, 1.2);   // CameraTo 同时平移 + 缩放
//   scene.focus_on(formula, 0.6f, 1.2);            // 聚焦到目标包围盒
// ---------------------------------------------------------------------------
class MATHANIM_API MovingCameraScene : public Scene {
public:
    explicit MovingCameraScene(int width = 1280, int height = 720, int fps = 60);

    /// 可移动相机（与 Scene::camera() 是同一个对象）
    std::shared_ptr<Camera> get_moving_camera() const { return camera(); }
    /// 镜头平移 + 缩放动画（等价于 CameraTo(get_moving_camera(), ...)）
    MovingCameraScene& move_camera(const Vec2& center, float world_width, double duration = 1.0);
    /// 镜头对准目标包围盒 + buff（等价于 FocusOn）
    MovingCameraScene& focus_on(MobjectPtr target, float buff = 0.5f, double duration = 1.0);
    /// 回到默认镜头（中心原点、可视宽 14）
    MovingCameraScene& reset_camera();
};

// ---------------------------------------------------------------------------
// ZoomedScene：局部放大取景框（Manim ZoomedScene）
//
// 主画面每帧画完后，在角落叠加一个放大取景框：用 zoomed_camera 重新投影场景对象，
// 渲染到独立小画布（自动裁剪在框内，不会溢出屏幕），再 blit 回主画布并描边。
//
//   ZoomedScene scene(1280, 720, 60);
//   scene.add(circle, formula);
//   scene.activate_zooming();                       // 默认放大 2.5 倍，右上角取景
//   scene.move_zoomed_camera({1.0f, 0.5f}, 4.2f, 1.5);  // 取景框在场景里移动
// ---------------------------------------------------------------------------
class MATHANIM_API ZoomedScene : public Scene {
public:
    explicit ZoomedScene(int width = 1280, int height = 720, int fps = 60);

    std::shared_ptr<Camera> get_zoomed_camera() const { return zoomed_camera_; }
    float zoom_factor() const { return zoom_factor_; }
    /// 放大倍率（放大框内像素/单位 ÷ 主画面像素/单位；默认 2.5 倍）
    ZoomedScene& set_zoom_factor(float factor);
    /// 自定义放大窗口（像素坐标：x,y 为左上角，w,h 为宽高；越界自动裁剪到画布内）
    ZoomedScene& set_zoom_window(int x, int y, int w, int h);
    /// 取景框边框（width_px <= 0 不画边框）
    ZoomedScene& set_zoom_border(const Color& color, float width_px = 3.0f);
    /// 开启 / 关闭放大取景框（开启时把取景相机同步到主相机中心，并按窗口与倍率算可视宽度）
    ZoomedScene& activate_zooming(bool activate = true);
    ZoomedScene& deactivate_zooming() { return activate_zooming(false); }
    bool zooming_active() const { return zooming_active_; }
    /// 直接设置取景相机位置与可视宽度（world_width <= 0 保持当前宽度）；作为初始取景位置
    ZoomedScene& set_zoomed_camera(const Vec2& center, float world_width = 0.0f);
    /// 动画驱动放大取景相机（未激活时会先激活）
    ZoomedScene& move_zoomed_camera(const Vec2& center, float world_width,
                                   double duration = 1.0);

protected:
    void draw_overlays() override;
    void restore_extra() override;

private:
    /// 计算当前放大窗口（像素坐标，已裁剪到画布内）
    void compute_zoom_window(int& wx, int& wy, int& ww, int& wh) const;
    /// 按主相机当前位置 / 主画面宽度、窗口占比与 zoom_factor_ 重置取景相机
    void sync_zoomed_camera();

    std::shared_ptr<Camera> zoomed_camera_;
    std::shared_ptr<Mobject> zoomed_snapshot_;  ///< 取景相机初始快照（确定性渲染）
    float zoom_factor_{2.5f};
    bool zooming_active_{false};
    bool window_custom_{false};
    int win_x_{0};
    int win_y_{0};
    int win_w_{0};
    int win_h_{0};
    Color border_color_{WHITE};
    float border_width_{3.0f};
};

// ---------------------------------------------------------------------------
// InteractiveScene：带键盘 / 鼠标回调的预览场景
// ---------------------------------------------------------------------------
class MATHANIM_API InteractiveScene : public Scene {
public:
    explicit InteractiveScene(int width = 1280, int height = 720, int fps = 60);
    InteractiveScene& on_key(KeyCallback cb);
    InteractiveScene& on_mouse(MouseCallback cb);
    /// 打开实时预览窗口（无 SDL2 时返回 false）
    bool run() { return render_preview(); }
};

}  // namespace mathanim
