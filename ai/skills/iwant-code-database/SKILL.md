---
name: iwant-code-database
description: 处理 iwant 的 code 数据库（database/code.sql）或 src/code 包、或要做"多语言语法/语义识别、转换、代码生成、验证、调试"时加载。给出 7 表现状、33 表 v2 设计、可执行 DDL、code 包引擎化方案、16 语言流水线与 P0–P8 路线。
---

# iwant code-database：`code` 库 + `src/code` 包的事实卡与行动规程

## 何时用我

- 要改 `database/code.sql` / `code_d.sql`，或建 `code` 库新表
- 要改 `src/code/`（`Ccode`、66 个词条类、动作表）
- 要做：词法/语法/语义识别、跨语言转换、代码生成、编译验证、调试
- 要判断"某语言现在支持到哪一步"（`lang_capability`）或"某构造能不能转"（`transform_rule`/`construct_map`）

## 三分钟事实基线

| 事实 | 值 | 位置 |
| --- | --- | --- |
| 旧库 | 7 表：`type`(24)、`lang`(2)、`string`(565)、`token_type`(5)；`token/class/temp` 全空 | `database/code.sql` |
| 旧库定位 | 语言/文件类型 + 词法类别 + i18n 的雏形；语法/语义/模板未落地 | `01-audit-and-vision.md` |
| `src/code` | 136 文件；`Ccode` 274 行；66 个空词条类（约 400 B/个）；4 动作 `BIT0..BIT3` | `src/code/` |
| 现有能力 | `code <src_path> <pack> <action>` → `[tag]` 模板生成 `g_code.h/.i/func.i` 与类文件 | `code.cpp:208-245` |
| DB 集成 | 目前为 0；范式参考 `Cmy_sql` + `Cstock_db` | `src/my_sql`、`src/stock` |
| v2 设计 | 33 表 / 16 语言 / 10 词法类 / 24 IR op / 15 动作 | `doc/code-database/02-database-design.md` |
| DDL | MySQL 8.0，可直接执行 + 种子 | `doc/code-database/code_v2.sql` |
| 迁移 | 旧表改名 `legacy_*` + 视图，幂等 | `doc/code-database/code_v2_migrate.sql` |

## 怎么用（标准流程）

1. **读**：`ai/kb/25-code-database-kb.md` → `doc/code-database/01..04`。
2. **建库**：`mysql -uroot -p < doc/code-database/code_v2.sql`；再跑 `code_v2_migrate.sql`（有旧库时）。
3. **改数据**：语言/词法/语法/模板/验证命令一律 `INSERT/UPDATE`，不写死在 C++。
4. **改 C++**：按 `03-code-package-optimization.md` 的类图与动作表；worker 单类单文件、Tab、`this->`、`#if WINDOWS_OS`。
5. **连接**：`CcodeStore : Cmy_sql`；连接串走环境变量 `CODE_DB_HOST/USER/PASS/NAME`；SQL 参数必须转义/预处理。
6. **跑流水线**：`code tokenize/parse/check/ir/generate/verify/debug`，结果写 `parse/ast_node/semantic_diag/verify_run/debug_event`。
7. **验收**：编译 0 warning；每个阶段 golden 测试；`verify_suite` 正反例；旧 `code` 生成行为不回归。

## 硬规则（源自 AGENTS.md 与本次审计）

- 动作位**纯 `BITn`**，禁止把自然序号写进 `ACTION_T`（stock 包教训：`add_avg=3` 会与 `BIT0|BIT1` 冲突）。
- 表名/列名/语言关键字**不硬编码**在 C++；语言词表来自 `token`，模板来自 `code_template`。
- 旧表只改名不删；迁移脚本必须幂等；迁移前 `mysqldump` 备份。
- 解析/AST/符号写入用**单事务**，失败回滚，不留半棵树。
- 转换不支持必须显式报错 + TODO，不允许静默丢语义。
- 验证/调试调用外部工具必须**超时 + 输出上限 + 隔离工作目录**，禁止 `system()` 拼命令。
- 能力矩阵不做假承诺：`lang_capability.level` 是唯一口径。

## 验收门禁

```powershell
# 建库 + 迁移
mysql -uroot -p < doc/code-database/code_v2.sql
mysql -uroot -p code < doc/code-database/code_v2_migrate.sql
# 期望：language=40（16 种子 + 24 legacy）、token_type≥10、file_ext≥20

# 查询自检
mysql -uroot -p code -e "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema='code';"   # ≥31

# C++ 侧（在真实工程或验证壳中）
g++ -std=c++11 -Wall -Wextra ...  # 0 warning
# 动作表/枚举/do_action 一致性脚本（仿 file_action_check.py）
```

## 常见坑

| 坑 | 说明 |
| --- | --- |
| 旧库字段拼写错 | `type.imort`（import 少 p）、`class` 表列名带前导空格 ` member_list` —— 迁移时按实际列名读 |
| 字符集不一 | 旧表 latin1/utf8 混用；新表统一 utf8mb4，迁移要 `CONVERT TO` |
| `code_d.sql` 与 `code.sql` 不同 | 以 `code.sql` 为准，`code_d` 仅参考 |
| 词表巨大 | C/C++/Python 全词表数千条，从标准/权威实现导入，禁止手抄 |
| 语义深度 | C++ 模板/Rust 借用只做子集，`lang_capability` 如实标级 |
| 外部工具缺失 | `verify_suite.cmd` 由环境覆盖；缺工具时 `verify_run.status=skip`，不阻塞流程 |

## 文件坐标

| 内容 | 路径 |
| --- | --- |
| 总览 | `doc/code-database/README.md` |
| 现状审计 | `doc/code-database/01-audit-and-vision.md` |
| DB 设计 | `doc/code-database/02-database-design.md`、`code_v2.sql`、`code_v2_migrate.sql` |
| code 包优化 | `doc/code-database/03-code-package-optimization.md` |
| 多语言流水线 | `doc/code-database/04-multilang-pipeline.md` |
| KB 条目 | `ai/kb/25-code-database-kb.md` |
| 思维体系（为什么这样设计） | `ai/kb/22-iwant-thought-system.md` |
| 项目永久约束 | `AGENTS.md` |

## 自代码生成（G1 已跑通）

目标：数据库存语言/范式/模式/API/需求/配方 → code 包读库生成代码 → 验证 → 回流知识 → 自举。
完整设计见 `doc/code-database/05-selfgen-closed-loop.md`，10 小时计划见 `06-selfgen-landing-plan.md`。

```powershell
# 知识 JSON -> iwant 命令代码 -> 结构校验 -> C++11 编译
python doc\code-database\prototype\selfgen.py `
  --spec doc\code-database\prototype\specs\file_upper_demo.json `
  --out $env:TEMP\selfgen\upper --check --compile
# 期望：STRUCT PASS ... / COMPILE PASS ...
```

- 知识文件：`prototype/knowledge.json`（包的 namespace/command class/动作枚举/动作数/动作表）。
- 需求文件：`prototype/specs/*.json`（command/class/method/arg/help/worker_header）。
- 产物：`worker.h/.cpp` + `patch_enum/table/help/dispatch/params.txt` + `manifest.json`（sha256/校验结果）。
- 合入规则：先写临时目录；结构校验 + 编译通过后，人工把 `patch_*.txt` 合入真实包。
- 边界：G1 只生成骨架与接线，方法体是 `TODO(gen)`；G2（语义/多语言）需 IR、模板、API 知识。
- 学习回路：`recipe_stat` 记成功/失败；`knowledge_delta` 默认 `candidate`，审批后才进检索。

## 文件坐标（补充）

| 内容 | 路径 |
| --- | --- |
| 自生成闭环设计 | `doc/code-database/05-selfgen-closed-loop.md` |
| 10 小时落地方案 | `doc/code-database/06-selfgen-landing-plan.md` |
| v3 DDL（28 表，总 61） | `doc/code-database/code_v3_selfgen.sql` |
| G1 原型 | `doc/code-database/prototype/selfgen.py`、`knowledge.json`、`specs/` |
| KB 条目 | `ai/kb/26-selfgen-knowledge-base.md` |
