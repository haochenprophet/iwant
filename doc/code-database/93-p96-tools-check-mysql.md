# 93 P96：tools_check 统一工具门禁 + mysql_smoke MySQL 冒烟

> 前置：P93 §3.4 工具 checker 清单与“尚未收敛成单一 `tools_check` 脚本”说明
> （[90-p93-regression-12.md:86-112](90-p93-regression-12.md)）、P93 §5 第 5 条统一门禁
> （[90-p93-regression-12.md:140-141](90-p93-regression-12.md)）、P92 的 SQLite 离线模拟与
> “SQLite 通过不代表 MySQL 通过”（[89-p92-sql-schema-sqlite.md:357-361](89-p92-sql-schema-sqlite.md)）、
> P94 §6 第 3/5 条（[91-p94-tree-sql-query.md:377-385](91-p94-tree-sql-query.md)）、
> P95 §6 第 1/2/3 条（[92-p95-help-tools-query.md:444-453](92-p95-help-tools-query.md)）。
> 本轮新增两个只读工具：`tools_check.py`（把 P93 §3.4 的 checker 收成一次门禁）与
> `mysql_smoke.py`（有客户端才真连，缺客户端/连不上都显式 skipped 且退出 0），不改
> C++/CLI/parser/动作表/表结构/既有工具语义。实现：toolscheck-worker（task-67）、
> mysqlsmoke-worker（task-68）；文档与 capability：doc-worker22（task-69）；smoke 2 项断言
> （`smoke.ps1:1214-1217`）、构建、回归与提交由 Lead 集成（实测数字见 §4）。
> §2 行号为 P96 落地版本基线（`tools_check.py` 309 行、`mysql_smoke.py` 495 行）；§3 为
> doc-worker22 本机实测，`smoke.ps1`/`build` 的集成数字保留 `<!-- LEAD: ... -->` 占位。

## 1. 背景

### 1.1 checker 已 17 项，但只能逐条跑

- P93 §3.4 把 17 个只读 checker 列成一张可逐条复跑的清单，覆盖动作表、capability、文档链接、
  opt 规则/运行、语言矩阵、help 数据、tree 统计/查询、SQL 结构/列一致性、预处理分支、包审计与
  kdb↔SQL 单测（[90-p93-regression-12.md:86-106](90-p93-regression-12.md)）；同页明确写着
  “上述 checker 目前仍逐条运行，尚未收敛成单一 `tools_check` 脚本”
  （[90-p93-regression-12.md:108-109](90-p93-regression-12.md)）。
- 现状是**三条路各跑各的**：`smoke.ps1` 逐项断言、`AGENTS.md` §5 列命令、每轮文档 §3/§4 手抄
  输出。失败只能在 smoke 几百行输出里逐段找；没有总条数、没有跳过语义、没有逐项超时；
  新增一个 checker 要同时改 smoke、AGENTS 与文档三处。
- 统一门禁被连续四轮写入路线：P92 §6 建议把静态 checker 收进 `tools_check`
  （[89-p92-sql-schema-sqlite.md:395-399](89-p92-sql-schema-sqlite.md)）、P93 §5 第 5 条
  （[90-p93-regression-12.md:140-141](90-p93-regression-12.md)）、P94 §6 第 5 条
  （[91-p94-tree-sql-query.md:384-385](91-p94-tree-sql-query.md)）、P95 §6 第 3 条
  （[92-p95-help-tools-query.md:451-453](92-p95-help-tools-query.md)）。

### 1.2 SQL 从未真实连接 MySQL

- P91 `sql_lint.py` 只做离线结构检查（注释/语句切分/括号/CREATE/INSERT 形状），
  P92 `sql_schema_check.py` 只比“表列 vs 工具 INSERT 列”，`sqlite_sim.py` 把 MySQL 方言
  改写后在 SQLite 内存库执行（[89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)）。
- P93 §4 把“无 MySQL 实例”列为已知限制（[90-p93-regression-12.md:118](90-p93-regression-12.md)）：
  `ENUM`/`BIGINT UNSIGNED`/`ENGINE`/`CHARSET`/`COLLATE`/`ON DUPLICATE KEY UPDATE` 的**真实语义**、
  11 条 help 主题种子、`code_tree_node.path` 列、`opt_run` 13 列，全都没在 MySQL 8 上执行过；
  “SQLite 通过 ≠ MySQL 通过”。
- P94 §6 第 3 条、P95 §6 第 2 条均要求“有 MySQL 8 时真跑一次”，把边界测清楚
  （[91-p94-tree-sql-query.md:377-379](91-p94-tree-sql-query.md)、
  [92-p95-help-tools-query.md:448-450](92-p95-help-tools-query.md)）。
- 现实约束：本机没有 MySQL 客户端/实例，CI 也没有 MySQL service。因此只能做
  **“检测到就跑、检测不到就显式 skipped（exit 0）”** 的冒烟：真实执行留给有实例的环境，
  同时不让无实例环境把 CI 变红。

### 1.3 目标

1. `tools_check.py`：一条命令顺序跑 15 个只读 checker，逐项输出
   `tools_check_item name=<name> ok|fail|skip exit=<n>`，末尾一行汇总；支持
   `--skip`/`--timeout`/`--verbose`；有 fail → exit 1；只读，不写仓库文件、不碰共享 `code_cli.exe`。
2. `mysql_smoke.py`：检测 `mysql` 客户端 → `SELECT 1` 连接探测 → 建库 → 逐文件执行 SQL →
   基本断言；无客户端、连不上都输出 `mysql_smoke=skipped ...` 并 exit 0；密码走 `MYSQL_PWD`
   不写命令行。
3. smoke 新增 2 项（`tools check ok`、`mysql smoke skipped`，`smoke.ps1:1214-1217`），
   P95 的 483 项零回归（总数 485）；capability 新增 2 条（`tools-check` supported /
   `mysql-smoke` planned），30 → 32 条（supported 29 → 30 / planned 1 → 2）。

## 2. 设计

### 2.1 tools_check.py：15 项固定清单 + 三态输出

新增只读门禁 [`ai/code-package/tools/tools_check.py`](../../ai/code-package/tools/tools_check.py)
（309 行，Python 3.8+ 标准库）。参数（`tools_check.py:193-223`）：

| 参数 | 默认 | 作用 |
| --- | --- | --- |
| `--tools-dir DIR` | 本脚本所在目录 | checker 脚本目录（`--tools-dir` 便于用临时目录做失败演练） |
| `--skip NAMES` | 空 | 逗号分隔的 checker 名（可带/不带 `.py`），可重复；跳过项计入 `skipped=` 不算失败 |
| `--timeout SECONDS` | `300` | 单项超时；超时按传统退出码 124 记 fail，`--timeout<=0` 由 argparse 拒绝（exit 2） |
| `--verbose` | 关 | 额外打印每项捕获输出（`    | ` 缩进），默认只留每项一行 |

清单**固定 15 项**、顺序写死（`tools_check.py:59-75`）：

| # | name | 脚本 | 校验对象 |
| --- | --- | --- | --- |
| 1 | `action_diff` | `action_diff.py` | 动作表词/enum/dispatch 三方一致 |
| 2 | `capability_check` | `capability_check.py` | `capability.json` 的 sample 文件与 smoke 标签 |
| 3 | `doc_links_check` | `doc_links_check.py` | `doc/code-database/*.md`、`ai/kb/25`、`SKILL.md`、`AGENTS.md` 相对链接 |
| 4 | `opt_rules_check` | `opt_rules_check.py` | `opt_rule` 表 8 条规则与 SQL 种子 |
| 5 | `opt_run_check` | `opt_run_check.py` | `opt_run` 13 列与导入工具列清单 |
| 6 | `lang_profile_check` | `lang_profile_check.py` | `lang_profile.kdb` ↔ SQL 8 语言 |
| 7 | `tree_languages_check` | `tree_languages_check.py` | `tree_languages` 表 8 语言矩阵 |
| 8 | `help_text_check` | `help_text_check.py` | 11 个 help 主题 kdb ↔ SQL 种子 |
| 9 | `tree_stats_check` | `tree_stats_check.py` | `tree_stats` 视图 + `path` 列 + 导入工具 |
| 10 | `tree_query_sql_check` | `tree_query_sql_check.py` | `code_v3_tree_query.sql` 5 条 SELECT 模板 |
| 11 | `sql_lint` | `sql_lint.py` | `doc/code-database/*.sql` 离线结构 |
| 12 | `sql_schema_check` | `sql_schema_check.py` | 建表列 vs 工具 INSERT 列一致性 |
| 13 | `preprocess_check` | `preprocess_check.py` | `#if WINDOWS_OS/LINUX_OS` 平台分支 |
| 14 | `package_class_audit` | `package_class_audit.py` | 100 包只读审计（`audit=info`，**非门禁**） |
| 15 | `test_kdb_sql_sync` | `test_kdb_sql_sync.py` | kdb↔SQL 同步 7 个 unittest |

不在清单内的 checker（`tools_check.py:12-23` 契约已写明）：

- `sqlite_sim.py`：本身需要“先生成输入 SQL”，属于 smoke 编排（`smoke.ps1` 内已生成
  `tree_import`/`opt_stats_import` 的 SQL 再断言 `sqlite_sim=ok ... rows=9/1`）。
- `format_consistency.py`：需要两个 `.kdb` 参数，smoke 内已有完整链路，不纳入静态门禁。
- `tree_profile_check.py`：P93 §3.4 的 17 项之一，本轮未纳入（§5 限制第 2 条）；
  smoke 仍单独跑它（`smoke.ps1:960`）。
- 导出/编排工具（`opt_trend`/`opt_flow`/`tree_flow`/`tree_opt`/`tree_query`/`tree_import`/
  `tree_batch_profile` 等）由 smoke 断言覆盖，不单独作为静态门禁（与 P93 §3.4 说明一致）。

三态与优先级（`main()`，`tools_check.py:244-293`）：

1. `--skip` 命中 → `skip exit=-1 reason=skipped by --skip`，`skipped+1`（`:248-251`）；
2. 声明的前置依赖探测失败 → `skip exit=-1 reason=prerequisite ...`，`skipped+1`
   （`:253-261`；例如 `preprocess_check` 需要 `ai/file-class/tools/deps` 里的 ziglang，
   该目录不入库，干净克隆上会跳过而不是误报失败，`:72`、`:142-163`）；
3. 脚本文件缺失 → `fail exit=-1 error=missing checker script: ...`（`:263-269`）；
4. 运行 checker：非 0 → `fail exit=<n> error=<首条错误行>`（错误行提取见 `_first_error()`，
   优先 `_error`/`FAIL:`/`ERROR:`/`Traceback`，并排除 `errors=0`，`:102-112`）；超时 →
   `fail exit=124 error=timeout after Ns`（`:177-179`）；无法启动 → `fail exit=-1 ...`（`:180-181`）。

关键语义：

- `checkers=` 只数**实际执行**的项（ok + fail），跳过的项单独进 `skipped=`
  （docstring `tools_check.py:22-23`）——因此“全 skip”不会伪装成全过。
- `package_class_audit` 是只读审计、不是硬门禁：成功输出带 `audit=info`（历史缩进/TEST 宏
  问题不计失败），但它仍计入 `checkers=`，崩溃/非 0 仍算 fail（`:31-33`、`:279-280`）。
- 子进程一律用 `sys.executable` + `cwd=仓库根` + 捕获 stdout/stderr、无 shell
  （`_run_checker()` `:166-185`）；只读、不写仓库、不需要 `code_cli.exe`。
- 脚本目录默认取本文件目录（`tools_check.py:232-233`），因此从任意当前目录运行都可以；
  `--tools-dir` 不存在 → `tools_check_error: tools dir not found` exit 1（`:234-236`）；
  `--skip` 写了未注册的名字 → stderr 警告但不算失败（`:240-242`）。

输出形态（本机实测，2026-11-30）：

```text
tools_check_item name=action_diff ok exit=0
...
tools_check_item name=preprocess_check ok exit=0
tools_check_item name=package_class_audit ok exit=0 audit=info
tools_check_item name=test_kdb_sql_sync ok exit=0
tools_check=ok checkers=15 failed=0 skipped=0
```

失败/跳过形态（`--tools-dir` 临时目录演练与 `--skip` 实测，§3.2）：

```text
tools_check_item name=sql_lint fail exit=1 error=sql_lint_error: fake bracket mismatch
tools_check_item name=sql_schema_check fail exit=-1 error=missing checker script: ...\sql_schema_check.py
tools_check=fail checkers=15 failed=14

tools_check_item name=sql_lint skip exit=-1 reason=skipped by --skip
tools_check=ok checkers=13 failed=0 skipped=2
```

smoke 只断言一次门禁退出码（`smoke.ps1:1214-1215`）：

```powershell
& python (Join-Path $repoRoot 'ai\code-package\tools\tools_check.py') 2>&1 | Out-Null
Check 'tools check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
```

### 2.2 mysql_smoke.py：检测 / 连接 / 执行 / 安全

新增只读冒烟 [`ai/code-package/tools/mysql_smoke.py`](../../ai/code-package/tools/mysql_smoke.py)
（495 行，Python 3.8+ 标准库，不落盘）。参数（`mysql_smoke.py:418-442`）：

| 参数/环境变量 | 默认 | 作用 |
| --- | --- | --- |
| `--sql-dir DIR` | `doc/code-database` | SQL 根目录；相对路径按**仓库根**解析（`:154-161`） |
| `--files A,B,...` | `code_v2.sql` → `code_v3_selfgen.sql` → 其余 `code_v3_*.sql`（排序） | 逗号分隔、按给定顺序执行；每项必须是 `--sql-dir` 下的纯文件名（`:164-187`）；`code_v2_migrate.sql` **不跑**（legacy 视图依赖 bootstrap 不建的表，`:36-37`） |
| `--host` / `MYSQL_HOST` | `localhost` | 主机；`--protocol=TCP` 连接（`:93`、`:237-241`） |
| `--user` / `MYSQL_USER` | `root` | 用户 |
| `--password` / `MYSQL_PASSWORD` / `MYSQL_PWD` | 空 | 密码；只经子进程 `MYSQL_PWD` 交给 mysql 客户端，**进不了 mysql 命令行**（`:141-147`、`:227-234`） |
| `--database` / `MYSQL_DATABASE` | `code` | 目标库；名字先过 `[A-Za-z0-9_$]{1,64}` 校验（`:107-108`、`:452-455`），再 `CREATE DATABASE IF NOT EXISTS ... DEFAULT CHARACTER SET utf8mb4`（`:292-300`） |
| `--drop-database` | 关 | 成功/失败后 `DROP DATABASE` 清理；**只允许** `--database` 以 `code_smoke` 开头（其它名字直接报错，防止误删正式库，`:109-110`、`:439-441`、`:477-485`） |

状态机（`main()` `:445-491`；**参数/文件校验先于客户端检测**：坏 `--files` 直接
`mysql_smoke_error: sql file not found: ...` exit 1，实测见 §3.3）：

| 档 | 条件 | 输出 | 退出码 |
| --- | --- | --- | --- |
| 1 跳过：无客户端 | `shutil.which("mysql")` 为空（`:222-224`、`:464-467`） | `mysql_smoke=skipped reason=mysql client not found` | 0 |
| 2 跳过：连不上 | 有客户端，`SELECT 1` 探测失败（`:277-289`、`:471-474`） | `mysql_smoke=skipped reason=connect failed: exit=<n>: <ERROR 摘要>` | 0 |
| 3 执行 | 连接成功 | 建库 → 逐文件喂 SQL（stdin、无 shell，`:322-331`）→ schema 断言（`:362-415`）→（可选）删库 → `mysql_smoke=ok database=<db> files=N tables=T`（`:489-490`） | 0 |
| 3' 失败 | 任一 SQL 执行失败/超时/断言失败 | `mysql_smoke_error: file=<name> exit=<n>: <摘要>` / `create database=...` / `assert ...`；带 `--drop-database` 时先 best-effort 删库再报原错（`:477-485`） | 1 |

要点：

- **跳过是显式语义而不是失败**：无客户端/连不上的环境（本机、无 MySQL service 的 CI）
  输出 `skipped` 且 exit 0，smoke 断言才有意义（`smoke.ps1:1216-1217` 断言
  `mysql_smoke=skipped` 且退出 0）。真实执行分支留给有实例的环境。
- **默认执行序列**：`code_v2.sql`（基础 schema + 16 语言种子，必须最先——`code_v3_selfgen.sql`
  有指向 `language` 的外键，`:87-91`）→ `code_v3_selfgen.sql` → 其余 `code_v3_*.sql` 排序
  （`:180-187`）；**只读查询模板 `code_v3_tree_query.sql` 也会被喂给服务器执行**，
  等于顺带校验 5 条 SELECT 模板在 MySQL 上的语法（`:32-34`）。
- **每个 SQL 文件一次客户端进程**：`mysql ... --database <db>` + `input=data`
  （`execute()` `:244-256`）；首个失败文件即停，`_digest()` 优先取 stderr/stdout 里含
  `ERROR` 的首行作摘要（`:263-274`）。
- **成功后只读断言**（`-N -B -e`，不写库，`verify_schema()` `:362-415`）：
  执行文件里解析出的每个 `CREATE TABLE`/`CREATE VIEW` 名都真实存在（整行注释先剔除，
  `:199-219`、`:362-381`）；`code_tree_node` 含 `path/line/col/depth`（`:113`、`:383-388`）；
  `help_text` 恰好 11 个主题、无缺失/多余（`:114-117`、`:390-399`）；`opt_run` 含 13 个导入列
  （`:118-121`、`:401-405`）；`language`/`token_type`/`tree_languages` 种子行数
  ≥16/10/8（`:122-124`、`:407-414`）。汇总里的 `tables=T` 是目标库 `information_schema` 的
  **BASE TABLE 总数**（不是“本次建的表数”，`:362-368`、`:415`）。
- **可选清理（`--drop-database`）**：默认跑完**不删库**；显式加 `--drop-database` 才在
  成功或失败后 `DROP DATABASE IF EXISTS`，且**只接受** `--database` 以 `code_smoke`
  开头（`:109-110`、`:439-441`），否则直接报错拒绝——正式库 `code` 不会被误删；
  失败路径 best-effort 删库后仍抛原始 smoke 错误（`:303-319`、`:477-485`）。
- **安全**：密码只经子进程 `MYSQL_PWD` 环境变量传递，mysql 客户端命令行只有
  `--protocol/--connect-timeout/--default-character-set/-h/-u/[--database]`、**没有 `-p`**
  （`:227-241`）；SQL 走 stdin payload 而不是 shell 拼接（无 `shell=True`）；
  不写任何临时/凭据文件（docstring `:39-47`）；数据库名先过白名单正则再拼进
  `CREATE DATABASE`/`DROP DATABASE`（`:107-110`、`:452-459`）。
- **超时**：连接探测客户端 5s（`--connect-timeout=5`）+ 探测进程 20s 上限；每个 SQL 文件
  300s；断言查询 60s（`:102-105`）；超时按失败处理（exit 1）。
- **成功路径的验证强度（实现方声明）**：开发环境没有 MySQL 凭据，成功路径只用 mock mysql
  客户端验证过命令行构造、`MYSQL_PWD` 传递、文件执行顺序与断言输出；**真实 MySQL 服务端
  执行仍是 需实测确认**（docstring `:49-54`），CI 只断言缺客户端 skipped 路径。

smoke 断言（`smoke.ps1:1216-1217`）：

```powershell
$out = & python (Join-Path $repoRoot 'ai\code-package\tools\mysql_smoke.py') 2>&1 | Out-String
Check 'mysql smoke skipped' ($LASTEXITCODE -eq 0 -and $out -match 'mysql_smoke=skipped') $out
```

### 2.3 capability：+2 条（tools-check supported / mysql-smoke planned）

| construct | status | sample | smoke | note 摘要 |
| --- | --- | --- | --- | --- |
| `tools-check` | supported | `../../../ai/code-package/tools/tools_check.py` | `tools check ok` | 一次跑全部只读 checker；逐项 `tools_check_item` + 汇总；skip 语义 |
| `mysql-smoke` | planned | 空 | 空 | 真 MySQL 8 冒烟；无客户端/连不上显式 skipped（exit 0），本环境 MySQL 路径仍未验证 |

- `tools-check` 的 sample 用仓库内相对路径 `../../../ai/code-package/tools/tools_check.py`：
  `capability_check.py` 把 sample 相对 `ai/code-package/validation/` 解析（`capability_check.py:45`），
  与既有 `sql-lint` 条目的 `../../../doc/code-database/code_v2.sql`
  （`capability.json:31`）是同一规则；sample 存在性校验通过。
- `mysql-smoke` **保持 planned**：本机没有 MySQL 客户端/实例，smoke 只断言 `skipped` 分支，
  不能证明真实执行；等有 MySQL 8 的 CI/环境跑通 `mysql_smoke=ok ...` 后再升 supported。
- 条目数 30 → 32：supported 29 → 30（+tools-check）、planned 1 → 2（+mysql-smoke，
  `pointer-struct-class` 仍 planned）。实测
  `capability=ok total=32 supported=30 partial=0 planned=2`（§3.5）。

### 2.4 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `ai/code-package/tools/tools_check.py:3-42` | 模块 docstring 契约 | 只读/固定顺序/checkers 计数/skip 语义/audit 说明 |
| `tools_check.py:59-75` | `CHECKERS` 15 项 | 名称、脚本名、是否审计、前置模块 |
| `tools_check.py:77-84` | `TIMEOUT_EXIT=124`、`MAX_REASON_LEN=180`、错误行正则 | 超时/摘要上限/错误提取 |
| `tools_check.py:102-112` | `_first_error()` | fail 行的 `error=` 摘要 |
| `tools_check.py:115-124` | `_parse_skip()` | 逗号/.py 后缀容错 |
| `tools_check.py:142-163` | `_prerequisite_problem()` | ziglang 探测 → `preprocess_check` skip |
| `tools_check.py:166-185` | `_run_checker()` | 子进程、超时 124、无法启动 -1 |
| `tools_check.py:193-223` | argparse | `--tools-dir/--skip/--timeout/--verbose` |
| `tools_check.py:244-293` | `main()` 主循环 + 汇总 | 三态优先级、`checkers=` 只数执行项、exit 0/1 |
| `mysql_smoke.py:3-70` | 模块 docstring 契约 | 检测/探测/建库/执行/断言/默认序列/安全/mock 自测声明 |
| `mysql_smoke.py:84-130` | 默认序列、env 名、超时、库名正则、断言常量 | 5s/20s/300s/60s、11 主题、13 列、种子下限、drop 前缀 |
| `mysql_smoke.py:141-187` | 密码回退、`--sql-dir` 解析、默认文件序列 | `MYSQL_PASSWORD`→`MYSQL_PWD`、纯文件名校验 |
| `mysql_smoke.py:199-219` | `load_sql_files()` | 读文件、剔除注释行、解析期望表/视图 |
| `mysql_smoke.py:222-241` | `find_client()`/`child_env()`/`base_command()` | 客户端检测、密码只进 env、TCP/utf8mb4 |
| `mysql_smoke.py:244-331` | `execute()`/`_digest()`/连接探测/建库/逐文件执行 | stdin payload、无 shell、首错摘要、首败即停 |
| `mysql_smoke.py:303-319` | `drop_database()` / `drop_database_quietly()` | `--drop-database` 的可选清理与 best-effort |
| `mysql_smoke.py:334-415` | 断言查询 + `verify_schema()` | 表/视图/列/11 主题/13 列/种子行数 |
| `mysql_smoke.py:418-491` | argparse（含 `--drop-database`）+ `main()` 三档状态机 | skipped exit 0 / 执行 fail exit 1 / 可选删库 |
| `ai/code-package/validation/smoke.ps1:1214-1217` | 新增 2 项断言 | `tools check ok`、`mysql smoke skipped` |
| `ai/code-package/validation/capability.json:34-35` | 新增 2 条 | tools-check / mysql-smoke |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`§3.1/§3.2/§3.3/§3.5` 为 doc-worker22 本机实测
（2026-11-30）：本机存在 mysql 8.0.28 客户端（`C:\Program Files\MySQL\MySQL Server 8.0\bin`，**不在 PATH**），MySQL80 服务运行中，但无可用凭据；因此 PATH 默认走 `skipped: client not found`，注入 PATH 后走 `skipped: connect failed (ERROR 1045)`，成功路径仅 mock 验证（21/21）。

### 3.1 全量门禁（smoke `tools check ok` 同款）

```powershell
python ai\code-package\tools\tools_check.py
```

本机实测：15 个 `tools_check_item ... ok exit=0`（`package_class_audit` 带 `audit=info`）
+ 汇总行，退出 0：

```text
tools_check=ok checkers=15 failed=0 skipped=0
```

### 3.2 跳过、审计与失败演练

```powershell
# 跳过 2 项：checkers 只数实际执行项，退出仍 0
python ai\code-package\tools\tools_check.py --skip sql_lint,preprocess_check
# → tools_check=ok checkers=13 failed=0 skipped=2（实测）

# 失败演练：--tools-dir 指向临时目录（假 sql_lint.py 退出 1，其余脚本缺失）
python ai\code-package\tools\tools_check.py --tools-dir $env:TEMP\p96_fake
# → tools_check_item name=sql_lint fail exit=1 error=sql_lint_error: fake bracket mismatch
# → tools_check=fail checkers=15 failed=14（实测，exit 1）

# 需要看 checker 原始输出时
python ai\code-package\tools\tools_check.py --verbose
```

`--skip` 写未注册名字只会在 stderr 打 `tools_check_warn: unknown --skip name: ...`，
不影响汇总与退出码（实测）。

### 3.3 mysql_smoke：无客户端（smoke `mysql smoke skipped` 同款）

```powershell
python ai\code-package\tools\mysql_smoke.py
```

本机（无 `mysql` 客户端）实测：

```text
mysql_smoke=skipped reason=mysql client not found
```

退出 0。PowerShell 里可直接用 `$LASTEXITCODE -eq 0` 与输出匹配做 smoke 断言
（`smoke.ps1:1216-1217`）。

参数/文件校验发生在客户端检测**之前**，所以坏 `--files` 在无客户端机器上也能立刻失败
（实测，exit 1）：

```powershell
python ai\code-package\tools\mysql_smoke.py --files nope.sql
# → mysql_smoke_error: sql file not found: nope.sql (in E:\github\iwant\doc\code-database)（exit 1）
```

误删保护同样在客户端检测之前生效（实测，exit 1，无需 MySQL）：

```powershell
python ai\code-package\tools\mysql_smoke.py --drop-database --database code
# → mysql_smoke_error: --drop-database requires a throw-away database starting with
#   'code_smoke', got 'code' (the canonical database is never dropped)
```

### 3.4 mysql_smoke：有客户端时（期望形态，需实测确认）

```powershell
$env:MYSQL_HOST = '127.0.0.1'
$env:MYSQL_USER = 'root'
$env:MYSQL_PASSWORD = '<password>'
$env:MYSQL_DATABASE = 'code_smoke_p96'
python ai\code-package\tools\mysql_smoke.py

# 只跑基础 schema（最小冒烟，按给定顺序）：
python ai\code-package\tools\mysql_smoke.py --database code_smoke_p96 --files code_v2.sql

# 跑完自动删库（只允许 code_smoke* 前缀的一次性库）：
python ai\code-package\tools\mysql_smoke.py --database code_smoke_p96 --drop-database
```

期望的三种结果：

```text
# 连不上（服务器未起/端口不同）：exit 0
mysql_smoke=skipped reason=connect failed: exit=2: ERROR 2003 (HY000): Can't connect to MySQL server ...

# 连上、全部执行 + 断言通过：exit 0（files=执行的 SQL 文件数，tables=目标库 BASE TABLE 总数）
mysql_smoke=ok database=code_smoke_p96 files=N tables=T

# 任一文件执行失败/断言失败：exit 1
mysql_smoke_error: file=<name> exit=<n>: ERROR ... / assert ...
```

- 默认序列执行 `code_v2.sql` → `code_v3_selfgen.sql` → 其余 `code_v3_*.sql`（含只读模板
  `code_v3_tree_query.sql`）；想缩小范围用 `--files`（按给定顺序执行，每项必须是纯文件名）。
- 密码经 `MYSQL_PWD` 只传给 mysql 子进程；推荐用环境变量而不是 `--password`（§5 限制）。
- 默认不清理目标库；加 `--drop-database` 才会在跑完（成功或失败）后删库，且库名必须以
  `code_smoke` 开头——正式库 `code` 不会被误删。
- 真实执行的 `files=/tables=` 数字 **未实测**（缺凭据）；成功路径目前只有实现方
  mock mysql 客户端自测（§2.2 末条、§5 第 1 条）。

### 3.5 capability 与 JSON 自测

```powershell
python -c "import json; d=json.load(open('ai/code-package/validation/capability.json',encoding='utf-8')); print('json=ok items='+str(len(d['items'])))"
python ai\code-package\tools\capability_check.py
```

本机实测：

```text
json=ok items=32
capability=ok total=32 supported=30 partial=0 planned=2
```

## 4. 验证

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/tools_check.py
python ai/code-package/tools/mysql_smoke.py
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/doc_links_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮只加 Python 工具，无 C++/表结构改动） | **0/0；build_gen 未涉及** |
| `smoke.ps1` 全量 | P95 483 + 新增 2 项 = **485**，`fail=0` | **pass=485 fail=0** |
| smoke `tools check ok`（`smoke.ps1:1214-1215`） | `tools_check.py` 退出 0 | **PASS（doc-worker22 直接运行实测，§3.1）** |
| smoke `mysql smoke skipped`（`smoke.ps1:1216-1217`） | 退出 0 且输出含 `mysql_smoke=skipped` | **PASS（doc-worker22 直接运行实测，§3.3）** |
| `tools_check.py` | `tools_check=ok checkers=15 failed=0 skipped=0` | **实测（§3.1）** |
| `mysql_smoke.py`（本机无客户端） | `mysql_smoke=skipped reason=mysql client not found`，exit 0 | **实测（§3.3）** |
| `capability_check.py` | `capability=ok total=32 supported=30 partial=0 planned=2` | **实测（§3.5）** |
| `json.load(capability.json)` | JSON 合法、items=32 | **实测（§3.5）** |
| `doc_links_check.py` / `tools_check.py` 全绿 | 本文链接不破坏；统一门禁仍 15/15 | **实测（doc-worker22）：`doc_links=ok files=98 links=377`、`tools_check=ok checkers=15 failed=0 skipped=0`** |

本次（doc-worker22）实测输出：

```text
tools_check=ok checkers=15 failed=0 skipped=0
capability=ok total=32 supported=30 partial=0 planned=2
json=ok items=32
mysql_smoke=skipped reason=mysql client not found
```

> 说明：P96 只新增 Python 只读工具与 smoke 断言，不改 `src/`、动作表、parser、表结构或既有
> 工具语义，因此 file 的 5 项门禁与 code 的 P95 行为应零回归；`build`/`smoke` 的集成数字由
> Lead 填实测。

## 5. 限制（如实）

- **MySQL 路径整体未验证**：本机无 `mysql` 客户端/实例，只实测了 `skipped` 分支；连接探测、
  建库、逐文件执行、schema 断言、`mysql_smoke=ok ...` 全部**未真实执行**（需实测确认）。
  实现方仅用 mock mysql 客户端覆盖了成功路径的命令行构造/`MYSQL_PWD`/执行顺序/断言输出
  （`mysql_smoke.py:49-54`），不等于真实服务器通过；`mysql-smoke` capability 因此保持 planned。
- **工具清单硬编码 15 项**：`CHECKERS` 是脚本内常量（`tools_check.py:59-75`），新增 checker 必须
  改脚本；不做目录自动发现。P93 §3.4 的 17 项中，`sqlite_sim` 需要先生成输入 SQL、
  `tree_profile_check` 本轮未纳入（15 = 17 − 2），后者仍只在 `smoke.ps1:960` 单独断言，
  统一门禁没有覆盖它。
- **门禁强度取决于 checker 本身**：`capability_check` 仍是“sample 文件存在 + smoke 标签字符串
  匹配”（P93 限制），重命名 smoke 标签会静默失效；`tools_check` 只能保证 checker 退出 0，
  不能保证 checker 自身判据正确。
- **失败摘要只留首条错误行**：默认只捕获退出码 + 首条错误行（截 180 字符，
  `tools_check.py:77-78`、`:102-112`）；完整输出要 `--verbose`；没有 `--json`、没有单项耗时、
  没有并行，N 项串行总耗时是各项之和（`test_kdb_sql_sync`、`sql_schema_check` 最慢）。
- **`preprocess_check` 依赖未入库的 ziglang 依赖**：`ai/file-class/tools/deps/`（约 363 MB，
  不入 git）缺失时该项会被判 skipped 并给出 reason（设计如此，避免干净克隆误报失败）；
  代价是干净克隆上“预处理分支一致性”实际不校验。
- **`package_class_audit` 只报告不拦截**：`audit=info` 的成功行里 2509 条历史缩进/TEST 宏问题
  不会让门禁失败（P93 §4 已知历史问题），只有该工具崩溃/非 0 才 fail。
- **`mysql_smoke` 直接对目标库执行 SQL**：默认序列把 `code_v2.sql` + `code_v3_selfgen.sql` +
  其余 `code_v3_*.sql`（含建表/种子/只读模板）**原样**喂给服务器，不沙箱、不检查 SQL 文件的
  破坏性语句；默认库名 `code`，**不要指向生产库**，建议一次性测试库/容器。默认**不删库**
  （先 `CREATE DATABASE IF NOT EXISTS`）；`--drop-database` 只在库名以 `code_smoke` 开头时
  生效，否则直接报错拒绝（`mysql_smoke.py:109-110`、`:456-459`）；`code_v2_migrate.sql`
  被明确排除（legacy 视图依赖 bootstrap 不建的表，`:36-37`）。
- **schema 断言是“文件里写了什么就期望什么”**：期望表/视图名从被执行的 SQL 文本解析
  （整行注释先剔除，`mysql_smoke.py:199-219`），所以注释掉的 DDL 不会被要求存在；反过来，
  工具/动态建表不在 SQL 文本里的对象不会被断言。`tables=T` 统计目标库**全部**
  BASE TABLE，若目标库已有别的表，T 会大于本次建的表数（`:362-368`）。
- **MySQL 断言与客户端/服务器版本相关**：`--protocol=TCP` + `--connect-timeout=5` +
  `--default-character-set=utf8mb4` 是固定参数（`mysql_smoke.py:237-241`），只走 TCP 的
  `SELECT 1` 探测——本机 socket 认证/未监听 TCP 的 MySQL 会被判 `connect failed` 跳过；
  `ENUM`/`CHARSET` 默认值、`-N -B -e` 输出格式随 MySQL 8 小版本变化，断言失败即 exit 1，
  尚未做多版本兼容。
- **密码仍有两种暴露面**：脚本自己不给 mysql 子进程传 `-p`（只经 `MYSQL_PWD`），也不打印；
  但若用 `--password` 启动 `mysql_smoke` 本身，密码会出现在 `mysql_smoke` 自己的命令行里
  （操作者进程列表可见）——推荐 `MYSQL_PASSWORD` 环境变量。本机 shell 历史/CI 变量管理
  仍是使用者责任（`mysql_smoke.py:39-47`）。
- **仅本机 Windows + Python 3.12 验证**：两个脚本均无平台分支（标准库 `subprocess`/`shutil`），
  理论上 POSIX 一致，但未在 Linux 回归。

## 6. 下一轮建议（P97）

1. **`pointer-struct-class` 最小支持**：capability 里唯一的历史 planned（另加本轮
   `mysql-smoke`）；给 parser/tree 补指针/结构体/类的最小识别（如 `Type *name;` 声明、
   `struct S { ... }`/`class C { ... }` 容器节点、指针参数），配 sample + smoke 断言，
   把条目升 supported。
2. **MySQL 冒烟升 supported**：CI 增加 MySQL 8 service（GitHub Actions `services:` 或
   docker compose），让 `mysql_smoke` 真跑 `code_v2`+`code_v3_*` 种子并断言
   `help_text topics=11`/`code_tree_node.path`/`opt_run` 13 列；有环境时把 planned 升 supported，
   无客户端时保留 skipped。
3. **SQL 模板执行覆盖**：把 `code_v3_tree_query.sql` 的 5 条只读模板接成可执行（参数化查询 +
   SQLite/MySQL 双跑对照），并对照 `tree_sql_query` 的 5 类查询结果，把“SQLite 通过 ≠ MySQL
   通过”的边界写进文档。
4. **`tools_check` 收尾**：`--json`（schema `tools_check/1`，含 per-item exit/耗时/reason）、
   目录自动发现（按命名约定）、有界并行（`ThreadPoolExecutor`）、把 `tree_profile_check`
   纳入清单（15 → 16）；`smoke.ps1` 的 15 条独立断言收敛成 1 条后，可删掉冗余逐条断言。
5. **最终归档**：P97 收口文档（如 `94-p97-final-archive.md`）、`README`/`DEVELOPER-GUIDE`/
   `AGENTS.md`/`ai/kb/25-code-database-kb.md` 同步本轮新增工具、capability 终版计数与
   历史 tag 表；此后只做维护性修复，不再扩 CLI 语义。

## 7. 版本（占位）

- 新增：`ai/code-package/tools/tools_check.py`（toolscheck-worker，task-67；297 行，15 项门禁 +
  `--skip/--timeout/--verbose`；本机实测 `tools_check=ok checkers=15 failed=0 skipped=0`）
- 新增：`ai/code-package/tools/mysql_smoke.py`（mysqlsmoke-worker，task-68；495 行，
  检测/连接探测/建库/逐文件执行/schema 断言 + skipped 语义 + `--drop-database` 安全清理；
  本机实测 `mysql_smoke=skipped reason=mysql client not found`，坏 `--files` 实测
  `mysql_smoke_error: sql file not found: ...` exit 1；成功路径仅 mock 客户端自测，
  真实 MySQL 8 执行 需实测确认）
- 修改：`ai/code-package/validation/smoke.ps1`（Lead；新增 2 项断言 `tools check ok`/
  `mysql smoke skipped`，`:1214-1217`；483 → 485 **实测 pass=485 fail=0**）
- 文档：`doc/code-database/93-p96-tools-check-mysql.md`（本文，doc-worker22）
- capability：`ai/code-package/validation/capability.json` 新增 2 条
  （`tools-check` supported、`mysql-smoke` planned，`:34-35`；30 → 32 条；实测
  `capability=ok total=32 supported=30 partial=0 planned=2`、`json=ok items=32`）
- build：**0 error / 0 warning**
- commit：`Add unified tools check and MySQL smoke`
- tag：`code-package-p96`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| toolscheck-worker | `tools_check.py` 统一门禁（15 项清单、三态、skip/timeout） | `ai/code-package/tools/tools_check.py` |
| mysqlsmoke-worker | `mysql_smoke.py` 检测/连接/执行/安全（skipped 语义） | `ai/code-package/tools/mysql_smoke.py` |
| doc-worker22 | 本文档 + capability `tools-check`/`mysql-smoke` | `doc/code-database/93-p96-tools-check-mysql.md`、`capability.json` |
| Lead | smoke 2 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（统一门禁 vs MySQL 冒烟）；文档只读既有代码/工具，不修改实现；
capability 的 sample 指向新脚本、smoke 标签指向 Lead 新增的 smoke 断言，三者在集成后
由 `tools_check.py` 与 `smoke.ps1` 统一校验。
