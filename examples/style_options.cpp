// ---------------------------------------------------------------------------
// 风格选项：填充方式 / 文字样式 / 显示方式 都可以由用户自行选择
//
//   --fill    solid | translucent | wireframe | solidwireframe   Surface3D 填充方式
//   --text    serif | sans | math                              文字字体族（TextStyle）
//   --display dark | light | blueprint                         显示方式（Theme 配色）
//
// 用法：
//   style_options [输出目录] [--fill ...] [--text ...] [--display ...]
//   产物按选项命名：<输出目录>/style_<fill>_<text>_<display>.png（设了 MATHANIM_FFMPEG 再出 .mp4）
//
// 例：
//   style_options output --fill solidwireframe --text sans --display light
// ---------------------------------------------------------------------------

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include <mathanim/mathanim.hpp>

using namespace mathanim;

namespace {

struct Options {
    std::string out_dir = "output";
    SurfaceFillMode fill = SurfaceFillMode::Solid;
    FontFamily family = FontFamily::Serif;
    DisplayMode display = DisplayMode::Dark;
    std::string fill_key = "solid";
    std::string text_key = "serif";
    std::string display_key = "dark";
    bool help = false;
};

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void print_usage() {
    std::printf(
        "用法: style_options [输出目录] [选项]\n"
        "\n"
        "选项:\n"
        "  --fill <solid|translucent|wireframe|solidwireframe>  曲面填充方式\n"
        "  --text <serif|sans|math>                            文字字体族\n"
        "  --display <dark|light|blueprint>                    显示方式（主题配色）\n"
        "  --help                                              显示本说明\n"
        "\n"
        "默认: --fill solid --text serif --display dark\n"
        "产物: <输出目录>/style_<fill>_<text>_<display>.png（设了 MATHANIM_FFMPEG 再出 .mp4）\n");
}

/// 支持 "--opt value" 与 "--opt=value" 两种写法
bool take_value(int argc, char** argv, int& i, const std::string& arg, std::string& value) {
    const auto eq = arg.find('=');
    if (eq != std::string::npos) {
        value = arg.substr(eq + 1);
        return !value.empty();
    }
    if (i + 1 < argc) {
        value = argv[++i];
        return true;
    }
    return false;
}

bool parse_options(int argc, char** argv, Options& opt, std::string& error) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        const std::string name = (arg.rfind("--", 0) == 0 && arg.find('=') != std::string::npos)
                                     ? arg.substr(0, arg.find('='))
                                     : arg;
        if (name == "--help" || name == "-h") {
            opt.help = true;
            return true;
        }
        std::string value;
        if (name == "--fill") {
            if (!take_value(argc, argv, i, arg, value)) {
                error = "--fill 缺少取值";
                return false;
            }
            value = lower(value);
            if (value == "solid") {
                opt.fill = SurfaceFillMode::Solid;
            } else if (value == "translucent") {
                opt.fill = SurfaceFillMode::Translucent;
            } else if (value == "wireframe") {
                opt.fill = SurfaceFillMode::Wireframe;
            } else if (value == "solidwireframe" || value == "solid+wireframe") {
                opt.fill = SurfaceFillMode::SolidWireframe;
                value = "solidwireframe";
            } else {
                error = "--fill 不支持: " + value;
                return false;
            }
            opt.fill_key = value;
        } else if (name == "--text") {
            if (!take_value(argc, argv, i, arg, value)) {
                error = "--text 缺少取值";
                return false;
            }
            value = lower(value);
            if (value == "serif") {
                opt.family = FontFamily::Serif;
            } else if (value == "sans" || value == "sansserif") {
                opt.family = FontFamily::SansSerif;
                value = "sans";
            } else if (value == "math" || value == "italic") {
                opt.family = FontFamily::MathItalic;
                value = "math";
            } else {
                error = "--text 不支持: " + value;
                return false;
            }
            opt.text_key = value;
        } else if (name == "--display") {
            if (!take_value(argc, argv, i, arg, value)) {
                error = "--display 缺少取值";
                return false;
            }
            value = lower(value);
            if (value == "dark") {
                opt.display = DisplayMode::Dark;
            } else if (value == "light") {
                opt.display = DisplayMode::Light;
            } else if (value == "blueprint") {
                opt.display = DisplayMode::Blueprint;
            } else {
                error = "--display 不支持: " + value;
                return false;
            }
            opt.display_key = value;
        } else if (arg.rfind("--", 0) == 0) {
            error = "未知选项: " + arg;
            return false;
        } else {
            opt.out_dir = arg;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    std::string error;
    if (!parse_options(argc, argv, opt, error)) {
        std::fprintf(stderr, "style_options: %s\n\n", error.c_str());
        print_usage();
        return 2;
    }
    if (opt.help) {
        print_usage();
        return 0;
    }

    std::filesystem::create_directories(std::filesystem::u8path(opt.out_dir));

    Scene scene(1280, 720, 60);
    auto fonts = FontSet::load_default();
    if (auto cjk = Font::find_cjk_font()) fonts->set_fallback(cjk);

    // ---- 显示方式：主题配色 ----
    const Theme theme = Theme::for_mode(opt.display);
    scene.set_background(theme.background);

    // ---- 文字样式：字号 / 颜色 / 对齐 / 字体族 ----
    const TextStyle title_style =
        TextStyle::title(0.42f).with_color(theme.foreground).with_family(opt.family);
    const TextStyle status_style =
        TextStyle::heading(0.29f).with_color(theme.foreground).with_family(opt.family);
    const TextStyle label_style =
        TextStyle::body(0.30f).with_color(theme.foreground).with_family(opt.family);
    const TextStyle sample_style =
        TextStyle::body(0.25f).with_color(theme.foreground).with_family(opt.family);
    const TextStyle caption_style =
        TextStyle::caption(0.21f).with_color(theme.muted).with_family(opt.family);

    auto title = make_text("Surface Style 曲面风格", title_style, fonts);
    title.move_to(Vec2{0.0f, 3.18f});
    scene.add(title);

    auto status = make_text("fill: " + opt.fill_key + "  ·  text: " + opt.text_key +
                                "  ·  display: " + opt.display_key,
                            status_style, fonts);
    status.move_to(Vec2{0.0f, 2.70f});
    scene.add(status);

    // ---- 3D 曲面：按所选填充方式绘制 ----
    View3D view;
    view.yaw_deg = -48.0f;
    view.pitch_deg = 24.0f;
    view.distance = 8.5f;
    view.fov_deg = 36.0f;
    view.viewport = Vec2{12.0f, 7.0f};

    // 各填充方式在示例里的呈现：
    //   solid          纯实体面（不用网格线，靠光照表现出形体）
    //   translucent    半透明面 + 主题网格线
    //   wireframe      不给显式网格线 → 用面自身的明暗色画线（X 光）
    //   solidwireframe 实体面 + 主题网格线
    const float torus_edge_w =
        (opt.fill == SurfaceFillMode::Solid || opt.fill == SurfaceFillMode::Wireframe) ? 0.0f : 0.008f;
    const float ripple_edge_w =
        (opt.fill == SurfaceFillMode::Solid || opt.fill == SurfaceFillMode::Wireframe) ? 0.0f : 0.006f;

    auto torus = std::make_shared<Surface3D>(
        [](double u, double v) {
            const float R = 1.15f, r = 0.45f;
            const float cu = static_cast<float>(std::cos(u));
            const float su = static_cast<float>(std::sin(u));
            const float cv = static_cast<float>(std::cos(v));
            const float sv = static_cast<float>(std::sin(v));
            return Vec3{(R + r * cv) * cu, (R + r * cv) * su, r * sv};
        },
        0.0, 2.0 * PI, 36, 0.0, 2.0 * PI, 18, view, theme.accent, torus_edge_w, theme.edge,
        opt.fill);
    // 半透明时保留背面，才能透过近面看到远面（画家算法从远到近混合）
    torus->set_cull_backface(opt.fill != SurfaceFillMode::Translucent);
    torus->move_to(Vec2{-3.0f, -0.22f});
    scene.add(torus);

    auto ripple = std::make_shared<Surface3D>(
        [](double u, double v) {
            const double r = std::sqrt(u * u + v * v);
            const double s = (r < 1e-6) ? 1.0 : std::sin(3.6 * r) / (3.6 * r);
            const double z = 0.85 * s * std::exp(-0.10 * r * r);
            return Vec3{static_cast<float>(u), static_cast<float>(v), static_cast<float>(z)};
        },
        -1.65, 1.65, 28, -1.65, 1.65, 28, view, theme.secondary, ripple_edge_w, theme.edge,
        opt.fill);
    if (opt.fill == SurfaceFillMode::Translucent) ripple->set_fill_alpha(0.55f);
    ripple->move_to(Vec2{3.0f, -0.22f});
    scene.add(ripple);

    auto l1 = make_text("环面 Torus", label_style, fonts);
    l1.move_to(Vec2{-3.0f, -2.42f});
    scene.add(l1);
    auto l2 = make_text("波纹面 Ripple", label_style, fonts);
    l2.move_to(Vec2{3.0f, -2.42f});
    scene.add(l2);

    auto sample = make_text("Aa Bb Cc Dd Ee Ff Gg  0123456789  —  中文字形示例", sample_style, fonts);
    sample.move_to(Vec2{0.0f, -2.95f});
    scene.add(sample);

    auto foot = make_text("--fill solid/translucent/wireframe/solidwireframe  ·  --text serif/sans/math"
                          "  ·  --display dark/light/blueprint",
                          caption_style, fonts);
    foot.move_to(Vec2{0.0f, -3.34f});
    scene.add(foot);

    // ---- 动画 ----
    scene.play(Create(title, 0.6));
    scene.play_parallel(FadeIn(status, 0.45), FadeIn(sample, 0.45));
    scene.play_parallel(FadeIn(torus, 0.9), FadeIn(ripple, 0.9));
    scene.play_parallel(FadeIn(l1, 0.4), FadeIn(l2, 0.4), FadeIn(foot, 0.4));
    scene.wait(0.3);
    scene.play(Orbit({torus, ripple}, 132.0f, 30.0f, 3.6));
    scene.wait(0.9);

    // ---- 输出（文件名带上三个选择）----
    const std::string base =
        "style_" + opt.fill_key + "_" + opt.text_key + "_" + opt.display_key;
    const std::string png = opt.out_dir + "/" + base + ".png";
    const bool ok = scene.render_frame(png);
    std::printf("mathanim %s\n  fill     : %s\n  text     : %s\n  display  : %s\n"
                "  duration : %.2f s\n  frames   : %d\n  written  : %s%s\n",
                version(), opt.fill_key.c_str(), opt.text_key.c_str(), opt.display_key.c_str(),
                scene.duration(),
                static_cast<int>(std::ceil(scene.duration() * scene.fps())), png.c_str(),
                ok ? "  [OK]" : "  [FAILED]");

    if (std::getenv("MATHANIM_FFMPEG") != nullptr) {
        const std::string mp4 = opt.out_dir + "/" + base + ".mp4";
        const bool ok_mp4 = scene.render(mp4);
        std::printf("  written  : %s%s\n", mp4.c_str(), ok_mp4 ? "  [OK]" : "  [FAILED]");
    }

    return ok ? 0 : 1;
}
