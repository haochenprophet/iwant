# 25 code 数据库 + code 包：多语言代码智能知识库

> 事实层：`database/code.sql`（7 表雏形）与 `src/code`（136 文件脚手架）的实测审计。
> 方案层：33 表设计、可执行 DDL、code 包引擎化、16 语言流水线。
> 最终产品：`doc/code-database/`（README + 01–04 + `code_v2.sql` + `code_v2_migrate.sql`）。
> 技能卡：`ai/skills/iwant-code-database/SKILL.md`；一页入门：`doc/code-database/DEVELOPER-GUIDE.md`。
> **实现进展（2026-11-30）**：P0–P2（22/22）→ P3 35/35 → P4 45/45 → P5 66/66 → P6 75/75 → P7 90/90 →
> P8 自举 B1 103/103 → P9 修复环 112/112 → P10 动作表 B3 127/127 → P11 离线同步 128/128 →
> P12 全量回归 → P13 150/150 → P14 158/158 → P15 B4 163/163 → P16 JSON 177/177 → P17 182/182 →
> P18 第二轮全量回归 → P19 开发者手册 → P20 Python 知识 194/194 → P21 左值赋值 209/209 →
> P56 冻结期审计 → P57 补推成功 → P58 冻结审计 #2（无漂移）→ P59–P82 维护/多语言 → P83–P99 全链路/批量/SQL/门禁 → P100 里程碑 → P101 维护 → P102 enum → **P103 typedef/冻结审计（497/497）**。
> 详见 `doc/code-database/07`–`100`。

## 0. 一句话结论

**数据库是语言的事实的唯一来源，C++ 包只是执行器。**
`code.sql` 已经给出了正确方向（语言/词法/类/模板），但只完成了 7 张表、`token/class/temp` 三表全空；
`src/code` 是"先命名 66 个 AST 概念、再生成注册表"的脚手架。本方案把它们升级为：
**33 表描述语言 → 8 阶段流水线 → 16 语言能力矩阵 → 识别/转换/生成/验证/调试闭环。**

## 1. 现状事实（实测）

| 事实 | 值 | 证据 |
| --- | --- | --- |
| `database/code.sql` | 54 KB / 240 行 / 7 表 / 4 条 INSERT | `database/code.sql` |
| 有数据的表 | `type`（24 语言后缀）、`lang`（cn/en 2 行）、`string`（565 行 i18n）、`token_type`（5 类） | `code.sql:74,104,189,227` |
| 全空的表 | `token`、`class`、`temp` | `code.sql:48-51,134-137,163-166` |
| `code_d.sql` | 与 `code.sql` 不同（变体） | 文件哈希对比 |
| `src/code` | 136 文件；1 命令对象 `Ccode`（274 行）+ 66 个词条类 + 4 个动作 | `src/code/` |
| 词条类 | 每个约 400 B，仅 `my_init` 设 name/alias | `code_class.cpp:1-17` |
| 动作 | `create_h/create_c/create_func=BIT0..2`、`set_package=BIT3`，表 3 行+锚点 | `code_action.h`、`code_action.i` |
| DB 集成 | **零**：全仓库无 `code.sql`/`Cmy_sql` 引用 | `grep` 实测 |
| 可复用范式 | `Cmy_sql`（连接/查询/DDL）+ `Cstock_db`（38 KB、37 动作、SQL 宏、`*_first/_second` 回调） | `src/my_sql/`、`src/stock/` |
| 表范式 | `uuid + id + time + type + object + value + 树字段 + ext_*` 万能对象表 | `my_sql_action.h:53-101`、`organization.sql` |

## 2. 设计决策（为什么这样）

1. **不删旧表**：`legacy_*` 改名保留，`v_legacy_*` 视图兼容；迁移脚本幂等（`code_v2_migrate.sql`）。
2. **挂版本**：语言相关表全部 `language_version_id`，支持 C++11/17/20、Python 多版本并存。
3. **阶段分表**：词法/语法/语义/IR/验证/调试各自成表，可单独重跑、增量更新。
4. **AST 用 JSON attrs**：`ast_node.attrs` 存节点载荷，避免"一列一字段"的 schema 爆炸；热点字段（parent/ordinal/token 区间）正式列化。
5. **IR 做转换中枢**：24 个 op（`code_v2.sql`），N 种语言只需 N 套"源码↔IR"，避免 N×M。
6. **模板数据化**：`code_template` + `gen_rule`，取代硬编码 C++ 字符串；`temp` 表的历史只作参考。
7. **纯 BITn 动作**：`code` 包新动作 `BIT4..BIT14`；禁止 stock 包"BIT 混序号"的做法。
8. **能力矩阵驱动调度**：`lang_capability` 决定某语言在哪个阶段可用（L0–L5），不做"全语言全功能"的假承诺。

## 3. 交付物地图

| 文件 | 内容 |
| --- | --- |
| `doc/code-database/README.md` | 总览 + 架构图 |
| `doc/code-database/01-audit-and-vision.md` | 现状审计（7 表逐表、136 文件、范式、差距） |
| `doc/code-database/02-database-design.md` | 33 表设计、ER、关键查询、迁移、运维安全、C++ 接口 |
| `doc/code-database/code_v2.sql` | 可执行 DDL + 16 语言/词法/IR/模板/验证种子 |
| `doc/code-database/code_v2_migrate.sql` | 旧库迁移（改名/搬迁/视图，幂等） |
| `doc/code-database/03-code-package-optimization.md` | code 包类图、动作表、参数槽、DB 集成、P0–P8 |
| `doc/code-database/04-multilang-pipeline.md` | 16 语言矩阵、8 阶段契约、转换/生成/验证/调试 |
| `ai/skills/iwant-code-database/SKILL.md` | 技能卡（何时用/怎么用/门禁） |

## 4. 关键数字

| 项 | 值 |
| --- | --- |
| 表 | 31（语言 4 + 词法 3 + 语法/AST 4 + 语义 5 + 项目/解析 4 + IR/转换/模板 6 + 验证/调试 5） |
| 种子语言 | 16（c/cpp/csharp/java/python/javascript/typescript/go/rust/php/ruby/kotlin/swift/sql/shell/lua） |
| 词法类别 | 10（identifier/keyword/literal/operator/punctuator/comment/whitespace/preprocessor/annotation/directive） |
| IR op | 24 |
| code 动作 | 15（4 旧 + 11 新：lang/scan/tokenize/parse/check/ir/trans/generate/verify/debug/db_sync） |
| 新 worker | 9（Store/Lexer/Parser/Semantic/IR/Transform/Gen/Verify/Debug） |
| 能力级别 | L0–L5，先做 C/Python/Go/JS 到 L3–L4 |

## 5. 落地路线

| 阶段 | 内容 | 判据 |
| --- | --- | --- |
| P0 | `code_v2.sql` + 迁移 + `CcodeStore` 连接 | `code lang cpp` 打印能力矩阵 |
| P1 | 词法（C++/Python 词表 ≥200） | 10 样例分词 golden |
| P2 | 解析（C 子集 + Python 缩进） | AST JSON 与 golden 一致 |
| P3 | 语义（3 类诊断） | 正反例 |
| P4 | IR + 生成（C++/Python/Go） | 生成代码可编译 |
| P5 | 转换（C++→Go 10 惯用法） | 5 样例端到端 |
| P6 | 验证（g++/py_compile/go vet） | 20 用例 |
| P7 | 调试（DAP：gdb/debugpy） | 断点/step/变量 |
| P8 | 自举重生成 66 词条类 | 与仓库一致 |

## 6. 与作者思维体系的对应

| 手稿（kb/22） | 本方案 |
| --- | --- |
| 词法优先（先命名后实现） | `language/token/token_type` 先入库，行为后补 |
| 全联→机联→条件系统 | `project→source_file→parse→ast_node` 树 + `transform_rule` 关系 |
| 时序思维空间 | `updated_at/created_at/debug_event.seq` 时间轴 |
| 群结构×群联 | `lang_capability` × `construct_map` 能力矩阵 |
| 返回记忆量 | 每阶段结果（parse/diag/verify_run/debug_event）可回放 |
| 自举 | `code generate` 生成词条类，`db_sync` 回写 catalog |

## 7. 已知限制 / 待确认

- `code_d.sql` 与 `code.sql` 的差异未逐行比对（可能是不同导出时间），迁移以 `code.sql` 为准。
- `src/code` 能否编译取决于真实工程（无 Windows SDK 时本仓库用验证壳）；新 worker 需按 `AGENTS.md` 门禁验证。
- 16 语言矩阵是**目标**不是现状；现状只有 24 个文件后缀登记（`legacy_type`）。
- 外部编译器/解释器（gcc/python/go/node/dotnet/javac/rustc…）需在运行环境存在；`verify_suite.cmd` 由环境覆盖。
- DAP 适配器为外部进程，需处理超时/崩溃/端口冲突；沙箱方案待定（docker vs firejail vs wasm）。
- 完整词表/语法数据量很大（C/C++ 词法 + 语法可达数千行 SQL），需从标准/权威实现导入，禁止手抄。

## 8. 速查 SQL

```sql
-- 语言能力
SELECT l.code, lv.version, c.stage, c.level
FROM language l JOIN language_version lv ON lv.language_id=l.id
JOIN lang_capability c ON c.language_version_id=lv.id
WHERE l.code='python' ORDER BY c.stage;

-- 词法规则
SELECT tt.name AS type, t.name, t.pattern, t.priority
FROM token t JOIN token_type tt ON tt.id=t.token_type_id
JOIN language_version lv ON lv.id=t.language_version_id
JOIN language l ON l.id=lv.language_id
WHERE l.code='cpp' AND lv.version='cpp17' ORDER BY t.priority DESC;

-- 生成模板
SELECT op.name, t.body, g.priority
FROM gen_rule g JOIN ir_op op ON op.id=g.ir_op_id
JOIN code_template t ON t.id=g.template_id
JOIN language_version lv ON lv.id=g.language_version_id
JOIN language l ON l.id=lv.language_id WHERE l.code='go';
```
