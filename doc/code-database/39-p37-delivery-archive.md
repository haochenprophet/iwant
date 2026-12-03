# 39 P37：交付归档与最终验收（后续维护更新至 P98）

> 时间：2026-11-30 15:02（Asia/Shanghai）；最后更新：2026-11-30 21:32（P98）　环境：Windows + Zig clang + Python 3.12
> 结论：**交付基线全绿；维护至 P177（http/ftp clone transport + 交付索引收口）后 code 638/638，file 60/12/39，双语言（C-like + Python）闭环。**
> 本文是 code 包阶段的"一页交付清单"；细节见同目录 `07`–`103`，P98 收尾见 [95-p98-archive-close.md](95-p98-archive-close.md)。

## 1. 一页总览

| 维度 | 内容 |
| --- | --- |
| 引擎 | `src/code/`：`Ccode` 命令对象 + 16 个 worker（知识/存储/词法/解析/语义/IR/生成/验证/观测/自举/修复/扫描/优化/tree）；`CcodeProc` 无 shell 进程；六阶段 trace |
| 前端 | C-like：知识/词法/Pratt 解析/两遍语义 + 指针/引用/自定义类类型最小声明（P97）；Python：缩进词法 + 块栈解析 + 符号/arity |
| 中端 | IR（`ir:` 行）；生成 C++（style A/B）与 Python；opt 规则链（常量折叠/if-while 简化/恒等/死代码）与 tree 局部优化；tree → JSON → `code_tree_node` SQL |
| 验证 | 语义门禁 → 外部编译（Zig clang / py_compile）→ 修复环 A/B 重试；SQL 离线结构/列一致性校验 + SQLite 内存模拟 |
| 自举 | B1（词→类）、B3（动作表生成）、B4（生成表编译变体 + 三方 diff） |
| 知识 | `.kdb` / JSON / SQL 三格式互转 + 往返一致性；离线工具 `kdb_sql_sync.py`；help 文本数据驱动（11 主题） |
| 质量 | **584 断言**、doc links、action_diff 19/19/19、capability matrix（35 条：35 supported / 0 partial / 0 planned）、file 包全量回归 |
| 工具 | `ai/code-package/tools/` **34 个** Python 工具：`tree_flow`/`opt_flow`/`tree_batch_profile`/`tree_sql_query`/`sql_lint`/`sql_schema_check`/`sqlite_sim`/`tools_check`/`mysql_smoke` 等（另 `ai/file-class/tools/` 5 个） |
| 文档 | `doc/code-database/01`–`99`（设计 + 实现日志 + 12 轮回归 + 手册 + 收尾归档） |
| 技能 | `ai/skills/iwant-code-database/SKILL.md`（P0–P35 状态；P36–P98 见本目录阶段文档） |

## 2. 版本与标签

| 标签 | 内容 |
| --- | --- |
| `file-class-baseline` | file 包改造前基线 |
| `code-package-start` / `code-package-p0-p2` | code 包起点、知识/词法/解析 |
| `code-package-p3` … `code-package-p97` | 逐阶段标签（95 个）：存储/语义/IR/生成/验证/trace/自举/修复/动作表/SQL/回归/优化器/tree/opt/help/类解析/指针 … |
| `code-package-p98` | 收尾归档与索引（P98 最终集成，`489/489`） |

## 3. 最终门禁（P98）

> P98 本轮只改 `ai/code-package/tools/tree_sql_query.py`（边界/覆盖）、`smoke.ps1` 2 项断言与文档；
> `src/`、动作表、parser、DDL 未改。以下 file 四门禁与静态检查为 P98 复跑；`build`/`build_gen`
> 沿用 P97 基线（本轮无 C++/动作表改动）。

| 门禁 | 实测 |
| --- | --- |
| file build / smoke / security / bat | ok / 60/60 / 12/12 / 39/39（P98 复跑） |
| code build | 0 warning / 0 error（P97 基线；P98 未改 C++，`build.log` `[build] ok` 21:14） |
| build_gen（生成动作表变体） | `[build_gen] ok`（P97 基线；P98 无动作表改动） |
| code smoke | **pass=489 fail=0**（P98 实测：P97 487 + `tree sql query name` / `tree sql query top` 2 项） |
| coding demo | `ALL PASS checks=18`（P98 复跑） |
| file_action_check / kb_check / command_catalog | errors=0 / errors=0 / errors=0（P98 复跑） |
| kdb↔SQL 单测 | `Ran 7 tests ... OK`（7/7；cpp.kdb `keywords=21 operators=14`） |
| doc links | `doc_links=ok files=100 links=400`（P98 实测，含本文与 95 收尾文档） |
| action_diff | `action_diff=ok actions=19 enum_bits=19 table_words=19` |
| capability | `capability=ok total=32 supported=31 partial=0 planned=1`（planned：`mysql-smoke`） |
| tools_check | `tools_check=ok checkers=15 failed=0 skipped=0` |
| mysql_smoke | `mysql_smoke=skipped reason=mysql client not found`（无客户端，exit 0） |
| tree SQL 5 类查询 | `kind`/`name`/`path`/`stats`/`top` 全通过（`name`/`top` 为 P98 新增 smoke 断言） |

## 4. P96–P98 增量（维护尾段）

| 轮次 | 增量 | 文档 |
| --- | --- | --- |
| P96 | 统一工具门禁 `tools_check`（15 项 checker）+ MySQL 冒烟 `mysql_smoke`（无实例时 skipped）；smoke 483 → 485 | [93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) |
| P97 | C-like parser 指针/引用与自定义类类型最小声明（`int*`、`Widget*`、函数参数、类内成员）；capability 30/0/2 → 31/0/1；smoke 485 → 487 | [94-p97-pointer-struct.md](94-p97-pointer-struct.md) |
| P98 | `tree_sql_query` 5 类查询（kind/name/path/stats/top）补齐覆盖与边界（416 → 439 行）；交付归档/索引收口；smoke 487 → 489 | [95-p98-archive-close.md](95-p98-archive-close.md) |

## 5. 测试增长曲线

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280 → 284 → 289 → 303
   → …（P42–P91 各维护轮）→ 478（P92）→ 485（P96）→ 487（P97）→ 489（P98）
```

## 6. 已知限制（如实保留）

| 限制 | 说明 |
| --- | --- |
| MySQL | 无本机实例：SQL 仅离线生成/解析/往返校验 + SQLite 模拟；`mysql_smoke` 只实测 skipped 分支，真实连接/建库/执行**需实测确认**；capability `mysql-smoke` 保持 planned |
| SQLite 模拟 | MySQL→SQLite 方言转换非等价（反引号/ENGINE/ENUM/ON DUPLICATE 等简化）；"SQLite 通过 ≠ MySQL 通过" |
| tree SQL 查询 | `tree_sql_query` 只查 `tree_import` 生成的 `code_tree_node` INSERT SQL；5 类查询已对照 `code_v3_tree_query.sql` 模板，但未在 MySQL 实跑 |
| C-like 子集 | 无 for-range/模板/异常/std 库；指针/引用仅语法识别，无类型/生命周期/继承语义；`Widget other;` 仅声明；`switch` 支持（Python 目标明确拒绝）；break/continue 无循环上下文检查 |
| Python 子集 | 行内 suite、多行括号已支持；类/异常/lambda/装饰器/f-string 未支持；无类型检查 |
| 作用域 | 无局部作用域/遮蔽；函数内变量进全局符号表 |
| do-while | Python 翻译中 continue 语义与 C++ 不完全等价 |
| 自举 | B1/B3/B4 可行性通过；默认动作表仍手写，未切换 |
| POSIX | 进程分支仅编译，未在 Linux 运行 |
| 工具门禁 | `capability_check` 仍是"sample 存在 + smoke 标签字符串匹配"；`tools_check` 清单硬编码 15 项；`mysql_smoke` 成功路径仅 mock 覆盖 |
| help | 数据驱动 11 主题，但 C++ 侧仍有主题白名单，新增主题需同步 C++/kdb/SQL/checker 多处 |

## 7. 复现步骤

```powershell
# 1) file 包
powershell -File ai\file-class\validation\build.ps1
powershell -File ai\file-class\validation\smoke.ps1
powershell -File ai\file-class\validation\security.ps1
cmd /c "doc\file\file-class\demo\test_file.bat nopause"

# 2) code 包
powershell -File ai\code-package\validation\build.ps1
powershell -File ai\code-package\validation\build_gen.ps1
powershell -File ai\code-package\validation\smoke.ps1

# 3) 工具链
python ai\code-package\tools\tools_check.py
python ai\code-package\tools\test_kdb_sql_sync.py
python ai\code-package\tools\doc_links_check.py
python ai\code-package\tools\action_diff.py
python ai\code-package\tools\capability_check.py
python ai\code-package\tools\mysql_smoke.py     # 无客户端时 skipped，exit 0

# 4) tree → SQL 查询（输入 SQL 由 smoke 或 tree/tree_import 生成）
python ai\code-package\tools\tree_sql_query.py --sql <code_tree_node.sql> --query top --limit 3
```

## 8. 后续（维护轮）

- P38–P98 已完成：行内 suite/多行括号/switch、第六–十二轮回归、gen style、tokenize 统计、优化器/死代码/规则文件、
  冻结审计、package profile、tree/tree_find/lang profile、help 数据驱动、opt/opt_flow/opt_trend、tree_flow、
  tree_batch_profile、sql_lint/sql_schema_check/sqlite_sim、tools_check/mysql_smoke、指针解析、SQL 查询执行、归档。
- P99+（维护期）：
  1. capability 逐条复核（sample/smoke 标签一致性；`mysql-smoke` 待真实环境）。
  2. opt_rule / 模板数据库驱动，替代 C++ 内 if 分支。
  3. MySQL 真实实例接入后 `mysql_smoke` 升 supported，CI 提供 MySQL 8 service。
  4. POSIX 实际运行回归；B4 默认切换需全量回归 + 人工审阅。
  5. 只做维护性修复与文档同步，不再扩 CLI 语义（P96/P97 建议）。
