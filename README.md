# 枝头 Sprig 0.5.1

这个目录是独立的 C++17 / [EUI-NEO](https://github.com/sudoevolve/EUI-NEO) 工程。Windows x64 便携包解压后双击 `Sprig.exe`。本地构建的版本在 `dist/Sprig-0.5.1/Sprig.exe`。程序使用系统字体、图形驱动、系统图片解码器和 SQLite，无需安装 Qt、ExifTool、Visual C++ 运行库或其他随附 DLL。建议在支持 OpenGL 3.3 的 Windows 10/11 上使用。

## 开始使用

- Windows 版已将窗口按钮整合到相册顶栏。拖动左上角的枝头标识或顶栏空白处移动窗口，双击可最大化或还原。拖动四边和四角可调整窗口大小。
- 点“添加文件夹”，也可以将照片文件夹拖进窗口。扫描包含普通子目录。只有点击“扫描系统图片目录”才会添加该目录。右键单击侧栏里的目录可以移除索引和相应收藏，原文件保留。
- 如果只想看几张图片，点“查看图片”或按 Ctrl+O。可以一次选择多张图片。Ctrl+Tab 切换标签，Ctrl+W 或鼠标中键关闭标签。切回图库后可以再次进入“查看图片”继续浏览。
- 默认按文件修改时间从新到旧排列。Ctrl+F 搜索文件名、路径片段或日期，如 `2026-09`。悬停后点右上角爱心收藏。Ctrl+B 收起侧栏。F5 刷新索引，扫描时可以暂停。
- Ctrl+滚轮或顶部滑杆调整缩略图大小，范围为 32 至 384 逻辑像素。设置中可单独开关按日期分组和时间轴。点日期标题或连续排列时右上角的日期，点年份、月份行可直接跳转，点右箭头可逐级选择。时间轴按照片数量分配空间。
- 从图库打开照片后，左右键换图，F 切换收藏。每个标签保留打开时的照片顺序。滚轮、加减键缩放，拖动平移，R 顺时针旋转，Shift+R 反向旋转，1 查看实际像素，0 或双击复位。Esc 逐层返回。浏览变换不写回照片。

## 属性与图像编辑

按 I 或点击“属性”，右侧可滚动查看尺寸、格式、大小、时间、路径及拍摄信息。EXIF 仅在本地读取，查看方向、拍摄日期、相机、镜头、曝光、焦距、GPS、作者等已有字段。属性面板不提供增删改或写回操作。没有独立 EXIF 编辑器和 M 快捷键。

按 E 进入像素编辑。拖动裁剪选区，可移动或调整边缘。回车应用，Esc 清除选区。切换工具、旋转或保存时会先应用选区。涂鸦可选颜色，涂鸦和马赛克可调笔宽。按住鼠标中键可平移。Ctrl+Z 撤销，Ctrl+Y 重做。编辑时的 100% 表示适应画布。

**Ctrl+S 只保存新的 PNG 副本。** 文件名必须尚未使用，副本仅含处理后的 8 位 RGBA 像素，不复制 EXIF、定位、颜色配置或嵌入预览。原图保留全部内容。离开未保存的编辑时，可选择保存、放弃或取消。

## 格式与限制

- 支持 JPEG、PNG、BMP、GIF 和 SVG。Windows 的 TIFF、WebP、HEIC、HEIF、AVIF 显示能力取决于已安装的 WIC 编解码器。无专用 RAW 解码器。GIF 可播放，帧资源过大时只显示首帧。GIF、SVG 与已缩小的大图预览只供浏览。
- 内置读取器识别 JPEG、TIFF、PNG、WebP 中的标准 EXIF。不会枚举 XMP、厂商私有标签，也未解析 HEIF / AVIF 封装中的元数据。缺少字段和损坏数据会跳过。缩略图只查询方向，打开单图才解析详细字段。
- 文件上限 256 MiB，GIF 上限 64 MiB，SVG 上限 8 MiB。Windows WIC 图像上限为 2 亿像素。解码后的单幅图最多 192 MiB，大图浏览会限制最长边到 8192 或 4096 像素。编辑历史最多 32 步，大图会减少步数。
- Windows 默认在 `%LOCALAPPDATA%\Sprig-NEO` 下保存 `library-neo.sqlite`、`neo.ini` 与 `thumbs-v1`。首次使用需要重新添加文件夹。新版不会读取或覆盖原来 `枝头.exe` 旁的 `zhitou.cache`，也不会自动迁移旧收藏。请保留旧缓存以便回看。缓存和路径未加密，不要把数据目录一起分享。
- 目录暂时离线时保留索引。跳过隐藏项、符号链接和 Windows 目录联接。收藏按路径识别，外部移动或改名后可能失效。部分网络盘和外部变化需按 F5 刷新。

## 构建

从 Git 检出后，在仓库根目录运行以下命令。离线源码包已包含依赖，可跳过此步。

```sh
git submodule update --init -- third_party/EUI-NEO
```

Windows 推荐安装 Visual Studio 的 C++ 桌面开发工作负载、Windows 10/11 SDK、CMake 3.21+、Ninja 和 Git。在本目录运行以下命令。

```powershell
.\tools\build.cmd
.\tools\package.ps1
```

脚本用 MSVC x64 和静态运行库构建 MinSizeRel，运行无窗口测试，安装到 `dist/Sprig-0.5.1/`。如需运行图形集成测试，在可用的桌面环境下执行 `.\tools\build.cmd -DSPRIG_WINDOW_TEST=ON`。测试使用专用目录和自带样片。

EUI-NEO 固定到 [v0.6.8 的提交 6a7e90c](https://github.com/sudoevolve/EUI-NEO/tree/6a7e90c1f4f8b29a91937df37f8f23243cb8f581)。若未初始化子模块，CMake 会从上游拉取固定版本，也可设置 `-DEUI_SOURCE=本地源码目录`。打包脚本需要 `third_party/EUI-NEO` 下有完整的构建依赖。程序不分发框架演示素材、示例应用或字体。

### 跨平台边界

图库、EXIF、像素操作和布局不依赖单一 GUI 平台。文件与目录对话框使用 EUI-NEO，窗口和 GPU 纹理分别使用 GLFW、OpenGL。系统路径、窗口适配和文件属性集中在 `src/platform.cpp`。`src/frame.cpp` 使用 Windows 子类处理窗口边界，右上角按钮由 EUI-NEO 绘制。其他平台保留各自的系统标题栏。Windows 图像解码走 WIC，其他平台走 stb_image，GIF、SVG 和 PNG 输出使用共用路径。非 Windows 使用系统 SQLite 3.24+，目录监视以时间戳轮询为主，每个根目录最多监视 4096 个子目录。

macOS 需 Xcode 命令行开发工具。Linux 需 C++17、OpenGL、X11 / Wayland 开发包、libcurl、SQLite、中文字体及 zenity 或 kdialog。构建可执行下列命令。当前只在 Windows x64 实机验证，其他平台尚未完成原生构建和交互验收。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
```

### 运行参数

```powershell
.\dist\Sprig-0.5.1\Sprig.exe --profile .\build\trial --folder .\tests\fixtures
.\dist\Sprig-0.5.1\Sprig.exe --profile .\build\trial --properties .\tests\fixtures\exif.jpg
```

可直接传多个图片文件。可选 `--continuous`、`--edit` 和 `--snapshot 新文件.png` 分别用于连续排列、进入图片编辑和窗口截图后退出。截图和照片副本均拒绝覆盖已有文件。

策划 Janwrice (Jws) · 作者 ChatGPT · [项目地址](https://github.com/Janwrice/Sprig)

本仓库的 Sprig 代码采用 [MIT 许可证](LICENSE)，保留枝头 0.1 的 [原始许可及 Ltabsyy 署名](LICENSES/legacy-MIT.txt)。EUI-NEO 和其他第三方组件各自保留原许可。FreeType 采用 [FreeType License](LICENSES/FTL.txt)。Windows 可执行文件内嵌 MIT 许可和构建时生成的第三方声明 `THIRD-PARTY.txt`。
