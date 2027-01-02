#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "mathanim/mobject.hpp"
#include "mathanim/shapes.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 坐标系与函数图像（阶段 4）
// ---------------------------------------------------------------------------

/// 坐标系：把数学坐标 (x, y) 映射到屏幕坐标
class MATHANIM_API Axes : public Mobject {
public:
    Axes(float x_min = -3.0f, float x_max = 3.0f, float y_min = -2.0f, float y_max = 2.0f,
         float width = 10.0f, float height = 6.0f);

    /// 数学坐标 → 屏幕坐标（Axes 自身坐标系内）
    Vec2 to_screen(double x, double y) const;
    /// 屏幕坐标 → 数学坐标
    Vec2 to_world(const Vec2& screen) const;

    /// 加坐标轴（x 轴 / y 轴）
    Axes& add_axes_lines(const Color& color = WHITE, float width = 0.02f);
    /// 加刻度
    Axes& add_ticks(double step = 1.0, const Color& color = GREY, float size = 0.06f);
    /// 加网格
    Axes& add_grid(double step = 1.0, const Color& color = DARK_GREY, float width = 0.01f);

    /// 数学坐标 → 世界坐标（已叠加对象当前位置；不处理对象自身的旋转 / 缩放）
    Vec2 point(double x, double y) const { return to_screen(x, y) + position_; }

    float x_min() const { return x_min_; }
    float x_max() const { return x_max_; }
    float y_min() const { return y_min_; }
    float y_max() const { return y_max_; }

    /// 1 个数学单位对应的世界长度（x / y 方向可能不同）
    float unit_x() const {
        return (x_max_ - x_min_) > 1e-9f ? width_ / (x_max_ - x_min_) : 1.0f;
    }
    float unit_y() const {
        return (y_max_ - y_min_) > 1e-9f ? height_ / (y_max_ - y_min_) : 1.0f;
    }

    // ---- 坐标系上的作图辅助（参数全是数学坐标；返回的对象已按 axes 当前位置定位）----
    /// 返回的对象与 axes 相互独立：移动 axes 不会带着已画出的图形走。

    /// 点：(x, y) 处的圆点（Dot）
    MobjectHandle plot_point(double x, double y, const Color& color = WHITE,
                             float radius = 0.075f) const;
    /// 一组点：Group，子对象依次为 Dot
    MobjectHandle plot_points(const std::vector<Vec2>& points, const Color& color = WHITE,
                              float radius = 0.075f) const;
    /// 线段：(x1, y1) → (x2, y2)
    MobjectHandle plot_segment(double x1, double y1, double x2, double y2,
                               const Color& color = WHITE, float width = 0.04f) const;
    /// 过两点的直线：自动裁剪到坐标系矩形范围（两点重合或在范围外返回空句柄）
    MobjectHandle plot_line(double x1, double y1, double x2, double y2,
                            const Color& color = WHITE, float width = 0.04f) const;
    /// 箭头：(x1, y1) → (x2, y2)
    MobjectHandle plot_arrow(double x1, double y1, double x2, double y2,
                             const Color& color = YELLOW, float width = 0.046f) const;
    /// 向量：从原点 (0, 0) 指向 (x, y) 的箭头
    MobjectHandle plot_vector(double x, double y, const Color& color = YELLOW,
                              float width = 0.046f) const {
        return plot_arrow(0.0, 0.0, x, y, color, width);
    }
    /// 圆：圆心 (cx, cy)、半径 r（数学单位；按 x / y 各自的单位换算，非等比例轴也正确）
    MobjectHandle plot_circle(double cx, double cy, double r, const Color& color = BLUE,
                              float width = 0.04f, bool filled = false,
                              int samples = 96) const;
    /// 多边形：顶点为数学坐标（自动闭合）
    MobjectHandle plot_polygon(const std::vector<Vec2>& vertices, const Color& color = BLUE,
                               float width = 0.04f, bool filled = false) const;
    /// 矩形区域：(x0, y0)-(x1, y1)，默认半透明填充
    MobjectHandle plot_rectangle(double x0, double y0, double x1, double y1,
                                 const Color& color = BLUE, float width = 0.03f,
                                 bool filled = true, float fill_opacity = 0.25f) const;
    /// 函数图像 y = f(x)，只画 x ∈ [x0, x1] 且在坐标系范围内的部分（出界/跳跃自动断开）
    MobjectHandle plot_function(std::function<double(double)> f, double x0, double x1,
                                const Color& color = BLUE, float width = 0.04f,
                                int samples = 256) const;
    /// 参数曲线 (x(t), y(t))，t ∈ [t0, t1]（落在坐标系范围外的部分裁剪）
    MobjectHandle plot_parametric(std::function<Vec2(double)> f, double t0, double t1,
                                  const Color& color = BLUE, float width = 0.04f,
                                  int samples = 256) const;
    /// 隐函数 / 方程 f(x, y) = level 的曲线（在整个坐标系范围内提取等值线）
    MobjectHandle plot_implicit(std::function<double(double, double)> f,
                                const Color& color = BLUE, float width = 0.04f,
                                int samples = 96, double level = 0.0) const;
    /// 文字标签：放在数学坐标 (x, y)（基线锚点，水平居中）
    MobjectHandle plot_label(const std::string& text, double x, double y,
                             float font_size = 0.35f, const Color& color = WHITE) const;

    std::unique_ptr<Mobject> clone() const override;

private:
    float x_min_, x_max_, y_min_, y_max_;
    float width_, height_;
    Vec2 offset_{0.0f, 0.0f};  ///< 坐标原点相对画面中心的偏移
};

/// 数字平面：坐标系 + 网格
class MATHANIM_API NumberPlane : public Axes {
public:
    NumberPlane(float x_min = -3.0f, float x_max = 3.0f, float y_min = -2.0f,
                float y_max = 2.0f, float width = 10.0f, float height = 6.0f);
};

/// 数轴：水平轴 + 刻度 + 数字标签 + 可选右端箭头（阶段 4 数学对象）
///
/// 局部坐标：原点在轴的中点、x 向右、y 向上，和其它 Mobject 一致。
/// 刻度 / 标签 / 箭头都是子对象，渲染时父对象的不透明度会乘给子对象：
/// 所以 `Create(number_line)` / `FadeIn(number_line)` 会把整条数轴一起带出来，
/// 想单独动某个刻度或标签时用 `tick_at(i)` / `label_at(i)`。
///
///   auto nl = std::make_shared<NumberLine>(-3.0f, 3.0f, 10.0f);
///   nl->add_ticks(1.0f).add_labels(1.0f).add_arrow();
///   nl->move_to(Vec2{0.0f, -1.6f});
///   scene.add(nl);
///   dot.move_to(nl->point(2.0f));     // 数学值 → 世界坐标
class MATHANIM_API NumberLine : public PathMobject {
public:
    NumberLine(float x_min = -3.0f, float x_max = 3.0f, float length = 10.0f);

    float x_min() const { return x_min_; }
    float x_max() const { return x_max_; }
    float length() const { return length_; }
    /// 1 个数学单位对应多少世界单位（未计对象自身缩放）
    float unit_length() const {
        return (x_max_ - x_min_) > 1e-9f ? length_ / (x_max_ - x_min_) : 0.0f;
    }

    /// 数学值 → 世界坐标（对象当前位置 / 旋转 / 缩放都算进去，可直接摆 Dot / Vector）
    Vec2 point(double value) const;

    /// 刻度：从轴向下伸出的短线
    NumberLine& add_ticks(double step = 1.0, float height = 0.14f,
                          const Color& color = WHITE, float width = 0.03f);
    /// 数字标签（负数用 U+2212 作负号）；tick_height < 0 时沿用上一次 add_ticks 的高度
    NumberLine& add_labels(double step = 1.0, float font_size = 0.30f,
                           const Color& color = WHITE, float tick_height = -1.0f);
    /// 右端（+∞ 方向）箭头
    NumberLine& add_arrow(float head_length = 0.26f, float head_width = 0.18f,
                          const Color& color = WHITE, float width = 0.03f);

    std::size_t tick_count() const { return tick_slots_.size(); }
    /// 第 i 个刻度对象（Line，可用于单独 FadeIn 等）
    MobjectPtr tick_at(std::size_t i) const;
    std::size_t label_count() const { return label_slots_.size(); }
    /// 第 i 个数字标签对象（Text）
    MobjectPtr label_at(std::size_t i) const;

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 local_point(double value) const;

    float x_min_;
    float x_max_;
    float length_;
    float last_tick_height_{0.14f};
    std::vector<std::size_t> tick_slots_;   ///< 刻度在 children_ 里的下标
    std::vector<std::size_t> label_slots_;  ///< 标签在 children_ 里的下标
};

/// 函数图像：把 f(x) 采样成折线
class MATHANIM_API Graph : public PathMobject {
public:
    static Graph from_function(const Axes& axes, std::function<double(double)> f,
                               int samples = 256, const Color& color = BLUE,
                               float width = 0.03f);
    /// 参数曲线：t ∈ [t0, t1]，f(t) 给出数学坐标 (x, y)
    static Graph from_parametric(const Axes& axes, std::function<Vec2(double)> f, double t0,
                                 double t1, int samples = 256, const Color& color = BLUE,
                                 float width = 0.03f);

    std::unique_ptr<Mobject> clone() const override;
};

/// 隐函数曲线：f(x, y) = level 的等值线（Marching Squares 网格提取）
///
/// 等值线可能是多段 / 多个分支，所以每段都存进 extra_paths_ 逐段描边，
/// 而不是一条连续折线；Create / FadeIn 让它整体淡入（没有"沿路径长出"）。
class MATHANIM_API ImplicitCurve : public PathMobject {
public:
    static ImplicitCurve from_function(const Axes& axes, std::function<double(double, double)> f,
                                       int samples_x = 96, int samples_y = 96,
                                       const Color& color = BLUE, float width = 0.03f,
                                       double level = 0.0);

    std::unique_ptr<Mobject> clone() const override;
};

// ---------------------------------------------------------------------------
// 向量场 / 极坐标网格 / 复平面 / 柱状图（Manim: VectorField, PolarPlane,
// ComplexPlane, BarChart）
// ---------------------------------------------------------------------------

/// 向量场：在坐标网格上为每个采样点画一根箭头。
/// field(x, y) 返回数学坐标系下的向量；箭头终点 = (x + fx*scale, y + fy*scale) 映射到屏幕。
class MATHANIM_API VectorField : public Mobject {
public:
    VectorField(const Axes& axes, std::function<Vec2(double, double)> field,
                double x_step = 0.6, double y_step = 0.6, double scale = 0.5,
                const Color& color = BLUE, float width = 0.03f, float head_length = 0.16f);

    std::size_t arrow_count() const { return children_.size(); }
    std::unique_ptr<Mobject> clone() const override;

private:
    void regenerate();

    Axes axes_;
    std::function<Vec2(double, double)> field_;
    double x_step_{0.6};
    double y_step_{0.6};
    double scale_{0.5};
    Color color_{BLUE};
    float width_{0.03f};
    float head_length_{0.16f};
};

/// 极坐标网格：同心圆 + 从原点发散的射线（children 依次为圆环、射线）
class MATHANIM_API PolarPlane : public Mobject {
public:
    explicit PolarPlane(float radius = 3.0f, int rings = 3, int spokes = 12,
                        const Color& color = BLUE, float width = 0.025f);

    int ring_count() const { return rings_; }
    int spoke_count() const { return spokes_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    float radius_;
    int rings_;
    int spokes_;
    Color color_;
    float width_;
};

/// 复平面：实轴 + 虚轴 + 原点与 ±1、±i（范围够大时还有 ±2、±2i）刻度标签
class MATHANIM_API ComplexPlane : public Axes {
public:
    explicit ComplexPlane(float real_range = 3.0f, float imag_range = 2.0f, float width = 10.0f,
                          float height = 6.0f, const Color& real_color = WHITE,
                          const Color& imag_color = BLUE, float font_size = 0.3f);

    float real_range() const { return real_range_; }
    float imag_range() const { return imag_range_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    float real_range_{3.0f};
    float imag_range_{2.0f};
    float width_{10.0f};
    float height_{6.0f};
    Color real_color_{WHITE};
    Color imag_color_{BLUE};
    float font_size_{0.3f};
};

/// 柱状图：一组竖直矩形并排，底边在 y = -max_height/2，整体水平居中
class MATHANIM_API BarChart : public Mobject {
public:
    explicit BarChart(std::vector<float> values, float bar_width = 0.7f, float gap = 0.2f,
                      const Color& color = BLUE, float max_height = 4.0f);

    std::size_t bar_count() const { return children_.size(); }
    /// 第 i 根柱子（Rectangle 子对象）
    MobjectHandle bar_at(std::size_t i) const;
    /// 第 i 根柱子的高度（世界单位；负值按 0 处理）
    float bar_height(std::size_t i) const;
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    std::vector<float> values_;
    float bar_width_{0.7f};
    float gap_{0.2f};
    float max_height_{4.0f};
    Color color_{BLUE};
};

// ---------------------------------------------------------------------------
// StreamLines：沿向量场积分出的流线（Manim StreamLines）
// 从规则种子点出发，用 RK4 双向积分并把速度归一化，按弧长重采样后逐条存为
// PathMobject 子对象；color_by_magnitude 时按平均场强在 color / color_high 间插值。
// ---------------------------------------------------------------------------
class MATHANIM_API StreamLines : public Mobject {
public:
    StreamLines(const Axes& axes, std::function<Vec2(double, double)> field,
                int x_seeds = 10, int y_seeds = 7, double max_steps = 120,
                double step_size = 0.045, const Color& color = CYAN, float width = 0.025f,
                bool color_by_magnitude = false, const Color& color_high = YELLOW);

    std::size_t line_count() const { return children_.size(); }
    MobjectHandle line_at(std::size_t i) const;
    std::size_t point_count() const;
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    Axes axes_;
    std::function<Vec2(double, double)> field_;
    int x_seeds_{10};
    int y_seeds_{7};
    double max_steps_{120};
    double step_size_{0.045};
    Color color_{CYAN};
    float width_{0.025f};
    bool color_by_magnitude_{false};
    Color color_high_{YELLOW};
};

MATHANIM_API MobjectHandle make_vector_field(const Axes& axes,
                                              std::function<Vec2(double, double)> field,
                                              double x_step = 0.6, double y_step = 0.6,
                                              double scale = 0.5, const Color& color = BLUE,
                                              float width = 0.03f);
MATHANIM_API MobjectHandle make_polar_plane(float radius = 3.0f, int rings = 3, int spokes = 12,
                                            const Color& color = BLUE, float width = 0.025f);
MATHANIM_API MobjectHandle make_complex_plane(float real_range = 3.0f, float imag_range = 2.0f,
                                              float width = 10.0f, float height = 6.0f);
MATHANIM_API MobjectHandle make_bar_chart(std::vector<float> values, float bar_width = 0.7f,
                                          float gap = 0.2f, const Color& color = BLUE,
                                          float max_height = 4.0f);
MATHANIM_API MobjectHandle make_stream_lines(const Axes& axes,
                                             std::function<Vec2(double, double)> field,
                                             int x_seeds = 10, int y_seeds = 7,
                                             double max_steps = 120, double step_size = 0.045,
                                             const Color& color = CYAN, float width = 0.025f,
                                             bool color_by_magnitude = false,
                                             const Color& color_high = YELLOW);

}  // namespace mathanim
