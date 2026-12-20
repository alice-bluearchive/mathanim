// ---------------------------------------------------------------------------
// 阶段 2 验收示例："圆变方"动画
//
//   圆 → 方形（Transform，点数自动重采样对齐）
//   方形 → 旋转 90°（Rotate）
//   整体淡出（FadeOut）
//
// 输出：output/circle_to_square.apng（库自带 APNG 编码，无需 ffmpeg）
//       output/circle_to_square.mp4  （若系统里有 ffmpeg）
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

#include <mathanim/mathanim.hpp>

int main(int argc, char** argv) {
    using namespace mathanim;

    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(960, 540, 60);

    auto circle = make_circle(1.5f).set_color(RED);
    auto square = make_square(2.4f).set_color(BLUE);

    scene.play(Create(circle), 1.0)
        .play(Transform(circle, square), 1.5)
        .play(Rotate(circle, static_cast<float>(PI / 2.0)), 1.0)
        .wait(0.3)
        .play(FadeOut(circle), 0.8);

    // APNG：库自带编码器，不需要任何外部程序
    const std::string apng = out_dir + "/circle_to_square.apng";
    const bool ok = scene.render(apng);

    std::cout << "mathanim " << version() << "\n"
              << "  duration : " << scene.duration() << " s\n"
              << "  frames   : " << static_cast<int>(std::ceil(scene.duration() * scene.fps()))
              << "\n"
              << "  written  : " << apng << (ok ? "  [OK]" : "  [FAILED]") << "\n";

    // MP4：需要外部 ffmpeg（用 MATHANIM_FFMPEG 指定路径）
    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = out_dir + "/circle_to_square.mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::cout << "  written  : " << mp4 << (ok_mp4 ? "  [OK]" : "  [FAILED]") << "\n";
    }

    return ok ? 0 : 1;
}
