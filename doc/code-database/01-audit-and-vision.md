# 01 现状审计与目标架构

> 审计对象：`database/code.sql`（54 KB，MySQL 8.0 dump，2021-06-26）、`database/code_d.sql`（同名变体）、
> `src/code`（136 文件）、`src/my_sql`（数据库访问）、`src/stock`（数据库+包范式）、`database/organization.sql`。

## 1. `code.sql` 逐表解读（7 表）

| 表 | 行数 | 结构要点 | 语义 | 缺口 |
| --- | ---: | --- | --- | --- |
| `type` | 24 | `name/suffix/header/lib/inc/class/package/project/option/config/imort/export/exe/obj` | **语言/文件类型注册表**（c/c++/c#/java/php/js/python/sql/html/xml/asm/css/shell/make…） | 只到"文件类型"层：无版本、无范式、无能力级别；`imort` 拼写错误；列全空 |
| `lang` | 2 | `lang/language` | 自然语言（cn/en） | 与"编程语言"同名混淆，需改名/加 kind |
| `string` | 565 | `name/value/lang/when/who/where/remark` | i18n 字符串（HOME/CODE/…） | 与代码智能无关，可保留为 UI 文案 |
| `token_type` | 5 | `name` | 词法类别：identifier/keyword/literal/operator/punctuator | 缺 comment/whitespace/preprocessor/annotation/directive |
| `token` | 0 | `name/token_type/lang_type/class` | 词法字典（预留） | 0 行；无正则、无语言版本、无优先级 |
| `class` | 0 | `namespace/template/name/base_list/member_list/declarators/url/status` | C++ 类声明（准 AST） | 0 行；只能存 C++ 类，不能存表达式/语句 |
| `temp` | 0 | `who/where/name/temp/time/code_type/comment/status` | 代码模板 | 0 行；无占位符、无目标语言、无优先级 |

**结论**：这是一个**被中断的雏形**——语言注册（24 行）、词法类别（5 行）、i18n（565 行）有数据；
真正承载"语法/语义"的 `token`/`class`/`temp` 三张表**全空**。它证明了作者的意图，但没有形成可用 schema。

## 2. `src/code` 包现状（136 文件）

| 事实 | 数值/证据 |
| --- | --- |
| 文件数 | 136（1 个命令对象 + 66 个词条类 ×2 + Makefile + 动作表） |
| 真实逻辑 | 只有 `code.cpp`（274 行）：`[tag]` 模板 → 生成 `g_code.h/.i/func.i` 与类文件 |
| 词条类 | `code_class/code_function/code_namespace/...` 66 个，每个约 400 B，只有 `my_init` 设 `name/alias` |
| 动作 | 4 个：`create_h=BIT0`、`create_c=BIT1`、`create_func=BIT2`、`set_package=BIT3`（`code_action.h`） |
| 动作表 | 3 行 + 锚行；`CODE_ACTION_COUNT`（`code_action.i`） |
| 命令行 | `code <src_path> <pack_name> <action>`；缺参时默认三动作全开（`code.cpp:229`） |
| 数据库 | **零集成**：全仓库无 `code.sql`、无 `Cmy_sql` 引用（`grep` 证实） |

**结论**：`src/code` 现在是"自举脚手架"（生成注册表/类文件），不是"代码智能引擎"；
66 个词条类是把 AST 概念**先命名下来**（与手稿"词法优先"一致），但没有任何字段与行为。

## 3. 仓库既有"数据库 + 包"范式（必须复用）

### 3.1 `Cmy_sql`（`src/my_sql`）

- `Cmy_sql : Csql`，持有 `MYSQL*`、`MYSQL_RES*`、`MYSQL_ROW`；提供 `connect/query/execute/get/create_db/create_tab/show_*/is_exist`。
- SQL 全部用宏拼装（`my_sql_action.h`），例如 `SELECT_ID_X`、`CREATE_TAB`、`SHOW_COL`。
- 动作表 `my_sql_action.i`：create_db/create_tab/drop_db/drop_tab/query/show_db/show_tab/show_col/is_exist。
- 表结构范式：`id + uuid + time + type + object + value + digital + text + memory + priority + status + remark + 树字段(parents/firstchild/nextsibling) + 关系字段(ext_*)` —— 即"万能对象表"。

### 3.2 `Cstock_db`（`src/stock`，38 KB）

- 最成熟的"数据库业务包"：`Cstock_db : Object`，持有 `Cmy_sql *my_sql`；动作表 37 个动作，每个动作 = SQL 宏 + `*_first/*_second` 回调。
- 模式：`deal_cmd` → `do_action` → `*_cmd()` → 拼 SQL → `my_sql->execute()` → 回调处理结果。
- 教训：`StockAtcion` 把 `BITn` 与自然序号混编（`add_avg=3`、`build_batch=5`），若启用 `bit_and` 会误命中 —— 新代码必须纯 `BITn`。

### 3.3 `organization.sql`

- 树表范式：`uuid/node/type/parents/firstchild/nextsibling/name/value_*`，与 `my_sql` 的万能对象表同构。
- 可复用于 **AST 树**（父/首子/兄弟）与**项目目录树**。

## 4. 目标架构（database + package）

```
┌───────────────────────────── MySQL `code`（33 表）─────────────────────────────┐
│ language/language_version/file_ext/lang_capability/token_type/token/operator    │
│ grammar_rule/grammar_alt/ast_type/ast_node/scope/symbol/type_def                 │
│ semantic_rule/semantic_diag/project/source_file/parse                            │
│ ir_op/program/ir_node/transform_rule/construct_map/code_template/gen_rule       │
│ verify_suite/verify_case/verify_run/debug_session/debug_event/string/legacy_*    │
└───────────────────────────────────┬─────────────────────────────────────────────┘
                                    │ SQL 宏 + 参数化（防注入）
                     ┌──────────────┴──────────────┐
                     │  CcodeStore : Cmy_sql        │  worker：连接/查询/事务/迁移
                     └──────────────┬──────────────┘
        ┌───────────────┬───────────┴───────────┬───────────────┐
   CcodeLexer      CcodeParser            CcodeSemantic     CcodeIR/Transform/Gen
   （词法）        （语法/AST）            （符号/类型）      （IR/转换/生成）
        └───────────────┴───────────┬───────────┴───────────────┘
                                    │ Action 表 + deal_cmd 六步
                         Ccode（命令对象）：code <target> <action>
                                    │
              AST JSON / IR / 目标源码 / 验证报告 / 调试事件（DAP）
```

**三条铁律**：

1. **数据库唯一事实源**：语言、词法、语法、语义规则、模板、映射、验证命令全部入库；C++ 只做算法与 IO。
2. **包只做执行器**：`Ccode` 保持命令对象，worker 按阶段拆分；沿用 `Object`/`Action`/`BITn`/锚行/三态返回。
3. **新增语言零改主流程**：插 `language`/`token`/`grammar_rule`/`ir_op`/`code_template` 数据 + 一个适配器类（如 `CcodeLangPython`），跑通 L0→L3 能力级别。

## 5. 差距清单（现状 → 目标）

| 维度 | 现状 | 目标 |
| --- | --- | --- |
| 语言 | 24 个文件后缀，无版本/能力 | 16+ 语言 × 版本 × 9 项能力级别 |
| 词法 | 5 类，0 词条 | 10 类 + 分词规则（正则/优先级）+ 各语言词表 |
| 语法 | 0 | EBNF/产生式入库 + AST 类型 + 解析器驱动 |
| 语义 | 0 | 作用域/符号/类型/语义规则/诊断 |
| 转换 | 0 | IR + transform_rule + construct_map |
| 生成 | `[tag]` 模板（C++ 类） | 模板库 + gen_rule（多语言） |
| 验证 | 0 | 验证套件/用例/运行结果/差异 |
| 调试 | 0 | DAP 会话/事件/断点/变量 |
| 集成 | `src/code` 无 DB | `CcodeStore` + 事务 + 迁移脚本 |
