# Ares 原版修复逐项核对

当前范围采用用户指定的本地 **Ares 3.0p1** 原版修复目录 `bugfixes/type1/index.html`，共 **56 项，均已完成原生实现或确认当前引擎已具备对应行为**；本地目录及使用顺序见[集成计划](ARES-INTEGRATION.md#参考资料与判定优先级)。此前按[在线 Ares 3.0 目录](https://ares-developers.github.io/Ares-docs/bugfixes/type1/index.html) 核对的 54 项记录保留下表，另两项的补充核对、修复和专项见后文。新增行为均限定在 x64 路径，默认启用。

“已实现”表示入口和清理路径已经接入并通过构建，不代表所有游戏场景已实机验收。自动专项的实际覆盖见下文；战役、遭遇战、联机、存读档及视觉表现仍需游戏内验收。参考实现固定为 [Antares 792ead3](https://github.com/Phobos-developers/Antares/tree/792ead301dab508f29d810590489dbf2ab3a76e6)，按当前引擎的对象生命周期重新实现。

| 项目 | 状态 | 原生入口或核对记录 |
| --- | --- | --- |
| [Aircraft Can Be Manually Docked to Structures](https://ares-developers.github.io/Ares-docs/bugfixes/type1/aircraftdock.html) | 已实现 | AircraftClass::What_Action，保留原生入坞握手 |
| [AI Targeting Cloaked Objects With Major Super Weapons](https://ares-developers.github.io/Ares-docs/bugfixes/type1/aitargetingcloakedobjectswithmajorsuperweapons.html) | 已实现 | HouseClass::PickIonCannonTarget / PickTargetByType / Fire_GenMutator / Fire_PsyDom，过滤自动候选中的隐形单位 |
| [Animated Cursors](https://ares-developers.github.io/Ares-docs/bugfixes/type1/animatedcursors.html) | 已实现 | MouseClass::MouseControl，六个既有游标启用四帧间隔动画 |
| [Bouncing Animation Damage Issues](https://ares-developers.github.io/Ares-docs/bugfixes/type1/animdamage.html) | 已实现 | AnimClass::Bounce_AI / AI，空弹头和零伤害检查；回调前缓存下一个对象 |
| [Infantry Cannot Enter Battle Bunkers in Red Health](https://ares-developers.github.io/Ares-docs/bugfixes/type1/battlebunkerredhealth.html) | 已实现 | BuildingClass::CanBeOccupiedBy，可建造碉堡保留红血入驻 |
| [Behind Anim and OpenTopped Transports](https://ares-developers.github.io/Ares-docs/bugfixes/type1/behindanimopentopped.html) | 已实现 | TechnoClass::AI，敞篷乘客不创建遮挡动画 |
| [Blocking Enemy Refineries and War Factories](https://ares-developers.github.io/Ares-docs/bugfixes/type1/blockedrefinerywarfactory.html) | 已实现 | UnitClass::Can_Enter_Cell，敌方单位不再穿过工厂或精炼厂的 bib |
| [Burst Abuse](https://ares-developers.github.io/Ares-docs/bugfixes/type1/burstabuse.html) | 已实现 | TechnoClass::Assign_Target，保留连发进度 |
| [Chaos Gas (Psychedelic=yes) and the Stop Command](https://ares-developers.github.io/Ares-docs/bugfixes/type1/chaosgasandstopcommand.html) | 已实现 | FUN_00730EA0，停止命令跳过狂暴单位 |
| [Checksummer Implementation Error](https://ares-developers.github.io/Ares-docs/bugfixes/type1/checksumimpl.html) | 已实现 | CMakeLists.txt 的 x64 crc.h 适配，满四字节不再向暂存区外补齐 |
| [Aborting the Chronoshift announces the Chronosphere as ready](https://ares-developers.github.io/Ares-docs/bugfixes/type1/chronoshiftabort.html) | 已实现 | SuperClass::Discharged，选择起点不消耗就绪状态；完成第二次点击后仍正常充能 |
| [Chronoshift Will Sink Jumpjet Units](https://ares-developers.github.io/Ares-docs/bugfixes/type1/chronoshiftwillsinkjumpjetunits.html) | 已实现 | TeleportLocomotionClass::Check_Landing，依据 MovementZone 区分两栖、悬浮与飞行单位 |
| [Construction Yard Capture Crash](https://ares-developers.github.io/Ares-docs/bugfixes/type1/conyardcapture.html) | 已实现 | HouseClass::Update_Factories，保留已清空的产线对象，避免捕获建造场时调用错误析构路径 |
| [Distance Calculation Causes Overflow](https://ares-developers.github.io/Ares-docs/bugfixes/type1/distanceoverflow.html) | 已实现 | ObjectClass::Relative_Distance，距离平方饱和 |
| [Enemy Harvester Guard Mode Exploit](https://ares-developers.github.io/Ares-docs/bugfixes/type1/enemyharvesterguardmodeexploit.html) | 已实现 | FUN_00730D60，核对控制权及可移动状态 |
| [Firing Voices and Veterancy](https://ares-developers.github.io/Ares-docs/bugfixes/type1/firingvoicesandveterancy.html) | 已实现 | TechnoClass::Response_Attack，精英专用语音缺省时回退对应普通武器语音 |
| [Force Shield and AI Exploit](https://ares-developers.github.io/Ares-docs/bugfixes/type1/forceshieldexploit.html) | 已实现 | HouseClass::Place_Special_Blast / SuperClass::Discharged，防御通知移至通过发射检查之后 |
| [Frozen Mutation (MakeInfantry) Animations](https://ares-developers.github.io/Ares-docs/bugfixes/type1/frozenmutationmakeinfantryanimations.html) | 已实现 | AnimClass::AI，无法放置的变异步兵释放内存并结束动画，同时修正 MakeInfantry 下标上界 |
| [Units in Guard Mission Will not Chase Aircraft](https://ares-developers.github.io/Ares-docs/bugfixes/type1/guardapproachtarget.html) | 已实现 | FootClass::Approach_Target，Guard 不追逐出射程飞机，Area Guard 维持原有行为 |
| [Infantry Deploy Glitch](https://ares-developers.github.io/Ares-docs/bugfixes/type1/infantrydeploy.html) | 已实现 | InfantryClass::Do_MISSION_UNLOAD，已部署分支返回短延迟，不落入默认任务处理 |
| [Disappearing Ivan Bombs](https://ares-developers.github.io/Ares-docs/bugfixes/type1/ivanbombsdisappearing.html) | 已实现 | ObjectClass::Transfer_Attached_Bomb、单位部署、建筑收起及出售，保留炸弹计时和所属方；出售触发引爆 |
| [Crazy Ivans Cannot Enter Grinders](https://ares-developers.github.io/Ares-docs/bugfixes/type1/ivanentergrinder.html) | 已实现 | InfantryClass::What_Action，盟友回收厂优先进入，强制攻击保留安放炸弹 |
| [Last Target not Cleared Correctly](https://ares-developers.github.io/Ares-docs/bugfixes/type1/lasttargetbug.html) | 已实现 | TechnoClass::Detach，销毁目标与暂存目标一起清理 |
| [Load Screen Colors](https://ares-developers.github.io/Ares-docs/bugfixes/type1/loadscreencolors.html) | 已实现 | ProgressScreenClass::Side_Scheme / Loading_Scheme，战役依照地图阵营命名，尤里支持 YuriLoad 和 Purple 回退 |
| [Mind-Controlled Buildings Stopped Working When Freed](https://ares-developers.github.io/Ares-docs/bugfixes/type1/mindcontrolbuildings.html) | 已实现 | CaptureManagerClass::DecideUnitFate，被释放建筑进入 Guard |
| [Misleading Veteran Naval Cameos](https://ares-developers.github.io/Ares-docs/bugfixes/type1/misleadingveterannavalcameos.html) | 已实现 | TechnoTypeClass::Get_Cameo_Data，战争工厂渗透不为海军单位显示老兵图标 |
| [MultiplayPassive=yes Houses Anger Players](https://ares-developers.github.io/Ares-docs/bugfixes/type1/multiplaypassiveanger.html) | 已实现 | HouseClass::Add_Anger，多人游戏忽略被动国家 |
| [NoSpawnAlt and Temporal Warheads](https://ares-developers.github.io/Ares-docs/bugfixes/type1/nospawnalttemporal.html) | 已实现 | TemporalClass::Fire / SpawnManagerClass::KillNodes，冻结保留停靠的子机状态；真实销毁仍清除子机 |
| [Occupiers Are Promoted Only After Exiting Building](https://ares-developers.github.io/Ares-docs/bugfixes/type1/occupierpromotion.html) | 已实现 | TechnoClass::RegisterDestruction，驻军获得经验后立即静默同步军衔；占领武器依据当前 Veterancy 选择 |
| [Open-Topped Vehicles and Defensive Structures Exploit](https://ares-developers.github.io/Ares-docs/bugfixes/type1/opentoppedjambuildings.html) | 已实现 | FootClass::Approach_Target，敞篷乘客和即将丢弃目标的单位不走接近目标流程 |
| [Parasites Gaining Experience From Killing Allies](https://ares-developers.github.io/Ares-docs/bugfixes/type1/parasitesexperience.html) | 已实现 | ParasiteClass::UpdateSquid，处决盟友不给经验 |
| [Parasites In Airborne Units](https://ares-developers.github.io/Ares-docs/bugfixes/type1/parasitesinairborneunits.html) | 已实现 | ParasiteClass::Detach，高空宿主被毁后从宿主高度退出并坠落 |
| [Pip Distortion Bug](https://ares-developers.github.io/Ares-docs/bugfixes/type1/pipdistortionbug.html) | 已实现 | CCINIClass::Get_PipEnum，缺省保持原枚举值；支持数字并拒绝溢出或非法文本 |
| [Prism Support Bugs](https://ares-developers.github.io/Ares-docs/bugfixes/type1/prismsupportbugs.html) | 已实现 | RulesClass::General、BuildingClass 的支援引用和 Count_Prism_Support，修复重复 INI 乘算及失效支援；禁止建造和出售中的支援 |
| [Minimizing While Radial Indicator Visible](https://ares-developers.github.io/Ares-docs/bugfixes/type1/radialindicatorcrash.html) | 已实现 | XSurface::Draw_Ellipse、DSurface::Draw_Depth_Antialiased_Line，锁定失败和缺失深度/Alpha 缓冲区时安全返回 |
| [Crates Disappear When Loading A Game](https://ares-developers.github.io/Ares-docs/bugfixes/type1/savegamecrates.html) | 已实现 | CellClass::Load 保留箱子 Overlay；MouseClass::Load 在重建对象时恢复箱子位置和计时值 |
| [Secret Lab Boon Weighting](https://ares-developers.github.io/Ares-docs/bugfixes/type1/secretlabboonweighting.html) | 已实现 | ScenarioClass::FUN_0068C050，在合并后的奖励列表中等概率抽取 |
| [Selling Buildings Exploits](https://ares-developers.github.io/Ares-docs/bugfixes/type1/sellingbuildingsexploits.html) | 已实现 | EventClass::Execute 的 ARCHIVE 分支和 BuildingClass::Do_MISSION_DECONSTRUCTION，锁定真实出售用途、标记已释放残兵并对收起后的 MCV 放置使用初始化保护 |
| [Units Being Repaired on Shipyards are Immune to Damage](https://ares-developers.github.io/Ares-docs/bugfixes/type1/shipyardrepairimmune.html) | 已实现 | UnitClass::Take_Damage，排除海军维修厂的出厂免伤 |
| [Robot Tank Sounds On Loading Screen](https://ares-developers.github.io/Ares-docs/bugfixes/type1/soundsplayingwhenloading.html) | 已实现 | TechnoClass::Deactivate，只在 ScenarioActive 时播放断电声 |
| [Spying on Allied Buildings](https://ares-developers.github.io/Ares-docs/bugfixes/type1/spyingalliedbuildings.html) | 已实现 | BuildingClass::Infiltrate，拒绝同属方和盟友 |
| [Super Weapon Option Affected Campaigns](https://ares-developers.github.io/Ares-docs/bugfixes/type1/superweaponoption.html) | 已实现 | HouseClass 的超武检查，战役不受遭遇战开关影响 |
| [Tech Structures and Animations](https://ares-developers.github.io/Ares-docs/bugfixes/type1/techstructuresneedsengineer.html) | 已实现 | BuildingClass::PlayAnim，NeedsEngineer 且尚未占领时保留受电力控制的动画图像并停止推进，受损替代保持停用，工程师占领后沿原上电流程恢复。Powered=no 的图层保留原配置行为 |
| [Temporal Warheads and Potential Occupation Targets](https://ares-developers.github.io/Ares-docs/bugfixes/type1/temporalwarheadsandpotentialoccupationtargets.html) | 已实现 | FootClass::Detach，完整失效时强制清除占领目标；仅临时隐藏仍保留活动的占领目标 |
| [Temporal Warheads Earn Experience By Killing Friendly Units](https://ares-developers.github.io/Ares-docs/bugfixes/type1/temporalwarheadsearnexperiencebykillingfriendlyunits.html) | 已实现 | TemporalClass::AI，统一销毁登记中的友军过滤 |
| [Temporal Warheads Gain Double Experience](https://ares-developers.github.io/Ares-docs/bugfixes/type1/temporalwarheadsgaindoubleexperience.html) | 已实现 | TemporalClass::AI，移除重复经验发放 |
| [Repair Wrench Playing When Warping Out](https://ares-developers.github.io/Ares-docs/bugfixes/type1/temporalwrench.html) | 已实现 | TechnoClass::Draw_Post_Render，时空冻结期间不绘制维修扳手 |
| [Out of Bounds Array Access Could Lead to Crashes](https://ares-developers.github.io/Ares-docs/bugfixes/type1/threatposedestimatescrash.html) | 已实现 | MapClass::Cell_Region / GetThreatPosed、HouseClass::Adjust_Threat，检查上下界及邻居跨行 |
| [Too Many Secret Labs](https://ares-developers.github.io/Ares-docs/bugfixes/type1/toomanysecretlabs.html) | 已实现 | ScenarioClass::FUN_0068C050，每座实验室独立抽取，不要求奖励数量不少于实验室数量 |
| [Selling Unit on Dock Structures](https://ares-developers.github.io/Ares-docs/bugfixes/type1/unitselldock.html) | 已实现 | FootClass::Can_Demolish，比较建筑针对该单位的 Docking_Coord |
| [Unit Sounds Played At Inappropriate Times](https://ares-developers.github.io/Ares-docs/bugfixes/type1/unitsoundsplayedatinappropriatetimes.html) | 已实现 | FootClass::AI，磁电牵引时停止 MoveSound |
| [Visual Effects Switched Off Erratically](https://ares-developers.github.io/Ares-docs/bugfixes/type1/visualeffectsdisabled.html) | 已实现 | Detail::GetMinFrameRate，将要求的游戏速度计入降级判定 |
| [Voxel Animation Damage Issues](https://ares-developers.github.io/Ares-docs/bugfixes/type1/voxelanimdamage.html) | 已实现 | VoxelAnimClass::AI，按命中复制伤害，空弹头不造成伤害，遍历允许当前对象脱链 |
| [Warhead Verses‘ Special Values](https://ares-developers.github.io/Ares-docs/bugfixes/type1/warheadversesspecialvalues.html) | 已具备 | TechnoClass::CanAutoTargetObject / Is_Allowed_To_Retaliate 已将比较值统一到 float；Can_Fire 对零值检查无需改动 |

## 本地 3.0p1 目录补充核对

| 本地相对页面 | 项目 | 状态 |
| --- | --- | --- |
| `bugfixes/type1/aircraftpartitionercrash.html` | Aircraft Partitioner Crash | 已实现。`AircraftTrackerClass` 清理所属分区及待处理查询的失效引用，重复登记保持唯一；`FootClass` 析构兜底移除，临时隐形不撤销登记。新增 20 项专项覆盖移动、降落、销毁、读档及边界。 |
| `bugfixes/type1/hoverlocomotorexploit.html` | Hover Locomotor Cliff Climbing Abuse | 已实现。`HoverLocomotionClass::Gravity_AI` 只预判已接受的移动段，复用原生地形可达性，避免从停止、受阻或尚未获准的悬崖路径取得额外升力；新增 18 项专项。 |

这两项是本地与此前在线目录的范围差异，不据此推断其最初引入的 Ares 版本，也不自动重复移植可能已由 x64 重建解决的行为。

### 飞机空间跟踪的生命周期与性能

按本地 `aircraftpartitionercrash.html` 复核后，确认原 `FUN_00413490` 是空函数。原生 x64 版本补全销毁通知，并同步清理降落、载入后的移除和最终析构路径；`Detach(..., false)` 的临时隐藏不会注销仍然存活的空中单位。构造时将未登记标记初始化为 `CELL_NONE`，新增登记去重，跨区移动以对象中已记录的所属格为准，避免残留在旧分区。分区边长不足 20 格时仍能安全换算下标。

清理只发生在注销、重复登记或跨区移动事件，扫描该对象的一个分区；注销还扫描当前待处理查询。现有连续向量没有元素反向下标，为保持查询顺序、清除重复引用而做一次原地压缩是必要的；不分配内存、不扫描其余 399 个分区、不新增逐帧检查。新增反向索引需要在每次向量压缩、查询生成及读档恢复时维护全部受影响下标，本次直接复用已有 `LastFlightMapCoords`，降低维护和存档成本。存档布局仍为 `0x64000003`。

合并主分支 `45df047e` 后完整 v145 x64 构建无警告；原版专项现为 103 项，全部通过。新增测试直接调用实际跟踪器、全局引用失效和原生引用存读入口；整局空战、跳跃飞行、时空移除和存读档仍需实机验收。

### 悬浮单位的悬崖升力

按本地 `hoverlocomotorexploit.html` 核对原生 `Gravity_AI`：旧版仅根据 `Path[0]` 指向的相邻高地补偿升力，尚未接受的路径、受阻及停止状态也会触发。修复改为仅在实际移动时检查 `HeadToCoord` 对应的已接受路段；发现上坡后调用现有 `FootClass::Can_Reach` 地形检查，保留坡道和桥面规则，拒绝将不可通行的悬崖转为额外升力。停止时仍可完成已接受的最后一段坡道。没有新增标签、对象状态或存档布局变化。

该检查每次悬浮重力更新至多读取当前格和目标格；仅上坡时进行固定分支的地形可达性判定，不调用可能扫描占用物的 `Can_Enter_Cell`，不增加集合遍历、缓存、分配或同步随机数消耗。对连续坡道沿用现有地形规则，没有以单次采样的固定高度差截断正常坡道。

新增 18 项检查覆盖停止、待寻路、当前平地与后续悬崖、多层悬崖、真实地形可达性、上坡、下坡、最后一段坡道、连续坡道、桥面、隧道方向标记、失去动力和负高度处理，以及连续 240 次受阻更新。用旧 `hover.cpp` 对照同一专项复现 8 项失败；修复后全部通过。专项包含实际 `Process` 和重力入口，不代替完整路径、桥梁过渡及战场碰撞的实机验收。

最终验证：v145 x64 完整程序构建无警告，35 项 CTest 全部通过；原版专项 **121 项**、生产专项 **95 项**、建筑专项 **50 项**，共 **266 项**断言通过。对本批五个原有源码/头文件剥离现代 x64 条件分支后进行词法比较，旧 x86 有效代码与合并主分支后的基线一致。

## 自动验证

- v145 x64 `RelWithDebInfo` 完整程序构建成功，无编译警告；现有 CTest 35 项全部通过。
- 前四批实际游戏对象文件专项重新通过，覆盖距离、目标清理、混乱命令、船厂、战役超武开关、矿车控制、飞机入坞、连发、红血碉堡、时空经验和寄生退出。
- [新增原生专项](game/native_ares_check.cpp) 现有 121 项断言，链接完整游戏的实际对象文件，覆盖 Pip 缺省及溢出、CRC 越界保护和校验结果、警戒与部署状态、海军老兵图标、维修厂出售位置、威胁表边界、低速特效、停靠子机冻结、光棱支援失效与取消、实验室随机抽取、伊文炸弹转换、射击语音、超武取消和 AI 防御通知、隐形候选过滤、盟友间谍、载入色彩、心控建筑、时空销毁后的占领目标失效、动画伤害、锁定失败及上述飞机跟踪和悬浮专项。
- 实验室专项对 10,000 次抽取检查四种奖励的分布，并检查固定种子重现。CRC 专项使用对象末尾哨兵以及连续输入的参考结果。以上不代替双客户端的整局同步验收。
- 对本轮改动的 `src/` 与 `include/` 进行条件分支剥离和词法比较，确认非现代 x64 分支的有效代码与上一提交一致；原有 32 位参考头文件也未修改。

可用 Windows PowerShell 5.1 运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/test-native-ares.ps1
```

脚本默认读取 `build/v145-x64` 的配置并先构建 `yr_game_x64`，也接受 `-BuildDir`、`-Configuration` 和 `-SkipBuild`。测试不启动游戏、不读取或提交游戏素材；编译产物写入构建目录。

## 存档与生命周期

光棱支援新增的 `PrismSupportTarget` 保存于建筑的原生对象图，并在加载中登记引用恢复。目标销毁时清除引用；变更攻击目标、结束支援和取消充能时撤销支援关系。伤害倍率使用开火前核算的局部值，避免同步回调清除状态时丢失本次倍率。

由于建筑对象布局变化，x64 存档布局版本从 `0x64000002` 提升为 `0x64000003`。旧布局存档被明确拒绝，没有静默按新布局读取，也未承诺旧 x64 或 x86 存档兼容。本轮未加入旧布局转换器。

伊文炸弹只在新单位或建筑成功放置后转移，保留原定时、归属和可见性。出售时在引爆后重新检查卖出对象是否仍然存活，防止继续退款或访问被移除的对象。收起建筑的单位放置失败时释放新对象并沿用退款路径。

## 实机验收重点

- 光棱塔支援过程中摧毁、断电、出售、冻结、吸能及换主，确认倍率、光束和存读档后的关系。
- 工厂和精炼厂出入口的敌我通行，盟友回收厂的普通点击和强制攻击。
- 停靠子机的单位遭时空武器攻击后恢复、被彻底抹除，以及跳跃飞行单位传送至水面。
- 伊文炸弹随单位部署、建筑收起和换主，带弹对象出售；建造场出售/移动与残兵数量。
- 战役载入色彩、游标动画、冻结建筑的维修扳手、科技建筑受损动画和载入期间机器人声音。
- 箱子在保存、读取、拾取后正确消失，箱子计时继续运行；联机双方使用同一版本核对 CRC。

寄生空中放置专项在原生 `Unlimbo` 入口截取参数。坠落、落地伤害、完整寻路和视觉结果仍由实机验收覆盖。
