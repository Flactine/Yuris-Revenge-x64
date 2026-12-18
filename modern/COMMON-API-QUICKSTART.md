# 用通用 API 写第一个引擎功能

如果你想给原生 x64 引擎加一条玩法规则，可以从一个小问题开始。**某个阵营现在有至少三座指定类型的建筑在场吗？** 建筑刚排进工厂、被其他玩家占领、卖出但还没销毁时，答案都可能不同。

这篇指南带你运行一个真实的 C++ 示例，找到负责计数的接口，再把判断接到自己的功能里。示例只参与测试，不会改变现有对局的规则。

## 先选开发入口

参与 Phobos 或万花镜移植时，先按[移植工作规则](EXTENSION-PORTING.md)核对已有能力。要新增或改变公共入口时，先在[共享登记表](EXTENSION-WORK.md)核对主责和声明来源。

| 你想做的事 | 从这里开始 |
| --- | --- |
| 改引擎源码，开发新玩法、AI 条件、生产规则或界面 | 继续往下读。引擎内的 C++ 接口位于 `YR::Common`，与 `yr_game_x64` 一起编译 |
| 单独开发 x64 DLL，接收启动、停止、离线帧通知并写日志 | 看 [V1 扩展接口](game/extensions/extension.h) 和 [最小 DLL 示例](game/extensions/extension_sample.cpp)。[V2](PHOBOS-EXTENSION.md) 还开放侧边栏只读配置、资金显示步长与本地计数文本。可选表尾提供矿车计数、页签进度和计时器样式。通过可选的 YR_Extension_Services 发布和查找版本化服务，支持多 DLL。单位和原生命令仍由引擎管理 |
| 只改 INI 或迁移已有 MOD | 看 [MOD 迁移指南](MOD-MIGRATION.md)，先确认已有标签能否表达规则 |

## 1. 先跑通示例

准备 Windows、VS2026 的 C++ 桌面开发工作负载、MSVC v145 x64、Windows SDK 和 CMake 4.2 以上版本。首次检出请按 [编译说明](../README.zh-CN.md#在-windows-上编译) 准备指定版本的 TibSun 头文件。已有源码的开发者可以在仓库根目录打开 Developer PowerShell，执行下列命令。

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64 --target yr_game_x64
.\tools\test-native-ares.ps1 -BuildDir build/v145-x64 -Configuration Release -SkipBuild -Suite production
```

最后一条命令把测试程序与刚编译的游戏对象文件链接起来，不需要启动游戏或准备地图。搜索输出中的 `API example`，应看到以下四行。整组结束时还应看到 `production failures=0`。

```text
PASS API example: an unplaced building does not qualify
PASS API example: placement satisfies only the valid threshold
PASS API example: capture transfers eligibility
PASS API example: sale ends eligibility before destruction
```

只改示例头文件或测试时，可以重跑最后一条。改了游戏源码或游戏依赖的头文件，先重新构建游戏。改动 `include/` 下的旧引擎头文件时，从第一条重新配置，刷新构建目录里的头文件副本。

## 2. 看懂这个判断

**API 引用（示例调用）**　[示例代码](examples/active_buildings.h)在引擎内部直接调用 `YR::Common::Scenario`、`YR::Common::TypeKey::From` 和 `YR::Common::Active`。三者的使用范围见[API 暴露索引](COMMON-API.md#api-暴露索引)。

打开 [active_buildings.h](examples/active_buildings.h)。完整判断只需要两个查询。

```cpp
#include "game/common_counts.h"
#include "builtype.h"

namespace YR::Examples {
inline bool HasActiveBuildings(const HouseClass& owner, const BuildingTypeClass& type, int required)
{
    if (required <= 0 || Common::Scenario().phase != Common::Phase::Running) return false;
    return Common::Active(owner, Common::TypeKey::From(type)) >= required;
}
}
```

- `owner` 是要检查的阵营。把调用处已有的阵营传进来，联机规则不能根据本机正在观看谁来决定。
- `type` 是一种建筑的定义。三座同型号的发电厂共享一个类型，各自拥有独立的对象身份。`TypeKey::From` 同时保留类别和类型编号。
- `required` 是最低数量。本例约定非正数无效。还没进入运行阶段时，函数也返回 `false`。
- `Active` 直接读取阵营已经维护的该类型活跃计数。无需遍历全图，也无需自己在建造、占领、出售和读档时增减一个计数器。

示例文件已经包含上面的实现。要在另一个文件里调用它，直接包含该头文件。下面的函数由调用方传入当前有效的阵营和发电厂类型。

```cpp
#include "examples/active_buildings.h"

bool MeetsPowerPlantRequirement(const HouseClass& owner, const BuildingTypeClass& powerPlantType)
{
    return YR::Examples::HasActiveBuildings(owner, powerPlantType, 3);
}
```

这个条件只认一种建筑类型，遵循引擎的活跃统计口径。它没有判断供电情况，也没有合并其他阵营的发电厂型号。若需求是“全阵营电力是否不足”，应直接查 [`House::Power(owner).Low()`](game/common_house.h)。

### 在哪里改，怎样确认改对了

进入 [common_lifetime_check.inc](game/common_lifetime_check.inc)，搜索 `void CheckBuilding(`。测试使用一座真实登记的建筑，调用引擎的归属转移和出售逻辑。为了只创建一座建筑就能覆盖边界，测试把门槛设成了 1 和 2。

| 时间点 | 原阵营至少有 1 座 | 新阵营至少有 1 座 | 需要留意的事 |
| --- | --- | --- | --- |
| 对象已创建，尚未放置 | 否 | 否 | 工厂里的对象已经存在 |
| 放置成功 | 是 | 否 | 此时门槛为 2 仍应失败 |
| 被另一阵营占领 | 否 | 是 | 同一座建筑换了主人 |
| 新主人卖掉建筑 | 否 | 否 | 对象可能正等待延迟销毁 |

**第一次动手**　给放置后的断言再加一个 `!HasActiveBuildings(from, type, 3)`，重跑测试。再看出售后的断言。建筑先离开地图，随后才完成销毁，所以此时 `Active` 已经是 0，`Owned` 还能是 1。若用 `Owned` 判断在场数量，奖励可能会多保留一段时间。

## 3. 把判断接到自己的功能

1. **确定调用时机。** 若只是决定某个选项现在能否使用，在已有的条件检查处调用查询。可以从 [生产前置](game/ares_requirements.cpp) 或 [特殊能力可用性](game/ares_sw.cpp) 中搜索 `YR::Common::Active`，看调用方如何组合多个条件。
2. **分清查询与动作。** 界面和 AI 可能重复询问同一个条件。查询中不要扣钱、发奖励或消耗对局随机数。若规则要求“第一次达到三座时发一次奖励”，还需定义失去再夺回是否重复触发，以及领取状态如何存档。
3. **放好代码。** 小型规则可以放在 `modern/game/` 下的独立头文件里，由使用它的模块包含。若新增 `.cpp`，把文件加入 [游戏构建目标](game/CMakeLists.txt) 的 `add_executable(yr_game_x64 ...)`。示例目录仅供学习，正式模块应直接包含需要的 `game/common_*.h`。
4. **验证失败路径。** 参照示例同时检查条件成立、失效和恢复。对局切换、对象销毁、读档失败后的重试尤其容易暴露问题。改动涉及生产以外的模块时，再跑文末的完整回归。

### 常用接口速查

下表中的名字都从 `YR::Common` 开始。先找负责这件事的头文件，再看调用方如何处理返回值。

| 需求 | 接口与源码 | 选择依据 |
| --- | --- | --- |
| 查询对局阶段、帧号 | [Scenario](game/common_scenario.h) | `Running` 才接受当前对局的对象引用 |
| 跨帧记住一个对象 | [Reference、Resolve](game/common_object.h) | 支持步兵、载具、飞机和建筑 |
| 获取数量 | [Owned、Active、Produced](game/common_counts.h) | 分别表示当前拥有、当前活跃、累计交付，沿用各自的统计规则 |
| 看工厂和触发器 | [CurrentProduct、TriggerCount](game/common_counts.h) | 前者只查当前产品，后者处理特殊类型的触发计数 |
| 查生命值、资金和电力 | [Combat::ReadHealth](game/common_combat.h)、[Economy::Available](game/common_economy.h)、[House::Power](game/common_house.h) | 区分查询和修改，先看参数类型 |
| 判断生产资格 | [Production::Build、Production::Limit](game/common_production.h) | 检查返回的 `Reason`，保留具体失败原因 |
| 查地图和任务 | [Space::Lookup](game/common_space.h)、[Orders::CanOrder](game/common_orders.h) | 格子可能不存在，已结算的对象可能仍能解析 |
| 监听对象变化 | [ObserveObjects、ObserveSimulationObjects](game/common_lifetime.h) | 本地显示与影响对局结果的回调分开注册 |
| 处理玩家点击 | [QueueTogglePower](game/common_sync.h)、[实际调用](../src/display.cpp) | 点击提交同步命令，执行时重新检查归属和目标 |
| 画界面或读取选择 | [LocalCanvas](game/common_draw.h)、[ResolveSelection](game/common_presentation.h) | 只用当前绘制阶段的表面和本地选择信息 |

## 4. 跨帧、读档和联机要注意什么

**对象可能消失。** 在逻辑线程上，从当前有效的对象取得 `TechnoRef`。下一次使用时重新解析。下面两个函数演示如何在对象消失时把“无法读取”和“生命值为零”区分开。

```cpp
#include "game/common_combat.h"
#include <optional>

YR::Common::TechnoRef Remember(const TechnoClass& unit)
{
    return YR::Common::Reference(unit);
}

std::optional<int> ReadCurrentHealth(YR::Common::TechnoRef ref)
{
    const auto found = YR::Common::Resolve(ref);
    if (!found.object) return std::nullopt;
    return YR::Common::Combat::ReadHealth(*found.object).current;
}
```

解析结果只借用到下一次可能改变引擎状态的操作之前。暂时进入运输载具的单位可能仍能解析。永久移除后要接受查找失败。不要把指针、`TechnoRef` 或本机登记序号写入存档、同步包或录像。

**订阅跟着对局走。** [管理订阅](game/common_scenario.h) 可以跨局存在，对象和地图订阅在清场时失效。需要接收后续事件的模块，应在 `Ready` 和 `Restored` 重新安装本局订阅。回调使用 `noexcept`，优先级范围为 0–31，注册时检查返回值。可以照着 [Management 示例](game/common_runtime_check.inc) 看完整注册和注销过程。

| 通知 | 模块应做什么 |
| --- | --- |
| `Ready` | 新局准备完毕，建立本局所需的状态和订阅 |
| `Clearing` | 丢弃本局引用、缓存和待办事项。对象订阅已经失效 |
| `Restored` | 引用恢复完毕，按恢复后的状态继续运行。读档不会逐个重发创建通知 |
| `LoadRejected` | 预检拒绝，原有对局保持不变，保留原订阅和计数 |
| `RestoreFailed` | 已进入恢复流程后失败，引擎回到空闲状态，放弃半成品 |

**只有逻辑线程访问当前对局。** 需要交给其他线程的显示数据，用 [ForLocalDisplay](game/common_contract.h) 取得值副本，再由调用方安全传递。普通通知回调只读。同步模拟回调如需延迟转移所有权，可参考 [DeferCapture 测试](game/common_runtime_check.inc)。它只在引擎收集命令期间接受请求。`Queued` 表示入队成功，目标之后仍可能失效。

**什么时候需要改版本？** 示例没有增加任何持久状态。自己的功能若改变了持久字段、布局或数据含义，更新 [存档版本](../include/saveformat.h) 并验证旧版拒绝、当前版往返和失败清理。改变确定性规则或事件协议时，核对 [联机版本](network/protocol.h) 和录像测试。只为显示而写的代码不应改变任何模拟结果。

## 5. 提交前验证

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64 --target yr_game_x64
.\tools\test-native-ares.ps1 -BuildDir build/v145-x64 -Configuration Release -SkipBuild -Suite all
cmake --build --preset v145-x64
ctest --preset v145-x64
```

若开发的是独立 DLL，配置后可单独执行下面两条命令。测试会同时构建并验证示例 DLL，无需游戏素材。加载方式及限制见 [扩展宿主说明](README.md#native-x64-extension-host)。

```powershell
cmake --build --preset v145-x64 --target yr_extension_check yr_extension_services_check
ctest --preset v145-x64 -R '^yr_extension(_services)?_check$'
```

遇到接口行为和预期不一致时，先核对 [实际调用边界](COMMON-API.md#调用与事件边界)，再查 [完整清单与验收记录](COMMON-API.md)。清单中还列出了候选通知，当前可调用的签名以源码为准。
