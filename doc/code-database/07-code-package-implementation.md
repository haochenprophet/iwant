# 07 code 包实现进展：P0–P2（知识 → 词法 → AST）

> 对应方案：[03-code-package-optimization.md](03-code-package-optimization.md)、[05-selfgen-closed-loop.md](05-selfgen-closed-loop.md)。
> 本次实现：`Ccode` 动作扩展 + 3 个 worker + 独立验证壳；**已编译 0 warning、22/22 行为断言通过**。

## 1. 已完成（P0–P2 的一部分）

| 层 | 实现 | 文件 |
| --- | --- | --- |
| 动作 | `lang=BIT4`、`tokenize=BIT5`、`parse=BIT6`（纯 BITn，锚行不变） | `src/code/code_action.h`、`code_action.i` |
| 知识 | `CcodeKnowledge`：加载 `.kdb`（`language/version/keyword/operator`），统计/查询/优先级 | `src/code/code_knowledge.{h,cpp}` |
| 词法 | `CcodeLexer`：标识符/关键字/数字/字符串/注释/运算符/标点/错误；行列号 | `src/code/code_lexer.{h,cpp}` |
| 语法 | `CcodeParser`：声明/赋值/if/else/while/return/block/表达式（Pratt）+ AST + 错误恢复 | `src/code/code_parser.{h,cpp}` |
| 命令 | `Ccode::deal_cmd` 新词路由：`code lang/tokenize/parse`；**旧生成命令行为不变** | `src/code/code.cpp`、`code.h` |
| 验证 | Zig clang 编译真实 `src/code` + `src/file` + 桩；独立 CLI 壳 | `ai/code-package/validation/` |

## 2. 命令行（当前可运行）

```powershell
code_cli.exe lang     knowledge\cpp.kdb
code_cli.exe tokenize samples\sample.cpp knowledge\cpp.kdb
code_cli.exe parse    samples\sample.cpp knowledge\cpp.kdb
```

实测输出（节选）：

```
$ code_cli lang knowledge\cpp.kdb
knowledge lang=cpp version=cpp17 keywords=14 operators=14

$ code_cli tokenize samples\sample.cpp knowledge\cpp.kdb
1:1 comment // sample.cpp - C-like subset ...
2:1 keyword int
2:5 identifier x
2:7 operator =
...
tokens=50

$ code_cli parse samples\sample.cpp knowledge\cpp.kdb
Program
  VarDecl int x
    Binary +
      Number 1
      Binary *
        Number 2
        Number 3
  If
    Binary >
      Ident x
      Number 3
...
ast_nodes=32 errors=0
```

负例（语法错误必须带行号/退出 1）：

```
$ code_cli parse samples\bad.cpp knowledge\cpp.kdb
error:2:7 expected ';' after declaration (near '=')
error:3:11 expected ')' after if condition (near '{')
...
errors=2      (exit=1)
```

## 3. 知识格式 `.kdb`（为什么先不用 MySQL）

本机没有 MySQL 客户端，且 `src/code` 当前不依赖数据库；为了先把"知识→词法→语法"闭环跑通，
采用与 v2 表字段一一对应的文本格式（可脚本从 `token`/`operator` 表导出）：

```
language cpp
version cpp17
keyword int
keyword if
operator + 12 left
operator * 13 left
```

迁移路径：`code_v2.sql` 的 `language_version/token/operator` → 导出脚本 → `.kdb`；
`CcodeStore : Cmy_sql` 就绪后，`CcodeKnowledge::load` 改为"先库后文件"双源。

## 4. 验证（可复跑）

```powershell
powershell -File ai\code-package\validation\build.ps1   # [build] ok（0 warning）
powershell -File ai\code-package\validation\smoke.ps1   # code-cli: pass=22 fail=0
```

断言覆盖：知识统计、4 类 token、注释、50 token、AST 根/声明/优先级/If/While/Return、
`ast_nodes=32`、错误行号、错误数、缺失知识文件报错、退出码（正例 0 / 负例 1）。

## 5. 关键设计决定

1. **旧命令零改动**：新命令只在 `argv[1]` 命中 `lang/tokenize/parse` 时路由；`code <path> <pack> <action>` 仍走原逻辑。
2. **知识先文本后数据库**：`.kdb` 是 `token/operator` 表的投影，避免在无 MySQL 环境下阻塞。
3. **错误可定位**：所有诊断 `error:line:col message`；解析失败仍输出部分 AST（便于修复环）。
4. **动作纯 BITn**：`BIT4..BIT6`，不与自然序号混用（stock 包教训）。
5. **可验证优先**：真实 `src/code/code.cpp` 参与编译（不是只测 worker），CLI 走真实 `deal_cmd`。

## 6. 未完成（P3–P8）

| 阶段 | 内容 |
| --- | --- |
| P3 | `CcodeStore : Cmy_sql`（MySQL 连接/查询/事务）；`.kdb` 与 `token/operator` 表双向同步 |
| P4 | 语义检查（作用域/符号/未声明/类型不匹配）→ `semantic_diag` |
| P5 | IR（`ir_op/ir_node`）+ 生成（`code_template/gen_rule`）→ C++/Python |
| P6 | `CcodeVerify`（g++/py_compile/go vet）+ 修复环 |
| P7 | `CcodeDebug`（DAP） |
| P8 | 自举：从 `ast_type/token` 生成 `code_*` 词条类并编译 |

## 7. 风险与限制（当前如实记录）

- 解析器只覆盖 C-like 子集：没有函数定义/调用/数组/结构体/指针/模板；变量声明类型仅内置词。
- 知识文件是手写样例（14 关键字/14 运算符），不是完整 C++ 词表。
- 未接 MySQL；`lang` 只读文件，不查 `lang_capability`。
- 未做性能优化（token/AST 全内存，适合教学/验证规模）。
