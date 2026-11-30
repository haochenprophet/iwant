# 57 P60：死代码删除（优化器增强）

> 前置：P59 解冻 + `CcodeOptimize`（`56-p59-optimizer.md`）。用户新要求：每轮附带
> code class 与 code database 的优化建议。本轮加入 Block 级死代码删除。
> 验证：编译 0 warning；`smoke.ps1` **342/342 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 死代码删除 | `Block` 中 `Return/Break/Continue` 之后的语句移除；空 Block 折叠为 `Empty` | `src/code/code_optimize.cpp` |
| 统计 | `opt_stats` 增加 `dead_removed` | 同上 |
| 样例 | `deadcode.cpp`：函数 `return` 后不可达赋值 + 顶层常量表达式 | `validation/samples/` |

## 2. 实测

```powershell
code_cli.exe opt samples\deadcode.cpp knowledge\cpp.kdb
opt_stats folded=1 if_removed=0 identities=0 dead_removed=1 nodes_before=17 nodes_after=12 parse_errors=0

code_cli.exe opt samples\deadcode.cpp knowledge\cpp.kdb cpp out.cpp
# int f(int a) { return (a + 1); }（a = 9 已删除）
# int x = 4;
# zig c++ 编译通过
```

## 3. 测试（342 项中 deadcode 相关 7 项）

- `opt` 正例：exit 0、`dead_removed>=1`、`folded>=1`
- 生成代码：`int x = 4;`、不含 `a = 9`、编译通过
- 既有 opt 用例（常量折叠/if 化简/恒等/节点下降）继续通过

## 4. 限制

- DCE 基于"终止语句后不可达"的局部规则；无跨块/控制流图分析。
- Python 源可解析优化，但当前死代码规则针对 C-like 终止语句（`return/break/continue` 同名兼容）。

## 5. 下一轮 code class / code database 优化建议（P61 推荐执行）

### code class（C++ 侧）
1. **优化器 Pass 化**：把 `CcodeOptimize::optimize` 拆成 `Pass`（constant_fold / identity / if_simplify / dead_code），
   支持按名称启停与逐 pass 计数（为后续 DB 驱动准备）。
2. **规则计数对齐数据库**：`opt_stats` 增加按规则名的计数（`fold=… add_zero=… dead_after_return=…`），
   与 `opt_rule.code` 一一对应。
3. **接入 verify/debug**：`verify`/`debug` 可选 `opt` 开关，trace 记录优化前后节点数与规则命中。

### code database（DB 侧）
1. 在 `code_v3_selfgen.sql` 增补 **`opt_rule`** 表（`id/code/kind/pattern/priority/enabled/note`）与种子：
   `const_fold`、`mul_one`、`add_zero`、`if_const`、`dead_after_term`。
2. `kdb_sql_sync.py` 扩展 `opt_rules` 的 kdb↔SQL 互转与往返校验；`opt_rule` 作为优化器规则来源（数据优先）。
3. 能力矩阵（`capability.json` 的 optimize）增加 `rules` 列表，并在 CI 校验"实现的规则 ⊆ 数据库种子"。

**P61 建议**：先做 `opt_rule` 表 + 种子 SQL + `tools/opt_rules_check.py`（校验规则名与优化器实现/统计一致），
smoke 增门禁；随后 P62 将优化器改为规则计数驱动。
