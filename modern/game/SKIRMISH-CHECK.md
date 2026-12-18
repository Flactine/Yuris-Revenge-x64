# 首局 x64 遭遇战验收

先用两次无人操作的开局检查固定输入下的帧记录，再用同一配置完成一局，检查采矿、AI 建造、移动和胜负结算。

## 启动条件

使用当前提交构建的 `yr_game_x64`（`gamemd_x64.exe`）和本机测试用游戏目录，保留原运行所需的资源目录结构。可在已配置的 x64 构建目录执行下列命令。集成版需要先能进入主菜单和遭遇战地图。

```powershell
cmake --build $buildDir --config Release --target yr_frame_trace_check
ctest --test-dir $buildDir -C Release -R '^yr_frame_trace_check$' --output-on-failure
node --test modern/game/compare_frame_traces.test.mjs
cmake --build $buildDir --config Release --target yr_game_x64
```

基线 `8d9d3ad7` 的启动诊断在 Blowfish 初始化处受阻。若仍无法进入主菜单，保留 `YR_X64_STARTUP_TRACE` 输出并报告实际到达的阶段。可单独运行帧记录测试和比较工具的测试。真实比赛还需要验证 x64 启动和呈现链。

## 固定起局

两次开局使用同一个 Release 二进制、资源和规则。每次从同一份测试用 `RA2MD.INI` 恢复设置，并启动新进程。记录可执行文件 SHA-256、地图名称和本地资源版本。下面是一套菜单设置。

- 模式选 Battle。地图选本机已有的双人固定地图，例如 Dune Patrol。选定后，两次均用同一个地图文件和版本。
- 人类为美国、蓝色、1 号起点。仅启用第一个 AI 槽位，选普通难度、苏联、红色、2 号起点。双方各自为战，关闭其余 AI 槽。
- 起始资金为 10,000，初始单位数为 1。两次都把速度滑块设到同一位置，例如中间一格，并记录位置。开启快速游戏，关闭超级武器、友军旁建造、基地车重部署和随机宝箱。
- 种子固定为十进制 `12345`。国家、颜色和起点都选具体值。菜单会在比赛 RNG 初始化前解析部分随机选项。

在仓库根目录运行以下示例。预先将 `$testInstall` 设为测试游戏目录，将 `$traceDir` 设为项目构建输出目录下的绝对路径。把配置快照也保存在本地，日志和游戏资源留在版本控制之外。

```powershell
New-Item -ItemType Directory -Force -Path $traceDir | Out-Null
$gameExe = Join-Path $testInstall 'gamemd_x64.exe'
$profile = Join-Path $testInstall 'RA2MD.INI'
$profileSnapshot = Join-Path $traceDir 'fixture-RA2MD.INI'
Copy-Item -LiteralPath $profile -Destination $profileSnapshot
Get-FileHash -LiteralPath $gameExe -Algorithm SHA256

$env:YR_X64_SKIRMISH_SEED = '12345'
foreach ($trial in 'opening-a', 'opening-b') {
    Copy-Item -LiteralPath $profileSnapshot -Destination $profile -Force
    $env:YR_X64_FRAME_TRACE = Join-Path $traceDir "$trial.trace"
    $env:YR_X64_STARTUP_TRACE = Join-Path $traceDir "$trial.startup.log"
    Start-Process -FilePath $gameExe -WorkingDirectory $testInstall -Wait
}
```

每次从主菜单进入遭遇战，核对全部设置后开始。开局期间保持游戏在前台，让模拟自行运行几分钟，再从游戏菜单退出到桌面。比较器会检查两份文件是否有足够的完整帧。记录不足时重新运行并延长等待。每次进程只开一场，避免帧号从零重新开始。重复使用输出目录时给试验另取文件名，启动日志会在已有文件末尾追加。

`YR_X64_STARTUP_TRACE` 也会记录遭遇战第 0 帧的阶段。正常顺序为 `logic entered`、`logic returned`、`sample complete`、`Main_Loop returned`。同时设置 `YR_X64_FRAME_TRACE` 并成功写完和刷新 `E` 尾行时，才会出现 `sample complete`。如果日志只有 `logic entered`，该次逻辑调用尚未返回。未激活或暂停时的提前返回不会写这组阶段。

## 长局摘要

长时间复核模拟一致性时，在启动两局前同时设置 `YR_X64_FRAME_TRACE` 和 `YR_X64_FRAME_TRACE_SUMMARY=1`，每局指定不同的输出文件。对象和阵营仍按原顺序参与计算，文件只包含每帧的 F2 头和 E 摘要。正常结束对局后比较两份摘要。

```powershell
node modern/game/compare_frame_traces.mjs --summary --frames 51000 (Join-Path $traceDir 'a.trace') (Join-Path $traceDir 'b.trace')
```

摘要不提供对象级差异。发现分歧时移除 `YR_X64_FRAME_TRACE_SUMMARY`，复现为两份完整记录并省略 `--summary`。未设置摘要选项时，完整输出仍逐帧刷新。摘要模式在开局第 0 帧保留同步刷新，其余记录每 1,024 帧交给后台写出。正常清场和进程正常退出时等待写完剩余记录。强行终止进程可能丢失尚未落盘的尾部，建议用 `--frames` 指定验收长度。

## 比对开局

```powershell
node modern/game/compare_frame_traces.mjs --frames 1000 (Join-Path $traceDir 'opening-a.trace') (Join-Path $traceDir 'opening-b.trace')
```

比较器要求两侧都有 1,000 条完整帧记录，并报告最早差异的帧号及字段。核对两侧首条 `F2` 头的帧号为 0，种子为 12345。若开局位置、种子或对象状态有差异，保留两份原始文件和首个差异。两局手动退出的帧可能不同，因此开局验收固定比较窗口。省略 `--frames` 可比较两份完整记录。

`F2` 帧记录显式序列化种子、RNG 摘要、阵营与对象状态等诊断字段。进程地址不参与摘要。帧头的结局标记中，位 0 表示胜利，位 1 表示失败，位 2 表示重开，位 3 表示放弃。开局一致证明这些采样字段相同，完整玩法仍需实测。

## 实际完成一局

恢复同一配置和种子，换用 `playthrough.trace` 和独立的启动日志，启动第三个进程。记录各步骤的结果及就近逻辑帧。

1. 展开玩家基地车，建造电厂和矿场。暂停建造开支并等矿车返回，观察卸矿后本方资金上涨。
2. 观察 AI 基地展开、选中和完成至少一个建筑。结合 AI 阵营记录中的待建造建筑 ID、建筑数量变化和画面区分计划与落地。
3. 生产一个地面单位并命令它通过需要绕行的地形。核对单位确实到达目标格附近，查看其对象 ID 对应的坐标变化。
4. 打到正常胜利或失败，检查终局标记、结果界面和返回菜单，再正常退出程序。单独保留尾帧，区分自然结束与手动放弃。

手工操作的落帧可能因输入时机变化。固定开局比对和整局玩法检查各自记录结果。局部测试通过时，即使启动、呈现或模拟阻塞，也只报告已跑到的阶段。
