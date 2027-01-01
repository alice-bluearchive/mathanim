#pragma once

#include <cstdint>
#include <vector>

#include "mathanim/color.hpp"
#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// ICanvas：渲染后端的抽象接口（P3-2）
//
//   Renderer 只依赖本接口的方法，因此可以在不改变渲染逻辑的前提下切换后端：
//     · SoftwareCanvas —— 即现有的 Canvas，默认实现、零第三方依赖的软件光栅化；
//     · 未来的 Skia / OpenGL 等 GPU / 加速后端只需另写一个 ICanvas 实现。
//
//   坐标约定沿用 Canvas：世界坐标 y 向上，像素坐标 y 向下。
// ---------------------------------------------------------------------------
class MATHANIM_API ICanvas {
public:
    virtual ~ICanvas() = default;

    virtual int width() const = 0;
    virtual int height() const = 0;

    /// 用背景色清屏
    virtual void clear(const Color& background) = 0;

    /// 抗锯齿填充多组轮廓（even-odd 规则：外轮廓 + 孔洞）
    virtual void fill_contours(const ContourGroup& contours, const Color& color) = 0;

    /// 抗锯齿描边折线
    virtual void stroke_path(const std::vector<Vec2>& pts, float width, const Color& color,
                             bool closed = false) = 0;

    /// 带逐像素深度测试的填充（3D z-buffer）。
    /// depths 与 contours[0] 的顶点一一对应（相机空间深度，越大越远），按扇形三角化、
    /// 屏幕空间线性插值；write_depth = false 时只测试不写入（半透明面）。
    /// 默认实现退化为 fill_contours（不支持深度的后端忽略深度信息）。
    virtual void fill_contours_depth(const ContourGroup& contours,
                                     const std::vector<float>& depths, const Color& color,
                                     bool write_depth) {
        (void)depths;
        (void)write_depth;
        fill_contours(contours, color);
    }

    /// 画一个对象（含子对象）
    virtual void draw_mobject(const Mobject& m) = 0;

    /// 像素数据（RGBA8，长度 = w*h*4）
    virtual const std::vector<std::uint8_t>& pixels() const = 0;
};

}  // namespace mathanim
