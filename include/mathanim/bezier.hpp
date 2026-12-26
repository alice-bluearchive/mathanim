#pragma once

#include <memory>
#include <vector>

#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 三次 Bézier 曲线与 VMobject（Manim 的 VMobject 思路）
//
// PathMobject 用折线点表示路径；VMobject 以三次 Bézier 段为第一等公民：
//   - 精确表示圆 / 椭圆 / 弧（4 段三次 Bézier 圆）
//   - 需要光栅化 / 折线形变时按平坦度自适应细分到 points_（保留 PathMobject 兼容层）
//   - 两段 VMobject 形变时逐控制点插值（段数相同），否则退回按弧长重采样
// ---------------------------------------------------------------------------
struct MATHANIM_API CubicBezier {
    Vec2 p0{0.0f, 0.0f};
    Vec2 c1{0.0f, 0.0f};
    Vec2 c2{0.0f, 0.0f};
    Vec2 p3{0.0f, 0.0f};

    Vec2 evaluate(float t) const;
    Vec2 derivative(float t) const;
    /// de Casteljau 切出 [t0, t1] 子段
    CubicBezier subsegment(float t0, float t1) const;
    /// 在 t 处拆成左右两段
    void split(float t, CubicBezier& left, CubicBezier& right) const;
    /// 自适应细分：把线段近似追加到 out（不含起点，含终点）
    void flatten_into(std::vector<Vec2>& out, float tolerance = 0.003f, int max_depth = 12) const;
};

class MATHANIM_API VMobject : public PathMobject {
public:
    VMobject() = default;
    explicit VMobject(std::vector<CubicBezier> segments, bool closed = false,
                      float tolerance = 0.003f);

    /// 设置 Bézier 段并自动生成兼容折线（points_）
    VMobject& set_beziers(std::vector<CubicBezier> segments, bool closed = false);
    const std::vector<CubicBezier>& beziers() const { return beziers_; }
    bool is_closed() const { return closed_; }
    bool is_bezier() const { return !beziers_.empty(); }
    float flatness_tolerance() const { return tolerance_; }
    /// 修改细分容差并重新生成 points_（默认 0.003 世界单位）
    VMobject& set_flatness_tolerance(float tolerance);
    /// 按当前 Bézier 段重建 points_
    VMobject& flatten();

    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
    std::unique_ptr<Mobject> clone() const override;
    void copy_state_from(const Mobject& other) override;

private:
    std::vector<CubicBezier> beziers_;
    bool closed_{false};
    float tolerance_{0.003f};
};

/// 精确圆：4 段（或 segments ≥ 2 的偶数段）三次 Bézier，κ = 4/3·tan(π/(2n))
MATHANIM_API MobjectHandle make_bezier_circle(float radius = 1.0f, int segments = 4);

/// 椭圆：axes a,b
MATHANIM_API std::shared_ptr<VMobject> make_bezier_ellipse(float rx, float ry, int segments = 4);

/// 圆弧：从 start_angle 扫过 sweep 弧度（按段数细分）
MATHANIM_API std::shared_ptr<VMobject> make_bezier_arc(float radius, float start_angle,
                                                        float sweep, int segments = 4);

}  // namespace mathanim
