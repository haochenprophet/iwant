# 31 P28：do-while 循环

> 前置：P27 文档链接检查（`30-p27-doc-links.md`）。本轮补全第三种循环语句。
> 验证：编译 0 warning；`smoke.ps1` **252/252 PASS**（新增 13 项 dowhile 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 语法 | `do <stmt> while ( <expr> ) ;` → `DoWhile` kids=[body, cond] | `src/code/code_parser.cpp` |
| IR | `ir:dowhile` 行 | `code_ir.cpp` |
| 生成 | C++ `do { body } while (cond);`；Python `while True: body; if not (cond): break` | `code_gen.cpp` |
| 知识 | `cpp.kdb` 增加 `keyword do`（关键字 17→18） | `knowledge/cpp.kdb` |
| 样例 | `dowhile.cpp` | `validation/samples/` |

## 2. 实测

```powershell
code_cli.exe parse samples\dowhile.cpp knowledge\cpp.kdb
...
  DoWhile
    Block
      Assign ...
    Binary <
      Ident i
      Number 3
```

生成 C++（编译通过）：

```cpp
int main()
{
	int i = 0;
	do
	{
		i = (i + 1);
	}
	while ((i < 3));
	return i;
}
```

生成 Python（`py_compile` 通过）：

```python
def main():
    i = 0
    while True:
        i = (i + 1)
        if not (i < 3):
            break
    return i
```

- `check sem_errors=0`；`verify pass`
- 关键字计数 18 已同步 smoke / `test_kdb_sql_sync.py`

## 3. 本轮修复（开发期）

- 词表缺 `do` 时，`do` 被当 identifier，解析在 `{` 处报 "expected ';' after expression"；
  补关键字后正常。再次验证"新语言构造必须先在 kdb 声明"这条约束。

## 4. 限制 / 下一步（P29）

- `do-while` 条件里的 `continue` 语义在 Python 翻译中与 C++ 不完全等价（Python 的 continue 会跳过条件判断后的 break 行）；当前样例未覆盖，已记入限制。
- 无 `switch`、`for-range`、`goto`。
- P29：**第四轮全量回归 + 最终交付总结**：
  - 全部门禁（file 60/12/39、code 252/252、build_gen、demo 18、静态检查、Python 单测、doc links）；
  - 写 `32-p29-final-delivery.md`（P0–P28 总表、增长曲线、交付物、限制、路线）；
  - 更新 README/kb25/DEVELOPER-GUIDE/AGENTS；tag `code-package-p29`；推送 ≤3 次。
