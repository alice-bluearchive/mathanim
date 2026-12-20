#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "mathanim/animation.hpp"
#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 3D 基础（阶段 4 之后的扩展：准备阶段）
//
// 复用 2D 渲染栈：3D 点先经 View3D 投影成 2D 本地坐标，再交给现有的
// PathMobject / Mobject 子对象——描边、填充、Create、FadeIn 全都不用改。
// 3D 对象不存"投影后的点"为真值，而是保存 3D 源 + 当前 View3D：
//   set_view(v)  → 重新投影（rebuild）
// Orbit 动画只改视角，一次驱动所有绑定同一视角的对象。
// ---------------------------------------------------------------------------

/// 3D 相机视角 + 透视投影（数学坐标系：z 向上）
///
/// 相机绕 target 的球坐标：distance 距离、yaw 方位角、pitch 仰角。
/// project() 的输出是以原点为中心、尺寸 viewport 的 2D 本地坐标（y 向上），
/// 可以直接 set_points 给 PathMobject；调用方把 3D 对象 move_to 到想要的画面位置。
struct MATHANIM_API View3D {
    Vec3 target{0.0f, 0.0f, 0.0f};
    float yaw_deg{35.0f};        ///< 方位角：相机在 target 的 (cos yaw, sin yaw) 方向
    float pitch_deg{22.0f};      ///< 仰角（>0 俯视，限制在 ±85°）
    float distance{9.0f};        ///< 相机到 target 的距离
    float fov_deg{38.0f};        ///< 垂直视场角
    Vec2 viewport{10.0f, 6.0f};  ///< 2D 投影框（±viewport/2，世界单位）

    /// 相机世界位置
    Vec3 eye() const;
    /// 相机空间深度（沿视线向前，越大越远）
    float depth(const Vec3& p) const;
    /// 3D 点 → 2D 本地坐标（在相机背后的点按最小深度夹住，不会翻到画面外）
    Vec2 project(const Vec3& p) const;

    /// 复制一份（Orbit 用）
    static View3D with_angles(const View3D& base, float yaw_deg, float pitch_deg);
};

/// 能绑定 3D 视角的对象接口（Axes3D / SpaceCurve / 以后的 Surface3D …）
class MATHANIM_API Object3D {
public:
    virtual ~Object3D() = default;
    virtual void set_view(const View3D& view) = 0;
    virtual const View3D& view() const = 0;
};

/// 3D 坐标系：x（红）/ y（绿）/ z（蓝）三根轴 + 可选 xy 平面网格
///
/// 三根轴与网格线都是 2D 子对象（PathMobject）：
///   - `Create(axes)` / `FadeIn(axes)` 会把整组带出来（子对象继承父透明度）；
///   - `axis_x()` / `axis_y()` / `axis_z()` 拿到句柄可单独 `Create` 逐轴画出。
class MATHANIM_API Axes3D : public Mobject, public Object3D {
public:
    Axes3D(const View3D& view, float length = 2.4f, int grid_n = 0, float grid_step = 0.5f,
           const Color& grid_color = DARK_GREY);

    Axes3D& set_axis_colors(const Color& x, const Color& y, const Color& z);
    Axes3D& set_width(float width);

    MobjectHandle axis_x() const;
    MobjectHandle axis_y() const;
    MobjectHandle axis_z() const;

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    View3D view_;
    float length_{2.4f};
    int grid_n_{0};
    float grid_step_{0.5f};
    Color grid_color_{DARK_GREY};
    std::vector<Vec3> grid_a_;  ///< 网格线起点（3D 世界坐标）
    std::vector<Vec3> grid_b_;  ///< 网格线终点
};

/// 3D 参数曲线：f(t) → Vec3，投影成 2D 折线（仍是 PathMobject，可 Create 生长）
class MATHANIM_API SpaceCurve : public PathMobject, public Object3D {
public:
    SpaceCurve(std::function<Vec3(double)> f, double t0, double t1, int samples,
               const View3D& view, const Color& color = YELLOW, float width = 0.04f);

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    std::function<Vec3(double)> f_;
    double t0_{0.0};
    double t1_{1.0};
    int samples_{128};
    View3D view_;
};

/// Surface3D 的填充方式（用户可选的"填充方式"）
enum class SurfaceFillMode {
    Solid,          ///< 实体面填充（默认；是否光照由 set_shading 决定）
    Translucent,    ///< 半透明面填充（画家算法从远到近混合，透明度见 set_fill_alpha）
    Wireframe,      ///< 只画网格线、不填充（线色默认取面的明暗色，X 光透视）
    SolidWireframe, ///< 实体填充 + 网格线（没设网格线时自动加 0.010 细线）
};

/// 3D 参数曲面：f(u, v) → Vec3 采样成 nu × nv 个四边形面。
///
/// 每个面是一个 2D 填充子对象（PathMobject：4 个投影点 + 自己的明暗色），
/// `children_` 按相机深度**从远到近**排列（画家算法）：后画的近面盖住先画的远面。
/// 所以不需要深度缓冲，复用现有光栅化就能得到正确的遮挡关系。
///
/// 面的"正面"按参数化方向定义：法向 ∝ ∂u × ∂v（四边形对角线叉积）。
///   * `set_cull_backface(true)`：只画面向相机的面（闭合曲面如球 / 环面用，
///     参数顺序要让 ∂u × ∂v 朝外）；`visible_face_count()` 给出当前实际绘制数；
///   * 默认双面都画：背面法向翻转后照样受光。
/// 光照：`color` 为基色，Lambert 漫反射
///   factor = ambient + (1 − ambient) · max(0, n·L)（`light` 指向光源，世界坐标）；
///   `set_shading(false)` 时所有面都是基色。
///
/// 坐标与 Axes3D 一致：所有面在本地投影坐标里（原点居中，范围 ≈ view.viewport），
/// 用 move_to / scale_by / rotate 摆放；`set_view(v)`（或 Orbit）会重新投影并重排深度。
class MATHANIM_API Surface3D : public Mobject, public Object3D {
public:
    Surface3D(std::function<Vec3(double, double)> f,
              double u0, double u1, int nu,
              double v0, double v1, int nv,
              const View3D& view,
              const Color& color = BLUE,
              float edge_width = 0.0f,
              const Color& edge_color = Color{1.0f, 1.0f, 1.0f, 0.35f},
              SurfaceFillMode fill_mode = SurfaceFillMode::Solid);

    Surface3D& set_shading(bool enabled);
    Surface3D& set_light(const Vec3& toward_light);
    Surface3D& set_ambient(float ambient);
    Surface3D& set_cull_backface(bool cull);
    Surface3D& set_edges(float width, const Color& color);
    /// 填充方式：实体 / 半透明 / 线框 / 实体+网格线
    Surface3D& set_fill_mode(SurfaceFillMode mode);
    SurfaceFillMode fill_mode() const { return fill_mode_; }
    /// 半透明填充的不透明度（默认 0.5；只在 Translucent 模式下生效，乘在基色 alpha 上）
    Surface3D& set_fill_alpha(float alpha);
    float fill_alpha() const { return fill_alpha_; }

    /// 面的总数（nu × nv，与是否剔除无关）
    std::size_t face_count() const { return faces_.size(); }
    /// 当前视角下实际绘制的面数（开了背面剔除时会少）
    std::size_t visible_face_count() const { return order_.size(); }
    /// 当前绘制顺序：从远到近排列的面编号（0 .. face_count()-1，面编号 = j*nu + i）
    const std::vector<std::size_t>& depth_order() const { return order_; }

    /// 改基色并保留明暗（重算各面颜色）
    Mobject& set_color(const Color& c) override;

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }

    void copy_state_from(const Mobject& other) override;
    std::unique_ptr<Mobject> clone() const override;

private:
    void build_geometry();
    void rebuild();

    std::function<Vec3(double, double)> f_;
    double u0_{0.0}, u1_{1.0}, v0_{0.0}, v1_{1.0};
    int nu_{1}, nv_{1};
    View3D view_;

    bool shading_{true};
    Vec3 light_{0.35f, -0.55f, 0.75f};  ///< 指向光源的方向（世界坐标，z 向上）
    float ambient_{0.32f};
    bool cull_backface_{false};
    float edge_width_{0.0f};
    Color edge_color_{1.0f, 1.0f, 1.0f, 0.35f};
    SurfaceFillMode fill_mode_{SurfaceFillMode::Solid};
    float fill_alpha_{0.5f};

    std::vector<Vec3> verts_;                          ///< (nu+1) × (nv+1)，行优先 v
    std::vector<std::shared_ptr<PathMobject>> faces_;  ///< 按面编号 0 .. nu*nv-1 固定
    std::vector<std::size_t> order_;                   ///< 当前可见面的绘制顺序（远 → 近）
};

/// 环绕视角动画：把一组 3D 对象一起从当前 (yaw, pitch) 转到 (to_yaw, to_pitch)。
/// 距离 / target / 视场 / 投影框沿用开始时的 View3D；角度按当前缓动插值。
///
///   scene.play(Orbit({axes, helix}, -55.0f, 30.0f), 4.0);
///
/// 注意：Orbit 会把传入的对象都作为 targets，别再同时对同一对象并行别的驱动动画。
class MATHANIM_API Orbit : public Animation {
public:
    Orbit(const std::vector<MobjectPtr>& objects, float to_yaw_deg, float to_pitch_deg,
          double duration = 1.0);

    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

private:
    float to_yaw_{0.0f};
    float to_pitch_{0.0f};
    float from_yaw_{0.0f};
    float from_pitch_{0.0f};
    View3D base_view_{};
    bool has_view_{false};
};

}  // namespace mathanim
