# 96 P99：tools_check 动态发现 checker

> 前置：P96 统一工具门禁的固定 15 项清单与“工具清单硬编码”限制
> （[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) §2.1、§5）、P96 §6 第 4 条
> “目录自动发现（按命名约定）、把 `tree_profile_check` 纳入清单（15 → 16）”
> （[93-p96-tools-check-mysql.md:479-481](93-p96-tools-check-mysql.md)）、P98 收尾文档 §4 第 6 条
> “统一门禁清单硬编码”（[95-p98-archive-close.md:129](95-p98-archive-close.md)）与 §5 第 5 条
> “维护性修复 + 归档自动化”（[95-p98-archive-close.md:148](95-p98-archive-close.md)）。
> 本轮只改 `ai/code-package/tools/tools_check.py`（toolsdiscover-worker，task-75）、
> `capability.json` 的 `tools-check` note（doc-worker25，task-76）与本文；smoke 新增 1 项断言
> `tools check dynamic`（`smoke.ps1:1216`，Lead），489 → 490。不改 `src/`、parser、动作表、
> SQL 表结构、既有 checker 语义。
> 数字分两类：doc-worker25 本机实测（2026-11-30，标注“实测”）与 Lead 集成后填的
> `<!-- LEAD: ... -->` 占位（§4 集中列出）。

## 1. 背景

### 1.1 P96 门禁是 15 项固定清单

- P96 的 `tools_check.py`（309 行基线）把 checker 写成模块常量 `CHECKERS`
  （`tools_check.py:59-75`）：固定 15 项、顺序写死，新增 checker 必须改脚本。
- 15 项 = 11 个 `*_check.py` + 4 个非该命名的脚本（`action_diff.py`、`sql_lint.py`、
  `package_class_audit.py`、`test_kdb_sql_sync.py`）；清单、三态、skip/timeout 语义见
  [93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) §2.1。
- P93 §3.4 的 17 项只读 checker 中，`tree_profile_check.py` **不在** P96 清单里
  （15 = 17 − 2，另一个 `sqlite_sim.py` 需要先生成输入 SQL）；它只在 smoke 单独断言
  （`smoke.ps1:960`，实测 `tree_profile_check=ok columns=4 link=1`）。

### 1.2 “新增 checker 要改三处”

- 现状：新增一个 checker，要同时改 `tools_check.py` 清单、`smoke.ps1` 断言与阶段文档；
  遗漏时门禁与工具目录静默漂移（`tree_profile_check` 就是先例）。
- P98 §4 第 6 条仍把“`tools_check` 固定 15 项，未纳入 `tree_profile_check`；无 `--json`、
  无并行、无单项耗时”列为已知限制（[95-p98-archive-close.md:129](95-p98-archive-close.md)）。
- P96 §6 第 4 条已把“目录自动发现（按命名约定）、有界并行、把 `tree_profile_check`
  纳入清单（15 → 16）”写入路线（[93-p96-tools-check-mysql.md:479-481](93-p96-tools-check-mysql.md)）。

### 1.3 目标

1. 按命名约定**动态发现** checker，新增 checker 不再改门禁脚本。
2. `tree_profile_check` 自动纳入 → 门禁 15 → **16** 项。
3. 逐项输出与汇总契约**完全不变**（smoke 既有断言继续匹配）。
4. 提供 `--list` 查看发现结果，便于测试、文档与排障。
5. 只读：不写仓库文件、不碰共享 `code_cli.exe`。

## 2. 设计

### 2.1 动态发现规则

- 扫描 `--tools-dir`（默认本脚本所在目录）顶层的 `*_check.py`，按**文件名升序**纳入；
  门禁名单由目录内容决定，不再是手写常量。
- **排除自身**：`tools_check.py` 也以 `_check.py` 结尾，必须从发现集剔除——
  实现按**文件名 + 真实路径**双重判断（`discover_checkers()` 内 `gate_names` / `gate_real`），
  改名、复制或符号链接的门禁副本也不会被调度；否则门禁会子进程递归调用自己。
- **排除名单**：`EXCLUDED_SCRIPTS` 显式列出 16 个编排/导入/查询工具 + 门禁自身
  （`*_check.py` 模式本身已排除前 16 个，名单用于防止将来改名后误入）；将来某个
  `*_check.py` 若需要外部输入/写库，加入名单即可，不必改扫描逻辑。
- **审计例外不变**：`package_class_audit` 仍以 `audit=info` 报告（非硬门禁）；
  审计标记按名字匹配，不再依赖清单位置。

### 2.2 显式附加项（非 `*_check.py`）

- 4 个 P96 既有脚本不匹配 `*_check.py`，通过**显式附加清单**保持纳入：
  `action_diff.py`（动作表/枚举/dispatch 三方一致）、`sql_lint.py`（SQL 离线结构）、
  `package_class_audit.py`（100 包审计，`audit=info`）、`test_kdb_sql_sync.py`
  （kdb↔SQL 单测）。附加清单本身按文件名排序（`action_diff` → `package_class_audit` →
  `sql_lint` → `test_kdb_sql_sync`），接在发现项之后执行。
- `preprocess_check` 的前置依赖探测保持不变：缺 ziglang（`ai/file-class/tools/deps/`
  不入库）时该项 `skip ... reason=prerequisite ...`，不计失败；
  单个 checker 的额外选项按**脚本文件名**键控（本项 `requires=ziglang`、
  `package_class_audit.py` 的 `audit=True`），与清单位置解耦。
- 其余编排/导出工具（`sqlite_sim`、`tree_flow`、`opt_flow`、`tree_opt`、`tree_import`、
  `tree_batch_profile`、`format_consistency`、`mysql_smoke` 等）需要输入、写文件或启动子进程，
  仍由 smoke 覆盖，不纳入静态门禁（与 P96 一致）。`EXCLUDED_SCRIPTS` 显式列出 16 个这类
  脚本（另含门禁自身）作为边界文档；`*_check.py` 模式本身已排除它们，
  排除名单用于防止将来改名后误入。

### 2.3 执行顺序与输出契约不变

- 顺序：发现项（按文件名升序）→ 附加项（按文件名升序）。
- 逐项行保持 `tools_check_item name=<name> ok|fail|skip exit=<n>`；汇总行保持
  `tools_check=ok checkers=<N> failed=0 skipped=<K>` / `tools_check=fail ...`，退出码 0/1 不变。
- `checkers=` 仍只数实际执行项（ok + fail），`skipped=` 单独计数；`--skip`/`--timeout`/
  `--verbose` 语义不变；`--skip` 未知名仍只在 stderr 打 `tools_check_warn`，不影响退出码。
- `--skip` 的名字集合改为与**发现结果**比对；逗号分隔、可重复、`.py` 后缀容错保持。
- 三态优先级不变：`--skip` → 前置依赖缺失 → 脚本缺失（fail）→ 运行（ok/fail/超时）。

### 2.4 `--list`

- 新增 `--list`：打印本次发现的 checker 清单后退出 0，**不执行**任何 checker；
  用于测试、文档与排障（P96 §6 第 4 条）。
- 每项一行 `tools_check_list_item name=<name> script=<file>`，并附加可选标记
  `audit=info` / `requires=ziglang` / `missing=1`（脚本不存在时）；末尾
  `tools_check_list=ok checkers=<N>`。`--list` 在 `--skip` 解析之前返回，
  因此 `--skip` 不影响列表内容，也不打 unknown-name 警告。
- `--list` 不改变默认运行输出。

### 2.5 capability：条目数不变

- `tools-check` 仍 supported，sample（`../../../ai/code-package/tools/tools_check.py`）与
  smoke 标签（`tools check ok`）不变；note 追加 `; dynamic discovery (P99)`。
- 条目数 32 不变，实测 `capability=ok total=32 supported=31 partial=0 planned=1`。

### 2.6 内部结构（P99 落地版本，418 行）

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `tools_check.py:3-61` | 模块 docstring | “动态发现 + 显式附加 + 排除名单 + `--list`”契约 |
| `tools_check.py:79-84` | `EXTRA_CHECKERS` | 4 个非 `*_check.py` 的只读 checker，按文件名排序 |
| `tools_check.py:90-108` | `EXCLUDED_SCRIPTS` | 16 个编排/导入/查询工具 + 门禁自身，显式边界（模式已排除，防改名） |
| `tools_check.py:113-116` | `CHECKER_OPTIONS` | 按脚本文件名键控：`preprocess_check` 的 ziglang 前置、`package_class_audit` 的 `audit=info` |
| `tools_check.py:195-236` | `discover_checkers()` | 先按文件名排序 `*_check.py`，再按文件名排序附加项；去重后生成 plan |
| `tools_check.py:204-225` | 自包含排除 | `gate_names`（文件名）+ `gate_real`（真实路径）双重判断，防改名/复制/符号链接 |
| `tools_check.py:239-250` | `_print_checker_list()` | `--list` 输出（`audit=info`/`requires=`/`missing=1` 标记） |
| `tools_check.py:334-338` | `--list` 参数 | 解析 `--list` |
| `tools_check.py:354-357` | `--list` 分发 | 打印 plan、退出 0、不执行 checker（在 `--skip` 解析之前） |
| `tools_check.py:365-414` | 主循环与汇总（沿用 P96 契约） | 三态优先级、`checkers=` 只数执行项、退出 0/1 |
| `smoke.ps1:1216` | 新增断言 `tools check dynamic` | 要求 `tree_profile_check ok` 且 `checkers=16` |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`§3.1–§3.4` 为 doc-worker25 本机实测
（2026-11-30，修复自包含后版本），§4 中 `build`/`smoke`/file 门禁的集成数字由 Lead 填写
（`<!-- LEAD: ... -->`）。

### 3.1 默认运行（smoke `tools check ok` 同款）

```powershell
python ai\code-package\tools\tools_check.py
```

期望：16 项逐项 `ok`（`package_class_audit` 带 `audit=info`；有 ziglang 时
`preprocess_check` ok，没有则 skip），汇总：

```text
tools_check=ok checkers=16 failed=0 skipped=0
```

实测（doc-worker25，2026-11-30）：16 个 `tools_check_item ... ok exit=0`（含
`tree_profile_check`），退出 0。

### 3.2 `--list`

```powershell
python ai\code-package\tools\tools_check.py --list
```

打印发现的 checker 清单后退出 0，不执行任何 checker；每项一行
`tools_check_list_item name=<name> script=<file>`，可选标记 `audit=info` / `requires=ziglang` /
`missing=1`，末尾 `tools_check_list=ok checkers=<N>`。实测（doc-worker25，2026-11-30）：
发现项按文件名升序（`capability_check` … `tree_stats_check`），随后是 4 个附加项
（`action_diff` → `package_class_audit` → `sql_lint` → `test_kdb_sql_sync`），共 16 项；
`tree_profile_check` 已自动纳入，门禁自身不在列表内：

```text
tools_check_list_item name=capability_check script=capability_check.py
...
tools_check_list_item name=preprocess_check script=preprocess_check.py requires=ziglang
...
tools_check_list_item name=tree_profile_check script=tree_profile_check.py
...
tools_check_list_item name=package_class_audit script=package_class_audit.py audit=info
...
tools_check_list=ok checkers=16
```

`--list` 在 `--skip` 解析之前返回，`--skip` 不影响列表，也不打 unknown-name 警告。

### 3.3 `--skip`

```powershell
python ai\code-package\tools\tools_check.py --skip sql_lint,preprocess_check
# → tools_check=ok checkers=14 failed=0 skipped=2（实测）
```

`checkers=` 只数实际执行项，跳过的 2 项单独进 `skipped=`，退出仍 0。实测
（doc-worker25，2026-11-30）：`tools_check=ok checkers=14 failed=0 skipped=2`，退出 0。

### 3.4 失败演练

```powershell
# 临时工具目录：一个假 checker（exit 1）+ 4 个附加项缺失
python ai\code-package\tools\tools_check.py --tools-dir $env:TEMP\p99_fake
# → 逐行 fail，汇总 tools_check=fail checkers=5 failed=5，退出 1
```

实测（doc-worker25，2026-11-30，临时目录内放 `fake_check.py` 打印
`fake_check_error: boom` 并退出 1，跑完已清理）：

```text
tools_check_item name=fake_check fail exit=1 error=fake_check_error: boom
tools_check_item name=action_diff fail exit=-1 error=missing checker script: ...\action_diff.py
tools_check_item name=package_class_audit fail exit=-1 error=missing checker script: ...
tools_check_item name=sql_lint fail exit=-1 error=missing checker script: ...
tools_check_item name=test_kdb_sql_sync fail exit=-1 error=missing checker script: ...
tools_check=fail checkers=5 failed=5
```

smoke 中的机器可读断言（`smoke.ps1:1215-1216`）：

```powershell
Check 'tools check ok' ($LASTEXITCODE -eq 0 -and $toolsCheckOut -match 'tools_check=ok checkers=') $toolsCheckOut
Check 'tools check dynamic' ($toolsCheckOut -match 'tools_check_item name=tree_profile_check ok' -and
  $toolsCheckOut -match 'checkers=1[6-9]|checkers=[2-9][0-9]') $toolsCheckOut
```

## 4. 验证（doc-worker25 实测 + Lead 集成占位）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai\code-package\tools\tools_check.py
python ai\code-package\tools\tools_check.py --list
python ai\code-package\tools\capability_check.py
python ai\code-package\tools\doc_links_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（P99 未改 C++/动作表，沿用 P98 基线） | **0/0；build_gen 未涉及** |
| `smoke.ps1` 全量 | P98 489 + P99 新增 1 = **490**，`fail=0` | **pass=490 fail=0** |
| smoke `tools check ok`（`smoke.ps1:1215`） | 退出 0 且输出含 `tools_check=ok checkers=` | **PASS** |
| smoke `tools check dynamic`（`smoke.ps1:1216`） | 含 `tools_check_item name=tree_profile_check ok`，`checkers=16` | **PASS** |
| `tools_check.py` | `tools_check=ok checkers=16 failed=0 skipped=0` | **实测（doc-worker25）：16/16，`tree_profile_check ok`、`package_class_audit audit=info`** |
| `tools_check.py --list` | 16 个 checker 名、退出 0 | **实测（doc-worker25）：`tools_check_list=ok checkers=16`，无门禁自身** |
| `--skip sql_lint,preprocess_check` | `checkers=14 failed=0 skipped=2`、退出 0 | **实测（doc-worker25）：`tools_check=ok checkers=14 failed=0 skipped=2`** |
| 临时目录失败演练 | 汇总 `tools_check=fail`、退出 1 | **实测（doc-worker25）：`tools_check=fail checkers=5 failed=5`，退出 1** |
| `tree_profile_check.py`（单独） | `tree_profile_check=ok columns=4 link=1`、退出 0 | **实测（doc-worker25）：`tree_profile_check=ok columns=4 link=1`** |
| `capability_check.py` | `total=32 supported=31 partial=0 planned=1` | **实测（doc-worker25）：`capability=ok total=32 supported=31 partial=0 planned=1`** |
| `json.load(capability.json)` | JSON 合法、items=32 | **实测（doc-worker25）：`json=ok items=32`** |
| `doc_links_check.py` | 本文加入后相对链接不破坏 | **实测（doc-worker25）：`doc_links=ok files=101 links=407`** |
| file 四门禁 / coding demo | 零回归（P96 后基线 60/12/39、checks=18） | **PASS（60/12/39、checks=18）** |

> **口径注记（doc-worker25，2026-11-30）**：集成前 doc-worker25 实测发现，21:26 落地的
> 动态发现版本未排除门禁自身——`--list` 为 17 项且含 `name=tools_check`，整跑会子进程
> 递归调用自身。toolsdiscover-worker 已修复（按文件名 + 真实路径双重排除，`tools_check.py`
> 现为 418 行）；上表为本机修复后实测，`tree_profile_check` 已被自动发现并进入门禁。

> 说明：P99 只改 Python 只读工具与 capability note，不改 `src/`、parser、动作表、表结构或
> 既有 checker 语义，因此 file 门禁与 code smoke 行为应零回归；`build`/`smoke` 的集成数字由
> Lead 填实测。

## 5. 限制（如实）

- **同目录约定**：只扫描 `--tools-dir` 顶层，不递归子目录；checker 放到别的目录不会被发现，
  必须用 `--tools-dir` 指过去。
- **按文件名排序**：执行顺序由文件名决定，没有语义优先级（快/慢、依赖先后都不体现）；
  `sql_schema_check` 在发现项中段、最慢的 `test_kdb_sql_sync` 在附加项末尾，仍全部串行，
  总耗时仍是各项之和。
- **非 checker 命名工具不自动纳入**：`action_diff`/`sql_lint`/`package_class_audit`/
  `test_kdb_sql_sync` 靠显式附加清单；新工具若命名不是 `*_check.py`，仍要改脚本里的附加清单
  （比 P96 少改，但不是零维护）。
- **`*_check.py` 命名即纳入**：任何以 `_check.py` 结尾的脚本都会被当门禁执行；需要输入/写库的
  脚本若这样命名，必须进排除名单，否则会产生 fail/skip 噪声。
- **发现不等于判据正确**：退出 0 只说明 checker 自己认为通过；`capability_check` 的
  “sample 文件存在 + smoke 标签字符串匹配”弱判据、`package_class_audit` 只报告不拦截等问题
  仍在（P93/P96/P98 限制）。
- **仍无 `--json`/并行/单项耗时**：P96 §6 第 4 条本轮只落地自动发现与 `--list`（15 → 16）；
  结构化输出（`tools_check/1`）、有界并行、耗时统计未做。
- **`--list` 语义有限**：只列发现计划（名字/脚本/audit/requires/missing），不显示 checker 的
  判据、捕获输出或耗时；`missing=1` 只表示脚本文件不存在。
- **只 Windows + Python 3.12 验证**：沿用 P96 平台限制；脚本无平台分支，理论上 POSIX 一致，
  但未在 Linux 回归。
- **门禁数字随目录变化**：`checkers=` 不再是固定值，以后新增 `*_check.py` 会自动变大；
  smoke 断言 `checkers=1[6-9]|[2-9][0-9]` 上限宽松，长期可能失去精确性。

## 6. 下一轮建议（P100）

1. **P100 里程碑总览**：P0–P100 一页汇总（工具数、文档数、断言数、SQL/表数、capability 计数、
   标签表、已知限制），并把计数（文档地图、smoke 总数、capability 条数）做成 checker，
   避免每轮手改（P98 §5 第 5 条）。
2. **每日回归**：把 `tools_check.py`（16 项）、`smoke.ps1`、file 四门禁与 `mysql_smoke` 接成
   CI 每日/每次提交回归（GitHub Actions service 或本地 DSH 定时任务）；失败只留首错摘要，
   并记录各 checker 耗时趋势。
3. **opt_rule DB 驱动**：P98 §5 第 3 条——8 条 `opt_rule` 从 kdb/SQL 种子接到优化 pipeline
   （规则从 DB 读取、执行结果回写 `opt_run`），`opt_rules_check` 从静态校验扩成执行对照，
   用 `opt_trend` 做回归趋势。
4. **tools_check 增强**（P96 §6 第 4 条剩余）：`--json`（schema `tools_check/1`，含 per-item
   exit/耗时/reason）、有界并行（`ThreadPoolExecutor`）、单项耗时。
5. **capability 判据加强**：P98 §4 第 5 条——smoke 标签重命名检测、sample 内容指纹、32 条全量
   复核（重点 `mysql-smoke` 等真实 MySQL 8 环境）。
6. **跨平台回归**：Linux 跑 POSIX 分支与全部 Python 工具，建立 Windows/Linux CI matrix。

## 7. 版本（占位）

- 修改：`ai/code-package/tools/tools_check.py`（toolsdiscover-worker，task-75；309 → **418** 行：
  `*_check.py` 动态发现、按文件名 + 真实路径排除门禁自身、显式附加 4 项、
  `EXCLUDED_SCRIPTS`、`--list`；输出契约不变；本机实测
  `tools_check=ok checkers=16 failed=0 skipped=0`、`--list` 16 项、`--skip` 14/0/2、
  临时目录失败演练 exit 1）
- 修改：`ai/code-package/validation/smoke.ps1`（Lead；新增 1 项断言 `tools check dynamic`，
  `smoke.ps1:1216`；489 → **490**，实测脚本内断言总数 490）
- 修改：`ai/code-package/validation/capability.json`（doc-worker25；`tools-check` note 追加
  `; dynamic discovery (P99)`，条目数仍 32；实测
  `capability=ok total=32 supported=31 partial=0 planned=1`、`json=ok items=32`）
- 新增：`doc/code-database/96-p99-tools-discovery.md`（本文，doc-worker25，task-76）
- 不改：`src/`、parser、动作表、SQL 表结构、既有 checker 语义、其他文档
- build：**0 error / 0 warning**
- commit：`Add dynamic checker discovery to tools_check`（一行英文 ≤72 字符）
- tag：`code-package-p99`
- 归档：`39-p37-delivery-archive.md`、`README.md`、`DEVELOPER-GUIDE.md`、`ai/kb/25`、
  `AGENTS.md` 同步 P99 口径由 Lead/后续轮执行（本轮范围外）

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| toolsdiscover-worker | `tools_check.py` 动态发现 + `--list`（task-75） | `ai/code-package/tools/tools_check.py` |
| doc-worker25 | 本文 + capability `tools-check` note（task-76） | `doc/code-database/96-p99-tools-discovery.md`、`capability.json` |
| Lead | smoke 1 项断言、构建、回归、归档、commit/push/打标 | `smoke.ps1`、构建门禁、git |

三路写域互不重叠：工具只改 1 个 Python 文件、文档只新增本文、capability 只改 1 条 note；
集成后由 `tools_check.py`（16 项）与 `smoke.ps1`（490）统一校验。
