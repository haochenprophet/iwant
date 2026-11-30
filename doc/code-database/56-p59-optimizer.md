# 56 P59：CcodeOptimize AST 优化器（解冻 + code 代码优化）

> 时间：2026-11-30 15:55。用户新指令：**截止延至 2026-12-03 18:00**，解冻并继续
> "code class + code database" 开发，加入 code 代码优化。本轮落地 AST 优化器与 `opt` 命令。
> 验证：编译 0 warning；`smoke.ps1` **335/335 PASS**；build_gen 变体恢复通过。

## 1. 解冻

`53-p54-freeze.md` 的维护冻结自本轮解除：允许新增语法/优化特性；仍需满足
"编译 0 warning + 全量门禁 + 文档 + commit/push"。

## 2. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeOptimize` | AST 级优化：常量折叠（算术/比较）、`*1`/`+0`/`-0`/`*0` 恒等、`-number` 折叠、`if(常量)` 化简、`while(0)` 移除 | `src/code/code_optimize.{h,cpp}` |
| 生成复用 | `CcodeGen::gen_ast`（从 AST 直接生成 cpp/py，供优化后输出） | `src/code/code_gen.{h,cpp}` |
| 动作 | `opt=BIT17`：`code opt <src> <kdb> [cpp|py] [out]` | `code_action.h/.i`、`code.cpp` |
| 动作表 | `actions.kdb` 补 `opt`（17 条命令） | `validation/actions.kdb` |
| 能力矩阵 | `optimize` supported（18 条：17 supported / 0 partial / 1 planned） | `capability.json` |

## 3. 实测

```powershell
code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb
opt_stats folded=2 if_removed=1 identities=2 nodes_before=.. nodes_after=.. parse_errors=0

code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb cpp out.cpp
# int x = 5; / int y = x; / x = x; / return x;  （无 if）
# zig c++ 编译通过
```

样例 `optimize.cpp`：

```cpp
int x = 2 + 3;      // -> 5
int y = x * 1;      // -> x
if (1) {            // -> 保留 then 分支
	x = x + 0;      // -> x = x
} else {
	x = 9;          // -> 丢弃
}
return x;
```

## 4. 测试（335 项中 opt 相关 9 项）

- `opt` 正例：exit 0、`folded>=1`、`if_removed>=1`、`identities>=1`、节点数下降
- `opt ... cpp out.cpp`：生成含 `int x = 5;`、无 `if (`、编译通过
- `actiongen` 17 动作（含 opt）+ build_gen 变体

## 5. 本轮修复

1. 批量编辑时把 `\n` 写成字面量（`` `n ``），导致 `code.cpp`/`build.ps1`/`build_gen.ps1` 语法或链接错误；
   已清理为真实换行并复跑全绿。
2. `build_gen.ps1` 源列表补 `code_optimize.cpp`，修复 opt_cmd 未定义符号。

## 6. 限制 / 下一步（P60）

- 常量折叠仅整数域（`strtoll`），无浮点/溢出检测；无死代码删除/循环展开/代数重排。
- `opt` 对 Python 源可解析但生成路径未做 Python 专项验证（py 目标可用 gen_ast）。
- P60：**第十一轮全量回归 + code class/database 优化阶段总结**：
  - 全部门禁（file 60/12/39、code 335/335、build_gen、demo、静态、单测、doc links、capability、action_diff）
  - 归档/README/kb25/guide/AGENTS 更新；tag `code-package-p60`；推送 ≤3 次
