// C ABI 实现：把 Scene / 图元 / 动画包成稳定的 C 接口，供 Python ctypes 调用。
#include "mathanim/capi.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "mathanim/animation.hpp"
#include "mathanim/axes.hpp"
#include "mathanim/camera.hpp"
#include "mathanim/image.hpp"
#include "mathanim/scene.hpp"
#include "mathanim/shapes.hpp"
#include "mathanim/text.hpp"
#include "mathanim/truetype.hpp"

struct MaScene {
    mathanim::Scene scene;
    std::vector<mathanim::MobjectPtr> objects;

    MaScene(int width, int height, int fps) : scene(width, height, fps) {}
};

namespace {

thread_local std::string g_last_error;

void set_error(const std::string& msg) {
    g_last_error = msg;
}

void clear_error() {
    g_last_error.clear();
}

mathanim::Color make_color(float r, float g, float b, float a) {
    return mathanim::Color{r, g, b, a};
}

int add_object(MaScene* scene, mathanim::MobjectPtr obj, float x, float y, const mathanim::Color& color) {
    if (!scene || !obj) {
        set_error("invalid scene or object");
        return -1;
    }
    obj->move_to(mathanim::Vec2{x, y});
    obj->set_color(color);
    scene->objects.push_back(obj);
    scene->scene.add(obj);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

mathanim::MobjectPtr get_object(MaScene* scene, int id) {
    if (!scene || id < 0 || static_cast<std::size_t>(id) >= scene->objects.size()) {
        set_error("object id out of range");
        return nullptr;
    }
    return scene->objects[static_cast<std::size_t>(id)];
}

template <typename Anim, typename... Args>
int play_anim(MaScene* scene, int id, Args&&... args) {
    auto obj = get_object(scene, id);
    if (!obj) return 0;
    scene->scene.play(Anim(obj, std::forward<Args>(args)...));
    clear_error();
    return 1;
}

}  // namespace

extern "C" {

MaScene* ma_scene_create(int width, int height, int fps) {
    if (width <= 0 || height <= 0 || fps <= 0) {
        set_error("width, height and fps must be positive");
        return nullptr;
    }
    clear_error();
    return new MaScene(width, height, fps);
}

void ma_scene_destroy(MaScene* scene) {
    delete scene;
}

void ma_add_font_dir(const char* dir) {
    if (!dir || !*dir) return;
    mathanim::Font::add_search_path(dir);
}

const char* ma_last_error(void) {
    return g_last_error.c_str();
}

void ma_scene_set_background(MaScene* scene, float r, float g, float b, float a) {
    if (!scene) return;
    scene->scene.set_background(make_color(r, g, b, a));
}

void ma_scene_set_camera(MaScene* scene, float cx, float cy, float world_width) {
    if (!scene) return;
    scene->scene.set_camera(mathanim::Vec2{cx, cy}, world_width);
}

int ma_scene_add_circle(MaScene* scene, float x, float y, float radius,
                        float r, float g, float b, float a) {
    if (radius <= 0.0f) {
        set_error("circle radius must be positive");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(mathanim::make_circle(radius)), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_square(MaScene* scene, float x, float y, float side,
                        float r, float g, float b, float a) {
    if (side <= 0.0f) {
        set_error("square side must be positive");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(mathanim::make_square(side)), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_rectangle(MaScene* scene, float x, float y, float width, float height,
                           float r, float g, float b, float a) {
    if (width <= 0.0f || height <= 0.0f) {
        set_error("rectangle width/height must be positive");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(mathanim::make_rectangle(width, height)), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_dot(MaScene* scene, float x, float y, float radius,
                     float r, float g, float b, float a) {
    if (radius <= 0.0f) {
        set_error("dot radius must be positive");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(mathanim::make_dot(radius)), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_line(MaScene* scene, float x1, float y1, float x2, float y2,
                      float r, float g, float b, float a, float stroke_width) {
    if (!scene) {
        set_error("invalid scene");
        return -1;
    }
    auto obj = mathanim::MobjectPtr(mathanim::make_line(mathanim::Vec2{x1, y1},
                                                        mathanim::Vec2{x2, y2}));
    if (!obj) {
        set_error("cannot create line");
        return -1;
    }
    obj->set_color(make_color(r, g, b, a));
    obj->set_stroke(make_color(r, g, b, a), stroke_width > 0.0f ? stroke_width : 0.04f);
    scene->objects.push_back(obj);
    scene->scene.add(obj);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

int ma_scene_add_arrow(MaScene* scene, float x1, float y1, float x2, float y2,
                       float r, float g, float b, float a, float stroke_width) {
    if (!scene) {
        set_error("invalid scene");
        return -1;
    }
    auto obj = mathanim::MobjectPtr(mathanim::make_arrow(mathanim::Vec2{x1, y1},
                                                         mathanim::Vec2{x2, y2}));
    if (!obj) {
        set_error("cannot create arrow");
        return -1;
    }
    obj->set_color(make_color(r, g, b, a));
    if (stroke_width > 0.0f) obj->set_stroke(make_color(r, g, b, a), stroke_width);
    scene->objects.push_back(obj);
    scene->scene.add(obj);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

int ma_scene_add_triangle(MaScene* scene, float x, float y, float side,
                          float r, float g, float b, float a) {
    if (side <= 0.0f) {
        set_error("triangle side must be positive");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(mathanim::make_triangle(side)), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_text(MaScene* scene, const char* content, float x, float y, float font_size,
                      float r, float g, float b, float a) {
    if (!scene || !content || !*content) {
        set_error("empty text or invalid scene");
        return -1;
    }
    auto handle = mathanim::make_text(std::string(content), font_size > 0.0f ? font_size : 1.0f);
    if (!handle) {
        set_error("cannot create text (font missing)");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(handle), x, y,
                      make_color(r, g, b, a));
}

int ma_scene_add_math(MaScene* scene, const char* latex, float x, float y, float font_size,
                      float r, float g, float b, float a) {
    if (!scene || !latex || !*latex) {
        set_error("empty latex or invalid scene");
        return -1;
    }
    auto handle = mathanim::make_math_text(std::string(latex), font_size > 0.0f ? font_size : 1.0f);
    if (!handle) {
        set_error("cannot create math text (font missing)");
        return -1;
    }
    return add_object(scene, mathanim::MobjectPtr(handle), x, y,
                      make_color(r, g, b, a));
}

void ma_scene_wait(MaScene* scene, double seconds) {
    if (!scene || seconds < 0.0) return;
    scene->scene.wait(seconds);
}

double ma_scene_duration(MaScene* scene) {
    return scene ? scene->scene.duration() : 0.0;
}

int ma_scene_play_create(MaScene* scene, int id, double duration) {
    return play_anim<mathanim::Create>(scene, id, duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_write(MaScene* scene, int id, double duration) {
    return play_anim<mathanim::Write>(scene, id, duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_fade_in(MaScene* scene, int id, double duration) {
    return play_anim<mathanim::FadeIn>(scene, id, duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_fade_out(MaScene* scene, int id, double duration) {
    return play_anim<mathanim::FadeOut>(scene, id, duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_grow(MaScene* scene, int id, double duration) {
    return play_anim<mathanim::GrowFromCenter>(scene, id, duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_shift(MaScene* scene, int id, float dx, float dy, double duration) {
    return play_anim<mathanim::Shift>(scene, id, mathanim::Vec2{dx, dy},
                                      duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_rotate(MaScene* scene, int id, float degrees, double duration) {
    return play_anim<mathanim::Rotate>(scene, id, degrees * 3.14159265358979323846f / 180.0f,
                                       duration > 0.0 ? duration : 1.0);
}

int ma_scene_play_scale(MaScene* scene, int id, float factor, double duration) {
    if (factor <= 0.0f) {
        set_error("scale factor must be positive");
        return 0;
    }
    return play_anim<mathanim::ScaleTo>(scene, id, factor, duration > 0.0 ? duration : 1.0);
}

int ma_scene_add_image(MaScene* scene, const char* path, float x, float y, float width) {
    if (!scene || !path || !*path) {
        set_error("invalid scene or image path");
        return -1;
    }
    std::shared_ptr<mathanim::ImageMobject> img = mathanim::load_image(std::string(path), width);
    if (!img) {
        set_error("failed to load image: " + std::string(path));
        return -1;
    }
    img->move_to(mathanim::Vec2{x, y});
    scene->objects.push_back(img);
    scene->scene.add(img);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

int ma_scene_add_svg(MaScene* scene, const char* path, float x, float y, float height) {
    if (!scene || !path || !*path) {
        set_error("invalid scene or svg path");
        return -1;
    }
    std::shared_ptr<mathanim::SVGMobject> svg = mathanim::load_svg(std::string(path), height);
    if (!svg) {
        set_error("failed to load svg: " + std::string(path));
        return -1;
    }
    svg->move_to(mathanim::Vec2{x, y});
    scene->objects.push_back(svg);
    scene->scene.add(svg);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

int ma_scene_add_stream_lines(MaScene* scene, float x_min, float x_max, float y_min, float y_max,
                              float axes_width, float axes_height, double a, double b, double c,
                              double d, int x_seeds, int y_seeds, double max_steps,
                              double step_size, float r, float g, float bl, float al, float width,
                              int color_by_magnitude, float hr, float hg, float hb, float ha) {
    if (!scene) {
        set_error("invalid scene");
        return -1;
    }
    if (!(x_max > x_min) || !(y_max > y_min) || axes_width <= 0.0f || axes_height <= 0.0f ||
        x_seeds <= 0 || y_seeds <= 0 || max_steps <= 0.0 || step_size <= 0.0) {
        set_error("invalid stream lines parameters");
        return -1;
    }
    mathanim::Axes axes(x_min, x_max, y_min, y_max, axes_width, axes_height);
    auto handle = mathanim::make_stream_lines(
        axes,
        [a, b, c, d](double x, double y) {
            return mathanim::Vec2{static_cast<float>(a * x + b * y),
                                  static_cast<float>(c * x + d * y)};
        },
        x_seeds, y_seeds, max_steps, step_size, make_color(r, g, bl, al), width,
        color_by_magnitude != 0, make_color(hr, hg, hb, ha));
    if (!handle) {
        set_error("failed to build stream lines");
        return -1;
    }
    scene->objects.push_back(mathanim::MobjectPtr(handle));
    scene->scene.add(handle);
    clear_error();
    return static_cast<int>(scene->objects.size() - 1);
}

int ma_scene_add_viewport(MaScene* scene, int x, int y, int width, int height, float cam_x,
                          float cam_y, float cam_world_width, const int* object_ids,
                          int object_count, float bg_r, float bg_g, float bg_b, float bg_a,
                          float border_r, float border_g, float border_b, float border_a,
                          float border_width) {
    if (!scene) {
        set_error("invalid scene");
        return 0;
    }
    if (x < 0 || y < 0 || width <= 0 || height <= 0) {
        set_error("invalid viewport rectangle");
        return 0;
    }
    if (object_count < 0 || (object_count > 0 && !object_ids)) {
        set_error("invalid viewport object list");
        return 0;
    }
    std::vector<mathanim::MobjectPtr> objs;
    objs.reserve(static_cast<std::size_t>(object_count));
    for (int i = 0; i < object_count; ++i) {
        auto obj = get_object(scene, object_ids[i]);
        if (!obj) return 0;
        objs.push_back(obj);
    }
    auto cam = std::make_shared<mathanim::Camera>();
    if (cam_world_width > 0.0f) cam->set_world_width(cam_world_width);
    cam->move_to(mathanim::Vec2{cam_x, cam_y});
    scene->scene.add_viewport(x, y, width, height, cam, objs, make_color(bg_r, bg_g, bg_b, bg_a),
                              make_color(border_r, border_g, border_b, border_a),
                              border_width > 0.0f ? border_width : 0.0f);
    clear_error();
    return 1;
}

int ma_scene_clear_viewports(MaScene* scene) {
    if (!scene) {
        set_error("invalid scene");
        return 0;
    }
    scene->scene.clear_viewports();
    clear_error();
    return 1;
}

int ma_scene_add_sine_wave(MaScene* scene, double freq, double start_time, double duration,
                           double volume) {
    if (!scene || freq <= 0.0 || duration <= 0.0) {
        set_error("invalid sine wave parameters");
        return 0;
    }
    scene->scene.add_sine_wave(freq, std::max(0.0, start_time), duration, volume);
    clear_error();
    return 1;
}

int ma_scene_render_audio(MaScene* scene, const char* path) {
    if (!scene || !path || !*path) {
        set_error("invalid audio render arguments");
        return 0;
    }
    if (scene->scene.render_audio(path)) {
        clear_error();
        return 1;
    }
    set_error("failed to render audio (no audio track or cannot write file)");
    return 0;
}

int ma_scene_render(MaScene* scene, const char* path) {
    if (!scene || !path || !*path) {
        set_error("invalid render arguments");
        return 0;
    }
    if (scene->scene.render(path)) {
        clear_error();
        return 1;
    }
    set_error("render failed: " + std::string(path));
    return 0;
}

int ma_scene_render_frame(MaScene* scene, const char* path, double time) {
    if (!scene || !path || !*path) {
        set_error("invalid render_frame arguments");
        return 0;
    }
    if (scene->scene.render_frame(path, time)) {
        clear_error();
        return 1;
    }
    set_error("render_frame failed: " + std::string(path));
    return 0;
}

}  // extern "C"
