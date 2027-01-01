#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "mathanim/animation.hpp"
#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/text.hpp"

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

/// 3D 渲染图元：交给 Renderer 按深度全局排序后绘制（坐标均为世界坐标）
///
/// 所有 3D 对象（Surface3D / Polyhedron3D / SpaceCurve / Arrow3D / Axes3D / Label3D）
/// 不再各自整块绘制，而是拆成图元放进同一个批次：远的面先画、近的后画，
/// 因此不同对象之间也能正确互相遮挡（例如穿过立方体的空间曲线）。
struct MATHANIM_API Primitive3D {
    float depth{0.0f};          ///< 相机空间深度（越大越远）
    bool fill{false};           ///< 是否填充 contours
    ContourGroup contours;      ///< 填充轮廓组（even-odd）
    Color color{WHITE};         ///< 填充色（已乘对象不透明度）
    std::vector<Vec2> points;   ///< 描边折线（世界坐标）
    float stroke_width{0.0f};   ///< 0 = 不描边
    Color stroke_color{WHITE};  ///< 描边色（已乘对象不透明度）

    /// 逐顶点相机深度（与 contours[0] 的顶点一一对应；越大越远）。
    /// 3D 对象总是填好这份深度，Renderer 开启逐像素深度缓冲时用它做 z-test。
    std::vector<float> vertex_depths;
};

/// 能绑定 3D 视角的对象接口（Axes3D / SpaceCurve / Surface3D / Polyhedron3D / Arrow3D / Label3D）
class MATHANIM_API Object3D {
public:
    virtual ~Object3D() = default;
    virtual void set_view(const View3D& view) = 0;
    virtual const View3D& view() const = 0;
    /// 收集当前帧的 3D 渲染图元（世界坐标 + 深度），供 Renderer 全局深度排序与雾化。
    /// 默认空实现：没有实现的对象退化为不参与 3D 批次。
    virtual void collect_primitives_3d(std::vector<Primitive3D>& out) const { (void)out; }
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
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;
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
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    std::function<Vec3(double)> f_;
    double t0_{0.0};
    double t1_{1.0};
    int samples_{128};
    View3D view_;
    std::vector<float> sample_depths_;  ///< 各采样点的相机深度（图元排序用）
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
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;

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
    std::vector<float> face_depths_;                   ///< 各面相机深度（与 faces_ 同下标）
};

/// 凸多面体（Manim Polyhedron 的通用版）：任意顶点表 + 面表（每面 3~N 个顶点下标）。
///
/// 面顶点顺序只需沿多边形外围排列（顺/逆时针都行）：内部按"法向指向质心外侧"
/// 自动定向，再按画家算法从远到近排序、Lambert 光照与可选描边。
class MATHANIM_API Polyhedron3D : public Mobject, public Object3D {
public:
    Polyhedron3D(std::vector<Vec3> vertices, std::vector<std::vector<int>> faces,
                 const View3D& view, const Color& color = BLUE, float edge_width = 0.012f,
                 const Color& edge_color = Color{1.0f, 1.0f, 1.0f, 0.35f});

    Polyhedron3D& set_shading(bool enabled);
    Polyhedron3D& set_light(const Vec3& toward_light);
    Polyhedron3D& set_ambient(float ambient);
    Polyhedron3D& set_edges(float width, const Color& color);
    /// 法向自动定向开关（默认 true = 面法向翻转朝"质心外侧"，适合凸多面体）。
    /// 任意（非凸）网格建议关掉，让面的朝向完全遵循输入顶点顺序。
    Polyhedron3D& set_auto_orient(bool enabled);
    Mobject& set_color(const Color& c) override;

    std::size_t face_count() const { return faces_.size(); }
    std::size_t visible_face_count() const { return order_.size(); }
    /// 当前绘制顺序：从远到近排列的面编号
    const std::vector<std::size_t>& depth_order() const { return order_; }

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;

    void copy_state_from(const Mobject& other) override;
    std::unique_ptr<Mobject> clone() const override;

private:
    void build_faces();
    void rebuild();

    std::vector<Vec3> verts_;
    std::vector<std::vector<int>> face_ids_;
    View3D view_;
    float edge_width_{0.012f};
    Color edge_color_{1.0f, 1.0f, 1.0f, 0.35f};
    bool shading_{true};
    Vec3 light_{0.35f, -0.55f, 0.75f};
    float ambient_{0.32f};

    std::vector<std::shared_ptr<PathMobject>> faces_;
    std::vector<std::size_t> order_;
    std::vector<float> face_depths_;  ///< 各面相机深度（与 faces_ 同下标）
    bool auto_orient_{true};
};

/// 空间箭头：start → end 的 3D 直线 + 四翼箭头头部（投影成 2D 描边）
class MATHANIM_API Arrow3D : public PathMobject, public Object3D {
public:
    Arrow3D(const Vec3& start, const Vec3& end, const View3D& view, const Color& color = YELLOW,
            float width = 0.04f, float head_length = 0.4f, float head_width = 0.22f);

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    Vec3 start_{0.0f, 0.0f, 0.0f};
    Vec3 end_{0.0f, 0.0f, 1.0f};
    View3D view_;
    float head_length_{0.4f};
    float head_width_{0.22f};
    std::vector<float> line_depths_;                   ///< points_ 各端点深度
    std::vector<std::vector<float>> extra_depths_;     ///< extra_paths_ 各点深度
};

/// 3D 文字标签：把 2D Text 贴在 3D 锚点的投影位置，随视角变化自动重投影。
///
/// 绑定到场景级 3D 相机后（add 进 Scene，随后 set_camera_orientation / Orbit 都生效），
/// 标签会自动跟随锚点的投影位置；`set_offset` 可在屏幕平面上微调偏移。
class MATHANIM_API Label3D : public Text, public Object3D {
public:
    Label3D(const std::string& text, const Vec3& anchor, const View3D& view,
            const Color& color = WHITE, float font_size = 0.4f);

    /// 更换 3D 锚点（3D 世界坐标）
    Label3D& set_anchor(const Vec3& anchor);
    /// 屏幕偏移（世界单位，相对锚点投影位置）
    Label3D& set_offset(const Vec2& offset);
    const Vec3& anchor() const { return anchor_; }
    const Vec2& offset() const { return offset_; }

    void set_view(const View3D& view) override;
    const View3D& view() const override { return view_; }
    void collect_primitives_3d(std::vector<Primitive3D>& out) const override;

    std::unique_ptr<Mobject> clone() const override;
    void copy_state_from(const Mobject& other) override;

private:
    void reposition();

    Vec3 anchor_{0.0f, 0.0f, 0.0f};
    Vec2 offset_{0.0f, 0.0f};
    View3D view_;
};

// ---- 3D 常用对象工厂 ----

/// 球面：参数化经纬网格 + 背面剔除 + Lambert 光照（radius 为球半径）
MATHANIM_API std::shared_ptr<Surface3D> make_sphere(
    const Vec3& center, float radius, const View3D& view, const Color& color = BLUE,
    int nu = 28, int nv = 18, float edge_width = 0.0f);

/// 立方体：size 为棱长，以 center 为中心（6 个四边形面，自动定向 / 剔除背面）
MATHANIM_API std::shared_ptr<Polyhedron3D> make_cube(const Vec3& center, float size,
                                                     const View3D& view,
                                                     const Color& color = BLUE,
                                                     float edge_width = 0.012f);

/// 正四面体 / 正八面体 / 正二十面体 / 正十二面体（radius 为外接球半径）
MATHANIM_API std::shared_ptr<Polyhedron3D> make_tetrahedron(const Vec3& center, float radius,
                                                            const View3D& view,
                                                            const Color& color = YELLOW,
                                                            float edge_width = 0.012f);
MATHANIM_API std::shared_ptr<Polyhedron3D> make_octahedron(const Vec3& center, float radius,
                                                           const View3D& view,
                                                           const Color& color = RED,
                                                           float edge_width = 0.012f);
MATHANIM_API std::shared_ptr<Polyhedron3D> make_icosahedron(const Vec3& center, float radius,
                                                            const View3D& view,
                                                            const Color& color = CYAN,
                                                            float edge_width = 0.012f);
MATHANIM_API std::shared_ptr<Polyhedron3D> make_dodecahedron(const Vec3& center, float radius,
                                                             const View3D& view,
                                                             const Color& color = GREEN,
                                                             float edge_width = 0.012f);

/// 3D 箭头（返回可继续 set_stroke 的 PathMobject 派生态）
MATHANIM_API std::shared_ptr<Arrow3D> make_arrow3d(const Vec3& start, const Vec3& end,
                                                   const View3D& view,
                                                   const Color& color = YELLOW,
                                                   float width = 0.04f);

/// 3D 文字标签：把 2D Text 摆到 pos 投影后的屏幕位置，返回 Label3D：
/// 绑定场景级 3D 相机后，Orbit / set_camera_orientation 期间标签会自动跟随锚点重投影。
MATHANIM_API std::shared_ptr<Label3D> make_label3d(const std::string& text, const Vec3& pos,
                                                   const View3D& view,
                                                   const Color& color = WHITE,
                                                   float font_size = 0.4f);

/// 环绕视角动画：把一组 3D 对象一起从当前 (yaw, pitch) 转到 (to_yaw, to_pitch)。
/// 距离 / target / 视场 / 投影框沿用开始时的 View3D；角度按当前缓动插值。
///
///   scene.play(Orbit({axes, helix}, -55.0f, 30.0f), 4.0);
///
/// 绑定场景级 3D 相机后（Scene::play 自动调用 bind_scene_view），旋转结果会同步写回
/// 场景视角并传播到场景里所有 Object3D（含未列进 targets 的 Label3D）。
/// 注意：Orbit 会把传入的对象都作为 targets，别再同时对同一对象并行别的驱动动画。
class MATHANIM_API Orbit : public Animation {
public:
    Orbit(const std::vector<MobjectPtr>& objects, float to_yaw_deg, float to_pitch_deg,
          double duration = 1.0);

    /// 绑定场景级 3D 视角（Scene::play 自动调用）
    void bind_scene_view(const std::shared_ptr<View3D>& view) { scene_view_ = view; }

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
    std::weak_ptr<View3D> scene_view_;  ///< 场景视角（绑定后旋转结果写回这里）
};

}  // namespace mathanim
