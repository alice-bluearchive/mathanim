#pragma once

#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

#include "mathanim/color.hpp"
#include "mathanim/export.hpp"
#include "mathanim/math/vec.hpp"

namespace mathanim {

class Mobject;

// 场景里共享的对象句柄
using MobjectPtr = std::shared_ptr<Mobject>;

/// 一条闭合轮廓（折线点序列）
using Contour = std::vector<Vec2>;
/// 一组轮廓：内部按 even-odd 规则一起填充（外轮廓 + 孔洞）
using ContourGroup = std::vector<Contour>;

/// 文字的对齐方式（相对 Mobject 的 position_）
enum class TextAlign {
    /// 原点在基线左端（TeX 习惯：文字从原点向右排开）
    Left,
    /// 原点在水平中心、基线上
    Center,
    /// 原点在基线右端
    Right,
};

/// 弧长重采样：把任意折线等距采样成 n 个点（Transform 对齐的关键，见方案 §5.1）
MATHANIM_API std::vector<Vec2> resample_by_arclength(const std::vector<Vec2>& points,
                                                      std::size_t n);

/// 两个折线的形变插值：先各自重采样到相同点数，再线性插值
MATHANIM_API std::vector<Vec2> morph_points(const std::vector<Vec2>& from,
                                             const std::vector<Vec2>& to, float alpha);

// ---------------------------------------------------------------------------
// Mobject：场景里的"演员"基类。
//
// 插值契约（方案 §4.3 的灵魂）：
//   interpolate(other, alpha) —— 把自身变成 other 的样子，alpha=1 时完全等于 other；
//   blend(a, b, alpha)        —— 从状态 a 过渡到状态 b，用于 Transform 这类
//                                需要"起点快照"的动画（必须幂等、可重复调用）。
// ---------------------------------------------------------------------------
class MATHANIM_API Mobject {
public:
    /// 每帧更新器：参数是对象自身与场景绝对时间（秒，从 0 起算）
    using Updater = std::function<void(Mobject&, double)>;

    virtual ~Mobject() = default;

    /// 把自身变成 other 的样子
    virtual void interpolate(const Mobject& other, float alpha);

    /// 从 a 的状态过渡到 b 的状态（可重复调用，结果只取决于 alpha）
    virtual void blend(const Mobject& a, const Mobject& b, float alpha);

    /// 把 other 的状态整体拷贝到自身（不含类型信息）——用于场景快照/还原
    virtual void copy_state_from(const Mobject& other);

    /// 深拷贝
    virtual std::unique_ptr<Mobject> clone() const = 0;

    // ---- 变换属性（builder 风格，返回 *this 便于链式调用）----
    Mobject& shift(const Vec2& delta);
    Mobject& move_to(const Vec2& p);
    /// 只改 x / y 坐标，另一轴保持不动
    Mobject& set_x(float x) {
        position_.x = x;
        return *this;
    }
    Mobject& set_y(float y) {
        position_.y = y;
        return *this;
    }
    Mobject& scale_by(float factor);
    Mobject& scale_to(float factor);
    Mobject& rotate(float radians);
    Mobject& set_rotation(float radians);
    virtual Mobject& set_color(const Color& c);
    Mobject& set_opacity(float a);
    Mobject& set_fill(bool filled);
    Mobject& set_stroke(const Color& c, float width);
    /// 文字对齐方式（对非文字对象是空操作）
    virtual Mobject& set_alignment(TextAlign align);

    // ---- 只读访问 ----
    const Vec2& position() const { return position_; }
    float scale_factor() const { return scale_; }
    float rotation() const { return angle_; }
    const Color& color() const { return color_; }
    float opacity() const { return opacity_; }
    bool filled() const { return filled_; }
    float stroke_width() const { return stroke_width_; }
    const Color& stroke_color() const { return stroke_color_; }
    float draw_progress() const { return draw_progress_; }
    Mobject& set_draw_progress(float p);
    /// 局部绘制区间起点（默认 0）：与 draw_progress() 一起表示 [draw_start, draw_progress]
    float draw_start() const { return draw_start_; }
    /// 设置局部绘制区间 [start, end]（按弧长比例 / 字形比例；用于 ShowPartial / ShowPassingFlash）
    Mobject& set_draw_range(float start, float end);
    /// 是否只画了一部分（起点 > 0 或终点 < 1）
    bool is_partially_drawn() const {
        return draw_start_ > 1e-4f || draw_progress_ < 0.999f;
    }

    /// 本地路径点（未应用位移/缩放/旋转）
    const std::vector<Vec2>& points() const { return points_; }
    /// 附加子路径（如箭头头部）
    const std::vector<std::vector<Vec2>>& extra_paths() const { return extra_paths_; }

    /// 需要一起做 even-odd 填充的轮廓集合（文字字形等：外轮廓 + 孔洞）。
    /// 非空时渲染层优先用它填充，而不是用 points_。
    const ContourGroup& fill_contours() const { return fill_contours_; }
    Mobject& set_fill_contours(ContourGroup contours) {
        fill_contours_ = std::move(contours);
        return *this;
    }

    /// 待填充的轮廓组：每组内部 even-odd 填充，组与组之间互不影响。
    /// 文字的每个字形是一组（字形内部有孔洞），所以一组一个字形。
    virtual std::vector<ContourGroup> fill_groups() const;
    /// 世界坐标下的路径点（已应用位移/缩放/旋转）
    std::vector<Vec2> world_points() const;

    // ---- 查询：关键点 / 路径点 / 尺寸（Manim get_* / point_from_proportion）----
    /// 世界坐标包围盒（同 world_bounds；没有几何点时 lo = hi = position() 并返回 false）
    bool get_bounding_box(Vec2& lo, Vec2& hi) const { return world_bounds(lo, hi); }
    /// 几何中心（世界包围盒中心；无几何点时返回 position()）
    Vec2 get_center() const;
    /// 世界坐标宽度 / 高度
    float get_width() const;
    float get_height() const;
    /// 包围盒四条边的中点（get_left/get_right/get_top/get_bottom，对应 LEFT/RIGHT/UP/DOWN）
    Vec2 get_left() const;
    Vec2 get_right() const;
    Vec2 get_top() const;
    Vec2 get_bottom() const;
    /// 包围盒角点：direction 各分量 >0 取右侧/上侧，<0 取左侧/下侧，0 取中线
    /// （如 `get_corner(UP + RIGHT)` 为右上角，`get_corner(LEFT)` 同 get_left）
    Vec2 get_corner(const Vec2& direction) const;
    /// 主路径起点 / 终点（世界坐标；没有路径点时返回 get_center()）
    Vec2 get_start() const;
    Vec2 get_end() const;
    /// 主路径上按累计弧长比例取点：alpha ∈ [0,1]，0 为起点、1 为终点（中途按等弧长）
    Vec2 point_from_proportion(float alpha) const;
    /// 主路径点的世界坐标（= world_points，Manim get_points 的对应）
    std::vector<Vec2> get_points() const { return world_points(); }

    /// 子对象（Group / Axes 这类组合体）
    const std::vector<MobjectPtr>& children() const { return children_; }
    void add_child(MobjectPtr child);

    // ---- 几何遍历 ----
    /// 对自身与子对象的所有局部几何点应用同一变换（用于 ApplyFunction / apply_matrix）
    virtual Mobject& map_points(const std::function<Vec2(const Vec2&)>& fn);
    /// 2×2 线性变换作用于本地几何点
    Mobject& apply_matrix(float m00, float m01, float m10, float m11);
    /// 世界坐标轴对齐包围盒（含子对象与文字轮廓）；没有几何点时返回 false
    bool world_bounds(Vec2& lo, Vec2& hi) const;

    // ---- 每帧更新器（updater）----
    // 渲染顺序：恢复入场快照 → 时间轴推到 t → 调用 updater(t) → 画布绘制。
    // updater 不参与 copy_state_from（快照还原不会把更新器函数冲掉）。
    Mobject& add_updater(Updater fn, int index = -1);
    Mobject& remove_updater(std::size_t index);
    Mobject& clear_updaters();
    bool has_updaters() const { return !updaters_.empty(); }
    std::size_t updater_count() const { return updaters_.size(); }
    /// 在当前时刻调用全部 updater（Scene 每帧调用；也可手动触发）
    void update_at(double t);

protected:
    Vec2 position_{0.0f, 0.0f};
    float scale_{1.0f};
    float angle_{0.0f};
    Color color_{WHITE};
    float opacity_{1.0f};
    bool filled_{true};
    float stroke_width_{0.0f};
    Color stroke_color_{WHITE};
    float draw_progress_{1.0f};
    float draw_start_{0.0f};  ///< 局部绘制区间起点（ShowPartial / ShowPassingFlash）
    std::vector<Vec2> points_;
    std::vector<std::vector<Vec2>> extra_paths_;
    ContourGroup fill_contours_;
    std::vector<MobjectPtr> children_;
    std::vector<Updater> updaters_;
};


// ---------------------------------------------------------------------------
// MobjectHandle：shared_ptr<Mobject> 的链式包装
//
//   auto circle = make_circle(2.0f).set_color(RED);   // 方案 §1.3 的写法
//   scene.play(Create(circle)).play(Transform(circle, square), 1.5);
//
// 它继承自 shared_ptr<Mobject>，所以可以隐式传给任何接受 MobjectPtr 的接口。
// ---------------------------------------------------------------------------
class Circle;  // 前置声明（set_radius 的实现放在 shapes.cpp）

class MATHANIM_API MobjectHandle : public std::shared_ptr<Mobject> {
public:
    MobjectHandle() = default;
    MobjectHandle(MobjectPtr obj) : std::shared_ptr<Mobject>(std::move(obj)) {}
    /// 直接接收派生类的 shared_ptr
    template <typename T, typename = std::enable_if_t<std::is_base_of_v<Mobject, T>>>
    MobjectHandle(std::shared_ptr<T> obj) : std::shared_ptr<Mobject>(std::move(obj)) {}

    MobjectHandle set_color(const Color& c) const {
        if (*this) (*this)->set_color(c);
        return *this;
    }
    MobjectHandle set_opacity(float o) const {
        if (*this) (*this)->set_opacity(o);
        return *this;
    }
    MobjectHandle set_fill(bool f) const {
        if (*this) (*this)->set_fill(f);
        return *this;
    }
    MobjectHandle set_stroke(const Color& c, float width) const {
        if (*this) (*this)->set_stroke(c, width);
        return *this;
    }
    MobjectHandle shift(const Vec2& v) const {
        if (*this) (*this)->shift(v);
        return *this;
    }
    MobjectHandle move_to(const Vec2& p) const {
        if (*this) (*this)->move_to(p);
        return *this;
    }
    MobjectHandle scale_to(float s) const {
        if (*this) (*this)->scale_to(s);
        return *this;
    }
    MobjectHandle scale_by(float s) const {
        if (*this) (*this)->scale_by(s);
        return *this;
    }
    MobjectHandle rotate(float r) const {
        if (*this) (*this)->rotate(r);
        return *this;
    }
    /// 圆形专用（对其他图形是空操作）
    MobjectHandle set_radius(float r) const;
    /// 文字对齐方式（对非文字对象是空操作）
    MobjectHandle set_alignment(TextAlign align) const {
        if (*this) (*this)->set_alignment(align);
        return *this;
    }
    MobjectHandle set_x(float x) const {
        if (*this) (*this)->set_x(x);
        return *this;
    }
    MobjectHandle set_y(float y) const {
        if (*this) (*this)->set_y(y);
        return *this;
    }

    // ---- 查询（空句柄返回零值 / 空向量，便于链式写法）----
    Vec2 get_center() const { return *this ? (*this)->get_center() : Vec2{}; }
    Vec2 get_left() const { return *this ? (*this)->get_left() : Vec2{}; }
    Vec2 get_right() const { return *this ? (*this)->get_right() : Vec2{}; }
    Vec2 get_top() const { return *this ? (*this)->get_top() : Vec2{}; }
    Vec2 get_bottom() const { return *this ? (*this)->get_bottom() : Vec2{}; }
    Vec2 get_corner(const Vec2& direction) const {
        return *this ? (*this)->get_corner(direction) : Vec2{};
    }
    Vec2 get_start() const { return *this ? (*this)->get_start() : Vec2{}; }
    Vec2 get_end() const { return *this ? (*this)->get_end() : Vec2{}; }
    Vec2 point_from_proportion(float alpha) const {
        return *this ? (*this)->point_from_proportion(alpha) : Vec2{};
    }
    std::vector<Vec2> get_points() const {
        return *this ? (*this)->get_points() : std::vector<Vec2>{};
    }
    float get_width() const { return *this ? (*this)->get_width() : 0.0f; }
    float get_height() const { return *this ? (*this)->get_height() : 0.0f; }
};

// ---------------------------------------------------------------------------
// PathMobject：由路径（折线）定义的图形，所有几何图元的公共基类。
// 形变策略：两边先按弧长重采样到相同点数，再逐点插值。
// ---------------------------------------------------------------------------
class MATHANIM_API PathMobject : public Mobject {
public:
    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
    std::unique_ptr<Mobject> clone() const override;

    PathMobject& set_points(std::vector<Vec2> pts);
    PathMobject& add_extra_path(std::vector<Vec2> pts);
};

/// 组合体：把若干 Mobject 打包成一组
class MATHANIM_API Group : public Mobject {
public:
    explicit Group(std::vector<MobjectPtr> children = {});
    std::unique_ptr<Mobject> clone() const override;
    Group& add(MobjectPtr child);
    /// 子对象逐一同位形变（数量一致时生效），整组 Transform / ApplyMethod 才能真正搬动子对象
    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
};

}  // namespace mathanim
