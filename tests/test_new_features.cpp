// ---------------------------------------------------------------------------
// 本轮新增能力测试：Bezier/VMobject、PNG 解码、ImageMobject、SVG、
// StreamLines、音频、分屏视口、GIF/透明通道/断点续渲、LaTeX 扩展与编号
// ---------------------------------------------------------------------------
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <mathanim/mathanim.hpp>

#include "test_util.hpp"

using namespace mathanim;

namespace {

const std::string kTmp = "tmp";

void ensure_tmp() {
    std::error_code ec;
    std::filesystem::create_directories(kTmp, ec);
}

bool starts_with(const std::string& s, const char* prefix) {
    const std::size_t n = std::char_traits<char>::length(prefix);
    return s.size() >= n && s.compare(0, n, prefix) == 0;
}

std::vector<std::uint8_t> read_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const std::streamoff sz = in.tellg();
    if (sz <= 0) return {};
    in.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> data(static_cast<std::size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
        return {};
    return data;
}

bool contains_ascii(const std::vector<std::uint8_t>& bytes, const char* needle) {
    const std::size_t n = std::char_traits<char>::length(needle);
    if (n == 0 || bytes.size() < n) return false;
    return std::search(bytes.begin(), bytes.end(), needle, needle + n) != bytes.end();
}

const std::uint8_t* pixel_at(const Canvas& c, int x, int y) {
    if (x < 0 || y < 0 || x >= c.width() || y >= c.height()) return nullptr;
    return &c.pixels()[(static_cast<std::size_t>(y) * c.width() + x) * 4];
}

// ---------------------------------------------------------------------------
// P1-2 Bezier / VMobject
// ---------------------------------------------------------------------------
void test_bezier() {
    std::printf("[bezier]\n");
    constexpr float kPi = 3.14159265358979323846f;

    auto arc = make_bezier_arc(1.0f, 0.0f, kPi * 0.5f, 2);
    CHECK(arc && arc->is_bezier());
    CHECK(arc->beziers().size() == 2);
    CHECK(!arc->is_closed());
    CHECK(!arc->points().empty());
    CHECK_NEAR(arc->points().front().x, 1.0, 1e-4);
    CHECK_NEAR(arc->points().front().y, 0.0, 1e-4);
    CHECK_NEAR(arc->points().back().x, 0.0, 1e-4);
    CHECK_NEAR(arc->points().back().y, 1.0, 1e-4);
    for (const Vec2& p : arc->points()) {
        CHECK_NEAR(std::sqrt(p.x * p.x + p.y * p.y), 1.0, 0.02);
    }

    // 4 段 Bézier 圆：几何中心在原点，半径精确，闭合且首尾不重复存点
    auto circle_h = make_bezier_circle(2.0f, 4);
    auto circle = std::dynamic_pointer_cast<VMobject>(MobjectPtr(circle_h));
    CHECK(circle && circle->is_bezier());
    CHECK(circle->beziers().size() == 4);
    CHECK(circle->is_closed());
    CHECK(circle->points().size() >= 16);
    for (const Vec2& p : circle->points()) {
        CHECK_NEAR(std::sqrt(p.x * p.x + p.y * p.y), 2.0, 0.03);
    }
    CHECK((circle->points().front() - circle->points().back()).length() > 1e-3);

    // 椭圆 + 克隆
    auto ellipse = make_bezier_ellipse(2.0f, 1.0f, 4);
    float lo_x = 1e9f, hi_x = -1e9f, lo_y = 1e9f, hi_y = -1e9f;
    for (const Vec2& p : ellipse->points()) {
        lo_x = std::min(lo_x, p.x);
        hi_x = std::max(hi_x, p.x);
        lo_y = std::min(lo_y, p.y);
        hi_y = std::max(hi_y, p.y);
    }
    CHECK_NEAR(hi_x - lo_x, 4.0, 0.06);
    CHECK_NEAR(hi_y - lo_y, 2.0, 0.06);
    auto ellipse_clone = ellipse->clone();
    auto* ec = dynamic_cast<VMobject*>(ellipse_clone.get());
    CHECK(ec && ec->beziers().size() == 4 && ec->is_closed());

    // 同段数 Bézier 形变：逐控制点插值（不是按折线重采样）
    auto a = make_bezier_ellipse(1.0f, 1.0f, 4);
    auto b = make_bezier_ellipse(2.0f, 1.0f, 4);
    a->blend(*a, *b, 0.5f);
    lo_x = 1e9f; hi_x = -1e9f;
    for (const Vec2& p : a->points()) {
        lo_x = std::min(lo_x, p.x);
        hi_x = std::max(hi_x, p.x);
    }
    CHECK_NEAR(hi_x - lo_x, 3.0, 0.06);
    CHECK_NEAR(a->beziers()[0].p0.x, 1.5f, 1e-4);
    auto a_clone = a->clone();
    auto* ac = dynamic_cast<VMobject*>(a_clone.get());
    CHECK(ac && ac->beziers().size() == 4);
    a->copy_state_from(*b);
    CHECK_NEAR(a->beziers()[0].p0.x, 2.0f, 1e-4);

    // 容差越小点越多
    auto coarse = make_bezier_ellipse(2.0f, 2.0f, 4);
    const std::size_t n_coarse = coarse->points().size();
    coarse->set_flatness_tolerance(0.0002f);
    CHECK(coarse->points().size() >= n_coarse);

    // CubicBezier 基础运算
    CubicBezier cb{Vec2{0, 0}, Vec2{1, 2}, Vec2{2, 2}, Vec2{3, 0}};
    CHECK_NEAR(cb.evaluate(0.0f).x, 0.0, 1e-6);
    CHECK_NEAR(cb.evaluate(1.0f).x, 3.0, 1e-6);
    CHECK_NEAR(cb.evaluate(0.5f).x, 1.5, 1e-6);
    CHECK_NEAR(cb.evaluate(0.5f).y, 1.5, 1e-6);
    CubicBezier left, right;
    cb.split(0.5f, left, right);
    CHECK_NEAR(left.p3.x, right.p0.x, 1e-6);
    CHECK_NEAR((left.p3 - cb.evaluate(0.5f)).length(), 0.0, 1e-6);
    CubicBezier sub = cb.subsegment(0.25f, 0.75f);
    CHECK_NEAR((sub.evaluate(0.0f) - cb.evaluate(0.25f)).length(), 0.0, 1e-5);
    CHECK_NEAR((sub.evaluate(1.0f) - cb.evaluate(0.75f)).length(), 0.0, 1e-5);

    // 渲染一帧确认 VMobject 走的是 PathMobject 描边路径
    Scene scene(160, 160, 30);
    circle->set_fill(false).set_stroke(WHITE, 0.08f);
    scene.add(circle_h);
    scene.set_camera(Vec2{0.0f, 0.0f}, 6.0f);
    CHECK(scene.render_frame(kTmp + "/bezier_circle.png", 0.0));
}

// ---------------------------------------------------------------------------
// P1-3 PNG 解码 / ImageMobject / SVG
// ---------------------------------------------------------------------------
void test_png_and_image() {
    std::printf("[png/image]\n");
    ensure_tmp();

    // 2×2 RGBA：红 绿 / 蓝 白
    const std::vector<std::uint8_t> rgba = {
        255, 0,   0,   255, 0,   255, 0,   255,
        0,   0,   255, 255, 255, 255, 255, 255,
    };
    const auto png = png::encode_png_rgba(rgba, 2, 2);
    CHECK(!png.empty());
    CHECK(png.size() > 8 && png[0] == 137 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');

    png::PngImage decoded;
    std::string err;
    CHECK(png::decode_png(png, decoded, &err));
    CHECK(decoded.valid());
    CHECK(decoded.width == 2 && decoded.height == 2);
    CHECK(decoded.rgba == rgba);
    CHECK(decoded.pixel(1, 0) && decoded.pixel(1, 0)[1] == 255);
    CHECK(decoded.pixel(9, 9) == nullptr);

    // RGB 编码 → 解码出 alpha=255
    const std::vector<std::uint8_t> rgb = {10, 20, 30, 40, 50, 60};
    const auto png_rgb = png::encode_png_rgb(rgb, 2, 1);
    png::PngImage d2;
    CHECK(png::decode_png(png_rgb, d2));
    CHECK(d2.valid() && d2.width == 2 && d2.height == 1);
    CHECK(d2.rgba[0] == 10 && d2.rgba[1] == 20 && d2.rgba[2] == 30 && d2.rgba[3] == 255);
    CHECK(d2.rgba[4] == 40 && d2.rgba[5] == 50 && d2.rgba[6] == 60 && d2.rgba[7] == 255);

    // 写文件 + 从文件读（UTF-8 路径）
    const std::string png_path = kTmp + "/pixels_rgba.png";
    CHECK(png::write_file(png_path, png));
    png::PngImage from_file;
    CHECK(png::read_png_file(png_path, from_file));
    CHECK(from_file.valid() && from_file.rgba == rgba);

    // 损坏数据优雅失败
    png::PngImage bad;
    CHECK(!png::decode_png(std::vector<std::uint8_t>{1, 2, 3}, bad, &err));

    // ImageMobject 加载并渲染：四个象限对应原图四色
    auto image = load_image(png_path, 2.0f, 2.0f);
    CHECK(image && image->image_width() == 2 && image->image_height() == 2);
    CHECK_NEAR(image->width(), 2.0, 1e-6);
    CHECK_NEAR(image->height(), 2.0, 1e-6);

    Scene scene(200, 200, 30);
    scene.set_camera(Vec2{0.0f, 0.0f}, 4.0f);  // 2 世界单位 = 100px
    auto img = std::make_shared<ImageMobject>(from_file, 2.0f, 2.0f);
    scene.add(img);
    CHECK(scene.render_frame(kTmp + "/image_quadrants.png", 0.0));
    const Canvas& cv = scene.canvas();
    const std::uint8_t* tl = pixel_at(cv, 75, 75);
    const std::uint8_t* tr = pixel_at(cv, 125, 75);
    const std::uint8_t* bl = pixel_at(cv, 75, 125);
    const std::uint8_t* br = pixel_at(cv, 125, 125);
    CHECK(tl && tl[0] > 200 && tl[1] < 50 && tl[2] < 50);
    CHECK(tr && tr[1] > 200 && tr[0] < 50 && tr[2] < 50);
    CHECK(bl && bl[2] > 200 && bl[0] < 50 && bl[1] < 50);
    CHECK(br && br[0] > 200 && br[1] > 200 && br[2] > 200);

    // clone 保留图像与尺寸
    auto cloned = img->clone();
    auto* cim = dynamic_cast<ImageMobject*>(cloned.get());
    CHECK(cim && cim->image_width() == 2 && cim->image_height() == 2);
    CHECK_NEAR(cim->width(), 2.0, 1e-6);

    // SVG：矩形 + 圆 + 曲线路径（含 A 弧 / 相对命令）
    SVGMobject svg;
    const std::string svg_text =
        "<svg xmlns='http://www.w3.org/2000/svg' width='100' height='100'>"
        "  <g transform='translate(5,5)'>"
        "    <rect x='0' y='0' width='30' height='20' fill='#ff0000'/>"
        "    <circle cx='70' cy='20' r='12' fill='blue'/>"
        "    <path d='M10 70 L30 80 C40 90 50 60 60 75 "
        "             Q65 85 70 70 A10 10 0 0 1 85 80 Z' fill='green'/>"
        "  </g>"
        "</svg>";
    CHECK(svg.parse(svg_text, 2.0f));
    CHECK(svg.shape_count() >= 3);
    CHECK(svg.path_point_count() > 30);
    CHECK_NEAR(svg.height(), 2.0, 1e-4);
    CHECK(svg.width() > 1.5f && svg.width() < 2.5f);
    auto svg_clone = svg.clone();
    auto* sc = dynamic_cast<SVGMobject*>(svg_clone.get());
    CHECK(sc && sc->shape_count() == svg.shape_count());

    Scene svg_scene(200, 200, 30);
    auto svg_handle = std::make_shared<SVGMobject>(svg);
    svg_handle->move_to(Vec2{0.0f, 0.0f});
    svg_scene.add(svg_handle);
    svg_scene.set_camera(Vec2{0.0f, 0.0f}, 3.0f);
    CHECK(svg_scene.render_frame(kTmp + "/svg_render.png", 0.0));
    int lit = 0;
    for (std::size_t i = 0; i < svg_scene.canvas().pixels().size(); i += 4) {
        if (svg_scene.canvas().pixels()[i] > 10 || svg_scene.canvas().pixels()[i + 1] > 10 ||
            svg_scene.canvas().pixels()[i + 2] > 10) {
            ++lit;
        }
    }
    CHECK(lit > 50);

    // 文件加载失败的 SVG 不崩溃
    SVGMobject missing;
    CHECK(!missing.load(kTmp + "/no_such_file.svg"));
    SVGMobject broken;
    CHECK(!broken.parse("<svg><path d='M0 0'></svg>"));
}

// ---------------------------------------------------------------------------
// P2-3 StreamLines
// ---------------------------------------------------------------------------
void test_stream_lines() {
    std::printf("[stream_lines]\n");
    const Axes axes(-2.0f, 2.0f, -2.0f, 2.0f, 6.0f, 6.0f);
    auto handle = make_stream_lines(
        axes, [](double x, double y) { return Vec2{static_cast<float>(-y), static_cast<float>(x)}; },
        4, 4, 80, 0.05);
    auto* sl = dynamic_cast<StreamLines*>(handle.get());
    CHECK(sl != nullptr);
    if (!sl) return;
    CHECK(sl->line_count() > 4);
    CHECK(sl->point_count() > 50);

    // 旋转场 (-y, x) 的积分轨迹应当近似同心圆：同一条线上各点到中心距离方差很小
    bool all_finite = true;
    for (std::size_t i = 0; i < sl->line_count(); ++i) {
        MobjectHandle line = sl->line_at(i);
        CHECK(line && line->points().size() >= 2);
        if (!line) continue;
        const Vec2 center = axes.to_screen(0.0, 0.0);
        float rmin = 1e9f, rmax = -1e9f;
        for (const Vec2& p : line->points()) {
            if (!std::isfinite(p.x) || !std::isfinite(p.y)) all_finite = false;
            const float r = (p - center).length();
            rmin = std::min(rmin, r);
            rmax = std::max(rmax, r);
        }
        CHECK(rmin > 0.05f);
        CHECK(rmax - rmin < 0.12f * std::max(1.0f, rmax));
    }
    CHECK(all_finite);

    // 零向量场：不生成线、不产生 NaN
    auto zero = make_stream_lines(axes, [](double, double) { return Vec2{0.0f, 0.0f}; }, 3, 3);
    auto* zs = dynamic_cast<StreamLines*>(zero.get());
    CHECK(zs && zs->line_count() == 0);
    CHECK(make_stream_lines(axes, [](double, double) { return Vec2{0.0f, 0.0f}; }, 3, 3).get() != nullptr);
    CHECK(zero->clone() != nullptr);

    // 按场强着色 + 场景中 Create 生长
    auto colored = make_stream_lines(
        axes, [](double x, double y) { return Vec2{static_cast<float>(x + y), static_cast<float>(x - y)}; },
        3, 3, 30, 0.06, CYAN, 0.03f, true, YELLOW);
    Scene scene(240, 240, 30);
    colored->move_to(Vec2{0.0f, 0.0f});
    scene.add(colored);
    scene.set_camera(Vec2{0.0f, 0.0f}, 8.0f);
    scene.play(Create(colored, 0.5));
    CHECK(scene.render_frame(kTmp + "/stream_lines_mid.png", 0.25));
    CHECK(scene.render_frame(kTmp + "/stream_lines_end.png", 0.5));
}

// ---------------------------------------------------------------------------
// P1-5 音频
// ---------------------------------------------------------------------------
void test_audio() {
    std::printf("[audio]\n");
    ensure_tmp();

    // 波形合成
    auto sine = synthesize_sine(440.0, 0.1, 8000, 1, 0.5);
    CHECK(sine.size() == 800);
    CHECK_NEAR(sine.front(), 0.0, 1e-6);  // 5ms 包络淡入起点为 0
    CHECK_NEAR(*std::max_element(sine.begin(), sine.end()), 0.5, 0.03);
    auto square = synthesize_square(440.0, 0.05, 8000, 1, 0.4);
    CHECK(square.size() == 400);
    auto tri = synthesize_triangle(440.0, 0.05, 8000, 1, 0.4);
    CHECK(tri.size() == 400);
    bool finite = true;
    for (float v : square) finite = finite && std::isfinite(v) && std::fabs(v) <= 0.41f;
    for (float v : tri) finite = finite && std::isfinite(v) && std::fabs(v) <= 0.41f;
    CHECK(finite);

    // WAV 写读往返
    const std::string wav = kTmp + "/tone.wav";
    CHECK(write_wav(wav, sine, 8000, 1));
    std::vector<float> read_back;
    int sr = 0, ch = 0;
    CHECK(read_wav(wav, read_back, sr, ch));
    CHECK(sr == 8000 && ch == 1);
    CHECK(read_back.size() == sine.size());
    float max_diff = 0.0f;
    for (std::size_t i = 0; i < sine.size() && i < read_back.size(); ++i) {
        max_diff = std::max(max_diff, std::fabs(sine[i] - read_back[i]));
    }
    CHECK(max_diff < 1e-3f);
    CHECK(!read_wav(kTmp + "/missing.wav", read_back, sr, ch));

    // 混音：片段起始时间 + 音量
    AudioClip a;
    a.samples = std::vector<float>(1000, 0.5f);
    a.sample_rate = 1000;
    a.channels = 1;
    a.start_time = 0.0;
    a.volume = 1.0;
    AudioClip b;
    b.samples = std::vector<float>(1000, -0.5f);
    b.sample_rate = 1000;
    b.channels = 1;
    b.start_time = 0.5;
    b.volume = 1.0;
    std::vector<AudioClip> clips{a, b};
    CHECK_NEAR(audio_mix_duration(clips), 1.5, 1e-9);
    auto mixed = mix_audio(clips, 1000, 1);
    CHECK(mixed.size() >= 1500);
    CHECK_NEAR(mixed[100], 0.5, 1e-5);
    CHECK_NEAR(mixed[1200], -0.5, 1e-5);
    CHECK_NEAR(mixed[1499], -0.5, 1e-4);

    // Scene 音轨
    Scene scene(120, 80, 30);
    scene.add_sine_wave(440.0, 0.0, 0.2, 0.5);
    scene.add_sine_wave(880.0, 0.1, 0.2, 0.3, 2);
    CHECK(scene.has_audio());
    CHECK_NEAR(scene.audio_duration(), 0.3, 1e-3);
    CHECK(scene.render_audio(kTmp + "/scene_audio.wav"));
    CHECK(read_wav(kTmp + "/scene_audio.wav", read_back, sr, ch));
    CHECK(sr == 44100 && ch == 2 && !read_back.empty());

    scene.clear_audio();
    CHECK(!scene.has_audio());
    CHECK(!scene.render_audio(kTmp + "/no_audio.wav"));
}

// ---------------------------------------------------------------------------
// P1-4 分屏视口
// ---------------------------------------------------------------------------
void test_viewports() {
    std::printf("[viewports]\n");
    Scene scene(240, 120, 30);
    scene.set_background(BLACK);

    auto left_cam = std::make_shared<Camera>(2.0f);
    auto right_cam = std::make_shared<Camera>(2.0f);
    right_cam->move_to(Vec2{5.0f, 0.0f});

    const Color pure_red{1.0f, 0.0f, 0.0f, 1.0f};
    const Color pure_green{0.0f, 1.0f, 0.0f, 1.0f};
    auto red = make_circle(0.5f);
    red->set_color(pure_red);
    auto green = make_circle(0.5f);
    green->set_color(pure_green);
    // 放到不同世界坐标：左视口相机中心 (0,0) 看红点；右视口中心 (5,0) 看绿点
    // 注意 add_viewport 会抓对象快照，要先摆好位置再加入
    green->move_to(Vec2{5.0f, 0.0f});
    scene.add_viewport(0, 0, 120, 120, left_cam, {red}, Color{0.0f, 0.0f, 0.2f, 1.0f},
                       WHITE, 2.0f);
    scene.add_viewport(120, 0, 120, 120, right_cam, {green}, Color{0.2f, 0.0f, 0.0f, 1.0f},
                       WHITE, 2.0f);

    CHECK(scene.viewport_count() == 2);
    CHECK(scene.viewport_at(0) && scene.viewport_at(1));
    CHECK(scene.render_frame(kTmp + "/viewports.png", 0.0));
    const Canvas& cv = scene.canvas();

    // 左画面中心红点、背景偏蓝；右画面中心绿点、背景偏红；互不串扰
    const std::uint8_t* lc = pixel_at(cv, 60, 60);
    const std::uint8_t* rc = pixel_at(cv, 180, 60);
    const std::uint8_t* lbg = pixel_at(cv, 15, 15);
    const std::uint8_t* rbg = pixel_at(cv, 135, 15);
    CHECK(lc && lc[0] > 200 && lc[1] < 50 && lc[2] < 50);
    CHECK(rc && rc[1] > 100 && rc[0] < 50 && rc[2] < 50);
    CHECK(lbg && lbg[2] > 30 && lbg[0] < 20);
    CHECK(rbg && rbg[0] > 30 && rbg[2] < 20);
    // 视口边框存在（白色分隔线）
    const std::uint8_t* border = pixel_at(cv, 119, 60);
    CHECK(border && border[0] > 180 && border[1] > 180 && border[2] > 180);

    // 左右对象不会因另一相机而出现在对方区域
    const std::uint8_t* left_in_right = pixel_at(cv, 130, 60);
    CHECK(left_in_right && left_in_right[0] < 80 && left_in_right[1] < 20);

    // 各自独立的 CameraTo：左视口拉远（红点变小），右视口平移到原点（绿点移出）
    scene.play(CameraTo(left_cam, Vec2{0.0f, 0.0f}, 4.0f, 1.0), 
               CameraTo(right_cam, Vec2{0.0f, 0.0f}, 2.0f, 1.0));
    CHECK(scene.render_frame(kTmp + "/viewports2.png", 1.0));
    CHECK_NEAR(left_cam->world_width(), 4.0, 1e-4);
    CHECK_NEAR(right_cam->center().x, 0.0, 1e-4);
    // 左视口拉远后像素半径减半：距中心 20px 处已落在红点外（背景蓝）
    const std::uint8_t* lc_out = pixel_at(cv, 82, 60);
    CHECK(lc_out && lc_out[2] > 30 && lc_out[0] < 20);
    // 右视口中心回到 0 后看不到世界坐标 5 的绿点（只剩暗红背景）
    const std::uint8_t* rc2 = pixel_at(cv, 180, 60);
    CHECK(rc2 && rc2[0] < 80 && rc2[1] < 20 && rc2[2] < 20);
    // 回到 t=0 仍然还原初始取景（确定性）
    CHECK(scene.render_frame(kTmp + "/viewports_t0_again.png", 0.0));
    const std::uint8_t* rc0 = pixel_at(cv, 180, 60);
    CHECK(rc0 && rc0[1] > 200 && rc0[0] < 50 && rc0[2] < 50);

    scene.clear_viewports();
    CHECK(scene.viewport_count() == 0);
}

// ---------------------------------------------------------------------------
// P3-4 GIF / 透明通道 / APNG / 断点续渲
// ---------------------------------------------------------------------------
void test_export_extras() {
    std::printf("[export/gif/alpha/resume]\n");
    ensure_tmp();

    // GIF 直写：2 帧
    const int gw = 4, gh = 2;
    std::vector<std::vector<std::uint8_t>> frames;
    for (int f = 0; f < 2; ++f) {
        std::vector<std::uint8_t> px(static_cast<std::size_t>(gw * gh * 4));
        for (int i = 0; i < gw * gh; ++i) {
            px[static_cast<std::size_t>(i * 4 + 0)] = f == 0 ? 255 : 0;
            px[static_cast<std::size_t>(i * 4 + 1)] = f == 0 ? 0 : 255;
            px[static_cast<std::size_t>(i * 4 + 2)] = 0;
            px[static_cast<std::size_t>(i * 4 + 3)] = 255;
        }
        frames.push_back(std::move(px));
    }
    const std::string gif_path = kTmp + "/direct.gif";
    CHECK(gif::write_gif(gif_path, frames, gw, gh, 10.0));
    const auto gif_bytes = read_bytes(gif_path);
    CHECK(gif_bytes.size() > 30);
    CHECK(starts_with(std::string(reinterpret_cast<const char*>(gif_bytes.data()),
                                  std::min<std::size_t>(gif_bytes.size(), 6)),
                      "GIF89a"));
    CHECK(gif_bytes.back() == 0x3B);
    // 宽高小端序
    CHECK(gif_bytes[6] == gw && gif_bytes[7] == 0 && gif_bytes[8] == gh && gif_bytes[9] == 0);
    // 帧数据非法时返回 false
    CHECK(!gif::write_gif(kTmp + "/bad.gif", frames, 0, 2));

    // 透明背景 PNG：角透明 + 中心圆不透明
    Scene alpha(96, 96, 30);
    alpha.set_background(Color{0.0f, 0.0f, 0.0f, 0.0f});
    auto dot = make_circle(1.0f);
    dot->set_color(RED);
    alpha.add(dot);
    alpha.set_camera(Vec2{0.0f, 0.0f}, 4.0f);
    CHECK(alpha.render_frame(kTmp + "/transparent.png", 0.0));
    CHECK(alpha.canvas().transparent());
    png::PngImage timg;
    CHECK(png::read_png_file(kTmp + "/transparent.png", timg));
    CHECK(timg.valid() && timg.width == 96 && timg.height == 96);
    const std::uint8_t* corner = timg.pixel(2, 2);
    const std::uint8_t* center = timg.pixel(48, 48);
    CHECK(corner && corner[3] == 0);
    CHECK(center && center[3] > 200 && center[0] > 200 && center[1] < 50);

    // 不透明背景仍然写出不带 alpha 的 PNG（读回来后 alpha=255）
    Scene opaque(64, 64, 30);
    opaque.set_background(BLACK);
    auto blue_dot = make_circle(1.0f);
    blue_dot->set_color(BLUE);
    opaque.add(blue_dot);
    opaque.set_camera(Vec2{0.0f, 0.0f}, 4.0f);
    CHECK(!opaque.canvas().transparent());
    CHECK(opaque.render_frame(kTmp + "/opaque.png", 0.0));
    png::PngImage oimg;
    CHECK(png::read_png_file(kTmp + "/opaque.png", oimg));
    const std::uint8_t* oc = oimg.pixel(32, 32);
    CHECK(oc && oc[3] == 255 && oc[2] > 200);

    // 透明 APNG
    CHECK(alpha.render(kTmp + "/transparent_anim.apng"));
    const auto apng = read_bytes(kTmp + "/transparent_anim.apng");
    CHECK(apng.size() > 100);
    CHECK(contains_ascii(apng, "acTL"));
    CHECK(contains_ascii(apng, "fcTL"));
    // 非透明场景 APNG 仍可生成
    Scene anim(64, 64, 10);
    auto c = make_circle(1.0f);
    c->set_color(WHITE);
    anim.add(c);
    anim.set_camera(Vec2{0.0f, 0.0f}, 4.0f);
    anim.wait(0.2);
    CHECK(anim.render(kTmp + "/anim.apng"));
    const auto apng2 = read_bytes(kTmp + "/anim.apng");
    CHECK(contains_ascii(apng2, "acTL"));

    // Scene 直接导出 GIF
    CHECK(anim.render(kTmp + "/anim.gif"));
    const auto sgif = read_bytes(kTmp + "/anim.gif");
    CHECK(sgif.size() > 30);
    CHECK(starts_with(std::string(reinterpret_cast<const char*>(sgif.data()),
                                  std::min<std::size_t>(sgif.size(), 6)),
                      "GIF89a"));
    CHECK(sgif.back() == 0x3B);

    // 帧序列 + 断点续渲
    const std::string dir = kTmp + "/resume_frames";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    Scene seq(48, 48, 10);
    auto ydot = make_circle(1.0f);
    ydot->set_color(YELLOW);
    seq.add(ydot);
    seq.set_camera(Vec2{0.0f, 0.0f}, 4.0f);
    seq.wait(0.3);  // 3 帧
    CHECK(seq.render_frames(dir, false));
    CHECK(std::filesystem::exists(dir + "/frame_00000.png"));
    CHECK(std::filesystem::exists(dir + "/frame_00001.png"));
    CHECK(std::filesystem::exists(dir + "/frame_00002.png"));
    const auto first_size = std::filesystem::file_size(dir + "/frame_00000.png");
    CHECK(first_size > 0);

    // 把第 1 帧换成哨兵内容、删掉第 2 帧；resume 应保留第 1 帧、只补第 2 帧
    {
        std::ofstream out(dir + "/frame_00001.png", std::ios::binary);
        out << "SENTINEL_KEEP_ME";
    }
    std::filesystem::remove(dir + "/frame_00002.png", ec);
    CHECK(seq.render_frames(dir, true));
    const auto kept = read_bytes(dir + "/frame_00001.png");
    CHECK(std::string(kept.begin(), kept.end()) == "SENTINEL_KEEP_ME");
    const auto restored = read_bytes(dir + "/frame_00002.png");
    CHECK(restored.size() > 8 && restored[0] == 137 && restored[1] == 'P');

    // set_resume_frames 开关
    CHECK(!seq.resume_frames());
    seq.set_resume_frames(true);
    CHECK(seq.resume_frames());
    seq.set_resume_frames(false);
    CHECK(!seq.resume_frames());
}

// ---------------------------------------------------------------------------
// P2-1 / P2-2 多行公式编号与 LaTeX 扩展
// ---------------------------------------------------------------------------
void test_latex_extensions() {
    std::printf("[latex extensions]\n");

    // aligned 两行自动编号：每行 "(n)" 产生 3 个字形组，共 6 个 tag 组
    MathText numbered("\\begin{aligned} a &= b \\\\ c &= d \\end{aligned}", 1.0f);
    int tag_groups = 0;
    for (const std::string& k : numbered.group_keys()) {
        if (k.rfind("tag", 0) == 0) ++tag_groups;
    }
    CHECK(tag_groups == 6);
    CHECK(numbered.width() > 0.0f && numbered.height() > 0.0f);

    // aligned* 不自动编号
    MathText starred("\\begin{aligned*} a &= b \\\\ c &= d \\end{aligned*}", 1.0f);
    int starred_tags = 0;
    for (const std::string& k : starred.group_keys()) {
        if (k.rfind("tag", 0) == 0) ++starred_tags;
    }
    CHECK(starred_tags == 0);

    // \nonumber / \notag 跳过编号：第一行编号、第二行不编号
    MathText nonum("\\begin{align} a &= b \\\\ c &= d \\nonumber \\\\ e &= f \\end{align}", 1.0f);
    int nonum_tags = 0;
    for (const std::string& k : nonum.group_keys()) {
        if (k.rfind("tag", 0) == 0) ++nonum_tags;
    }
    CHECK(nonum_tags == 6);  // 两行有编号（各 3 个字形）

    // \tag{*} 覆盖：显示 "(*)"（3 个字形），\tag*{x} 不带括号（1 个字形）
    MathText tagged("\\begin{aligned} a &= b \\tag{*} \\\\ c &= d \\tag*{7} \\end{aligned}",
                    1.0f);
    int tagged_groups = 0;
    for (const std::string& k : tagged.group_keys()) {
        if (k.rfind("tag", 0) == 0) ++tagged_groups;
    }
    CHECK(tagged_groups == 4);

    // 编号右对齐到同一列：宽度应比不带编号的同一内容更宽
    MathText plain("\\begin{aligned} a &= b \\nonumber \\\\ c &= d \\nonumber \\end{aligned}", 1.0f);
    CHECK(numbered.width() > plain.width());

    // \overbrace / \underbrace 及标签
    MathText over("\\overbrace{a+b+c}^{n}", 1.0f);
    MathText over_plain("a+b+c", 1.0f);
    CHECK(over.height() > over_plain.height());
    bool has_brace_seg = false, has_brace_label = false;
    for (const std::string& k : over.group_keys()) {
        if (k.rfind("brace:over:seg:", 0) == 0) has_brace_seg = true;
        if (k.rfind("brace:label:over:", 0) == 0) has_brace_label = true;
    }
    CHECK(has_brace_seg && has_brace_label);
    MathText under("\\underbrace{x+y}_{m}", 1.0f);
    MathText under_plain("x+y", 1.0f);
    CHECK(under.fill_groups().size() > under_plain.fill_groups().size());
    bool has_under_seg = false, has_under_label = false;
    for (const std::string& k : under.group_keys()) {
        if (k.rfind("brace:under:seg:", 0) == 0) has_under_seg = true;
        if (k.rfind("brace:label:under:", 0) == 0) has_under_label = true;
    }
    CHECK(has_under_seg && has_under_label);

    // \xrightarrow / \xleftarrow（带上下标签）
    MathText xr("\\xrightarrow[below]{above}", 1.0f);
    bool has_body = false, has_above = false, has_below = false;
    for (const std::string& k : xr.group_keys()) {
        if (k == "xarrow:body") has_body = true;
        if (k.rfind("xarrow:above:", 0) == 0) has_above = true;
        if (k.rfind("xarrow:below:", 0) == 0) has_below = true;
    }
    CHECK(has_body && has_above && has_below);
    CHECK(xr.height() > 0.4f && xr.width() > 0.5f);
    MathText xl("\\xleftarrow[sub]{sup}", 1.0f);
    CHECK(xl.width() > 0.5f);
    MathText xr_only("\\xrightarrow{abc}", 1.0f);
    int above_groups = 0;
    for (const std::string& k : xr_only.group_keys()) {
        if (k.rfind("xarrow:above:", 0) == 0) ++above_groups;
    }
    CHECK(above_groups >= 3);

    // \substack 多行下标
    MathText substack("\\sum_{\\substack{i=1\\\\j=2}} x_i", 1.0f);
    MathText simple("\\sum_{i=1} x_i", 1.0f);
    CHECK(substack.fill_groups().size() > simple.fill_groups().size());
    CHECK(substack.width() > 0.0f);

    // 综合渲染一帧
    Scene scene(480, 240, 30);
    auto m1 = make_math_text("\\begin{aligned} x^2+y^2 &= z^2 \\\\ "
                             "a &= \\overbrace{b+c}^{n} \\end{aligned}", 0.6f);
    m1->move_to(Vec2{0.0f, 0.6f});
    auto m2 = make_math_text("\\xrightarrow[\\text{for all } x]{f(x)} \\quad "
                             "\\sum_{\\substack{i=1\\\\j=1}} a_{ij}", 0.55f);
    m2->move_to(Vec2{0.0f, -0.7f});
    scene.add(m1, m2);
    CHECK(scene.render_frame(kTmp + "/latex_extensions.png", 0.0));

    // 无效环境名 / 未闭合标签不应崩溃
    MathText weird("\\begin{aligned} a &= b \\tag{unclosed", 1.0f);
    CHECK(weird.width() >= 0.0f);
    MathText empty_tag("\\begin{aligned} a &= b \\tag{} \\end{aligned}", 1.0f);
    CHECK(empty_tag.width() > 0.0f);
}

// ---------------------------------------------------------------------------
// P2-2 文字 shaping：RTL 重排 / 阿拉伯连接形
// ---------------------------------------------------------------------------
void test_text_shaping() {
    std::printf("[shaping]\n");
    CHECK(is_rtl_codepoint(0x0645));   // م
    CHECK(is_rtl_codepoint(0x05E9));   // ש
    CHECK(is_rtl_codepoint(0xFE91));   // 阿拉伯呈现形
    CHECK(!is_rtl_codepoint(U'a'));
    CHECK(!is_rtl_codepoint(U'中'));

    // 纯 RTL：逻辑序 → 视觉序（整段反转）
    const std::vector<char32_t> arabic = {0x0645, 0x0631, 0x062D, 0x0628, 0x0627};
    const std::vector<char32_t> rev = bidi_reorder_codepoints(arabic);
    CHECK(rev.size() == arabic.size());
    CHECK(rev == std::vector<char32_t>({0x0627, 0x0628, 0x062D, 0x0631, 0x0645}));
    // 再排一次恢复逻辑序（回文式对称）
    CHECK(bidi_reorder_codepoints(rev) == arabic);

    // 纯 LTR / 中文不变
    const std::vector<char32_t> latin = {U'a', U'b', U'c', U' ', U'1', U'2'};
    CHECK(bidi_reorder_codepoints(latin) == latin);
    const std::vector<char32_t> cjk = {0x4E2D, 0x6587, U' ', U'A'};
    CHECK(bidi_reorder_codepoints(cjk) == cjk);
    CHECK(bidi_reorder_codepoints({}).empty());

    // 阿拉伯文连接形：بيت（beh + yeh + teh）
    // beh 双连、yeh 双连、teh 双连；首字母 initial，中间 medial，末尾 final
    CHECK(arabic_presentation_form(0x0628, false, true) == 0xFE91);   // beh initial
    CHECK(arabic_presentation_form(0x0628, true, true) == 0xFE92);    // beh medial
    CHECK(arabic_presentation_form(0x0628, true, false) == 0xFE90);   // beh final
    CHECK(arabic_presentation_form(0x0628, false, false) == 0xFE8F);  // beh isolated
    CHECK(arabic_presentation_form(0x064A, true, true) == 0xFEF4);    // yeh medial
    CHECK(arabic_presentation_form(0x062A, true, false) == 0xFE96);   // teh final
    CHECK(arabic_presentation_form(0x0627, true, true) == 0xFE8E);    // alef 只连前
    CHECK(arabic_presentation_form(0x0627, false, true) == 0xFE8D);   // alef 不能连后
    CHECK(arabic_presentation_form(0x0644, true, true) == 0xFEE0);    // lam medial
    CHECK(arabic_presentation_form(U'a', true, true) == 0);
    CHECK(arabic_presentation_form(0x0621, true, true) == 0);         // hamza 不连写

    // Text 接受阿拉伯 / 希伯来 / 中文 / 拉丁混排而不崩溃；缺字体时渲不出字形也允许
    auto t = make_text("abc 中文 مرحبا שלום", 1.0f);
    CHECK(t != nullptr);
    auto tp = std::dynamic_pointer_cast<Text>(t);
    CHECK(tp != nullptr);
    if (tp) CHECK(tp->width() >= 0.0f);
    Scene scene(320, 120, 30);
    scene.add(t);
    CHECK(scene.render_frame(kTmp + "/shaping.png", 0.0));
}

// ---------------------------------------------------------------------------
// C ABI 扩展（图像 / SVG / 流线 / 视口；Python 绑定依赖）
// ---------------------------------------------------------------------------
void test_capi_ext() {
    std::printf("[capi ext]\n");
    ensure_tmp();
    const std::vector<std::uint8_t> rgba = {255, 0,   0,   255, 0,   255, 0,   255,
                                            0,   0,   255, 255, 255, 255, 255, 255};
    CHECK(png::write_file(kTmp + "/capi.png", png::encode_png_rgba(rgba, 2, 2)));
    {
        std::ofstream f(kTmp + "/capi.svg");
        f << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 10 10'>"
             "<circle cx='5' cy='5' r='4' fill='red'/></svg>";
    }

    MaScene* sc = ma_scene_create(240, 135, 30);
    CHECK(sc != nullptr);
    if (!sc) return;
    int cid = ma_scene_add_circle(sc, -2.0f, 0.5f, 0.5f, 0.2f, 0.45f, 0.85f, 1.0f);
    CHECK(cid >= 0);
    int iid = ma_scene_add_image(sc, (kTmp + "/capi.png").c_str(), -1.0f, -1.0f, 0.8f);
    CHECK(iid >= 0);
    int sid = ma_scene_add_svg(sc, (kTmp + "/capi.svg").c_str(), 0.0f, 0.0f, 0.9f);
    CHECK(sid >= 0);
    int lid = ma_scene_add_stream_lines(sc, -2, 2, -2, 2, 4, 4, 0, -1, 1, 0, 5, 5, 60, 0.05, 0.1f,
                                        0.8f, 0.85f, 1.0f, 0.03f, 1, 1.0f, 0.85f, 0.15f, 1.0f);
    CHECK(lid >= 0);
    int ids[2] = {cid, sid};
    CHECK(ma_scene_add_viewport(sc, 0, 0, 80, 60, 0, 0, 6, ids, 2, 0, 0, 0.1f, 1, 1, 1, 1, 1,
                                1.5f) == 1);
    CHECK(ma_scene_add_viewport(sc, 0, 0, 0, 60, 0, 0, 6, ids, 2, 0, 0, 0, 1, 1, 1, 1, 1, 1) == 0);
    CHECK(ma_scene_add_stream_lines(sc, 0, 0, 0, 0, 4, 4, 0, -1, 1, 0, 5, 5, 60, 0.05, 0, 0, 0, 1,
                                    0.03f, 0, 0, 0, 0, 1) < 0);
    CHECK(ma_scene_render_frame(sc, (kTmp + "/capi_ext.png").c_str(), 0.0) == 1);
    CHECK(ma_scene_clear_viewports(sc) == 1);
    CHECK(ma_scene_add_image(sc, (kTmp + "/no_such.png").c_str(), 0, 0, 1.0f) < 0);
    CHECK(std::string(ma_last_error()).find("image") != std::string::npos);
    ma_scene_destroy(sc);
}

// ---------------------------------------------------------------------------
// C ABI 3D（Python 绑定依赖：视角 / 坐标系 / 参数曲线 / 曲面 / 多面体 / Orbit）
// ---------------------------------------------------------------------------
void test_capi_3d() {
    std::printf("[capi 3d]\n");
    ensure_tmp();
    MaView3D view{};
    view.target[0] = view.target[1] = view.target[2] = 0.0f;
    view.yaw_deg = 45.0f;
    view.pitch_deg = 25.0f;
    view.distance = 9.0f;
    view.fov_deg = 38.0f;
    view.viewport[0] = 10.0f;
    view.viewport[1] = 6.0f;

    MaScene* sc = ma_scene_create(320, 180, 30);
    CHECK(sc != nullptr);
    if (!sc) return;
    CHECK(ma_scene_set_view3d(sc, &view) == 1);

    int ax = ma_scene_add_axes3d(sc, &view, 2.4f, 0, 0.0f, 0.9f, 0.9f, 0.9f, 1.0f);
    CHECK(ax >= 0);

    // 螺旋线参数曲线
    static MaCurve3dFn helix_fn = [](double t, float out[3]) {
        out[0] = static_cast<float>(1.1 * std::cos(t));
        out[1] = static_cast<float>(1.1 * std::sin(t));
        out[2] = static_cast<float>(t / 3.0 - 1.0);
    };
    int curve = ma_scene_add_space_curve(sc, helix_fn, -3.0, 3.0, 96, &view, 1.0f, 0.8f, 0.2f,
                                         1.0f, 0.045f);
    CHECK(curve >= 0);

    // 参数曲面（马鞍面）
    static MaSurfaceFn saddle_fn = [](double u, double v, float out[3]) {
        out[0] = static_cast<float>(u);
        out[1] = static_cast<float>(v);
        out[2] = static_cast<float>(0.35 * (u * u - v * v));
    };
    int surf = ma_scene_add_surface3d(sc, saddle_fn, -2.0, 2.0, 10, -2.0, 2.0, 10, &view, 0.25f,
                                      0.5f, 0.9f, 0.9f, 0.0f, 1, 1, 1, 1, 0, 1, 0);
    CHECK(surf >= 0);

    // 四面体（顶点表 + offsets 面编码）
    static const float verts[] = {0,    0,    1.2f,  1.06f, 0,    -0.4f, -0.53f, 0.92f, -0.4f,
                                  -0.53f, -0.92f, -0.4f};
    static const int faces_flat[] = {0, 1, 2, 0, 2, 3, 0, 3, 1, 1, 3, 2};
    static const int offsets[] = {0, 3, 6, 9, 12};
    int poly = ma_scene_add_polyhedron3d(sc, verts, 4, faces_flat, offsets, 4, &view, 0.95f,
                                         0.4f, 0.3f, 0.85f, 0.012f, 1, 1, 1, 0.4f);
    CHECK(poly >= 0);

    // 球面 + 3D 箭头 + 标签
    CHECK(ma_scene_add_sphere(sc, 2.2f, 0.0f, 0.0f, 0.8f, &view, 0.85f, 0.3f, 0.3f, 0.9f, 16, 10,
                              0.0f) >= 0);
    CHECK(ma_scene_add_arrow3d(sc, 0, 0, 0, 1.6f, 0, 0, &view, 1.0f, 0.85f, 0.2f, 1.0f, 0.04f) >=
          0);
    CHECK(ma_scene_add_label3d(sc, "O", 0, 0, 0, &view, 1, 1, 1, 1, 0.4f) >= 0);

    // 环绕视角动画 + 帧渲染
    int ids[2] = {ax, surf};
    CHECK(ma_scene_play_orbit(sc, ids, 2, 110.0f, 35.0f, 0.5) == 1);
    CHECK(ma_scene_render_frame(sc, (kTmp + "/capi_3d.png").c_str(), 0.0) == 1);
    CHECK(ma_scene_render_frame(sc, (kTmp + "/capi_3d_end.png").c_str(), 0.6) == 1);

    // 参数校验：坏视角 / 零采样 / 坏 offsets / 空回调
    MaView3D bad = view;
    bad.distance = 0.0f;
    CHECK(ma_scene_set_view3d(sc, &bad) < 0);
    CHECK(ma_scene_add_space_curve(sc, helix_fn, 0.0, 1.0, 1, &view, 1, 1, 1, 1, 0.04f) < 0);
    static const int bad_offsets[] = {0, 3, 2, 6, 9};
    CHECK(ma_scene_add_polyhedron3d(sc, verts, 4, faces_flat, bad_offsets, 4, &view, 1, 1, 1, 1,
                                    0, 1, 1, 1, 1) < 0);
    CHECK(ma_scene_add_surface3d(sc, nullptr, 0, 1, 2, 0, 1, 2, &view, 1, 1, 1, 1, 0, 1, 1, 1, 1,
                                 0, 0, 0) < 0);
    CHECK(ma_scene_play_orbit(sc, nullptr, 0, 10, 10, 1.0) < 0);
    ma_scene_destroy(sc);
}

// ---------------------------------------------------------------------------
// GSUB 连字 + GPOS kern（用 Windows 系统字体验证；fontTools 交叉核对过数值。
// 非 Windows / 无该字体时跳过）
// ---------------------------------------------------------------------------
void test_gsub_gpos() {
    std::printf("[gsub gpos]\n");
    const std::string font_path = "C:/Windows/Fonts/times.ttf";
    if (!std::filesystem::exists(font_path)) {
        std::printf("  skip (no system font)\n");
        return;
    }
    auto font = Font::load(font_path);
    CHECK(font != nullptr);
    if (!font) return;

    // GSUB：Times 的 'liga' 里只有阿拉伯文连字（ﷲ = alef + lam + lam + shadda 等，
    // fontTools: lookup 17 coverage[0]=909, LigatureSet[0] -> ligGlyph 3020）
    if (font->has_gsub()) {
        std::vector<std::uint16_t> allah = {909, 909, 991, 992, 1002};
        CHECK(font->ligature_gid(allah) == 3020);
        CHECK(font->ligature_gid({909, 991}) == 0);   // 短序列无此连字
        CHECK(font->ligature_gid({}) == 0);           // 空序列安全
    }

    // GPOS kern（fontTools: A->V xAdvance = -264，upem = 2048）
    const float av = font->kerning_em(font->glyph_id(U'A'), font->glyph_id(U'V'));
    CHECK(std::abs(av + 264.0f / 2048.0f) < 1e-4f);
    // VA 对称（同样 -264）
    const float va = font->kerning_em(font->glyph_id(U'V'), font->glyph_id(U'A'));
    CHECK(std::abs(va + 264.0f / 2048.0f) < 1e-4f);
    CHECK(std::abs(font->kerning_em(font->glyph_id(U'o'), font->glyph_id(U'o'))) < 1e-6f);
    CHECK(font->kerning_em(0, font->glyph_id(U'A')) == 0.0f);  // 非法字形安全

    // Text 排版层：kerning 让 AV 变窄（默认 KaTeX 字体没有 GPOS，必须手动给字体）
    if (font->has_gsub()) {
        auto fonts = FontSet::make(font, font, nullptr, nullptr);
        const Text av_text("AV", 1.0f, fonts);
        const Text a_text("A", 1.0f, fonts);
        const Text v_text("V", 1.0f, fonts);
        CHECK(av_text.width() < a_text.width() + v_text.width() - 0.05f);
        // To 同样受 kern 影响（To = -0.0698 em）
        const Text to_text("To", 1.0f, fonts);
        const Text t_text("T", 1.0f, fonts);
        const Text o_text("o", 1.0f, fonts);
        CHECK(to_text.width() < t_text.width() + o_text.width() - 0.02f);
    }
}

// ---------------------------------------------------------------------------
// Angle / RightAngle / BraceText（对照 Manim 常用标注对象）
// ---------------------------------------------------------------------------
void test_angle_objects() {
    std::printf("[angle objects]\n");
    // 60° 角：顶点在原点，p1 沿 x 轴、p2 在 60° 方向
    const Angle ang(Vec2{0, 0}, Vec2{1, 0}, Vec2{0.5f, 0.8660254f}, 0.45f);
    // 角平分线在 30° 方向：label_point(0.6) = 0.27 × (cos30°, sin30°)
    const Vec2 lp = ang.label_point(0.6f);
    CHECK_NEAR(lp.x, 0.27f * 0.8660254f, 1e-3);
    CHECK_NEAR(lp.y, 0.27f * 0.5f, 1e-3);
    // 弧端点在顶点 + 0.45 × (cos a1, sin a1) = (0.45, 0)
    CHECK_NEAR(ang.points().front().x + 0.0f, 0.45f, 1e-3);  // 本地坐标（position_ 在变换里）
    // other_angle：优弧的平分线在 30° + 180° = 210° 方向
    const Angle big(Vec2{0, 0}, Vec2{1, 0}, Vec2{0.5f, 0.8660254f}, 0.4f, true);
    const Vec2 bp = big.label_point(0.5f);
    CHECK_NEAR(bp.x, 0.2f * (-0.8660254f), 1e-3);
    CHECK_NEAR(bp.y, 0.2f * (-0.5f), 1e-3);

    // 直角方框：三条折线点
    const RightAngle ra(Vec2{0, 0}, Vec2{2, 0}, Vec2{0, 2}, 0.3f);
    CHECK(ra.points().size() == 3);
    CHECK_NEAR(ra.points()[0].x, 0.3f, 1e-5);
    CHECK_NEAR(ra.points()[1].x, 0.3f, 1e-5);
    CHECK_NEAR(ra.points()[1].y, 0.3f, 1e-5);
    CHECK_NEAR(ra.points()[2].y, 0.3f, 1e-5);

    // 克隆保留视觉状态与几何
    auto ang2 = std::unique_ptr<Angle>(static_cast<Angle*>(ang.clone().release()));
    ang2->move_to(Vec2{1.0f, 0.0f});
    CHECK_NEAR(ang2->label_point(0.6f).x, 1.0f + 0.27f * 0.8660254f, 1e-3);

    // BraceText：花括号 + 标签组合，能渲染出帧
    ensure_tmp();
    Scene scene(320, 180, 30);
    scene.set_background(Color{0.05f, 0.05f, 0.08f, 1.0f});
    auto seg = make_line(Vec2{-1.0f, -0.9f}, Vec2{1.0f, -0.9f});
    auto bt = std::make_shared<BraceText>(Vec2{-1.0f, -0.9f}, Vec2{1.0f, -0.9f}, "width", 0.3f,
                                          true, WHITE, 0.4f);
    auto arc = std::make_shared<Angle>(Vec2{0.0f, 0.0f}, Vec2{1.4f, 0.0f},
                                       Vec2{0.7f, 1.2124f}, 0.5f);
    auto right = std::make_shared<RightAngle>(Vec2{-1.2f, 0.0f}, Vec2{0.0f, 0.0f},
                                              Vec2{-1.2f, 1.0f}, 0.25f);
    scene.add(seg, bt, arc, right);
    CHECK(scene.render_frame(kTmp + "/angle_objects.png", 0.0));
}

// ---------------------------------------------------------------------------
// 3D 逐像素深度缓冲（z-buffer）：相交几何 / 透明面的精确遮挡
// ---------------------------------------------------------------------------
void test_depth_buffer() {
    std::printf("[depth buffer]\n");
    // Canvas 级：三个覆盖不同区域的三角形按"近→远"的顺序画（故意打乱画家顺序），
    // 开启深度缓冲后，后画的远三角形不能盖住先画的近三角形
    {
        Canvas cv(64, 64);
        cv.set_viewport(Vec2{0.0f, 0.0f}, 8.0f);
        cv.enable_depth_buffer(true);
        cv.clear(Color{0, 0, 0, 1});
        const Color blue{0, 0, 1, 1}, green{0, 1, 0, 1}, red{1, 0, 0, 1};
        const std::vector<Vec2> left{Vec2{-4, -4}, Vec2{0, -4}, Vec2{0, 4}, Vec2{-4, 4}};
        const std::vector<Vec2> right{Vec2{0, -4}, Vec2{4, -4}, Vec2{4, 4}, Vec2{0, 4}};
        const std::vector<Vec2> all{Vec2{-4, -4}, Vec2{4, -4}, Vec2{4, 4}, Vec2{-4, 4}};
        // 绘制顺序：近蓝（左）→ 中绿（右）→ 远红（全画布，最后画）
        cv.fill_contours_depth({left}, {1, 1, 1, 1}, blue, true);
        cv.fill_contours_depth({right}, {2, 2, 2, 2}, green, true);
        cv.fill_contours_depth({all}, {3, 3, 3, 3}, red, true);
        const auto& px = cv.pixels();
        auto at = [&](int x, int y) {
            const std::size_t i = (static_cast<std::size_t>(y) * 64 + x) * 4;
            return std::make_tuple(px[i], px[i + 1], px[i + 2]);
        };
        const auto bl = at(16, 32);  // 左半：应仍是蓝（红被深度测试剔除）
        CHECK(std::get<2>(bl) > 200 && std::get<0>(bl) < 60);
        const auto gr = at(48, 32);  // 右半：应仍是绿
        CHECK(std::get<1>(gr) > 200 && std::get<0>(gr) < 60);
        // 关闭深度缓冲：同样的绘制顺序，最后的红色覆盖全部（画家算法语义）
        cv.enable_depth_buffer(false);
        cv.clear(Color{0, 0, 0, 1});
        cv.fill_contours_depth({left}, {1, 1, 1, 1}, blue, true);
        cv.fill_contours_depth({right}, {2, 2, 2, 2}, green, true);
        cv.fill_contours_depth({all}, {3, 3, 3, 3}, red, true);
        const auto rr = at(16, 32);
        CHECK(std::get<0>(rr) > 200 && std::get<2>(rr) < 60);
    }

    // 半透明：近处半透明面画在远处不透明面之后 → alpha over 混合；深度测试通过
    {
        Canvas cv(32, 32);
        cv.set_viewport(Vec2{0.0f, 0.0f}, 4.0f);
        cv.enable_depth_buffer(true);
        cv.clear(Color{0, 0, 0, 1});
        const std::vector<Vec2> all{Vec2{-2, -2}, Vec2{2, -2}, Vec2{2, 2}, Vec2{-2, 2}};
        cv.fill_contours_depth({all}, {5, 5, 5, 5}, Color{0, 1, 0, 1}, true);      // 远绿
        cv.fill_contours_depth({all}, {2, 2, 2, 2}, Color{0, 0, 1, 0.5f}, false);  // 近蓝半透明（不写深度）
        const auto& px = cv.pixels();
        const std::size_t i = (16 * 32 + 16) * 4;
        // 混合 = 0.5 蓝 + 0.5 绿
        CHECK(px[i + 2] > 90 && px[i + 1] > 60 && px[i] < 60);
    }

    // Scene 级：半透明曲面 + 穿过它的立方体，开深度缓冲渲染 + 图元带顶点深度
    ensure_tmp();
    Scene scene(160, 90, 30);
    scene.set_background(Color{0.04f, 0.04f, 0.07f, 1.0f});
    scene.set_depth_buffer(true);
    CHECK(scene.depth_buffer());
    View3D view;
    view.yaw_deg = 45.0f;
    view.pitch_deg = 25.0f;
    view.distance = 9.0f;
    view.viewport = Vec2{10.0f, 6.0f};
    auto surf = std::make_shared<Surface3D>(
        [](double u, double v) {
            return Vec3{static_cast<float>(u), static_cast<float>(v),
                        static_cast<float>(0.4 * (u * u - v * v))};
        },
        -2.0, 2.0, 10, -2.0, 2.0, 10, view, Color{0.25f, 0.5f, 0.9f, 1.0f}, 0.0f,
        Color{1, 1, 1, 0.35f}, SurfaceFillMode::Translucent);
    surf->set_fill_alpha(0.5f);
    auto cube = make_cube(Vec3{0.35f, 0.0f, 0.15f}, 1.4f, view, RED);
    scene.add(surf, cube);
    scene.play(Orbit({surf, cube}, 110.0f, 35.0f, 0.5));
    CHECK(scene.render_frame(kTmp + "/depth_buffer.png", 0.5));

    std::vector<Primitive3D> batch;
    surf->collect_primitives_3d(batch);
    CHECK(!batch.empty());
    CHECK(batch[0].vertex_depths.size() == 4);
    std::vector<Primitive3D> pb;
    cube->collect_primitives_3d(pb);
    CHECK(!pb.empty());
    CHECK(pb[0].vertex_depths.size() == pb[0].contours[0].size());

    // 非凸网格：auto_orient 关掉后按输入朝向渲染（不因"凸体质心"判定整面消失）
    auto mesh = std::make_shared<Polyhedron3D>(
        std::vector<Vec3>{Vec3{-1, -1, 0}, Vec3{1, -1, 0}, Vec3{1, 1, 0},
                          Vec3{0.4f, 0.4f, 0}, Vec3{0.4f, 0.4f, 1.2f}, Vec3{1, 1, 1.2f},
                          Vec3{-1, 1, 1.2f}, Vec3{-1, -1, 1.2f}},
        std::vector<std::vector<int>>{{0, 1, 2, 3}, {0, 3, 2, 6, 7}, {1, 2, 5, 4, 3},
                                      {4, 5, 6, 3}, {7, 6, 5, 4}, {0, 7, 4, 1}},
        view, BLUE, 0.012f);
    mesh->set_auto_orient(false);
    CHECK(mesh->visible_face_count() > 0);
    scene.add(mesh);
    CHECK(scene.render_frame(kTmp + "/depth_mesh.png", 0.0));
}

// ---------------------------------------------------------------------------
// 点查询 API：get_center / get_left.. / get_start.. / point_from_proportion / get_points
// ---------------------------------------------------------------------------
void test_point_queries() {
    std::printf("[point_queries]\n");

    // 圆：包围盒中心、宽高、四边中点、角点
    auto circle = make_circle(2.0f);
    CHECK_NEAR(circle.get_center().x, 0.0, 0.02);
    CHECK_NEAR(circle.get_center().y, 0.0, 0.02);
    CHECK_NEAR(circle.get_width(), 4.0, 0.05);
    CHECK_NEAR(circle.get_height(), 4.0, 0.05);
    CHECK_NEAR(circle.get_left().x, -2.0, 0.05);
    CHECK_NEAR(circle.get_right().x, 2.0, 0.05);
    CHECK_NEAR(circle.get_top().y, 2.0, 0.05);
    CHECK_NEAR(circle.get_bottom().y, -2.0, 0.05);
    CHECK_NEAR(circle.get_corner(Vec2{1.0f, 1.0f}).x, 2.0, 0.05);
    CHECK_NEAR(circle.get_corner(Vec2{1.0f, 1.0f}).y, 2.0, 0.05);
    CHECK_NEAR(circle.get_corner(Vec2{-1.0f, -1.0f}).x, -2.0, 0.05);

    // 平移 / set_x / set_y 后查询跟着走
    circle.move_to(Vec2{1.0f, -0.5f});
    CHECK_NEAR(circle.get_center().x, 1.0, 0.02);
    CHECK_NEAR(circle.get_center().y, -0.5, 0.02);
    CHECK_NEAR(circle.get_right().x, 3.0, 0.05);
    CHECK_NEAR(circle.get_bottom().y, -2.5, 0.05);
    circle.set_x(-1.0f).set_y(2.0f);
    CHECK_NEAR(circle.get_center().x, -1.0, 0.02);
    CHECK_NEAR(circle.get_center().y, 2.0, 0.02);

    // 线段：起点/终点、弧长比例取点、get_points
    auto line = make_line(Vec2{0.0f, 0.0f}, Vec2{3.0f, 4.0f});
    CHECK_NEAR(line.get_width(), 3.0, 1e-4);
    CHECK_NEAR(line.get_height(), 4.0, 1e-4);
    CHECK_NEAR(line.get_start().x, 0.0, 1e-4);
    CHECK_NEAR(line.get_end().y, 4.0, 1e-4);
    CHECK_NEAR(line.point_from_proportion(0.5f).x, 1.5, 1e-3);
    CHECK_NEAR(line.point_from_proportion(0.5f).y, 2.0, 1e-3);
    CHECK_NEAR(line.point_from_proportion(0.0f).x, 0.0, 1e-4);
    CHECK_NEAR(line.point_from_proportion(1.0f).y, 4.0, 1e-4);
    CHECK(line.get_points().size() == line->world_points().size());
    CHECK(line.get_points().size() >= 2);
    CHECK(!circle.get_points().empty());

    // 缩放后：包围盒与按比例取点都随变换更新
    line.scale_by(2.0f);
    CHECK_NEAR(line.get_width(), 6.0, 1e-4);
    CHECK_NEAR(line.point_from_proportion(0.25f).x, 1.5, 1e-3);
    CHECK_NEAR(line.point_from_proportion(0.25f).y, 2.0, 1e-3);

    // 旋转 90°：宽高互换
    auto seg = make_line(Vec2{0.0f, 0.0f}, Vec2{3.0f, 0.0f});
    seg.rotate(static_cast<float>(PI / 2.0));
    CHECK_NEAR(seg.get_width(), 0.0, 1e-3);
    CHECK_NEAR(seg.get_height(), 3.0, 1e-3);
    CHECK_NEAR(seg.get_end().y, 3.0, 1e-3);

    // 越界 alpha 被夹住
    CHECK_NEAR(seg.point_from_proportion(-1.0f).y, 0.0, 1e-3);
    CHECK_NEAR(seg.point_from_proportion(2.0f).y, 3.0, 1e-3);

    // 文字：包围盒来自字形墨迹，四边关系成立
    auto text = make_text("Ab", 1.2f);
    text->move_to(Vec2{1.0f, 1.0f});
    CHECK(text.get_width() > 0.0f);
    CHECK(text.get_height() > 0.0f);
    CHECK(text.get_left().x < text.get_right().x);
    CHECK(text.get_bottom().y < text.get_top().y);
    CHECK_NEAR(text.get_center().x, 1.0, 0.05);
    // 文字 move_to 设的是基线锚点，墨迹包围盒中心在基线上方
    CHECK(text.get_center().y > 1.0f);
    CHECK(text.get_bottom().y > 0.9f);

    // 无几何对象（ValueTracker）：退化为位置，宽高为 0
    ValueTracker tracker(1.0);
    tracker.move_to(Vec2{0.5f, -0.25f});
    CHECK_NEAR(tracker.get_center().x, 0.5, 1e-6);
    CHECK_NEAR(tracker.get_center().y, -0.25, 1e-6);
    CHECK_NEAR(tracker.get_width(), 0.0, 1e-6);
    CHECK_NEAR(tracker.point_from_proportion(0.5f).x, 0.5, 1e-6);

    // 组合 Group：包围盒覆盖子对象
    auto g = std::make_shared<Group>();
    auto c1 = make_circle(1.0f);
    auto c2 = make_circle(1.0f);
    c1.move_to(Vec2{-2.0f, 0.0f});
    c2.move_to(Vec2{2.0f, 0.0f});
    g->add(c1);
    g->add(c2);
    CHECK_NEAR(g->get_center().x, 0.0, 0.05);
    CHECK(g->get_width() > 5.8f);
    CHECK(!circle.get_points().empty());
}

// ---------------------------------------------------------------------------
// 平面直角坐标系作图辅助：Axes::plot_*
// ---------------------------------------------------------------------------
void test_axes_plotting() {
    std::printf("[axes plotting]\n");
    constexpr float kPi = 3.14159265358979323846f;

    // 6 × 4 数学范围映射到 12 × 8 世界单位：unit_x = unit_y = 2，再整体平移
    Axes axes(-3.0f, 3.0f, -2.0f, 2.0f, 12.0f, 8.0f);
    axes.move_to(Vec2{0.5f, -0.25f});
    CHECK_NEAR(axes.unit_x(), 2.0, 1e-6);
    CHECK_NEAR(axes.unit_y(), 2.0, 1e-6);

    // 点
    auto pt = axes.plot_point(1.5, -1.0, YELLOW, 0.1f);
    CHECK(pt && pt->get_center().x == pt->position().x);
    CHECK_NEAR(pt.get_center().x, axes.point(1.5, -1.0).x, 1e-4);
    CHECK_NEAR(pt.get_center().y, axes.point(1.5, -1.0).y, 1e-4);
    CHECK_NEAR(pt->color().r, YELLOW.r, 1e-6);

    // 一组点
    auto pts = axes.plot_points({Vec2{-1.0f, 0.0f}, Vec2{1.0f, 0.0f}}, CYAN, 0.08f);
    CHECK_NEAR(pts.get_center().x, axes.point(0.0, 0.0).x, 1e-3);
    CHECK_NEAR(pts.get_center().y, axes.point(0.0, 0.0).y, 1e-3);

    // 线段与直线
    auto seg = axes.plot_segment(-2.0, 0.0, 2.0, 2.0, WHITE, 0.05f);
    CHECK_NEAR(seg.get_start().x, axes.point(-2.0, 0.0).x, 1e-4);
    CHECK_NEAR(seg.get_end().y, axes.point(2.0, 2.0).y, 1e-4);
    auto diag = axes.plot_line(0.0, 0.0, 1.0, 1.0, GREEN, 0.04f);
    CHECK(static_cast<bool>(diag));
    CHECK_NEAR(diag.get_start().x, axes.point(-2.0, -2.0).x, 1e-3);
    CHECK_NEAR(diag.get_end().x, axes.point(2.0, 2.0).x, 1e-3);
    auto vert = axes.plot_line(1.0, -3.0, 1.0, 3.0, GREEN, 0.04f);
    CHECK(static_cast<bool>(vert));
    CHECK_NEAR(vert.get_start().y, axes.point(1.0, -2.0).y, 1e-3);
    CHECK_NEAR(vert.get_end().y, axes.point(1.0, 2.0).y, 1e-3);
    CHECK(!axes.plot_line(1.0, 1.0, 1.0, 1.0));                  // 退化
    CHECK(!axes.plot_line(0.0, 10.0, 1.0, 11.0));                // 直线 y = x + 10 不与坐标系相交

    // 向量 / 箭头
    auto vec = axes.plot_vector(2.0, 1.0, YELLOW, 0.05f);
    CHECK(static_cast<bool>(vec));
    CHECK_NEAR(vec.get_start().x, axes.point(0.0, 0.0).x, 1e-4);
    CHECK(vec.get_width() > 3.5f);                                // 长度 ≈ 2√5 × 2 ≈ 8.9（含头部）
    const Vec2 tip = axes.point(2.0, 1.0);
    const Vec2 tail = axes.point(0.0, 0.0);
    CHECK(tip.x > tail.x && tip.y > tail.y);

    // 圆：等比例轴下是圆，非等比例轴下仍按数学半径映射
    auto circle = axes.plot_circle(0.0, 0.0, 1.0, BLUE, 0.04f);
    CHECK_NEAR(circle.get_center().x, axes.point(0.0, 0.0).x, 1e-2);
    CHECK_NEAR(circle.get_width(), 4.0, 0.05);
    CHECK_NEAR(circle.get_height(), 4.0, 0.05);
    CHECK(!circle->filled());
    auto wheel = axes.plot_circle(1.0, 0.5, 1.0, BLUE, 0.04f, /*filled=*/true);
    CHECK(wheel->filled());
    CHECK_NEAR(wheel.get_center().x, axes.point(1.0, 0.5).x, 1e-2);
    Axes stretched(-3.0f, 3.0f, -2.0f, 2.0f, 12.0f, 4.0f);       // unit_x = 2, unit_y = 1
    auto oval = stretched.plot_circle(0.0, 0.0, 1.0, BLUE, 0.04f);
    CHECK_NEAR(oval.get_width(), 4.0, 0.05);
    CHECK_NEAR(oval.get_height(), 2.0, 0.05);

    // 多边形与矩形区域
    auto tri = axes.plot_polygon({Vec2{-1.0f, -1.0f}, Vec2{1.0f, -1.0f}, Vec2{0.0f, 1.0f}},
                                 BLUE, 0.04f, true);
    CHECK(tri->filled());
    CHECK_NEAR(tri.get_width(), 4.0, 0.05);
    CHECK_NEAR(tri.get_height(), 4.0, 0.05);
    auto rect = axes.plot_rectangle(1.0, 1.0, 0.0, 0.0, Color{1, 0, 0, 1}, 0.03f, true, 0.5f);
    CHECK(rect->filled());
    CHECK_NEAR(rect.get_width(), 2.0, 1e-3);
    CHECK_NEAR(rect.get_height(), 2.0, 1e-3);
    CHECK_NEAR(rect->color().a, 0.5, 1e-5);                      // 填充 alpha = color.a × fill_opacity
    CHECK_NEAR(rect->stroke_color().a, 1.0, 1e-5);
    CHECK_NEAR(rect.get_center().x, axes.point(0.5, 0.5).x, 1e-3);

    // 函数图像：x² 超出 y ≤ 2 的部分被裁掉（在 x = ±√2 处截断）
    auto parab = axes.plot_function([](double x) { return x * x; }, -3.0, 3.0, BLUE, 0.04f, 400);
    CHECK(static_cast<bool>(parab));
    CHECK_NEAR(parab.get_top().y, axes.point(0.0, 2.0).y, 0.06);
    CHECK_NEAR(parab.get_bottom().y, axes.point(0.0, 0.0).y, 0.06);
    CHECK_NEAR(parab.get_width(), 2.0 * std::sqrt(2.0) * 2.0, 0.08);
    // 1/x：渐近线附近断开，可见点都在 |x| ≥ 0.5 的两支上
    auto hyper = axes.plot_function([](double x) { return 1.0 / x; }, -2.0, 2.0, RED, 0.04f, 400);
    CHECK(static_cast<bool>(hyper));
    Vec2 hlo, hhi;
    CHECK(hyper->world_bounds(hlo, hhi));
    CHECK_NEAR(hlo.x, axes.point(-2.0, 0.0).x, 0.06);
    CHECK_NEAR(hhi.x, axes.point(2.0, 0.0).x, 0.06);
    // 第一支（points_）在左半边：所有点的 x 都应 ≤ axes.point(-0.5, 0).x
    for (const Vec2& p : hyper->world_points()) {
        CHECK(p.x <= axes.point(-0.5, 0.0).x + 1e-3);
    }
    CHECK(!hyper->extra_paths().empty());                        // 右支作为附加路径
    // NaN 区域：√(1−x²) 只在 [-1,1] 有定义
    auto upper = axes.plot_function([](double x) { return std::sqrt(1.0 - x * x); }, -2.0, 2.0,
                                    YELLOW, 0.04f, 400);
    CHECK(upper.get_width() <= 4.02f);
    CHECK_NEAR(upper.get_width(), 4.0, 0.06);

    // 参数曲线（圆）
    auto para = axes.plot_parametric([](double t) {
        return Vec2{static_cast<float>(std::cos(t)), static_cast<float>(std::sin(t))};
    }, 0.0, 2.0 * kPi, CYAN, 0.04f, 128);
    CHECK_NEAR(para.get_center().x, axes.point(0.0, 0.0).x, 1e-2);
    CHECK_NEAR(para.get_width(), 4.0, 0.06);
    CHECK_NEAR(para.get_height(), 4.0, 0.06);

    // 隐函数曲线：x² + y² = 1
    auto implicit = axes.plot_implicit(
        [](double x, double y) { return x * x + y * y - 1.0; }, ORANGE, 0.04f, 96);
    CHECK(static_cast<bool>(implicit));
    CHECK_NEAR(implicit.get_center().x, axes.point(0.0, 0.0).x, 0.12);
    CHECK_NEAR(implicit.get_center().y, axes.point(0.0, 0.0).y, 0.12);
    CHECK_NEAR(implicit.get_width(), 4.0, 0.2);
    CHECK_NEAR(implicit.get_height(), 4.0, 0.2);

    // 标签
    auto label = axes.plot_label("A", 1.0, 2.0, 0.4f, WHITE);
    CHECK(label.get_width() > 0.0f);
    CHECK_NEAR(label->position().x, axes.point(1.0, 2.0).x, 1e-4);
    CHECK_NEAR(label->position().y, axes.point(1.0, 2.0).y, 1e-4);

    // 与 Scene 一起渲染一帧，确认返回对象可直接加入场景
    Scene scene(240, 180, 30);
    axes.add_axes_lines(WHITE, 0.02f).add_ticks(1.0, GREY, 0.06f).add_grid(1.0, DARK_GREY, 0.008f);
    scene.add(std::make_shared<Axes>(axes));
    scene.add(pt, seg, circle, tri, rect, parab, para, implicit, label);
    scene.play(Create(parab, 0.4));
    CHECK(scene.render_frame(kTmp + "/axes_plotting.png", 0.4));
}

}  // namespace

int main() {
    ensure_tmp();
    test_bezier();
    test_png_and_image();
    test_stream_lines();
    test_audio();
    test_viewports();
    test_export_extras();
    test_latex_extensions();
    test_text_shaping();
    test_capi_ext();
    test_capi_3d();
    test_gsub_gpos();
    test_angle_objects();
    test_depth_buffer();
    test_point_queries();
    test_axes_plotting();
    return mathanim_test::summary("test_new_features");
}
