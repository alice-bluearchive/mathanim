// ---------------------------------------------------------------------------
// 阶段 4 验收示例：坐标系里的函数曲线生长动画
//
//   Axes + Graph(sin x) → 沿曲线逐渐画出
// ---------------------------------------------------------------------------
#include <cmath>
#include <filesystem>
#include <iostream>

#include <mathanim/mathanim.hpp>

int main(int argc, char** argv) {
    using namespace mathanim;

    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(960, 540, 60);

    auto axes = std::make_shared<Axes>(-3.0f, 3.0f, -2.0f, 2.0f, 8.5f, 5.0f);
    axes->add_axes_lines(WHITE, 0.035f);
    axes->add_ticks(1.0f, GREY, 0.09f);
    scene.add(axes);

    auto graph = std::make_shared<Graph>(Graph::from_function(
        *axes, [](double x) { return std::sin(x); }, 320, YELLOW, 0.045f));
    auto parabola = std::make_shared<Graph>(Graph::from_function(
        *axes, [](double x) { return 0.5 * x * x - 1.2; }, 240, CYAN, 0.035f));

    scene.play(Create(graph), 2.0)
        .play(Create(parabola), 1.6)
        .wait(0.5);

    const std::string apng = out_dir + "/function_graph.apng";
    const bool ok = scene.render(apng);
    const bool png_ok = scene.render_frame(out_dir + "/function_graph.png", -1.0);

    std::cout << "mathanim " << version() << "\n"
              << "  written  : " << apng << (ok ? "  [OK]" : "  [FAILED]") << "\n"
              << "  written  : " << out_dir << "/function_graph.png"
              << (png_ok ? "  [OK]" : "  [FAILED]") << "\n";

    return (ok && png_ok) ? 0 : 1;
}
