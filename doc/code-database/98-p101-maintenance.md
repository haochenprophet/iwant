# 98 P101：维护轮（清理、`tools_check --list` 断言与第十四轮回归）

> 前置：P100 里程碑总览 [97-p100-milestone.md](97-p100-milestone.md)、P99 动态发现
> [96-p99-tools-discovery.md](96-p99-tools-discovery.md)、P98 收尾
> [95-p98-archive-close.md](95-p98-archive-close.md)、第十二轮回归
> [90-p93-regression-12.md](90-p93-regression-12.md)、一页交付清单
> [39-p37-delivery-archive.md](39-p37-delivery-archive.md)、开发者入门
> [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)。
> 目的：P101 是**维护轮**——清理 P100 遗留（工作区根未跟踪文件 `X`、里程碑文档残留占位、
> README/归档口径漂移）、给 P99 的 `tools_check --list` 补 smoke 断言、跑第十四轮全量回归，
> 记录债务变化与 P102+ 路线。**不扩 CLI 语义，`src/` 与动作表零改动。**
> 结论：code 断言 **491 → 492**（+1 项 `tools check list`）；工具目录实测 **34 个 code 工具**
> （+ file 包 5 个 = **39**）；C++/parser/动作表/SQL 表结构零改动；file 门禁期望
> 60/12/39 零回归（实测由 Lead 填）。
> 数字分两类：doc-worker27 本机只读核对（2026-11-30，静态计数/文件核对，标注“本机”）
> 与 Lead 集成后填的 `<!-- LEAD: ... -->` 占位（§3 集中列出）。

## 1. 背景（P100 遗留）

### 1.1 工作区根未跟踪文件 `X`

- P100 收尾后仓库根多出一个未跟踪文件 `X`：104 字节、12 行、mtime 2026-11-30 21:41；
  内容是一段 C 样例（`int x = 5; int y = (x * 1); if (1) { x = (x + 0); } else { x = 9; } return x;`），
  与优化器常量折叠/恒等运算/if 常量的手工测试输入同型，不是仓库资产
  （`.gitignore` 未收录该名字，需人工清理）。
- 该文件无代码/文档引用（本机检索 `src/code` 无命中），属工具误产物风险高。
- 处理：cleanup-worker（task-80）核对后移除；正式结论：**已删除**（误产物，`opt`/`gen` 输出写入仓库根，104B C 片段，全仓无引用、无进程占用）。

### 1.2 里程碑文档残留占位

- [97-p100-milestone.md](97-p100-milestone.md) §4 的 coding demo 行仍为
  `<!-- LEAD: 待复跑 -->`（97:134），与同表期望 `ALL PASS checks=18` 不符；
  §2 标签行仍写 `code-package-p100` 待打（97:95）。
- P101 由 cleanup-worker 填 demo 行、Lead 确认标签状态；本文只记录待关闭项。

### 1.3 README 地图与归档口径连续性

- `doc/code-database/` 编号文档 **97 篇（01–97，无缺号，本机核对）**，本文为第 **98** 篇；
  [README.md](README.md) 地图 46–94 以一行概括、95/96/97 各有一行，编号覆盖连续。
- 但归档快照漂移：README 顶部仍写文档 `01`–`95`、工具 33 个、断言 491（README.md:2）；
  [39-p37-delivery-archive.md](39-p37-delivery-archive.md) 与
  [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) 的版本行仍为 P98/491 口径（39:3-5、
  DEVELOPER-GUIDE:3-5）。与实测（98 篇、39 工具、492 断言）不一致，属 P100 债务 #10
  “归档数字手工快照”。
- README 地图本轮**不改**（Lead 决定）：归档时补本文一行并同步 98/39/492。

## 2. P101 清理与新增

### 2.1 清理项

| 项 | P101 处理 | 证据/占位 |
| --- | --- | --- |
| 工作区根 `X`（未跟踪 C 样例） | 已移除（cleanup-worker，task-80） | **已删除（误产物，无引用）** |
| 97-p100 §4 coding demo 占位 | 回填 `ALL PASS checks=18` | **已回填（checks=18）** |
| 97-p100 §2 标签“待打” | 确认 `code-package-p100` 已打 | **已确认** |
| README/39/DEVELOPER-GUIDE 口径 | 归档时统一到 P101 口径 | **已同步（492/34/98/01–98）** |

### 2.2 新增 smoke 断言 `tools check list`

- P99 的 `--list` 只有功能、没有回归断言（[96-p99-tools-discovery.md](96-p99-tools-discovery.md)
  §2.4 契约、§4 仅手工实测）；P101 补一条机器可读断言（Lead），
  位置 [smoke.ps1:1235-1236](../../ai/code-package/validation/smoke.ps1)：

  ```powershell
  $toolsListOut = & python (Join-Path $repoRoot 'ai\code-package\tools\tools_check.py') --list 2>&1 | Out-String
  Check 'tools check list' ($LASTEXITCODE -eq 0 -and $toolsListOut -match 'tools_check_list=ok checkers=16' -and $toolsListOut -notmatch 'tools_check_list_item name=tools_check ')
  ```

- 断言口径：退出 0、汇总 `tools_check_list=ok checkers=16`、**不含门禁自身**
  （防 P99 修复前的子进程自执行递归回归）。
- 断言总数：smoke `Check` 调用 **492 处（本机静态计数）**，即 P100 491 + 1；
  实测：`code-cli: pass=492 fail=0`。

### 2.3 工具总数（口径修正）

- 本机目录计数：`ai/code-package/tools/*.py` **34 个** + `ai/file-class/tools/*.py` **5 个**
  = **39 个**；code 侧分类：`tools_check` 1 + `*_check.py` 12 + 非该命名的只读 checker 5
  （`action_diff`/`sql_lint`/`test_kdb_sql_sync`/`package_class_audit`/`mysql_smoke`）
  + 导入转换 7 + 链路批量 5 + 查询 2 + `sqlite_sim` 1 + `opt_rule_proto` 1 = 34。
- P100 文档记 **33/38**：P100 新增的 `opt_rule_proto.py` 列进了 P100 关联改动却没进 §3.2
  分类表（97 §3.2），总数少算 1。本轮按目录计数修正为 **34/39**；
  归档口径已确认：README/39/DEVELOPER-GUIDE/AGENTS/kb25 同步至 P101。
- 本轮不新增/删除工具；`tools_check` 动态发现仍 **16 项**（12 个 `*_check.py` + 4 个显式附加）。

### 2.4 C++ 零改动

- 本机 mtime 核对：`src/code/` 最新文件 2026-11-30 21:11:30（P100 集成前），
  `src/file/` 停在 2026-11-28；P101 无 C++、parser、动作表改动。
- 因此 `build.ps1`/`build_gen.ps1` 应沿用 P100 基线（0 error / 0 warning、`[build_gen] ok`），
  动作仍 19 条（`action_diff` 19/19/19）。

### 2.5 本机只读核对摘要（doc-worker27）

| 核对项 | 本机结果（只读） |
| --- | --- |
| code 工具 / file 工具 / 合计 | 34 / 5 / 39 |
| 编号文档 | 97 篇（01–97，无缺号）；本文为第 98 篇 |
| smoke `Check` 调用 | 492（P100 491 + P101 1） |
| `tools_check.py` 版本行数 | 418（P99 动态发现版，未改） |
| `doc_links_check.py` 基线（本文前 / 本文后） | `files=102 links=475` / `files=103 links=490`（均 `ok`） |
| `src/code/` 最新 mtime | 2026-11-30 21:11:30（P100 前） |
| `src/file/` 最新 mtime | 2026-11-28 |
| 工作区根 `X` | 撰写时已移除（删除前 104 字节 C 样例） |

## 3. 第十四轮回归证据（Lead 填）

> P99 为第十三轮维护回归；P100 里程碑轮只做单文件原型与文档，未记新轮次。
> P101 为 **第十四轮全量回归**。以下命令在仓库根执行，实测列由 Lead 集成后填。

```powershell
# code 引擎
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai\code-package\tools\tools_check.py
python ai\code-package\tools\tools_check.py --list
python ai\code-package\tools\action_diff.py
python ai\code-package\tools\opt_rule_proto.py --cli ai\code-package\validation\code_cli.exe --kdb ai\code-package\validation\knowledge\cpp.kdb
python ai\code-package\tools\capability_check.py
python ai\code-package\tools\doc_links_check.py
python ai\code-package\tools\test_kdb_sql_sync.py
# file 包 + 语言/DSA
powershell -File ai/file-class/validation/build.ps1
powershell -File ai/file-class/validation/smoke.ps1
powershell -File ai/file-class/validation/security.ps1
cmd /c "doc/file/file-class/demo/test_file.bat nopause"
python ai\file-class\tools\file_action_check.py
python ai\file-class\tools\kb_check.py check
python ai\file-class\tools\command_catalog.py check
# 另跑 trees_demo 与 POSIX 分支编译（见 AGENTS.md §5）
```

| 门禁/断言 | 期望（P101） | 实测/证据 |
| --- | --- | --- |
| code `build.ps1` / `build_gen.ps1` | 0 error / 0 warning；`[build_gen] ok` | **0/0；build_gen ok** |
| code `smoke.ps1` 全量 | 491 + 1 = **492**，`fail=0` | **pass=492 fail=0** |
| smoke `tools check list` | 退出 0、`tools_check_list=ok checkers=16`、无门禁自身 | **PASS** |
| `tools_check.py` | `tools_check=ok checkers=16 failed=0 skipped=0` | **实测 16/0/0** |
| `tools_check.py --list` | 16 项、退出 0 | **实测 16 项退出 0** |
| `action_diff.py` | `actions=19 enum_bits=19 table_words=19` | **19/19/19** |
| `opt_rule_proto.py` | `opt_rule_proto=ok rules=8 cli_ok=8` | **rules=8 cli_ok=8** |
| `capability_check.py` | `total=32 supported=31 partial=0 planned=1` | **32/31/0/1** |
| `doc_links_check.py` | 本文加入后链接不破坏 | 本机复跑：**`doc_links=ok files=103 links=490 broken=0`** |
| `test_kdb_sql_sync.py` | 7/7 OK | **Ran 7 tests OK** |
| 静态三件套 | `file_action_check` errors=0；`kb_check` 300 items errors=0；`command_catalog` 124 commands errors=0 | **errors=0 ×3** |
| file 四门禁 | build ok / smoke 60/60 / security 12/12 / bat 39/39 | **PASS（60/12/39）** |
| coding demo | `ALL PASS checks=18` | **ALL PASS checks=18** |
| POSIX 分支编译 | 退出 0（仅编译，不运行） | **exit=0** |
| `mysql_smoke.py` | 无客户端时 `skipped`、exit 0 | **skipped，exit 0** |
| 提交与打标 | 一行英文 commit ≤72 字符；tag 待定 | **commit `Add maintenance round and tools list check`；tag `code-package-p101`** |

## 4. 债务变化

**关闭项**

| 债务 | P101 处理 | 证据 |
| --- | --- | --- |
| P100 文档占位（97 §4 coding demo、§2 标签待打） | 回填 demo 实测值、确认标签 | **已关闭** |
| 工作区根未跟踪 `X` | 移除（§2.1） | **已删除** |
| P99 遗留：`tools_check --list` 有功能无 smoke 断言 | 新增 `tools check list`（smoke.ps1:1235-1236） | **smoke PASS（492/492）** |
| 工具总数口径漏记（33/38） | 修正为 34/39（§2.3） | **已同步** |

**保留项**

| 债务 | 状态 | 说明 |
| --- | --- | --- |
| MySQL 未真实执行 | 保留 | 无实例/凭据，`mysql_smoke` 走 skipped，capability `mysql-smoke` 仍 planned |
| 跨平台未回归 | 保留 | POSIX 分支仅编译；Python 工具只在 Windows + Python 3.12 跑过 |
| `opt_rule` DB 驱动未产品化 | 保留 | P100 的 `opt_rule_proto.py` 只是静态校验原型；C++ 仍用内置规则集，不读表/不回写 `opt_run` |
| SQLite 方言非等价、批量子进程、parser 子集、help 白名单、capability 弱判据等 | 保留 | 见 97 §5 第 2–12 条，P101 未动 |
| 归档数字手工快照 | 保留 | 本轮再次暴露 README `01`–`95`/33/491 漂移（§1.3） |
| 知识库/技能卡过期 | 保留 | [ai/kb/25](../../ai/kb/25-code-database-kb.md) 与 [SKILL.md](../../ai/skills/iwant-code-database/SKILL.md) 仍停在早期阶段 |

**新增债务**

| 债务 | 说明 |
| --- | --- |
| `tools check list` 断言把 `checkers=16` 写死 | P99 的 `tools check dynamic` 用宽松正则 `checkers=1[6-9]\|[2-9][0-9]`；新断言要求恰好 16，新增第 17 个 `*_check.py` 时须同步 smoke |

## 5. P102+ 路线

1. **每日回归脚本化（首要）**：把第十四轮门禁收成一个脚本/DSH 定时任务——code `build`/`build_gen`/`smoke`（492）
   + `tools_check`（16 项）+ file 四门禁 + coding demo + 静态三件套 + `mysql_smoke`（skipped 也算通过）；
   失败只留首错摘要，记录各 checker 耗时趋势。
2. **deadline 冻结**：沿用 P54/P56/P58 冻结审计做法，由 Lead 定 deadline；冻结后只做缺陷修复、
   文档同步与门禁复跑，并留全量证据（日期不写死在本轮）。
3. **跨平台编译尝试**：先在 Linux CI matrix 跑 POSIX 分支编译 + 全部 Python 工具（3.12），
   再补 file 包 POSIX 用例；Windows/Linux 数字分开记录。
4. **opt_rule 产品化（延续 P100 §6 第 3 条）**：8 条规则从 `opt_rule`/SQL 种子读取、执行结果回写
   `opt_run`，`opt_rules_check` 从静态校验扩成执行对照，`opt_trend` 做趋势。
5. **MySQL 真实环境**：CI 加 MySQL 8 service → `mysql_smoke=ok`，5 类查询 SQLite/MySQL 双跑对照，
   `mysql-smoke` planned → supported。
6. **归档自动化**：文档数/工具数/smoke 总数/capability 计数交给 checker 校验，替代
   README/39/DEVELOPER-GUIDE 手改快照（本轮漂移是直接证据）。
7. **知识回填**：`ai/kb/25`、`ai/kb/26`、技能卡更新到 P0–P101。
8. **可选增强**：`tools_check --json`/有界并行/单项耗时；capability 判据加强；
   `--list` 断言改为从 `tools_check_list=` 动态取数，避免新增 checker 时手工同步。

## 6. 版本（占位）

- 新增：`doc/code-database/98-p101-maintenance.md`（本文，doc-worker27，task-81）
- P101 关联改动（其他 worker/Lead）：
  - `smoke.ps1` 新增 1 项断言 `tools check list`（smoke.ps1:1235-1236；491 → 492，Lead）
  - 工作区根 `X` 清理 + 97-p100 占位回填（cleanup-worker，task-80）
  - README/39/DEVELOPER-GUIDE/AGENTS 归档口径同步（Lead）
- 不改：`src/`、parser、动作表、SQL 表结构、既有 checker 语义
- build：**0 error / 0 warning**
- commit：`Add maintenance round and tools list check`
- tag：`code-package-p101`
- 归档：**README 补 98 行、数字同步 492/34/98、01–98**

## 7. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| cleanup-worker | `X` 清理 + 97 占位（task-80） | 工作区根 `X`、[97-p100-milestone.md](97-p100-milestone.md) |
| doc-worker27 | 本文（task-81，只新增本文） | `doc/code-database/98-p101-maintenance.md` |
| Lead | smoke 1 项断言、第十四轮回归、归档、commit/push/打标 | `smoke.ps1`、构建门禁、git |

三路写域互不重叠：清理只删根文件并改 97 文档占位、本文只新增、Lead 只改 smoke 与归档；
集成后由 `smoke.ps1`（492）、`tools_check.py`（16 项）与 `doc_links_check.py` 统一校验。
