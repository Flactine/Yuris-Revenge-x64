# S3 · YRpp 源码使用盘点

由 [yrpp_inventory.py](../tools/yrpp_inventory.py) 从两个旧项目各自的 Git 提交及其配套 YRpp 生成。只读已提交源码，忽略本地草稿。

项目 | 源码提交 | YRpp 提交或目录树 | 源文件数
---|---|---|---:
P | `c88edc51c47d` | `240f599fc8dc` | 606
K | `889d05ada51e` | `938d1c810d4d` | 644

P 为 Phobos-Mix，K 为万花镜 Telescope。扫描 `src` 的 C++ 源码和头文件，排除 ThirdParty、Blowfish、注释、字符串与 include 行。按涉及文件总数排序，同数时按出现次数和名称排序。表内为出现次数 / 文件数，各类最多列 20 项。为减小常见容器方法等噪声，摘要仅列大写字母开头的名字。完整 CSV 保留小写名字及两边第一处相对路径和行号。

这是静态候选清单。限定名同时计入左侧类型，不能跨表相加。方法和字段按各自 YRpp 头文件的声明名匹配，未解析接收者类型。同名的扩展成员可能混入，宏生成、重载运算符、跨行声明和隐式调用可能漏计。保留条件编译分支。过滤工具按 EnumFunctions 限定名统计，排除本文件内的定义和自调用。次数不能当作运行频率、可复用率或移植完成度。

## 类型与命名空间（共 363 项）

名称 | P | K
---|---:|---:
`TechnoClass` | 1519 / 184 | 1849 / 158
`CCINIClass` | 352 / 149 | 373 / 150
`HouseClass` | 1094 / 188 | 896 / 101
`DWORD` | 327 / 119 | 1027 / 150
`Unsorted` | 595 / 125 | 364 / 73
`CoordStruct` | 945 / 134 | 391 / 56
`BuildingClass` | 739 / 130 | 553 / 57
`CellStruct` | 1042 / 121 | 340 / 51
`AbstractType` | 772 / 112 | 475 / 58
`MapClass` | 669 / 118 | 226 / 51
`TechnoTypeClass` | 364 / 96 | 432 / 65
`Point2D` | 476 / 96 | 371 / 58
`FootClass` | 524 / 113 | 266 / 38
`CellClass` | 453 / 94 | 292 / 52
`AbstractClass` | 267 / 95 | 184 / 46
`RectangleStruct` | 232 / 67 | 549 / 71
`ObjectClass` | 285 / 95 | 154 / 42
`RulesClass` | 404 / 106 | 81 / 23
`DSurface` | 373 / 64 | 482 / 60
`Mission` | 647 / 82 | 510 / 41

## 限定名（共 1052 项）

名称 | P | K
---|---:|---:
`MapClass::Instance` | 597 / 107 | 209 / 47
`Unsorted::CurrentFrame` | 283 / 74 | 304 / 63
`RulesClass::Instance` | 374 / 106 | 52 / 23
`ScenarioClass::Instance` | 223 / 79 | 74 / 29
`HouseClass::CurrentPlayer` | 173 / 65 | 184 / 37
`AbstractType::Building` | 120 / 60 | 49 / 31
`AbstractType::Unit` | 116 / 57 | 45 / 24
`CoordStruct::Empty` | 195 / 58 | 34 / 13
`AbstractType::Infantry` | 91 / 39 | 50 / 24
`AbstractType::Aircraft` | 108 / 40 | 33 / 22
`CellClass::Coord2Cell` | 121 / 38 | 45 / 21
`TacticalClass::Instance` | 129 / 35 | 75 / 23
`Unsorted::LeptonsPerCell` | 145 / 49 | 16 / 9
`CellStruct::Empty` | 184 / 44 | 24 / 9
`DSurface::Composite` | 169 / 33 | 76 / 19
`Mission::Guard` | 72 / 36 | 55 / 14
`HouseClass::Array` | 73 / 31 | 57 / 18
`Mission::Selling` | 40 / 28 | 49 / 16
`Drawing::RGB_To_Int` | 62 / 25 | 51 / 17
`Math::max` | 107 / 40 | 1 / 1

## 方法名候选（共 897 项）

名称 | P | K
---|---:|---:
`Get` | 1458 / 159 | 602 / 61
`GetTechnoType` | 407 / 90 | 440 / 63
`Process` | 3683 / 84 | 1788 / 67
`WhatAmI` | 374 / 98 | 190 / 51
`GetCoords` | 250 / 77 | 114 / 37
`TryGetCellAt` | 162 / 58 | 155 / 39
`Read` | 2552 / 64 | 175 / 30
`ReadBool` | 147 / 29 | 273 / 60
`IsAlliedWith` | 131 / 58 | 55 / 28
`ReadString` | 144 / 33 | 168 / 42
`Load` | 77 / 17 | 282 / 56
`Save` | 77 / 17 | 280 / 55
`ReadInteger` | 80 / 22 | 178 / 48
`IsControlledByHuman` | 113 / 51 | 55 / 18
`GetCell` | 106 / 48 | 57 / 16
`Start` | 137 / 49 | 29 / 13
`Exists` | 47 / 21 | 141 / 38
`QueueMission` | 171 / 40 | 70 / 17
`GetWeapon` | 104 / 41 | 34 / 16
`GetMapCoords` | 157 / 41 | 53 / 15

## 字段名候选（共 1743 项）

名称 | P | K
---|---:|---:
`Y` | 1723 / 151 | 1455 / 114
`Type` | 1773 / 180 | 745 / 85
`X` | 1717 / 149 | 1467 / 115
`Owner` | 1546 / 147 | 1176 / 95
`Count` | 433 / 100 | 363 / 81
`ID` | 391 / 74 | 944 / 91
`Height` | 364 / 73 | 916 / 78
`Width` | 383 / 60 | 957 / 70
`IsAlive` | 202 / 69 | 142 / 56
`InLimbo` | 187 / 70 | 203 / 53
`Target` | 393 / 76 | 317 / 46
`Health` | 179 / 73 | 186 / 46
`UniqueID` | 176 / 40 | 449 / 71
`Location` | 566 / 76 | 162 / 30
`Z` | 607 / 66 | 232 / 36
`ArrayIndex` | 248 / 58 | 269 / 34
`CurrentMission` | 257 / 58 | 121 / 22
`Value` | 169 / 33 | 272 / 46
`Name` | 80 / 34 | 193 / 42
`WeaponType` | 138 / 53 | 84 / 23

## 目标工具（共 5 项）

名称 | P | K
---|---:|---:
`CanTargetHouse` | 53 / 26 | 2 / 2
`IsTechnoEligible` | 21 / 13 | 0 / 0
`IsCellEligible` | 11 / 7 | 0 / 0
`CanTargetVeterancy` | 2 / 2 | 0 / 0
`CanTargetHouseDetailed` | 0 / 0 | 2 / 1
