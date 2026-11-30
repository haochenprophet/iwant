# 04 多语言流水线：识别 / 转换 / 生成 / 验证 / 调试

> 依据：`doc/code-database/02-database-design.md`（33 表）、`03-code-package-optimization.md`（C++ 引擎）。
> 核心主张：**不为每门语言写一套编译器**，而是"数据库描述语言 + 一套通用流水线 + 每语言一个适配器"。

## 1. 16 语言能力矩阵（种子见 `code_v2.sql`）

| 语言 | 种子版本 | 语法家族 | 词法难点 | 解析策略 | 语义深度目标 | 验证工具 | 调试适配器 | 目标级别 |
| --- | --- | --- | --- | --- | --- | --- | --- | :---: |
| C | c17 | C-like | 预处理器/宏 | 递归下降 + Pratt | 名字/类型/作用域 | gcc -fsyntax-only | gdb | L3 |
| C++ | cpp17/20 | C-like | 模板/预处理器 | 递归下降 + Pratt（模板子集） | 重载/模板基础 | g++ -fsyntax-only | gdb/lldb | L3 |
| C# | csharp12 | C-like | 属性/字符串插值 | 递归下降 | 类型/名字 | dotnet build | vsdbg | L2 |
| Java | java17 | C-like | 注解/泛型 | 递归下降 | 类型/名字 | javac -Xlint | jdb | L3 |
| Python | python3.11 | 缩进 | 缩进/装饰器/f-string | indentation lexer + PEG | 作用域/推导/类型推断 | python -m py_compile | debugpy | L4 |
| JavaScript | es2023 | C-like | 正则/模板串/ASI | 递归下降 + ASI | 作用域/hoisting | node --check | inspector | L3 |
| TypeScript | ts5 | C-like | 类型语法 | 复用 JS + 类型层 | 类型检查子集 | tsc --noEmit | inspector | L2 |
| Go | go1.22 | C-like | 分号自动插入 | 递归下降 | 类型/接口 | go vet | dlv dap | L3 |
| Rust | rust1.75 | ML | 生命周期/宏 | 递归下降 + Pratt | 借用基础 | cargo check | lldb | L2 |
| PHP | php8.3 | C-like | `$`/heredoc | 递归下降 | 动态类型 | php -l | xdebug | L2 |
| Ruby | ruby3.2 | 脚本 | 无括号/块 | 递归下降 + 缩进提示 | 动态类型 | ruby -c | rdbg | L1 |
| Kotlin | kotlin1.9 | C-like | 类型推断/DSL | 递归下降 | 类型子集 | kotlinc | JDI | L1 |
| Swift | swift5.9 | C-like | 可选绑定 | 递归下降 | 类型子集 | swiftc -parse | lldb | L1 |
| SQL | sql2016 | 声明式 | 方言差异 | 手写 DDL/DML 语法 | 表/列/类型 | mysql --execute | — | L2 |
| Shell | posix | 命令 | 引用/here-doc | 递归下降 + 词分割 | 变量/管道 | sh -n | bashdb | L1 |
| Lua | lua5.4 | 脚本 | 长括号字符串 | 递归下降 | 动态类型 | luac -p | — | L1 |

**级别定义**：L0 仅登记；L1 词法；L2 语法+AST；L3 语义检查；L4 IR+转换/生成；L5 验证+调试闭环。
先做 **C / Python / Go / JS** 四门到 L3–L4，其余按矩阵推进。

## 2. 八阶段流水线（每阶段 = 数据表 + C++ worker + 产物）

```
source_file ──► [1 Loader] ──► [2 Lexer] ──► [3 Parser] ──► [4 AST]
     │                                                          │
     └── [8 Debug] ◄── [7 Verify] ◄── [6 Generator] ◄── [5 IR/Semantic/Transform]
```

| 阶段 | DB 表 | C++ worker | 输入 → 输出 | 失败处理 |
| --- | --- | --- | --- | --- |
| 1 Loader | `project/source_file/file_ext` | `CcodeStore` | 路径 → 编码/换行/BOM 归一 + sha256 | 编码错误 → `parse_status=failed` + diag |
| 2 Lexer | `token_type/token/operator` | `CcodeLexer` | 字节 → token 流（含行列） | 非法字符 → error token + 继续（可恢复） |
| 3 Parser | `grammar_rule/grammar_alt/ast_type` | `CcodeParser` | token 流 → AST + 错误节点 | 错误恢复（panic mode），`parse.status=partial` |
| 4 AST | `ast_node` | `CcodeParser` | 树写入 DB（事务） | 写失败回滚整棵树 |
| 5 Semantic | `scope/symbol/type_def/semantic_rule/semantic_diag` | `CcodeSemantic` | AST → 符号表/类型/诊断 | 未解析符号 → error diag，不中断其它检查 |
| 6 IR | `ir_op/program/ir_node` | `CcodeIR` | AST → SSA-lite IR | 不支持构造 → 保留 `comment/raw` 节点 + 警告 |
| 7 Transform/Gen | `transform_rule/construct_map/code_template/gen_rule` | `CcodeTransform/CcodeGen` | IR + 目标语言 → 源码/AST 差异 | 无规则 → 报"不可转换"清单，绝不静默丢 |
| 8 Verify/Debug | `verify_*/debug_*` | `CcodeVerify/CcodeDebug` | 源码 → 编译/运行/事件 | 超时/崩溃 → `verify_run.status=timeout/error` |

## 3. 各阶段契约

### 3.1 Lexer（数据库驱动）

- 规则来源：`token`（按 `priority DESC`）+ `operator`（最长匹配优先）。
- 输出 token：`{type, text, line, col, begin, end}`；注释/空白进 token 流但可被 parser 跳过。
- 语言适配器只实现差异：Python 缩进栈、Shell 引号、Rust 生命周期切分、JS 正则/ASI。

### 3.2 Parser（两种方言）

- **C-like**：递归下降 + Pratt 表达式；`grammar_rule/alt` 驱动声明/语句选择。
- **缩进语言**：lexer 产出 `indent/dedent` 虚 token，parser 用块栈。
- AST 节点：`ast_node(parse_id, ast_type_id, parent_id, ordinal, token_begin, token_end, attrs)`；
  `attrs` JSON 存字面量/运算符/名称等，避免一列一字段。
- 错误恢复：最小同步集（`;` `}` `:`），错误节点 `attrs.error=true`，不中断整树。

### 3.3 Semantic

- 两遍：先建 `scope/symbol`，再 `typecheck/control_flow`。
- 规则由 `semantic_rule.expr` 描述（表达式解释器或硬编码规则 id 映射），输出 `semantic_diag`。
- 跨语言一致性：同名规则（undeclared/type_mismatch/missing_return）共用同一套诊断码。

### 3.4 IR（SSA-lite，24 个 op）

`const/var/assign/binop/unop/call/member/index/cast/if/while/for/break/continue/return/throw/try/decl/func/class/comment/module/import/set`
（见 `code_v2.sql` 的 `ir_op`）。IR 是**转换的唯一中间层**：source→IR→target，避免 N×M 语言对。

### 3.5 Transform / Generate

- 优先 IR 规则（`transform_rule`），其次构造映射（`construct_map`，如 `std::vector`→`[]T`）。
- 生成用 `code_template`（`{{placeholder}}`）+ `gen_rule`（IR op → 模板，按 priority）。
- 生成器负责：标识符规避、import/using 收集、缩进/换行（目标语言 `language_version.eol`）、确定性输出（import 排序）。
- 不支持构造：生成 `// TODO(iwant): unsupported <construct>` + 原文，写入 `transform_rule` 缺口报告。

### 3.6 Verify

| 类型 | 方法 | 通过标准 |
| --- | --- | --- |
| syntax | 调用语言官方前端（`verify_suite.cmd`） | exit 0 |
| compile | 编译到目标文件 | exit 0 且产物存在 |
| run | 运行 + 比对 stdout/exit | 与 `expected` 一致 |
| roundtrip | source→AST→source（规范化） | 语义等价（AST 同构或规范化文本相等） |
| diff | 与参考实现输出差异 | 差异为空/白名单 |
| lint | `go vet` / `tsc --noEmit` | 无新增错误 |

- 执行封装：超时（`timeout_ms`）、输出捕获（stdout/stderr 各限 1 MB）、工作目录隔离、可选 sandbox（docker/firejail/wasm）。
- 结果写 `verify_run`；失败保留 `diff` 供回归。

### 3.7 Debug（DAP）

- 会话：`debug_session(adapter, cmd, breakpoints JSON)`；事件：`debug_event(seq, kind, payload JSON)`。
- 支持的 DAP 请求：`initialize/launch/setBreakpoints/configurationDone/continue/next/stepIn/stepOut/stackTrace/scopes/variables/evaluate/exceptionInfo/disconnect`。
- 适配器：gdb/lldb（C/C++/Rust）、debugpy（Python）、node inspector（JS/TS）、dlv dap（Go）、jdb/JDI（Java/Kotlin）、vsdbg（C#）、xdebug（PHP）、bashdb（Shell）。
- 回放：按 `seq` 重放事件即可还原一次调试；与 `parse/ast_node` 关联可定位"断点落在哪个 AST 节点"。

## 4. 转换策略（务实边界）

1. **同族优先**：C-like ↔ C-like（C/C++/Java/C#/Go/JS/TS）走 IR 直译，成功率最高。
2. **跨范式降级**：OOP→过程式（class→struct+函数）、函数式→命令式（map/filter→循环），规则入库、逐条验收。
3. **惯用法映射**：容器/字符串/IO/并发按 `construct_map` 表处理；每新增一条要有测试用例。
4. **不可转换要显式**：宏、模板元编程、Rust 借用、JS 动态特性 → 诊断 + TODO，不伪造成功。
5. **双向验证**：source→target 生成后，尽量 target 编译/运行；无法运行时做 AST 级 roundtrip。

## 5. 能力分级与里程碑

| 级别 | 含义 | 交付判据 |
| --- | --- | --- |
| L0 | 登记 | `language/file_ext` 有数据 |
| L1 | 词法 | 词表 ≥200 token，分词 golden 通过 |
| L2 | 语法/AST | 覆盖该语言 80% 常用构造，AST 可导出 JSON |
| L3 | 语义 | 3 类诊断（未声明/类型/控制流）正反例通过 |
| L4 | IR/转换/生成 | 10 个构造 → 目标语言可编译 |
| L5 | 验证/调试 | 验证套件 ≥20 用例；DAP 断点/step/变量可用 |

里程碑：P0 库+连接 → P1 C++/Python 词法 → P2 C 子集+Python 块 → P3 语义 → P4 IR+生成 → P5 转换 → P6 验证 → P7 调试。

## 6. 新增一门语言的步骤（零改主流程）

1. `INSERT language/language_version/file_ext`。
2. 导入词表：`token`（关键字/字面量/注释正则）+ `operator`（优先级）。
3. 写 `grammar_rule/grammar_alt`（或复用 C-like 模板）+ `ast_type` 映射。
4. 配 `lang_capability`（初始 L0/L1）。
5. 写适配器类 `CcodeLang<X>`（只实现词法/语法差异回调）。
6. 加 `verify_suite`（官方前端命令）+ 10 个 `verify_case`。
7. 跑 §2 流水线，按级别升级 `lang_capability`。

## 7. 风险与边界

| 风险 | 对策 |
| --- | --- |
| C++ 模板/Rust 借用语义极深 | 只做子集（L2-L3）；无法建模的写"不支持"清单 |
| 方言差异（SQL/Shell/JS） | 按 `language_version` 分版本词表与语法 |
| 动态语言语义（Python/JS） | 类型推断只做局部；动态特性用 `semantic_rule` 警告而非报错 |
| 生成代码不可读 | 模板 + 格式化 + import 排序；黄金文件回归 |
| 调试器差异大 | 统一走 DAP；非 DAP 工具写协议桥（gdb/MI、JDI） |
| 数据库膨胀 | `parse/ast_node/ir_node/debug_event` 按时间归档；sha 去重 |
