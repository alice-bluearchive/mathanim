#pragma once

#include <memory>
#include <string>

#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/png.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 位图对象：把解码后的 RGBA 图像作为带变换的矩形贴到画布（Manim ImageMobject）
// 本地坐标以对象中心为原点，宽 width_ / 高 height_（世界单位，默认按像素比例 100px = 1 单位）。
// ---------------------------------------------------------------------------
class MATHANIM_API ImageMobject : public Mobject {
public:
    ImageMobject() = default;
    explicit ImageMobject(const std::string& path);
    ImageMobject(const png::PngImage& image, float width = -1.0f, float height = -1.0f);

    /// 加载 PNG（失败返回 false，对象保持原状）
    bool load(const std::string& path);
    /// 直接设置图像与显示尺寸（<=0 按像素比例自动取）
    bool set_image(const png::PngImage& image, float width = -1.0f, float height = -1.0f);

    const png::PngImage& image() const { return image_; }
    int image_width() const { return image_.width; }
    int image_height() const { return image_.height; }
    float width() const { return width_; }
    float height() const { return height_; }

    std::unique_ptr<Mobject> clone() const override;
    void copy_state_from(const Mobject& other) override;

private:
    png::PngImage image_;
    float width_{1.0f};
    float height_{1.0f};
};

/// 从文件加载 PNG 图像对象（失败返回 nullptr）
MATHANIM_API std::shared_ptr<ImageMobject> load_image(const std::string& path, float width = -1.0f,
                                                      float height = -1.0f);
MATHANIM_API MobjectHandle make_image(const std::string& path, float width = -1.0f,
                                      float height = -1.0f);

// ---------------------------------------------------------------------------
// SVG 导入：解析 path / circle / ellipse / rect / line / polyline / polygon / g
// 支持基本 transform（translate/scale/rotate/matrix）、fill/stroke/style 属性。
// ---------------------------------------------------------------------------
class MATHANIM_API SVGMobject : public Group {
public:
    SVGMobject() = default;
    explicit SVGMobject(const std::string& path, float height = -1.0f);

    bool load(const std::string& path, float height = -1.0f);
    /// 直接解析 SVG 文本（便于测试 / 内嵌资源）；height <= 0 时按 SVG 高度或宽度自动缩放
    bool parse(const std::string& svg_text, float height = -1.0f);

    float width() const { return width_; }
    float height() const { return height_; }
    std::size_t shape_count() const { return children_.size(); }
    std::size_t path_point_count() const;

    std::unique_ptr<Mobject> clone() const override;

private:
    float width_{0.0f};
    float height_{0.0f};
};

MATHANIM_API std::shared_ptr<SVGMobject> load_svg(const std::string& path, float height = -1.0f);
MATHANIM_API MobjectHandle make_svg(const std::string& path, float height = -1.0f);

}  // namespace mathanim
