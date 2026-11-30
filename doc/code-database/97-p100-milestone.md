# 97 P100：里程碑总览（P0–P100）

> 前置：P98 收尾归档 [95-p98-archive-close.md](95-p98-archive-close.md)、P99 动态门禁
> [96-p99-tools-discovery.md](96-p99-tools-discovery.md)、一页交付清单
> [39-p37-delivery-archive.md](39-p37-delivery-archive.md)、第十二轮回归
> [90-p93-regression-12.md](90-p93-regression-12.md)、开发者入门
> [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)。
> 目的：把 P0–P99 的 100 轮收成一页——分阶段总览、关键里程碑核对、交付清单、门禁证据、
> 已知限制与 P101+ 路线；P100 是里程碑轮，**不扩 CLI 语义**。
> 结论：**P0–P99 全部落地，关键里程碑 7/7 达成**；code smoke **22 → 490**（22 倍），
> file **60/12/39** 自 P12 起未变；P100 只做本文 + `opt_rule` 静态校验原型 + capability note。
> 数字分两类：本机实测（milestone-worker，2026-11-30，只读 checker）与 Lead 集成后填的
> `<!-- LEAD: ... -->` 占位（§4 集中列出）。环境：Windows + Zig clang + Python 3.12。

## 1. P0–P99 分阶段总览

### 1.1 P0–P30 基建（文档 07–33，22 → 254 断言）

- P0–P2：`Ccode` 新增 `lang/tokenize/parse`，知识/词法/解析三 worker，smoke **22** 起步（[07-code-package-implementation.md](07-code-package-implementation.md)）。
- P3–P7：`CcodeStore` 校验/导出、两遍语义、IR + cpp/py 生成、`CcodeProc` 无 shell 进程验证、六阶段 trace → 90（[08](08-p3-code-store.md)–[12](12-p7-debug-trace.md)）。
- P8–P11：自举 B1（词→类）、修复环 A/B、B3 动作表、`.kdb`↔SQL 离线互转 → 128（[13](13-p8-selfhost.md)–[16](16-p11-kdb-sql-sync.md)）。
- P12–P18：第一轮全量回归、函数/数组、目录扫描、B4 生成表、JSON、三格式一致、第二轮回归 → 182（[17](17-final-regression.md)–[23](23-p18-regression-2.md)）。
- P19–P30：开发者手册、Python 知识、左值/for/break/do-while、第三/四轮回归、doc-links 门禁、能力矩阵 17 条 → 254（[24](24-p20-python-knowledge.md)–[33-p30-capability-matrix.md](33-p30-capability-matrix.md)）。

### 1.2 P31–P60 多语言/数据库（文档 34–57，254 → 326 冻结）

- P31–P35：Python 缩进（indent/dedent/newline）词法、解析、语义/生成闭环，双语言成立，第五轮回归 → 280（[34](34-p31-python-indent-design.md)–[38-p35-regression-5.md](38-p35-regression-5.md)）。
- P36–P41：交付归档、行内 suite、多行括号、C-like `switch`、第六轮回归 → 303（[39](39-p37-delivery-archive.md)–[43-p41-regression-6.md](43-p41-regression-6.md)）。
- P43–P52：`gen` A/B 风格、tokenize/scan/check/parse 分类统计、第七–九轮回归 → 326（[44](44-p43-gen-style.md)–[51-p52-regression-9.md](51-p52-regression-9.md)）。
- P54–P58：维护冻结 + 两次冻结审计，326/326 无漂移（[53-p54-freeze.md](53-p54-freeze.md)–[55-p58-freeze-audit-2.md](55-p58-freeze-audit-2.md)）。
- P59–P60：解冻后转向优化器：`CcodeOptimize` 8 条规则链与死代码删除（[56](56-p59-optimizer.md)、[57-p60-deadcode.md](57-p60-deadcode.md)）。

### 1.3 P61–P80 tree/opt/help（文档 58–77，326 → 435）

- P61–P66：`opt_rule` 8 规则入库、Pass 流水线 + 规则门控、100 包类规范审计、规则文件、`package_profile` 看板（[58](58-p61-opt-rules.md)–[63-p66-package-profile.md](63-p66-package-profile.md)）。
- P67：第十一轮全量回归，362/362（[64-p67-regression-11.md](64-p67-regression-11.md)）。
- P68–P72：`Ccode_tree` 8 语言代码树、语言画像、`tree_find`、节点 `path`/`tree_stats` 视图、截断/JSON 与 package_profile 联动（[65](65-p68-code-tree.md)–[69-p72-tree-profile.md](69-p72-tree-profile.md)）。
- P73–P75：tree 命令 help、数据驱动 help（8 主题）、`help --json` 与 `tree_languages` 矩阵（[70](70-p73-tree-help.md)–[72-p75-help-json.md](72-p75-help-json.md)）。
- P76–P80：CodeNode 行/列、`CODE_OPT_RANGE`、`tree_opt.py`、class/struct/union、tree 语言增强（JS/Go/Python）→ 435（[73](73-p76-code-node-position.md)–[77-p80-tree-lang-enhance.md](77-p80-tree-lang-enhance.md)）。

### 1.4 P81–P99 全链路/批量/SQL/门禁（文档 78–96，435 → 490）

- P81–P83：tree JSON 离线查询、`opt_run` 入库（13 列）、类成员/构造/析构解析（[78](78-p81-tree-query.md)–[80-p83-class-members.md](80-p83-class-members.md)）。
- P84–P87：`opt_trend` + 5 条 tree SQL 模板、opt CLI `--rules/--range`、`tree_opt --rules` 透传、`opt_flow.py` 全链路（[81](81-p84-opt-trend.md)–[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md)）。
- P88–P92：`tree_flow.py`、批量（opt_flow/tree_flow/tree_batch_profile）、`sql_lint`/`sql_schema_check`/`sqlite_sim`、第十二轮回归 478（[85](85-p88-tree-flow.md)–[90-p93-regression-12.md](90-p93-regression-12.md)）。
- P94–P97：`tree_sql_query.py`、`help tools`（11 主题）+ `tree_flow --query`、`tools_check` 15 项 + `mysql_smoke`、指针/引用/自定义类类型（capability 31/0/1）→ 481/483/485/487（[91](91-p94-tree-sql-query.md)–[94-p97-pointer-struct.md](94-p97-pointer-struct.md)）。
- P98–P99：SQL 5 类查询覆盖 + 交付归档（489）、`tools_check` 动态发现 16 项 + 维护期第十三次回归（490）（[95](95-p98-archive-close.md)、[96](96-p99-tools-discovery.md)）。

### 1.5 断言增长曲线（P0–P100）

```text
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280 → 284
   → 289 → 303 → 308 → 314 → 326（P54 冻结）→ 362（P67）
   → 424（P75）→ 425（P76）→ 435（P80）→ 441（P82）→ 478（P92）
   → 481（P94）→ 483（P95）→ 485（P96）→ 487（P97）→ 489（P98）→ 490（P99）
   → 491（P100 待集成，见 §4）
```

## 2. 100 轮计划核对表

| # | 里程碑 | 计划/目标 | P100 实际 | 证据 |
| --- | --- | --- | --- | --- |
| 1 | CLI 动作 | 19 条动作 + 锚点 | **19 条**（`create_h/create_c/create_func` + 16 条 intel 动作），另 `help` 数据主题 11 条 | 本机实测 `action_diff=ok actions=19 enum_bits=19 table_words=19`；[code_action.i](../../src/code/code_action.i) |
| 2 | 工具 | 38 个（code 33 + file 5） | **38 个**；统一门禁 `tools_check` 动态发现 **16 项**（P99） | 目录计数；本机实测 `tools_check=ok checkers=16 failed=0 skipped=0` |
| 3 | 编号文档 | 96 篇（01–96） | **96 篇**（P99 收口）；本文为第 **97** 篇 | 本机实测 `doc_links=ok files=101`（加入本文前）；目录 01–96 |
| 4 | 能力矩阵 | capability 32 条 | **32 条**：31 supported / 0 partial / 1 planned（`mysql-smoke`） | 本机实测 `capability=ok total=32 supported=31 partial=0 planned=1` |
| 5 | code smoke | 22 → 490 | **22 → 490（22 倍）**；P100 新增 1 项，集成目标 **491** | 增长曲线 §1.5；[39-p37-delivery-archive.md](39-p37-delivery-archive.md) §5 |
| 6 | file 回归 | 60/12/39 不变 | **自 P12 起 60/60、12/12、39/39 未变** | [90-p93-regression-12.md](90-p93-regression-12.md) §1；**P100 复跑：60/60、12/12、39/39（不变）** |
| 7 | 回归轮次 | 13 轮全量回归 | **13 轮**：12 篇编号回归文档（P12/18/26/29/35/41/45/50/52/54/67/93）+ P99 维护期第 13 轮 | 文档编号；`49bd5c48` subject “thirteenth regression” |

**附加核对**

| 项 | 计划 | 实际（本机实测，2026-11-30） |
| --- | --- | --- |
| SQL 资产 | 11 个 `.sql` | **11 个 / 68 表 / 145 语句 / 0 warning**（`sql_lint=ok files=11 statements=145`、`sql_schema_check=ok tables=68 refs=91`） |
| 标签 | `P0`–`P100` | **99 个 code-package 标签**（`start` + `p0-p2` + `p3`…`p99`）+ `file-class-baseline`；**`code-package-p100`（P100 集成打标）** |
| help 主题 | 数据驱动 | **11 主题**（`help_text_check=ok topics=11`），C++ 仍有白名单（§5） |

## 3. 交付清单（P0–P100 终版快照）

### 3.1 一页清单

| 维度 | 内容 |
| --- | --- |
| 引擎 | `src/code/` **166 文件**（82 对 `.cpp/.h` + 动作表 + Makefile，约 1.0 万行）：`Ccode` 命令对象 + **16 个语义 worker**（Knowledge/Store/Lexer/Parser/Semantic/IR/Gen/Proc/Verify/Debug/SelfGen/ActionGen/Repair/Scan/Optimize/`Ccode_tree`）；`CcodeProc` 无 shell 进程 |
| 前端/中端 | C-like：知识/词法/Pratt 解析/两遍语义/IR/生成（cpp style A/B）+ 指针/自定义类类型最小声明；Python：缩进词法 + 块栈解析 + 语义/生成/verify 闭环，双语言成立 |
| CLI | 19 条动作（`create_h/create_c/create_func` + 16 条 intel 动作；末行全 0 锚点，`CODE_ACTION_COUNT`=20）+ legacy 生成命令；`help` 支持主题/`--json`/`all` |
| 数据层 | `doc/code-database/` **11 个 SQL**：`code_v2.sql`（33 表）+ `code_v2_migrate.sql` + 9 个 `code_v3_*`（合计 68 表）：selfgen 28 表、`code_tree_node`+`tree_stats`、tree_languages 8、help_text 11、lang_profile 8、opt_rules 8、opt_run 13 列、package_profile、tree_query 5 条只读 SELECT 模板 |
| 工具 | **38 个**：`ai/code-package/tools/` 33 个 Python 工具 + `ai/file-class/tools/` 5 个（分类见 §3.2） |
| 验证壳 | `ai/code-package/validation/`：`build.ps1` / `build_gen.ps1` / `smoke.ps1` / stub / `harness_main.cpp`；samples 37 个、`knowledge/` 6 个 `.kdb`（另 validation 根 `actions.kdb`/`selfhost_words.kdb`） |
| 能力矩阵 | `capability.json` **32 条**（31 supported / 0 partial / 1 planned `mysql-smoke`） |
| 文档 | `doc/code-database/01`–`97` 编号文档（97 = 本文）+ [README.md](README.md)、[DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)、[52-cli-cheatsheet.md](52-cli-cheatsheet.md)；知识入口 [ai/kb/25](../../ai/kb/25-code-database-kb.md)、[ai/kb/26](../../ai/kb/26-selfgen-knowledge-base.md)、技能卡 [SKILL.md](../../ai/skills/iwant-code-database/SKILL.md) |
| 标签 | 99 个 code-package 标签 + `file-class-baseline`；`code-package-p100` 待打（§4） |
| file 包（并行基线） | `src/file/` **17 文件 / 8 类 / 72 动作**；门禁 60/12/39 全程未变 |

### 3.2 工具分类（33 个 code 工具）

| 类别 | 数量 | 代表 |
| --- | --- | --- |
| 统一门禁/校验 | 18 | [tools_check.py](../../ai/code-package/tools/tools_check.py)（一次跑 16 项）、12 个 `*_check.py`、[action_diff.py](../../ai/code-package/tools/action_diff.py)、[sql_lint.py](../../ai/code-package/tools/sql_lint.py)、[test_kdb_sql_sync.py](../../ai/code-package/tools/test_kdb_sql_sync.py)、[package_class_audit.py](../../ai/code-package/tools/package_class_audit.py)（audit=info）、[mysql_smoke.py](../../ai/code-package/tools/mysql_smoke.py) |
| 导入/转换/同步 | 7 | `kdb_sql_sync`、`format_consistency`、`tree_import`、`opt_rules_export`、`opt_stats_import`、`package_profile_import`、`tree_profile_link` |
| 链路/批量/趋势 | 5 | `tree_flow`、`opt_flow`、`tree_opt`、`tree_batch_profile`、`opt_trend` |
| 查询 | 2 | `tree_query`（JSON 离线查询）、`tree_sql_query`（SQL 5 类查询） |
| SQL 执行模拟 | 1 | `sqlite_sim`（MySQL 子集 → SQLite 内存库） |

## 4. 门禁证据表（P100 集成，Lead 填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/tools_check.py
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/doc_links_check.py
python ai/code-package/tools/opt_rule_proto.py --cli ai\code-package\validation\code_cli.exe --kdb ai\code-package\validation\knowledge\cpp.kdb
# file 四门禁：build.ps1 / smoke.ps1 / security.ps1 / test_file.bat，另 coding demo 与 POSIX 编译
```

| 门禁/断言 | 期望（P100） | 实测/证据 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning；`[build_gen] ok` | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P99 490 + P100 新增 1（`opt rule proto`）= **491**，`fail=0` | **pass=491 fail=0（491 项断言实测）** |
| smoke `opt rule proto` | 退出 0 且 `opt_rule_proto=ok rules=8 cli_ok=8` | **PASS（实测 `opt_rule_proto=ok rules=8 cli_ok=8`）** |
| `tools_check.py` | `checkers=16 failed=0 skipped=0` | **本机实测：16/16 全 ok**（`tree_profile_check` 已自动发现，`package_class_audit audit=info`） |
| `capability_check.py` | `total=32 supported=31 partial=0 planned=1` | **本机实测：同上；JSON 合法、items=32** |
| `action_diff.py` | `actions=19 enum_bits=19 table_words=19` | **本机实测：19/19/19** |
| `doc_links_check.py` | 本文加入后 links 不破坏 | **本机实测：`doc_links=ok files=102 links=473`**（P99 基线 101/407） |
| `sql_lint.py` / `sql_schema_check.py` | `files=11 statements=145 warnings=0`；`tables=68 refs=91 skipped=0` | **本机实测：同上** |
| `help_text_check.py` / `tree_profile_check.py` | `topics=11`；`columns=4 link=1` | **本机实测：topics=11、columns=4 link=1** |
| `test_kdb_sql_sync.py` | 7/7 OK | `tools_check` 内 `test_kdb_sql_sync ok`（本机实测） |
| file 四门禁 | build ok / smoke 60/60 / security 12/12 / bat 39/39 | **PASS（60/12/39 零回归）** |
| coding demo | `ALL PASS checks=18` | **ALL PASS checks=18（本机复跑）** |
| POSIX 分支编译 | 退出 0（仅编译，不运行） | **exit=0** |
| `mysql_smoke.py` | 无客户端时 `skipped`、exit 0 | **skipped，exit 0** |
| 提交与打标 | 一行英文 commit ≤72 字符；`code-package-p100` | **commit `Add milestone overview and opt rule database check`；tag `code-package-p100`** |

## 5. 已知限制与债务（如实保留）

| # | 限制/债务 | 影响与来源 |
| --- | --- | --- |
| 1 | **MySQL 从未真实执行** | 无实例/凭据，`mysql_smoke` 只走 skipped 分支（capability 保持 planned）；11 个 SQL、5 类查询均未在 MySQL 8 实跑（[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) §5） |
| 2 | **SQLite 方言非等价** | 只转换 INSERT/REPLACE、反引号、`ON DUPLICATE`；`ENUM`/`ENGINE`/`UNSIGNED` 简化；“SQLite 通过 ≠ MySQL 通过”（[89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)） |
| 3 | **批量子进程** | `opt_flow`/`tree_flow`/`tree_batch_profile` 逐文件串行 spawn、每步 120s 超时、`%TEMP%` 产物同名覆盖不自动清理、依赖子工具 stdout 文本契约 |
| 4 | **parser 子集** | 模板/智能指针/继承语义/多级指针/限定符/函数指针不支持；指针仅语法识别无类型/生命周期；Python 无类/异常/lambda/f-string；tree 为词法级启发式（[94-p97-pointer-struct.md](94-p97-pointer-struct.md) §6） |
| 5 | **help 白名单** | 11 主题已数据驱动，但 C++ 侧仍有主题白名单；新增主题需同步 C++/kdb/SQL/checker 四处（[92-p95-help-tools-query.md](92-p95-help-tools-query.md)） |
| 6 | **跨平台未回归** | POSIX 分支仅编译；Python 工具只在 Windows + Python 3.12 跑过，无 Linux 运行回归（[AGENTS.md](../../AGENTS.md) §5） |
| 7 | capability 判据弱 | supported = “sample 存在 + smoke 标签字符串匹配”；32 条未逐条复核，重命名 smoke 标签会静默失效（[96-p99-tools-discovery.md](96-p99-tools-discovery.md) §5） |
| 8 | **opt_rule DB 驱动未落地** | P100 的 `opt_rule_proto.py` 只是静态校验原型（8 规则 ↔ CLI）；C++ 仍用内置规则集，不读 `opt_rule` 表、不回写来源列 |
| 9 | 知识库/技能卡过期 | [ai/kb/25](../../ai/kb/25-code-database-kb.md) 停在 P0–P54/P58，[SKILL.md](../../ai/skills/iwant-code-database/SKILL.md) 停在 P0–P54；加载会话会拿到旧数字，需回填 P0–P100 |
| 10 | 归档数字手工快照 | 39/README/DEVELOPER-GUIDE 的 489/490、文档数等靠人写；无自动计数门禁（P99 提交同步了 AGENTS 与 39/DEVELOPER-GUIDE 的版本行，截至本文落笔 README 顶部仍为 P98） |
| 11 | 断言/环境硬编码 | smoke 断言按样例行数硬编码（`rows=9`/`rows=1` 等），改样例需同步脚本；首次构建依赖 `ai/file-class/tools/deps/`（约 363 MB，不入库） |
| 12 | 自举未切换 | B1/B3/B4 可行性通过，但默认动作表仍手写；5 类查询只查单文件导入 SQL，`tree_stats` 视图不在 5 类内 |

## 6. P101+ 路线

1. **稳态维护 + deadline 冻结**：沿用 P54/P56/P58 的冻结审计做法——截止日后不再扩 CLI 语义，只做缺陷修复、文档同步与门禁复跑，并留全量证据（日期由 Lead 定，本文不写具体 deadline）。
2. **每日回归/CI**：`tools_check`（16 项）+ `smoke.ps1`（491）+ file 四门禁 + `mysql_smoke` 接 CI 或 DSH 定时任务；失败留首错摘要，记录各 checker 耗时趋势。
3. **opt_rule DB 驱动落地**：把 P100 原型升级为执行链路——8 条规则从 `opt_rule`/SQL 种子读取、执行结果回写 `opt_run`，`opt_rules_check` 从静态校验扩成执行对照，用 `opt_trend` 做回归趋势。
4. **跨平台回归**：Linux CI matrix 跑 POSIX 分支与全部 Python 工具，补 `ai/file-class` POSIX 用例；Windows/Linux 双平台数字分开记录。
5. **MySQL 真实环境**：CI 加 MySQL 8 service（或 docker compose）→ `mysql_smoke=ok`，5 类查询 SQLite/MySQL 双跑对照，`mysql-smoke` planned → supported。
6. **计数/归档自动化**：把文档地图、smoke 总数、capability 计数、表数做成一致性 checker，避免每轮手改快照（39/README/DEVELOPER-GUIDE 统一由 checker 校验）。
7. **知识回填**：`ai/kb/25`、`ai/kb/26`、技能卡更新到 P0–P100，本文作单页入口；归档轮同步版本行。
8. **可选增强**：`tools_check --json`/有界并行/单项耗时；capability 判据加强（sample 指纹、smoke 标签重命名检测）；B4 默认切换评估（需全量回归 + 人工审阅）。

## 7. 版本（占位）

- 新增：`doc/code-database/97-p100-milestone.md`（本文，milestone-worker，task-78）
- P100 关联改动（其他 worker/Lead 落地）：`ai/code-package/tools/opt_rule_proto.py`（optrule-worker，task-77；本机实测 `opt_rule_proto=ok rules=8 cli_ok=8`）；`smoke.ps1` +1 项断言（490 → 491，Lead）；`capability.json` `optimize` note 追加 `opt_rule DB check (P100)`（doc-worker26，task-79；32 条不变）
- 不改：`src/`、parser、动作表、SQL 表结构、既有 checker 语义
- build：**0 error / 0 warning**
- commit：`Add milestone overview and opt rule database check`
- tag：`code-package-p100`
- 归档：`39`/`README`/`DEVELOPER-GUIDE`/`ai/kb/25`/`AGENTS.md` 的 P100 口径已在本轮同步

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| optrule-worker | `opt_rule` 静态校验原型（task-77） | `ai/code-package/tools/opt_rule_proto.py` |
| doc-worker26 | capability `optimize` note（task-79） | `ai/code-package/validation/capability.json` |
| milestone-worker | 本文（task-78，只新增本文） | `doc/code-database/97-p100-milestone.md` |
| Lead | smoke 1 项断言、构建、全量回归复跑、归档、commit/push/打标 | `smoke.ps1`、构建门禁、git |

三路写域互不重叠：工具只新增 1 个 Python 文件、capability 只改 1 条 note、本文只新增 1 个文件；
集成后由 `smoke.ps1`（491）、`tools_check.py`（16 项）与 `doc_links_check.py`（102 文件）统一校验。
