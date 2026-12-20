// 下游验证程序：确认 find_package 之后静态/动态两种链接方式都能用，
// 并且文字排版（自带 TrueType 解析器）在运行时能找到字体。
#include <mathanim/mathanim.hpp>

#include <cstdio>
#include <filesystem>

using namespace mathanim;

int main(int argc, char** argv) {
    const std::string out_dir = (argc > 1) ? argv[1] : ".";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    std::printf("mathanim version: %s\n", version());

    auto fonts = FontSet::load_default();
    if (!fonts || !fonts->main()) {
        std::printf("[FAIL] 字体加载失败\n");
        return 1;
    }
    std::printf("main font family: %s, upem=%.0f\n", fonts->main()->family().c_str(),
                fonts->main()->units_per_em());

    Scene scene(640, 360, 60);
    auto t = make_math_text("\\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}", 0.6f).set_color(WHITE);
    t.move_to(Vec2{0.0f, 0.0f});
    scene.add(t);

    auto label = make_text("downstream ok", 0.3f).set_color(GREY);
    label.move_to(Vec2{0.0f, -1.2f});
    scene.add(label);

    scene.play(Create(t), 0.5).play(Create(label), 0.3);

    const std::string png = out_dir + "/downstream.png";
    if (!scene.render_frame(png)) {
        std::printf("[FAIL] 渲染失败\n");
        return 1;
    }
    const auto sz = std::filesystem::file_size(std::filesystem::u8path(png));
    std::printf("[OK] %s (%lld bytes)\n", png.c_str(), static_cast<long long>(sz));
    return sz > 1000 ? 0 : 1;
}
