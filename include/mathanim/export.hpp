#pragma once

// ---------------------------------------------------------------------------
// 符号导出宏（阶段 0 副任务：Windows 动态库必备）
//
//   编译动态库时：CMake 自动定义 MATHANIM_BUILD_SHARED 与 mathanim_EXPORTS
//   编译使用方时：两者都不定义
//
//   Linux / macOS 默认全导出；这里用 visibility("default") 是为了配合
//   -fvisibility=hidden 的构建（隐藏内部符号，只暴露 MATHANIM_API 标注的 API）。
// ---------------------------------------------------------------------------
#if defined(_WIN32) && defined(MATHANIM_BUILD_SHARED)
#  if defined(mathanim_EXPORTS)
#    define MATHANIM_API __declspec(dllexport)
#  else
#    define MATHANIM_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) && !defined(_WIN32)
#  define MATHANIM_API __attribute__((visibility("default")))
#else
#  define MATHANIM_API
#endif
