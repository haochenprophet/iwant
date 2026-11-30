# 102 P105：本机 MySQL 8 连通与 mysql-smoke 升级（planned → supported）

> 前置：P96 的 `mysql_smoke.py` 与 skipped 语义（[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md)）、
> P104 交付收尾的债务 1「MySQL 从未真实执行」与维护入口 §5.1「凭据后升级 `mysql-smoke`」
> （[101-p104-delivery-close.md](101-p104-delivery-close.md)）、P103 冻结审计
> （[100-p103-freeze.md](100-p103-freeze.md)）、冻结期操作守则
> （[101:205-208](101-p104-delivery-close.md)）。
> P104 §2 把「MySQL 凭据/跨平台等环境类接入」列为冻结期**允许**的维护动作
> （[101:78](101-p104-delivery-close.md)），因此本轮不解冻功能语义，只做环境接入 + 修复 +
> 文档/能力矩阵同步。
> 时间：2026-11-30 23:30–23:55（Asia/Shanghai）　环境：Windows + MySQL **8.0.28**
> （`MySQL80` 服务运行中）+ 客户端
> `C:\Program Files\MySQL\MySQL Server 8.0\bin\mysql.exe`（**不在 PATH**）+ Python 3.12。
> 性质：**只改 2 个文件**（新建本文 + `capability.json` 的 `mysql-smoke` 条目）；**不改**
> `src/`、`smoke.ps1`、`mysql_smoke.py`、SQL、动作表、README/AGENTS，不做 git 操作。
> `mysql_smoke.py` 的 3 处修复、`code_v2.sql` 索引兼容与 `smoke.ps1` 新增断言由 Lead 完成
> （§3/§4/§10）。

## 1. 背景：工具早就有，真实 MySQL 路径一直是 planned

### 1.1 P96 只跑通了 skipped 分支

- P96 新增 `ai/code-package/tools/mysql_smoke.py`：检测 `mysql` 客户端 → `SELECT 1` 探测 →
  建库 → 逐文件喂 SQL → schema 断言；无客户端/连不上显式 `mysql_smoke=skipped` 且 exit 0
  （[93:159-241](93-p96-tools-check-mysql.md)）。
- 当时开发环境没有 MySQL 凭据，**成功路径只用 mock mysql 客户端验证**（命令行构造 /
  `MYSQL_PWD` 传递 / 执行顺序 / 断言输出），真实服务器执行明确写着「需实测确认」
  （[93:214-216](93-p96-tools-check-mysql.md)；`mysql_smoke.py:49-54`）。
- CI/smoke 只断言缺客户端跳过：`Check 'mysql smoke skipped'`（`smoke.ps1:1217-1218`），
  因此 `capability.json` 里 `mysql-smoke` 一直是 `planned`
  （[93:236-237](93-p96-tools-check-mysql.md)）。

### 1.2 P104 把它登记为交付债务 + 升级路径

- P104 债务 1：「MySQL 从未真实执行」——11 个 SQL、5 类 tree 查询只在 SQLite/离线校验，
  `ENUM`/`ENGINE`/`CHARSET`/`ON DUPLICATE` 的真实语义未验证
  （[101:148](101-p104-delivery-close.md)）。
- P104 §5.1 给出升级步骤：提供实例与凭据 → 跑 `mysql_smoke.py` 期望
  `mysql_smoke=ok database=<db> files=N tables=T` → 升级 capability 并补断言
  （[101:168-176](101-p104-delivery-close.md)）。
- P104 债务 10 同时提醒「SQLite 通过 ≠ MySQL 通过」（[101:157](101-p104-delivery-close.md)）。

### 1.3 直接跑默认库会污染真实 `code` 库

- SQL 文件把库名写死在文件里：``CREATE DATABASE IF NOT EXISTS `code` ``（`code_v2.sql:8-9`）、
  ``USE `code`;``（`code_v2.sql:10`、`code_v3_selfgen.sql:6`，反引号包住的 `code`）。
  另外 `code_v2_migrate.sql:6` 也有 ``USE `code`;``，但它默认不执行（legacy 视图依赖
  bootstrap 不建的表，`mysql_smoke.py:36-37`）。
- 因此即使传 `--database code_smoke_p105`，客户端读到文件里的 `USE code` 后会切到**真实
  `code` 库**，后面 68 个 `CREATE TABLE` 会写进正式库；`--drop-database` 只删一次性库、
  不会回滚真实库。
- 本机真实 `code` 库当时有 **7 张 BASE TABLE**（Lead 实测），是不该被冒烟写入的资产 →
  必须先做隔离。

## 2. 发现：服务在本机，凭据在同机 patent-sys 仓库

### 2.1 本机环境（doc-worker31 只读复核，2026-11-30 23:44）

```text
client_exists=True  C:\Program Files\MySQL\MySQL Server 8.0\bin\mysql.exe (FileVersion 8.0.28.0)
mysql_in_path=False
service=MySQL80 status=Running
```

- 客户端**不在 PATH**：直接跑 `python ai\code-package\tools\mysql_smoke.py` 会走
  `skipped reason=mysql client not found`（与 CI 同构，`mysql_smoke.py:491-493`）；
  真实跑必须先注入 PATH（§5.1）。
- 服务端 8.0.28 在 3306 监听（TCP，`Test-NetConnection 127.0.0.1:3306` 实测 `TcpTestSucceeded=True`）；
  `mysql_smoke` 固定 `--protocol=TCP`（`mysql_smoke.py:237-241`），本机 localhost 可连。

### 2.2 凭据来源（只写位置，不复制凭据）

- 本机可用账号来自**同机另一个部署仓库**的文件：
  `E:\github\patent-sys\material\class\mysql.php`（仓库外文件，不属于 `iwant`，也不入库）。
- Lead 用该文件里的 localhost 账号实测：`SHOW DATABASES`、`SELECT 1` 通过，建库/删库/建表/
  建视图/插入种子所需权限足够。
- **本文与本仓库不复制用户名、密码或任何凭据字段**；使用方式见 §5（只经环境变量传给
  `mysql_smoke.py`，脚本再把密码放进子进程 `MYSQL_PWD`，见 `mysql_smoke.py:39-47`）。

### 2.3 升级判据

- `mysql-smoke` 升 supported 的依据是**真实 MySQL 8 执行成功**（隔离库、10 个 SQL 文件、
  68 张表、exit 0），不是文档或 mock；
- 同时保留「无客户端 → skipped exit 0」语义，CI 不因环境缺 MySQL 变红；
- capability 只翻状态、不加条目（34 条不变）。

## 3. 修复（Lead；以本机当前代码为准）

### 3.1 `--isolate-database`：把硬编码 `code` 改写到一次性库

- 新增参数（`mysql_smoke.py:461-465`）：`--isolate-database`，在**内存里**把已载入 SQL 的
  ``USE `code`;`` 与 ``CREATE DATABASE IF NOT EXISTS `code` `` 改写为 `--database` 目标库
  （`rewrite_canonical_database()`，`mysql_smoke.py:322-338`；调用点 `:484-485`）。
- 只匹配规范形式（大小写不敏感）：``USE\s+`code`\s*;`` 与
  ``CREATE\s+DATABASE\s+IF\s+NOT\s+EXISTS\s+`code` ``（`:330-331`），其它库名不动。
- **不落盘**：改写后的 bytes 只走子进程 stdin（`run_sql_files()` `:341-350`），
  不改 SQL 文件本身，也不影响 `sql_lint`/`sql_schema_check` 的离线口径（§7 计数不变）。
- 用法约束：必须配一次性 `--database`（推荐 `code_smoke_*`）+ `--drop-database`
  （`--drop-database` 只接受 `code_smoke` 前缀，`:480-483`），避免隔离指向非一次性库。

### 3.2 `verify_schema` 缺 `--database`：DATABASE() 为 NULL

- 断言查询靠 `DATABASE()` 限定目标库：`_columns()`（`:373-378`）、表/视图查询
  （`:383-386`、`:394-397`）；`help_text`/`opt_run`/种子计数（`:409-433`）直接
  `SELECT ... FROM <table>`。
- 修复前 `main()` 把**不带** `--database` 的 `cmd` 传进 `verify_schema()`，
  `information_schema` 查询的 `DATABASE()` 为 NULL → `actual` 为空 →
  报 `assert tables: missing=... loaded=0`（`verify_schema()` 首段 `:381-391`）。
- 修复后 `main()` 先建 `db_cmd = cmd + ["--database", database]`（`:503`），
  `run_sql_files` 与 `verify_schema` 都用它（`:505-506`）；函数签名与断言内容不变（`:381`）。
- 该 bug 在 mock 自测里不可见：mock 返回固定输出，真实 MySQL 才暴露。

### 3.3 `DROP DATABASE` 超时 20s → 300s

- `drop_database()` 的超时改为 `SQL_TIMEOUT_SECONDS`（300s，`:306`；常量 `:104`），
  原先用的是连接探测的 20s 上限（`CONNECT_TIMEOUT_LIMIT`，`:103`）。
- 原因：MySQL 8 冷启动/首次删库可能超过 20s，否则删库超时会把已经跑通的冒烟判成 failed
  （失败路径先用 `drop_database_quietly()` best-effort 再抛原错，`:314-319`）。

### 3.4 `code_v2.sql` 索引超 MySQL 8 的 3072 字节上限

- 原 `source_file` 的唯一键 `uk_source_path (project_id, path(1024))`：`path` 是
  `VARCHAR(1024)`（`code_v2.sql:258`），utf8mb4 下 1024×4 = 4096 字节 > InnoDB 3072 字节
  索引上限 → MySQL 8 建表报 `ERROR 1071 (42000): Specified key was too long`；
  SQLite 模拟与离线 lint 都发现不了（「SQLite 通过 ≠ MySQL 通过」的实例）。
- 修复：索引前缀改为 `path(191)`（191×4 = 764 < 3072），并在同一行加注释
  `/* MySQL 8 InnoDB: 191*4=764 < 3072-byte index limit */`（`code_v2.sql:267`）；
  `path` 列本身仍是 `VARCHAR(1024)`，只缩短索引前缀。
- 代价：唯一性只对前 191 个**字符**生效（§8），`sql_lint`/`sql_schema_check` 计数不变
  （11 文件 145 语句 / 68 表 91 引用，§7 实测）。

## 4. 实测证据（Lead，2026-11-30）

### 4.1 隔离冒烟输出

等效命令（凭据值来自 `mysql.php`，不落命令行）：

```powershell
$env:Path = 'C:\Program Files\MySQL\MySQL Server 8.0\bin;' + $env:Path
$env:MYSQL_HOST = 'localhost'
$env:MYSQL_USER = '<见 patent-sys/material/class/mysql.php>'
$env:MYSQL_PASSWORD = '<见 patent-sys/material/class/mysql.php>'
python ai\code-package\tools\mysql_smoke.py --database code_smoke_p105 --isolate-database --drop-database
```

实测输出（exit 0）：

```text
mysql_smoke=ok database=code_smoke_p105 files=10 tables=68
```

- `files=10`：11 个 SQL 减去默认不执行的 `code_v2_migrate.sql`（`mysql_smoke.py:36-37`、
  `:180-187`），即 `code_v2.sql` + `code_v3_selfgen.sql` + 其余 8 个 `code_v3_*.sql`。
- `tables=68`：目标库 `information_schema` 的 BASE TABLE 总数（`verify_schema()`
  `:381-391`、`:434`），与 10 个文件里的 68 个 `CREATE TABLE`（code_v2 33 + selfgen 28 +
  7 个 v3 各 1）一致。
- 断言全过：68 表/视图存在、`code_tree_node` 含 `path/line/col/depth`、`help_text` 11 个主题、
  `opt_run` 13 个导入列、`language`/`token_type`/`tree_languages` 种子行数下限
  （`verify_schema()` `:393-433`）。
- 只读模板顺带执行：默认序列包含
  [code_v3_tree_query.sql](code_v3_tree_query.sql)（5 条 SELECT 模板），说明这些模板在
  MySQL 8 上语法可执行。

### 4.2 真实 `code` 库未变

- 冒烟前后对真实库计数一致：`code` 库 BASE TABLE = **7**（没有把 68 张表写进正式库）。
- 这同时证明 §3.1 的 ``USE `code`;`` 改写真实生效：若未改写，`code_v2.sql` 执行的第一句
  就会切到真实库，计数会变成 7 + 68 级别。

### 4.3 临时库已删除

- `--drop-database` 删除 `code_smoke_p105`；`information_schema.schemata` 中已无该库，
  本机没有残留冒烟库。

### 4.4 smoke 新增断言（Lead，`smoke.ps1`）

- `smoke.ps1:1254-1255` 新增 `mysql smoke isolate rewrite`：直接 `import mysql_smoke`，
  断言 `rewrite_canonical_database()` 把 ``USE `code`;`` 改写成 ``USE `code_smoke_x`;``，
  且原 ``USE `code`;`` 不再存在。无 MySQL 客户端的环境也能覆盖隔离逻辑。
- 原有 `mysql smoke skipped`（`smoke.ps1:1217-1218`）保留：无客户端时仍 skipped + exit 0。
- 断言总数 497 → **498**（P104 基线 497，本轮 +1；doc-worker31 本机计数
  `smoke.ps1` 的 `Check` 调用 = 498，与期望 `pass=498` 一致）。

### 4.5 未验证（需实测确认）

- `code_v2_migrate.sql` 仍未执行（legacy 视图依赖 bootstrap 不建的表，
  `mysql_smoke.py:36-37`），迁移路径在 MySQL 8 上仍是空白。
- `code_v3_tree_query.sql` 的 5 条模板只验证**语法可执行**；与 `tree_sql_query`/SQLite 模拟的
  **结果值对齐**未做（P104 债务 10 的剩余部分）。
- 默认 `--database code`（不隔离）装载正式库未跑；本轮刻意避开以免污染（§9 第 6 条可选）。
- 只测了 MySQL **8.0.28** + Windows；版本/平台回归见 §9。

## 5. 使用示例

> 以下命令在仓库根 `E:\github\iwant` 执行；凭据值一律不写进文档/命令行/仓库。

### 5.1 客户端不在 PATH 时先注入

```powershell
$env:Path = 'C:\Program Files\MySQL\MySQL Server 8.0\bin;' + $env:Path
mysql --version    # 期望 mysql  Ver 8.0.28；只影响当前 PowerShell 会话
```

### 5.2 凭据只走环境变量

```powershell
$env:MYSQL_HOST = '127.0.0.1'                                  # 或 localhost
$env:MYSQL_USER = '<见 E:\github\patent-sys\material\class\mysql.php>'
$env:MYSQL_PASSWORD = '<见 E:\github\patent-sys\material\class\mysql.php>'
```

- `mysql_smoke.py` 的密码默认取 `MYSQL_PASSWORD`/`MYSQL_PWD`（`mysql_smoke.py:141-147`），
  只写进子进程 `MYSQL_PWD`，绝不进 mysql 命令行（`:227-241`）。
- 不建议用 `--password` 启动脚本本身：那会让密码出现在 `mysql_smoke` 自己的 argv 里
  （P96 §5 的限制）。

### 5.3 隔离冒烟（P105 实测同款）

```powershell
python ai\code-package\tools\mysql_smoke.py --database code_smoke_p105 --isolate-database --drop-database
# 期望：mysql_smoke=ok database=code_smoke_p105 files=10 tables=68（exit 0）
```

- `--isolate-database` 把文件里的 `USE code`/`CREATE DATABASE code` 改写为目标库；
- `--drop-database` 跑完（成功或失败）删库，且只接受 `code_smoke*` 前缀
  （`mysql_smoke.py:480-483`）；
- 库名建议带轮次后缀（如 `code_smoke_p106`），便于在 `schemata` 里辨认。

### 5.4 最小冒烟、防误删与无客户端

```powershell
# 只跑基础 schema（1 文件）
python ai\code-package\tools\mysql_smoke.py --database code_smoke_p105 --isolate-database --files code_v2.sql --drop-database
# → mysql_smoke=ok database=code_smoke_p105 files=1 tables=33

# 防误删：正式库名被拒绝（无需 MySQL 客户端也会先报错，exit 1）
python ai\code-package\tools\mysql_smoke.py --database code --drop-database
# → mysql_smoke_error: --drop-database requires a throw-away database starting with 'code_smoke', got 'code' ...

# 无客户端（CI 同款）：skipped + exit 0
python ai\code-package\tools\mysql_smoke.py
# → mysql_smoke=skipped reason=mysql client not found
```

## 6. capability 升级与自测

### 6.1 条目变化（`capability.json:35`）

| 字段 | P104（planned） | P105（supported） |
| --- | --- | --- |
| `status` | `planned` | `supported` |
| `sample` | 空 | `../../../ai/code-package/tools/mysql_smoke.py`（相对 `ai/code-package/validation/` 解析，与 `tools-check` 条目同规则，`capability_check.py:45`） |
| `smoke` | 空 | `mysql smoke skipped`（`smoke.ps1:1218` 字符串匹配，`capability_check.py:49`） |
| `note` | P96 mock-only、needs measurement | P105 实测证据：ok 行、隔离改写、verify_schema、drop 超时、`path(191)`、无客户端 skipped |

- 条目数**保持 34**：`supported` 33 → 34、`partial` 0、`planned` 1 → 0。
- 诚实说明：`smoke` 标签指向 skip 分支，CI 仍不跑真实 MySQL；`supported` 的依据是 §4 的
  手工真实执行，capability 判据仍是「sample 存在 + smoke 标签字符串存在」
  （P104 债务 7 未变）。

### 6.2 自测（doc-worker31 本机实测）

```powershell
python -c "import json; d=json.load(open(r'ai/code-package/validation/capability.json',encoding='utf-8')); print('json=ok items='+str(len(d['items'])))"
python ai\code-package\tools\capability_check.py
```

```text
json=ok items=34
statuses={'supported': 34, 'partial': 0, 'planned': 0}
capability=ok total=34 supported=34 partial=0 planned=0
```

## 7. 验证

```powershell
powershell -File ai\code-package\validation\build.ps1
powershell -File ai\code-package\validation\build_gen.ps1
powershell -File ai\code-package\validation\smoke.ps1      # 期望 pass=498 fail=0
python ai\code-package\tools\capability_check.py
python ai\code-package\tools\sql_lint.py
python ai\code-package\tools\sql_schema_check.py
python ai\code-package\tools\doc_links_check.py
python ai\code-package\tools\tools_check.py
```

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `json.load(capability.json)` | items=34、34/0/0 | **items=34、34/0/0（§6.2，doc-worker31）** |
| `capability_check.py` | `total=34 supported=34 partial=0 planned=0` | **同上** |
| `sql_lint.py` | 11 文件 145 语句 warnings=0（§3.4 只改索引前缀与注释） | **`sql_lint=ok files=11 statements=145 warnings=0`（doc-worker31）** |
| `sql_schema_check.py` | 68 表 91 引用 skipped=0 | **`sql_schema_check=ok tables=68 refs=91 skipped=0`（doc-worker31）** |
| `doc_links_check.py` | 本文加入后 broken=0 | **`doc_links=ok files=107 links=592`（§7.1，doc-worker31）** |
| `mysql_smoke.py` 隔离实测 | `mysql_smoke=ok database=code_smoke_p105 files=10 tables=68`、exit 0 | **Lead 实测（§4.1）** |
| 真实 `code` 库计数 | 前后均 7 表 | **Lead 实测（§4.2）** |
| `smoke.ps1` 全量 | 497 → **498**、fail=0 | **pass=498 fail=0（实测）** |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning | **0/0（实测）** |
| `tools_check.py` | checkers=16 failed=0 skipped=0（P99 动态发现，含 `capability_check`/`doc_links_check`） | **`tools_check=ok checkers=16 failed=0 skipped=0`（doc-worker31）** |

> 「Lead 实测」项为 Lead 在 2026-11-30 本机跑出的证据（本任务未重跑，避免读取凭据与争用
> 共享 exe）；build/smoke 属集成类证据，由 Lead 回填。

### 7.1 doc_links_check

```text
doc_links=ok files=107 links=592
```

（exit 0；checker 只在有坏链时才打印 `doc_link_broken:` 行，`doc_links_check.py:53-59`。）

## 8. 限制（如实）

- **凭据不入库、不入文档**：本文只写 `mysql.php` 的位置；`patent-sys` 是本机外部仓库路径，
  换机器/CI 不可用，凭据需由 CI secrets 提供。任何情况下不要用 `--password` 传参。
- **CI 无客户端时仍 skipped**：smoke 只断言 `mysql_smoke=skipped` 与隔离改写单测（§4.4），
  真实连通/执行不在 CI 覆盖；`supported` 的证明来自本机手工执行。
- **只验证 MySQL 8.0.28 + Windows**：`ENUM`/`CHARSET`/`DATETIME` 默认值、`-N -B -e` 输出格式、
  `sql_mode` 均随版本/服务器配置变化，未做多版本兼容；Linux 未回归。
- **`path(191)` 前缀索引的语义代价**：唯一性只对 `path` 前 191 个字符生效；两个路径若前 191
  字符相同（超长路径）真实导入会撞唯一键。当前 `tree_import`/`source_file` 未用到该表
  （§4 冒烟只建表插种子），但这是 schema 层的真实约束。
- **`--isolate-database` 只改写规范 `code` 形式**：`code_v2.sql`/`code_v3_selfgen.sql` 的
  ``USE `code`;``、``CREATE DATABASE IF NOT EXISTS `code` `` 会被改写；其它硬编码库名
  （若未来新增）不改写。改写不写回 SQL 文件，离线 checker 看不到隔离行为。
- **隔离断言只覆盖 USE**：`smoke.ps1:1254-1255` 断言 ``USE `code`;`` 改写；
  ``CREATE DATABASE `code` `` 改写由真实跑的「`code` 库计数不变」间接证明，无独立单测。
- **`code_v2_migrate.sql` 仍未跑**：迁移/legacy 视图在 MySQL 8 上依然未验证。
- **结果值未对齐**：5 条 tree 查询模板只证明 MySQL 8 可执行，未与 SQLite/`tree_sql_query`
  输出逐行对照（P104 债务 10 未完全关闭）。
- **`mysql_smoke.py` 文档滞后**：脚本 docstring 仍是 P96 的 mock-only 声明
  （`mysql_smoke.py:49-54`），`--isolate-database` 只出现在 argparse help（`:461-465`），
  用法段没同步——改 docstring 属实现方写域，本轮未改（§9 第 4 条）。
- **账号权限未最小化**：该账号能建库/删库；建议 CI 用只允许 `code_smoke*` 的专用账号。
- **`tables=68` 是目标库 BASE TABLE 总数**：目标库若有历史残留表会更大；一次性库 + 删库
  保证口径干净（`verify_schema()` `:381-391`）。

## 9. 下一步（P106）

1. **真实执行进 CI**：GitHub Actions 加 MySQL 8 service（`services: mysql:8.0`）+ secrets
   （`MYSQL_USER`/`MYSQL_PASSWORD`），在隔离库跑 `mysql_smoke.py`，让 supported 由 CI 证据
   维持；无 service 时保留 skipped 分支。
2. **Linux / 跨平台回归**：随 1 建立 Windows/Linux matrix（P104 §5.2）；`mysql_smoke.py`
   只用标准库，理论上 POSIX 一致，需实测。
3. **归档口径同步（Lead 写域，必须）**：`README.md` 交付状态行与索引（加本文一行）、
   `39-p37-delivery-archive.md`、`DEVELOPER-GUIDE.md`、`AGENTS.md`、`ai/kb/25`、SKILL 卡里
   「capability 34（33/0/1）、smoke 497、文档 01–101」改为「34（34/0/0）、498、01–102」；
   `101-p104-delivery-close.md` 债务 1 可标注「本机已解除，CI 待办」。
4. **`mysql_smoke.py` 文档同步**：docstring 补 `--isolate-database` 与 P105 实测；
   把 P96 的 mock-only 声明改为「真实 MySQL 8.0.28 已实测，CI 仍 skipped」。
5. **查询结果对齐**：`code_v3_tree_query.sql` 5 条模板在 MySQL 8、SQLite 模拟与
   `tree_sql_query` 之间逐行对照，关掉 P104 债务 10 的剩余部分。
6. **可选：默认 `code` 库装载**：若要验证正式库，先备份再跑无隔离的默认序列；不建议在 CI
   对持久库执行，更稳妥的是继续隔离库 + 结果对齐。
7. **凭据治理**：CI secrets 管理、最小权限账号、定期轮换；`patent-sys` 路径只作本机线索。

## 10. 版本

- 新增：`doc/code-database/102-p105-mysql-connected.md`（本文，doc-worker31，task-88）
- 修改：`ai/code-package/validation/capability.json`（`mysql-smoke` planned → supported，
  `capability.json:35`；条目 34 不变，33/0/1 → 34/0/0）
- 本轮 Lead（写域外，本文记录）：
  - `ai/code-package/tools/mysql_smoke.py` 495 行（P96 基线，[93:490](93-p96-tools-check-mysql.md)）
    → **522 行**：新增 `--isolate-database` + `rewrite_canonical_database()`、
    `verify_schema` 改用 `--database`、drop 超时 300s；
  - `doc/code-database/code_v2.sql:267`：`uk_source_path` 前缀 `path(1024)` → `path(191)`
    + MySQL 8 索引上限注释；
  - `ai/code-package/validation/smoke.ps1:1254-1255`：新增 `mysql smoke isolate rewrite`，
    断言 497 → **498**。
- 不改：`src/`、动作表、其它 SQL 结构、`README.md`/`AGENTS.md`/其它文档
  （归档同步见 §9 第 3 条）
- 自测：`capability=ok total=34 supported=34 partial=0 planned=0`、`json=ok items=34`、
  `sql_lint=ok files=11 statements=145 warnings=0`、
  `sql_schema_check=ok tables=68 refs=91 skipped=0`、
  `doc_links=ok files=107 links=592`、
  `tools_check=ok checkers=16 failed=0 skipped=0`
- commit：`Connect MySQL smoke to local server`
- tag：`code-package-p105`

## 11. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| Lead | `mysql_smoke.py` 3 修复、`code_v2.sql` 索引兼容、`smoke.ps1` 隔离断言、本机实测、构建/smoke/commit/tag | `ai/code-package/tools/mysql_smoke.py`、`doc/code-database/code_v2.sql`、`ai/code-package/validation/smoke.ps1`、git |
| doc-worker31 | 本文 + capability `mysql-smoke`（task-88） | `doc/code-database/102-p105-mysql-connected.md`、`ai/code-package/validation/capability.json` |

写域互不重叠：Lead 改工具/SQL/断言，doc-worker31 只写文档与能力矩阵；capability 的 sample
指向 `mysql_smoke.py`、smoke 标签指向 `smoke.ps1:1218`，由 `capability_check.py` 校验；
文档链接由 `doc_links_check.py` 校验。
