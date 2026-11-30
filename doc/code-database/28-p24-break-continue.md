# 28 P24：循环控制 break / continue

> 前置：P22 for 循环（`26-p22-for-loop.md`）。本轮补全循环控制语句。
> 验证：编译 0 warning；`smoke.ps1` **238/238 PASS**（新增 16 项 break/continue 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 语法 | `break;` / `continue;` → `Break` / `Continue` 节点（分号校验） | `src/code/code_parser.cpp` |
| IR | `ir:break` / `ir:continue` 行 | `code_ir.cpp` |
| 生成 | C++ `break;` / `continue;`；Python `break` / `continue` | `code_gen.cpp` |
| 知识 | `cpp.kdb` 增加 `keyword break`、`keyword continue`（关键字 15→17） | `knowledge/cpp.kdb` |
| 样例 | `loop_break.cpp`：for + if + break/continue | `validation/samples/` |

## 2. 实测

```powershell
code_cli.exe parse samples\loop_break.cpp knowledge\cpp.kdb
...
  For
    ...
    Block
      If
        Block
          Break
      If
        Block
          Continue
      Assign ...
```

生成 C++（编译通过）：

```cpp
for (int i = 0; (i < 11); i = (i + 1))
{
	if ((i > 5))
	{
		break;
	}
	if ((i == 3))
	{
		continue;
	}
	s = (s + i);
}
```

生成 Python（`py_compile` 通过）：while 翻译 + 缩进正确的 `break` / `continue`。

- `check sem_errors=0`；`verify pass`
- 关键字计数 17 已同步 smoke / `test_kdb_sql_sync.py`（17/17）

## 3. 本轮修复（开发期）

1. 词表缺 `break/continue` 会被当 identifier → 语义 undeclared；已补关键字并同步所有计数断言。
2. 生成器大小写：AST 节点名 `Break/Continue` 直接输出会大小写错误；生成时规范化为小写关键字。

## 4. 限制 / 下一步（P25）

- 未做上下文检查：`break;` 在循环外也能解析/生成（C++ 编译器会报错；语义层未拦截）→ 记入路线图。
- 无 `do-while`、`for-range`、`switch`。
- P25：**文档校订 + 技能卡更新**：
  - `ai/skills/iwant-code-database/SKILL.md` 写入 P0–P24 状态、17 命令、门禁数字（238/238）；
  - `DEVELOPER-GUIDE.md`、`ai/kb/25` 数字与阶段索引刷新；
  - 全量跑一次 code smoke + file smoke 确认无回归；tag `code-package-p25`。
