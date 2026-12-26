// mathanim —— 本轮新增能力综合演示
//
// 内容：三次 Bézier VMobject 圆 → 方（Transform）、StreamLines 流线、
//       分屏视口（独立相机）、正弦配音、GIF / 透明 APNG 导出。
//
// 用法：
//   ./build/new_features.exe output               # 输出 output/new_features.apng + .gif
//   ./build/new_features.exe output a.mp4         # 输出 MP4（含音频，需要 ffmpeg）
#include <cstdlib>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = argc > 1 ? argv[1] : "output";
    const std::string main_out = argc > 2 ? argv[2] : (out_dir + "/new_features.apng");
    // 第三个参数为时间 T 时只渲染单帧 PNG：./new_features output out.apng 1.5 [frame.png]

    Scene scene(960, 540, 30);

    // ---- 左半区：Bézier 圆 → 方 ----
    auto circle = make_bezier_circle(1.15f, 4);
    circle->set_color(BLUE);
    circle->set_stroke(BLUE, 0.055f);
    circle->move_to(Vec2{-2.4f, 0.6f});
    auto square = make_square(2.0f);
    square->set_color(YELLOW);
    square->set_stroke(YELLOW, 0.055f);
    square->move_to(Vec2{-2.4f, 0.6f});

    // ---- 右半区：旋转向量场的流线 ----
    auto axes = std::make_shared<Axes>(-2.3f, 2.3f, -1.8f, 1.8f, 4.6f, 3.6f);
    axes->add_grid(0.8f, DARK_GREY, 0.01f).add_axes_lines(GREY, 0.016f);
    axes->move_to(Vec2{2.3f, 0.3f});
    auto flow = make_stream_lines(*axes, [](double x, double y) { return Vec2{static_cast<float>(-y), static_cast<float>(x)}; },
                                  9, 9, 140, 0.04, CYAN, 0.028f, true, YELLOW);
    flow->move_to(axes->position());

    scene.add(circle, flow, axes);
    scene.play(Create(circle, 1.1));
    scene.play(Transform(circle, square, 1.2));
    // 循环播放一次位移动画：从流线旁滑过
    scene.play(Shift(circle, Vec2{0.0f, 0.0f}, 0.6));

    // ---- 分屏：右下角小视口只画一个放大的流线局部 ----
    auto lens = make_stream_lines(*axes, [](double x, double y) { return Vec2{static_cast<float>(-y), static_cast<float>(x)}; },
                                  7, 7, 90, 0.05, ORANGE, 0.06f, false, ORANGE);
    lens->move_to(Vec2{0.0f, 0.0f});
    auto lens_cam = std::make_shared<Camera>();
    lens_cam->move_to(Vec2{0.0f, 0.0f});
    lens_cam->scale_to(2.0f);   // 2 倍放大
    scene.add_viewport(632, 330, 300, 190, lens_cam, {lens}, Color::hex(0x101828), WHITE, 2.0f);

    // ---- 音频：440 Hz 正弦 + 660 Hz 短提示音 ----
    scene.add_sine_wave(440.0, 0.0, 2.4, 0.35, 0);
    scene.add_sine_wave(660.0, 0.9, 0.5, 0.25, 0);

    if (argc > 3) return scene.render_frame(argc > 4 ? argv[4] : (out_dir + "/new_features.png"),
                                             std::atof(argv[3]))
                        ? 0
                        : 1;
    bool ok = scene.render(main_out);
    if (main_out.size() >= 4 && main_out.substr(main_out.size() - 4) != ".gif")
        ok = scene.render(out_dir + "/new_features.gif") && ok;
    return ok ? 0 : 1;
}
