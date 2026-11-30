# 26 P22：C-like for 循环

> 前置：P21 左值赋值（`25-p21-lvalue-assign.md`）。本轮支持 `for (init; cond; step)`，并生成 C++/Python。
> 验证：编译 0 warning；`smoke.ps1` **222/222 PASS**（新增 13 项 for 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 语法 | `for (<init>; <cond>; <step>) <stmt>`；init/step 支持声明、赋值、空 | `src/code/code_parser.cpp` |
| AST | `For` 节点 kids=[init, cond, step, body] | 同上 |
| 语义 | 与 while 一致：`for` 为关键字，初始化声明进符号表；无新增规则 | `code_semantic.cpp` |
| IR | `ir:for` 行 + 子节点 | `code_ir.cpp` |
| 生成 | C++：`for (init; cond; step) { body }`；Python：翻译为 `init; while cond: body; step` | `code_gen.cpp` |
| 知识 | `cpp.kdb` 增加 `keyword for`（关键字 14→15；smoke/单测同步更新） | `validation/knowledge/cpp.kdb` |

## 2. 实测

```powershell
code_cli.exe parse samples\forloop.cpp knowledge\cpp.kdb
Program
  VarDecl int s
    Number 0
  For
    VarDecl int i
      Number 0
    Binary <
      Ident i
      Number 5
    Assign
      Ident i
      Binary +
        Ident i
        Number 1
    Block
      Assign ...
  Return ...
```

生成 C++（可编译）：

```cpp
int main()
{
	int s = 0;
	for (int i = 0; (i < 5); i = (i + 1))
	{
		s = (s + i);
	}
	return s;
}
```

生成 Python（`py_compile` 通过）：

```python
def main():
    s = 0
    i = 0
    while (i < 5):
        s = (s + i)
        i = (i + 1)
    return s
```

- `check`：`sem_errors=0`；`verify`：`verify_result=pass`

## 3. 本轮修复

1. **`for` 不在词表**：词法器把它当 identifier → parser 走 ExprStmt 报错；已加入 `cpp.kdb`（并同步 14→15 的所有断言）。
2. **for step 被当成表达式**：`i = i + 1` 被 Pratt 以 `=` 二元解析，step 为空；改为"先解析 lhs（prec 3）再识别 `=`"。
3. **Python 初始化带类型**：`inline_stmt(VarDecl)` 输出 `int i = 0`；增加 `py` 参数，Python 只输出 `i = 0`。

## 4. 限制 / 下一步（P23）

- 无 `do-while`、`break/continue`、`for-range`；无 `for` 内多变量/逗号表达式。
- Python 生成用 while 等价翻译（非 `range`），语义一致但风格不同。
- P23：**最终全量回归 + 发布说明**：跑 file 60/12/39 + code 222/222 + demo 18 + 静态检查 + Python 单测；
  更新 `DEVELOPER-GUIDE.md` 命令表/门禁数字；写 `27-p23-final-release.md`；tag `code-package-p23`。
