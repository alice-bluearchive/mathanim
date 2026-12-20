// ---------------------------------------------------------------------------
// 3D 准备阶段：投影坐标系 + 空间曲线 + 环绕视角
//
//   * View3D：3D 相机（绕 target 的 yaw / pitch / distance / fov）透视投影到 2D
//   * Axes3D：x/y/z 三根彩色轴 + xy 平面网格（2D 子对象，可单独 Create）
//   * SpaceCurve：3D 参数曲线（螺旋线 + 波浪圆），投影后仍是 PathMobject，可 Create 生长
//   * Orbit：一次驱动所有绑定同一视角的对象绕转，画面平滑转一圈
//
// 运行：
//   space3d [输出目录]        默认输出到 output/
//   产出 output/space3d.png（最后一帧）
//   设了 MATHANIM_FFMPEG 时再产出 output/space3d.mp4
// ---------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    auto title = make_math_text("\\text{3D 准备：投影坐标系与空间曲线}", 0.40f, fonts)
                     .set_color(WHITE);
    title.move_to(Vec2{0.0f, 3.25f});
    scene.add(title);

    // 3D 视角：相机在 yaw=-52° 方向、抬高 24° 俯视；投影框 9.4 × 5.6（本地世界单位）
    View3D view;
    view.yaw_deg = -52.0f;
    view.pitch_deg = 24.0f;
    view.distance = 8.0f;
    view.fov_deg = 36.0f;
    view.viewport = Vec2{12.0f, 7.0f};

    const Vec2 center{0.0f, -0.40f};

    // 3D 坐标轴 + xy 平面网格
    auto axes = std::make_shared<Axes3D>(view, 2.3f, 4, 0.5f);
    axes->move_to(center);
    scene.add(axes);

    // 螺旋线：两圈，半径 1.55，z 从 -1.4 升到 1.4
    auto helix = std::make_shared<SpaceCurve>(
        [](double t) {
            return Vec3{1.55f * static_cast<float>(std::cos(t)),
                        1.55f * static_cast<float>(std::sin(t)),
                        -1.4f + 0.2228f * static_cast<float>(t)};
        },
        0.0, 4.0 * PI, 280, view, CYAN, 0.042f);
    helix->move_to(center);
    scene.add(helix);

    // 波浪圆：半径 2.0，z 随 2t 起伏
    auto wave = std::make_shared<SpaceCurve>(
        [](double t) {
            return Vec3{2.0f * static_cast<float>(std::cos(t)),
                        2.0f * static_cast<float>(std::sin(t)),
                        0.75f * static_cast<float>(std::sin(2.0 * t))};
        },
        0.0, 2.0 * PI, 160, view, YELLOW, 0.036f);
    wave->move_to(center);
    scene.add(wave);

    // ---- 动画 ----
    scene.play(Create(title, 0.6));
    scene.play(FadeIn(axes, 0.9));
    scene.play(Create(helix, 2.0));
    scene.play(Create(wave, 1.4));
    scene.wait(0.3);
    // 视角绕一圈：yaw -52° → 163°，同时俯角略抬到 30°
    scene.play(Orbit({axes, helix, wave}, 163.0f, 30.0f), 4.2);
    scene.wait(1.0);

    // ---- 输出 ----
    const std::string png = out_dir + "/space3d.png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/space3d.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
