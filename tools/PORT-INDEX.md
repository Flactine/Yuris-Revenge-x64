# 本地移植索引

这个工具把引擎公开 ABI、两个扩展的待办、旧版 Hook 和当前源码位置保存在同一个 SQLite 文件里。日常使用只读本地仓库，不调用模型，不访问远端，不改动游戏源码或三个仓库的构建流程。它只辅助开发，不参与游戏运行。

## 在引擎仓库根目录运行

需要 Python 3.11 以上、Git 以及 tree-sitter 和 tree-sitter-cpp。本次使用 Python 3.12、tree-sitter 0.27.0、tree-sitter-cpp 0.23.4。已有环境满足依赖时跳过安装。

~~~powershell
.venv/Scripts/python.exe -m pip install "tree-sitter>=0.25" tree-sitter-cpp
.venv/Scripts/python.exe -X utf8 tools/port_index.py scan --mix ../Phobos-Mix
.venv/Scripts/python.exe -X utf8 tools/port_index.py show K10.13
.venv/Scripts/python.exe -X utf8 tools/port_index.py show N094
.venv/Scripts/python.exe -X utf8 tools/port_index.py api yr.counter.policy
.venv/Scripts/python.exe -X utf8 tools/port_index.py find NoQueueUpToEnter --repo Mix --limit 5
.venv/Scripts/python.exe -X utf8 tools/port_index.py find Damage --kind def --repo H
.venv/Scripts/python.exe -X utf8 tools/port_index.py changes
~~~

默认 H 为当前引擎，K 为相邻的 Kaleidoscope，P 为相邻的 Phobos-x64。用 scan --k 目录 --p 目录覆盖。没有旧参照时首次使用 scan 即可。已收录 Mix 后需继续给出 --mix 路径，显式 --no-mix 才会移除旧参照事实。Mix 只是 Phobos 旧版参考，没有引入构建依赖。若存放在其他位置，可在子命令前传 --store 目录，后续查询使用同一目录。

- .porting/ports.sqlite 是本地持久数据库，位于构建目录之外，已加入忽略列表。关闭工具后可单独备份此文件。不要把它提交或随游戏发布。工作区被删除时，本地数据库也会丢失。
- .porting/report.md 按操作列出新增时机候选、扩展候选、优先复用项和应区分的机制。末尾有交叉引用、同名键与人工审查记录。
- .porting/backlog.tsv 每个明确待做的主条目一行，可直接在表格软件中筛选。待核实、宿主替代、已接主流程和同项索引不参与待办总数。
- .porting/services.md 给出服务方向、ABI、引擎位置及扩展引用。show 输出单项上下文，api 输出完整的单个服务。report 可以不扫源码重新生成报告。

## 日常工作

版本更新后运行同一个 scan。逐文件核对内容摘要，只有增加和内容改变的 C/C++ 文件进入解析器，删除的文件连同旧事实一起移除。涉及引擎源码时重新计算公共 API 清单，输入变化时重建清单映射和服务引用。每次扫描重新汇总报告。用 changes 查最近一次扫描的文件变更，用 stats 查当前统计。正在同时修改源码时，应等写入结束再扫描。

从 show 开始看一个条目，再用 find 查具体字段、调用和定义。优先核对服务调用方向、表长、可选字段、现有实现和真正的宿主调用。没有命中时还要查动态键和宏。确认后可以添加复核记录。

~~~powershell
.venv/Scripts/python.exe -X utf8 tools/port_index.py note K10.13 "记录复核过的行为、调用位置和未验证条件"
~~~

note 只追加本地记录，不会改清单。清单条目或万花镜对应说明节变化时会提示复查。仅源码变化不改变清单签名，要结合 changes 复核。scan --rebuild 强制重新解析但保留复核记录。run 和 change 存储历次扫描摘要与文件摘要差异，file、fact 和 feature 反映当前工作区，不保存旧版源代码全文。

## 证据和边界

- 仅扫描 Git 跟踪或未忽略的新源码。范围见 port_index.py 的 PREFIXES 和 DOCS。排除私有副本、配套游戏数据、二进制及构建目录。引擎服务识别复用 api_index.py，原有独立索引命令仍按 Git 清单工作。
- 语法分析识别定义、调用、成员读取、直接赋值、复合更新、包含、旧版 Hook 和部分 INI 字符串。调用按名称和所在函数关联，不做完整类型解析、宏展开、虚调用解析、别名分析或运行时验证。parse_errors 表示解析树发生语法恢复。key 和 string 都只是线索，不能把同名字段当成同一功能，不能把未检出当成缺失。宿主查询服务不等于扩展可以调用宿主。
- 清单状态以两个 PORTING-CHECKLIST.md 为准，旧联动分组来自 PHOBOS-DEPENDENCIES.md。工具自动交叉筛选仍在开发的两端，并另算同名配置键。Phobos 指向旧源码的行号只在清单链接的提交与本地 Mix HEAD 匹配时关联，未提交的编辑仍可能移动行号。
- port_rules.tsv 是人工审核后的操作分组。按制表符分隔，依次写编号、建议、操作、条目、相关服务、宿主扩展目录下的文件@函数、核实点。多个值用空格分隔。缺服务、缺锚点会在报告中标记。一个条目允许多个操作。组数不是应新增的 API 数。
- port_routes.tsv 保存其余条目的初筛模块、编号和标题摘要。DeepSeek 参与首次分组与反例分析，只使用编号和简短描述。模块仅决定先看哪里。新增条目和标题变化不会自动套用旧的分流建议。分类仍需对照源码，工作区代码变化不会自动创建新规则或修改验收状态。
- 首轮自动扫描和人工判断分开维护。数据库内可查询 evidence、todo、tag_match、shared_key、open_cross 视图。命令行的 show 显示最多 35 条字面命中，完整记录可查 SQLite。

## 验证

~~~powershell
.venv/Scripts/python.exe -X utf8 -m unittest discover -s tools -p test_port_index.py
.venv/Scripts/python.exe -X utf8 tools/api_index.py --check
~~~

另有测试覆盖语法误报、删除、无变化复用、单文件变化、失败回滚、人工记录保留和旧联动表过滤。扫描已完成不代表游戏功能经过验收。

## 第二阶段的接口方案与第三阶段交付

先按上面的方式 scan，再在引擎根目录运行下列命令。第二条用本地数据库与评审表离线再生成，不调用模型。

~~~powershell
.venv/Scripts/python.exe -X utf8 tools/port_api_plan.py --mix ../Phobos-Mix
.venv/Scripts/python.exe -X utf8 tools/port_api_plan.py
.venv/Scripts/python.exe -X utf8 -m unittest discover -s tools -p 'test_port*.py'
~~~

- [评审表](port_api_plan.tsv)每行对应一个建议成员、一组数据补充或一段复用路径。N 表示新服务的一个成员，E 表示已有服务尾部的一个成员，F 只改数据契约，R 和 H 分别表示复用与宿主内部处理。发布方和调用方有方向，K 独占发布的表不能作为 P 单独加载的前提。方案号只供索引使用。
- [关联表](port_api_links.tsv)前半记录原 15 组的直接结论，后半把 X143 的 51 个旧导出逐个关联到控件服务。全条目统计还会包含直接候选之外的操作。例如效果移交另涉及基础施加与移除。
- 操作表最后一列标明核准的 ABI 1 结构类型。更新到第三阶段后先重新 scan，再运行 port_api_plan.py。脚本对这些成员要求服务名、发布方向、结构名与成员名匹配，其他条目仍须防止重复定义。phase3_declaration 视图按方案号给出实际服务和声明位置，按 code 与 phase2_feature 关联。查看第三阶段位置可运行 SELECT * FROM phase3_declaration ORDER BY code。该视图不修改人工验收记录。
- 本地 .porting/phase2.md 给出分项总数和操作边界，.porting/phase2.tsv 每个待办一行。一个条目可以涉及多项操作，按服务与成员去重。方案包含单方发布的规则与策略，不能把总数当成宿主对外提供的函数数。也不能把“复用或原生”理解成功能已接完。
- ports.sqlite 中 phase2_action 与 phase2_feature 用 code 关联，phase2_prior 保存旧候选处理，phase2_ui 保存逐个导出映射。指定 --mix 时，用和第一阶段相同的版本核对 UI 头文件及固定文档行号，后者存入 phase2_doc。Phobos-x64 位于其他目录时加 --p。无旧参照时只复用本地已核对的文档位置。
- phase2_sol 单独保存本机 DSH 初判和行号。仅重导入本轮本地记录时使用 --sol .porting/sol-work，普通重建不需要模型输出文件。初判以标题、配置键和接口摘要为输入，不能当成源码验收或直接作为发布依据。

更新后重新 scan 并核对清单、调用方向和已发布的成员。增删编号或原候选调整时先维护两份 TSV。已有数据库的同编号清单签名变化会中止重建，核对差异后可以加 --reviewed。仅实现代码变化但签名未变时仍需查 changes 和具体实现，不能由此断言方案仍正确。首次导入或删除数据库后没有旧签名基准。方案不登记主责、不冻结 SDK，实施前按移植规则检查双方定义与验收反例。

遍历仅在手动运行时进行。跨条目和跨组去重、发现缺项、校对旧导出和输出完整报告都必须读取相关记录。一次装载映射，按编号建立反向关联，每份引用文档在一次运行中只读一次，不重复扫描 C++ 文件。游戏运行时无此成本。
