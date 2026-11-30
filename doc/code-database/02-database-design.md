# 02 数据库设计 v2：从 7 表雏形到多语言代码智能 schema

> 落地文件：[`code_v2.sql`](code_v2.sql)（MySQL 8.0，可直接执行）。
> 设计约束：兼容现有 `code` 库（旧表改名 `legacy_*`，不删数据）；utf8mb4；InnoDB；所有外键显式；SQL 由 C++ 宏拼装但**参数必须转义/预编译**。

## 1. 设计原则

1. **数据驱动**：语言、词法、语法、语义规则、模板、映射、验证命令全部是数据；C++ 只实现算法与 IO。
2. **版本化**：所有语言相关表挂 `language_version_id`，同一语言多版本可并存（C++11/17/20）。
3. **阶段分离**：词法（token）→ 语法（grammar/ast）→ 语义（scope/symbol/type/semantic_rule）→ IR → 转换/生成 → 验证/调试，每层独立表，可单独重跑。
4. **可追溯**：`parse → ast_node → symbol/diag`、`program → ir_node`、`verify_run`、`debug_event` 全链路有 id 可回放。
5. **旧数据不丢**：`legacy_type/legacy_class/legacy_token/legacy_temp/legacy_lang/legacy_token_type/legacy_string` 保留，建视图做兼容。

## 2. ER 总览（文字版）

```
language 1─n language_version 1─n file_ext
                        1─n lang_capability
                        1─n token_type?（token_type 全局，token 挂版本）
                        1─n token ─n operator
                        1─n grammar_rule 1─n grammar_alt
                        1─n ast_type 1─n ast_node
                        1─n type_def / semantic_rule / code_template / gen_rule
                        1─n verify_suite

project 1─n source_file 1─n parse 1─n ast_node / scope / symbol / semantic_diag
parse 1─1 program 1─n ir_node ─n ir_op
transform_rule：src_lang_version_id / dst_lang_version_id
verify_suite 1─n verify_case 1─n verify_run
source_file 1─n debug_session 1─n debug_event
```

## 3. 表字典（33 张 = 31 核心 + string/schema_meta）

### 3.1 语言层（4）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `language` | `code, name, family, paradigm, typing, memory_model, exec_model, first_year, spec_url, status` | 16 门语言（c/cpp/csharp/java/python/javascript/typescript/go/rust/php/ruby/kotlin/swift/sql/shell/lua） |
| `language_version` | `language_id, version, released_year, spec_url, default_encoding, eol, status` | C++11/17/20、Python3.11、Go1.22… |
| `file_ext` | `language_version_id, ext, kind(source/header/config/build/doc)` | c/h/cpp/hpp/py/js/ts/go/rs/… |
| `lang_capability` | `language_version_id, stage, level(0–5), notes` | 9 个阶段 × 语言的能力矩阵，驱动调度 |

**能力级别**：L0 仅登记；L1 词法；L2 语法+AST；L3 语义检查；L4 IR+转换/生成；L5 验证+调试闭环。

### 3.2 词法层（3）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `token_type` | `name` | 10 类：identifier/keyword/literal/operator/punctuator/comment/whitespace/preprocessor/annotation/directive |
| `token` | `language_version_id, name, token_type_id, pattern, priority, case_sensitive, reserved, since/until` | 词表 + 正则；`pattern` 为空表示字面词 |
| `operator` | `language_version_id, symbol, arity, precedence, associativity, fixity, overloadable, token_id` | 现成的 Pratt 优先级表 |

### 3.3 语法/AST 层（4）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `grammar_rule` | `language_version_id, name, kind, parent_rule_id, ebnf, precedence, left_recursive, status` | 产生式（EBNF 文本 + 结构化子表） |
| `grammar_alt` | `rule_id, seq, symbol, is_terminal, min_occurs, max_occurs, separator` | 一条产生式的展开序列（按 seq 排序） |
| `ast_type` | `name, category, rule_id, payload_schema(JSON)` | 节点类型（decl/stmt/expr/type/comment…） |
| `ast_node` | `parse_id, ast_type_id, parent_id, ordinal, token_begin, token_end, attrs(JSON)` | 实际语法树；父子+ordinal 保序 |

### 3.4 语义层（4）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `scope` | `parse_id, parent_scope_id, kind, name, node_id` | 作用域树（module/namespace/class/function/block） |
| `symbol` | `parse_id, name, kind, scope_id, decl_node_id, type_id, visibility, lifetime` | 符号表（var/func/class/type/param…） |
| `type_def` | `language_version_id, name, category, layout(JSON), parent_type_id` | 类型系统（primitive/composite/generic/function） |
| `semantic_rule` | `language_version_id, name, stage, severity, expr, message, fix_hint` | 规则（resolve/typecheck/definite-assignment/borrow/…） |
| `semantic_diag` | `parse_id, rule_id, node_id, severity, message, line_no, col_no` | 诊断结果（可回放到行号） |

### 3.5 项目/解析（4）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `project` | `name, root_url, build_system, language_version_id, status` | 一个代码库 |
| `source_file` | `project_id, path, language_version_id, sha256, bytes, lines, encoding, parse_status` | 源文件（sha 去重/增量） |
| `parse` | `source_file_id, parser_version, ast_root_id, status, error_count, duration_ms` | 一次解析尝试（可多版本并存） |
| `program` | `parse_id, entry_ir_id, status` | 解析→IR 的程序单元 |

### 3.6 IR/转换/生成（6）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `ir_op` | `name, category, arity, semantics, remark` | 统一 IR 指令集（const/var/assign/binop/call/branch/loop/ret/cast/…） |
| `ir_node` | `program_id, op_id, parent_id, ordinal, args(JSON), type_id, node_id` | IR 树/图（SSA-lite） |
| `transform_rule` | `name, src_lang_version_id, dst_lang_version_id, kind, src_pattern, dst_template, constraints, confidence, status` | 源→目标语言规则 |
| `construct_map` | `src_language, dst_language, src_construct, dst_construct, confidence, notes` | 非 IR 的构造级映射提示 |
| `code_template` | `language_version_id, name, kind, body, placeholders(JSON), priority, status` | 扩展现有 `temp`：带占位符与优先级 |
| `gen_rule` | `ir_op_id, language_version_id, template_id, priority, condition` | IR op → 模板的选择规则 |

### 3.7 验证/调试（5）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `verify_suite` | `name, kind(syntax/compile/run/roundtrip/diff), language_version_id, cmd, expected, timeout_ms, sandbox` | 验证套件（外部编译器/解释器命令） |
| `verify_case` | `suite_id, name, input_file_id, expected, status` | 用例 |
| `verify_run` | `case_id, status, exit_code, stdout, stderr, duration_ms, diff, created_at` | 运行结果 |
| `debug_session` | `source_file_id, language_version_id, cmd, adapter(dap/gdb/pdb/…), breakpoints(JSON), status, started_at, ended_at` | 调试会话 |
| `debug_event` | `session_id, seq, kind(break/step/var/stack/exception/output), payload(JSON), created_at` | DAP 事件流 |

### 3.8 兼容/治理（2）

| 表 | 说明 |
| --- | --- |
| `legacy_*` | 旧 7 表改名保留；`v_legacy_*` 视图兼容旧查询 |
| `schema_meta` | `version, applied_at, checksum`：迁移审计 |

## 4. 关键查询（包内 SQL 宏以此为准）

```sql
-- 1) 某语言可做哪些阶段（调度入口）
SELECT stage, level FROM lang_capability
WHERE language_version_id = (SELECT id FROM language_version
  WHERE language_id=(SELECT id FROM language WHERE code='python') ORDER BY released_year DESC LIMIT 1);

-- 2) 取某语言的词法规则（按优先级）
SELECT t.name, tt.name AS type, t.pattern
FROM token t JOIN token_type tt ON tt.id=t.token_type_id
WHERE t.language_version_id=? ORDER BY t.priority DESC, t.id;

-- 3) 某解析结果里的语法错误
SELECT d.line_no,d.col_no,d.message,r.name
FROM semantic_diag d JOIN semantic_rule r ON r.id=d.rule_id
WHERE d.parse_id=? AND d.severity IN ('error','fatal') ORDER BY d.line_no,d.col_no;

-- 4) IR op 到某目标语言的模板
SELECT t.body, g.priority FROM gen_rule g
JOIN code_template t ON t.id=g.template_id
WHERE g.ir_op_id=? AND g.language_version_id=? ORDER BY g.priority LIMIT 1;

-- 5) 最近一次验证失败
SELECT c.name,r.status,r.exit_code,r.stderr FROM verify_run r
JOIN verify_case c ON c.id=r.case_id ORDER BY r.created_at DESC LIMIT 20;
```

## 5. 迁移方案（旧 → 新，不丢数据）

| 步骤 | SQL 要点 |
| --- | --- |
| 1 | `RENAME TABLE class TO legacy_class, lang TO legacy_lang, string TO legacy_string, temp TO legacy_temp, token TO legacy_token, token_type TO legacy_token_type, type TO legacy_type;` |
| 2 | 建 33 张新表（31 核心 + string/schema_meta，`code_v2.sql`） |
| 3 | 迁移语言：`INSERT INTO language(code,name) SELECT name,name FROM legacy_type;`（24 行，按需补 spec_url） |
| 4 | 迁移文件后缀：`INSERT INTO file_ext(...) SELECT ... FROM legacy_type;`（`suffix` → `ext`） |
| 5 | 迁移词法类别：`INSERT INTO token_type(name) SELECT name FROM legacy_token_type;`（补 5 类） |
| 6 | 迁移 i18n：`legacy_string` 保持原样（`string` 新表可继续用） |
| 7 | 旧 `class/temp/token` 全空，仅作历史留存；用视图 `v_legacy_class` 等只读兼容 |

## 6. 运维与安全

- **连接**：`Cmy_sql`（host/user/password/db），配置不入库明文；用环境变量或本地配置文件（`.my.cnf`/DSN），代码只读 env。
- **SQL 注入**：C++ 侧只允许"宏模板 + `mysql_real_escape_string` 转义参数"或 `mysql_stmt_*` 预处理；禁止字符串拼接用户输入。
- **字符集**：库/表/连接统一 `utf8mb4`；旧表 `latin1/utf8` 迁移时 `CONVERT TO CHARACTER SET utf8mb4`。
- **索引**：`token(language_version_id, name)`、`ast_node(parse_id, parent_id, ordinal)`、`symbol(parse_id, name)`、`ir_node(program_id, parent_id)`、`verify_run(case_id, created_at)`。
- **分区/归档**：`ast_node/ir_node/debug_event` 增长快，按 `parse_id`/`session_id` 归档；`parse` 保留最近 N 次。
- **备份**：迁移前 `mysqldump code > code_backup_YYYYMMDD.sql`；`schema_meta` 记录版本与校验和。
- **事务**：一次"解析+AST+符号"写入用单事务；失败回滚，避免半棵树。

## 7. 与 C++ 包的接口约定

| C++ 侧 | 表 | 动作 |
| --- | --- | --- |
| `CcodeStore::load_language(code,version)` | language/language_version/lang_capability | `code lang` |
| `CcodeLexer::load_rules(...)` | token/token_type/operator | `code tokenize` |
| `CcodeParser::load_grammar(...)` | grammar_rule/grammar_alt/ast_type | `code parse` |
| `CcodeSemantic::check(parse_id)` | scope/symbol/type_def/semantic_rule | `code check` |
| `CcodeIR::build(parse_id)` | program/ir_node/ir_op | `code ir` |
| `CcodeTransform::apply(program_id,dst)` | transform_rule/construct_map | `code trans` |
| `CcodeGen::emit(program_id,dst)` | code_template/gen_rule | `code generate` |
| `CcodeVerify::run(suite)` | verify_suite/verify_case/verify_run | `code verify` |
| `CcodeDebug::attach(file)` | debug_session/debug_event | `code debug` |

## 8. 落地顺序（数据库侧）

1. `code_v2.sql` 建表 + 种子（16 语言、10 词法类、24 IR op、少量模板/验证套件）。
2. 迁移脚本 `database/code_v2_migrate.sql`（旧表改名 + 数据搬迁 + 视图）。
3. 每个语言补 `lang_capability` 与 token/grammar 数据（先 4 门：C、Python、Go、JS）。
4. 与 `src/code` 的 `CcodeStore` 联调：`code lang`/`code tokenize` 两条命令先通。
5. 验证套件接入外部编译器/解释器（gcc/python/go/node），跑通 `verify`。
