# 03 src/code 包全面优化方案

> 现状：136 文件，1 个真命令对象（`code.cpp` 274 行）+ 66 个空词条类（每个约 400 B）+ 4 个 BIT 动作。
> 目标：把 `src/code` 从"C++ 脚手架生成器"升级为 **数据库驱动的多语言代码智能引擎**，同时保留现有 `code` 命令与自举能力。

## 1. 现状问题（审计结论）

| # | 问题 | 证据 | 影响 |
| --- | --- | --- | --- |
| 1 | 66 个 `code_*` 类全是空壳 | `code_class.cpp:1-17` 只有 name/alias | 占 132 文件，实际 0 行为 |
| 2 | 动作只有 4 个且全为"生成" | `code_action.h:13-18` | 无识别/解析/语义/验证/调试入口 |
| 3 | 无数据库集成 | 全仓库无 `code.sql`/`Cmy_sql` 引用 | 数据库雏形与包各跑各的 |
| 4 | 词条命名与 AST 概念混用 | `code_class/code_function/code_namespace` | 无法区分"概念类"与"AST 节点类型" |
| 5 | 命令参数是位置魔法 | `deal_cmd` 用 `argv[1..3]` 直接取值 | 无法表达 language/version/project/db |
| 6 | 生成逻辑硬编码 C++ 模板 | `code.cpp:64-206` + `G_CODE_*` 宏 | 只生成注册表，不能生成多语言代码 |
| 7 | `action` 位与序号语义混用风险 | 目前 4 个 BIT 尚纯；stock 已混编 | 后续扩展会误命中 |

## 2. 目标类图（沿用 iwant 范式）

```
Ccode（命令对象，保留 Object 基类；继续持有 file_h/file_cpp/file_func 用于自举）
 ├─ CcodeStore        : Cmy_sql       数据库访问：连接/查询/事务/迁移（worker）
 ├─ CcodeLexer                       词法：从 token/operator 表驱动
 ├─ CcodeParser                      语法：grammar_rule/grammar_alt + AST
 ├─ CcodeSemantic                    语义：scope/symbol/type_def/semantic_rule
 ├─ CcodeIR                           IR：program/ir_node/ir_op
 ├─ CcodeTransform                    转换：transform_rule/construct_map
 ├─ CcodeGen                          生成：code_template/gen_rule
 ├─ CcodeVerify                       验证：verify_suite/verify_case/verify_run
 └─ CcodeDebug                        调试：debug_session/debug_event（DAP）
```

**文件布局（新增，单类单文件，照 file 包 worker 风格）**：

```
src/code/code_store.{h,cpp}        # CcodeStore
src/code/code_lexer.{h,cpp}        # CcodeLexer
src/code/code_parser.{h,cpp}       # CcodeParser
src/code/code_semantic.{h,cpp}     # CcodeSemantic
src/code/code_ir.{h,cpp}           # CcodeIR
src/code/code_transform.{h,cpp}    # CcodeTransform
src/code/code_gen.{h,cpp}          # CcodeGen
src/code/code_verify.{h,cpp}       # CcodeVerify
src/code/code_debug.{h,cpp}        # CcodeDebug
src/code/code_action.h/.i          # 动作表扩展（纯 BITn）
```

66 个 `code_*` 词条类**保留**，但改为"由数据库生成的 AST 类型记录类"：字段来自 `ast_type`/`token`，
用现有 `Cclass`/`Ccode` 自举生成（正好复用作者的自举机制），并加 `// @generated from ast_type(id)` 注释。

## 3. 动作表设计（纯 BITn）

```cpp
enum class CodeAtcion {
	create_h   = BIT0,   // legacy: generate g_code.h
	create_c   = BIT1,   // legacy: generate g_code.i
	create_func= BIT2,   // legacy: generate g_code_func.i
	set_package= BIT3,   // legacy: per-package generation
	lang       = BIT4,   // list/select language + capability
	scan       = BIT5,   // scan project -> source_file
	tokenize   = BIT6,   // tokenize file (DB-driven)
	parse      = BIT7,   // parse -> AST
	check      = BIT8,   // semantic check -> diag
	ir         = BIT9,   // build IR
	trans      = BIT10,  // transform to target language
	generate   = BIT11,  // emit target code
	verify     = BIT12,  // run verify suite
	debug      = BIT13,  // start debug session
	db_sync    = BIT14,  // sync class catalog <-> DB
};
```

- 每行 `{class, (ACTION_T)CodeAtcion::x, EatcionRelation::equal, handler, "word", HELP}`，末行全 0 锚点。
- `CODE_ACTION_COUNT` 包含锚点（与 file 包一致）。
- **禁止**把自然序号写进 `ACTION_T`（stock 包的教训）。

## 4. 命令与参数槽

```text
code lang    [--db code] <language> [version]
code scan    <project_root> <language> [version]
code tokenize <file>
code parse    <file>
code check    <file>
code ir       <file>
code trans    <file> <target_language>
code generate <file> <target_language> [out_dir]
code verify   <suite> [file]
code debug    <file> [--adapter gdb|debugpy|dlp|inspector]
```

参数槽沿用 file 包风格（`file.h` 的 `s_*` 字段）：新增
`s_lang/s_version/s_project/s_db/s_target/s_pattern/s_out_dir`；解析仍集中在
`set_action_parameter()`，数字/枚举用 `strtol` + 范围校验。

## 5. 与数据库的集成（关键）

- `CcodeStore : public Cmy_sql`，复用现成 `connect/query/execute/store_result`；SQL 宏放 `code_store_action.h`（照 `stock_db_action.h`）。
- **参数化**：所有用户输入用 `mysql_real_escape_string` 转义，或改用 `mysql_stmt_*`；禁止裸拼。
- **事务边界**：`scan` 一批文件 → 单事务写 `source_file`；`parse` 的 `parse+ast_node+scope+symbol+diag` 单事务；失败回滚。
- **缓存**：`CcodeLexer` 一次加载某语言版本的全部 `token`/`operator` 到内存（小表），解析多个文件复用。
- **配置**：连接信息从环境变量读（`CODE_DB_HOST/USER/PASS/NAME`），代码不写死密码。
- **迁移**：DDL 在 `doc/code-database/code_v2.sql`，由 CI 或 `mysql <` 执行；C++ 不建表（只读/写数据）。

## 6. 分阶段路线（每阶段都可独立验收）

| 阶段 | 内容 | 验收 |
| --- | --- | --- |
| P0 | 建库（code_v2.sql）+ 迁移（code_v2_migrate.sql）+ `CcodeStore` 连接 | `code lang cpp` 打印能力矩阵 |
| P1 | `CcodeLexer` + `token` 表（C++/Python 词表 ≥200 条） | 分词 10 个样例与参考 lexer 一致 |
| P2 | `CcodeParser`：C 子集（声明/表达式/if/for/函数）+ Python 缩进块 | AST JSON 与 golden 文件一致 |
| P3 | `CcodeSemantic`：符号表 + 未声明/类型不匹配/缺 return | 3 条规则各有正反例 |
| P4 | `CcodeIR` + `CcodeGen`：if/while/函数 → C++/Python/Go | 生成代码可编译（g++/python/go） |
| P5 | `CcodeTransform` + `construct_map`：C++→Go 的 10 个惯用法 | 5 个样例端到端通过 |
| P6 | `CcodeVerify`：g++/py_compile/go vet 套件 | 20 用例 pass/fail 正确 |
| P7 | `CcodeDebug`：DAP 适配 gdb/debugpy | 断点/step/变量 3 个场景 |
| P8 | 自举：用 `code generate` 重生成 66 个词条类并编译 | 生成物与仓库一致 |

## 7. 测试与质量门禁（沿用 AGENTS.md）

1. 编译：`g++ -std=c++11 -Wall -Wextra`，0 warning（真实工程可加 `-Werror`）。
2. 静态：动作表/枚举/`do_action` 一致性脚本（仿 `file_action_check.py`）。
3. 单元：词法/语法/语义/IR 各自 golden 测试；覆盖正反例。
4. 集成：`code parse/check/generate` 对 5 个样例工程端到端。
5. 数据库：迁移脚本幂等；备份/恢复演练；SQL 注入用例（引号、分号、注释）全部安全。
6. 不回归：现有 `code` 生成命令（batch 脚本调用）保持原行为；`g_code.*` 产物不变。

## 8. 与作者思维体系的对应

| 手稿概念（kb/22） | 本方案落点 |
| --- | --- |
| 词法优先、先命名后实现 | `language/token/token_type` 先入库，行为后补 |
| 全联 → 机联 → 条件系统 | `project → source_file → parse → ast_node` 的树 + `transform_rule` 关系 |
| 时序思维空间 | `source_file.updated_at`、`parse.created_at`、`debug_event.seq` 形成时间轴 |
| 群结构 f × 群联 | `lang_capability` × `construct_map` 给出"能力×映射"矩阵 |
| 返回记忆量 | 每阶段写 `parse/verify_run/debug_event`，可回放 |
| 自举 | `code generate` 生成词条类；`db_sync` 回写 catalog |

## 9. 风险与纪律

- **不要**先写解析器再建库：数据库先行为准，C++ 后适配。
- **不要**把 66 个类继续当空壳：要么生成时带字段，要么删除并合并到 `Ccode_node`（P8 决策点）。
- **不要**在 C++ 里硬编码语言关键字：全部来自 `token` 表。
- **不要**用 `system()` 跑编译器：用 `Cmy_sql` 同风格的进程封装（`CcodeVerify` 内部 `CreateProcess`/`fork+exec`，带超时与输出捕获）。
