#pragma once

#include <memory>
#include <string>
#include <vector>

#include "mathanim/canvas.hpp"
#include "mathanim/icanvas.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 渲染器：把场景里的对象画到 ICanvas 上
//
//   只依赖 ICanvas 抽象接口，因此可切换不同后端（软件光栅化 / 未来的 Skia / GL）。
//   2D 对象照旧逐个 draw_mobject；所有 Object3D 拆成 Primitive3D 放进同一个
//   批次，按相机深度从远到近全局排序后统一绘制（画家算法），所以不同 3D 对象
//   之间也能正确互相遮挡（例如穿过立方体的空间曲线）。
//   可选深度雾化：颜色向背景插值、不透明度与线宽随深度衰减。
// ---------------------------------------------------------------------------
class MATHANIM_API Renderer {
public:
    Renderer() = default;

    void render(const std::vector<MobjectPtr>& objects, ICanvas& canvas) const;

    /// 背景色（深度雾化时颜色向它插值）
    void set_background(const Color& c) { background_ = c; }
    const Color& background() const { return background_; }

    /// 深度雾化：depth ≤ near 不受影响，depth ≥ far 按 strength 完全衰减
    /// （颜色向背景色插值、不透明度乘 1 - strength·t、线宽乘 lerp(1, 0.45, t)）
    void set_fog(float near_depth, float far_depth, float strength = 1.0f) {
        fog_near_ = near_depth;
        fog_far_ = far_depth;
        fog_strength_ = strength;
    }
    void clear_fog() { fog_strength_ = 0.0f; }
    float fog_near() const { return fog_near_; }
    float fog_far() const { return fog_far_; }
    float fog_strength() const { return fog_strength_; }

    /// 逐像素深度缓冲（3D z-buffer）：开启后带顶点深度的填充图元走深度测试，
    /// 透明面与相交几何的遮挡关系逐像素精确；关闭时保持画家算法（默认）。
    void set_depth_buffer(bool on) { depth_buffer_ = on; }
    bool depth_buffer() const { return depth_buffer_; }

private:
    Color background_{BLACK};
    float fog_near_{0.0f};
    float fog_far_{1.0f};
    float fog_strength_{0.0f};
    bool depth_buffer_{false};
};

}  // namespace mathanim
