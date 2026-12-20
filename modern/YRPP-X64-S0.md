# S0 · x64 离线基线

[返回 YRpp-x64 与 ECS 计划](YRPP-X64-ECS-PLAN.md) · [采集脚本](../tools/yrpp_s0.py) · [逐轮结果](YRPP-X64-S0.csv)

**结论。** 在固定开局中，五组整帧中位数落在 125–128 µs，组间差距小于单组跨轮波动。应先复用现有服务和快速返回。要判断到期索引的收益，E1 还需做可计数的集中恢复负载。S0 没有更换调度器，没有可报告的优化幅度。

## 版本与输入

| 项目 | 远端分支 | Release 源码 |
| --- | --- | --- |
| 引擎 | fork/modern/x64 | `a08561e592c696d3ef38a738273571b1b6cc7ad5` |
| P，Phobos | origin/phobos-x64 | `a25653784738873e889401dcef35e2ff9a81de26` |
| K，万花镜 | origin/port/x64 | `dcc8efdf0e48ca8c51862f519e5e60e49d07dca9` |

先 fetch，再按提交检出。旧插件检出 `869bbe7f` 和 `c8510d8` 均落后两次提交，未用于本表。新 P 在 `src/sidebar.cpp` 发布 `yr.shield.policy` 和 `phobos.attach_effect`。x86 只参照 Phobos-Mix 的 `c88edc51` 相关函数，未将旧程序的性能混入本表。

- Ryzen 9 9955HX，GeForce RTX 5060 Laptop GPU，Windows x64，MSVC v145 Release，DX11，1024×768 窗口。独立桌面离线启动 `-SPAWN -WIN`。速度 0，观察者不输入，两个 AI，国家索引 0、2，出生点 0、1，资金 10000，科技等级 10，无箱子，种子 12345。
- `aitest.yrm` 的 SHA-256 为 `ed03104cb8ac77edecd0c59b5bd08e6bef1b952111932e332aa9c53a36b35b00`。脚本仅改临时副本，在 `--rules` 下启用建筑让路，并为 AMCV、GACNST、GAPOWR、E1、MTNK、CMIN 配置 10/100 护盾、每 45 帧恢复 5 点和 180 帧的护甲 AE。生成的 `spawnmap.ini` 为 `8a325d8c8d3047454339b429aedc1b4a3595cf4612ea5392da7184423b734caf`。各组输入相同，规则是否生效取决于可用服务。
- 使用本地 YR 的九份 MIX。每轮实验的 `inputs.json` 含地图、MIX、EXE 和两份 DLL 的 SHA-256。不要提交游戏素材。源码版本相同的重新链接产物也可能有不同的二进制指纹。

## 时间与重复性

每组独立启动两次做摘要，另启动五次计时。按 none、P、K、PK、KP 循环轮换起始位置，双字母首位表示主插件。每轮验证实际载入的 DLL 路径、宿主成功标记、无组回滚、无失焦、帧号连续。计时关闭逐帧摘要，在 `cadence-*.csv` 排除 0–599 帧，用 600–2399 帧，共 45,000 个逻辑帧。试跑曾检测到帧号不连续，丢弃该次实验。正式五轮无重采。

每格依次为 P50 / P95 / P99，单位 µs。P50 取中位数，尾部分位数取向上取整的秩。每轮独立计算，再对五轮结果取中位数。最后两列是整帧 P50 的最小至最大值和采集完毕附近进程工作集的中位数。

| 加载 | frame_us | logic_us | 整帧 P50 范围 | 工作集 MiB |
| --- | --- | --- | --- | --- |
| 无 | 125 / 396 / 1101 | 11 / 35 / 107 | 123.5–129 | 241.66 |
| P | 126.5 / 407 / 1225 | 12 / 33 / 118 | 125–129 | 240.04 |
| K | 128 / 443 / 1260 | 11 / 35 / 113 | 127–132 | 240.78 |
| P → K | 126 / 383 / 1098 | 12 / 33 / 104 | 122–128 | 240.91 |
| K → P | 125 / 393 / 1227 | 12 / 35 / 122 | 123–130 | 241.41 |

**如何读数。** 每 1800 个计时帧只有 19–22 次 Present，尾部易受显示提交、系统调度和周期性工作影响。双插件正序整帧 P99 为 1042–1211 µs，逆序为 988–1264 µs，范围重叠。不能用这些数字换算玩家帧率或断言加载次序优劣。开局逻辑对象数由 51 变为 68。没有覆盖后期拥堵、大规模交火、频繁转换或多人同步。工作集是一次采样，不能据此推导分配次数。

**摘要覆盖。** 十份 [F2/E 摘要](game/frame_trace_capture.cpp)逐帧覆盖 0–2399，统一 LF 后 SHA-256 均为 `e92ea170e740779027a60b8f972ace5a7c6229a56de844ad7147348b885ace69`。含随机状态、对象身份、位置、生命、部分标志和 House 生产经济状态。护盾、AE 内部记录、每条命令和伤害次序均未完整编码。摘要相同不能证明特定效果在实局被触发。未采集实局活跃实例数、分配次数、跨 DLL 调用计数或索引维护时间，不能按零计。

## 三条路径与缺口

### 建筑让路

- **原调用。** `Phobos-Mix/src/Ext/BuildingType/Body.cpp` 的 `CleanUpBuildingSpace` 从建筑占地、`FirstObject / NextObject`、`GetCurrentSpeed`、`Locomotor->Is_Moving` 和 `IsClearToMove` 判断阻挡与出口。旧对象布局和地址调用不能直接跨 x64 DLL。
- **读取。** [宿主](game/extensions/placing.cpp)从 `src/cell.cpp` 预览，`src/house.cpp` 走 `Wait / Tick`，`src/unit.cpp` 走 `DeployDelay`，`src/building.cpp` 走 `AIPlacement`。`Scan` 按 `Occupy_List(true)` 读取有效格，`CanVacate` 查整条占用链并跳过展开者。`Movable` 核验关系、运动限制和手动控制。移动中已有目的地的对象与静止阻挡分开。只检查实际请求占地和局部出口。
- **决策和写入。** `Phobos.ExtendedBuildingPlacing` v1 的 `assign` 接收候选索引和偏移，P 的 `src/placing.cpp` 匹配出口。宿主 `Evacuate` 复核结果，跳过相同排队目的地，调用 `QueueMission / Assign_Destination`。等待、取消、超时和生产物身份由宿主维护。缺服务或关闭标签时保留原生放置判定，缺扩展表时不启用自动重试。
- **S1 缺口。** [yr.techno.reader](game/extensions/techno_ref_api.h) 有代际引用、类型、所属、血量和效果摘要。它未提供按占地分批读取地格占用链、桥层、移动状态及可通行性的通用视图。[yr.simulation.v1](game/extensions/simulation_api.h) 也没有通用移动提交。先拿不规则占地、友敌混格、自身排除和无出口做只读比较。保留宿主唯一发令点。

### 护盾

- **原调用。** `src/New/Entity/ShieldClass.cpp` 的 `AI / SelfHealing / RespawnShield / ReceiveDamage` 管理 HP、计时和伤害。
- **读取和写入。** P 的 `src/shield_policy.cpp` 解析注册表和类型配置。[rules_session.cpp](game/extensions/rules_session.cpp) 调用 `Begin / Bind / Warhead`。宿主按类型缓存规则，K 可通过 `yr.health_bar` 提供护盾条样式。`src/techno.cpp` 启用后进入 [Tick](game/extensions/shields.inc)，同型且没有到期任务就返回。换型重绑，恢复前核验断电和 EMP。`Damage` 处理穿透、击破及护甲，修改剩余伤害、`ShieldPoints / ShieldDue`。`Read` 只供显示。缺服务或没有有效绑定时保持原生伤害路径。
- **E1 缺口。** 当前快路径已避开多数配置查询。到期索引必须计入受击改期、断电后恢复和对象销毁成本，保留原有阶段及同帧顺序。N005 管理护盾，不另设第二份可写点数。

### Phobos 附加效果

- **原调用。** `src/Ext/Techno/Body.Internal.cpp`、`Hooks.Firing.cpp` 和 `src/New/Entity/AttachEffectClass.cpp` 通过 `Attach / AI` 处理自带、弹头来源和持续效果。
- **读取和写入。** P 的 `src/attach_effect.cpp` 提供 `phobos.attach_effect` v1。宿主按单位、武器和弹头绑定规则。[PauseForObservation](game/extensions/observation_runtime.inc) 调 [Update](game/extensions/attach_runtime.inc)，`src/techno.cpp` 在进入、开火和受击时另走 `Update / Hit`。`Seed / Health / Rebuild` 处理类型、阈值、来源通道、延迟、过期及乘数。实例归宿主，首次应用可调整 `Arm`。无有效策略时跳过 pAE，清场时重置绑定，保留其他效果系统。
- **E3 缺口。** 到期时间不能替代移动、受击、弹药、供电或乘客离开等事件。区分调用者、来源通道和效果名，保留 N001 的结算归属和独立的 kAE 语义。此轮只验证同名效果的两个通道，不外推到所有来源及存读档。

## 复跑

在独立引擎检出根目录执行。需要 Windows x64、VS 2026 v145、CMake、Python 3.11+、本地素材和可用 DX11。将环境变量 `TIBSUN_CODE_DIR`、`P_SRC`、`K_SRC`、`YR_ASSETS`、`YR_MAP` 分别指向 tibsun 的 code 目录、P 仓库、K 的 Telescope-x64 子目录、YR 素材目录和原始地图。每次选择不存在的输出目录。

```powershell
cmake --preset v145-x64 "-DTIBSUN_CODE_DIR=$env:TIBSUN_CODE_DIR"
cmake --build --preset v145-x64 --target yr_game_x64 --parallel 8
cmake -S "$env:P_SRC" -B build/s0/synced/P -G "Visual Studio 18 2026" -A x64 -T v145 "-DYR_ENGINE=$PWD" -DBUILD_TESTING=OFF
cmake -S "$env:K_SRC" -B build/s0/synced/K -G "Visual Studio 18 2026" -A x64 -T v145 "-DYR_ENGINE=$PWD" -DBUILD_TESTING=OFF
cmake --build build/s0/synced/P --config Release --target yr_phobos
cmake --build build/s0/synced/K --config Release --target kaleidoscope_x64
$phobos = (Resolve-Path build/s0/synced/P/Release/Phobos-x64.dll).Path
$kaleidoscope = (Resolve-Path build/s0/synced/K/Release/Kaleidoscope-x64.dll).Path
./tools/test-native-ares.ps1 -Suite phobos -Configuration Release -SkipBuild -PhobosDll $phobos
python tools/yrpp_s0.py --exe build/v145-x64/modern/game/Release/gamemd_x64.exe --phobos "$phobos" --kaleidoscope "$kaleidoscope" --assets "$env:YR_ASSETS" --map "$env:YR_MAP" --rules --out build/s0/repeat01
```

原生 Phobos 测试输出 1424 条 PASS。已有 [placing_check.inc](game/placing_check.inc) 覆盖重复放置、生产者消失、AI 重试与最终单次交付。[simulation_bridge_check.inc](game/simulation_bridge_check.inc) 增加地图护盾初值、到期前、到期帧重复调用和 AE 通道隔离四条断言。它们验证独立用例，不能代替实局实例计数。

采集器只结束自己创建的进程，达到采样长度即退出，不验证正常结算。保留各轮 CSV、摘要、启动日志、输入指纹、`results.json` 和 `summary.csv`。帧号不连续时记下首个异常并整局重跑一次。若重复摘要或交换双插件顺序出现差异，先查首个不同帧，再判断行为。
