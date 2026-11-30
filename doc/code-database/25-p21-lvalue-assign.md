# 25 P21：C-like 左值赋值

> 前置：P20 Python 知识（`24-p20-python-knowledge.md`）。本轮支持 `arr[0] = 7;` 等左值赋值，
> 并统一赋值 AST 结构。验证：编译 0 warning；`smoke.ps1` **209/209 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 语法 | 语句统一为：`<expr(>赋值优先级)> (= <expr>)? ;`；左值可为 Ident / Index | `src/code/code_parser.cpp` |
| AST | `Assign` 统一为 kids=[lhs, rhs]；兼容旧式（value=名字，1 kid） | 同上 |
| 语义 | 赋值目标是函数名 → `assign_function`；未声明目标 → `undeclared` | `code_semantic.cpp` |
| IR | `assign` 行 + 左/右子节点（`ir:assign`、`ir:index`） | `code_ir.cpp` |
| 生成 | C++ `lhs = rhs;`、Python `lhs = rhs`；支持 `arr[0] = 7;` | `code_gen.cpp` |

## 2. 实测

```powershell
code_cli.exe parse samples\lvalue.cpp knowledge\cpp.kdb
Program
  VarDecl int arr
    ArraySize ...
  Assign
    Index ...
    Number 7
  ...
ast_nodes=... errors=0
```

```cpp
// 生成 C++
int arr[3];
arr[0] = 7;
int x;
x = (arr[0] + 1);
return x;
```

- `check`：`sem_errors=0`
- `verify`：`verify_result=pass`（zig c++ 编译通过）
- 负例 `lvalue_bad.cpp`：`assign_function` + `undeclared y`，退出 1

## 3. 兼容性变化

- 统一赋值结构后，`sample.cpp` 的 AST 节点数 32 → **35**（两处赋值各多 1 个 lhs 节点）；
  已同步更新 smoke 断言（`parse`/`build_gen` 两处）。
- 旧式 `Assign`（value + 1 kid）仍被 gen/IR 支持，保证历史样例可用。

## 4. 限制 / 下一步（P22）

- 链式赋值 `x = y = 3` 会被解析为 `x = (y = 3)`（C++ 合法、Python 生成语义不同）；暂不特殊处理。
- 无数组越界检查、无赋值类型检查（`int x; x = "s";` 仅走 type_mismatch 的旧规则，覆盖不完整）。
- 下标赋值不检查数组维度（`arr[99] = 1;` 不报错）。
- P22：**Python 缩进语法**：lexer 产出 `indent/dedent` 虚 token，parser 用块栈支持
  `def/if/elif/else/for/while/return`；生成/验证仍走 Python 目标，形成第二种语言形态的完整链路。
