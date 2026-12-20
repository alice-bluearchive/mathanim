#pragma once

// 字体搜索目录的启动期注册
//
// 下游通过 find_package(mathanim) 引入本库时，CMake 包配置会把随库安装的
// 字体目录写进使用者的编译宏 MATHANIM_FONT_PATH。这个注册器在程序启动时
// 把该目录注册进库，于是：
//
//   * 不依赖"配置期安装前缀"——安装时用 --prefix 换目录也不会失效；
//   * 使用者不需要写任何额外代码，只要 include 了 mathanim.hpp 即可。

#include "mathanim/truetype.hpp"

#if defined(MATHANIM_FONT_PATH)

namespace mathanim {
namespace detail {

/// TU-local 注册器：inline 变量在多个 TU 里只有一份实例
struct FontPathRegistrar {
    FontPathRegistrar() { Font::add_search_path(MATHANIM_FONT_PATH); }
};

inline FontPathRegistrar g_font_path_registrar{};

}  // namespace detail
}  // namespace mathanim

#endif  // MATHANIM_FONT_PATH
