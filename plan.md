# C++ 数学动画库 · 项目作战地图

> 一个对标 Manim 的 C++ 动画库，从零搭建，最终产出一套**可被别人 **<span>**`find_package`**</span>** 引用的真正 C++ 库工程**（含 `.h` / `.a` / `.so` / `.dll`）。
> 本文分三部分：**要做什么** → **推荐过程** → **怎么做**。

---

## 第一部分：要做什么（What）

### 1.1 项目一句话

用 C++ 写一个数学动画库：用户写几行脚本，就能生成"圆变方、公式渐显、函数曲线生长"这类视频，最后导出 MP4。目标是成为 **C++ 版的 Manim**，但性能更高、API 更现代。

### 1.2 核心架构（四层）

```
┌─────────────────────────────────────────┐
│  ① 用户脚本层    Scene DSL / play()      │  ← 使用者写代码的地方
├─────────────────────────────────────────┤
│  ② 动画引擎层    Animation / Timeline    │  ← 库的灵魂：时间→进度→插值
│                / Interpolator / Easing  │
├─────────────────────────────────────────┤
│  ③ 对象模型层    Mobject / VMobject      │  ← 场景里的"演员"
│                / 几何图元 / Text / Axes  │
├─────────────────────────────────────────┤
│  ④ 渲染导出层    Skia(2D) / SDL2(预览)   │  ← 复用成熟库，别重造
│                / ffmpeg(导出 MP4)        │
└─────────────────────────────────────────┘
```

### 1.3 最终交付物长什么样

```cpp
#include <mathanim/mathanim.hpp>

int main() {
    using namespace mathanim;
    Scene scene;

    auto circle = Circle().set_color(RED).set_radius(2.0);
    auto square = Square().set_color(BLUE);

    scene.play(Create(circle))
         .play(Transform(circle, square), /*duration=*/1.5)
         .wait(0.5)
         .play(FadeOut(circle));

    scene.render("output.mp4");   // 编码交给 ffmpeg
}
```

编译它只需要两行（这正是"库工程"的价值）：

```bash
g++ -std=c++17 hello.cpp -I./include -L./build -lmathanim -o hello
./hello
```

---

## 第二部分：先搞懂"烧脑感"从哪来 —— 库的三种形态

你提到的 `.h` / `.a` / `.dll`，其实是 C++ 库工程的三种不同分发方式。**先分清它们，你才知道自己要造的是什么**：

### 2.1 三种形态对照表

| 形态 | 文件 | 链接时机 | 优点 | 缺点 |
| --- | --- | --- | --- | --- |
| **头文件库** (header-only) | `.h` / `.hpp` | 编译期，全部内联进调用方 | 无需链接、跨平台零配置 | 编译慢、代码膨胀、无二进制边界 |
| **静态库** | `.a`（Linux/macOS）/ `.lib`（Windows） | 链接期，把目标代码**拷贝**进 exe | 发布简单、无运行时依赖 | exe 体积大、库更新要重编 |
| **动态库** | `.so`（Linux）/ `.dylib`（macOS）/ `.dll`（Windows） | 运行时加载 | 多程序共享、可热更新 | 要分发 DLL、有 ABI 兼容问题 |

### 2.2 关键概念（这些就是"烧脑"的来源）

- <span>**`.h`**</span>** 头文件**：只放**声明**（函数原型、类定义、模板）。模板代码必须放头文件，因为编译器要在实例化时看到完整定义。

- <span>**`.a`**</span>** 归档文件**：一堆 `.o` 目标文件用 `ar` 打包而成。链接器从中**只挑用到的代码**塞进可执行文件。

- <span>**`.so`**</span>** / **<span>**`.dll`**</span>** 共享库**：一份独立的二进制，程序运行时由动态加载器映射进进程。多个程序共用一份物理内存。

- **符号可见性（Symbol Visibility）**：动态库里哪些函数能被外部调用，要靠导出宏控制。Linux 默认全导出，Windows 默认全不导出——所以才有 `__declspec(dllexport)` 这种东西。

- **ABI（应用二进制接口）**：库和使用者必须用**同一个编译器、同一套标准库、同样的编译选项**，否则链接了也跑不起来。这是动态库的头号大坑。

- **名字修饰（Name Mangling）**：C++ 支持重载，所以 `foo(int)` 和 `foo(double)` 在符号表里名字不同。想给 C 语言用就得 `extern "C"`。

### 2.3 本项目推荐：混合方案（工业界标准做法）

| 模块 | 形态 | 原因 |
| --- | --- | --- |
| 数学库、插值模板 | **header-only**（`.hpp`） | 模板天然适合内联，用户直接 include |
| 核心引擎（Scene / Renderer / 资源管理） | **静态库 + 动态库双产物** | 静态库方便分发，动态库方便调试和多项目共享 |
| 对外统一入口 | 一个 umbrella header `mathanim.hpp` | 用户只需 include 一个文件 |

这样你既有 `.h` 的模板、也有 `.a` 的静态库、还有 `.so`/`.dll` 的动态库——**烧脑感拉满，且是真实项目标准结构**。

---

## 第三部分：推荐过程（Roadmap）

> 周期按 **3～4 个月** 规划，每个阶段有明确"产出物"和"验收标准"，达标再进下一阶段。

| 阶段 | 时间 | 产出物 | 验收标准（跑通即过关） |
| --- | --- | --- | --- |
| **0 · 工程骨架** | 第 1-2 周 | CMake 工程 + 静态库/动态库 + 导出宏 + 一个空 Scene | 编译出 `libmathanim.a` 和 `libmathanim.so`；外部 demo 能链接并调用 `Scene()` |
| **1 · 对象模型** | 第 3-5 周 | Mobject 基类、Bezier 路径、Circle/Square/Line/Arrow | 能把一个圆渲染成 PNG；数学库的矩阵逆用 numpy 对照验证正确 |
| **2 · 动画引擎** | 第 6-9 周 | Animation 基类、Timeline、Create/Fade/Transform/Shift/Rotate | &quot;圆变方&quot;动画能播放；Transform 点数对齐不出错 |
| **3 · 组合与缓动** | 第 10-12 周 | 串行/并行/LaggedStart、easing 库 | 多个动画能编排，带缓动效果流畅播放 |
| **4 · 数学对象** | 第 13-15 周 | Axes、Graph 函数图像、NumberPlane、文字排版 | 能画出坐标系里的函数曲线生长动画 |
| **5 · 导出与发布** | 第 16 周+ | ffmpeg 导出、install 规则、版本管理、README | 另一个项目用 `find_package(mathanim)` 就能引用；复刻一个 3Blue1Brown 片段当 showcase |

### 每个阶段的"库工程"副任务

工程化不是最后才做，而是**从阶段 0 就带上**，避免后期重构：

- 阶段 0：定好目录结构 + 导出宏 + 双库产物 + install 规则。

- 阶段 2：引入命名空间 `mathanim::`，隐藏内部符号。

- 阶段 4：加语义化版本号（`version.h`），ABI 变更时升主版本。

- 阶段 5：写 `mathanimConfig.cmake`，支持下游 `find_package`。

---

## 第四部分：怎么做（How）—— 可直接照抄的工程代码

### 4.1 目录结构（照这个建）

```
mathanim/
├── CMakeLists.txt              # 顶层构建脚本
├── include/
│   └── mathanim/
│       ├── mathanim.hpp        # umbrella header，用户只 include 这个
│       ├── export.hpp          # 符号导出宏
│       ├── mobject.hpp         # Mobject 基类（含模板插值）
│       ├── animation.hpp       # Animation 基类
│       ├── scene.hpp           # Scene 声明
│       ├── math/
│       │   ├── vec.hpp         # Vec2/Vec3 模板（header-only）
│       │   └── matrix.hpp      # Mat4 模板（header-only）
│       └── version.h.in        # 版本号模板
├── src/
│   ├── scene.cpp               # Scene 实现 → 编译进库
│   ├── renderer.cpp            # Skia 渲染 → 编译进库
│   └── animation.cpp
├── examples/
│   └── hello.cpp               # 示例程序
├── tests/
│   └── test_math.cpp           # 数学库单元测试
├── third_party/                # stb_image、ffmpeg 等
├── build/                      # 构建产物（.a/.so/.dll 在这里）
└── README.md
```

### 4.2 导出宏 `include/mathanim/export.hpp`（Windows 动态库必备）

```cpp
#pragma once

// 编译动态库时定义 MATHANIM_BUILD_SHARED，使用方不定义
#if defined(_WIN32) && defined(MATHANIM_BUILD_SHARED)
    #ifdef mathanim_EXPORTS
        #define MATHANIM_API __declspec(dllexport)   // 正在构建库：导出符号
    #else
        #define MATHANIM_API __declspec(dllimport)   // 使用者：导入符号
    #endif
#else
    #define MATHANIM_API                              // Linux/macOS 留空
#endif
```

### 4.3 核心类骨架

<span>**`include/mathanim/mobject.hpp`**</span> —— 所有对象的基类，插值契约是灵魂：

```cpp
#pragma once
#include <vector>
#include <memory>
#include "mathanim/math/vec.hpp"

namespace mathanim {

class MATHANIM_API Mobject {
public:
    virtual ~Mobject() = default;

    // 每个对象必须能回答：如何变成另一个同类对象
    virtual void interpolate(const Mobject& other, float alpha) = 0;

    // 变换属性
    Mobject& shift(Vec2 v)   { position_ += v;   return *this; }
    Mobject& scale(float s)  { scale_   *= s;    return *this; }
    Mobject& rotate(float r) { angle_   += r;    return *this; }

protected:
    Vec2  position_{0, 0};
    float scale_{1.0f};
    float angle_{0.0f};
    std::vector<Vec2> points_;   // 贝塞尔路径采样点
};

using MobjectPtr = std::shared_ptr<Mobject>;

} // namespace mathanim
```

<span>**`include/mathanim/animation.hpp`**</span> —— 动画的抽象：

```cpp
#pragma once
#include "mobject.hpp"

namespace mathanim {

class MATHANIM_API Animation {
public:
    virtual ~Animation() = default;
    // alpha ∈ [0,1]，由 Timeline 传入缓动后的进度
    virtual void interpolate(float alpha) = 0;
protected:
    MobjectPtr target_;
};

// 一个最简单的具体实现：淡入（改透明度）
class MATHANIM_API FadeIn : public Animation {
public:
    explicit FadeIn(MobjectPtr m) : target_(std::move(m)) {}
    void interpolate(float alpha) override { target_->set_opacity(alpha); }
};

} // namespace mathanim
```

### 4.4 顶层 `CMakeLists.txt`（重点！双库产物 + 安装规则）

```cmake
cmake_minimum_required(VERSION 3.20)
project(mathanim VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 源文件（src 下的编译进库，include 下的头文件暴露给用户）
set(SOURCES
    src/scene.cpp
    src/renderer.cpp
    src/animation.cpp
)

# ① 静态库 → libmathanim.a / mathanim.lib
add_library(mathanim_static STATIC ${SOURCES})
set_target_properties(mathanim_static PROPERTIES OUTPUT_NAME mathanim)
target_include_directories(mathanim_static PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# ② 动态库 → libmathanim.so / mathanim.dll
add_library(mathanim_shared SHARED ${SOURCES})
set_target_properties(mathanim_shared PROPERTIES
    OUTPUT_NAME mathanim
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)
target_compile_definitions(mathanim_shared PRIVATE
    MATHANIM_BUILD_SHARED mathanim_EXPORTS
)
target_include_directories(mathanim_shared PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# ③ 示例程序，链接静态库
add_executable(hello examples/hello.cpp)
target_link_libraries(hello PRIVATE mathanim_static)

# ④ 安装规则：把库和头文件装到 prefix
include(GNUInstallDirs)
install(TARGETS mathanim_static mathanim_shared
    EXPORT mathanimTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}   # .a / .lib
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}   # .so / .dylib
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}   # .dll
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT mathanimTargets
    FILE mathanimTargets.cmake
    NAMESPACE mathanim::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mathanim
)
```

### 4.5 构建与安装命令（你实际敲的）

```bash
# 配置 + 编译
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4

# 此时 build/ 下应该出现：
#   libmathanim.a      ← 静态库
#   libmathanim.so     ← 动态库（Windows 是 mathanim.dll）
#   hello              ← 示例程序

# 安装到系统/指定目录
cmake --install build --prefix /usr/local

# 之后任意项目都能这样用：
#   find_package(mathanim REQUIRED)
#   target_link_libraries(myapp PRIVATE mathanim::mathanim_static)
```

### 4.6 使用者如何链接（两种链接方式对比）

```bash
# 方式 A：链接静态库（推荐，发布简单）
g++ hello.cpp -I./include -L./build -lmathanim -o hello

# 方式 B：链接动态库（需运行时能找到 .so）
g++ hello.cpp -I./include -L./build -lmathanim -o hello
LD_LIBRARY_PATH=./build ./hello    # Linux 指定动态库搜索路径
```

> Windows 下方式 B 要把 `mathanim.dll` 放到 exe 同目录，否则报"找不到 DLL"。

---

## 第五部分：避坑清单（血泪经验）

1. **Transform 点数对齐**：两个形状点数不同必须 resample 到相同数量，否则插值错乱。这是阶段 2 头号 bug。

2. **变换语义早定**：Transform 之后变量指向谁？Manim 有 replacement 语义，你必须在阶段 2 定死，不然后面全乱。

3. **ABI 一致性**：库和使用者必须用同一个编译器、同一套标准库。动态库尤其严重——改了编译选项就可能链接失败或崩溃。

4. **模板放头文件**：`vec.hpp` / `matrix.hpp` 里的模板函数必须写在 `.hpp` 里，不能拆到 `.cpp`，否则链接报 undefined reference。

5. **符号可见性**：Windows 动态库一定要用导出宏，否则外部调用报链接错误。Linux 可用 `-fvisibility=hidden` 配合显式导出。

6. **别一上来碰 LaTeX**：先用 FreeType 做普通文字，LaTeX 拖到阶段 4，用外部 latex 生成 SVG 再解析。

7. **确定性渲染**：导出视频时，同一 alpha 必须渲染出同样画面，别依赖实时时钟，否则视频抖动。

8. **数学库先验证**：矩阵乘法顺序、逆矩阵，用 Python numpy 做对照测试，错了后面全盘皆错。

---

## 附：推荐资源

- [**Tiny Renderer**](https://github.com/ssloy/tinyrenderer) — 渲染管线入门圣经

- [**Manim 源码**](https://github.com/ManimCommunity/manim) — 看它怎么设计 Mobject 和 Animation（Python 版，但思想通用）

- [**GAMES101**](https://www.bilibili.com/video/BV1X7411F744) — 补数学原理，光栅化与着色必看

- **《Real-Time Rendering》** — 阶段 4 之后当字典查

- **CMake 官方文档** — 工程化部分照着抄即可

---

**一句话总结**：先用阶段 0 把"库工程骨架"立起来（这是烧脑感的核心），再按 1→5 逐层填功能。每个阶段都保证"能跑通一个可见效果"，你就不会在中途迷失。