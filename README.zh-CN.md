# 尤里的复仇64位重建版

> [第六阶段交接与 617 项迁移记录](modern/phase6/README.md)

[English](README.md)

本项目把《命令与征服：红色警戒 2——尤里的复仇》的 `gamemd.exe` 重建为原生 Windows x64 程序，使用 Visual Studio 2026 和 MSVC v145 工具集编译。项目的目标包括实现原生 GPU 渲染，以及为 MOD 提供有文档的扩展接口。

目前可以编译独立运行的 `gamemd_x64.exe`，用于测试战役和遭遇战。默认优先使用 Direct3D 11 硬件。CPU 绘制的画面可通过 Direct3D 9 或 Windows GDI 输出。

想给引擎开发新功能？从 [通用 API 入门指南](modern/COMMON-API-QUICKSTART.md) 开始。用一座建筑的放置、占领和出售，跑通第一条 C++ 规则及其测试。

移植功能前先查 [API 暴露索引](modern/API-INDEX.md)，按用途、服务名或引擎函数查找声明和引用章节。每次推送生成的可搜索离线版见[索引自动生成说明](modern/CI.md#api-索引自动生成)。

## 官方支持的开源扩展平台

尤里的复仇 x64 项目官方支持以下两个扩展。两者均可独立编译和安装，MOD 可以按需选用。

| 项目仓库 | 用途 |
| --- | --- |
| [Phobos-x64（`phobos-x64` 分支）](https://github.com/wenrui1245/Phobos-Recloud/tree/phobos-x64) | 为 x64 引擎提供 Phobos 的玩法和界面扩展，包括附加效果（AE）、抛射体弹道、超级武器和单位数值显示。 |
| [Rename.dll（rename-x64）](https://github.com/wenrui1245/rename-x64) | 通过 `Rename.ini` 设置游戏窗口标题，统一替换 `rulesmd.ini`、`expandmd01.mix` 等文件名中的 `md`，也可逐项指定文件名。 |

## 项目开发者

- [凌风之云awa（@wenrui1245）](https://github.com/wenrui1245)
- [小行星（@AGAGUGUG）](https://github.com/AGAGUGUG)

本项目基于 [gibbo101/ra2-decomp](https://github.com/gibbo101/ra2-decomp) 重建的引擎源码。

## 旧版 Windows 兼容性

x64 主程序自动检测系统接口，无需改 INI。常用文件操作在 Windows 8 及以上优先使用 `CreateFile2`，Windows 7 缺少该入口时使用 `CreateFileW`。窗口缩放和 Direct3D 11 呈现也会按可用接口回退。

Windows 7 x64 仍需兼容的 Visual C++ 运行库和 UCRT。选择 `Renderer=CPU` 可跳过 DX11 初始化。若随包的 FFmpeg 无法加载，游戏会跳过 Bink 影片，Ogg 音频无法解码，有同名 WAV 的曲目可回退播放。缺少系统压缩接口时，普通回放仍可用，嵌入式关键帧快速跳转不可用。第三方扩展有各自的系统要求。旧系统兼容路径尚未经过 Windows 7 实机整局验证。

## 在 Windows 上编译

安装 Git、[Visual Studio 2026](https://visualstudio.microsoft.com/) 的 **使用 C++ 的桌面开发**工作负载、**MSVC v145 x64** 工具集、Windows SDK 和 **CMake 4.2 或更新版本**。在 Visual Studio 的 Developer PowerShell 中执行以下命令。

```powershell
git clone --branch modern/x64 https://github.com/wenrui1245/Yuris-Revenge-x64.git
Set-Location Yuris-Revenge-x64

New-Item -ItemType Directory -Force reference | Out-Null
git clone --filter=blob:none --no-checkout https://github.com/OpenTS-Developers/TibSun.git reference/tibsun
git -C reference/tibsun checkout --detach dbfbfbfaac40364ce7e1cd8fad7bcade5c6fb0d4

cmake --preset v145-x64
cmake --build --preset v145-x64 --target yr_game_x64
```

生成的主程序位于 `build/v145-x64/modern/game/Release/gamemd_x64.exe`。如果已检出指定版本的 TibSun，可通过 `-DTIBSUN_CODE_DIR=<检出目录>/code` 指定头文件目录。

如需运行自动测试，先执行 `cmake --build --preset v145-x64` 编译测试目标，再执行 `ctest --preset v145-x64`。

### 在 Visual Studio 中调试

指定已有的游戏资源目录，重新生成解决方案。

```powershell
cmake --preset v145-x64 "-DYR_GAME_DATA_DIR=C:/Games/YurisRevenge"
```

在 Visual Studio 2026 中打开根目录的 `YurisRevenge-x64.slnx`，选择 **RelWithDebInfo | x64**，将 `yr_game_x64` 设为启动项目，按 **F5**。该解决方案已纳入版本控制，使用相对路径引用 CMake 生成的游戏工程；首次检出或清理 `build` 后，先执行上面的配置命令。启动项目直接运行构建目录里的主程序，从 `YR_GAME_DATA_DIR` 读取 MIX、INI 和其他游戏文件。配置了 `FFmpeg_ROOT` 时，调试器也会把 SDK 的 `bin` 目录加入进程的 PATH。

需要查看全部自动测试工程时，打开 CMake 生成的 `build/v145-x64/yr_modern.slnx`。

## 自动构建

每次推送都会通过 GitHub Actions 使用 VS2026/v145 自动构建 x64 程序并运行回归。成功后，在该次运行的 **Artifacts** 下载按日期命名的程序包（含内置 FFmpeg 的 EXE、配套 PDB 和注明 Git 提交号与文件哈希的 build.txt），也可下载构建与测试日志。[自动构建说明](modern/CI.md)

## 运行游戏

1. 将已安装的《尤里的复仇》1.001 游戏目录复制一份，保留原有 MIX 容器和其他资源。
2. 把 `gamemd_x64.exe` 放进游戏副本并直接运行。仓库提供引擎源码，运行时使用你自己安装的游戏资源。

### 崩溃报告

引擎捕获致命错误时会保存 `Debug\except.txt`，并询问是否生成小型转储。选“是”后，`crash.dmp`、本次报告和本次生成的 `debug.log` 会放进 `Debug\snapshot-年月日时分秒毫秒`。如果没有启用日志，快照里只有转储和报告。点击“打开 Debug 文件夹”即可找到快照。引擎不会自动上传文件。转储和日志可能包含私人信息，请只把快照文件夹私下发给可信的作者。[排查与调试说明](modern/EXCEPTION-REPORT.md)

### 从 CnCNet 客户端启动游戏

在测试用游戏目录放入 `gamemd_x64.exe`。修改 `Resources\ClientDefinitions.ini` 已有的 `[Settings]`，以 WD 客户端为例，保留其他必需资源和客户端自己的文件检查。

```ini
[Settings]
GameExecutableNames=gamemd_x64.exe
GameLauncherExecutableName=
ExtraCommandLineParams=
RequiredFiles=gamemd_x64.exe
CompatibilityCheckExecutables=WDLauncher.exe,gamemd_x64.exe
```

重启客户端后，它会写入 `spawn.ini` 并自动追加 `-SPAWN`。也可在同一目录执行 `.\gamemd_x64.exe -SPAWN` 复测这份配置。一局结束后进程退出，客户端恢复。直接双击仍进入游戏主菜单。

部分旧客户端默认将游戏限制在一个逻辑核心。若仅通过客户端启动时卡顿，请在 `Resources\Renderers.ini` 当前渲染器的节内（例如 `[CnC_DDraw]`）设置 `SingleCoreAffinity=false`，再完全退出并重开客户端。该选项由客户端在启动游戏前读取。详见[长帧定位](modern/PERFORMANCE.md#客户端启动与长帧定位)。

- 遭遇战支持一名本地玩家或观察者，最多七个 AI。支持国家、颜色、难度、队伍、起点及常用开局选项。依赖原版大厅的合作、围攻及不可用模式回退到普通遭遇战。
- 战役使用客户端指定的单个任务。客户端启动时，存档和读档使用 `Saved Games\*.SAV`，仅接受当前 x64 存档格式。直接启动仍使用游戏根目录。
- 客户端单机默认每 `7200` 个模拟帧轮换保存 `AUTOSAVE1.SAV` 至 `AUTOSAVE5.SAV`。在 `[Settings]` 设置 `AutoSaveInterval` 或 `AutoSaveCount` 为 `0` 可关闭定时轮换。`NextAutoSaveNumber` 从 `0` 开始。`DisableSaveLoad=yes` 可禁止单机新局存读档。
- 联机新局需要各方使用同一版 x64 引擎、相同的地图和规则。各方应使用相同的协议（默认 `Protocol=2`，动态时序用 `Protocol=0`）、一致的种子和游戏编号，并在开始前确定每个玩家的国家与颜色。可使用 IPv4 直连或客户端给出的中转端点。已验证本机双客户端，公网服务和跨机环境仍待验证。详见[联机说明](modern/MIGRATION.md#cncnet-启动)。
- `[CreditsFactor] Multi2=1.5` 将第二个席位的开局资金设为 `Credits` 的 1.5 倍，小数部分舍去。联机时真人按颜色编号升序排列，AI 接在其后。
- `[Settings]` 中可用 `DefeatedBecomesObserver=yes` 让战败者在对局继续时转为观察者，用 `ContinueWithoutHumans=yes` 让最后一名真人出局后 AI 继续对战。两项默认关闭，已有开局观察者的对局仍可观看 AI 决出胜负。
- 房主和多名客机玩家可以同时观战。每名观察者占用八个席位中的一个并参与同步，不占用地图出生点，不列入结算排名。多人观战仍待实际联机验证。
- [联机存档与恢复](modern/MIGRATION.md#联机存档与恢复)处于实验阶段。保留原对局席位，每人使用自己在同一帧保存的文件。允许更新网络地址和端口，仍待跨机实测。
- 此入口不加载 Syringe 或 32 位插件。暂不支持与 32 位客户端混玩、旧引擎录像和客户端成就上报。

### 可选的 Bink 动画支持

若要播放 Bink 1 动画，使用已验证的 FFmpeg 8.1.4 win64 LGPL 共享库 SDK。将 `FFmpeg_ROOT` 指向解压后的目录，该目录应包含 `include`、`lib` 和 `bin`，然后重新编译。

```powershell
$ffmpegSdk = 'C:/path/to/ffmpeg-sdk'
cmake --preset v145-x64 "-DFFmpeg_ROOT=$ffmpegSdk"
cmake --build --preset v145-x64 --target yr_game_x64
```

将重新编译的主程序与 SDK 的 `bin` 中的 `avcodec-62.dll`、`avformat-62.dll`、`avutil-60.dll`、`swresample-6.dll` 和 `swscale-9.dll` 一起放入游戏目录。未配置 `FFmpeg_ROOT` 的构建会跳过 Bink 动画。 [原生 Bink 构建说明](modern/README.md)

在仓库根目录双击 `package_x64.cmd`，即可将已编译的主程序和配套的 x64 FFmpeg DLL 一起打包。[离线打包说明](modern/OFFLINE-PACKAGE.md)

### 对局性能显示

对局中按 Esc 下方的 **~ 键**（无需 Shift），左下角依次显示实时与本局平均 FPS、增加 1% Low、再增加 CPU、内存和 GPU 占用。第四次按键隐藏。可在键盘设置的“开发”分类中修改 `FPSCounter`。已有绑定优先。

第三档只统计游戏进程。CPU 显示游戏占总处理能力的比例，RAM 显示游戏驻留内存的 MiB 数及其占物理内存的比例，GPU 显示游戏在当前显卡上占用率最高的引擎读数。CPU 和 GPU 行还会显示硬件型号。面板使用半透明黑底，指标各自按绿、黄、红变色。灰色 `--` 表示样本不足或读数不可用。[统计方法与阈值](modern/ARES-INTEGRATION.md#311-对局性能显示)

### 战场渲染和画面精细度

在 `RA2MD.ini` 已有的对应节中修改以下键，重启游戏生效。也可以在游戏选项中直接调整画面精细度。

```ini
[Video]
Renderer=Auto

[Options]
DetailLevel=2
```

- `Auto` 默认优先使用 DX11 硬件（功能级别 11_0 或以上）。首次启动或缓存失效时在当前设备上校准。只有基础渲染已经超出单帧预算且 CPU 明显更快时才自动选 CPU。对局中不会因瞬时掉帧自动降档。
- `GPU` 优先使用 DX11 硬件渲染。它与 `Auto` 在启动时无法初始化所需设备的情况下都会转到 CPU 输出。
- `CPU` 从启动画面起跳过 DX11。软件绘制使用 RGB565，优先通过 DX9 显示，DX9 不可用时改用 GDI。手动选择或自动回退到 CPU 绘制时，动态阴影、天气等额外视觉效果全部停用，特效面板无法打开。引擎保留玩家的 RGB888 和特效设置，恢复 GPU 绘制后按画质和设备能力重新应用。

如果 `Auto` 已成功创建 DX11 设备，随后因性能校准选择 CPU 绘制战场，窗口会继续使用已有的 DX11 设备。需要完全跳过 DX11 时请选择 `CPU`。客户端和第三方扩展可能有各自的显卡要求。

| 画面精细度 | 可以使用的效果（还需渲染路径支持） |
| --- | --- |
| 高（2） | 全部可选，包括水面与反射、局部光照、昼夜光照、动态阴影、云影 |
| 中（1） | 地形起伏、环境光遮蔽、Bloom、VXL 光泽、SMAA |
| 低（0） | VXL 光泽、SMAA |

调低精细度会暂时禁用对应效果，调回原档后恢复先前选择。调到高档不会强行打开所有效果。

使用 GPU 绘制时，对局中按 **Home** 打开特效面板，回放时按 **Ctrl+Home**。指向或选中一行，两条进度条分别显示当前渲染负载和切换该组效果后的预计负载。灰色项受画质或硬件限制。负载达到 85% 时变黄，超过 100% 时变红，仍允许手动开启。

**100% 代表目标帧率下一帧可用的全部时间**。例如，单机 5 速目标为 60 FPS，4 速为 30 FPS。同样的渲染开销在 5 速下占 60%，在 4 速下就占 30%。单机 6 速不限帧，面板以 60 FPS 作参考。使用联机协商计时的对局跟随协商帧率，回放跟随回放目标。预计节省或增加的百分比按同一帧预算计算，例如从 80% 降至 65% 就是省下 15% 的帧预算。数值仅估算渲染开销，实际帧率还受模拟、网络等待等影响。

**简体中文附件**随离线包提供。把 [stringtable98.llf](modern/translations/stringtable98.llf) 从 `zh-CN` 目录复制到游戏根目录，重启游戏即可。如果已有同名文件，请改用空闲的 `stringtable00.llf` 至 `stringtable99.llf` 编号，或将 `YRHUD:` 键合并到现有 CSF / LLF 中。未提供或为空的键逐项使用内置英文。

估算使用当前渲染路径的校准结果和近期采样。同组滑块共用一份开销估计。地图内容、特效强度和单位数量都会改变开销，模拟等其余工作也占用时间，估算无法保证实际帧率。详见[估算方法](modern/PERFORMANCE.md#战场渲染预算)。

### 战场缩放

在 x64 对局里，把鼠标移到战场上，向上滚动放大，向下滚动拉远。每格调整 25 个百分点，范围为 50% 到 200%。双击鼠标中键回到 100%。镜头尽量保持指针下的地图位置不动，靠近地图边缘时会受边界限制。滚轮在侧边栏上仍用于原有操作。

视野平滑过渡，侧边栏和底部指令栏保持各自尺寸。暂停或任务脚本临时接管镜头后，会恢复原倍率。读档后回到 100%。高分辨率下可用的最远档位受渲染缓冲区大小限制，例如 3840×2160 下通常只能拉远到 75%。

### 悬浮建造栏

| 对局快捷键 | 操作 |
| --- | --- |
| Ctrl + Shift + F7 | 开启悬浮建造栏，继续按可将列数上限从 2 循环调至 8 |
| Ctrl + Shift + F6 | 开关本局快捷栏。上排收藏常用项目，下方保留四个普通分类 |
| Ctrl + Shift + F8 | 收起悬浮建造栏，只保留雷达面板。再按恢复完整侧栏 |
| 鼠标滚轮 | 在对应分类上逐行滚动，在战场上缩放镜头 |

双列和三列沿用 [PR #5](https://github.com/wenrui1245/Yuris-Revenge-x64/pull/5) 的固定宽度方案。选四至八列时，从三列起按项目数向左扩展，快捷栏和普通栏以项目较多的一栏为准，始终等宽。例如上限为八列，两栏各有三个项目时只显示三列，解锁第四项后再向左增加一格。设置 `SidebarScale=150` 时，三至八列的建造图标均为原图大小 60×48 像素。

分类按钮和底部控件始终与雷达对齐。有图标的整格都能点击。普通栏最多显示五行，快捷栏固定一行。实际列数和行数受可用空间和原版按钮数量限制。没有可建造项目的分类自动收起，全部为空时仅保留雷达面板。重新解锁项目后自动恢复。切换显示不会取消生产。

打开快捷栏后，按住 Alt 左键点击下方项目即可收藏，最多八项，不重复添加。左键点击上排直接生产或放置，按住 Alt 将一个快捷项拖到另一个上面可交换位置，右键移除并自动补位。上排放不下时，快捷栏下方会出现与底栏相同的原版翻页按钮，也可在上排滚动滚轮。新收藏的项目会自动翻到所在页，翻页不影响下方分类。下方仍可正常切换分类、暂停和取消生产。快捷项随原建造列表移除，临时资金不足不会清空收藏。切换面板保留本局收藏，新开对局或读档清空，不写入存档或配置文件。

x64 对局中按 **Ctrl + Shift + F8** 可在完整侧边栏和右上角悬浮雷达之间切换。悬浮面板保留资金、雷达、维修和出售按钮，隐藏建造标签与图标。面板下方的战场可以框选和下令。资金上方的绿条表示用电占发电量的比例，缺电时变红。雷达是否可用仍遵循原有规则。读档后恢复完整侧边栏。

按下快捷键后，建造栏会从右侧平滑滑入或滑出，动画中再次按键即可反向。悬浮模式下，镜头抵达地图右边界后继续向右滚动，战场会向左滑出一个面板宽度，右侧空位由金属底板补齐。雷达和底部命令栏保持原位。向左滚动会先收回底板，继续向左即可移动镜头。滑动中可以反向，底板不接受战场指令。

#### 可选侧栏素材

悬浮栏支持万花镜的单帧 SHP 散文件命名。将素材放入游戏目录，使用 `sidebar_阵营编号_部件名.shp`，例如 `sidebar_0_grid_left.shp`。编号按当前玩家阵营读取，前三个阵营还依次支持 `allied`、`soviet`、`yuri` 别名。沿用当前阵营的侧栏调色板。

| 分组 | 部件名与原始尺寸 |
| --- | --- |
| 建造行 | `grid_left` 22×50、`grid_cell` 60×50、`grid_last` 60×50、`grid_right` 26×50 |
| 装饰横条 | `support_left` 84×24、`support_tile` 60×24、`support_right` 84×24 |

两组独立加载。组内素材缺失或校验失败时，整组使用当前阵营的原版素材。雷达、分类按钮和底栏靠右对齐，装饰横条只显示在建造行向左延伸的范围内。此处不读取万花镜的 HPK 包。

### 侧边栏缩放

对局侧边栏可以整体放大。在游戏目录中与 `gamemd_x64.exe` 同级的 `RA2MD.INI` 里加入：

```ini
[Video]
SidebarScale=150
```

`100` 为原版 168 像素宽，也是默认值；`200` 为两倍，100 至 200 之间的整数百分比都可以使用。侧边栏保留原版布局，再按该比例整体合成，因此雷达、建造图标、金额和按钮一起缩放，战场和底部指令栏占用剩余宽度。屏幕高度放不下两排建造图标时，客户端会自动降低比例。该值只在启动时读取，修改后需要重启游戏。对局中打开暂停对话框时，暂停背景仍按原版尺寸绘制侧边栏。

### 侧边栏列数

建造图标每行可以显示 3 至 5 列。在 `RA2MD.INI` 的 `[Video]` 中加入：

```ini
[Video]
SidebarColumns=3
```

`2` 为原版两列（默认）；`3` 至 `5` 会把每行格子连同其中的图标、文字和进度钟等比缩小，侧边栏宽度、战场、雷达和底部指令栏都不变。其他数值按 `2` 处理。滚动、悬停、点击和提示框都跟随缩小后的格子，观察者界面保持原版布局。该值只在启动时读取，修改后需要重启游戏。同时启用 `SidebarScale`（大于 100）和多列时，建造图标网格会按最终屏幕分辨率合成，每个图标从原生美术只缩放一次，因此三列以上的图标保持清晰；侧边栏顶部、标签、雷达和提示框仍沿用整体缩放。

### 现代鼠标操作

单位和建筑可以使用现代 RTS 鼠标操作。在游戏目录的 `gamemd_x64.exe` 旁的 `RA2MD.INI` 中加入：

```ini
[Options]
RightClickCommand=yes
```

默认值为 `no`，保持原版操作。启用后，左键点击单位或建筑即可选择，按住左键拖动可框选；左键点击空地会取消选择，按住 Shift 点击空地则保留选择。右键对当前选择下达上下文指令：移动、攻击、进入、占领、采矿、维修、部署已选中的可部署单位，或将已选中的建筑设为主建筑。右键不会选择任何东西，普通状态下也不会取消当前选择；按住右键拖动仍然用于平移镜头。左键双击一个单位（在系统双击时间内）会按照游戏原有的同类选择规则，选择屏幕内己方同种单位；按住 Shift 双击则将其加入当前选择。平时小地图仍使用原有处理程序，但左右键功能互换：左键让镜头回中，右键让已选单位前往该位置。规划模式（默认按住 Z）下，左键保留原有的下令行为，右键也会下达同样的命令，战场和小地图均如此。建筑放置、维修、出售、电力、路径点、信标、超级武器瞄准和攻击移动模式保持原有行为。要部署单位或把建筑设为主建筑，请先左键选中它，再右键点击。该值在启动时读取，修改后需要重启游戏。

### 血条显示

在与 `gamemd_x64.exe` 同目录的 `RA2MD.INI` 中设置显示模式，重启游戏生效。

```ini
[Options]
HealthBarMode=1
```

选中对象的血条保持原样。未选中时，`0`（默认）仅在悬停时显示，`1` 为可见单位和建筑常驻显示，`2` 仅为受损单位和建筑自动显示。三种模式都保留悬停显示。自动显示会跳过伪装和隐藏对象。数值限制在 0 至 2 之间。

## LLF 可编辑文本

在游戏目录新建 UTF-8 文件 `stringtable00.llf`，也可以放进启动时已加载的 MIX。文件可以带 BOM。保存后重启游戏，无需额外 DLL。保留 `ra2md.csf` 作为基础语言表。

```yaml
# 第一处英文冒号加空格分隔标签和正文
Name:Example: 曙光
Brief:Example: >-
  前往指定区域。
  任务目标: 保护建筑。 # 此处是注释
    [color=#FFAA00]注意剩余时间[/color]
Tip:Example: 第一行
  第二行
```

- 引擎先加载所有 CSF，再依次加载 `stringtable00.llf` 到 `stringtable99.llf`。编号可跳过。同名文件优先使用散装文件。不同表中同一标签以后加载的为准，即使 `00.llf` 也能覆盖 `99.csf`。
- 续行以两个半角空格开头，多余缩进保留。`>-` 可省略，单独使用且无续行时可清空标签。空行会跳过，只含两个空格的一行会在正文中保留空行。
- 行首或半角空格后的 `#` 开始注释。要在这些位置显示井号可写 `\#`。例如 `[color=#FFAA00]` 中的井号不需要转义。
- x64 引擎的 CSF 和 LLF 标签最长 255 字节，英文字母不区分大小写。整个语言表最多 20,000 个值。正文使用 UTF-8，实际显示取决于字体覆盖范围。翻译时保留原文中的 `%s`、`%d` 等占位符。
- 同一文件出现重复标签会告警并采用最后一条有效记录。正文或续行含无效 UTF-8 时跳过整条记录，保留之前的值。加载 LLF 时，游戏目录下的 `YR-LLF.log` 记录每份文件的读入数量和前 100 条告警，包含行号。

## x64 平滑字体

在游戏目录新建 `YR-Font.ini` 并重启游戏，即可让通过游戏主字库绘制的文字使用 DirectWrite。

```ini
[Font]
Enabled=1
Family=Microsoft YaHei UI
File=
FaceIndex=0
Weight=400
LegacyWidths=0
```

- 可填写 `File=Fonts\MyFont.ttf` 直接使用本地 TTF、OTF 或 TTC 文件，无需安装。多字体文件用 `FaceIndex` 指定字面序号，从 0 开始。文件名可包含中文和空格。推荐将 INI 保存为 UTF-8（有无 BOM 均可），也支持带 BOM 的 UTF-16 LE。无效的 UTF-8 会尝试系统代码页。
- 文件缺字时，依次尝试系统字体 `Family` 和原版 `GAME.FNT`。`Weight` 指定系统字体字重，取值 1–999。原字库仍提供行高和缺字回退，请保留。直接画在素材里的文字不变。
- 默认按字体自身比例排版，换行位置可能变化。固定布局需要原字宽时可设 `LegacyWidths=1`。设 `Enabled=0` 或移除配置文件即可恢复点阵字体。

### 在同一行混用字体

字母、数字、汉字和标点可以自动分配字体，无需逐条编辑 CSF。将下面的示例用作独立配置。`[Fonts]` 右侧可填已安装的字体族名，也可填相对游戏目录的文件路径，如 `Chinese=Fonts\中文 字体.ttf`。未配置的类别使用 `Default`，缺字再回退到主字体。

```ini
[Font]
Enabled=yes
Default=Chinese

[Fonts]
Chinese=Microsoft YaHei UI
English=Segoe UI
Number=Consolas
Title=Georgia

[Font.Chinese]
Size=16
Weight=400

[FontMapping]
Chinese=Chinese
Latin=English
Digits=Number
Punctuation=Chinese

[TextStyle.Warning]
Font=Chinese
Color=255,70,70
Size=18
Bold=yes
Shadow=yes
```

在 CSF 或 LLF 文本中可用 `[Warning]警告[/Warning] 电力不足 [font=Title][i]Power[/i][/font] [color=#FFAA00]350/620[/color]`。还支持 `[b]粗体[/b]`、`[shadow]阴影[/shadow]` 和 `[size=20]标题[/size]`。标签可嵌套，按相反顺序关闭，或用 `[reset]` 一次重置。字号取 4–64，固定尺寸控件可能裁剪过大的文字。昵称和聊天中的方括号按原文显示。

### CSF 和 LLF 富文本

原版位图字体和矢量字体都能直接使用语言表中的富文本标记，无需单独开启。下面是一个 LLF 示例。CSF 编辑器中只需填写对应的正文。

```yaml
Brief:Bridge: [bg=#173653][color=#FFDC70][b]主要目标[/b][/color][/bg][br]守住[u]东侧大桥[/u]。
Info:Price: 造价[tab][s]1200[/s] [color=#66FF99]900[/color]
```

| 标记 | 效果 |
| --- | --- |
| `[u]文字[/u]`、`[s]文字[/s]` | 下划线、删除线，线条跟随文字颜色 |
| `[bg=#173653]文字[/bg]` | 局部实色背景，自动换行后每行独立绘制。颜色也可以写成 `23,54,83` |
| `[br]`、`[tab]` | 换行、移动到下一个制表位 |
| `[style=Warning]警告[/style]` | 调用 `YR-Font.ini` 中的 `[TextStyle.Warning]`，也可以简写为 `[Warning]警告[/Warning]` |
| `[[b]示例[[/b]` | 按原文显示 `[b]示例[/b]` |

预设中可以添加 `Background=#173653`、`Underline=yes` 和 `Strike=yes`。标记最多嵌套 16 层。保留原有格式占位符，如 `[b]%s[/b]`。只有使用游戏主字库绘制的语言表文本支持这些样式。

关闭矢量字体或字体加载失败时，文字使用 `GAME.FNT`。此时 `[font=...]` 保留内部文字和其他样式，字体仍为原版字库。`[size=...]` 按最近邻缩放位图，`[i]` 将像素行向右倾斜。字库缺字时仍显示原版占位符。

#### 行内图标与渐变

```yaml
Info:Power: [pcx=power.pcx,16] 电力 [gradient=#8EEDFF,#3080FF]+200[/gradient]
Info:Rank: [shp=rank.shp,1,cameo.pal,18] [b]晋升[/b]
```

图标文件取自游戏目录或已加载的 MIX，只写文件名。支持 8 位索引色 PCX、24 位 RGB PCX 和 TS/RA2 格式 SHP。富文本图标的索引 0 透明，RGB 图标转为游戏色深后以黑色为透明色。SHP 参数依次为文件名、从 0 开始的帧号、色盘和高度。默认取第 0 帧和 `cameo.pal`，可用 `unit~~~.pal` 匹配当前战区。

原图画布最大 512×512。显示高度默认 16 像素，可填 4 到 64，宽度按比例计算，最多 128 像素。图标占一个显示位置，随文字换行和裁剪。资源缺失或帧号超出范围时跳过图标，不留空位。渐变按非空白文字逐字过渡，换行和逐字显示不会重置颜色，图标保持原色。

可在 `YR-Font.ini` 里为常用图标和渐变命名。以下配置可在各语言表中复用 `[icon=Rank] [Gold]晋升[/Gold]`。单个字体会话最多登记 512 种图标配置。

```ini
[Icons]
Power=power.pcx,16
Rank=rank.shp,1,cameo.pal,18

[TextStyle.Gold]
Color=#FFF4A8
GradientEnd=#FF8A30
Bold=yes
```

中文路径的散装资源和 `spawn.ini` 里的地图名、玩家名建议统一使用 UTF-8。原有的文件名长度限制仍适用。游戏内玩家槽位最多 19 个 UTF-16 码元，旧联机消息中的窄字符名称最多 19 字节，按完整的 UTF-8 字符截取。

## MOD 支持

升级前请查看 [MOD 迁移指南](modern/MOD-MIGRATION.md)，核对 AI 难度顺序等与 Ares 3.0p1 不同的 INI 写法。

把可信的原生 x64 扩展 DLL 放在 `gamemd_x64.exe` 旁边即可自动加载。需要指定加载列表时，使用 `YR_X64_EXTENSION` 和 `YR_X64_EXTENSIONS`。面向原版 32 位引擎的 DLL 需要移植到 x64 ABI。详见[扩展配置和 ABI](modern/README.md#native-x64-extension-host)。

## 许可证

引擎源码采用 GPL-3.0-or-later，适用的 Electronic Arts 条款见 [COPYING.md](COPYING.md)。工具、数据和其他组件的许可见 [LICENSE](LICENSE) 及源码文件头。本项目由爱好者独立开发。
