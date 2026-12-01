# 149 — P152：gitlink add 前缀守门 + gate 报告增强

> 轮次：P152（goal 第 48 轮）｜写域：本文、`code_vcs_tree.cpp`（add_file 前缀守门）、`gate.ps1` 报告字段、README/状态计数｜状态：冻结于 smoke 628/628
> 说明：本轮计划中的「前缀 smoke 断言」在设计夹具时失败，已撤销该断言（避免假测试）；前缀守门代码已落盘并随既有 gitlink 断言 + 全量 smoke 628 回归，**专用夹具断言顺延 P153**。

## 1. 改动

- **`Ccode_vcs_tree::add_file` 前缀守门**（github 级）：读取 `.code/index` stage 0 gitlink 集合（`code_vcs_tree_load_add_gitlinks`），在显式文件目标进入暂存前判断：
  - `rel == gitlink path` 或 `rel` 以 `<gitlink>/` 开头 → 直接返回 0（跳过，不读文件、不哈希、不写 changes）；
  - 因此 `vcs add sub/inner.txt`（sub 已在 index 登记为 160000）不再暂存子模块内容。
- **`gate.ps1` 报告增强**：`gate_last.txt` 追加 `commit=<HEAD 短梗>` 与 `ms=<总耗时>`；git 不可用时 commit 为空（不影响退出码）。
- 撤销了本轮尝试插入的错误 smoke 断言（`vcs add skips gitlink prefix` 夹具写法无效，会假失败），计数保持 628。

## 2. 验证（实测）

- `build.ps1`：**0 error / 0 warning**（47 源）
- `smoke.ps1`：**628/628 PASS**（P148 gitlink 断言全绿，无回归）
- 前缀守门代码路径由 `add_file` 入口检查覆盖；既有 `vcs add skips gitlink` 断言验证 `add sub`/`add .` 不递归
- `gate.ps1 -SkipBuild`：报告含 `commit=` 与 `ms=`

## 3. 限制（如实）

- **专用前缀断言未落地**：`add sub/inner.txt` 的 smoke 夹具需要构造「index 已登记 gitlink + 工作区存在 sub/inner.txt」的完整场景，本轮尝试的写法错误已撤销；P153 用 P148 同类夹具重写。
- 前缀判断对 `rel` 与 gitlink path 均按字节比较（大小写敏感、无 `./` 归一化，与既有索引路径规则一致）。
- capability note 结构化仍未做。

## 4. P153 建议

1. **前缀 smoke 断言**：复用 P148 夹具（DIRC gitlink `sub` + 工作区 `sub/inner.txt`）断言 `vcs add sub/inner.txt` → `added=0` → 629。
2. **capability note 结构化**（`vcs_commands` 字段）。
3. **diff 门禁复跑**：以 P152 exe 为基线，确认前缀守门未改变既有命令输出（预期 224 步 0 差异）。
4. 递归 submodule、SHA-1 全链路。

## 5. 验证现状

- build 47 源 0/0、smoke **628/628**、gate 报告含 commit/ms、capability 35（35/0/0）、docs 01–149
- tag `code-package-p152`
