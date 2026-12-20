#include "mathanim/scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <string>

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

}  // namespace

Scene::Scene(int width, int height, int fps) : fps_(fps), canvas_(width, height, background_) {
    camera_ = std::make_shared<Camera>(14.0f);  // 默认可视范围 x ∈ [-7, 7]，和 Canvas 默认一致
    camera_snapshot_ = camera_->clone();
}

Scene& Scene::set_camera(const Vec2& center, float world_width) {
    if (!camera_) return *this;
    camera_->move_to(center);
    camera_->set_world_width(world_width);
    camera_snapshot_ = camera_->clone();  // 初始镜头即快照：逐帧渲染都从这里还原
    return *this;
}

void Scene::apply_camera() {
    if (!camera_) return;
    canvas_.set_viewport(camera_->center(), camera_->world_width());
}

// ---------------------------------------------------------------------------
// 场景内容
// ---------------------------------------------------------------------------
Scene& Scene::add(MobjectPtr m) {
    if (!m) return *this;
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

    // 相机不是画面对象：由 apply_camera() 单独驱动，别把它加进 objects_
    for (const auto& t : ptr->targets()) {
        if (t && camera_ && t.get() == camera_.get()) continue;
        ensure_in_scene(t);
    }

    // 替换式形变：动画结束时把场景里的 target 换成 source（身份一起换）
    if (auto* rt = dynamic_cast<ReplacementTransform*>(ptr.get())) {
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
    }
}

// ---------------------------------------------------------------------------
// 渲染
// ---------------------------------------------------------------------------
void Scene::restore() const {
    for (std::size_t i = 0; i < objects_.size() && i < snapshots_.size(); ++i) {
        objects_[i]->copy_state_from(*snapshots_[i]);
    }
    // 相机也要还原到初始快照，否则先渲染后面的帧再回头渲染前面的帧，
    // 镜头会停在上一次留下的位置（破坏确定性渲染）
    if (camera_ && camera_snapshot_) camera_->copy_state_from(*camera_snapshot_);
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
}

bool Scene::render_frame(const std::string& path, double time) {
    const double t = (time < 0.0) ? duration() : time;
    restore();
    timeline_.apply(t);
    apply_camera();
    canvas_.clear(background_);
    renderer_.render(objects_, canvas_);
    return canvas_.save_png(path);
}

bool Scene::render_frames(const std::string& dir) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(dir), ec);

    const int frames = std::max(1, static_cast<int>(std::ceil(duration() * fps_)));
    for (int i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(fps_);
        restore();
        timeline_.apply(t);
        apply_camera();
        canvas_.clear(background_);
        renderer_.render(objects_, canvas_);
        char name[64];
        std::snprintf(name, sizeof(name), "frame_%05d.png", i);
        if (!canvas_.save_png((std::filesystem::u8path(dir) / name).string())) return false;
    }
    return true;
}

bool Scene::render(const std::string& path) {
    const std::string ext = lower_extension(path);
    const int frames = std::max(1, static_cast<int>(std::ceil(duration() * fps_)));

    // APNG：库自己就能生成，不需要外部编码器
    if (ext == ".apng") {
        std::vector<std::vector<std::uint8_t>> idats;
        idats.reserve(static_cast<std::size_t>(frames));
        for (int i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(fps_);
            restore();
            timeline_.apply(t);
            apply_camera();
            canvas_.clear(background_);
            renderer_.render(objects_, canvas_);
            idats.push_back(canvas_.to_idat_zlib());
        }
        return png::write_apng(path, idats, canvas_.width(), canvas_.height(), 1, fps_);
    }

    // 单张 PNG：输出最后一帧
    if (ext == ".png") {
        return render_frame(path, -1.0);
    }

    // 其余情况：先输出 PNG 序列
    const std::filesystem::path base = std::filesystem::u8path(path);
    const std::filesystem::path frames_dir =
        base.parent_path() / (base.stem().string() + "_frames");
    if (!render_frames(frames_dir.string())) return false;

    // MP4：交给 ffmpeg 编码（方案 §1.2 的渲染导出层）
    if (ext == ".mp4" || ext == ".webm") {
        const char* env_ffmpeg = std::getenv("MATHANIM_FFMPEG");
        const std::string ffmpeg = env_ffmpeg ? native_path(env_ffmpeg) : "ffmpeg";
        const std::string codec = (ext == ".webm") ? "libvpx-vp9" : "libx264";
        const std::string pattern = native_path(frames_dir.string()) + "\\frame_%05d.png";
        const std::string args = "-y -hide_banner -loglevel error -framerate " +
                                 std::to_string(fps_) + " -i \"" + pattern +
                                 "\" -c:v " + codec + " -pix_fmt yuv420p -crf 18 \"" +
                                 native_path(path) + "\"";
        return run_external(ffmpeg, args);
    }

    return true;
}

}  // namespace mathanim
