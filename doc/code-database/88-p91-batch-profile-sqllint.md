# 88 P91：tree_batch_profile 批量统计入库 + sql_lint 离线校验

> 前置：P90 `tree_flow` 批量与 `opt_flow --json`（[87-p90-flow-batch.md](87-p90-flow-batch.md)）、
> P72 `package_profile` 的 tree 统计列与 `tree_profile_link.py`（[69-p72-tree-profile.md](69-p72-tree-profile.md)）、
> P66 `package_profile` 看板（[63-p66-package-profile.md](63-p66-package-profile.md)）。
> 来源：P90 §6 第 1 条“tree 批量 → `tree_profile_link` 联动”
> （[87-p90-flow-batch.md:431-433](87-p90-flow-batch.md)）与第 2 条“离线 MySQL 校验”
> （[87-p90-flow-batch.md:434-436](87-p90-flow-batch.md)）。
> 本轮新增两个 Python 工具：`ai/code-package/tools/tree_batch_profile.py`（批量 tree JSON →
> `tree_profile_link.py` → `package_profile` 树统计 SQL）与 `ai/code-package/tools/sql_lint.py`
> （`doc/code-database/*.sql` 离线结构校验）；不改 CLI/C++/parser/表结构/其他工具语义。
> 实现：batchprofile-worker（task-54）、sqllint-worker（task-55）；文档与 capability：doc-worker17；
> smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。行号为 P91 改动后基线
> （`tree_batch_profile.py` 304 行、`sql_lint.py` 561 行）。

## 1. 背景：批量树统计缺一键入口，SQL 文件缺离线校验

### 1.1 P90 的 tree_flow 批量已能跑多文件，但结果不落到 package_profile

- P90 给 `tree_flow.py` 增加 `--batch-dir/--glob/--continue-on-error`：逐文件跑“树 → JSON →
  查询 → 入库 SQL → 校验”四步，每文件一行 `tree_flow_batch_file=`、末行汇总
  `tree_flow_batch=ok files=N ...`（[87-p90-flow-batch.md:92-119](87-p90-flow-batch.md)）。
- 但批量只输出文本结果行：**不写 JSON、不汇总包级统计**，P90 §5 也明确“`tree_flow` 批量没有
  JSON 输出……树的批量结果要结构化需等 P91”
  （[87-p90-flow-batch.md:399-400](87-p90-flow-batch.md)）。

### 1.2 package_profile 的 tree 列需要“多 JSON 聚合”，但入口是手工的

- P66 建 `package_profile` 表承接包级审计（`pkg/files_h/classes/issues/...`，
  [63-p66-package-profile.md:10-11](63-p66-package-profile.md)）；P72 追加
  `tree_files/tree_classes/tree_functions/tree_variables` 四列，并提供 `tree_profile_link.py`：
  `--json <tree.json[,more]> --package <pkg> --sql out.sql`，按 `code_tree/1` JSON 聚合出幂等
  `INSERT ... ON DUPLICATE KEY UPDATE`
  （[69-p72-tree-profile.md:26-42](69-p72-tree-profile.md)）。
- 缺的是**批量入口**：多文件源码要先逐个人工跑 `code_cli.exe tree ... <json>` 导出，再把 JSON
  路径拼成逗号串传给 `tree_profile_link.py`；P90 §6 第 1 条因此建议做“树批量统计 → 包画像”的
  一键工具（[87-p90-flow-batch.md:431-433](87-p90-flow-batch.md)）。

### 1.3 SQL 文件只有“写”，没有覆盖全部 DDL/种子的离线校验

- `doc/code-database/` 现有 11 个 `.sql`（`code_v2.sql`、`code_v2_migrate.sql` 与 9 个
  `code_v3_*.sql`，本轮实测共 145 条语句），含建表、幂等种子与生成模板；现有静态检查各管一摊
  （`tree_profile_check.py` 看 tree 列、`kdb_sql_sync.py` 看 kdb↔SQL 同步等），**没有对所有
  SQL 文件通用的结构校验**（注释剥离、语句切分、括号配对、`CREATE TABLE`/`INSERT` 形状）。
- 所有链路仍不连 MySQL（[87-p90-flow-batch.md:418-419](87-p90-flow-batch.md)、
  [69-p72-tree-profile.md:66](69-p72-tree-profile.md)）：SQL 模板漂移、漏括号、列数与值数不一致
  这类错误在 CI 里发现不了。P90 §6 第 2 条因此建议加离线语法/列一致性校验
  （[87-p90-flow-batch.md:434-436](87-p90-flow-batch.md)）。

### 1.4 目标

1. `tree_batch_profile.py`：一条命令完成“目录内每个源文件 `tree` 导出 JSON →
   `tree_profile_link.py` 聚合 → `package_profile` 树统计 SQL”，成功行
   `tree_batch_profile=ok files=N classes=C functions=F variables=V sql=<path>`。
2. `sql_lint.py`：离线解析 `doc/code-database/*.sql`，按语句检查结构形状与危险语句，输出
   `sql_lint_issue ...` 与 `sql_lint=ok files=N statements=M warnings=W`；有 error 或
   `--strict` 下有 warning 时退出 1。
3. smoke 新增 4 项断言（`tree batch profile` / `tree batch profile sql` /
   `tree batch profile empty` / `sql lint ok`，`ai/code-package/validation/smoke.ps1:1165-1182`），
   既有 P90 的 471 项零回归。

## 2. 设计

### 2.1 tree_batch_profile.py 参数

`argparse`；`--cli/--kdb/--batch-dir/--package/--sql` 必填：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`），逐文件 `tree` 子进程 |
| `--kdb` | 是 | 语言知识库 `.kdb`（如 `knowledge/cpp.kdb`） |
| `--batch-dir DIR` | 是 | 批量目录；只取匹配 `--glob` 的普通文件，按文件名排序后逐个处理 |
| `--glob PATTERN` | 否 | 批量文件名通配，默认 `*.cpp`；交给 `Path.glob`（不递归，除非模式自带 `**/`） |
| `--package PKG` | 是 | 写入 `package_profile.pkg` 的包名（如 `code`），由 `tree_profile_link.py` 校验字符合法性 |
| `--sql PATH` | 是 | 输出聚合 SQL 路径（幂等 `INSERT ... ON DUPLICATE KEY UPDATE`） |
| `--json-out-dir DIR` | 否 | 每文件 `code_tree/1` JSON 的落盘目录；默认系统 `%TEMP%` |

行为要点：

- **语言自动探测**：每个文件调 `code_cli.exe tree <src> <kdb> "" <json>`——语言位置传空串，
  沿用 P88/P90 “空语言槽自动探测”的约定
  （[87-p90-flow-batch.md:80-90](87-p90-flow-batch.md)）；不按扩展名猜语言。空串参数依赖
  Python 列表式 `subprocess`（PowerShell 5.1 会丢空串导致参数错位），脚本 docstring 已写明
  （`tree_batch_profile.py:21-25`）。
- **JSON 默认落 TEMP**：文件名取 `<basename>.tree.json`，目录由 `--json-out-dir` 或系统 TEMP
  决定；扫描前会先删除同名旧 JSON（`_prepare_json_path()` `:192-200`），因此“JSON 存在”即证明
  本次扫描写出；多文件同名（不同目录的同名源文件）仍会互撞覆盖（§5）。
- **输出目录自动创建**：`--sql` 的父目录与 `--json-out-dir` 不存在时自动 `mkdir -p`
  （`_ensure_parent()` `:150-159`、`_ensure_dir()` `:139-147`）。
- **统计口径完全复用 P72**：不自己算数，最后一步调同目录 `tree_profile_link.py`，由它读
  `code_tree/1` JSON 统计：容器类 kind（Class/Struct/Interface/Enum/Trait/Impl/Type/Namespace）
  → `classes`、`Function` → `functions`、`Variable` → `variables`、JSON 数 → `files`
  （`tree_profile_link.py:15-51`）。

### 2.2 批量流程

1. **目录与文件枚举**：`--batch-dir` 不存在/不是目录 → `tree_batch_profile_error: batch dir
   not found: <dir>`，退出 1（`:272-274`）；按文件名排序枚举 `--glob` 匹配的普通文件；无匹配 →
   `tree_batch_profile_error: no files matched <glob> in <dir>`，退出 1（`:275-277`、
   `_matched_files()` `:183-189`）。
2. **逐文件 `tree`**：每个文件一个 `code_cli.exe tree <src> <kdb> "" <json>` 子进程，导出
   `code_tree/1` JSON 到 `--json-out-dir`/TEMP，并即时打印
   `tree_batch_profile_file=<name> ok json=<path>`（`_scan_file()` `:203-217`）；任一子进程失败
   （含 timeout=124 / 无法启动=127）即整体失败、不继续跑（`:210-215`）。
3. **聚合**：把全部 JSON 路径按逗号拼接，调
   `tree_profile_link.py --json <list> --package <pkg> --sql <sql>`；解析其输出
   `tree_profile_link=ok package=... files=F classes=C functions=N variables=V sql=...`，
   并校验 `files == 扫描文件数`（`_link_profile()` `:220-254`；
   [69-p72-tree-profile.md:34-40](69-p72-tree-profile.md)）。
4. **校验产物**：确认 `--sql` 文件存在且非空（为空视为失败，`:246-253`），然后打印汇总行。
5. **失败语义**：任一步失败 → 打印一行
   `tree_batch_profile_error: step=<tree|tree_profile_link> exit=N: <摘要>`
   （批量级错误无 `step=` 前缀，如 `:296-299`），退出 1，不打印成功汇总行。

### 2.3 tree_batch_profile 输出与退出码

成功输出“每文件一行 + 汇总一行”。示例（`samples/` 下 `tree_sample.cpp` + `tree_ctor.cpp`，
doc-worker17 本机实测，与 smoke 用例同输入）：

```text
tree_batch_profile_file=tree_ctor.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_ctor.cpp.tree.json
tree_batch_profile_file=tree_sample.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree.json
tree_batch_profile=ok files=2 classes=2 functions=2 variables=3 sql=C:\Users\PC\AppData\Local\Temp\p91_docw17_profile.sql
```

统计依据：`tree_sample.cpp` 为 `tree_items=9 tree_classes=1 tree_functions=1 tree_variables=3`
（P90 批量实测行 [87-p90-flow-batch.md:127](87-p90-flow-batch.md)），`tree_ctor.cpp` 为
`tree_items=7 tree_classes=1 tree_functions=1 tree_variables=0`
（构造/析构不计入 `tree_functions`，[80-p83-class-members.md:216-217](80-p83-class-members.md)）；
两者相加 `files=2 classes=2 functions=2 variables=3`（已实测，见 §3.1）。

生成 SQL 沿用 P72 模板（`tree_profile_link.py` 的 `build_sql()`，
[69-p72-tree-profile.md:38-39](69-p72-tree-profile.md)）：

```sql
INSERT INTO `package_profile` (`pkg`,`tree_files`,`tree_classes`,`tree_functions`,`tree_variables`) VALUES
  ('code',2,2,2,3)
ON DUPLICATE KEY UPDATE `tree_files`=VALUES(`tree_files`), `tree_classes`=VALUES(`tree_classes`),
  `tree_functions`=VALUES(`tree_functions`), `tree_variables`=VALUES(`tree_variables`);
```

smoke 契约：成功断言 `tree_batch_profile=ok files=2`，并检查 SQL 文本含 `'code'` 与
`tree_functions`（`smoke.ps1:1172-1174`）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 全部文件成功，且 SQL 已写出、非空 |
| `1` | 目录不存在/无匹配文件 / 任一 `tree` 子进程失败 / `tree_profile_link.py` 失败 / SQL 为空或写失败 |
| `2` | 参数缺失或非法（argparse 行为，如必填缺失） |

补充：子进程超时（124）/无法启动（127）等退出码只写进 `tree_batch_profile_error` 的
`exit=` 摘要，工具自身固定退出 1（`tree_batch_profile.py:39-42`）。

生成的 SQL 带一行统计注释（`-- package='code' tree_files=2 tree_classes=2 ...`），便于人工
核对，幂等键仍是 `package_profile.pkg`（[69-p72-tree-profile.md:34-40](69-p72-tree-profile.md)）。

### 2.4 sql_lint.py 参数

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--dir DIR` | 否 | 待检查 SQL 目录，默认 `doc/code-database`；相对路径按**仓库根**解析（`ROOT = parents[3]`，`sql_lint.py:43-45`、`:521-524`），与 CWD 无关 |
| `--glob PATTERN` | 否 | 文件名通配，默认 `*.sql`；只取普通文件、按文件名排序（`:502-506`） |
| `--strict` | 否 | warnings 也视为失败（`warnings>0` 时退出 1，`:551-557`） |

无参数调用即检查仓库内全部 SQL（smoke 就是这么用的，`smoke.ps1:1181-1182`）。
目录不存在 → `sql_lint_error: directory not found: <dir>`；无匹配文件 →
`sql_lint_error: no '*.sql' file found under <dir>`；均退出 1（`:524-531`）。

### 2.5 sql_lint 检查项

预处理（一个小型 SQL 词法层，不是完整解析器）：

1. **注释剥离**：`--`、`#` 行注释与 `/* */` 块注释（含 `/*! */`/`/*+ */` 提示注释）；
   字符串字面量/反引号标识符内的注释标记原样保留（`:113-134`）。
2. **语句切分**：按 `;`（或 `DELIMITER` 指定的分隔符）切分；单/双引号字符串与反引号标识符
   内的分隔符不切；`DELIMITER $$` 这类 mysql-client 命令被消费、不算语句；文件末尾无分隔符的
   残留语句也接受（`:98-182`）；空语句/纯注释片段忽略。
3. **字面量打码**：检查前把字符串/反引号内容替换为等长空格，`DROP`/`DELETE`/`ENGINE` 等
   关键字只有出现在语句结构里才命中（`mask_literals()` `:189-209`）。

逐语句检查（`check_statement()` `:476-482`）：

| 检查项 | 判定 | 级别 |
| --- | --- | --- |
| 括号配对 | `(`/`)` 不配平，或出现多余的 `)` | error |
| 引号/块注释闭合 | 字符串或 `/* */` 未闭合 | error |
| `CREATE TABLE` 表名 | 缺表名、缺列定义括号（`LIKE`/`AS SELECT` 形式除外） | error |
| `CREATE TABLE` 幂等 | 缺 `IF NOT EXISTS`（脚本不可重复执行） | warn |
| `CREATE TABLE` 引擎 | 缺 `ENGINE=` 或 `ENGINE=` 后没有引擎名 | error |
| `INSERT INTO` 表/列 | 缺表名；列清单条目不是合法标识符 | error |
| `INSERT INTO ... VALUES` | 有列清单时每行值数必须等于列数；无列清单时各行值数必须一致 | error |
| `INSERT ... SELECT/SET` | 没有固定 VALUES 元组，跳过行计数（只继续查 `ON DUPLICATE`） | 接受 |
| `ON DUPLICATE KEY UPDATE` | 缺 `UPDATE`/`KEY`、空赋值、赋值无值、`VALUES(...)` 里不是列名 | error |
| 尾随子句 | `INSERT ... VALUES (...) <未知子句>` | warn |
| `DROP DATABASE`、`TRUNCATE` | 危险语句 | error |
| `DELETE FROM` 无 `WHERE` | 全表删除 | warn |
| `GRANT`/`REVOKE` | 权限语句 | warn |
| 只读/结构语句 | `CREATE OR REPLACE VIEW`、`ALTER`、`USE`、`SET`、`SELECT`、`CALL`、`DROP PROCEDURE` 不检查 | 忽略 |

### 2.6 sql_lint 输出与退出码

- 每个问题一行（有则打印，文件内按语句顺序）：
  `sql_lint_issue file=<文件名> stmt=<语句序号> warn|error: <msg>`；文件级问题（读失败/非
  UTF-8）用 `stmt=0`（`:489-499`、`:545-549`）。
- 汇总行（每个文件检查完才累计，最后一行）：
  - 无 error：`sql_lint=ok files=N statements=M warnings=W`（`W>0` 也退出 0，除非 `--strict`）；
  - 失败：`sql_lint=fail files=N statements=M warnings=W errors=E`，退出 1
    （`--strict` 只有 warning 时 `errors=0` 也失败，`:551-557`）。
- 本机实测：仓库现有 11 个 SQL → `sql_lint=ok files=11 statements=145 warnings=0`（§3.3）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 无 error；或仅有 warning 且未给 `--strict` |
| `1` | 有 error；或 `--strict` 下有 warning；或目录不存在/无匹配 SQL 文件 |

### 2.7 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `tree_batch_profile.py:162-180` | `build_parser()` | 参数解析：`--cli/--kdb/--batch-dir/--glob/--package/--sql/--json-out-dir` |
| `tree_batch_profile.py:183-189` | `_matched_files()` | 目录枚举：排序 + 只取普通文件 |
| `tree_batch_profile.py:192-200` | `_prepare_json_path()` | 扫描前删除同名旧 JSON，使“存在即本次写出”成立 |
| `tree_batch_profile.py:203-217` | `_scan_file()` | 逐文件 `tree ... "" <json>`，打印 `tree_batch_profile_file=` |
| `tree_batch_profile.py:220-254` | `_link_profile()` | 调 `tree_profile_link.py`、解析 files/classes/functions/variables、校验 SQL 非空 |
| `tree_batch_profile.py:257-286` | `_run()` | 目录/JSON 目录/SQL 父目录准备、逐文件扫描、汇总行 |
| `tree_batch_profile.py:289-300` | `main()` | `StepError` → `tree_batch_profile_error` / 退出码 |
| `sql_lint.py:509-519` | `main()` / argparse | `--dir/--glob/--strict`、目录/文件枚举与退出码 |
| `sql_lint.py:98-182` | `split_statements()` | 注释剥离、字符串感知分号切分、`DELIMITER` 处理 |
| `sql_lint.py:189-209` | `mask_literals()` | 字符串/反引号内容打码，避免字面量误命中关键字 |
| `sql_lint.py:273-286` | `check_parens()` | 括号配对 |
| `sql_lint.py:302-336` | `check_create_table()` | 表名/列定义/`IF NOT EXISTS`/`ENGINE=` |
| `sql_lint.py:380-473` | `check_insert()` | 列清单、`VALUES` 行值与列数、`ON DUPLICATE` 入口 |
| `sql_lint.py:339-377` | `check_on_duplicate()` | `ON DUPLICATE KEY UPDATE` 赋值形状 |
| `sql_lint.py:289-299` | `check_danger()` | `DROP DATABASE`/`TRUNCATE`/`DELETE` 无 WHERE/`GRANT`/`REVOKE` |
| `sql_lint.py:551-557` | 汇总与退出码 | `sql_lint=ok` / `sql_lint=fail`（strict） |
| `ai/code-package/validation/smoke.ps1:1165-1182` | 新增 4 项断言 | tree 批量画像 2 项 + 空目录 + SQL lint |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。示例与 smoke 用例一一对应（`smoke.ps1:1165-1182`）。

### 3.1 tree_batch_profile 批量 2 文件（smoke `tree batch profile`）

```powershell
$here = 'ai\code-package\validation'
$dir = Join-Path $env:TEMP 'p91_tree_profile'
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\tree_sample.cpp') $dir
Copy-Item (Join-Path $here 'samples\tree_ctor.cpp') $dir
$sql = Join-Path $env:TEMP 'p91_profile.sql'

python ai\code-package\tools\tree_batch_profile.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $dir --package code --sql $sql
```

期望：退出 0；输出含 `tree_batch_profile=ok files=2`；`$sql` 存在且文本含 `'code'` 与
`tree_functions`（`smoke.ps1:1172-1174`）。按 P72/P83 统计口径预期
`classes=2 functions=2 variables=3`（§2.3）。本机实测（doc-worker17）：

```text
tree_batch_profile_file=tree_ctor.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_ctor.cpp.tree.json
tree_batch_profile_file=tree_sample.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree.json
tree_batch_profile=ok files=2 classes=2 functions=2 variables=3 sql=C:\Users\PC\AppData\Local\Temp\p91_docw17_profile.sql
```

### 3.2 空目录（smoke `tree batch profile empty`）

```powershell
$empty = Join-Path $env:TEMP 'p91_tree_profile_empty'
New-Item -ItemType Directory -Path $empty -Force | Out-Null
python ai\code-package\tools\tree_batch_profile.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $empty --package code --sql $sql
```

期望：退出非 0（smoke 只断言退出码，`smoke.ps1:1175-1178`），打印
`tree_batch_profile_error` 摘要。本机实测（doc-worker17）：

```text
tree_batch_profile_error: no files matched *.cpp in C:\Users\PC\AppData\Local\Temp\p91_docw17_tbp_empty
```

### 3.3 sql_lint 全量（smoke `sql lint ok`）

```powershell
python ai\code-package\tools\sql_lint.py          # 等价于 --dir doc/code-database --glob *.sql
```

期望：退出 0；汇总行 `sql_lint=ok files=11 statements=145 warnings=0`（当前 SQL 集 11 个文件，
见 §1.3）。本机实测（doc-worker17）：

```text
sql_lint=ok files=11 statements=145 warnings=0
```

`--strict` 同输入也退出 0（无 warning），见 §3.4 的 warning 样例。

### 3.4 sql_lint 坏样例（自测用）

```powershell
$badDir = Join-Path $env:TEMP 'p91_bad_sql'
New-Item -ItemType Directory -Path $badDir -Force | Out-Null
@'
CREATE TABLE IF NOT EXISTS `t` (`id` INT;
INSERT INTO `t` (`id`) VALUES (1, 2);
DROP DATABASE `x`;
DELETE FROM `t`;
GRANT ALL ON *.* TO 'u'@'%';
'@ | Set-Content -Encoding utf8 (Join-Path $badDir 'p91_bad.sql')
python ai\code-package\tools\sql_lint.py --dir $badDir --glob '*.sql'
```

期望：退出 1，逐语句 `sql_lint_issue` + 汇总 `errors=4 warnings=2`。本机实测（doc-worker17）：

```text
sql_lint_issue file=p91_bad.sql stmt=1 error: unbalanced parentheses: 1 unclosed '('
sql_lint_issue file=p91_bad.sql stmt=1 error: CREATE TABLE `t`: missing ENGINE= clause
sql_lint_issue file=p91_bad.sql stmt=2 error: INSERT INTO `t`: row 1 has 2 values, 1 columns
sql_lint_issue file=p91_bad.sql stmt=3 error: DROP DATABASE is destructive
sql_lint_issue file=p91_bad.sql stmt=4 warn: DELETE FROM without WHERE clause
sql_lint_issue file=p91_bad.sql stmt=5 warn: GRANT changes privileges
sql_lint=fail files=1 statements=5 warnings=2 errors=4
```

warning-only 与 `--strict`（本机实测）：

```powershell
# CREATE TABLE `t` (`id` INT) ENGINE=InnoDB;  → 只有 warn: without IF NOT EXISTS
python ai\code-package\tools\sql_lint.py --dir $env:TEMP --glob 'p91_warn.sql'
# → sql_lint_issue file=p91_warn.sql stmt=1 warn: CREATE TABLE without IF NOT EXISTS (script is not rerunnable)
#   sql_lint=ok files=1 statements=1 warnings=1     （退出 0）
python ai\code-package\tools\sql_lint.py --dir $env:TEMP --glob 'p91_warn.sql' --strict
# → sql_lint=fail files=1 statements=1 warnings=1 errors=0   （退出 1）
```

注意：坏样例放 TEMP 并显式 `--dir/--glob`，避免污染 `doc/code-database/*.sql` 与 smoke。
PowerShell 写含反引号的 SQL 时要用**单引号 here-string**（`@' ... '@`），双引号字符串会把
`` ` `` 当转义符吞掉列名/表名，样例就会变成无效 SQL。

### 3.5 失败处理（tree_batch_profile，本机实测）

```powershell
# 目录不存在 → tree_batch_profile_error: batch dir not found: ...，退出 1
python ai\code-package\tools\tree_batch_profile.py --cli ... --kdb ... `
  --batch-dir (Join-Path $env:TEMP 'nope') --package code --sql $sql
# 非法包名：逐文件 tree 先跑完，link 阶段失败 → step=tree_profile_link，退出 1
python ai\code-package\tools\tree_batch_profile.py ... --package 'bad pkg' ...
```

实测输出：

```text
tree_batch_profile_error: batch dir not found: C:\Users\PC\AppData\Local\Temp\p91_docw17_nope

tree_batch_profile_file=tree_ctor.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_ctor.cpp.tree.json
tree_batch_profile_file=tree_sample.cpp ok json=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree.json
tree_batch_profile_error: step=tree_profile_link exit=1: tree_profile_link_error: invalid package 'bad pkg'
```

注意：非法包名时**逐文件 `tree` 已经执行并写出 JSON**，失败发生在最后的 link 阶段；失败不删除
已生成的 JSON/SQL（§5）。

## 4. 验证

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮无 C++ 改动） | **0/0；build_gen 未涉及** |
| `smoke.ps1` 全量 | P90 471 + 新增 4 项 = 475，`fail=0` | **pass=475 fail=0** |
| smoke `tree batch profile`（`smoke.ps1:1172`） | 退出 0，SQL 已创建，输出含 `tree_batch_profile=ok files=2` | **PASS** |
| smoke `tree batch profile sql`（`:1173-1174`） | SQL 文本含 `'code'` 与 `tree_functions` | 本机等价断言 PASS（doc-worker17：`contains_code=True contains_tree_functions=True`） |
| smoke `tree batch profile empty`（`:1175-1178`） | 退出非 0 | 本机等价命令 PASS（doc-worker17：退出 1，§3.2） |
| smoke `sql lint ok`（`:1181-1182`） | 退出 0 | 本机等价命令 PASS（doc-worker17：`sql_lint=ok files=11 statements=145 warnings=0`） |
| `capability_check.py` | `capability=ok total=28 supported=26 partial=0 planned=2` | 实测（doc-worker17 自测）：`capability=ok total=28 supported=26 partial=0 planned=2` |
| `json.load(capability.json)` | JSON 合法、items=28 | 实测（doc-worker17 自测）：`json=ok items=28` |

本次（doc-worker17）capability 自测输出：

```text
json=ok items=28
capability=ok total=28 supported=26 partial=0 planned=2
```

> 说明：`tree_batch_profile` 不新增语言/树能力，只把 P72 已有聚合接到批量入口，因此
> capability **不新增该条目**，只给 `tree-languages` 与 `tree-flow` 的 note 追加
> `; tree_batch_profile (P91)`；`sql_lint` 属于 code database 工具层、当前仅计划态，新增一条
> `{"construct": "sql-lint", "status": "planned", ...}`（条目数 27 → 28，`planned` 1 → 2）；
> Lead 在 smoke/build 通过后可将 `sql-lint` 升级为 supported 并补 sample/smoke 标签。

## 5. 限制（如实）

- **无 MySQL 执行**：`tree_batch_profile.py` 只生成离线幂等 `INSERT` 文本，`sql_lint.py` 只做
  文本/结构校验；不连数据库、不建表、不执行 UPSERT，生成的 SQL 仍未在 MySQL 8 实例验证
  （P70/P72/P82/P90 限制延续，[87-p90-flow-batch.md:418-419](87-p90-flow-batch.md)）。
- **sql_lint 是词法/结构级检查**：支持 `--`/`#` 行注释、`/* */` 块注释（含 `/*! */`/`/*+ */`）、
  单/双引号与反引号内的分隔符保护、`DELIMITER` 处理（存储过程体），但它不是完整 MySQL 解析器：
  不校验语义、字符集、索引、外键、跨文件列一致性，也不模拟执行——`INSERT ... SELECT/SET`
  只跳过行计数，嵌套注释/异常转义等边界仍需实测确认。
- **诊断只有语句序号**：问题行给 `file` + `stmt`（文件内第几条语句），没有行列号；文件级问题
  （读失败/非 UTF-8）用 `stmt=0`，定位仍需人工回看源文件。
- **列数一致性只在有显式列清单时严格**：无列清单的 `INSERT INTO t VALUES (...)` 只能检查
  “各行值数是否一致”，无法判断是否等于表列数；`ON DUPLICATE KEY UPDATE` 只查赋值形状，
  不校验列是否存在于表。
- **`CREATE TABLE` 缺 `IF NOT EXISTS` 只是 warning**：现有 145 条语句扫描 `warnings=0`，
  但若新增非幂等建表，默认 `sql_lint=ok` 仍会通过，必须 `--strict` 才失败。
- **只扫 `*.sql` 文本，不检查 kdb/生成 JSON**：kdb↔SQL 同步仍由 `kdb_sql_sync.py` /
  `tree_profile_check.py` 等专门工具负责，`sql_lint` 不替代它们，也不校验
  `tree_batch_profile` 生成的 SQL 与 `package_profile` 表结构的列一致性（P92 建议）。
- **warnings 默认不失败**：`DELETE FROM` 无 `WHERE`、`GRANT/REVOKE` 只是 warning，CI 不解析
  `warnings=` 会漏报；`--strict` 才把 warning 升级为失败。
- **tree_batch_profile 串行、临时 JSON**：逐文件串行（每文件 1 个 `tree` 子进程 + 1 次 link），
  大目录耗时线性增长；每文件 JSON 默认落系统 TEMP、文件名只取 `<basename>.tree.json`，
  不同目录同名源文件会互撞覆盖，工具不清理/不归档临时 JSON（需要留存时显式给
  `--json-out-dir`）。
- **失败不回收中间产物**：`--package` 合法性由最后的 `tree_profile_link.py` 校验，非法包名时
  逐文件 `tree` 已经执行、JSON 与 SQL 中间文件可能已写出；失败路径不删除旧 JSON/SQL 与本次
  已生成的文件，重跑靠“扫描前删除同名 JSON + 幂等 SQL”覆盖（§3.5）。
- **SQL 写失败前不校验**：`--sql` 的父目录会自动创建，之后由 `tree_profile_link.py` 写文件；
  写失败只报 `tree_profile_link_error`，已扫描的 JSON 保留。
- **统计口径来自 tree JSON 快照**：`classes/functions/variables` 只数容器类/Function/Variable
  节点（`tree_profile_link.py:15-51`），**不含** Parameter/Constructor/Destructor；`tree_files`
  = 本次喂给 link 的 JSON 数（文件数），重复文件不去重。
- **`--glob` 交给 `Path.glob`**：默认 `*.cpp` 只匹配 `--batch-dir` 的直接子项（不递归，除非
  模式带 `**/`）；只取普通文件；通配语义/大小写随平台。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致）。

## 6. 下一轮建议（P92）

1. **SQL 模板列一致性**：让 `sql_lint` 从 `CREATE TABLE` 抽列清单，与同库文件里的
   `INSERT INTO ... (列...)`/`VALUES`/`ON DUPLICATE KEY UPDATE` 交叉比对（列名、列数、
   是否遗漏新列），把“表结构漂移”从人工 review 变成 CI 可发现的问题。
2. **SQLite 内存模拟导入**：把 `code_v3_*.sql` 的 MySQL 语法子集（反引号、`ENGINE=InnoDB`、
   `ON DUPLICATE KEY UPDATE` 等）翻译后在 `sqlite3` 内存库建表并真正导入本轮生成的 INSERT，
   补“无 MySQL 也执行一次”的缺口（需实测确认可行性）。
3. **help 覆盖 tools**：补 `help tools` 数据主题（`tree_batch_profile`/`sql_lint`/`tree_flow`/
   `opt_flow` 等 Python 工具用法），沿用 P89/P90 的数据驱动 help 白名单扩展方式
   （[87-p90-flow-batch.md:437-439](87-p90-flow-batch.md)）。
4. **可选小项**：`tree_batch_profile --json` 固定 schema（`tree_batch_profile/1`）；
   `sql_lint --json` 结构化问题列表；批量并发（有界 `ThreadPoolExecutor`）；
   `sql_lint` 与 `doc_links_check.py` 等一并纳入统一 `tools_check` 门禁脚本。

## 7. 版本（占位）

- 新增：`ai/code-package/tools/tree_batch_profile.py`（304 行，batchprofile-worker，task-54）
- 新增：`ai/code-package/tools/sql_lint.py`（561 行，sqllint-worker，task-55）
- 文档：`doc/code-database/88-p91-batch-profile-sqllint.md`（本文，doc-worker17）
- capability：`tree-languages`/`tree-flow` note 追加 `; tree_batch_profile (P91)`，新增
  `sql-lint` planned 条目（27 → 28 条；实测 `capability=ok total=28 supported=26 partial=0
  planned=2`、`json=ok items=28`）
- smoke：P90 471 + 新增 4 项 → **实测 475/475 PASS**
- build：**0 error / 0 warning**
- commit：`Add batch tree profile and SQL lint tools`
- tag：`code-package-p91`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| batchprofile-worker | `tree_batch_profile.py`（批量 `tree` JSON + `tree_profile_link.py` + SQL 非空校验、成功/失败行与退出码） | `ai/code-package/tools/tree_batch_profile.py` |
| sqllint-worker | `sql_lint.py`（注释剥离/语句切分/结构检查/危险语句/汇总与退出码） | `ai/code-package/tools/sql_lint.py` |
| doc-worker17 | 本文档 + capability note/新条目 | `doc/code-database/88-p91-batch-profile-sqllint.md`、`ai/code-package/validation/capability.json` |
| Lead | smoke 4 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（两个新工具文件互不引用对方的内部符号，只在运行期以子进程调用共享
`tree_profile_link.py`）；文档只读代码与既有文档；Lead 统一构建与回归。
