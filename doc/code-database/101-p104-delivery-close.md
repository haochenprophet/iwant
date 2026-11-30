# 101 P104：交付收尾与维护交接（P0–P104）

> 前置：P103 冻结审计与最终归档 [100-p103-freeze.md](100-p103-freeze.md)、一页交付清单
> [39-p37-delivery-archive.md](39-p37-delivery-archive.md)、P101 维护轮 [98-p101-maintenance.md](98-p101-maintenance.md)、
> P100 里程碑 [97-p100-milestone.md](97-p100-milestone.md)、P98 收尾 [95-p98-archive-close.md](95-p98-archive-close.md)、
> P54 冻结范式 [53-p54-freeze.md](53-p54-freeze.md)、开发者手册 [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)、
> 仓库规则 [AGENTS.md](../../AGENTS.md)。
> 时间：2026-11-30 22:30–22:40（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12。
> 性质：**只新增本文**（doc-worker30，task-86）；不改 `src/`、`smoke.ps1`、`capability.json`、
> SQL/动作表，不做任何 git 操作。P104 是 code 包的**交付收尾轮**：只做交付总结、冻结声明、
> 最终门禁证据、债务登记与维护入口交接，**不新增任何 CLI 语义**。
> 结论：P0–P103 已交付并冻结（`code-package-p103`）：**19 动作、34+5 工具、capability 34
> （33 supported / 0 partial / 1 planned）、文档 01–101、code smoke 22→497、file 60/12/39**；
> 目标标签 **P0–P104**（`code-package-p104` 由 Lead 集成后打）。构建/smoke/commit/tag/push 属集成类证据，
> 在 §3/§6 用 `<!-- LEAD: ... -->` 占位由 Lead 回填；本文只读实测值标注「本机实测」。

## 1. P0–P103 交付总结

### 1.1 终版数字

| 维度 | 终值（P0–P103） | 证据 |
| --- | --- | --- |
| 阶段 / 回归 | **P0–P103，15 轮回归**（第 15 轮 = P103）；P104 为收尾轮，不新增回归轮 | [100-p103-freeze.md](100-p103-freeze.md) §5 |
| CLI 动作 | **19 条动作**（`create_h`/`create_c`/`create_func` + 16 条 intel 动作）+ 全 0 锚点（`CODE_ACTION_COUNT`=20）；文档口径为 17 条命令（16 intel + `help`）+ legacy 生成器 | `action_diff=ok actions=19 enum_bits=19 table_words=19`；[code_action.i](../../src/code/code_action.i) |
| 能力矩阵 | **34 条 = 33 supported / 0 partial / 1 planned**（planned：`mysql-smoke`，无真实实例） | `capability=ok total=34 supported=33 partial=0 planned=1`；[capability.json](../../ai/code-package/validation/capability.json) |
| 工具 | **34 个 code 工具 + 5 个 file 工具 = 39**；统一门禁动态发现 **16 项** checker | 目录计数（34/5）；`tools_check=ok checkers=16 failed=0 skipped=0` |
| code 断言 | **497/497**（P0 起点 22；P102 enum 3 项 + P103 typedef 2 项） | [smoke.ps1](../../ai/code-package/validation/smoke.ps1)；[100-p103-freeze.md](100-p103-freeze.md) §5 |
| file 门禁（并行基线） | **60/60、12/12、39/39**（`smoke`/`security`/`test_file.bat`），自 P12 起未回退 | [AGENTS.md](../../AGENTS.md) §5 |
| 数据层 | `doc/code-database/` **11 个 SQL、68 表、145 语句、lint warning 0** | `sql_lint=ok files=11 statements=145 warnings=0`；`sql_schema_check=ok tables=68 refs=91 skipped=0` |
| 文档 | 编号文档 **01–101**（本文为第 101 篇；含 [52-cli-cheatsheet.md](52-cli-cheatsheet.md)）+ [README.md](README.md) + [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) | 本机编号计数（01–100 连续 + 本文） |
| 标签 | 现存 **103 个 `code-package-*`**（`start` + `p0-p2` + `p3`…`p103`）+ `file-class-baseline`；**目标 P0–P104** | `git tag --list 'code-package-*'`（本机实测 103） |
| 代码规模 | `src/code` **166 文件**、16 个 worker；验证样例 **39**；`src/file` 17 文件 / 8 类 / 72 动作 | 本机目录计数 |

### 1.2 断言增长曲线（P0 → P103）

```text
22（P0–P2）→ 45/66/90（P3–P7）→ 128（P8–P11）→ 182（P12–P18）→ 254（P19–P30）
→ 280（P31–P35）→ 303（P36–P41）→ 326（P54 冻结）→ 362（P67）→ 435（P80）
→ 478（P92）→ 490（P99）→ 492（P101）→ 495（P102）→ 497（P103 = P104 基线）
```

### 1.3 阶段总览（P0–P103）

| 阶段 | 覆盖轮次 | 关键成果（详见各篇） |
| --- | --- | --- |
| 基建 | P0–P2 | `Ccode` + Knowledge/Lexer/Parser；`lang/tokenize/parse` 三个入口 |
| 层化与自举 | P3–P11 | store 校验导出、两遍语义、IR + C++/Python 生成、无 shell 进程 verify、六阶段 trace、B1 词→类、修复环 A/B、B3 动作表、`.kdb`↔SQL 离线同步 |
| 回归与能力面 | P12–P35 | 函数/数组/scan/B4/JSON/三格式一致；Python 缩进词法+解析+语义+生成闭环；能力矩阵 |
| 冻结与优化器 | P54–P67 | 维护冻结 + 两次冻结审计（零漂移）；8 条规则链、死代码、`opt_rule` 入库、Pass 流水线、包审计/profile |
| tree/opt/help | P68–P80 | 8 语言代码树、`tree_find`、`tree_stats` 视图、数据驱动 help、CodeNode 行/列、`CODE_OPT_RANGE`、`tree_opt`、class parser、JS/Go/Python 增强 |
| 全链路/SQL/门禁 | P81–P99 | tree JSON 查询、`opt_run` 入库、类成员/构造析构、opt 趋势/CLI、5 条 tree SQL 模板、`opt_flow`/`tree_flow`/批量、`sql_lint`/`sql_schema_check`/`sqlite_sim`、统一 `tools_check`（16 项）+ `mysql_smoke`、指针/struct、动态发现 |
| 里程碑与维护 | P100–P103 | 里程碑总览、`opt_rule` 静态原型、维护轮清理、enum 声明、typedef 声明、冻结审计与最终归档 |

### 1.4 交付物一页

| 层 | 交付内容 |
| --- | --- |
| 引擎 | `src/code/`：`Ccode` 命令对象 + 16 个 worker（Knowledge/Store/Lexer/Parser/Semantic/IR/Gen/Proc/Verify/Debug/SelfGen/ActionGen/Repair/Scan/Optimize/`Ccode_tree`）；`CcodeProc` 无 shell 进程 |
| 前端 | C-like：知识/词法/Pratt 解析/两遍语义（含指针/引用、自定义类型、enum、typedef 最小声明）；Python：缩进词法 + 块栈解析 |
| 中端/后端 | IR + 生成 C++（style A/B）与 Python；opt 规则链与 tree 局部优化；tree → JSON → `code_tree_node` SQL |
| 自举/知识 | B1/B3/B4 可行性通过（默认动作表仍手写）；`.kdb`/JSON/SQL 三格式互转；help 文本数据驱动（11 主题） |
| 数据层 | 11 个 SQL：`code_v2.sql`（33 表）+ 迁移 + 9 个 `code_v3_*`（tree/help/opt_rule/opt_run/lang/profile/tree_query/selfgen）；68 表、145 语句 |
| 工具/门禁 | 34 个 code 工具（`tree_flow`/`opt_flow`/`tree_batch_profile`/`tree_sql_query`/`sql_lint`/`sql_schema_check`/`sqlite_sim`/`tools_check`/`mysql_smoke`/`opt_rule_proto`/`opt_trend` 等）+ 5 个 file 工具 |
| 验证壳 | `ai/code-package/validation/`：`build.ps1`/`build_gen.ps1`/`smoke.ps1`/stub/`harness_main.cpp`；样例 39 个；`knowledge/` 6 个 `.kdb` |
| 文档/入口 | 编号文档 01–101 + README + DEVELOPER-GUIDE + 52 CLI 速查；知识入口 [ai/kb/25](../../ai/kb/25-code-database-kb.md)、[ai/kb/26](../../ai/kb/26-selfgen-knowledge-base.md)、技能卡 [SKILL.md](../../ai/skills/iwant-code-database/SKILL.md) |

## 2. 冻结声明（不再扩 CLI 语义）

**自 `code-package-p103` 标签（2026-11-30）起，code 包开发轮次结束，进入交付冻结 / 维护期。**
P104 是冻结后的收尾轮：只做文档、索引、门禁证据与技能卡同步，`src/` 零改动。
「冻结」指**功能范围冻结**，不是文件不可修改：维护性修复仍可做，但不得扩展现有语义。

| 允许（维护期） | 禁止（需先解冻） |
| --- | --- |
| 文档/索引修复、口径同步、计数一致性校正 | 新增 CLI 命令、动作、语法构造或输出字段 |
| 带用例的缺陷修复；checker/工具修复（须补断言） | 改变既有命令行为、输出契约、退出码语义 |
| 严重 bug 修复（必须补回归断言并全量门禁） | 大规模重构、切换默认动作表/知识格式、B1/B3/B4 默认化 |
| MySQL 凭据/跨平台等环境类接入 | 未记录设计文档的新特性（typedef/enum 语义增强等） |

**解冻流程**：出现阻断性缺陷或用户明确要求新特性 → 在 [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) 记录解冻理由与范围
→ 更新设计文档 → 跑全量门禁（§3）→ Lead 审阅。冻结期基线：P103 commit `Add typedef declaration parsing`
（`6fc89e87`，以 Lead 集成为准）；`code-package-p104` 只承载文档收尾，不引入新代码。

## 3. 最终门禁证据表（Lead 回填）

```powershell
# code 包
powershell -File ai\code-package\validation\build.ps1
powershell -File ai\code-package\validation\build_gen.ps1
powershell -File ai\code-package\validation\smoke.ps1          # 期望 pass=497 fail=0
# file 包（并行基线）
powershell -File ai\file-class\validation\build.ps1
powershell -File ai\file-class\validation\smoke.ps1            # 60/60
powershell -File ai\file-class\validation\security.ps1         # 12/12
cmd /c "doc\file\file-class\demo\test_file.bat nopause"        # 39/39
# 静态/数据/工具门禁
python ai\code-package\tools\tools_check.py                    # 16 项
python ai\code-package\tools\capability_check.py
python ai\code-package\tools\action_diff.py
python ai\code-package\tools\doc_links_check.py
python ai\code-package\tools\sql_lint.py
python ai\code-package\tools\sql_schema_check.py
python ai\code-package\tools\test_kdb_sql_sync.py              # 7/7
python ai\code-package\tools\mysql_smoke.py                    # 无客户端时 skipped, exit 0
python ai\file-class\tools\file_action_check.py
python ai\file-class\tools\kb_check.py check
python ai\file-class\tools\command_catalog.py check
```

| 门禁 | 期望（P104 = P103 基线） | P104 证据（Lead 回填） |
| --- | --- | --- |
| code `build.ps1` / `build_gen.ps1` | 0 error / 0 warning；`[build_gen] ok` | **0/0；build_gen ok** |
| code `smoke.ps1` 全量 | **pass=497 fail=0**（P104 无断言增减） | **pass=497 fail=0** |
| smoke P103 新增 2 项（typedef） | 两项 PASS | **两项 PASS** |
| file build / smoke / security / bat | build ok；**60/60、12/12、39/39** | **PASS（60/12/39）** |
| 第十五轮回归（file+demo+POSIX） | 全绿、无回归 | **全绿** |
| coding demo（`trees_demo.cpp`） | `ALL PASS checks=18` | **checks=18** |
| POSIX 分支编译 | exit 0（仅编译，不在 Linux 运行） | **exit 0** |
| `capability_check.py` | total=34、33 supported / 0 partial / 1 planned | **34（33/0/1）** |
| `tools_check.py` | checkers=16、failed=0、skipped=0 | **16/0/0** |
| `action_diff.py` | 动作表/枚举/dispatch 一致 | **19/19/19** |
| `sql_lint.py` / `sql_schema_check.py` | 11 文件 145 语句 warning 0；68 表 91 引用 0 失败 | **11/145/0；68/91/0** |
| `test_kdb_sql_sync.py` | 7/7 OK、`keywords=21 operators=14` | **7/7 OK** |
| `doc_links_check.py` | 本文加入后链接 0 broken | **files=106 links=578 broken=0** |
| file 静态三件套 | `file_action_check` errors=0；`kb_check` 300 条 errors=0；`command_catalog` errors=0 | **errors=0 ×3** |
| `mysql_smoke.py` | 无客户端时 `skipped`、exit 0 | **skipped, exit 0** |
| 提交与打标 | 一行英文 commit ≤72 字符；`code-package-p104` | **commit `Add delivery close and freeze declaration`；tag `code-package-p104`；push 见报告** |

**本机只读实测（doc-worker30，2026-11-30 22:30–22:40；未跑 build/smoke，避免与 Lead 集成争用共享 exe）**：

```text
capability=ok total=34 supported=33 partial=0 planned=1
action_diff=ok actions=19 enum_bits=19 table_words=19
tools_check=ok checkers=16 failed=0 skipped=0
sql_lint=ok files=11 statements=145 warnings=0
sql_schema_check=ok tables=68 refs=91 skipped=0
test_kdb_sql_sync: Ran 7 tests ... OK / kdb_sql_roundtrip=ok language=cpp keywords=21 operators=14
doc_links=ok files=106 links=578（本文加入后；本机实测，SKILL 同步后如变化以 Lead 复跑为准）
file_action_check errors=0（72 动作）；kb_check 300 条 errors=0 warnings=0；command_catalog errors=0
mysql_smoke=skipped reason=mysql client not found（exit 0）
src/code 166 文件；samples 39；SQL 11；src/file 17 文件
```

## 4. 已知限制与债务（冻结期如实登记）

| # | 债务/限制 | 现状与证据 | P104 处置 | 去向 |
| --- | --- | --- | --- | --- |
| 1 | **MySQL 从未真实执行** | 无客户端/实例/凭据；`mysql_smoke=skipped`；11 个 SQL、5 类 tree 查询仅在 SQLite/离线校验；capability `mysql-smoke` 保持 planned | 保留 | §5.1（凭据后升级） |
| 2 | **跨平台未运行回归** | POSIX 分支只编译未运行；Python 工具仅在 Windows + Python 3.12 验证 | 保留 | §5.2（Linux matrix） |
| 3 | **typedef 语义未建模** | P103 只做语法：`TypedefDecl`/`Type` 别名；无类型等价/检查，`typedef int A, B;` 仅取末名，函数指针/模板 typedef 不支持，tree type 文本为拼接近似 | 保留（需解冻） | 新特性流程（§2） |
| 4 | **enum 语义未建模** | 枚举量初值/底层类型/`Color::Red` 作用域/匿名 enum 均未建模，无类型检查（[99-p102-enum-decl.md](99-p102-enum-decl.md) §7） | 保留（需解冻） | 同上 |
| 5 | **批量子进程/临时产物** | `opt_flow`/`tree_flow`/`tree_batch_profile` 串行 spawn、`%TEMP%` 同名覆盖不清理、依赖 stdout 文本契约 | 保留 | §5.5（有界并发+清理） |
| 6 | **归档数字手工快照（本轮已修口）** | P103 审计曾暴露 README/39/GUIDE/AGENTS/kb25/SKILL 多处漂移；P104 回填 SKILL/kb25/归档口径 | **P104 已同步**（README/39/GUIDE/AGENTS/kb25/SKILL 6 份） | §5.4（计数自动化） |
| 7 | **capability 判据弱** | supported =「sample 存在 + smoke 标签字符串匹配」，重命名断言会静默失效；34 条未逐条指纹化 | 保留 | §5.5（样本指纹） |
| 8 | **help 主题白名单** | 11 主题数据驱动，但 C++ 侧仍有白名单；新增主题需同步 C++/kdb/SQL/checker 四处 | 保留 | §5.5（数据存在即接受） |
| 9 | **opt_rule DB 未产品化** | `opt_rule_proto.py` 只做静态校验；C++ 仍用内置 8 规则，不读 `opt_rule` 表、不回写来源列 | 保留 | §5.3（产品化） |
| 10 | **SQLite 方言非等价** | `ENUM`/`UNSIGNED`/`ON DUPLICATE` 等简化；「SQLite 通过 ≠ MySQL 通过」 | 保留 | 随 #1 解决 |
| 11 | **B4 未切默认动作表** | B1/B3/B4 可行性通过，默认动作表仍手写 | 保留 | §5.5（评估后定） |
| 12 | **断言/计数硬编码** | `smoke.ps1` 的 497 项与 `checkers=16` 等写死在文档/smoke；新增 checker 需多处同步 | 保留 | §5.4（动态取数） |
| 13 | **parser 子集边界** | C-like：无 for-range/模板/异常/std 库；Python：类/异常/lambda/装饰器运行语义、f-string 未支持；均无类型检查 | 保留（需解冻） | 新特性流程 |
| 14 | **构建依赖未入库** | 首次构建依赖 `ai/file-class/tools/deps/`（约 363 MB，`.gitignore`） | 保留 | 已知限制 |
| 15 | 仓库杂项未跟踪文件 | `doc/codeOfAssembly/`、`doc/intel/*` 等非本轮交付，不得提交 | 保留 | Lead 集成时排除 |

## 5. 冻结后维护入口

维护期只做「修复 + 环境接入 + 门禁自动化」，任何功能语义变化都要走 §2 解冻流程。

### 5.1 MySQL 凭据后升级 `mysql-smoke`（planned → supported）

1. 提供 MySQL 8 实例与凭据（环境变量 `MYSQL_HOST`/`MYSQL_USER`/`MYSQL_PASSWORD`/`MYSQL_DATABASE`；密码走环境变量，不落命令行）。
2. 跑 `python ai\code-package\tools\mysql_smoke.py`：期望 `mysql_smoke=ok database=<db> files=N tables=T`；
   依次执行 `code_v2.sql` + 9 个 `code_v3_*`（共 11 文件）。
3. 在 MySQL 中实跑 `code_v3_tree_query.sql` 的 5 条 SELECT（kind/name/path/stats/top）并对齐结果；
   明确「SQLite 通过 ≠ MySQL 通过」的差异边界（#10）。
4. 升级 [capability.json](../../ai/code-package/validation/capability.json) `mysql-smoke` planned → supported（补 sample + smoke 标签），
   同步 34→35 条目与所有归档数字，并补一条 `smoke.ps1` 断言后才算闭环。

### 5.2 Linux / 跨平台回归

- 现状：POSIX 分支仅 `-DLINUX_OS=1` 编译（AGENTS §5），未在 Linux 运行。
- 入口：在 Linux CI 上跑 file/code 全量门禁 + 全部 Python 工具 + `trees_demo`，建立 Windows/Linux matrix；
  固定 MySQL 8 service（与 §5.1 合并）即形成完整 CI。
- 通过后把「POSIX 仅编译」限制从 #2 关闭；失败只做修复，不扩语义。

### 5.3 `opt_rule` 产品化（DB 驱动代替 C++ 内置）

1. 让优化 pipeline 从 `opt_rule` 表（[code_v3_opt_rules.sql](code_v3_opt_rules.sql)）读取规则与模板，替代 C++ 内 8 条硬编码规则。
2. `opt_rule_proto.py` 从静态校验升级为「DB 规则 → CLI 执行 → 结果回写 `opt_run`」对照；`opt_rules_check` 同步。
3. 用 `opt_trend.py` 做多快照趋势回归，防止规则切换引起折叠数回退。

### 5.4 归档/计数自动化（关闭 #6/#12）

- 新增只读归档一致性 checker：统计编号文档数（目录）、工具数（`tools/*.py`）、`smoke.ps1` 的 `Check` 调用数、
  capability items、`code-package-*` 标签数，校验 README/39/DEVELOPER-GUIDE/AGENTS/kb25/SKILL 的口径行一致。
- 纳入 `tools_check.py` 动态发现，替代每轮手写快照；smoke 总数与 `checkers=N` 改为动态断言。

### 5.5 其他可选（冻结后按需）

- **capability 指纹化**：supported 条目以 sample 内容指纹 + smoke 标签存在性双重校验（关 #7）。
- **help 白名单去除**：数据存在即接受主题，新增主题无需改 C++ 白名单（关 #8）。
- **批量子进程有界并发**：`opt_flow`/`tree_flow`/`tree_batch_profile` 串行 spawn → 有界并发 + `%TEMP%` 独立目录/清理（关 #5）。
- **B4 评估**：全量回归 + 人工审阅后再决定是否切换默认动作表（关 #11）。
- **typedef/enum 语义**：需解冻并先写设计文档（#3/#4），不在维护期直接实现。

### 5.6 冻结期操作守则

维护期每个改动仍须：`src/` 影响面 → 最小 diff → 回归用例 → 全量门禁（§3）→ 一行英文 commit（[AGENTS.md](../../AGENTS.md) §7）。
只做维护性修复与文档同步；新特性一律先解冻、再实现、后打标签。

## 6. 版本与占位（LEAD 集中回填）

- 新增：`doc/code-database/101-p104-delivery-close.md`（本文，doc-worker30，task-86；只新增本文，不改其它文件、未 git）。
- P104 修改（其他 worker / Lead）：
  - `ai/skills/iwant-code-database/SKILL.md`：P0–P54/326 → **P0–P103/497**、capability 34、文档 01–101（skill-worker，task-87）。
  - 归档口径：[README.md](README.md)、[39-p37-delivery-archive.md](39-p37-delivery-archive.md)、
    [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)、[AGENTS.md](../../AGENTS.md)、[ai/kb/25](../../ai/kb/25-code-database-kb.md)
    回填 P104/497/34/101 口径（**已同步完成**）。
- 不改：`src/`、动作表、`smoke.ps1`、SQL 表结构、`capability.json`（P104 无代码/数据变更）。
- build：**0 error / 0 warning；build_gen ok**
- code smoke：**pass=497 fail=0**
- file 四门禁 + demo + POSIX：**60/12/39、18、exit0**
- 最终数字确认：**capability 34（33/0/1）、文档 01–101、标签 104、smoke 497**
- commit：`Add delivery close and freeze declaration`
- tag：`code-package-p104`（P0–P104 共 104 个 code-package-*）
- push：见报告（≤3 次重试）

## 7. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| doc-worker30 | 本文：交付收尾与维护交接（task-86） | `doc/code-database/101-p104-delivery-close.md`（只新增） |
| skill-worker | SKILL 卡更新到 P103 口径（task-87） | `ai/skills/iwant-code-database/SKILL.md`（只改） |
| Lead | 归档口径同步、构建/smoke/回归、commit/tag/push、最终数字确认 | README/39/GUIDE/AGENTS/kb25、构建门禁、git |

三个写域互不重叠：本文只新增 1 个文件，SKILL 只改技能卡，归档与 git 由 Lead 统一处理；
集成后由 `smoke.ps1`（497）、`tools_check.py`（16 项）、`doc_links_check.py`、`capability_check.py` 统一校验。

## 8. 收尾结论

P0–P104 的 code 包交付到此收口：**19 动作、34+5 工具、capability 34（33/0/1）、文档 01–101、
code smoke 497、file 60/12/39、15 轮回归全绿**。自 `code-package-p103` 起进入交付冻结 / 维护期，
P104 不再扩 CLI 语义；维护入口见 §5（MySQL 凭据、Linux 回归、`opt_rule` 产品化、计数自动化优先），
债务清单见 §4。后续任何新能力都须走 §2 解冻流程，并更新本目录编号文档。
