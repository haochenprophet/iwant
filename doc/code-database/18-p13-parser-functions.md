# 18 P13：解析器扩展（函数 / 调用 / 数组）

> 前置：P12 全量回归（`17-final-regression.md`）。本轮把语言子集从"顶层语句"扩到
> **函数定义 + 调用 + 数组**，并同步扩展语义、IR、代码生成与验证。
> 验证：编译 0 warning；`smoke.ps1` **150/150 PASS**（新增 22 项 functions 断言）。

## 1. 语法扩展

| 构造 | 语法 | AST | 说明 |
| --- | --- | --- | --- |
| 函数定义 | `int add(int a, int b) { ... }` | `FunctionDecl` + `Param` + `Block` | 顶层函数 |
| 调用 | `add(1, 2)` | `Call`（value=函数名，kids=实参） | postfix，链式解析 |
| 数组声明 | `int arr[10];` | `VarDecl` + `ArraySize` | 大小表达式 |
| 下标 | `arr[0]` | `Index`（kids=base,index） | postfix，可与调用链式组合 |

## 2. 语义扩展

- 函数名进入符号表（type=`function`），参数进入符号表（避免函数体内 undeclared 误报）
- **调用 arity 检查**：实参个数 ≠ 形参个数 → `sem-error:... arity`
- 未声明函数调用仍报 `undeclared`
- 重复函数/变量名报 `duplicate`

## 3. IR / 生成 / 验证

IR 新增行：`func int add`、`param int a`、`call add`、`index`、`arraysize`。

C++ 生成（节选）：

```cpp
int add(int a, int b)
{
	return (a + b);
}

int main()
{
	int x = add(1, 2);
	int arr[10];
	return (arr[0] + x);
}
```

Python 生成：

```python
def add(a, b):
    return (a + b)

def main():
    x = add(1, 2)
    arr = [0] * (10)
    return (arr[0] + x)
```

- 生成的 C++ 用 `zig c++ -std=c++11 -c` 编译通过；
- 生成的 Python `py_compile` 通过；
- `verify functions.cpp cpp` → pass；`functions_bad.cpp` → `reason=semantic`（arity + undeclared）。

## 4. 本轮修复的真实缺陷

- `CcodeGen::expr`（style A 全括号路径）没有处理 `Call`/`Index`，导致：
  - `int x = add(1, 2);` 生成 `int x = add;`（编译失败）
  - `arr[0]` 生成 `0`
  修复：style A 对 `Call/Index` 委托给 `expr_prec`；由 smoke 的"生成 C++ 编译"用例真正抓出。

## 5. 测试（150 项中 functions 相关 22 项）

- 解析：`FunctionDecl int add` / `Param int a` / `Call add` / `Index` / `errors=0`
- 语义：正例 `sem_errors=0 symbols>=5`；负例 arity + undeclared 同时报告
- IR：`func int add`、`call add`、`index`
- 生成：C++ 含函数定义/调用/数组且可编译；Python 含 `def add(a, b):` 且可编译
- 验证：正例 pass、负例 semantic fail

## 6. 限制 / 下一步（P14）

- 无局部作用域：函数内变量仍进全局符号表；嵌套作用域/遮蔽未实现。
- 无返回类型检查、无数组赋值（`arr[0] = x;` 暂不支持，需 lvalue 表达式语句）。
- 类型系统仅内置数值类型 + 字符串字面量。
- P14：**项目级 scan**：`code scan <dir> <language>` 递归扫描源文件、逐个词法/解析/统计，
  输出文件数/行数/token 数/错误数汇总，并写 `scan.jsonl` 清单。
