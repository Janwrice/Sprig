# 枝头 Sprig 0.7.4

枝头是一款用 C++17 和 [EUI-NEO](https://github.com/sudoevolve/EUI-NEO) 编写的本地相册。Windows x64 版只需一个可执行文件，双击 `Sprig.exe` 即可运行。程序使用系统字体、图形驱动、系统图片解码器和 SQLite，无需安装额外运行库。建议使用支持 OpenGL 3.3 的 Windows 10/11。

## 开始使用

- Windows 版已将窗口按钮整合到相册顶栏。拖动左上角的枝头标识或顶栏空白处移动窗口，双击可最大化或还原。拖动四边和四角可调整窗口大小。
- 点“添加文件夹”，也可以将照片文件夹拖进窗口。每个添加的文件夹对应一个相册，扫描包含普通子目录。只有点击“扫描系统图片目录”才会添加该目录。
- 点相册右侧的“⋮”或右键点击相册，打开“管理相册”。输入名称后按回车或点“保存”，只改枝头里的显示名称。留空或点“恢复文件夹名”再保存即可还原。点“从相册移除”并确认后会清除这个相册的名称、索引和收藏，原图保留。
- 如果只想看几张图片，点“查看图片”或按 Ctrl+O。可以一次选择多张图片。Ctrl+Tab 切换标签，Ctrl+W 或鼠标中键关闭标签。切回图库后可以再次进入“查看图片”继续浏览。
- 默认按文件修改时间从新到旧排列。分别点击顶部的“修改时间 / 文件名”和“升序 / 降序”切换排序依据和方向。文件名会识别连续数字，例如升序时 `IMG_2.jpg` 在 `IMG_10.jpg` 前。搜索、收藏和文件夹视图沿用同一排序方式。
- 点击侧栏底部的月亮或太阳切换深浅色。工具栏中的图片下划线图标和“设置 → 显示文件名”控制缩略图下方的名称。长文件名可悬停查看。外观、排序和显示偏好会自动保存。
- Ctrl+F 搜索文件名、相册名、路径片段或日期，如 `2026-09`。悬停后点缩略图右上角的爱心收藏。Ctrl+B 收起侧栏。F5 刷新索引，扫描时可以暂停。
- Ctrl+滚轮或顶部滑杆调整缩略图的目标大小，可选范围为 32 至 384 逻辑像素。网格会适应窗口宽度，缩小后自动收紧间距。预览使用与屏幕密度匹配的居中方形裁切，打开照片即可看到完整画面。
- 滚动时优先加载屏幕上的照片，并预读上下各至多两行。Windows 上支持快速缩小解码的大图（如 JPEG）可以先显示临时预览，再自动换成从原图生成的精细缩略图。磁盘只缓存精细版本。
- 开启日期分组时，相册会根据当前筛选结果、窗口可见高度、每行张数和行高分别判断各段照片的密度。单日照片能占满一屏时保留日标题。较稀疏的日期按自然周（周一至周日）、月、年逐级合并。不同粒度可同时出现，滚动不会改变分组。
- 在设置中可单独开关“智能日期分组”和“显示时间轴”。按文件名排序时会临时隐藏它们，切回按时间排序会保留原有选择。即使多天合并显示，仍可精确跳到某一天。点击日期标题或连续排列时的日期按钮，选择年份、月份行直接跳转，也可点右箭头逐级选择。
- 从相册打开照片后，点底栏箭头或按左右键换图，点爱心或按 F 切换收藏。每个标签保留打开时的照片顺序。滚轮以指针为中心缩放，也可以按加减键。拖动平移，R 顺时针旋转，Shift+R 反向旋转，1 查看实际像素，0 或双击复位。点左上角返回箭头或按 Esc 回到相册，保留原有筛选与位置。浏览变换不写回照片。
- 位图缩略图、静态看图和编辑预览使用随缩放比例调整的 Lanczos3 滤波。缩放计算在线性光下进行，先预乘透明度，放大时限制边缘过冲。连续缩放或拖动时使用 GPU 快速预览，缩小时在多级纹理间做三线性插值。停下约 120 毫秒后恢复精细采样。显示完整分辨率的照片时，100% 直接对齐原图像素。

## 属性与图像编辑

按 I 或点击“属性”，右侧可滚动查看尺寸、格式、大小、时间、路径及拍摄信息。EXIF 仅在本地读取，可查看方向、拍摄日期、相机、镜头、曝光、焦距、GPS、作者等已有字段。属性面板为只读。

按 E 进入编辑，左栏保持进入前的宽度，可随时按 Ctrl+B 收起或展开。右侧属性面板暂时隐藏，退出编辑后恢复。顶部工具栏用于切换工具、旋转、撤销和重做。窄窗口下工具只显示图标，悬停可查看名称。底栏显示当前工具选项，裁剪时显示输出尺寸。看图和编辑时，点击缩放百分比或按 1 查看实际像素，点击右下角的适应窗口按钮或按 0 恢复适应画布。

拖动裁剪选区或调整边缘，底栏会实时显示裁剪后的尺寸。回车应用，Esc 清除选区。切换工具、旋转或保存时会先应用选区。涂鸦可选颜色，涂鸦和马赛克可调笔宽。按住鼠标中键可平移。Ctrl+Z 撤销，Ctrl+Y 重做。没有对应操作时，按钮变灰并禁用。

**Ctrl+S 只保存新的 PNG 副本。** 文件名必须尚未使用，副本仅含处理后的 8 位 RGBA 像素，不复制 EXIF、定位、颜色配置或嵌入预览。原图保留全部内容。离开未保存的编辑时，可选择保存、放弃或取消。

## 格式与限制

- 支持 JPEG、PNG、BMP、GIF 和 SVG。Windows 的 TIFF、WebP、HEIC、HEIF、AVIF 显示能力取决于已安装的 WIC 编解码器。无专用 RAW 解码器。GIF 可播放，帧资源过大时只显示首帧。GIF、SVG 与已缩小的大图预览只供浏览。
- Windows 使用 WIC 将支持的内嵌 ICC 配置转换到 sRGB，缩略图、编辑和 PNG 副本沿用转换后的像素。配置缺失或无法转换时使用常规解码结果。暂未应用显示器 ICC 配置，非 Windows 平台暂不做 ICC 转换。动图播放沿用逐帧预览。
- 内置读取器识别 JPEG、TIFF、PNG、WebP 中的标准 EXIF。不会枚举 XMP、厂商私有标签，也未解析 HEIF / AVIF 封装中的元数据。缺少字段和损坏数据会跳过。缩略图只查询方向，打开单图才解析详细字段。
- 文件上限 256 MiB，GIF 上限 64 MiB，SVG 上限 8 MiB。Windows WIC 图像上限为 2 亿像素。解码后的单幅图最多 192 MiB，大图浏览会限制最长边到 8192 或 4096 像素。编辑历史最多 32 步，大图会减少步数。
- 目录暂时离线时保留索引。跳过隐藏项、符号链接和 Windows 目录联接。收藏按路径识别，外部移动或改名后可能失效。部分网络盘和外部变化需按 F5 刷新。

## 缓存与升级

相册数据固定保存在 `Sprig.exe` 同级的 `SprigData` 目录，首次启动自动创建。请把程序解压到可写的文件夹。无论从哪个工作目录或快捷方式启动，程序都不会改用 AppData 或其他备用目录。发行版不再接受 `--profile`。

| 文件或目录 | 内容 |
| --- | --- |
| `library-neo.sqlite` | 文件夹、相册名称、照片索引与收藏 |
| `neo.ini` | 主题、排序、缩略图尺寸和显示选项 |
| `thumbs-v2/` | 可重新生成的缩略图 |

原图始终留在原位置。备份相册时，请先退出枝头，再复制整个 `SprigData`。分享软件时只需发送原始发行包或 EXE，避免带上个人路径和照片预览。

**从旧版升级**时，程序不会自动读取、移动或删除旧数据。如果要保留旧版相册，请先退出新旧版本并备份。将旧版实际使用的 `Sprig-NEO-data` 或 `%LOCALAPPDATA%\Sprig-NEO` 整个文件夹复制到新版 EXE 旁，将副本命名为 `SprigData`。如果已有同名目录，请先将其单独备份并移开，避免覆盖或混合两个相册。

如需导入 0.1 版数据，可将 `zhitou.cache` 手动放到空的 `SprigData` 中再启动。只有此目录尚无索引和设置时，程序才会尝试只读导入。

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

脚本用 MSVC x64 和静态运行库在 `build-sprig-ninja` 构建 MinSizeRel，运行无窗口测试，安装到 `dist/Sprig-0.7.4/`。如需运行图形集成测试，在可用的桌面环境下执行 `.\tools\build.cmd -DSPRIG_WINDOW_TEST=ON`。测试使用专用目录和自带样片，检查真实窗口、显示比例、最小窗口布局、按钮与移除确认、排序切换、4K 预览、编辑及返回操作。

修改 `assets/sprig.svg` 后，可构建可选目标 `sprig_icon`，再运行生成的 `sprig_icon.exe assets/sprig.ico`，从同一份矢量图重新生成 Windows 多尺寸图标。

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
.\dist\Sprig-0.7.4\Sprig.exe --folder .\tests\fixtures
.\dist\Sprig-0.7.4\Sprig.exe --properties .\tests\fixtures\exif.jpg
```

可直接传多个图片文件。可选 `--continuous`、`--edit` 和 `--snapshot 新文件.png` 分别用于连续排列、进入图片编辑和窗口截图后退出。截图和照片副本均拒绝覆盖已有文件。

## 许可与致谢

[枝头 Sprig](https://github.com/Ltabsyy/Sprig) 采用 [MIT 许可](LICENSE)。保留 Ltabsyy 的原始署名，感谢 [Janwrice/Sprig](https://github.com/Janwrice/Sprig) 的 Janwrice (Jws) 与 ChatGPT 对新版相册的贡献。EUI-NEO 及第三方依赖保留各自的许可，构建时生成 `THIRD-PARTY.txt`。Windows EXE 内嵌 MIT 许可和第三方声明。

Portions of this software are copyright © 2024 The FreeType Project (www.freetype.org). All rights reserved. FreeType is used under the [FreeType License](LICENSES/FTL.txt).
