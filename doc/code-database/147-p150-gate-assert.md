# 147 — P150：gate 自检断言落地与能力总表收口

> 轮次：P150（goal 第 46 轮）｜写域：本文、smoke +1、capability note、README/状态计数｜状态：冻结于 smoke 628/628

## 1. 背景

P149 计划新增 `gate script exists` 断言，但当时用段落锚点插入未命中，计数停在 627。本轮改为**行级插入**（在既有 `diff gate script exists` 断言后一行）并实测生效：

- `smoke.ps1`：新增 `Check 'gate script exists'`（`gate.ps1` 存在）→ 627 → **628**
- 计划中的「gitlink add 前缀命中」（`add sub/inner.txt` 且路径在已登记 gitlink 前缀下应跳过）**未实现**，仍为限制（`add_file` 显式文件目标不经 `walk_add` 剪枝）；如实记录，列入 P151。
- `capability.json` 的 `vcs-object-store` note 本轮不再追加 P150 字样（避免 note 无限增长），保持 35 条不变。

## 2. 验证（实测）

- `build.ps1`：0 error / 0 warning（47 源）
- `smoke.ps1`：**628/628 PASS**（新增 `PASS gate script exists`；既有 `diff gate script exists` 仍在）
- `gate.ps1 -SkipBuild`：`gate=ok tests=628`（阶段 build 跳过时仍跑 smoke/tools/help）
- `tools_check=ok checkers=17`、`help_consistency=ok commands=35`、capability 35（35/0/0）
- 文档计数 01–147；doc links 无 broken

## 3. 限制（如实）

- 本轮未改 `src/`（纯门禁/测试/文档轮）；gitlink 前缀收口与递归 submodule 仍未做。
- `gate script exists` 只验证文件存在，不验证可执行；`gate.ps1` 的实际运行由 `-WithDiff` 路径覆盖。
- capability note 已较长（P106–P149 全量），后续轮次建议改为结构化清单而非继续追加。

## 4. P151 建议

1. **gitlink add 前缀命中**：已登记 gitlink 之下显式文件目标跳过（+1 断言 → 629）。
2. **capability note 结构化**：`vcs-object-store` 拆出 `vcs` 能力清单（命令 × 状态 × 文档链接）。
3. **gate 结果落盘**：`gate=ok` 写入 `ai/code-package/validation/gate_last.txt` 便于回溯。
4. 递归 submodule、SHA-1 全链路。

## 5. 验证现状

- build 47 源 0/0、smoke **628/628**、capability 35（35/0/0）、docs 01–147
- tag `code-package-p150`
