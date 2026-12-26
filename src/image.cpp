#include "mathanim/image.hpp"

namespace mathanim {

ImageMobject::ImageMobject(const std::string& path) { load(path); }

ImageMobject::ImageMobject(const png::PngImage& image, float width, float height) {
    set_image(image, width, height);
}

bool ImageMobject::load(const std::string& path) {
    png::PngImage img;
    if (!png::read_png_file(path, img)) return false;
    return set_image(img, -1.0f, -1.0f);
}

bool ImageMobject::set_image(const png::PngImage& image, float width, float height) {
    if (!image.valid()) return false;
    image_ = image;
    const float aspect = static_cast<float>(image.width) / static_cast<float>(image.height);
    if (width <= 0.0f && height <= 0.0f) {
        width_ = static_cast<float>(image.width) / 100.0f;
        height_ = static_cast<float>(image.height) / 100.0f;
    } else if (width <= 0.0f) {
        height_ = height;
        width_ = height * aspect;
    } else if (height <= 0.0f) {
        width_ = width;
        height_ = width / aspect;
    } else {
        width_ = width;
        height_ = height;
    }
    fill_contours_.clear();
    points_.clear();
    return true;
}

std::unique_ptr<Mobject> ImageMobject::clone() const {
    auto c = std::make_unique<ImageMobject>();
    c->copy_state_from(*this);
    return c;
}

void ImageMobject::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* im = dynamic_cast<const ImageMobject*>(&other)) {
        image_ = im->image_;
        width_ = im->width_;
        height_ = im->height_;
    }
}

std::shared_ptr<ImageMobject> load_image(const std::string& path, float width, float height) {
    png::PngImage img;
    if (!png::read_png_file(path, img)) return nullptr;
    auto m = std::make_shared<ImageMobject>();
    if (!m->set_image(img, width, height)) return nullptr;
    return m;
}

MobjectHandle make_image(const std::string& path, float width, float height) {
    auto m = load_image(path, width, height);
    if (!m) return MobjectHandle();
    return MobjectHandle(std::static_pointer_cast<Mobject>(m));
}

}  // namespace mathanim
