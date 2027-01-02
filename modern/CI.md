# GitHub 自动构建

[Native x64 build](../.github/workflows/build-x64.yml) 在每次推送和手动运行时执行。没有路径过滤或取消旧运行的设置；一次推送包含多条提交时，构建该次推送的最终提交。当前仅构建现代 x64 引擎。

工作流使用 `windows-2025-vs2026`、Visual Studio 2026 的 v145 工具集及 CMake x64 预设，输出 `RelWithDebInfo` 程序。TibSun 参考头文件固定到 `dbfbfbfaac40364ce7e1cd8fad7bcade5c6fb0d4`。

[静态媒体构建脚本](../tools/build-ffmpeg-static.ps1) 校验 FFmpeg 8.1.4 源码、NASM 和 GNU Make 的 SHA-256，使用本次构建的工具链生成静态库。缓存只保存输入压缩包。Bink 和 Ogg 解码随 EXE 交付。

每次运行构建游戏及 Ogg 检查程序，再用 CTest 检查 EXE 导入表和 Ogg 流式解码。通过打包专项测试后，调用 `package_x64.ps1` 生成离线包。

游戏链接后，`tools/verify-game-x64.ps1` 先检查最终 EXE 的 PerMonitorV2 清单，再用本次构建的着色器工具从源码重新编译 12 个程序，逐一比对 EXE 中的完整字节码。检查只在构建时执行，读取一次 EXE，按每个程序搜索一次，避免仅凭生成文件时间判断版本。成功后才在 EXE 旁写入 `gamemd_x64.exe.verified.sha256`。静态媒体版还会核对普通和延迟导入表，写入 `gamemd_x64.exe.ffmpeg-static.sha256`。打包时复用压缩过程计算的哈希，拒绝缺少记录或内容变更的程序。复制构建产物用于打包时需保留配套记录，运行游戏无需这两份记录。

本地渲染专项测试 `yr_game_raster_warp` 和 `yr_game_raster_hardware` 直接使用本次生成的预编译着色器，覆盖 VXL 阴影透明度、与地形投影的重叠顺序及水面效果。无硬件设备时仅跳过硬件项。独立的 DX11 测试继续覆盖运行时编译路径。

在仓库的 **Actions → Native x64 build → 对应运行 → Artifacts** 下载：

- `Yuris-Revenge-x64-运行编号-提交短哈希` 提供日期命名的 ZIP，含 EXE、可选中文翻译、说明、许可证和媒体构建脚本。
- `Yuris-Revenge-x64-source-运行编号-提交短哈希` 提供同一提交的引擎源码和所用 FFmpeg 源码。
- `Yuris-Revenge-x64-symbols-运行编号-提交短哈希`：与该 EXE 对应的 PDB 调试符号。游戏 ZIP 内也附带同一份 PDB 和记录提交号与哈希的 build.txt。
- `Yuris-Revenge-x64-logs-运行编号`：构建日志、CTest 日志和 JUnit 测试结果。构建失败时也尽量保留已有日志。

产物保留 14 天。压缩包不包含原版游戏或 MOD 素材，运行时仍需自己的游戏数据。CI 的自动回归不代替游戏内的画面、战役和联机验收。

工作流仅请求仓库内容读取权限，不创建 Release、不推送提交，也不依赖自建 runner。若 GitHub 将 fork 的 Actions 停用，需要先在仓库 Actions 页面启用工作流。

## API 索引自动生成

[Native API index](../.github/workflows/api-index.yml) 在分支或标签推送、拉取请求、发布 Release 和手动运行时按当前检出版本生成 `native-api-index-<提交号>` 产物。下载后解压并打开 `index.html` 即可离线搜索。另含 `api-index.json` 和 `API-INDEX.md`，源码链接指向该次检出提交。工作流只有读取权限，不会写回分支或修改安装包。仓库快照过期会在运行记录中告警，产物仍按当次源码生成。

在引擎根目录使用 Python 3.12。第一次运行在项目虚拟环境安装分析依赖。无需游戏资源或两边的 DLL。

```powershell
python -m pip install tree-sitter tree-sitter-cpp
python tools/api_index.py --bundle build/api-index
python tools/api_index.py --check
python -m unittest discover -s tools -p test_api_index.py
```

不带参数时只刷新 [modern/API-INDEX.md](API-INDEX.md)。提交公共接口或引用章节改动时把刷新后的快照一并提交。`--check` 只比较快照，过期时返回非零。新文件应先加入 Git 跟踪范围。本地包内的源码链接以当前 HEAD 为基准，未提交的文件和行号请从本地 Markdown 查看。

生成器读取引擎仓库的公开头、宿主发布和查询点，以及 Git 跟踪的 Markdown 章节。对无法关联具体表类型的服务和无法解析的回调会报错。新增返回无类型指针的入口时检查生成器的 `ERASED` 对照，新增完全不同的注册机制时扩展识别逻辑和回归用例。发布前仍需核对真实 DLL 的服务、可用模式、可选尾部和实际行为。
