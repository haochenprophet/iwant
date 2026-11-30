# 90 P93：第十二轮全量回归与阶段总结（P83–P92）

> 前置：第十一轮回归 [64-p67-regression-11.md](64-p67-regression-11.md)、P92 SQL 校验/模拟
> [89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)、开发者手册
> [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)、交付归档 [39-p37-delivery-archive.md](39-p37-delivery-archive.md)。
> 目的：P83–P92 十轮增量（类成员解析、tree/opt 全链路、批量、help、SQL 校验与模拟）之后，
> 复跑 P0–P92 全套门禁，汇总阶段成果与已知限制，给出 P94+ 路线。
> 结论：**全部门禁通过、无回归**（实测见 §1/§3）；file 包 60/12/39 不变，code 包
> **478/478**（P92 基线），capability 收口 29 条（28 supported / 0 partial / 1 planned）。
> 本文档为第十二轮回归记录，实测结果见 §1/§3。
> 本轮只做只读回归与文档/capability 收口，不改 CLI/C++/parser/表结构/动作表语义。

## 1. 证据表（P0/起点 vs P92 当前）

| 门禁 | 命令（仓库根执行） | P0/起点 | P92 当前（期望） | P93 实测 |
| --- | --- | --- | --- | --- |
| file 编译 | `powershell -File ai\file-class\validation\build.ps1` | ok（P12 起） | 0 error / 0 warning | **0 error / 0 warning（build ok）** |
| file 行为 | `powershell -File ai\file-class\validation\smoke.ps1` | 60/60 | 60/60 | **pass=60 fail=0** |
| file 安全 | `powershell -File ai\file-class\validation\security.ps1` | 12/12 | 12/12 | **security: pass=12 fail=0** |
| file 批处理 | `cmd /c "doc\file\file-class\demo\test_file.bat nopause"` | 39/39 | 39/39 | **RESULT: PASS=39 FAIL=0** |
| file POSIX 编译 | `python -m ziglang c++ -target x86_64-linux-musl -std=c++11 -c -DWINDOWS_OS=0 -DLINUX_OS=1 -I ai/file-class/validation/stub -I src -I src/file -o %TEMP%\f.o src/file/file.cpp` | 编译通过（不运行） | 编译通过 | **exit=0（编译通过，未运行）** |
| code 编译 | `powershell -File ai\code-package\validation\build.ps1` | 0 warning | 0 warning / 0 error | **0 warning / 0 error** |
| code 生成表变体 | `powershell -File ai\code-package\validation\build_gen.ps1` | ok（P15 起） | ok（0 warning） | **ok（0 warning）** |
| code 行为 | `powershell -File ai\code-package\validation\smoke.ps1` | **22/22**（P0–P2） | **478/478** | **pass=478 fail=0** |
| 语言/DSA demo | 编译运行 `doc\coding-mastery\demo\trees_demo.cpp`（C++17，见 §3.3 #9） | 18/18 | 18/18 | **ALL PASS checks=18** |
| 静态检查 3 项 | `python ai\file-class\tools\file_action_check.py`；`python ai\file-class\tools\kb_check.py check`；`python ai\file-class\tools\command_catalog.py check` | errors=0 | errors=0 ×3 | **errors=0 ×3** |
| kdb↔SQL 单测 | `python ai\code-package\tools\test_kdb_sql_sync.py` | 7/7 | 7/7 | **Ran 7 tests ... OK（7/7）** |
| doc links | `python ai\code-package\tools\doc_links_check.py` | 34 files / 38 links（P27 首次） | files=94 links=248（P92）；本文加入后 95/308 | **files=95 links=308 broken=0** |
| action_diff | `python ai\code-package\tools\action_diff.py` | 16/16/16（P15 首次） | **19/19/19** | **actions=19 enum_bits=19 table_words=19** |
| capability | `python ai\code-package\tools\capability_check.py` | 17 条（P30 首次，14/1/2） | **29 条**（P92 时 26/0/3；P93 审计后 28/0/1） | **total=29 supported=28 partial=0 planned=1** |

> 起点口径：file 四套门禁、demo、静态检查、kdb 单测取 P12 记录（[17-final-regression.md](17-final-regression.md)）；
> code smoke 22 取 P0–P2（[07-code-package-implementation.md](07-code-package-implementation.md)）；
> action_diff 16 取 P15（[20-p15-b4-action-table.md](20-p15-b4-action-table.md)）；
> doc links 34/38 取 P27（[30-p27-doc-links.md](30-p27-doc-links.md)）；
> capability 17 条取 P30（[33-p30-capability-matrix.md](33-p30-capability-matrix.md)）。P0 尚无该门禁的记入“起点”。

**code smoke 增长曲线（P82→P92，十轮 +37）**：

```text
22（P0–P2） → … → 441（P82） → 445（P83） → 448 → 451 → 455 → 458
  → 462（P88） → 466 → 471 → 475 → 478（P92）
```

capability 23 条（P82）→ 29 条（P92，+6：`class-members` / `opt-trend` / `opt-flow` / `tree-flow` /
`sql-lint` / `sql-sim`）；action_diff P67 为 17/17/17、P73 起为 19/19/19；file 包自 P12 起 60/12/39 未变。

## 2. P83–P92 成果（十轮增量）

| 主题 | 轮次 | 成果（1–2 行） | 文档 |
| --- | --- | --- | --- |
| 类成员解析 | P83 | parser 支持类内声明式成员、构造/析构（初始化列表仅跳过）；tree 产出 `Constructor`/`Destructor` 节点，`tree_find --kind Constructor` 可命中。 | [80-p83-class-members.md](80-p83-class-members.md) |
| tree 全链路 / JSON | P84、P86、P88、P90、P91 | 库内查询模板 5 条（P84）；tree 语言增强 JS async 箭头/Go 分组 var（P86）；`tree_flow.py` 四步编排与 `tree_opt --json`（`tree_opt/1`，P88）；`tree_flow` 批量（P90）；`tree_batch_profile.py` 批量树统计落 `package_profile`（P91）。 | [81-p84-opt-trend.md](81-p84-opt-trend.md)、[83-p86-opt-flow.md](83-p86-opt-flow.md)、[85-p88-tree-flow.md](85-p88-tree-flow.md)、[87-p90-flow-batch.md](87-p90-flow-batch.md)、[88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md) |
| opt 全链路 | P84、P85、P86、P87、P89 | `opt_trend.py` 多快照趋势报告（P84）→ `opt` 第 6/7 参数 `--rules/--range`（优先级 CLI > 环境变量，P85）→ `tree_opt --rules` 透传（P86）→ `opt_flow.py` 一条命令 tree→opt→入库→趋势（P87）→ 批量模式（P89）。 | [81-p84-opt-trend.md](81-p84-opt-trend.md)、[82-p85-opt-cli.md](82-p85-opt-cli.md)、[83-p86-opt-flow.md](83-p86-opt-flow.md)、[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md)、[86-p89-batch-help.md](86-p89-batch-help.md) |
| 批量 | P89、P90、P91 | `opt_flow --batch-dir/--glob/--continue-on-error`（P89）；`tree_flow --batch-dir` 与 `opt_flow --json`（`opt_flow/1`，P90）；`tree_batch_profile` 批量统计入库（P91）。 | [86-p89-batch-help.md](86-p89-batch-help.md)、[87-p90-flow-batch.md](87-p90-flow-batch.md)、[88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md) |
| help | P89 | 数据驱动 help 由 8 主题增至 10 主题（新增 `opt-flow`/`tree-flow`），CLI 主题白名单 +2；`help_text_check=ok topics=10`（P74/P75 只读数据层沿用）。 | [86-p89-batch-help.md](86-p89-batch-help.md)、[71-p74-help-text.md](71-p74-help-text.md)、[72-p75-help-json.md](72-p75-help-json.md) |
| SQL 校验 / 模拟 | P91、P92 | `sql_lint.py` 离线结构校验（注释/切分/括号/CREATE/INSERT-VALUES 形状）；`sql_schema_check.py` 68 表列 ↔ 工具 `INSERT` 列（`tables=68 refs=91 skipped=0`）；`sqlite_sim.py` MySQL 子集 → SQLite 内存库执行（`rows=9`/`rows=1`、`tables=68`）；P93 审计把 `sql-lint`/`sql-sim` 升为 supported。 | [88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md)、[89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)、[capability.json](../../ai/code-package/validation/capability.json) |

> 每轮固定“五件套”：实现（C++/Python/SQL 数据）→ checker（离线静态校验）→ smoke 断言 →
> 文档（本目录编号篇）→ capability 条目；Lead 统一构建、回归、commit/push。

## 3. 门禁清单（供 Lead 逐项勾选）

### 3.1 file 包（5 项）

- [x] 1. `powershell -File ai\file-class\validation\build.ps1` → `[build] ok`（0 error / 0 warning）
- [x] 2. `powershell -File ai\file-class\validation\smoke.ps1` → `pass=60 fail=0`
- [x] 3. `powershell -File ai\file-class\validation\security.ps1` → `security: pass=12 fail=0`
- [x] 4. `cmd /c "doc\file\file-class\demo\test_file.bat nopause"` → `RESULT: PASS=39  FAIL=0`
- [x] 5. POSIX 分支编译（§1 表内命令）→ 退出 0，不运行

### 3.2 code 包构建与行为

- [x] 6. `powershell -File ai\code-package\validation\build.ps1` → `warnings=0 errors=0`
- [x] 7. `powershell -File ai\code-package\validation\build_gen.ps1` → 生成动作表变体编译通过（0 warning）
- [x] 8. `powershell -File ai\code-package\validation\smoke.ps1` → `code-cli: pass=478 fail=0`

### 3.3 语言能力 demo 与静态检查

- [x] 9. `python -m ziglang c++ -std=c++17 -O1 -o %TEMP%\trees_demo.exe doc\coding-mastery\demo\trees_demo.cpp` 后运行 → `ALL PASS checks=18`
- [x] 10. `python ai\file-class\tools\file_action_check.py` → `summary: errors=0`（72 动作 × enum/table/impl）
- [x] 11. `python ai\file-class\tools\kb_check.py check` → `errors=0 warnings=0`（300 条）
- [x] 12. `python ai\file-class\tools\command_catalog.py check` → `errors=0`（124 命令）
- [x] 13. `python ai\code-package\tools\test_kdb_sql_sync.py` → `Ran 7 tests ... OK`（7/7）

### 3.4 工具 checker 清单（全部只读，可逐条复跑）

| 勾选 | 工具 | 期望输出（P93 基线） |
| --- | --- | --- |
| [x] | [action_diff.py](../../ai/code-package/tools/action_diff.py) | `action_diff=ok actions=19 enum_bits=19 table_words=19` |
| [x] | [capability_check.py](../../ai/code-package/tools/capability_check.py) | `capability=ok total=29 supported=28 partial=0 planned=1` |
| [x] | [doc_links_check.py](../../ai/code-package/tools/doc_links_check.py) | `doc_links=ok files=95 links=308`（实测 broken=0） |
| [x] | [test_kdb_sql_sync.py](../../ai/code-package/tools/test_kdb_sql_sync.py) | `Ran 7 tests ... OK` |
| [x] | [tree_stats_check.py](../../ai/code-package/tools/tree_stats_check.py) | `tree_stats_check=ok view=tree_stats path_column=1 import_path=1` |
| [x] | [tree_query_sql_check.py](../../ai/code-package/tools/tree_query_sql_check.py) | `tree_query_sql_check=ok selects=5` |
| [x] | [opt_run_check.py](../../ai/code-package/tools/opt_run_check.py) | `opt_run_check=ok columns=13 import=1` |
| [x] | [opt_rules_check.py](../../ai/code-package/tools/opt_rules_check.py) | `opt_rules_check=ok rules=8 sql=code_v3_opt_rules.sql` |
| [x] | [tree_profile_check.py](../../ai/code-package/tools/tree_profile_check.py) | `tree_profile_check=ok columns=4 link=1` |
| [x] | [help_text_check.py](../../ai/code-package/tools/help_text_check.py) | `help_text_check=ok topics=10 sql=code_v3_help_text.sql kdb=help_text.kdb` |
| [x] | [lang_profile_check.py](../../ai/code-package/tools/lang_profile_check.py) | `lang_profile_check=ok langs=8 sql=code_v3_lang_profile.sql kdb=lang_profile.kdb` |
| [x] | [tree_languages_check.py](../../ai/code-package/tools/tree_languages_check.py) | `tree_languages_check=ok languages=8 sql=code_v3_tree_languages.sql kdb=lang_profile.kdb` |
| [x] | [preprocess_check.py](../../ai/code-package/tools/preprocess_check.py) | `preprocess_check=ok windows_only=2 linux_excluded=1 windows_included=1` |
| [x] | [sql_lint.py](../../ai/code-package/tools/sql_lint.py) | `sql_lint=ok files=11 statements=145 warnings=0` |
| [x] | [sql_schema_check.py](../../ai/code-package/tools/sql_schema_check.py) | `sql_schema_check=ok tables=68 refs=91 skipped=0` |
| [x] | [sqlite_sim.py](../../ai/code-package/tools/sqlite_sim.py) | 输入由 smoke 生成：`sqlite_sim=ok ... rows=9 tables=68` / `... rows=1 tables=68`（断言见 3.2 的 smoke） |
| [x] | [package_class_audit.py](../../ai/code-package/tools/package_class_audit.py) | 只读审计（非门禁）：`packages=100 files=6239 classes=3118 issues=2509`（历史缩进/TEST 宏，见 §4） |

> 说明：上述 checker 目前仍逐条运行，尚未收敛成单一 `tools_check` 脚本（P94 建议）；
> `sqlite_sim` 需要先生成输入 SQL，故以 smoke 内两条断言为准。P93 只读执行，不写仓库文件。
> 未列入的导出/编排工具（`opt_trend`/`opt_flow`/`tree_flow`/`tree_opt`/`tree_query`/`tree_import`/
> `opt_stats_import`/`tree_profile_link`/`tree_batch_profile` 等）由 smoke 断言覆盖，不单独作为静态门禁；
> `format_consistency.py` 需两个 `.kdb` 参数，smoke 内已使用（kdb→JSON→kdb→SQL 链路）。

## 4. 已知限制（如实保留）

| 限制 | 说明 | 依据 |
| --- | --- | --- |
| 无 MySQL 实例 | 所有 SQL（`code_v2`/`code_v3_*`、工具生成的 INSERT）只做离线生成、结构与列校验、SQLite 模拟；未在 MySQL 8 执行，字符集/排序规则/事务/锁/`ON DUPLICATE` 真实语义均未验证。 | [89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)、[88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md) |
| SQLite 方言简化 | `sqlite_sim` 只覆盖现有 DDL/DML 语法子集：`ENUM`→`TEXT`、去 `UNSIGNED`/`AUTO_INCREMENT`/`ENGINE`、`ON DUPLICATE`→`INSERT OR REPLACE`；SQLite 通过 ≠ MySQL 通过，双引号标识符还可能被当字符串。 | [89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md) |
| 批量子进程与临时产物 | `opt_flow`/`tree_flow`/`tree_batch_profile` 逐文件串行 spawn 子进程（无并发、每步超时 120s），SQL/JSON 默认落 `%TEMP%`、同名覆盖、不自动清理；多步靠解析子工具 stdout 文本契约为准，格式变化需同步脚本。 | [86-p89-batch-help.md](86-p89-batch-help.md)、[87-p90-flow-batch.md](87-p90-flow-batch.md) |
| help 主题白名单 | 数据驱动 help 已 10 主题，但 C++ 侧仍有主题白名单（`help tools` 未做）；新增主题要同步 C++ 白名单 + 数据 + checker 三处，未知主题只能在运行时以退出码 1 暴露。 | [86-p89-batch-help.md](86-p89-batch-help.md)、[88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md) |
| 类语法子集 | parser/tree 只覆盖内建类型类成员、构造/析构与初始化列表“跳过”；模板类、运算符重载、继承语义、类外定义、`= default/delete`、限定符不识别；tree 仍是词法级启发式。 | [80-p83-class-members.md](80-p83-class-members.md) |
| 优化器边界 | 8 条内置规则（常量折叠/恒等/if-while 化简/死代码），整数域；`--rules/--range` 位置固定（argv[6]/argv[7]），规则仍代码内置、不读 `opt_rule` 表，非法/重复选项校验有限。 | [82-p85-opt-cli.md](82-p85-opt-cli.md) |
| tree/opt 两套行号 | `tree_find` 行号来自 tree 扫描，`opt` 过滤 AST 行号；P76 只记节点起点、无 `end_line`，`--span` 仍需人工给，可能漏优化或越界。 | [85-p88-tree-flow.md](85-p88-tree-flow.md)、[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md) |
| capability 是标签匹配 | supported 依据 sample 文件存在 + smoke 标签字符串匹配；重命名 smoke 标签会静默失效，需 checker 复跑；当前 1 条 planned（`pointer-struct-class`）。 | [capability_check.py](../../ai/code-package/tools/capability_check.py) |
| 跨平台未回归 | POSIX 分支只保证编译、未在 Linux 运行；本机仅 Windows + Zig clang + Python 3.12 验证，脚本无平台分支但未跨平台复跑。 | [AGENTS.md](../../AGENTS.md) |
| 断言数/环境依赖 | smoke/批处理断言按当前样例与行数硬编码（如 `rows=9`/`rows=1`），改动样例或统计口径需同步 smoke；首次构建依赖 `ai/file-class/tools/deps/`（约 363 MB，不入库）。 | [AGENTS.md](../../AGENTS.md) |

## 5. 下一阶段路线（P94+）

1. **tree→SQL 查询端到端**：把 `code_v3_tree_query.sql` 的 5 条模板接成 CLI/Python 可执行查询
   （离线走 SQLite 内存库、真实环境走 MySQL），输出 JSON/报告，补齐“树入库 → 查询 → 优化候选”闭环。
2. **help 覆盖全工具**：补 `help tools` 数据主题（`tree_flow`/`opt_flow`/`tree_batch_profile`/`sql_lint`/
   `sql_schema_check`/`sqlite_sim`/`opt_trend` 等）；把 C++ 主题白名单改为“数据文件存在即接受”，
   新增主题不再改 C++。
3. **capability 收口**：P93 已把 `sql-lint`/`sql-sim` 升 supported 并全量复核 29 条（28/0/1）；
   后续把 `capability_check` 纳入统一门禁，并审计 smoke 标签稳定性；剩余 `pointer-struct-class` 视规划实施或明确搁置。
4. **opt 规则数据库驱动**：从 `opt_rule`/`opt_rules` 表读取启用规则（`enabled`）替代内置 `g_opt_rule_names`，
   `opt_run` 增加规则来源列（env/cli/db），规则集/行范围可脚本化对比。
5. **统一 `tools_check` 门禁**：把 §3.4 全部 checker（含 `doc_links_check`/`action_diff`/`capability_check`/
   `sql_lint`/`sql_schema_check`）收进一个只读脚本，smoke 只断言一次，失败直接定位到工具。
6. **可选增强**：批量并发（有界 `ThreadPoolExecutor`）、`tree_flow --json`、`sql_lint --json`、
   `sqlite_sim --dump`（保存内存库）、类生命周期计数进 `tree_stats`、真实 MySQL 实例一次性冒烟。

## 6. 版本（占位）

- 本文：`doc/code-database/90-p93-regression-12.md`（第十二轮回归；实测见 §1/§3）
- P93 已落地：capability 审计（capability-worker；`capability.json` 29 条 → 28 supported / 0 partial /
  1 planned，`sql-lint`/`sql-sim` 由 planned 升 supported），无 C++/CLI/parser/表结构改动
- 门禁：file 5 项 + code build/build_gen/smoke + demo 18 + 静态 3 + kdb 单测 7/7 + §3.4 工具 checker，
  实测见 §1/§3 勾选项（全部通过）
- commit：`Add twelfth full regression and P83-P92 summary`
- tag：`code-package-p93`
- 推送：GitHub 网络不稳，最多重试 3 次；失败保留本地 commit/tag，网络恢复后补推
- 备注：P93 是“只读回归 + 文档/capability 收口”轮；C++/CLI 语义零改动，478 断言与 file 60/12/39 应保持不变
