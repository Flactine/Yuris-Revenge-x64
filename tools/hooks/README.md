# x64 推送前检查

在 Windows 上准备 VS2026 x64 v145、CMake 与 CTest、Python 3.11 以上版本。引擎 Python 环境按仓库 `pyproject.toml` 安装依赖。先按对应仓库的工作流配置好本地构建目录，然后在该仓库根目录安装一次。已有构建目录可直接复用。

```powershell
$check = (Resolve-Path tools/push_check.py).Path
$cmake = (Get-Command cmake.exe).Source
python $check --install --build-dir build/v145-x64 --cmake $cmake
```

- 引擎使用仓库里的 `tools/hooks`，保留原有隐私检查和提交前工具测试。在另一个仓库安装时，将 `$check` 指向这个脚本，切换到扩展仓库根目录，传入该扩展自己的构建目录。万花镜默认用 `Telescope-x64/build/v145-x64`，按工作流打开 `KALEIDO_LOCAL_RULE_TESTS`。扩展安装独立脚本副本，升级时重新安装。不改全局 Git 设置，不覆盖其他钩子。
- 可用 `git push --dry-run` 预检待推提交。引擎钩子优先使用仓库私有的 ASCII 临时目录，以适配旧链接器的 Latin-1 文件。若仓库路径也含非 ASCII 字符，请将临时目录指定到可用的 ASCII 路径。正常 `git push` 自动核对本次推送的提交，扩展只检查各自触发工作流的分支。待推提交须与当前 HEAD 一致，先处理未提交和未跟踪的输入。工具提交的暂存树也须与工作区一致。
- 引擎检查工具测试、独立 SDK 消费者、API 快照和可搜索包、目录契约及游戏成品。扩展各自运行 Release 构建和 CTest。远端仍须完成对应的干净构建、打包和上传。引擎本地未配置 FFmpeg 时，媒体检查由远端执行。
- `git rev-parse --git-path yr-checks` 给出日志和成功记录目录。每项比对输入及输出摘要，匹配时显示 `REUSE`。失败或中断后修正问题再推送。签出内容、编译环境或产物变化时重新检查，沿用原 CMake 目录进行增量构建。
