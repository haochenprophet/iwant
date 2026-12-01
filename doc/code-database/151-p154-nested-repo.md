# 151 — P154：add 跳过嵌套仓库目录

> 轮次：P154（goal 第 50 轮）｜写域：本文、`code_vcs_tree.cpp`（walk_add 嵌套仓库检测）、smoke +1、README/状态计数｜状态：冻结于 smoke 630/630

## 1. 改动

P148 只按 `.code/index` 已登记 gitlink 剪枝；未登记的嵌套仓库目录（子目录内有 `.git` 或 `.code`）仍会被 `vcs add .` 递归暂存。P154 在 `code_vcs_tree_walk_add` 的目录分支增加检测：

- 对每个待递归目录调用 `code_vcs_list_dir`，若其直接子项含 `.git` 或 `.code` → **整目录跳过**（`continue`），不进入、不暂存其中任何文件；
- 与既有 gitlink 剪枝（P148）和前缀守门（P152）互补：已登记 gitlink → 跳过；未登记但内容像仓库 → 跳过；其余正常递归。

smoke 新增 `Check 'vcs add skips nested repo'`：临时仓库创建 `sub/.git/config` + `sub/a.txt`，`vcs add .` 断言 `vcs_add=ok added=0` 且 `.code/index` 为空 → **629 → 630**。

## 2. 验证（实测）

- `build.ps1`：**0 error / 0 warning**（47 源）
- `smoke.ps1`：**630/630 PASS**（新断言 PASS；全量 629 无回归）
- 手工复核：同一夹具 `vcs add .` → `added=0`、`.code/index` 空文件
- capability 35（35/0/0）；文档计数 01–151

## 3. 限制（如实）

- 检测只看目录的**直接子项名**（`.git`/`.code`），对 `sub/.git` 为普通文件（非目录）的情况同样跳过（按名字判断，不校验类型）。
- 会为每个目录多做一次 `list_dir`（性能开销可忽略；深度上限仍 128）。
- 不检测 bare 仓库布局（`HEAD`+`objects`+`refs` 无 `.git` 后缀）；capability note 结构化仍未做。

## 4. P155 建议

1. **capability note 结构化**（连续五轮顺延，应优先收口）。
2. **bare 仓库布局检测**：`HEAD` + `objects` + `refs` 三元组。
3. `diff.ps1` 基线归档目录约定；递归 submodule、SHA-1 全链路。

## 5. 验证现状

- build 47 源 0/0、smoke **630/630**、capability 35（35/0/0）、docs 01–151
- tag `code-package-p154`
