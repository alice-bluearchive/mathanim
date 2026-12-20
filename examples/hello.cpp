// ---------------------------------------------------------------------------
// 阶段 0 验收示例：外部程序链接 mathanim，创建 Scene 并渲染一帧 PNG。
//
// 这个文件同时是"使用者视角"的样板：
//   #include <mathanim/mathanim.hpp>
//   using namespace mathanim;
//
// 编译（静态库方式，发布最简单）：
//   g++ hello.cpp -I<prefix>/include -L<prefix>/lib -l:libmathanim.a -o hello
// 编译（动态库方式，运行时需要能找到 mathanim.dll / libmathanim.so）：
//   g++ hello.cpp -I<prefix>/include -L<prefix>/lib -lmathanim -o hello
// ---------------------------------------------------------------------------
#include <filesystem>
#include <iostream>

#include <mathanim/mathanim.hpp>

int main(int argc, char** argv) {
    using namespace mathanim;

    const std::string out_dir = (argc > 1) ? argv[1] : "output";
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    Scene scene(640, 360, 30);

    auto circle = make_circle(1.2f).set_color(RED);
    auto square = make_square(1.6f).set_color(BLUE).shift(Vec2{2.4f, 0.0f});

    scene.play(Create(circle), 1.0).play(Create(square), 1.0).wait(0.5);

    const std::string png = out_dir + "/hello.png";
    const bool ok = scene.render_frame(png, -1.0);

    std::cout << "mathanim " << version() << "\n"
              << "  objects   : " << scene.objects().size() << "\n"
              << "  duration  : " << scene.duration() << " s\n"
              << "  frame rate: " << scene.fps() << " fps\n"
              << "  written   : " << png << (ok ? "  [OK]" : "  [FAILED]") << "\n";

    return ok ? 0 : 1;
}
