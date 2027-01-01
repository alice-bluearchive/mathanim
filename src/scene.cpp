#include "mathanim/scene.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "mathanim/bezier.hpp"
#include "mathanim/gif.hpp"

namespace mathanim {


#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace {

/// 启动外部程序（ffmpeg 等）并等待结束。
///
/// 不用 std::system()：cmd.exe 对"以引号开头"的命令行会按最后一个引号切分程序路径，
/// 带引号的 exe 路径会直接失效。这里直接用 CreateProcessW，路径与参数都不会被 shell 改写。
bool run_external(const std::string& exe_path, const std::string& args) {
#if defined(_WIN32)
    std::string command = "\"" + exe_path + "\" " + args;

    const int wide_len =
        MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, nullptr, 0);
    if (wide_len <= 0) return false;
    std::wstring wide(static_cast<std::size_t>(wide_len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, wide.data(), wide_len);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, wide.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si,
                        &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exit_code == 0;
#else
    const std::string cmd = "\"" + exe_path + "\" " + args;
    return std::system(cmd.c_str()) == 0;
#endif
}

}  // namespace

namespace {

/// Windows 上 cmd.exe 不接受正斜杠路径，调用外部程序前统一转成反斜杠
std::string native_path(const std::string& path) {
#if defined(_WIN32)
    std::string out = path;
    for (char& c : out) {
        if (c == '/') c = '\\';
    }
    return out;
#else
    return path;
#endif
}

std::string lower_extension(const std::string& path) {
    const std::filesystem::path p = std::filesystem::u8path(path);
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

/// Manim 风格的渲染日志：设置 MATHANIM_QUIET=1 可关闭全部进度输出
bool quiet_output() {
    const char* q = std::getenv("MATHANIM_QUIET");
    return q != nullptr && q[0] != '\0' && q[0] != '0';
}

/// 两个 3D 视角是否完全相同（用于避免每帧重复重投影）
bool same_view(const View3D& a, const View3D& b) {
    return a.target.x == b.target.x && a.target.y == b.target.y && a.target.z == b.target.z &&
           a.yaw_deg == b.yaw_deg && a.pitch_deg == b.pitch_deg && a.distance == b.distance &&
           a.fov_deg == b.fov_deg && a.viewport.x == b.viewport.x && a.viewport.y == b.viewport.y;
}

/// 进度条（一行覆盖刷新，\r 回行首）：
///   `  Rendering [####........]  42%  180/429   2.31s  eta  3.15s  78.0 fps`
void print_progress(const char* label, int done, int total, double elapsed_s) {
    if (quiet_output()) return;
    const int width = 28;
    const int filled =
        total > 0 ? static_cast<int>(static_cast<long long>(done) * width / total) : width;
    std::string bar(static_cast<std::size_t>(std::max(0, filled)), '#');
    bar.append(static_cast<std::size_t>(std::max(0, width - filled)), '.');
    const int pct =
        total > 0 ? static_cast<int>(static_cast<long long>(done) * 100 / total) : 100;
    const double fps = elapsed_s > 1e-6 ? static_cast<double>(done) / elapsed_s : 0.0;
    std::printf("\r  %-9s [%s] %3d%%  %d/%d  %6.2fs", label, bar.c_str(), pct, done, total,
                elapsed_s);
    if (total > 0 && done < total && done > 0 && elapsed_s > 1e-6) {
        const double eta = elapsed_s / static_cast<double>(done) *
                           static_cast<double>(total - done);
        std::printf("  eta %6.2fs  %.1f fps", eta, fps);
    } else if (done >= total && elapsed_s > 1e-6) {
        std::printf("  (%.1f fps)", fps);
    }
    std::fflush(stdout);
}

}  // namespace

Scene::Scene(int width, int height, int fps) : fps_(fps), canvas_(width, height, background_) {
    camera_ = std::make_shared<Camera>(14.0f);  // 默认可视范围 x ∈ [-7, 7]，和 Canvas 默认一致
    camera_snapshot_ = camera_->clone();
    view3d_ = std::make_shared<View3D>();
    view3d_snapshot_ = std::make_shared<View3D>(*view3d_);
    renderer_.set_background(background_);
}

// ---------------------------------------------------------------------------
// 3D 相机（场景级）与深度雾化
// ---------------------------------------------------------------------------
void Scene::bind_view3d(MobjectPtr m) {
    auto* o3 = dynamic_cast<Object3D*>(m.get());
    if (!o3 || !view3d_) return;
    if (!view3d_explicit_ && !view3d_bound_) {
        // 场景视角默认采纳第一个加入的 3D 对象自带的视角（兼容"每个对象传自己的 view"）
        *view3d_ = o3->view();
        *view3d_snapshot_ = o3->view();
        view3d_bound_ = true;
        return;
    }
    if (!same_view(o3->view(), *view3d_)) o3->set_view(*view3d_);
}

void Scene::bind_animation_view(const std::shared_ptr<Animation>& ptr) {
    if (!ptr || !view3d_) return;
    if (!view3d_explicit_ && !view3d_bound_) {
        // 场景还没绑定视角：用 Orbit 的第一个 3D 目标对象的视角作为场景视角
        ptr->for_each([this](Animation& anim) {
            auto* orbit = dynamic_cast<Orbit*>(&anim);
            if (!orbit) return;
            for (const MobjectPtr& t : orbit->targets()) {
                if (const auto* o3 = dynamic_cast<const Object3D*>(t.get())) {
                    *view3d_ = o3->view();
                    *view3d_snapshot_ = o3->view();
                    view3d_bound_ = true;
                    break;
                }
            }
        });
    }
    ptr->for_each([this](Animation& anim) {
        if (auto* orbit = dynamic_cast<Orbit*>(&anim)) orbit->bind_scene_view(view3d_);
    });
}

void Scene::sync_view3d() {
    if (!view3d_) return;
    for (const auto& o : objects_) {
        auto* o3 = dynamic_cast<Object3D*>(o.get());
        if (o3 && !same_view(o3->view(), *view3d_)) o3->set_view(*view3d_);
    }
}

Scene& Scene::set_camera_orientation(const View3D& view) {
    if (!view3d_) return *this;
    view3d_explicit_ = true;
    view3d_bound_ = true;
    *view3d_ = view;
    *view3d_snapshot_ = view;
    sync_view3d();
    // 快照里也同步新视角，避免每帧 restore 后再重投影一次
    for (std::size_t i = 0; i < objects_.size() && i < snapshots_.size(); ++i) {
        if (dynamic_cast<Object3D*>(objects_[i].get()) && snapshots_[i]) {
            snapshots_[i]->copy_state_from(*objects_[i]);
        }
    }
    return *this;
}

Scene& Scene::set_camera_orientation(float yaw_deg, float pitch_deg) {
    View3D v = view3d_ ? *view3d_ : View3D{};
    v.yaw_deg = yaw_deg;
    v.pitch_deg = std::clamp(pitch_deg, -85.0f, 85.0f);
    return set_camera_orientation(v);
}

Scene& Scene::set_fog(float near_depth, float far_depth, float strength) {
    renderer_.set_fog(near_depth, far_depth, strength);
    return *this;
}

Scene& Scene::clear_fog() {
    renderer_.clear_fog();
    return *this;
}

Scene& Scene::set_depth_buffer(bool on) {
    renderer_.set_depth_buffer(on);
    canvas_.enable_depth_buffer(on);  // 深度缓冲在 clear() 时重置
    return *this;
}

Scene& Scene::set_camera(const Vec2& center, float world_width) {
    if (!camera_) return *this;
    camera_->move_to(center);
    camera_->set_world_width(world_width);
    camera_snapshot_ = camera_->clone();  // 初始镜头即快照：逐帧渲染都从这里还原
    return *this;
}

Scene& Scene::focus_on(MobjectPtr target, float buff, double duration) {
    const float aspect = static_cast<float>(canvas_.width()) /
                         static_cast<float>(std::max(1, canvas_.height()));
    return play(FocusOn(camera_, std::move(target), buff, duration, aspect));
}

void Scene::apply_camera() {
    if (!camera_) return;
    canvas_.set_viewport(camera_->center(), camera_->world_width());
}

void Scene::render_current_frame(double t) {
    restore();
    timeline_.apply(t);
    sync_view3d();
    apply_updaters(t);
    apply_camera();
    canvas_.clear(background_);
    renderer_.render(objects_, canvas_);
    draw_viewports();
    draw_overlays();
}

// ---------------------------------------------------------------------------
// 场景内容
// ---------------------------------------------------------------------------
Scene& Scene::add(MobjectPtr m) {
    if (!m) return *this;
    bind_view3d(m);
    objects_.push_back(m);
    snapshots_.push_back(m->clone());
    return *this;
}

Scene& Scene::remove(MobjectPtr m) {
    for (std::size_t i = 0; i < objects_.size(); ++i) {
        if (objects_[i] == m) {
            objects_.erase(objects_.begin() + static_cast<std::ptrdiff_t>(i));
            snapshots_.erase(snapshots_.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    return *this;
}

Scene& Scene::clear_scene() {
    objects_.clear();
    snapshots_.clear();
    if (!view3d_explicit_ && view3d_) {
        *view3d_ = View3D{};
        *view3d_snapshot_ = View3D{};
        view3d_bound_ = false;
    }
    return *this;
}

void Scene::ensure_in_scene(MobjectPtr m) {
    if (!m) return;
    for (const auto& o : objects_) {
        if (o == m) return;
    }
    add(m);
}

// ---------------------------------------------------------------------------
// 播放
// ---------------------------------------------------------------------------
void Scene::register_animation(const std::shared_ptr<Animation>& ptr) {
    if (!ptr) return;

    // 相机不是画面对象：由 apply_camera() 单独驱动，别把它加进 objects_。
    // 任何 Camera（含 ZoomedScene 的取景相机 / 分屏相机）都不该进画面对象列表。
    for (const auto& t : ptr->targets()) {
        if (!t || dynamic_cast<Camera*>(t.get()) != nullptr) continue;
        if (in_viewport(t.get())) continue;  // 分屏对象只属于视口，不进主画面
        ensure_in_scene(t);
    }

    // 替换式形变：动画结束时把场景里的 target 换成 source（身份一起换）。
    // 递归到子动画：Succession 等组合里嵌套的 ReplacementTransform 也要换人。
    ptr->for_each([this](Animation& anim) {
        auto* rt = dynamic_cast<ReplacementTransform*>(&anim);
        if (!rt) return;
        MobjectPtr target = rt->targets().empty() ? nullptr : rt->targets()[0];
        MobjectPtr source = rt->source();
        rt->set_on_finish([this, target, source]() {
            for (std::size_t i = 0; i < objects_.size(); ++i) {
                if (objects_[i] == target && source) {
                    objects_[i] = source;
                    snapshots_[i] = source->clone();
                    break;
                }
            }
        });
    });
}

// ---------------------------------------------------------------------------
// 渲染
// ---------------------------------------------------------------------------
void Scene::restore() {
    for (std::size_t i = 0; i < objects_.size() && i < snapshots_.size(); ++i) {
        objects_[i]->copy_state_from(*snapshots_[i]);
    }
    // 相机也要还原到初始快照，否则先渲染后面的帧再回头渲染前面的帧，
    // 镜头会停在上一次留下的位置（破坏确定性渲染）
    if (camera_ && camera_snapshot_) camera_->copy_state_from(*camera_snapshot_);
    // 3D 视角同理：先回到初始视角，时间轴推进里的 Orbit 再把它转到 t 时刻的角度
    if (view3d_ && view3d_snapshot_) *view3d_ = *view3d_snapshot_;
    restore_extra();
    // 分屏视口：对象与各自相机也要还原（保证乱序渲染确定性）
    for (auto& vp : viewports_) {
        if (vp.camera && vp.camera_snapshot) vp.camera->copy_state_from(*vp.camera_snapshot);
        for (std::size_t i = 0; i < vp.objects.size() && i < vp.snapshots.size(); ++i) {
            if (vp.objects[i] && vp.snapshots[i]) {
                vp.objects[i]->copy_state_from(*vp.snapshots[i]);
            }
        }
    }
}

void Scene::apply_updaters(double t) {
    struct Walker {
        static void run(Mobject& m, double time) {
            m.update_at(time);
            for (const auto& c : m.children()) {
                if (c) run(*c, time);
            }
        }
    };
    std::vector<Mobject*> walked;
    auto run = [&](MobjectPtr o) {
        if (!o) return;
        if (std::find(walked.begin(), walked.end(), o.get()) != walked.end()) return;
        walked.push_back(o.get());
        Walker::run(*o, t);
    };
    for (const auto& o : objects_) run(o);
    for (const auto& vp : viewports_) {
        for (const auto& o : vp.objects) run(o);
    }
}

// ---------------------------------------------------------------------------
// 分屏 / 多相机视口
// ---------------------------------------------------------------------------
Scene& Scene::add_viewport(int x, int y, int width, int height,
                           std::shared_ptr<Camera> camera, std::vector<MobjectPtr> objects,
                           const Color& background, const Color& border, float border_width) {
    Viewport vp;
    vp.x = x;
    vp.y = y;
    vp.width = std::max(0, width);
    vp.height = std::max(0, height);
    vp.background = background;
    vp.border = border;
    vp.border_width = std::max(0.0f, border_width);
    vp.camera = camera ? std::move(camera) : std::make_shared<Camera>(14.0f);
    vp.camera_snapshot = vp.camera->clone();
    for (auto& o : objects) {
        if (!o) continue;
        bind_view3d(o);
        vp.objects.push_back(o);
        vp.snapshots.push_back(o->clone());
    }
    viewports_.push_back(std::move(vp));
    return *this;
}

Scene& Scene::clear_viewports() {
    viewports_.clear();
    return *this;
}

bool Scene::in_viewport(const Mobject* m) const {
    if (!m) return false;
    for (const auto& vp : viewports_) {
        for (const auto& o : vp.objects) {
            if (o.get() == m) return true;
        }
    }
    return false;
}

void Scene::draw_viewports() {
    for (const auto& vp : viewports_) {
        if (vp.width <= 1 || vp.height <= 1 || !vp.camera) continue;
        Canvas sub(vp.width, vp.height, vp.background);
        sub.set_viewport(vp.camera->center(), vp.camera->world_width());
        renderer_.render(vp.objects, sub);
        canvas_.blit(sub, vp.x, vp.y);
        if (vp.border_width > 0.0f) {
            canvas_.stroke_rect_px(vp.x, vp.y, vp.x + vp.width - 1, vp.y + vp.height - 1,
                                   vp.border_width, vp.border);
        }
    }
}

// ---------------------------------------------------------------------------
// 音频
// ---------------------------------------------------------------------------
Scene& Scene::add_sound(const std::string& path, double start_time, double volume) {
    AudioClip clip;
    if (read_wav(path, clip.samples, clip.sample_rate, clip.channels)) {
        clip.start_time = std::max(0.0, start_time);
        clip.volume = std::max(0.0, volume);
        audio_.push_back(std::move(clip));
    }
    return *this;
}

Scene& Scene::add_sine_wave(double freq, double start_time, double duration, double volume,
                            int waveform) {
    AudioClip clip;
    clip.sample_rate = 44100;
    clip.channels = 2;
    clip.samples = synthesize_wave(freq, duration, waveform, clip.sample_rate, clip.channels, 0.45);
    clip.start_time = std::max(0.0, start_time);
    clip.volume = std::max(0.0, volume);
    if (!clip.samples.empty()) audio_.push_back(std::move(clip));
    return *this;
}

Scene& Scene::clear_audio() {
    audio_.clear();
    return *this;
}

double Scene::audio_duration() const { return audio_mix_duration(audio_); }

bool Scene::render_audio(const std::string& path) const {
    if (audio_.empty()) return false;
    const std::vector<float> mixed = mix_audio(audio_, 44100, 2);
    if (mixed.empty()) return false;
    return write_wav(path, mixed, 44100, 2);
}

Scene& Scene::set_key_callback(KeyCallback cb) {
    key_callback_ = std::move(cb);
    return *this;
}

Scene& Scene::set_mouse_callback(MouseCallback cb) {
    mouse_callback_ = std::move(cb);
    return *this;
}

void Scene::settle() {
    // 已加入时间轴的动画都播完了，把对象推进到它们的结束状态。
    // 不调用 finalize()：ReplacementTransform 的"换人"要等到真正渲染时
    // 动画结束的那一刻才发生。
    //
    // 只结算"上次结算之后新加入"的动画：之前结算过的再 interpolate(1.0) 一遍
    // 结果一样，但 play 很多次时 O(n²) → O(n)。
    const auto& anims = timeline_.animations();
    for (std::size_t i = settled_count_; i < anims.size(); ++i) {
        if (anims[i]) anims[i]->interpolate(1.0);
    }
    settled_count_ = anims.size();
    // Orbit 结束时会把新角度写回场景视角；这里同步给所有 3D 对象（含标签）
    sync_view3d();
}

bool Scene::render_frame(const std::string& path, double time) {
    const double t = (time < 0.0) ? duration() : time;
    render_current_frame(t);
    return canvas_.save_png(path);
}

bool Scene::render_frames(const std::string& dir, bool resume) {
    std::error_code ec;
    const std::filesystem::path dir_path = std::filesystem::u8path(dir);
    std::filesystem::create_directories(dir_path, ec);

    const int frames = std::max(1, static_cast<int>(std::ceil(duration() * fps_)));
    const auto t0 = std::chrono::steady_clock::now();
    const int step = std::max(1, frames / 20);
    print_progress("Rendering", 0, frames, 0.0);
    for (int i = 0; i < frames; ++i) {
        char name[64];
        std::snprintf(name, sizeof(name), "frame_%05d.png", i);
        const std::filesystem::path frame_path = dir_path / name;
        if (resume) {
            std::error_code fec;
            if (std::filesystem::exists(frame_path, fec) &&
                std::filesystem::file_size(frame_path, fec) > 0) {
                if ((i + 1) % step == 0 || i + 1 == frames) {
                    const double el = std::chrono::duration<double>(
                                          std::chrono::steady_clock::now() - t0)
                                          .count();
                    print_progress("Rendering", i + 1, frames, el);
                }
                continue;
            }
        }
        const double t = static_cast<double>(i) / static_cast<double>(fps_);
        render_current_frame(t);
        if (!canvas_.save_png(frame_path.string())) {
            if (!quiet_output()) std::printf("\n");
            return false;
        }
        if ((i + 1) % step == 0 || i + 1 == frames) {
            const double el =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            print_progress("Rendering", i + 1, frames, el);
        }
    }
    if (!quiet_output()) std::printf("\n");
    return true;
}

bool Scene::render(const std::string& path) {
    const std::string ext = lower_extension(path);
    const int frames = std::max(1, static_cast<int>(std::ceil(duration() * fps_)));
    const auto t0 = std::chrono::steady_clock::now();
    auto elapsed = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };
    if (!quiet_output()) {
        std::printf("Rendering %dx%d @ %d fps  ·  %d frames  ·  %.2f s  →  %s\n",
                    canvas_.width(), canvas_.height(), fps_, frames, duration(), path.c_str());
        std::fflush(stdout);
    }

    // APNG：库自己就能生成，不需要外部编码器
    if (ext == ".apng") {
        std::vector<std::vector<std::uint8_t>> idats;
        idats.reserve(static_cast<std::size_t>(frames));
        const int step = std::max(1, frames / 20);
        print_progress("Encoding", 0, frames, 0.0);
        for (int i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(fps_);
            render_current_frame(t);
            idats.push_back(canvas_.to_idat_zlib());
            if ((i + 1) % step == 0 || i + 1 == frames) {
                print_progress("Encoding", i + 1, frames, elapsed());
            }
        }
        const bool ok = png::write_apng(path, idats, canvas_.width(), canvas_.height(), 1, fps_,
                                        canvas_.transparent());
        if (!quiet_output()) {
            std::printf("\nFile ready at '%s'  (%.2f s)\n", path.c_str(), elapsed());
            std::fflush(stdout);
        }
        return ok;
    }

    // GIF：自研 LZW 编码（6×6×6 固定调色板 + 循环）
    if (ext == ".gif") {
        std::vector<std::vector<std::uint8_t>> frames_rgba;
        frames_rgba.reserve(static_cast<std::size_t>(frames));
        const int step = std::max(1, frames / 20);
        print_progress("Encoding", 0, frames, 0.0);
        for (int i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(fps_);
            render_current_frame(t);
            frames_rgba.push_back(canvas_.pixels());
            if ((i + 1) % step == 0 || i + 1 == frames) {
                print_progress("Encoding", i + 1, frames, elapsed());
            }
        }
        const bool ok = gif::write_gif(path, frames_rgba, canvas_.width(), canvas_.height(),
                                       static_cast<double>(fps_));
        if (!quiet_output()) {
            std::printf("\nFile ready at '%s'  (%.2f s)\n", path.c_str(), elapsed());
            std::fflush(stdout);
        }
        return ok;
    }

    // 单张 PNG：输出最后一帧
    if (ext == ".png") {
        const bool ok = render_frame(path, -1.0);
        if (ok && !quiet_output()) {
            std::printf("File ready at '%s'  (%dx%d, %.2f s)\n", path.c_str(), canvas_.width(),
                        canvas_.height(), elapsed());
            std::fflush(stdout);
        }
        return ok;
    }

    // 其余情况：先输出 PNG 序列
    const std::filesystem::path base = std::filesystem::u8path(path);
    const std::filesystem::path frames_dir =
        base.parent_path() / (base.stem().string() + "_frames");
    if (!render_frames(frames_dir.string(), resume_frames_)) return false;

    // MP4 / WebM：交给 ffmpeg 编码（方案 §1.2 的渲染导出层）；有音轨时二次混流
    if (ext == ".mp4" || ext == ".webm") {
        const char* env_ffmpeg = std::getenv("MATHANIM_FFMPEG");
        const std::string ffmpeg = env_ffmpeg ? native_path(env_ffmpeg) : "ffmpeg";
        const std::string codec = (ext == ".webm") ? "libvpx-vp9" : "libx264";
#if defined(_WIN32)
        const std::string pattern = native_path(frames_dir.string()) + "\\frame_%05d.png";
#else
        const std::string pattern = frames_dir.string() + "/frame_%05d.png";
#endif
        const bool with_audio = !audio_.empty();
        if (!quiet_output()) {
            std::printf("  Encoding  %s (%s%s)\n", path.c_str(), codec,
                        with_audio ? " + audio mix" : "");
            std::fflush(stdout);
        }
        const std::filesystem::path video_path =
            with_audio ? frames_dir / (std::string("video_noaudio") + ext)
                       : std::filesystem::u8path(path);
        const std::string video_u8 = video_path.u8string();
        const std::string args = "-y -hide_banner -loglevel error -framerate " +
                                 std::to_string(fps_) + " -i \"" + pattern +
                                 "\" -c:v " + codec + " -pix_fmt yuv420p -crf 18 \"" +
                                 native_path(video_u8) + "\"";
        bool ok = run_external(ffmpeg, args);
        if (ok && with_audio) {
            const std::filesystem::path wav_path = frames_dir / "audio.wav";
            if (!render_audio(wav_path.u8string())) {
                ok = false;
            } else {
                const std::string acodec = (ext == ".webm") ? "libopus" : "aac";
                const std::string args2 = "-y -hide_banner -loglevel error -i \"" +
                                          native_path(video_u8) + "\" -i \"" +
                                          native_path(wav_path.u8string()) +
                                          "\" -c:v copy -c:a " + acodec +
                                          " -b:a 192k -shortest \"" + native_path(path) + "\"";
                ok = run_external(ffmpeg, args2);
                std::error_code rec;
                std::filesystem::remove(video_path, rec);
            }
        }
        if (ok && !quiet_output()) {
            std::printf("File ready at '%s'  (%dx%d, %d frames, %.2f s)\n", path.c_str(),
                        canvas_.width(), canvas_.height(), frames, elapsed());
            std::fflush(stdout);
        }
        return ok;
    }

    // 未知扩展名：帧序列已写出，返回成功
    if (!quiet_output()) {
        std::printf("Frames written to '%s'  (%d frames, %.2f s)\n", frames_dir.u8string().c_str(),
                    frames, elapsed());
    }
    return true;
}

// ---------------------------------------------------------------------------
// ThreeDScene
// ---------------------------------------------------------------------------
ThreeDScene::ThreeDScene(int width, int height, int fps) : Scene(width, height, fps) {}

ThreeDScene& ThreeDScene::set_camera_orientation(float yaw_deg, float pitch_deg) {
    Scene::set_camera_orientation(yaw_deg, pitch_deg);
    return *this;
}

ThreeDScene& ThreeDScene::set_camera_orientation(const View3D& view) {
    Scene::set_camera_orientation(view);
    return *this;
}

ThreeDScene& ThreeDScene::move_camera(float yaw_deg, float pitch_deg, double duration) {
    // 空 targets 的 Orbit：只驱动场景级 3D 视角，Scene 每帧同步给所有 3D 对象
    play(Orbit({}, yaw_deg, pitch_deg, duration));
    return *this;
}

// ---------------------------------------------------------------------------
// MovingCameraScene
// ---------------------------------------------------------------------------
MovingCameraScene::MovingCameraScene(int width, int height, int fps)
    : Scene(width, height, fps) {}

MovingCameraScene& MovingCameraScene::move_camera(const Vec2& center, float world_width,
                                                  double duration) {
    play(CameraTo(camera_, center, world_width, duration));
    return *this;
}

MovingCameraScene& MovingCameraScene::focus_on(MobjectPtr target, float buff, double duration) {
    const float aspect = static_cast<float>(canvas_.width()) /
                         static_cast<float>(std::max(1, canvas_.height()));
    play(FocusOn(camera_, std::move(target), buff, duration, aspect));
    return *this;
}

MovingCameraScene& MovingCameraScene::reset_camera() {
    Scene::set_camera(Vec2{0.0f, 0.0f}, camera_ ? camera_->base_width() : 14.0f);
    return *this;
}

// ---------------------------------------------------------------------------
// ZoomedScene
// ---------------------------------------------------------------------------
ZoomedScene::ZoomedScene(int width, int height, int fps) : Scene(width, height, fps) {
    const float base = camera_ ? camera_->base_width() : 14.0f;
    zoomed_camera_ = std::make_shared<Camera>(base);
    zoomed_snapshot_ = zoomed_camera_->clone();
}

ZoomedScene& ZoomedScene::set_zoom_factor(float factor) {
    zoom_factor_ = std::clamp(factor, 0.1f, 20.0f);
    if (zooming_active_) sync_zoomed_camera();
    return *this;
}

ZoomedScene& ZoomedScene::set_zoom_window(int x, int y, int w, int h) {
    window_custom_ = true;
    win_x_ = x;
    win_y_ = y;
    win_w_ = std::max(0, w);
    win_h_ = std::max(0, h);
    if (zooming_active_) sync_zoomed_camera();
    return *this;
}

ZoomedScene& ZoomedScene::set_zoom_border(const Color& color, float width_px) {
    border_color_ = color;
    border_width_ = std::max(0.0f, width_px);
    return *this;
}

void ZoomedScene::compute_zoom_window(int& wx, int& wy, int& ww, int& wh) const {
    const int W = canvas_.width();
    const int H = canvas_.height();
    if (window_custom_) {
        wx = win_x_;
        wy = win_y_;
        ww = win_w_;
        wh = win_h_;
    } else {
        ww = std::max(8, static_cast<int>(static_cast<float>(W) * 0.28f));
        wh = std::max(8, static_cast<int>(static_cast<float>(ww) * static_cast<float>(H) /
                                         static_cast<float>(std::max(1, W))));
        const int margin = std::max(4, W / 60);
        wx = W - ww - margin;
        wy = margin;
    }
    wx = std::clamp(wx, 0, std::max(0, W - 1));
    wy = std::clamp(wy, 0, std::max(0, H - 1));
    ww = std::min(ww, W - wx);
    wh = std::min(wh, H - wy);
}

void ZoomedScene::sync_zoomed_camera() {
    if (!zoomed_camera_ || !camera_) return;
    int wx = 0, wy = 0, ww = 0, wh = 0;
    compute_zoom_window(wx, wy, ww, wh);
    const float W = static_cast<float>(std::max(1, canvas_.width()));
    const float ratio = static_cast<float>(ww) / W;
    // 放大框像素/单位 = zoom_factor × 主画面像素/单位：
    // 框内可视世界宽度 = 主画面宽度 × (窗口占屏比) ÷ 放大倍率
    zoomed_camera_->move_to(camera_->center());
    zoomed_camera_->set_world_width(camera_->world_width() * ratio / zoom_factor_);
    zoomed_snapshot_ = zoomed_camera_->clone();
}

ZoomedScene& ZoomedScene::activate_zooming(bool activate) {
    if (activate) {
        if (!zooming_active_) {
            sync_zoomed_camera();
            zooming_active_ = true;
        }
    } else {
        zooming_active_ = false;
    }
    return *this;
}

ZoomedScene& ZoomedScene::set_zoomed_camera(const Vec2& center, float world_width) {
    if (!zoomed_camera_) return *this;
    zoomed_camera_->move_to(center);
    if (world_width > 0.0f) zoomed_camera_->set_world_width(world_width);
    zoomed_snapshot_ = zoomed_camera_->clone();
    return *this;
}

ZoomedScene& ZoomedScene::move_zoomed_camera(const Vec2& center, float world_width,
                                             double duration) {
    if (!zooming_active_) activate_zooming(true);
    play(CameraTo(zoomed_camera_, center, world_width, duration));
    return *this;
}

void ZoomedScene::restore_extra() {
    if (zoomed_camera_ && zoomed_snapshot_) zoomed_camera_->copy_state_from(*zoomed_snapshot_);
}

void ZoomedScene::draw_overlays() {
    if (!zooming_active_ || !zoomed_camera_) return;
    int wx = 0, wy = 0, ww = 0, wh = 0;
    compute_zoom_window(wx, wy, ww, wh);
    if (ww <= 1 || wh <= 1) return;

    // 用取景相机把同一场景重画到独立小画布（放大 + 自动裁剪在框内）
    Canvas zoom(ww, wh, background_);
    zoom.set_viewport(zoomed_camera_->center(), zoomed_camera_->world_width());
    renderer_.render(objects_, zoom);
    canvas_.blit(zoom, wx, wy);
    if (border_width_ > 0.0f) {
        canvas_.stroke_rect_px(wx, wy, wx + ww - 1, wy + wh - 1, border_width_, border_color_);
    }
}

}  // namespace mathanim
