// ---------------------------------------------------------------------------
// 3D 曲面：按深度排序的面填充 + Surface3D
//
//   * Surface3D：参数曲面 f(u,v) → Vec3 采样成 nu × nv 个四边形面；
//     每个面是 2D 填充子对象，children 按相机深度从远到近排列（画家算法），
//     近处的面后画自然盖住远处的面 —— 复用现有光栅化，不需要深度缓冲
//   * 光照：基色 × Lambert 漫反射（ambient + (1-ambient)·max(0, n·L)）
//   * 背面剔除：环面只画法向 (∂u × ∂v) 朝向相机的面
//   * Orbit：一次旋转两个曲面的视角 180°
//
// 运行：
//   surface3d [输出目录]        默认输出到 output/
//   产出 output/surface3d.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/surface3d.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    auto title = make_math_text("\\text{3D 曲面：深度排序填充 + Lambert 光照}", 0.42f, fonts)
                     .set_color(WHITE);
    title.move_to(Vec2{0.0f, 3.22f});
    scene.add(title);

    // 3D 视角：相机在 yaw=-48° 方向、抬高 24° 俯视；投影框 12 × 7（本地世界单位）
    View3D view;
    view.yaw_deg = -48.0f;
    view.pitch_deg = 24.0f;
    view.distance = 8.5f;
    view.fov_deg = 36.0f;
    view.viewport = Vec2{12.0f, 7.0f};

    // 环面：闭合曲面，参数方向让 (∂u × ∂v) 朝外 → 打开背面剔除只画正面
    auto torus = std::make_shared<Surface3D>(
        [](double u, double v) {
            const float R = 1.15f, r = 0.45f;
            const float cu = static_cast<float>(std::cos(u));
            const float su = static_cast<float>(std::sin(u));
            const float cv = static_cast<float>(std::cos(v));
            const float sv = static_cast<float>(std::sin(v));
            return Vec3{(R + r * cv) * cu, (R + r * cv) * su, r * sv};
        },
        0.0, 2.0 * PI, 36, 0.0, 2.0 * PI, 18, view, Color::hex(0x5b8def), 0.008f,
        Color{1.0f, 1.0f, 1.0f, 0.22f});
    torus->set_cull_backface(true);
    torus->move_to(Vec2{-3.0f, -0.35f});
    scene.add(torus);

    // 波纹面（sombrero）：开放曲面，双面绘制，背面法向翻向相机后照样受光
    auto ripple = std::make_shared<Surface3D>(
        [](double u, double v) {
            const double r = std::sqrt(u * u + v * v);
            const double s = (r < 1e-6) ? 1.0 : std::sin(3.6 * r) / (3.6 * r);
            const double z = 0.85 * s * std::exp(-0.10 * r * r);
            return Vec3{static_cast<float>(u), static_cast<float>(v), static_cast<float>(z)};
        },
        -1.65, 1.65, 28, -1.65, 1.65, 28, view, Color::hex(0xf2a541), 0.006f,
        Color{1.0f, 1.0f, 1.0f, 0.16f});
    ripple->move_to(Vec2{3.0f, -0.35f});
    scene.add(ripple);

    auto l1 = make_math_text("\\text{环面：背面剔除 + 深度排序}", 0.32f, fonts).set_color(WHITE);
    l1.move_to(Vec2{-3.0f, -2.55f});
    scene.add(l1);
    auto l2 = make_math_text("\\text{波纹面：双面光照 + 深度排序}", 0.32f, fonts).set_color(WHITE);
    l2.move_to(Vec2{3.0f, -2.55f});
    scene.add(l2);
    auto foot = make_math_text("\\text{画家算法：所有面按相机深度从远到近依次填充}", 0.26f, fonts)
                    .set_color(GREY);
    foot.move_to(Vec2{0.0f, -3.18f});
    scene.add(foot);

    // ---- 动画 ----
    scene.play(Create(title, 0.6));
    scene.play_parallel(FadeIn(torus, 1.0), FadeIn(ripple, 1.0));
    scene.play_parallel(FadeIn(l1, 0.4), FadeIn(l2, 0.4), FadeIn(foot, 0.5));
    scene.wait(0.3);
    // 视角绕到背面：yaw -48° → 132°，俯角略抬到 30°
    scene.play(Orbit({torus, ripple}, 132.0f, 30.0f, 4.6));
    scene.wait(1.2);

    // ---- 输出 ----
    const std::string png = out_dir + "/surface3d.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n"
                "  torus    : %zu faces (%zu visible, backface culled)\n"
                "  ripple   : %zu faces (%zu visible, double-sided)\n"
                "  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())),
                torus->face_count(), torus->visible_face_count(),
                ripple->face_count(), ripple->visible_face_count(), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/surface3d.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
