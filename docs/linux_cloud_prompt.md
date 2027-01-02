# 云端 Linux 代理提示词（构建 / 测试 / 打包 / 发布）

> 适用对象：已有 `mathanim` 仓库的 Linux 云端代理；**第一步必须先同步到最新提交 `c4a8ffd`**（旧工作区还没有最近几轮新增代码）。
> 当前版本 v0.1.0；目标产物：含本轮全部新增能力的 `dist/mathanim-0.1.0-linux-x86_64.tar.gz` 与 `dist/mathanim_0.1.0_amd64.deb`，并覆盖上传到 GitHub Release `v0.1.0`。

## 0. 环境依赖

```bash
# Debian / Ubuntu 示例
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build git \
                        python3 python3-pip python3-venv \
                        ffmpeg fonts-noto-cjk
# CMake 需 >= 3.20；g++ 支持 C++17
cmake --version && g++ --version
```

可选：`dpkg-dev`（DEB 打包一般由 CPack 调 `dpkg-deb`，确保已安装）、`rpm`（不打包 RPM 时可忽略）。

## 1. 先更新仓库到最新提交（关键！）

你本地的仓库**很可能还是旧版**（最近连续提交了 6 轮新功能），务必先同步并确认 HEAD 为 `c4a8ffd`（或更新）：

```bash
cd mathanim                                  # 或你已有的仓库路径
git fetch origin
git status -sb                               # 先看有没有本地未提交改动
git pull --rebase origin main                # 有本地改动先 stash，避免冲突
git log --oneline -6
git rev-parse HEAD                           # 应等于 c4a8ffd... 或更新的提交
```

必须确认以下文件存在且**内容包含这些关键点**（缺任一即说明没更新到位）：

```bash
ls -l docs/manim_function_map.md docs/status_report.md docs/linux_cloud_prompt.md \
      examples/new_features.cpp tests/test_new_features.cpp \
      src/capi.cpp src/truetype.cpp src/shapes.cpp src/canvas.cpp \
      python/mathanim/__init__.py include/mathanim/capi.h

# 快速抽查本轮新增符号是否在源码里：
grep -q "point_from_proportion" include/mathanim/mobject.hpp   # 取点查询
grep -q "plot_implicit"        include/mathanim/axes.hpp       # Axes::plot_*
grep -q "ligature_gid"         include/mathanim/truetype.hpp   # GSUB/GPOS
grep -q "RightAngle"           include/mathanim/shapes.hpp     # 标注对象
grep -q "set_depth_buffer"     include/mathanim/scene.hpp      # 逐像素 z-buffer
grep -q "ma_scene_set_view3d"  include/mathanim/capi.h         # Python/C ABI 3D
```

> 若 `git fetch` 报 403 / 认证失败：检查远端权限或临时改用 HTTPS token；
> 若 SSH 网络不通：`git remote set-url origin ssh://git@ssh.github.com:443/alice-bluearchive/mathanim.git`。
> **不要**在旧代码上构建打包，否则产出的 Linux 包会缺 GSUB/GPOS 排版、Angle/RightAngle/BraceText、
> z-buffer、取点查询、`Axes::plot_*` 作图辅助与 Python 3D 绑定。

若仓库尚未存在：

```bash
git clone https://github.com/alice-bluearchive/mathanim.git
cd mathanim
```

## 2. 配置、构建、测试（必须全绿）

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j "$(nproc)"
ctest --test-dir build --output-on-failure
```

验收：
- `ctest` **6/6 通过**：`mathanim_math`、`mathanim_animation`、`mathanim_text`、`mathanim_objects`、
  `mathanim_extensions`、`mathanim_new_features`。
- `MATHANIM_QUIET=1 ./build/test_new_features` 末尾应为 **718 checks, 0 failure(s)**（旧版只有 391/455，数量不对就是代码没更新）。

可选额外检查：
```bash
./build/new_features build/tmp/linux_check            # 生成 APNG + GIF，检查退出码 0
MATHANIM_QUIET=1 ./build/style_options --fill dark    # 如该示例存在，验证样式选项
```

### 可选：验证 Python 绑定（含 3D）

```bash
cmake --install build --prefix "$PWD/install"
python3 - <<'EOF'
import sys, os
sys.path.insert(0, "python")
sys.path.insert(0, os.path.join(os.getcwd(), "install", "lib"))
import mathanim as ma
print("lib loaded:", ma.lib is not None)
s = ma.Scene()
s.set_view3d(ma.View3D())          # 本轮新增的 3D 绑定，抛异常即失败
s.axes3d(); s.space_curve(lambda t: (t, t*t, 0.0), -1.0, 1.0)
s.render("build/tmp/py3d_check", (480, 270), (1, 24))   # 方法名按 python/mathanim/__init__.py 实际为准
print("python 3d binding OK")
EOF
```

> 这一步是可选验证；若 Python 侧 API 名与上面不符，以 `python/mathanim/__init__.py` 的实际
> `def` 定义为准，不要自行修改源码。

## 3. 安装验证（find_package）

```bash
cmake --install build --prefix "$PWD/install"
cmake -S tests/downstream -B build/downstream -G Ninja -DCMAKE_PREFIX_PATH="$PWD/install"
cmake --build build/downstream
./build/downstream/down_shared      # 视具体可执行名；应正常输出 PNG/退出码 0
```

## 4. 打包 TGZ 与 DEB

```bash
rm -rf dist
cpack -G "TGZ;DEB" --config build/CPackConfig.cmake -B dist
ls -lh dist/
sha256sum dist/mathanim-0.1.0-linux-x86_64.tar.gz dist/mathanim_0.1.0_amd64.deb
```

验收：
- 两个文件都生成且大小非 0（TGZ 约 1–3 MB，DEB 约 1–3 MB）。
- DEB 信息正确：`dpkg-deb -I dist/mathanim_0.1.0_amd64.deb`，确认包名 `mathanim`、版本 `0.1.0`、
  安装路径含 `/usr/lib/libmathanim.so*`、`/usr/include/mathanim/*.hpp`、`/usr/share/mathanim/fonts/*.ttf`、
  `/usr/lib/cmake/mathanim/*.cmake`。
- 头文件抽查：解包 TGZ 确认 `include/mathanim/axes.hpp` 里有 `plot_implicit`、`shapes.hpp` 里有 `BraceText`。
- TGZ 解包检查：`tar tzf dist/mathanim-0.1.0-linux-x86_64.tar.gz | head -30`。
- 若 `DEB` 报缺 `dpkg-deb`，安装 `dpkg-dev` 后重跑 `cpack`。

## 5. 发布到 GitHub Release（v0.1.0）

优先使用 `gh` CLI（需 `GH_TOKEN` 或已登录，具备 `repo` 写权限）。
**云端只上传刚生成的 Linux 两个包**；Windows MSI 由本地维护者另行上传，云端没有该文件：

```bash
sha256sum dist/mathanim-0.1.0-linux-x86_64.tar.gz \
          dist/mathanim_0.1.0_amd64.deb > dist/SHA256SUMS.linux
gh release view v0.1.0 || gh release create v0.1.0 --title "mathanim v0.1.0" --notes "Linux + Windows packages"
gh release upload v0.1.0 \
  dist/mathanim-0.1.0-linux-x86_64.tar.gz \
  dist/mathanim_0.1.0_amd64.deb \
  dist/SHA256SUMS.linux \
  --clobber
```

若云端只有 git + curl（无 `gh`），可用 GitHub REST API：
```bash
# 1) 查 release 的 upload_url
curl -s -H "Authorization: Bearer $GH_TOKEN" \
  https://api.github.com/repos/alice-bluearchive/mathanim/releases/tags/v0.1.0
# 2) 逐个上传资产（upload_url 去掉 {?name,label} 模板，追加 ?name=文件名）
for f in dist/mathanim-0.1.0-linux-x86_64.tar.gz dist/mathanim_0.1.0_amd64.deb \
         dist/SHA256SUMS.linux; do
  curl -sS -X POST -H "Authorization: Bearer $GH_TOKEN" \
       -H "Content-Type: application/octet-stream" \
       --data-binary @"$f" \
       "<UPLOAD_URL>?name=$(basename "$f")"
done
```

> 注意：`dist/` 已加入 `.gitignore`，不要把二进制包 commit 进仓库；只通过 Release 资产上传。
> **一般不需要在云端做任何源码提交**——如构建中发现编译错误，请原样回传错误输出，由本地修复，
> 不要自行改动源码。
> 若推送 GitHub 遇到 403 / 网络限制：SSH 可改走 443 端口：
> `git remote set-url origin ssh://git@ssh.github.com:443/alice-bluearchive/mathanim.git`；
> 或把生成的包交给有权限的维护者。云端发布失败时请把错误原文与产物列表回传。

## 6. 回传验收清单

请把以下结果写进最终回复：
1. `git rev-parse HEAD` 与 `git log --oneline -3`（确认至少到 `c4a8ffd`，不是旧提交）；
2. `ctest` 末尾的 `100% tests passed, 0 tests failed out of 6`；
3. `MATHANIM_QUIET=1 ./build/test_new_features` 末尾的 `718 checks, 0 failure(s)`；
4. `ls -lh dist/` 与 `sha256sum` 输出；
5. `dpkg-deb -I` 摘要（Package / Version / Architecture / Installed-Size）；
6. GitHub Release `v0.1.0` 的页面 URL 与已上传资产文件名列表；
7. 若跑了 Python 3D 绑定验证：输出 `python 3d binding OK` 与生成的文件路径；
8. 若任何步骤失败：失败命令、完整错误输出、已完成的步骤。

## 附：Linux 运行注意点

- 字体随包安装到 `/usr/share/mathanim/fonts`，汉字标签需系统有中文字体（`fonts-noto-cjk`）或用
  `MATHANIM_CJK_FONT=/path/to/font.ttf` 指定。
- MP4 导出需要 `ffmpeg`（`MATHANIM_FFMPEG=/path/to/ffmpeg` 可指定）；APNG/PNG/GIF 不需要外部程序。
- 动态库 `libmathanim.so` 带 SONAME 主版本；下游 `find_package(mathanim REQUIRED)` 后链接
  `mathanim::mathanim`（静态）或 `mathanim::mathanim_shared`（动态）。
- 本轮新增能力（构建后即可用）：`GSUB 连字 / GPOS kerning`（文字排版自动生效）、
  `Angle / RightAngle / BraceText` 标注对象、`Scene::set_depth_buffer` 逐像素深度、
  `Mobject::get_center/get_left/.../point_from_proportion` 取点查询、
  `Axes::plot_point/plot_line/plot_circle/plot_function/plot_implicit/...` 数学坐标作图、
  Python `Scene.set_view3d/axes3d/surface3d/orbit/...` 3D 绑定。
