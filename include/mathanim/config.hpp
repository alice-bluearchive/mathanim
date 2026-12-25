#pragma once

#include <cstdlib>
#include <string>

// ---------------------------------------------------------------------------
// 渲染配置与命令行参数（Manim 风格的 -ql / -qm / -qh / -qk / -p / -s / -o）
//
// 纯 header-only，不依赖 Scene；用法：
//
//   int main(int argc, char** argv) {
//       auto cfg = mathanim::parse_cli(argc, argv);
//       mathanim::Scene scene(cfg.width, cfg.height, cfg.fps);
//       ...
//       scene.render(cfg.output.empty() ? "out.mp4" : cfg.output);
//   }
//
// 预设（与 Manim 一致的档位命名，数值按 16:9 取整）：
//   -ql  854 × 480  15 fps   （low）
//   -qm 1280 × 720  30 fps   （medium，默认）
//   -qh 1920 × 1080 60 fps   （high）
//   -qk 3840 × 2160 60 fps   （4K）
// 其它开关：
//   -p / --preview    渲染后标记需要预览（库只记录标志，由调用方决定怎么打开）
//   -s / --save_last_frame  只输出最后一帧（调用方用 cfg.save_last_frame 选 render_frame）
//   -o / --output PATH      输出路径
//   --fps N                 直接覆盖帧率
//   --resolution WxH        直接覆盖分辨率（如 1920x1080）
// 无法识别的参数原样忽略，方便调用方叠加自己的业务参数。
// ---------------------------------------------------------------------------
namespace mathanim {

struct RenderConfig {
    int width{1280};
    int height{720};
    int fps{30};
    std::string quality{"-qm"};
    std::string output;
    bool preview{false};
    bool save_last_frame{false};

    /// 按档位设置分辨率与帧率；未知档位返回 false 且不修改
    bool set_quality(const std::string& q) {
        if (q == "-ql") {
            width = 854;
            height = 480;
            fps = 15;
        } else if (q == "-qm") {
            width = 1280;
            height = 720;
            fps = 30;
        } else if (q == "-qh") {
            width = 1920;
            height = 1080;
            fps = 60;
        } else if (q == "-qk") {
            width = 3840;
            height = 2160;
            fps = 60;
        } else {
            return false;
        }
        quality = q;
        return true;
    }
};

namespace detail {

inline bool parse_int(const char* s, int& out) {
    if (!s || !*s) return false;
    char* end = nullptr;
    const long v = std::strtol(s, &end, 10);
    if (end == s || *end != '\0' || v <= 0 || v > 100000) return false;
    out = static_cast<int>(v);
    return true;
}

}  // namespace detail

/// 解析 Manim 风格命令行参数；识别不了的参数跳过
inline RenderConfig parse_cli(int argc, char** argv) {
    RenderConfig cfg;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i] ? argv[i] : "";
        if (a == "-ql" || a == "-qm" || a == "-qh" || a == "-qk") {
            cfg.set_quality(a);
        } else if (a == "-p" || a == "--preview") {
            cfg.preview = true;
        } else if (a == "-s" || a == "--save_last_frame") {
            cfg.save_last_frame = true;
        } else if ((a == "-o" || a == "--output") && i + 1 < argc) {
            cfg.output = argv[++i];
        } else if (a == "--fps" && i + 1 < argc) {
            int f = 0;
            if (detail::parse_int(argv[++i], f)) cfg.fps = f;
        } else if (a == "--resolution" && i + 1 < argc) {
            const std::string r = argv[++i];
            const std::size_t x = r.find_first_of("xX");
            if (x != std::string::npos) {
                int w = 0, h = 0;
                if (detail::parse_int(r.substr(0, x).c_str(), w) &&
                    detail::parse_int(r.substr(x + 1).c_str(), h)) {
                    cfg.width = w;
                    cfg.height = h;
                }
            }
        } else if (!a.empty() && a[0] != '-') {
            // 位置参数（如场景名）忽略
        }
    }
    return cfg;
}

}  // namespace mathanim
