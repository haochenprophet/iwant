# file-class：`src/file` 深度解剖、知识库与 300 条优化方案

> **2026-12-30 更新（File Tree）**：`src/file` 现为 **19 文件 / 9 类 / 73 动作**（新增 `CfileTree` worker + `ftree` 动作；`file.cpp` 1,313 行；6 个 worker 共 5,989 行（`fileTree.cpp` 4,476 行））。File Tree 子系统设计/CLI/安全边界/验证见 [`15-file-tree.md`](15-file-tree.md)；下文的 7 文件 / 1,370 行 / 43 动作是最初基线，72 动作是 2026-11-28 基线。

> 研究对象：iwant 仓库的 `file` 包（`src/file/`，7 个文件 / 1370 行 / 3 个类 / 43 条动作），
> 以及它依赖的 `object` 内核、`action` 表机制、`path` 目录枚举、`math` 校验、`text` 行差分。
> 交付形态：可阅读的成套文档 + 机器可读数据（CSV/JSON）+ 可编译运行的参考实现 + 可复跑的校验工具。

## 0. 一句话结论

`file` 包是 iwant "五层建包"规范最完整的落点（package / namespace / class / command / action 齐全、包内三角色齐全），
但它同时把该框架的**三类系统性技术债**暴露得最充分：**返回值语义混用**（结果值当状态码）、**动作值域不规范**（顺序值而非 `BITn`，导致表驱动派发成为死代码）、**I/O 与错误处理裸奔**（整文件常驻、`strstr` 处理二进制、`system()` 拼命令、无原子写、无退出码）。
本知识库给出 40 条带行号的缺陷、60 条文献依据、**恰好 300 条可落地优化**（45 条 P0），并用一份 1100 行的参考实现（`refsrc/`）证明关键改造确实可编译、可测试（44 项冒烟测试全绿）。

## 1. 文档地图

| 文件 | 内容 | 适合谁 |
| --- | --- | --- |
| [`01-five-layer-framework.md`](01-five-layer-framework.md) | 五层框架在 `file` 包的逐层落地：落点文件、命名铁律、与 `Object` 内核的契约、43 条动作全表、包内三角色、与 `ai/skills/iwant-package` 规范的 8 处偏离 | 要建包/改包的人 |
| [`02-cfile-api-reference.md`](02-cfile-api-reference.md) | `Cfile` 全 API：12 个数据成员、2 构造/1 析构、55 个成员函数、6 个 `f_append` 重载、3 个 `f_write`、虚函数覆盖与隐藏的区别、重载决议陷阱、`CfileAllot`/`CfileMem`、能力矩阵（对照 PHP 文件函数） | 要调 API 的人 |
| [`03-cli-mechanics.md`](03-cli-mechanics.md) | CLI 运行机理：`main → deal_cmd → get_action → set_action_parameter → do_action` 全链路、`dispatch_cmd` 的 argv 前移、`silent` 位置无关开关、`argv[argc]==nullptr` 契约、43 条命令逐条参数表与缺参行为、退出码丢失根因 | 要写/调命令的人 |
| [`04-code-style.md`](04-code-style.md) | 可执行代码风格规范：命名、文件布局、类内区段、注释、诊断输出、返回码、参数槽、动作表写法、平台宏、内存所有权；20–30 条可勾选规则，每条带正例/反例 | review / 新人 |
| [`05-walkthrough-and-defects.md`](05-walkthrough-and-defects.md) | `file.cpp` 逐段精读（意图/实现/问题）+ **F-01…F-40 缺陷清单**（严重度 S1–S4、证据行号、触发条件、影响、修复方向）+ 缺陷分布统计 | 修 bug / 评估风险 |
| [`06-filesystem-literature.md`](06-filesystem-literature.md) | 60 条文献（S01–S60）：POSIX/Windows 规范、日志与崩溃一致性、零拷贝与异步 I/O、差分与字符串匹配、校验与完整性、元数据与 Unicode、真实 workload；每条含「对 Cfile 的可操作启示」+ 6 节综述 + 文献→条目映射 | 要理解"为什么这样改" |
| [`07-optimizations/README.md`](07-optimizations/README.md) | **300 条优化总索引**：分区表、45 条 P0 清单、全部条目 | 所有人 |
| [`08-optimization-roadmap.md`](08-optimization-roadmap.md) | 优化总方案：5 个阶段、关键路径与依赖、DoD 与量化指标、度量方法、工作量估算、风险登记、PR 拆分建议、状态跟踪方式 | 排期 / 决策 |
| [`09-reference-implementation.md`](09-reference-implementation.md) | 参考实现说明：五层映射、12 个关键设计决策、与 `Cfile` 的 API 对照、实测结果、覆盖的优化条目、局限与回接步骤 | 要动手改造的人 |
| [`10-command-catalog.md`](10-command-catalog.md) | **文件操作命令扩充方案**：43 条动作 → 124 条命令（14 族、147 个命令词）、64 位动作位预算与三级派发模型、通用选项/退出码/JSON 契约、43 条旧词迁移表、模块落点与 4 期路线 | 要扩命令/做 CLI 的人 |
| [`11-implementation-log.md`](11-implementation-log.md) | **实现记录（2026-11-28）**：29 条命令 + 12 处缺陷修复落地 `src/file`，新增 5 个 worker 类（1620 行）；三轮审查累计再修 28 项（C++ 边界 17 项 + 安全审计 11 项：缺失文件误判、32 位截断、临时文件抢占、无界内存等）；真实 `Cfile::deal_cmd` 编译 0 warning、60/60 断言通过 | 要审代码/复跑验证的人 |
| [`demo/`](demo/README.md) | **可直接运行的测试包**：`file.exe`（真实代码）+ `test_file.bat`（39 项自测，`struct` 模式打印 73 条命令表） | 想亲手验证的人 |
| [`12-cli-reference.md`](12-cli-reference.md) | **命令行详细帮助**：调用约定、`silent`、退出码与陷阱、73 条命令逐条用法/参数/默认值/示例、旧命令兼容表、典型脚本、故障排查、动作总表 | 用 CLI / 写脚本的人 |
| [`15-file-tree.md`](15-file-tree.md) | **File Tree 子系统**：`CfileTree` API、用 `tree` 包实现的数据模型、属性/错误/限额语义、`tree` 选项与 `ftree` 子命令、安全管理操作、验证与已知限制 | 要用/改文件树的人 |
| [`16-file-tree-audit.md`](16-file-tree-audit.md) | **File Tree 10 轮审计报告**：交付架构、缺陷台账、安全模型、验证矩阵、性能基准、残留限制与复现命令 | 验收/审阅/维护者 |
| [`13-commit-convention.md`](13-commit-convention.md) | **提交信息规范**：一行英文，`Add/Update/Fix` + class/file/function，≤72 字符；含本仓库历史示例与本轮建议写法 | 提交代码的人 |
| [`14-object-universe-origin.md`](14-object-universe-origin.md) | **思维起点（10 迭代研究）**：现实如何抽象为 `Object`、`addMe`/`add_objects` 如何把类库挂进任意对象、61 个 virtual 覆盖点、递归调度/身份/关系/持久化的行号级证据与五公理；含 file-class 三个可执行实验与接线缺口 | 想理解框架本体论的人 |
| `data/optimizations.csv` / `.json` | 300 条结构化数据（id/分区/优先级/目标/现状/建议/方案/收益/风险/引用） | 工具链、看板 |
| `data/commands.json` / `.csv` | 124 条命令的机器可读目录（族/名称/别名/语法/语义/状态/优先级） | 工具链、help 生成 |
| `data/actions.json` | 73 条动作的机器可读表（动作词/枚举/关系/HELP 宏/行号；HELP 来自 `file_action.h`） | 工具链、生成器 |
| `refsrc/` | 可编译运行的参考实现（`Cfile2` + `fs_core/fs_hash/fs_text` + 冒烟测试） | 要验证方案的人 |
| `tools/kb_check.py` | 校验 + 导出工具（编号连续性、8 字段、优先级配额、引用完整性、近似重复；导出 CSV/JSON/索引/动作表） | 维护者 |

## 2. 关键数字（实测口径）

| 指标 | 数值 | 证据 |
| --- | --- | --- |
| `src/file/` 文件数 / 物理行数 | 7 / 1370 | `01` 篇 §2.1 |
| `Cfile` 数据成员 / 函数声明 / 成员函数 | 17 / 55 / 52（53 个定义点，`merge` 单实现；另 2 构造 + 1 析构 + 1 测试 `main`） | `02` 篇 |
| 覆盖/隐藏的虚函数 | 精确覆盖 6 个（`my_init`、`func`、`create`、`do_action`、`set_action_parameter`、`deal_cmd`） | `02` 篇 |
| 动作数 / 表行数 / 枚举项（当前） | 73 / 74（73 动作 + 1 锚点 COUNT）/ 74（含 `none`） | `12` 篇附录 A、`data/actions.json`；`01` 篇 §5 为 43 动作基线 |
| 缺陷数 | 40（F-01…F-40，S1–S4 分级） | `05` 篇 |
| 优化条目 | **300**（5 区 × 60）：P0 45 / P1 110 / P2 145 | `07-optimizations/`、`data/optimizations.csv` |
| 文献 | 60 条（S01–S60），73 个可验证链接，6 节综述 | `06` 篇 |
| 参考实现 | 5 个 `.cpp` + 4 个头文件 + 动作表，共 2137 行；Windows 编译通过，44/44 冒烟测试通过；Linux-musl 目标 5/5 目标文件编译通过 | `09` 篇、`refsrc/tests/smoke.ps1` |
## 3. 十条最该先看的结论

1. **`cat` 的显示区间写错了**：`Cdisplay::display(addr+start, addr+size)`，end 少加 start；带 start 时显示到文件尾（`src/file/file.cpp:241`，`O-021`）。
2. **`f_size()` 系统性少 1**：`f_read` 把 `size` 设为 `len`，而 `f_size()` 返回 `size-1`（`src/file/file.cpp:107-109`，`O-018`）。
3. **`swap` 在 `size==-1` 时越界读 1 字节**：`write_size` 已改成 `src.size`，但后续仍用 `size=-1` 算 `target.size-start+1`（`src/file/file.cpp:614-626`，`O-041`）。
4. **`merge` 用 `system()` 拼命令**：文件名不转义 → 空格失败、命令注入；Linux 分支的 `>` 还会先截断输出（`src/file/file.cpp:538-570`，`O-132`/`O-171`）。
5. **`different` 用成员指针打印**：`printf("%s vs %s", this->fname_left, ...)`，直接调 API 时为空指针（`src/file/file.cpp:493`，缺陷 `F-04`）。
6. **`checksum` 用 `int` 累加**：>8.4 MB 的全 0xFF 数据溢出为负（`src/file/file.cpp:152-165`，`O-141`）。
7. **`f_append` 失败报成功**：不检查流状态，`return 0` 恒定（`src/file/file.cpp:63-75`，`O-012`）。
8. **退出码链路断裂**：`deal_cmd` 成功路径恒返回 0，`main` 又丢弃其返回值、只看 `main_return_value`（初值 -1）（`src/file/file.cpp:790-820`、`:832`，`O-241`）。
9. **动作值不是 `BITn`**：43 个顺序值使 `bit_and`/`bit_or` 关系失效；表中 `action` 列全空又让 `Object::deal_action` 在 file 包内成为死代码（`O-248`/`O-255`）。
10. **类没有拷贝控制 + 析构非虚**：裸 `char*` + `new[]/delete[]`，默认拷贝即 double free；经基类指针删除是 UB（`O-...` 见 05 篇 F 清单）。

> 完整清单见 [`05-walkthrough-and-defects.md`](05-walkthrough-and-defects.md)，逐条方案见 [`07-optimizations/README.md`](07-optimizations/README.md)。

## 4. 300 条优化怎么组织的

| 分区 | 编号 | 主题 | 代表 P0 |
| --- | --- | --- | --- |
| P1 | `O-001`–`O-060` | 数据通路与 I/O 核心 | `O-001` 流式读、`O-002` 短读记账、`O-034` 短写、`O-041` swap 越界 |
| P2 | `O-061`–`O-120` | 元数据 / 目录 / 路径 / 名称 | `O-061` `stat` 判存在、`O-064` TOCTOU、`O-080` MAX_PATH、`O-103` 伪编码转换 |
| P3 | `O-121`–`O-180` | 可靠性 / 一致性 / 安全 | `O-121` 原子写协议、`O-141` 校验溢出、`O-147` MD5→SHA-256、`O-171` 命令注入 |
| P4 | `O-181`–`O-240` | 性能 / 算法 / 内存 / 测试 | `O-181` 行表结构、`O-182` diff 复杂度、`O-190` memmem、`O-206` 流式校验、`O-216` memcmp |
| P5 | `O-241`–`O-300` | 架构 / CLI / API / 工程化 | `O-241` 退出码、`O-243` `--help/--version`、`O-245` COUNT 含锚点、`O-248` `BITn`、`O-255` 死派发 |

每条固定 8 个字段：**目标（含 `src/...:行号`）/ 层次 / 现状 / 建议 / 方案 / 收益 / 风险（含优先级）/ 参考（`[Sxx]`）**。
机器可读版本：`data/optimizations.csv`（14 列）与 `data/optimizations.json`（含完整 `plan` 字段）。

## 5. 怎么复现与校验

```powershell
# 1) 校验 300 条（编号、字段、优先级配额、引用、近似重复）
python ai/file-class/tools/kb_check.py check

# 2) 重新导出数据、总索引与动作表
python ai/file-class/tools/kb_check.py all

# 3) 编译参考实现（本机无 Windows SDK，使用 Zig 自带 C++ 工具链）
$env:PYTHONPATH='E:\github\iwant\ai\file-class\tools\deps'
cd doc\file\file-class\refsrc
python -m ziglang c++ -std=c++17 -O2 -o file2.exe fs_core.cpp fs_hash.cpp fs_text.cpp file2.cpp main.cpp

# 4) 跑冒烟测试（44 项）
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\smoke.ps1
```

## 6. 范围与局限（必须说明）

- 结论基于**静态阅读**：本机没有 iwant 的完整构建环境（缺 Windows SDK；`winIwant` 只提交了 `.obj`），因此 `Cfile` 的运行期行为（含崩溃一致性、Windows 目录 fsync 语义）按规范推断，涉及处均标注「需实测确认」。
- 300 条优化中标注的「×倍」是量级估计，不是本机基准；`08` 篇给出基准方法与验收阈值。
- 参考实现是**设计验证**，不是 `src/file` 的直接替换：它只覆盖 15 个动作 / 17 个命令词（Cfile 有 43 条），没有实现 `insert`/`replace`/`swap`/`list` 的递归与通配，也不追求与旧 CLI 100% 兼容；回接步骤见 `09` 篇。
- 文献的 DOI/链接由文献作者用 `web_search`/`web_fetch` 逐条核实，唯一存疑项为 `S19`（仅年份待核），已在 `06` 篇标注。

## 7. 与仓库既有资产的关系

- `ai/kb/`（12 篇）是**项目级**知识；本目录是 `src/file` 的**模块级**纵深，两者口径一致，冲突处以源码为准。
- `ai/skills/iwant-package/SKILL.md` 是**建包规范**；`01` 篇第 8 节列出 `file` 包与它的 8 处偏离（动作值、COUNT、帮助拼写、双派发等），可作为规范落地检查表。
- `ai/file-class/` 是本次工作的**AI 工作区**：写作契约 `_brief.md`、11 篇草稿、8 份自检记录、校验与提升脚本。
