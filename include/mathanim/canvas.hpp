#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mathanim/color.hpp"
#include "mathanim/export.hpp"
#include "mathanim/icanvas.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 软件光栅化器（阶段 1 的"渲染导出层"，也是 ICanvas 的默认实现）
//
//   不依赖 Skia / SDL2：自己实现抗锯齿多边形填充与描边，
//   再用内置的 PNG 编码器输出图片。这样库是零第三方依赖的，
//   后续要换 Skia / OpenGL 只需另写一个 ICanvas 实现（见 icanvas.hpp）。
//
//   坐标系：世界坐标 y 向上，单位任意；像素坐标 y 向下。
// ---------------------------------------------------------------------------
class MATHANIM_API Canvas : public ICanvas {
public:
    explicit Canvas(int width = 1280, int height = 720, const Color& background = BLACK);

    int width() const override { return width_; }
    int height() const override { return height_; }

    void clear(const Color& background) override;

    /// 设置视口：world_width 个世界单位铺满画面宽度，center 为画面中心的世界坐标
    void set_viewport(const Vec2& center, float world_width);
    Vec2 world_to_pixel(const Vec2& p) const;
    Vec2 pixel_to_world(const Vec2& p) const;
    float pixels_per_world_unit() const { return px_per_unit_; }

    /// 抗锯齿填充多边形
    void fill_polygon(const std::vector<Vec2>& pts, const Color& color);
    /// 抗锯齿填充多组轮廓（even-odd 规则：外轮廓 + 孔洞）
    void fill_contours(const ContourGroup& contours, const Color& color) override;
    /// 抗锯齿描边折线
    void stroke_path(const std::vector<Vec2>& pts, float width, const Color& color,
                     bool closed = false) override;

    /// 开启 / 关闭逐像素深度缓冲（3D z-buffer；clear() 时重置为无穷远）
    void enable_depth_buffer(bool on);
    bool depth_buffer_enabled() const { return depth_enabled_; }

    /// 带逐像素深度测试的填充（重写 ICanvas 默认实现；见 icanvas.hpp）
    void fill_contours_depth(const ContourGroup& contours, const std::vector<float>& depths,
                             const Color& color, bool write_depth) override;

    /// 画一个对象（含子对象）
    void draw_mobject(const Mobject& m) override;

    /// 把另一张同格式画布的像素块贴到本画布像素坐标 (dst_x, dst_y)（RGBA 覆盖，越界裁剪）
    void blit(const Canvas& src, int dst_x, int dst_y);
    /// 像素坐标矩形边框（用于取景框 / 分屏分隔线；按 color.a 混合）
    void stroke_rect_px(int x0, int y0, int x1, int y1, float thickness, const Color& color);

    /// 导出 PNG
    bool save_png(const std::string& path) const;
    std::vector<std::uint8_t> to_png_bytes() const;

    /// PNG 的 IDAT 数据（APNG 编码时直接复用，省一次压缩）
    std::vector<std::uint8_t> to_idat_zlib() const;

    /// 像素数据（RGBA8，长度 = w*h*4）
    const std::vector<std::uint8_t>& pixels() const override { return pixels_; }
    /// 画布是否带透明通道（背景 alpha < 1）；导出 PNG/APNG 时自动用 RGBA 编码
    bool transparent() const { return transparent_; }

private:
    void rasterize(const std::vector<Vec2>& pixel_pts, float* coverage, bool additive) const;
    /// 多轮廓 even-odd 填充：所有轮廓的交点一起排序配对
    void rasterize_multi(const std::vector<std::vector<Vec2>>& pixel_contours, float* coverage) const;
    /// 覆盖率合成到像素，只处理 [x0, x1] × [y0, y1]（已裁剪到画布内）
    void composite(const float* coverage, const Color& color, int x0, int y0, int x1, int y1);
    /// parent_opacity 会乘到子对象的不透明度上：对 Group / Axes / NumberLine 这类
    /// 组合体整体做 Create / FadeIn / FadeOut 时，子对象才会跟着一起淡入淡出
    void draw_object(const Mobject& m, const Vec2& parent_pos, float parent_scale,
                     float parent_angle, float parent_opacity);

    int width_{1280};
    int height_{720};
    std::vector<std::uint8_t> pixels_;   // RGBA
    std::vector<float> coverage_;        // 覆盖率缓冲（复用）
    bool depth_enabled_{false};
    std::vector<float> zbuf_;            // 逐像素深度（相机空间深度，越大越远；越大越远）

    // 视口
    Vec2 center_{0.0f, 0.0f};
    float world_width_{14.0f};
    float px_per_unit_{91.4f};
    bool transparent_{false};
};

}  // namespace mathanim
