cmake_minimum_required(VERSION 3.20)
project(mathanim VERSION 0.2.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# 顶层构建脚本
#
# 产物（方案 §4.4）：
#   ① 静态库  → libmathanim.a / mathanim.lib
#   ② 动态库  → libmathanim.so / mathanim.dll (+ libmathanim.dll.a)
#   ③ 示例与测试
#   ④ install 规则 + mathanimConfig.cmake（下游 find_package(mathanim)）
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(MATHANIM_BUILD_EXAMPLES "Build example programs" ON)
option(MATHANIM_BUILD_TESTS "Build unit tests" ON)
option(MATHANIM_ENABLE_SDL2 "Enable SDL2 real-time preview window (optional third-party)" OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(MATHANIM_SOURCES
    src/mobject.cpp
    src/shapes.cpp
    src/animation.cpp
    src/timeline.cpp
    src/canvas.cpp
    src/png.cpp
    src/renderer.cpp
    src/scene.cpp
    src/axes.cpp
    src/camera.cpp
    src/space3d.cpp
    src/truetype.cpp
    src/text.cpp
    src/value.cpp
    src/table.cpp
    src/bezier.cpp
    src/audio.cpp
    src/image.cpp
    src/svg.cpp
    src/gif.cpp
    src/preview.cpp
    src/capi.cpp
    src/paths.hpp
)

set(MATHANIM_PUBLIC_HEADERS
    include/mathanim/mathanim.hpp
    include/mathanim/export.hpp
    include/mathanim/color.hpp
    include/mathanim/mobject.hpp
    include/mathanim/shapes.hpp
    include/mathanim/easing.hpp
    include/mathanim/animation.hpp
    include/mathanim/timeline.hpp
    include/mathanim/icanvas.hpp
    include/mathanim/canvas.hpp
    include/mathanim/png.hpp
    include/mathanim/renderer.hpp
    include/mathanim/scene.hpp
    include/mathanim/axes.hpp
    include/mathanim/camera.hpp
    include/mathanim/space3d.hpp
    include/mathanim/style.hpp
    include/mathanim/truetype.hpp
    include/mathanim/font_bootstrap.hpp
    include/mathanim/text.hpp
    include/mathanim/value.hpp
    include/mathanim/table.hpp
    include/mathanim/config.hpp
    include/mathanim/bezier.hpp
    include/mathanim/audio.hpp
    include/mathanim/image.hpp
    include/mathanim/gif.hpp
    include/mathanim/capi.h
)

# 版本号（阶段 4 副任务：语义化版本）
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/mathanim/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/mathanim/version.hpp
    @ONLY
)

set(MATHANIM_INCLUDE_DIRS
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# ---------------------------------------------------------------------------
# ① 静态库
# ---------------------------------------------------------------------------
add_library(mathanim_static STATIC ${MATHANIM_SOURCES})
set_target_properties(mathanim_static PROPERTIES
    OUTPUT_NAME mathanim
    VERSION ${PROJECT_VERSION}
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
target_include_directories(mathanim_static PUBLIC ${MATHANIM_INCLUDE_DIRS})
target_compile_features(mathanim_static PUBLIC cxx_std_17)

# ---------------------------------------------------------------------------
# ② 动态库（Windows 用导出宏，Linux/macOS 走 default visibility）
# ---------------------------------------------------------------------------
add_library(mathanim_shared SHARED ${MATHANIM_SOURCES})
set_target_properties(mathanim_shared PROPERTIES
    OUTPUT_NAME mathanim
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
target_include_directories(mathanim_shared PUBLIC ${MATHANIM_INCLUDE_DIRS})
target_compile_features(mathanim_shared PUBLIC cxx_std_17)
# 编译本库时导出符号；下游链接动态库时按 dllimport 导入
target_compile_definitions(mathanim_shared
    PRIVATE MATHANIM_BUILD_SHARED mathanim_EXPORTS
    INTERFACE MATHANIM_BUILD_SHARED
)

# 便捷别名
add_library(mathanim::mathanim ALIAS mathanim_static)
add_library(mathanim::mathanim_static ALIAS mathanim_static)
add_library(mathanim::mathanim_shared ALIAS mathanim_shared)

# ---------------------------------------------------------------------------
# 可选 SDL2 实时预览（默认 OFF，保持零第三方依赖；开启后 Scene::render_preview 可用）
# ---------------------------------------------------------------------------
if(MATHANIM_ENABLE_SDL2)
    find_package(SDL2 QUIET)
    if(SDL2_FOUND)
        set(MATHANIM_SDL2_STATUS "ON")
        message(STATUS "mathanim: SDL2 preview enabled")
        foreach(_target mathanim_static mathanim_shared)
            target_compile_definitions(${_target} PRIVATE MATHANIM_ENABLE_SDL2=1)
            target_include_directories(${_target} PUBLIC ${SDL2_INCLUDE_DIRS})
            target_link_libraries(${_target} PUBLIC ${SDL2_LIBRARIES})
        endforeach()
    else()
        set(MATHANIM_SDL2_STATUS "requested but SDL2 not found (disabled)")
        message(WARNING "MATHANIM_ENABLE_SDL2=ON 但未找到 SDL2，实时预览将不可用（仍可正常构建）")
        foreach(_target mathanim_static mathanim_shared)
            target_compile_definitions(${_target} PRIVATE MATHANIM_ENABLE_SDL2=0)
        endforeach()
    endif()
endif()
if(NOT DEFINED MATHANIM_SDL2_STATUS)
    set(MATHANIM_SDL2_STATUS "OFF (optional: -DMATHANIM_ENABLE_SDL2=ON)")
endif()

# ---------------------------------------------------------------------------
# 字体资源
#
# 文字排版需要 TrueType 字体。库自带 KaTeX 的数学字体（MIT 许可），
# 安装到 share/mathanim/fonts 下；运行时按
#   ① MATHANIM_FONT_DIR 环境变量
#   ② 可执行文件旁的 fonts/ 或 ../share/mathanim/fonts
#   ③ 编译期记录的默认目录
# 的顺序查找。
# ---------------------------------------------------------------------------
set(MATHANIM_FONT_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Main-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Math-Italic.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Size1-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Size2-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_AMS-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_SansSerif-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Main-Bold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Caligraphic-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/KaTeX_Typewriter-Regular.ttf
)

set(MATHANIM_FONT_INSTALL_DIR ${CMAKE_INSTALL_DATADIR}/mathanim/fonts)

# 字体目录在运行时会被搜索，搜索逻辑编在库内部，所以路径必须固化进库里。
# 这里用配置期的 CMAKE_INSTALL_PREFIX；如果安装时用 --prefix 换了前缀，
# 运行时还有"exe 旁边 fonts/"等兜底路径（见 src/truetype.cpp）。
get_filename_component(MATHANIM_FONT_INSTALL_ABS
    "${CMAKE_INSTALL_PREFIX}/${MATHANIM_FONT_INSTALL_DIR}" ABSOLUTE)

foreach(_target mathanim_static mathanim_shared)
    target_compile_definitions(${_target} PRIVATE
        MATHANIM_DEFAULT_FONT_DIR="${MATHANIM_FONT_INSTALL_DIR}"
        MATHANIM_FONT_PATH="${MATHANIM_FONT_INSTALL_ABS}")
endforeach()

# 构建目录里也放一份，方便直接跑示例（以及 add_subdirectory 方式的使用者：
# 他们的可执行文件在 build 目录下，运行时按"exe 旁 fonts/"就能找到）
foreach(_target mathanim_static mathanim_shared)
    add_custom_command(TARGET ${_target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/fonts
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MATHANIM_FONT_FILES} ${CMAKE_BINARY_DIR}/fonts
        VERBATIM)
endforeach()

# ---------------------------------------------------------------------------
# ③ 示例与测试
# ---------------------------------------------------------------------------
if(MATHANIM_BUILD_EXAMPLES)
    add_executable(hello examples/hello.cpp)
    target_link_libraries(hello PRIVATE mathanim_static)

    add_executable(circle_to_square examples/circle_to_square.cpp)
    target_link_libraries(circle_to_square PRIVATE mathanim_static)

    add_executable(function_graph examples/function_graph.cpp)
    target_link_libraries(function_graph PRIVATE mathanim_static)

    add_executable(math_text examples/math_text.cpp)
    target_link_libraries(math_text PRIVATE mathanim_static)

    add_executable(quadratic_formula examples/quadratic_formula.cpp)
    target_link_libraries(quadratic_formula PRIVATE mathanim_static)

    add_executable(latex_showcase examples/latex_showcase.cpp)
    target_link_libraries(latex_showcase PRIVATE mathanim_static)

    add_executable(latex_syntax examples/latex_syntax.cpp)
    target_link_libraries(latex_syntax PRIVATE mathanim_static)

    add_executable(matching_tex examples/matching_tex.cpp)
    target_link_libraries(matching_tex PRIVATE mathanim_static)

    add_executable(number_line examples/number_line.cpp)
    target_link_libraries(number_line PRIVATE mathanim_static)

    add_executable(curves_camera examples/curves_camera.cpp)
    target_link_libraries(curves_camera PRIVATE mathanim_static)

    add_executable(space3d examples/space3d.cpp)
    target_link_libraries(space3d PRIVATE mathanim_static)

    add_executable(surface3d examples/surface3d.cpp)
    target_link_libraries(surface3d PRIVATE mathanim_static)

    add_executable(style_options examples/style_options.cpp)
    target_link_libraries(style_options PRIVATE mathanim_static)

    add_executable(manim_classics examples/manim_classics.cpp)
    target_link_libraries(manim_classics PRIVATE mathanim_static)

    add_executable(extensions examples/extensions.cpp)
    target_link_libraries(extensions PRIVATE mathanim_static)

    add_executable(scene3d examples/scene3d.cpp)
    target_link_libraries(scene3d PRIVATE mathanim_static)

    add_executable(motion_and_zoom examples/motion_and_zoom.cpp)
    target_link_libraries(motion_and_zoom PRIVATE mathanim_static)

    add_executable(new_features examples/new_features.cpp)
    target_link_libraries(new_features PRIVATE mathanim_static)
endif()

if(MATHANIM_BUILD_TESTS)
    enable_testing()

    add_executable(test_math tests/test_math.cpp)
    target_link_libraries(test_math PRIVATE mathanim_static)
    add_test(NAME mathanim_math COMMAND test_math)

    add_executable(test_animation tests/test_animation.cpp)
    target_link_libraries(test_animation PRIVATE mathanim_static)
    add_test(NAME mathanim_animation COMMAND test_animation)

    add_executable(test_text tests/test_text.cpp)
    target_link_libraries(test_text PRIVATE mathanim_static)
    add_test(NAME mathanim_text COMMAND test_text)

    add_executable(test_objects tests/test_objects.cpp)
    target_link_libraries(test_objects PRIVATE mathanim_static)
    add_test(NAME mathanim_objects COMMAND test_objects)

    add_executable(test_extensions tests/test_extensions.cpp)
    target_link_libraries(test_extensions PRIVATE mathanim_static)
    add_test(NAME mathanim_extensions COMMAND test_extensions)

    add_executable(test_new_features tests/test_new_features.cpp)
    target_link_libraries(test_new_features PRIVATE mathanim_static)
    add_test(NAME mathanim_new_features COMMAND test_new_features)

    # 与 fontTools 交叉校验 TrueType 解析器（需要 tools/gen_ttf_reference.py 生成的
    # 参考 JSON，因此不是 ctest 的一部分，手动跑）
    add_executable(ttf_crosscheck tests/ttf_crosscheck.cpp)
    target_link_libraries(ttf_crosscheck PRIVATE mathanim_static)
endif()

# ---------------------------------------------------------------------------
# ④ 安装规则：下游 find_package(mathanim) 就能用
# ---------------------------------------------------------------------------
install(TARGETS mathanim_static mathanim_shared
    EXPORT mathanimTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES ${MATHANIM_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mathanim)
install(FILES
    include/mathanim/math/vec.hpp
    include/mathanim/math/matrix.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mathanim/math)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/generated/mathanim/version.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mathanim)

install(EXPORT mathanimTargets
    FILE mathanimTargets.cmake
    NAMESPACE mathanim::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mathanim)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mathanimConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/mathanimConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mathanim)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/mathanimConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/mathanimConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/mathanimConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mathanim)

# 字体随库一起安装
install(FILES ${MATHANIM_FONT_FILES} DESTINATION ${MATHANIM_FONT_INSTALL_DIR})

# README 跟着安装包一起分发
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/README.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/mathanim)

# ---------------------------------------------------------------------------
# ⑤ CPack 打包：Windows MSI（WiX Toolset v4 .NET 工具）
#
# 先装工具与 UI 扩展（见 README「Windows MSI 安装包」），再运行：
#   cpack -G WIX --config build/CPackConfig.cmake -B dist
# ---------------------------------------------------------------------------
if(WIN32)
    set(CPACK_GENERATOR "WIX")
    set(CPACK_WIX_VERSION 4)
    set(CPACK_PACKAGE_NAME "mathanim")
    set(CPACK_PACKAGE_VENDOR "alice-bluearchive")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Zero-dependency C++ math animation library")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "mathanim")
    set(CPACK_PACKAGE_FILE_NAME "mathanim-${PROJECT_VERSION}-win64")
    # 固定 UpgradeCode：以后的新版本 MSI 靠它升级/替换同一产品的旧版本
    set(CPACK_WIX_UPGRADE_GUID "FE3B4F39-4FEE-4414-B8C2-4C2EC53C3061")
    set(CPACK_WIX_ARCHITECTURE "x64")
    set(CPACK_WIX_INSTALL_SCOPE "perMachine")
elseif(APPLE)
    # macOS：.dmg（DragNDrop）+ 可选 .pkg（productbuild）
    #   cpack -G DragNDrop --config build/CPackConfig.cmake -B dist
    #   cpack -G productbuild --config build/CPackConfig.cmake -B dist
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_PACKAGE_NAME "mathanim")
    set(CPACK_PACKAGE_VENDOR "alice-bluearchive")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Zero-dependency C++ math animation library")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_CONTACT "alice-bluearchive <advernture_Alice@outlook.com>")
    set(CPACK_PACKAGE_FILE_NAME "mathanim-${PROJECT_VERSION}-macos")
    set(CPACK_DMG_VOLUME_NAME "mathanim")
    set(CPACK_DMG_FORMAT "UDZO")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "mathanim")
    # productbuild（.pkg）需要的标识符；用 -G productbuild 时生效
    set(CPACK_PRODUCTBUILD_IDENTIFIER "org.mathanim.pkg")
    set(CPACK_PRODUCTBUILD_BACKGROUND "" )
elseif(UNIX AND NOT APPLE)
    # Linux：.tar.gz（免安装解压即用）+ .deb（Debian/Ubuntu 包）
    #   cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist
    set(CPACK_GENERATOR "TGZ;DEB")
    set(CPACK_PACKAGE_NAME "mathanim")
    set(CPACK_PACKAGE_VENDOR "alice-bluearchive")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Zero-dependency C++ math animation library")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_CONTACT "alice-bluearchive <advernture_Alice@outlook.com>")
    set(CPACK_PACKAGE_FILE_NAME "mathanim-${PROJECT_VERSION}-linux-x86_64")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "alice-bluearchive <advernture_Alice@outlook.com>")
    set(CPACK_DEBIAN_PACKAGE_SECTION "libdevel")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6, libstdc++6")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
endif()

include(CPack)

# ---------------------------------------------------------------------------
# ⑥ 配置摘要：让 `cmake -S . -B build` 的输出一眼看清构建配置
# ---------------------------------------------------------------------------
list(LENGTH MATHANIM_SOURCES _ma_src_count)
list(LENGTH MATHANIM_PUBLIC_HEADERS _ma_hdr_count)
list(LENGTH MATHANIM_FONT_FILES _ma_font_count)
if(MATHANIM_BUILD_EXAMPLES)
    set(_ma_examples "ON")
else()
    set(_ma_examples "OFF")
endif()
if(MATHANIM_BUILD_TESTS)
    set(_ma_tests "ON")
else()
    set(_ma_tests "OFF")
endif()
message(STATUS "")
message(STATUS "================ mathanim ${PROJECT_VERSION} build summary ================")
message(STATUS "  Build type    : ${CMAKE_BUILD_TYPE}")
message(STATUS "  Compiler      : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  Generator     : ${CMAKE_GENERATOR}")
message(STATUS "  Install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  Library       : static + shared (${_ma_src_count} sources, ${_ma_hdr_count} public headers)")
message(STATUS "  Fonts         : ${_ma_font_count} bundled KaTeX fonts -> ${MATHANIM_FONT_INSTALL_DIR}")
message(STATUS "  Examples      : ${_ma_examples}    Tests: ${_ma_tests}")
message(STATUS "  SDL2 preview  : ${MATHANIM_SDL2_STATUS}")
message(STATUS "  Render backend: software (zero-dependency; pluggable via ICanvas)")
message(STATUS "  Next steps:")
message(STATUS "    cmake --build ${CMAKE_BINARY_DIR} -j")
message(STATUS "    ctest --test-dir ${CMAKE_BINARY_DIR} --output-on-failure")
message(STATUS "    cmake --install ${CMAKE_BINARY_DIR} --prefix <prefix>")
message(STATUS "============================================================================")
