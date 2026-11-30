# 45 P44：`tokenize` 分类统计

> 前置：P43 gen 风格（`44-p43-gen-style.md`）。维护轮小步增强：词法输出附加按类型统计。
> 验证：编译 0 warning；`smoke.ps1` **314/314 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 统计行 | `dump` 末尾追加 `token_stats keyword=.. identifier=.. number=.. string=.. operator=.. punct=.. comment=.. error=.. indent=.. dedent=.. newline=.. total=..` | `src/code/code_lexer.cpp` |
| 兼容 | 逐行 token 输出与 `tokens=N` 保持不变（附加行） | 同上 |

## 2. 实测

```powershell
code_cli.exe tokenize samples\sample.cpp knowledge\cpp.kdb
1:1 keyword int
...
tokens=50
token_stats keyword=11 identifier=14 number=8 string=1 operator=9 punct=6 comment=1 error=0 indent=0 dedent=0 newline=0 total=50
```

Python 源（`py_good.py`）：

```
token_stats keyword=9 ... indent=3 dedent=3 newline=...
```

错误样例（`@@`）：

```
token_stats ... error=2 total=...
```

## 3. 测试（314 项中 stats 相关 6 项）

- stats 行存在、`error=0`、`total == tokens`
- Python：`keyword>=8`、`indent>=1`
- 错误字符：`error>=1`

## 4. 限制 / 下一步（P45）

- 统计按 token kind 汇总，不含按行/按运算符细分；Python 的 indent/dedent/newline 单列。
- 统计行属于新增输出，依赖旧输出的脚本需允许额外行（已保持既有行不变）。
- P45：**第七轮全量回归 + 最终维护总结**：全部门禁（file 60/12/39、code 314/314、build_gen、demo、静态、
  单测、doc links、capability、action_diff）；更新归档；tag `code-package-p45`；推送 ≤3 次。
