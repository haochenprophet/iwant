# 152 — P155：add 识别 bare 仓库布局

> 轮次：P155（goal 第 51 轮）｜写域：本文、`code_vcs_tree.cpp`（walk_add bare 检测）、smoke +1、README/状态计数｜状态：冻结于 smoke 631/631

## 1. 改动

P154 按目录直接子项名 `.git`/`.code` 跳过嵌套仓库；bare 仓库没有这些名字（只有 `HEAD`、`objects`、`refs`）。P155 扩展同一检测：

- 对每个待递归目录，`list_dir` 结果同时收集 `HEAD`（文件）、`objects`（目录）、`refs`（目录）三个标志；
- 三者齐备 → 视为 bare 仓库布局 → **整目录跳过**，不进入、不暂存；
- 判定与 `.git`/`.code` 名字检测、P148 gitlink 剪枝、P152 前缀守门互不冲突。

smoke 新增 `Check 'vcs add skips bare repo'`：夹具 `bare/HEAD` + `bare/objects/` + `bare/refs/` + `bare/x.txt`，`vcs add .` 断言 `added=0` 且 index 为空 → **630 → 631**。

## 2. 验证（实测）

- `build.ps1`：**0 error / 0 warning**（47 源）
- `smoke.ps1`：**631/631 PASS**（新断言 PASS；全量 630 无回归）
- capability 35（35/0/0）；文档计数 01–152

## 3. 限制（如实）

- 只按名字判定，不校验 `objects`/`refs` 是否为目录、`HEAD` 内容是否形如 `ref: ...`（false positive 风险极低，但已按「宁可跳过」策略）。
- 会为每个目录多做一次 `list_dir`（与 P154 同一次调用内完成，无额外开销）。
- capability note 结构化仍未做（连续六轮顺延，P156 必须收口）。

## 4. P156 建议

1. **capability note 结构化**（收口项）：拆出 `vcs_commands` 字段并缩短 note。
2. **add 跳过逻辑单测化**：把 P154/P155 的目录检测抽 helper 并加 worker 级测试（当前仅 smoke 覆盖）。
3. `diff.ps1` 基线归档；递归 submodule、SHA-1 全链路、diff 复跑。

## 5. 验证现状

- build 47 源 0/0、smoke **631/631**、capability 35（35/0/0）、docs 01–152
- tag `code-package-p155`
