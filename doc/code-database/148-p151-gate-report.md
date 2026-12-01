# 148 — P151：gate 结果报告落盘

> 轮次：P151（goal 第 47 轮）｜写域：本文、gate.ps1、README/状态计数｜状态：冻结于 smoke 628/628
> 说明：计划中的「gitlink add 前缀命中」本轮未实现（`add_file` 显式文件目标仍不经 `walk_add` 剪枝），如实顺延 P152；本轮落地的是门禁可追溯性小改进。

## 1. 背景

P149 加了 `-WithDiff` 自动基线，P150 加了 `gate script exists` 断言；但 `gate=ok` 只打印到控制台，历史门禁结果无法回溯。本轮让 `gate.ps1` 成功后把总结写入 `ai/code-package/validation/gate_last.txt`：

```
gate=ok tests=628 stages=build,build_gen,smoke,tools_check,help_consistency at=2026-12-01T20:30:00
```

并额外打印 `gate_report=<path>` 便于脚本化捕获；写入失败不改变退出码（`-ErrorAction SilentlyContinue`），避免只读环境下门禁误红。

## 2. 验证（实测）

- `gate.ps1 -SkipBuild` → `gate=ok tests=628` + `gate_report=...gate_last.txt`，文件内容按上述格式落盘
- `build.ps1` 0 error / 0 warning（47 源）；`smoke.ps1` **628/628**
- capability 35（35/0/0）、tools_check 17、help_consistency 35
- 文档计数 01–148

## 3. 限制（如实）

- `gate_last.txt` 在 validation 目录下（属生成产物，是否纳入 .gitignore 由后续决定；本轮未提交该文件）。
- 报告只记录成功摘要，不含各阶段耗时/失败详情（失败时仍只输出 `gate_fail stage=...`）。
- gitlink add 前缀、递归 submodule、capability 结构化仍未做。

## 4. P152 建议

1. **gitlink add 前缀命中**（连续两轮顺延，优先做）：`add sub/inner.txt` 跳过 + 1 断言 → 629。
2. **gate 报告纳入 .gitignore 约定**并在 README 说明路径。
3. **capability note 结构化**：拆出命令矩阵到 JSON 的 `vcs_commands` 字段。
4. 递归 submodule、SHA-1 全链路。

## 5. 验证现状

- build 47 源 0/0、smoke **628/628**、`gate=ok tests=628`、capability 35（35/0/0）、docs 01–148
- tag `code-package-p151`
