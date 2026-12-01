# 153 — P156：capability 的 vcs 命令结构化

> 轮次：P156（goal 第 52 轮）｜写域：本文、`ai/code-package/validation/capability.json`（新增字段）、README/状态计数｜状态：冻结于 smoke 631/631

## 1. 背景

P106–P155 每轮都往 capability 的 `vcs-object-store` note 末尾追加字符串，note 已成为长句历史。P156 把命令清单结构化：

- `items[]` 中 `construct = "vcs-object-store"` 条目新增两个字段：
  - `vcs_commands`: 34 个已实现子命令名数组（不含 `help` 与别名）；
  - `vcs_command_count`: 34；
- 原 `note` 字段保持不变（作为摘要与历史说明），不做破坏性缩短，避免既有文档引用失效；
- `capability_check.py` 与 `tools_check.py` 均无需改动（检查器只校验 items 的 construct/status/sample/smoke 字段），实测仍 **35/35/0/0**、checkers=17。

## 2. 验证（实测）

- `capability_check.py`：`capability=ok total=35 supported=35 partial=0 planned=0`
- `tools_check.py`：`tools_check=ok checkers=17 failed=0 skipped=0`
- `python json.load`：35 items，`vcs_commands` 34 项
- `build.ps1` 0/0（47 源）、`smoke.ps1` **631/631**（本轮无 src/smoke 改动）
- 文档计数 01–153

## 3. 限制（如实）

- 命令清单是静态数组，未与 `code_vcs.cpp` 分派表自动校验（可用 help_consistency 的思路扩展，列 P157）。
- 未缩短 note（历史可追溯优先）；后续可把 P106–P155 历史迁移到独立文档再瘦身。
- 本轮无 C++ 或 smoke 变化，未跑 diff 门禁。

## 4. P157 建议

1. **capability 命令表自动校验**：从 `code_vcs.cpp` 的 `cmd == "..."` 提取命令集，与 `vcs_commands` 比对（+1 smoke 或 tools checker）。
2. **note 瘦身**：把逐轮历史迁到 `doc/code-database/131` 矩阵文档，note 只留「见 131」。
3. diff 基线归档、递归 submodule、SHA-1 全链路。

## 5. 验证现状

- capability 35（35/0/0，vcs_commands=34）、build 47 源 0/0、smoke **631/631**、docs 01–153
- tag `code-package-p156`
