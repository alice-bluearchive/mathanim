# macOS 构建与打包说明

macOS 使用与其他平台相同的 CMake 流程，路径处理已适配 `_NSGetExecutablePath`：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## 打包

```bash
# .dmg（默认 CPack 生成器）
cpack -G DragNDrop --config build/CPackConfig.cmake -B dist

# 可选 .pkg（需要 Xcode Command Line Tools 的 productbuild）
cpack -G productbuild --config build/CPackConfig.cmake -B dist
```

产物为 `dist/mathanim-0.1.0-macos.dmg`（或 `.pkg`）。安装后下游项目可：

```cmake
find_package(mathanim REQUIRED)
target_link_libraries(app PRIVATE mathanim::mathanim)
```

字体默认安装到 `${prefix}/share/mathanim/fonts`，同时在以下位置查找：
`~/Library/Application Support/mathanim/fonts`、`~/Library/Fonts`、
`/Library/Fonts`、`/System/Library/Fonts`（CJK 回退字体包含 PingFang / STHeiti /
Hiragino / Arial Unicode）。

## CI

`.github/workflows/ci.yml` 包含 `macos-latest` 任务：配置、构建、`ctest`、打包
`.dmg` 并上传 artifact。
