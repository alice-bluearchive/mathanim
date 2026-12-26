// 内部工具：路径与编码（不安装、不属于公开 API）
//
// 库内部一律用 UTF-8 表示路径。但在 Windows 上，窄字符的
// std::filesystem::path / std::ifstream 是按系统 ANSI 代码页解释的，
// 含中文的路径（比如 E:\文件\...）会被误解码而打不开。
// 所以统一走 to_path()：按 UTF-8 解释，再交给宽字符 API。
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#elif defined(__linux__)
#  include <unistd.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#endif

namespace mathanim {
namespace internal {

/// UTF-8 字符串 → std::filesystem::path
inline std::filesystem::path to_path(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::u8path(utf8);
#else
    return std::filesystem::path(utf8);
#endif
}

#if defined(_WIN32)
/// 宽字符串 → UTF-8
inline std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0,
                                      nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr,
                        nullptr);
    return out;
}
#endif

/// 文件是否存在
inline bool file_exists(const std::string& path) {
    std::ifstream in(to_path(path), std::ios::binary);
    return in.good();
}

/// 可执行文件所在目录（UTF-8）
inline std::string exe_dir() {
#if defined(_WIN32)
    std::wstring buf(MAX_PATH, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0 || n >= buf.size()) return {};
    buf.resize(n);
    const std::string full = wide_to_utf8(buf);
    const auto pos = full.find_last_of("\\/");
    return pos == std::string::npos ? std::string(".") : full.substr(0, pos);
#elif defined(__linux__)
    // Linux：/proc/self/exe 指向可执行文件本身（相对路径 exe 也算得准）
    char buf[4096];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return {};
    buf[n] = '\0';
    const std::string full(buf);
    const auto pos = full.find_last_of('/');
    return pos == std::string::npos ? std::string(".") : full.substr(0, pos);
#elif defined(__APPLE__)
    // macOS：_NSGetExecutablePath 首次调用返回所需缓冲区大小，第二次取真实路径
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size == 0) return {};
    std::vector<char> buf(size + 1, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
    std::error_code ec;
    const std::filesystem::path exe = std::filesystem::weakly_canonical(
        std::filesystem::path(buf.data()), ec);
    const std::filesystem::path dir = ec ? std::filesystem::path(buf.data()).parent_path()
                                         : exe.parent_path();
    return dir.empty() ? std::string(".") : dir.string();
#else
    return {};
#endif
}

}  // namespace internal
}  // namespace mathanim
