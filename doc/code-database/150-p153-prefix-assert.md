# 150 — P153：gitlink add 前缀断言落地

> 轮次：P153（goal 第 49 轮）｜写域：本文、smoke +1 断言、README/状态计数｜状态：冻结于 smoke 629/629

## 1. 背景

P152 在 `Ccode_vcs_tree::add_file` 加了「已登记 gitlink 前缀守门」，但当轮的专用 smoke 断言写法错误被撤销。P153 用与 P148 相同的手工夹具补上断言：

- 夹具：临时 `.code` 仓库，文本 L1 index 写入 `160000 <64hex 占位> 0 sub`；工作区创建 `sub/inner.txt`；
- 执行 `vcs add sub/inner.txt`，断言 `vcs_add=ok added=0` **且** index 中不出现 `inner`（内容未暂存）；
- `Check 'vcs add skips gitlink prefix'` → smoke **628 → 629**。

## 2. 验证（实测）

- `build.ps1`：**0 error / 0 warning**（47 源）
- `smoke.ps1`：**629/629 PASS**（新增断言 PASS；P148 两条 gitlink 断言与全量 628 无回归）
- `gate.ps1 -SkipBuild`：smoke stage `tests=629`，tools_check/help_consistency 通过
- capability 35（35/0/0）；文档计数 01–150

## 3. 限制（如实）

- 断言只覆盖「index 已登记 gitlink」的前缀场景；未登记嵌套仓库目录仍会被递归（P148 限制不变）。
- 本轮未跑 `diff.ps1`（需要旧 exe 基线；P152→P153 只改 smoke/doc，无 src 变更，行为零漂移）。
- capability note 结构化仍未做（连续三轮顺延）。

## 4. P154 建议

1. **capability note 结构化**：`vcs_commands` 字段（命令 × 状态 × 文档），note 只留摘要。
2. **未登记嵌套仓库检测**：工作区子目录含 `.git`/`.code` 时 add 跳过。
3. 递归 submodule、SHA-1 全链路、diff 基线归档目录约定。

## 5. 验证现状

- build 47 源 0/0、smoke **629/629**、capability 35（35/0/0）、docs 01–150
- tag `code-package-p153`
