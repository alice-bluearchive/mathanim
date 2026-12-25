// ---------------------------------------------------------------------------
// 场景级 3D 相机 · Label3D 自动跟随 · 通用深度排序与雾化
//
//   * ThreeDScene + set_camera_orientation / move_camera：相机是场景状态，
//     所有 3D 对象共享一个视角，一次转动全部跟着转
//   * Label3D：标签绑定到立方体顶点，move_camera / Orbit 期间自动重投影
//     （不需要把标签列进 Orbit 的 targets）
//   * 深度排序：SpaceCurve 穿过立方体，曲线段与立方体面按深度全局排序，
//     前半段在立方体前面、后半段被立方体挡住
//   * 深度雾化：set_fog(near, far, strength) 远处颜色向背景插值、线宽变细
//
// 运行：scene3d [-ql|-qm|-qh] [-o out.apng|out.mp4|out.png] [-s] [--time T]
// 默认输出 output/scene3d.apng
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const RenderConfig cfg = parse_cli(argc, argv);
    const std::string out = cfg.output.empty() ? "output/scene3d.apng" : cfg.output;
    double still_time = -1.0;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--time") still_time = std::atof(argv[i + 1]);
    }
    {
        const std::filesystem::path p = std::filesystem::u8path(out);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
    }

    ThreeDScene scene(cfg.width, cfg.height, cfg.fps);
    const auto fonts = FontSet::load_default();

    // 场景级 3D 相机：一次设定，之后加入的对象全部自动采用
    View3D view;
    view.yaw_deg = 30.0f;
    view.pitch_deg = 22.0f;
    view.distance = 10.5f;
    view.viewport = Vec2{9.0f, 5.2f};
    scene.set_camera_orientation(view);
    scene.set_fog(9.7f, 12.3f, 0.85f);

    auto title = make_text("ThreeDScene - shared camera, Label3D follow, depth sort + fog",
                           TextStyle::heading().with_family(FontFamily::SansSerif), fonts);
    title.move_to(Vec2{0.0f, 3.05f});

    // ---- 左：立方体 + 穿过它的空间曲线（逐段深度排序） ----
    const Vec2 left{-3.6f, 0.15f};
    auto cube = make_cube(Vec3{0.0f, 0.0f, 0.0f}, 1.8f, view, BLUE, 0.014f);
    cube->set_ambient(0.5f).set_light(Vec3{0.5f, -0.7f, 0.7f});
    cube->move_to(left);

    auto line = std::make_shared<SpaceCurve>(
        [](double t) {
            return Vec3{static_cast<float>(t), 0.35f * static_cast<float>(std::sin(3.0 * t)),
                        0.35f * static_cast<float>(std::cos(3.0 * t))};
        },
        -2.3, 2.3, 92, view, YELLOW, 0.05f);
    line->move_to(left);

    // Label3D：锚在立方体顶点，偏移跟立方体屏幕位置一致
    auto label_a = make_label3d("A", Vec3{0.9f, 0.9f, 0.9f}, view, WHITE, 0.36f);
    label_a->set_offset(left + Vec2{0.24f, -0.10f});
    auto label_o = make_label3d("O", Vec3{-0.9f, -0.9f, -0.9f}, view, GREY, 0.32f);
    label_o->set_offset(left + Vec2{-0.26f, 0.12f});
    auto label_line = make_label3d("SpaceCurve", Vec3{0.0f, 0.0f, 0.0f}, view, YELLOW, 0.30f);
    label_line->set_offset(left + Vec2{0.0f, -1.72f});

    // ---- 右：球面 + 半透明同心球（雾化下远者的颜色向背景衰减） ----
    const Vec2 right{3.7f, 0.15f};
    auto sphere = make_sphere(Vec3{0.0f, 0.0f, 0.0f}, 1.35f, view, RED, 28, 18);
    sphere->set_ambient(0.5f).set_light(Vec3{0.5f, -0.7f, 0.7f});
    sphere->move_to(right);
    auto label_s = make_label3d("Sphere3D", Vec3{0.0f, 0.0f, 1.35f}, view, WHITE, 0.32f);
    label_s->set_offset(right + Vec2{0.0f, 0.30f});

    scene.add(title, cube, line, label_a, label_o, label_line, sphere, label_s);

    scene.play(FadeIn(title, 0.5), FadeIn(cube, 0.7), Create(line, 1.2), FadeIn(sphere, 0.7));
    // 标签是独立对象：用 FadeIn 显示（它们不在 Orbit 目标里也会跟随相机）
    scene.play(FadeIn(label_a, 0.4), FadeIn(label_o, 0.4), FadeIn(label_line, 0.4),
               FadeIn(label_s, 0.4));
    scene.wait(0.3);
    // 场景级相机动画：一次转动，立方体/曲线/球面/全部标签一起跟随
    scene.move_camera(-55.0f, 34.0f, 2.8);
    scene.wait(0.3);
    scene.move_camera(30.0f, 22.0f, 1.6);
    scene.wait(0.2);
    scene.play_parallel(FadeOut(title), FadeOut(cube), FadeOut(line), FadeOut(label_a),
                        FadeOut(label_o), FadeOut(label_line), FadeOut(sphere), FadeOut(label_s));

    const bool static_frame = cfg.save_last_frame || still_time >= 0.0;
    const bool ok = static_frame ? scene.render_frame(out, still_time) : scene.render(out);
    return ok ? 0 : 1;
}
