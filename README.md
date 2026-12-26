# 枝头

用 C++17 和 [EUI-NEO](https://github.com/sudoevolve/EUI-NEO) 编写的本地桌面相册。Windows 便携版为 `dist/枝头.exe`。

## 使用

1. 把 `枝头.exe` 放在有写入权限的文件夹里，双击运行。无需额外的 DLL、字体或素材文件夹，系统需支持 OpenGL 3.3 并有中文字体。
2. 点击「添加文件夹」，也可以把文件夹拖进窗口。相册包含子目录，父子文件夹重叠时，「全部照片」会按路径去重。
3. 单击照片打开大图。用左右方向键、两侧箭头或下方缩略图切换，滚轮缩放，放大后拖动。点击爱心收藏。
4. 新增或移动照片后按 F5 刷新。要移除一个文件夹，先在侧栏选中它，再点右侧省略号。移除不会改动硬盘中的原图。

程序只读取手动添加的目录，不上传照片。它在可执行文件旁以 UTF-8 保存 `zhitou.cache`，其中有绝对路径、收藏、排序、缩略图大小和深浅色偏好。缩略图仅在内存中缓存。再次启动会重新扫描所选文件夹。暂时离线的目录会保留。

移动程序时可以一并带走缓存。分享程序时只需复制可执行文件，缓存含本机路径。可写目录不足或缓存损坏时会显示提示。遇到损坏的缓存，请先退出相册并将旧缓存改名备份，再重新添加文件夹。

## 快捷键

| 操作 | 按键 |
| --- | --- |
| 添加文件夹 / 搜索文件名 | Ctrl+O / Ctrl+F，macOS 使用 Command |
| 刷新 / 显示快捷键 | F5 / F1 |
| 上一张 / 下一张 | ← / → 或 Page Up / Page Down |
| 第一张 / 最后一张 | Home / End |
| 收藏 / 照片信息 | F / I |
| 缩放 / 恢复适应窗口 | +、− 或滚轮 / 0 |
| 双倍放大或还原 | 双击大图 |
| 专注看图 / 返回 | F11 / Esc |

## 图片支持

- 通用格式包括 JPEG、PNG、BMP、GIF。动图显示首帧。JPEG 按 EXIF 方向显示。
- Windows 使用系统 WIC 解码器，另识别 TIFF、WebP、HEIC、HEIF、AVIF。能否打开取决于系统安装的编解码器。
- Linux 和 macOS 复用 EUI-NEO 自带的 stb_image。超大图有内存保护限制，Windows 上限为 2 亿像素，其他平台为 9000 万像素。大图预览最长边为 4096 像素，100% 表示适应窗口。
- 按文件修改时间或文件名排序。无法解码的图片会显示占位提示。扫描跳过符号链接和 Windows 目录重解析点，避免循环进入目录。

## 构建

需要 CMake 3.21 以上和支持 C++17 的编译器。在仓库根目录先初始化子模块。

```sh
git submodule update --init --recursive
```

### Windows

可用 Visual Studio 的「使用 C++ 的桌面开发」工作负载。

```powershell
cmake -S . -B build-msvc -A x64 -DZHITOU_BUILD_TESTS=ON
cmake --build build-msvc --config Release --parallel 4
ctest --test-dir build-msvc -C Release --output-on-failure
cmake --install build-msvc --config Release --prefix dist
```

也可以用 MinGW-w64 GCC 12 以上。确保 `g++`、`mingw32-make` 和 `windres` 在 PATH 中。

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DZHITOU_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
```

两种方式都只把 `枝头.exe` 放入发布目录。构建目录内的中间程序名使用 ASCII，便于兼容不同代码页。Windows x64 已用 MinGW 和 MSVC 构建并运行测试。

### Linux 和 macOS

这两个平台保留原生构建配置，尚未在对应系统实机验证。使用 GLFW 和 OpenGL，静态编入 EUI-NEO，保留对操作系统图形、网络等库的依赖。

Ubuntu / Debian 可安装以下依赖。系统文件夹选择器需要 zenity 或 kdialog。

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake git pkg-config libcurl4-openssl-dev \
  libgl1-mesa-dev libegl1-mesa-dev libx11-dev libxext-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxi-dev libwayland-dev wayland-protocols \
  libxkbcommon-dev zenity fonts-noto-cjk
```

macOS 需要 Xcode Command Line Tools、CMake 和系统 SDK。两平台都可以在仓库根目录执行以下命令，生成 `dist/枝头`。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DZHITOU_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
```

## 上游与许可

EUI-NEO 作为 Git 子模块位于 `third_party/EUI-NEO`，首次集成固定在 v0.6.8。需要跟进上游时可执行 `git submodule update --remote third_party/EUI-NEO`。重新编译、测试后在主仓库提交更新的子模块指针。

本项目采用 [MIT 许可](LICENSE)。[EUI-NEO](third_party/EUI-NEO/LICENSE) 采用 Apache-2.0，其[内置第三方依赖](third_party/EUI-NEO/3rd/README.md)遵循各自的许可。Windows 可执行文件内含 `ZHITOU_LICENSES` 资源。

Portions of this software are copyright © The FreeType Project (www.freetype.org). All rights reserved.
