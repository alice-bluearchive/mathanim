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

// ---- 图像 / SVG / 流线 / 分屏视口 ----
/// 添加 PNG/JPG 等位图（自研 PNG 解码；width <= 0 用图片原生尺寸）
MATHANIM_API int ma_scene_add_image(MaScene* scene, const char* path, float x, float y,
                                    float width);
/// 添加 SVG 矢量图（height <= 0 按 2.0 世界单位）
MATHANIM_API int ma_scene_add_svg(MaScene* scene, const char* path, float x, float y,
                                  float height);
/// 添加流线：线性向量场 F(x,y) = (a*x + b*y, c*x + d*y)，在 [x_min,x_max]×[y_min,y_max] 上积分
/// （旋转场 = (0,-1,1,0)，径向场 = (1,0,0,1)）。返回 id。
MATHANIM_API int ma_scene_add_stream_lines(MaScene* scene, float x_min, float x_max, float y_min,
                                           float y_max, float axes_width, float axes_height,
                                           double a, double b, double c, double d, int x_seeds,
                                           int y_seeds, double max_steps, double step_size,
                                           float r, float g, float bl, float al, float width,
                                           int color_by_magnitude, float hr, float hg, float hb,
                                           float ha);
/// 添加分屏视口：像素矩形 (x,y,width,height) + 独立相机 (cam_x, cam_y, cam_world_width) +
/// 对象 id 列表（可为 NULL）；成功返回 1
MATHANIM_API int ma_scene_add_viewport(MaScene* scene, int x, int y, int width, int height,
                                       float cam_x, float cam_y, float cam_world_width,
                                       const int* object_ids, int object_count, float bg_r,
                                       float bg_g, float bg_b, float bg_a, float border_r,
                                       float border_g, float border_b, float border_a,
                                       float border_width);
/// 清空全部分屏视口
MATHANIM_API int ma_scene_clear_viewports(MaScene* scene);

// ---- 3D ----
/// 3D 相机视角（球坐标：相机在 target 的 (cos yaw, sin yaw) 方向，z 向上）
typedef struct MaView3D {
    float target[3];   ///< 视线目标点
    float yaw_deg;     ///< 方位角
    float pitch_deg;   ///< 仰角（>0 俯视，±85°）
    float distance;    ///< 相机到 target 的距离
    float fov_deg;     ///< 垂直视场角
    float viewport[2]; ///< 2D 投影框宽高（世界单位）
} MaView3D;

/// Python/C 侧参数化函数回调：曲线 f(t) → xyz；回调必须长期有效（渲染期间会再次调用）
typedef void (*MaCurve3dFn)(double t, float out_xyz[3]);
/// 曲面 f(u, v) → xyz；同上，回调必须长期有效
typedef void (*MaSurfaceFn)(double u, double v, float out_xyz[3]);

/// 设置场景级 3D 视角（作用于所有已加入的 3D 对象与之后新加入的 3D 对象）
MATHANIM_API int ma_scene_set_view3d(MaScene* scene, const MaView3D* view);
/// 3D 坐标系（可选 xy 网格；三轴 x红 y绿 z蓝）
MATHANIM_API int ma_scene_add_axes3d(MaScene* scene, const MaView3D* view, float length,
                                     int grid_n, float grid_step, float r, float g, float b,
                                     float a);
/// 3D 参数曲线（samples 个采样点的折线）
MATHANIM_API int ma_scene_add_space_curve(MaScene* scene, MaCurve3dFn f, double t0, double t1,
                                          int samples, const MaView3D* view, float r, float g,
                                          float b, float a, float width);
/// 3D 参数曲面（nu × nv 面）；fill_mode: 0 实体 1 半透明 2 线框 3 实体+网格线；
/// shading: Lambert 光照开关；cull_backface: 背面剔除开关（闭合曲面用）
MATHANIM_API int ma_scene_add_surface3d(MaScene* scene, MaSurfaceFn f, double u0, double u1,
                                        int nu, double v0, double v1, int nv,
                                        const MaView3D* view, float r, float g, float b, float a,
                                        float edge_width, float er, float eg, float eb, float ea,
                                        int fill_mode, int shading, int cull_backface);
/// 凸多面体：verts 为 3*n_verts 个坐标；faces 按 offsets 编码（长度 n_faces+1，
/// face[i] = faces_flat[offsets[i] .. offsets[i+1]-1]，顶点下标沿多边形外围排列）
MATHANIM_API int ma_scene_add_polyhedron3d(MaScene* scene, const float* verts, int n_verts,
                                           const int* faces_flat, const int* offsets, int n_faces,
                                           const MaView3D* view, float r, float g, float b,
                                           float a, float edge_width, float er, float eg,
                                           float eb, float ea);
/// 3D 箭头（直线 + 四翼箭头头部）
MATHANIM_API int ma_scene_add_arrow3d(MaScene* scene, float x1, float y1, float z1, float x2,
                                      float y2, float z2, const MaView3D* view, float r, float g,
                                      float b, float a, float width);
/// 3D 文字标签（贴在 3D 锚点投影位置，随视角自动重投影）
MATHANIM_API int ma_scene_add_label3d(MaScene* scene, const char* text, float x, float y, float z,
                                      const MaView3D* view, float r, float g, float b, float a,
                                      float font_size);
/// 球面（经纬参数化 + Lambert 光照）
MATHANIM_API int ma_scene_add_sphere(MaScene* scene, float cx, float cy, float cz, float radius,
                                     const MaView3D* view, float r, float g, float b, float a,
                                     int nu, int nv, float edge_width);
/// 环绕视角动画：把列出的对象一起从当前 (yaw, pitch) 转到目标角度
MATHANIM_API int ma_scene_play_orbit(MaScene* scene, const int* object_ids, int object_count,
                                     float to_yaw_deg, float to_pitch_deg, double duration);

/// 3D 逐像素深度缓冲开关（相交几何 / 透明面的精确遮挡）
MATHANIM_API int ma_scene_set_depth_buffer(MaScene* scene, int on);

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
