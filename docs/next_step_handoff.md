# 交接提示词：mathanim 下一步工作（交给本地 AI）

> 直接把下面「可复制提示词」整段发给本地 AI 即可。
> 当前仓库：`E:/文件/cpp_work/manim`，最新 commit `4284f60`，已推送 `origin/main`。
> 生成日期：2026-12-27。

---

## 可复制提示词（发给本地 AI）

```text
你接手 Windows 本地项目 E:/文件/cpp_work/manim（对标 Python Manim 的零第三方依赖 C++ 数学动画库）。
请先阅读下列参照文件，不要凭猜测动手：

1. docs/status_report.md      —— 实现现状全景、12 项 TODO 逐项状态、验证结果、待办清单（最重要，先看这个）
2. TODO.md                    —— 逐项改动位置/做法/验收标准，以及「本轮完成记录」与「未完成/残留」
3. docs/linux_cloud_prompt.md —— 给云端 Linux 代理的完整提示词（含「先同步仓库到最新提交」步骤）
4. README.md                  —— 全部 API、示例、构建/打包命令、目录结构
5. dist/SHA256SUMS            —— 当前 3 个发布包的 SHA256
6. CMakeLists.txt             —— 源码/头文件/示例/测试/CPack 配置
7. examples/new_features.cpp、tests/test_new_features.cpp —— 本轮新增能力与 391 条断言
8. .gitignore                 —— 确认 .workbuddy/（第 36 行）、build*/、install*/、output/、tmp/、dist/ 已忽略

现状摘要（务必对齐，不要重复已做的工作）：
- 最新 commit 4284f60 已推送 GitHub；工作区干净；构建产物已清理（build/、install/、output/、tmp/、dist/_CPack_Packages 已删），
  所以任何构建/测试前需先重新 cmake 配置。
- dist/ 中保留 4 个文件：mathanim-0.1.0-win64.msi（12-26 新打，1.5M，含本轮全部新增能力）、
  mathanim-0.1.0-linux-x86_64.tar.gz 与 mathanim_0.1.0_amd64.deb（12-25 的旧包，不含本轮新增！）、SHA256SUMS。
- ctest 6/6 通过，test_new_features 391 checks 0 failures（这是清理前的验证结果）。
- 未完成：P3-2 OpenGL/Skia 后端（未实现）；P2-2 的 GSUB/GPOS/OpenType MATH 表（未实现）；
  P0-1 SDL2 分支与 P3-1 macOS 分支尚未实机编译验证。

按优先级执行：

【任务 1 · 最高优先：把新 MSI 上传到 GitHub Release v0.1.0】
- 本地已有 dist/mathanim-0.1.0-win64.msi（新包），但还没上传到 Release。
- 用 gh CLI（需已登录且有 repo 写权限）：
    gh release upload v0.1.0 dist/mathanim-0.1.0-win64.msi dist/SHA256SUMS --clobber
- 若本机 gh 不可用或报 403：用 PowerShell 调 GitHub REST API 上传，或告知用户需要在云端/网页端手动上传；
  不要反复重试同一失败命令，也不要为此改动业务代码。
- 上传成功后用 gh release view v0.1.0 或 curl 确认资产列表里出现 win64.msi。

【任务 2 · 高优先：把云端 Linux 提示词发给云端代理并验收】
- 把 docs/linux_cloud_prompt.md 的「可复制提示词」交给云端（或直接在对话里转述），
  特别强调云端必须先 git fetch + git pull --rebase 到至少 1ade500（当前 4284f60），不要在旧代码上打包。
- 云端应回传：git rev-parse HEAD、ctest 6/6 输出、新 TGZ/DEB 的 ls -lh 与 sha256、dpkg-deb -I 摘要、
  Release v0.1.0 的 URL 与新资产列表。
- 核对云端新包替换掉 Release 上 12-25 的旧 Linux 包；如云端产物校验和变了，同步更新 dist/SHA256SUMS 并重新上传该文件。

【任务 3 · 本地重建与回归（build 已删，先重建）】
- 环境变量与工具路径（不要找错，E:/tools 是构建工具链，项目内的 tools/ 只是 3 个 Python 辅助脚本）：
    export PATH="/e/tools/cmake/data/bin:$PATH"
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
    cmake --build build -j 4
    ctest --test-dir build --output-on-failure
- 期望：6/6 全过；./test_new_features 输出 391 checks, 0 failure(s)。
- 若需要重新打包 MSI：
    export PATH="/e/tools/cmake/data/bin:/e/tools/wix:$PATH" WIX="E:/tools/wix" WIX_EXTENSIONS="E:/tools/wix-ext"
    cpack -G WIX --config build/CPackConfig.cmake -B dist
  注意 Git Bash 直接调 msiexec 会把路径转成 //，如需安装验证请用 PowerShell 工具并 | Out-Null 等待。

【任务 4 · 平台实机验证（有对应环境才做）】
- SDL2：装好 SDL2 后 cmake -S . -B build_sdl2 -G Ninja -DMATHANIM_ENABLE_SDL2=ON，
  构建并运行带窗口的预览，验证空格暂停/左右逐帧/Esc 退出；无 SDL2 时只需验证 -p 优雅降级提示。
- macOS：在 mac 或 GitHub Actions macos-latest 上跑 cmake --build && ctest，确认 KaTeX 字体查找与 CPack dmg 产物。

【任务 5 · 功能残留（仅在上面都完成、且用户要求继续开发时做）】
- P3-2 可选 OpenGL/Skia 渲染后端：先抽 ICanvas 虚接口（clear / fill_contours / stroke_path / draw_image / pixels），
  SoftwareCanvas 为默认，再加 MATHANIM_RENDER_BACKEND=software|skia|gl；务必保留现有 6 套测试全绿。
- P2-2 GSUB/GPOS/OpenType MATH 表：自带 KaTeX 字体子集不含这些表，需换完整数学字体
  （Latin Modern Math / STIX Two Math）并加表解析，注意 tools/gen_ttf_reference.py + tests/ttf_crosscheck.cpp
  的 673 项交叉校验不能回归。
- 可选：Python 绑定补齐本轮新增 API（3D、视口、音频、SVG/PNG 导入、流线）。

环境与红线：
- Git remote 走 ssh://git@ssh.github.com:443/alice-bluearchive/mathanim.git（如 443 问题可切回默认 SSH）；
  推送前 git fetch origin && git rebase origin/main，禁止 --force、禁止 --no-verify。
- 不要删除 C、D、E 盘上的用户文件；不要删 .workbuddy/；不要把 dist/ 里的二进制包 commit 进仓库
  （dist/ 已忽略，仅 dist/SHA256SUMS 被跟踪）；不要提交构建产物。
- 每完成一个任务，更新 docs/status_report.md 与 TODO.md 的对应勾选，并 git commit + push，回传 commit hash 与验收输出。
```

---

## 参照文件速查表

| 文件 | 本地 AI 看它做什么 |
| --- | --- |
| `docs/status_report.md` | 完整能力全景、12 项 TODO 状态、验证结果、待办清单（首选入口） |
| `TODO.md` | 每项的详细改动位置/做法/验收标准、本轮完成记录、未完成说明 |
| `docs/linux_cloud_prompt.md` | 云端 Linux 同步仓库 → 构建 → 测试 → 打包 TGZ/DEB → 上传 Release 的完整提示词 |
| `README.md` | API 用法、构建/打包命令、示例清单、目录结构 |
| `dist/SHA256SUMS` | 当前 3 个发布包的校验和 |
| `CMakeLists.txt` | 源码/头文件/示例/测试/CPack/WIX/SDL2 配置 |
| `examples/new_features.cpp`、`tests/test_new_features.cpp` | 本轮新增能力与 391 条断言，用作回归基线 |
| `.gitignore` | 确认 `.workbuddy/`、构建产物与 `dist/` 忽略规则 |

## 一句话交接

**新 MSI 待上传 Release `v0.1.0`；云端 Linux 需先同步到 `4284f60` 再重打包 TGZ/DEB（现有 Linux 包是旧的）；本地 `build/` 已清空需重建后回归；其后才是 SDL2/macOS 实机验证与 P3-2/P2-2 功能残留。**
