#pragma once

// ---------------------------------------------------------------------------
// mathanim C ABI（供 Python ctypes / 其他语言调用）
//
// 设计目标：不依赖 pybind11，也不要求调用方包含 C++ 头文件。
// 场景对象用整数 id 引用；所有函数线程不安全（每个 MaScene 只应在一个线程用）。
// 返回值约定：add_* 返回 id（>=0），失败返回 -1；render* 返回 1 成功 / 0 失败。
// 错误信息用 ma_last_error() 取（UTF-8，最近一次失败的原因）。
// ---------------------------------------------------------------------------
#include "mathanim/export.hpp"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MaScene MaScene;

/// 创建 / 销毁场景（width×height，fps 帧率）
MATHANIM_API MaScene* ma_scene_create(int width, int height, int fps);
MATHANIM_API void ma_scene_destroy(MaScene* scene);

/// 注册额外字体目录（例如构建目录里的 fonts/ 或安装后的 share/mathanim/fonts）
MATHANIM_API void ma_add_font_dir(const char* dir);
/// 最近一次失败原因（UTF-8，无需释放）
MATHANIM_API const char* ma_last_error(void);

MATHANIM_API void ma_scene_set_background(MaScene* scene, float r, float g, float b, float a);
MATHANIM_API void ma_scene_set_camera(MaScene* scene, float cx, float cy, float world_width);

// ---- 添加对象（返回 id）----
MATHANIM_API int ma_scene_add_circle(MaScene* scene, float x, float y, float radius,
                                     float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_square(MaScene* scene, float x, float y, float side,
                                     float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_rectangle(MaScene* scene, float x, float y, float width,
                                        float height, float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_dot(MaScene* scene, float x, float y, float radius,
                                  float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_line(MaScene* scene, float x1, float y1, float x2, float y2,
                                   float r, float g, float b, float a, float stroke_width);
MATHANIM_API int ma_scene_add_arrow(MaScene* scene, float x1, float y1, float x2, float y2,
                                    float r, float g, float b, float a, float stroke_width);
MATHANIM_API int ma_scene_add_triangle(MaScene* scene, float x, float y, float side,
                                       float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_text(MaScene* scene, const char* content, float x, float y,
                                   float font_size, float r, float g, float b, float a);
MATHANIM_API int ma_scene_add_math(MaScene* scene, const char* latex, float x, float y,
                                   float font_size, float r, float g, float b, float a);

// ---- 动画（按调用顺序追加到时间轴；一次调用一个动画）----
MATHANIM_API void ma_scene_wait(MaScene* scene, double seconds);
MATHANIM_API double ma_scene_duration(MaScene* scene);

MATHANIM_API int ma_scene_play_create(MaScene* scene, int id, double duration);
MATHANIM_API int ma_scene_play_write(MaScene* scene, int id, double duration);
MATHANIM_API int ma_scene_play_fade_in(MaScene* scene, int id, double duration);
MATHANIM_API int ma_scene_play_fade_out(MaScene* scene, int id, double duration);
MATHANIM_API int ma_scene_play_grow(MaScene* scene, int id, double duration);
MATHANIM_API int ma_scene_play_shift(MaScene* scene, int id, float dx, float dy, double duration);
/// 旋转：degrees 为角度（逆时针为正）
MATHANIM_API int ma_scene_play_rotate(MaScene* scene, int id, float degrees, double duration);
/// 缩放到 factor 倍（相对当前大小）
MATHANIM_API int ma_scene_play_scale(MaScene* scene, int id, float factor, double duration);

// ---- 音频 ----
MATHANIM_API int ma_scene_add_sine_wave(MaScene* scene, double freq, double start_time,
                                        double duration, double volume);
MATHANIM_API int ma_scene_render_audio(MaScene* scene, const char* path);

// ---- 输出 ----
/// 渲染整段动画（.mp4/.webm/.apng/.gif/.png 等，由扩展名决定）
MATHANIM_API int ma_scene_render(MaScene* scene, const char* path);
/// 渲染单帧 PNG；time < 0 表示最后一帧
MATHANIM_API int ma_scene_render_frame(MaScene* scene, const char* path, double time);

#ifdef __cplusplus
}  // extern "C"
#endif
