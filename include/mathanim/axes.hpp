#pragma once

#include <functional>
#include <memory>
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

    float x_min() const { return x_min_; }
    float x_max() const { return x_max_; }
    float y_min() const { return y_min_; }
    float y_max() const { return y_max_; }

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

}  // namespace mathanim
