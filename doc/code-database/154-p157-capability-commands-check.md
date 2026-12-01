# 154 — P157：capability 命令表自动校验

> 轮次：P157（goal 第 53 轮）｜写域：本文、新增 `capability_commands_check.py`、smoke +1、README/状态计数｜状态：冻结于 smoke 632/632

## 1. 改动

P156 把 34 个 vcs 子命令结构化为 capability 的 `vcs_commands` 字段，但只是静态数据。P157 新增自动校验器 `ai/code-package/tools/capability_commands_check.py`：

- 解析 `src/code/code_vcs.cpp` 中 `cmd == "<name>"` 分派比较（剔除 `help` 与 `-h`/`--help` 别名），得到实际分派集合；
- 读取 `capability.json` 的 `items[construct == "vcs-object-store"].vcs_commands`；
- 双向比对：分派未登记 → `dispatch not listed`，登记未分派 → `listed not dispatched`；全等输出 `capability_commands=ok commands=34`，exit 1 失败；
- 因 `tools_check.py` 按 `*_check.py` 动态发现，checkers **17 → 18**，无需改其代码；
- smoke 新增 `Check 'capability commands check'` → **631 → 632**；同时把 `tools check list` 断言的 `checkers=17` 更新为 `18`。

## 2. 验证（实测）

- `capability_commands_check.py`：`capability_commands=ok commands=34`
- `tools_check.py`：`tools_check=ok checkers=18 failed=0 skipped=0`
- `build.ps1` 0 error / 0 warning（47 源）；`smoke.ps1` **632/632 PASS**（新增断言 PASS，原有断言含 `tools check list` 全绿）
- 负控（人工移除 `read-tree`）可报 `dispatch not listed` exit1（脚本逻辑直接覆盖）

## 3. 限制（如实）

- 正则只匹配 `cmd == "<name>"` 形式，若分派改为查表/其它形式会漏检（当前命令层即此形式）。
- 别名（`-h`/`--help`/`/?`）按「以 `-` 开头或 `?`」剔除，新增其它别名需同步规则。
- note 瘦身未做（P156 遗留）；本轮无 src 变更，未跑 diff 门禁。

## 4. P158 建议

1. **note 瘦身**：P106–P155 逐轮历史迁至 `doc/code-database/131` 矩阵附录，note 缩为「见 131/153/154」。
2. **diff 基线归档**：`validation/baseline/` 约定 + `.gitignore`，`gate -WithDiff` 默认取该目录。
3. 递归 submodule、SHA-1 全链路。

## 5. 验证现状

- checkers=18、capability 35（35/0/0，vcs_commands=34）、build 47 源 0/0、smoke **632/632**、docs 01–154
- tag `code-package-p157`
