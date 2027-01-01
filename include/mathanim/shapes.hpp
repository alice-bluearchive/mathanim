#pragma once

#include <memory>
#include <string>

#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 基础几何图元（阶段 1）
// 所有图元都是 PathMobject：内部保存一条折线，渲染时按需填充 / 描边。
// ---------------------------------------------------------------------------

class MATHANIM_API Circle : public PathMobject {
public:
    explicit Circle(float radius = 1.0f, int segments = 72);

    float radius() const { return radius_; }
    void set_radius(float r);
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    float radius_;
    int segments_;
};

class MATHANIM_API Square : public PathMobject {
public:
    explicit Square(float side = 1.0f);

    float side() const { return side_; }
    void set_side(float s);
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    float side_;
};

class MATHANIM_API Rectangle : public PathMobject {
public:
    Rectangle(float width = 1.0f, float height = 1.0f);

    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    float width_;
    float height_;
};

class MATHANIM_API Line : public PathMobject {
public:
    Line(const Vec2& start, const Vec2& end);

    const Vec2& start() const { return start_; }
    const Vec2& end() const { return end_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 start_;
    Vec2 end_;
};

class MATHANIM_API Arrow : public PathMobject {
public:
    Arrow(const Vec2& start, const Vec2& end, float head_length = 0.25f,
          float head_width = 0.16f);

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 start_;
    Vec2 end_;
    float head_length_;
    float head_width_;
};

class MATHANIM_API Dot : public PathMobject {
public:
    explicit Dot(float radius = 0.08f, int segments = 24);

    std::unique_ptr<Mobject> clone() const override;

private:
    float radius_;
    int segments_;
};

class MATHANIM_API Arc : public PathMobject {
public:
    Arc(float radius = 1.0f, float start_angle = 0.0f, float sweep = PI, int segments = 48);

    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    float radius_;
    float start_angle_;
    float sweep_;
    int segments_;
};

/// 花括号标注：连接 start 与 end 的大括号（up=true 时向连线逆时针 90° 一侧鼓出）
///
/// 用描边画（fill=false），端点贴着 start / end，中间是尖端；
/// `label_point()` 给出尖端外侧的位置，用来摆标注文字。
class MATHANIM_API Brace : public PathMobject {
public:
    Brace(const Vec2& start, const Vec2& end, float height = 0.34f, bool up = true,
          const Color& color = WHITE, float width = 0.04f);

    /// 尖端（指向被标注一侧）再往外 pad 的位置；已算上对象的位置 / 缩放 / 旋转
    Vec2 label_point(float pad = 0.18f) const;

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 start_, end_;
    float height_;
    bool up_;
    Vec2 local_tip_{0.0f, 0.0f};     ///< 尖端（对象变换前的局部坐标）
    Vec2 local_normal_{0.0f, 1.0f};  ///< 鼓出方向的单位法向（局部）
};

/// 角度标记：vertex 为顶点，两条射线分别经过 p1 / p2，画一段圆弧。
/// sweep 默认取 p1 → p2 的**逆时针**角；other_angle = true 时取另一侧优弧。
/// `label_point(frac)` 给出角平分线方向、距顶点 radius × frac 的点（放角度标签）。
class MATHANIM_API Angle : public Arc {
public:
    Angle(const Vec2& vertex, const Vec2& p1, const Vec2& p2, float radius = 0.45f,
          bool other_angle = false, const Color& color = WHITE, float width = 0.03f,
          int segments = 48);

    /// 角平分线方向上距顶点 radius × frac 的点（已算上对象的位置 / 缩放 / 旋转）
    Vec2 label_point(float frac = 0.6f) const;

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 vertex_, p1_, p2_;
    float radius_{0.45f};
    bool other_angle_{false};
    float bisector_angle_{0.0f};
};

/// 直角标记：vertex 处、两条边分别朝 p1 / p2 的小方框（经典几何记号）
class MATHANIM_API RightAngle : public PathMobject {
public:
    RightAngle(const Vec2& vertex, const Vec2& p1, const Vec2& p2, float size = 0.22f,
               const Color& color = WHITE, float width = 0.03f);

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 vertex_, p1_, p2_;
    float size_{0.22f};
};

/// 花括号 + 文字组合：Brace(start, end) + 居中摆在 brace.label_point() 的文字标签
class Text;  // 前置声明（实现在 text.hpp / text.cpp）

class MATHANIM_API BraceText : public Group {
public:
    BraceText(const Vec2& start, const Vec2& end, const std::string& text,
              float brace_height = 0.34f, bool up = true, const Color& color = WHITE,
              float font_size = 0.5f, float pad = 0.2f);

    const Brace* brace() const { return brace_; }
    const Text* label() const { return label_; }

private:
    Brace* brace_{nullptr};
    Text* label_{nullptr};
};

/// 任意多边形：按给定顶点顺序连成闭合折线（默认填充、无描边，和 Circle 等一致）
class MATHANIM_API Polygon : public PathMobject {
public:
    explicit Polygon(std::vector<Vec2> vertices = {});

    const std::vector<Vec2>& vertices() const { return points_; }
    std::unique_ptr<Mobject> clone() const override;
};

/// 正 n 边形：radius 为外接圆半径，start_angle 为首顶点方向（默认正上方 π/2，三角朝上）
class MATHANIM_API RegularPolygon : public PathMobject {
public:
    explicit RegularPolygon(int n = 6, float radius = 1.0f, float start_angle = 1.5707963f);

    int sides() const { return n_; }
    float radius() const { return radius_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    int n_;
    float radius_;
    float start_angle_;
};

/// 虚线：沿 start→end 按 dash / gap 拆成多段独立描边（不填充）
class MATHANIM_API DashedLine : public PathMobject {
public:
    DashedLine(const Vec2& start, const Vec2& end, float dash = 0.14f, float gap = 0.09f,
               const Color& color = WHITE, float width = 0.03f);

    const Vec2& start() const { return start_; }
    const Vec2& end() const { return end_; }
    std::size_t dash_count() const { return extra_paths_.size(); }
    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 start_{0.0f, 0.0f};
    Vec2 end_{0.0f, 0.0f};
    float dash_{0.14f};
    float gap_{0.09f};
};

/// 星形：尖角与外角交替的 2n 边形（默认五角星，首个尖角朝上）
class MATHANIM_API Star : public PathMobject {
public:
    explicit Star(int points = 5, float outer_radius = 1.0f, float inner_radius = 0.45f,
                  float start_angle = 1.5707963f);

    int point_count() const { return spikes_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();
    int spikes_;
    float outer_radius_;
    float inner_radius_;
    float start_angle_;
};

/// 等边三角形（side 为边长，外接圆半径 side/√3，顶点朝上）
class MATHANIM_API Triangle : public RegularPolygon {
public:
    explicit Triangle(float side = 1.0f);
    float side() const { return side_; }
    std::unique_ptr<Mobject> clone() const override;

private:
    float side_;
};

/// 包围框（Manim SurroundingRectangle）：按目标当前世界包围盒向外扩 buff 画一个描边矩形。
/// 注意它在构造时取包围盒快照；目标之后移动了需要重新构造或自行 Shift。
class MATHANIM_API SurroundingRectangle : public PathMobject {
public:
    explicit SurroundingRectangle(MobjectPtr target, float buff = 0.25f,
                                  const Color& color = YELLOW, float width = 0.04f);

    std::unique_ptr<Mobject> clone() const override;

private:
    Vec2 lo_{0.0f, 0.0f};
    Vec2 hi_{0.0f, 0.0f};
    float buff_{0.25f};
};

/// 便捷工厂：返回可链式调用的句柄（方案 §1.3 的用户 API）
MATHANIM_API MobjectHandle make_circle(float radius = 1.0f);
MATHANIM_API MobjectHandle make_square(float side = 1.0f);
MATHANIM_API MobjectHandle make_rectangle(float width = 1.0f, float height = 1.0f);
MATHANIM_API MobjectHandle make_line(const Vec2& start, const Vec2& end);
MATHANIM_API MobjectHandle make_arrow(const Vec2& start, const Vec2& end);
MATHANIM_API MobjectHandle make_dot(float radius = 0.08f);
MATHANIM_API MobjectHandle make_brace(const Vec2& start, const Vec2& end, float height = 0.34f,
                                      bool up = true, const Color& color = WHITE,
                                      float width = 0.04f);
MATHANIM_API MobjectHandle make_polygon(std::vector<Vec2> vertices);
MATHANIM_API MobjectHandle make_regular_polygon(int n = 6, float radius = 1.0f);
MATHANIM_API MobjectHandle make_dashed_line(const Vec2& start, const Vec2& end, float dash = 0.14f,
                                             float gap = 0.09f, const Color& color = WHITE,
                                             float width = 0.03f);
MATHANIM_API MobjectHandle make_star(int points = 5, float outer_radius = 1.0f,
                                     float inner_radius = 0.45f);
MATHANIM_API MobjectHandle make_triangle(float side = 1.0f);
MATHANIM_API MobjectHandle make_surrounding_rectangle(MobjectPtr target, float buff = 0.25f,
                                                       const Color& color = YELLOW,
                                                       float width = 0.04f);

}  // namespace mathanim
