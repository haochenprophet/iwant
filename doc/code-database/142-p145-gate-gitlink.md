# 142 — P145：一键门禁 gate.ps1

> 轮次：P145（goal 第 40 轮）｜写域：本文、gate.ps1、capability note、README/状态计数｜状态：冻结于 smoke 621/621
> 说明：原计划同轮的 gitlink/submodule 起步未落盘（子智能体中途失败），已顺延 P146，本文如实记录范围收缩。

## 1. 背景

P143 已固化 `diff.ps1`，但日常门禁仍需手工按顺序执行 build → build_gen → smoke → tools_check → help_consistency；任一阶段失败需要人工判断，且顺序容易漏。P145 提供**一键门禁脚本**，把既有脚本串联为单一入口并输出总结行。

## 2. 设计

`ai/code-package/validation/gate.ps1`：

- 参数：`-Old <exe>`（可选，给出则最后跑 `diff.ps1 -Old`）、`-SkipBuild`（跳过构建，用于快速复跑）。
- 阶段（顺序）：`build` → `build_gen` → `smoke` → `tools_check` → `help_consistency` →（可选）`diff`。
- 每阶段输出 `gate_stage=ok stage=<s> ms=<t>`；失败输出 `gate_fail stage=<s> exit=<code>` + 该阶段输出摘要 + `gate=fail stage=<s>`，exit 1。
- 成功输出总结行 `gate=ok tests=<N> ms=<T>`（N 从 smoke 的 `code-cli: pass=N fail=M` 解析，M≠0 视为失败）。
- 不写仓库工作区；依赖既有脚本，不复制其逻辑。

## 3. 使用

```powershell
powershell -File ai/code-package/validation/gate.ps1               # 全量（含构建）
powershell -File ai/code-package/validation/gate.ps1 -SkipBuild    # 快速复跑
powershell -File ai/code-package/validation/gate.ps1 -Old prev.exe # 附加差分门禁
```

## 4. 验证（实测）

- `gate.ps1 -SkipBuild`：`gate_stage=ok stage=smoke tests=621`、`tools_check`、`help_consistency` 全过 → **`gate=ok tests=621 ms=68700`**，exit 0。
- 全量模式（本机此前已单独验证）：build 0 error/0 warning（46 源）、build_gen 0/0、smoke 621/621、tools_check=ok checkers=17、help_consistency=ok commands=34。
- 失败路径：`tools_check` 曾失败（脚本内 tools 路径拼接错误），修正为 `ai/code-package/tools` 后通过——该排错过程也验证了 gate 的失败定位输出（`gate_fail stage=... exit=...`）。
- 未新增 smoke 断言（本轮为工程化脚本，tokens 语义不变）。

## 5. 限制（如实）

- **gitlink/submodule 起步未落盘**：原计划的「ls-files 识别 160000、export-git 保留 gitlink entry 不物化」推迟 P146；当前 160000 仍按普通条目报错/忽略，无 .gitmodules 支持。
- gate 默认不跑 diff（旧 exe 是构建产物，需显式 `-Old`）；diff 只证明行为一致而非正确性。
- 脚本 Windows/PowerShell 5.1 专用；单次全量门禁约 2–3 分钟（smoke 为主）。
- 阶段顺序固定，未做并行化。

## 6. P146 建议

1. **gitlink/submodule 起步**（最高优先）：ls-files 160000 识别、export 保留 entry 不物化、`.gitmodules` 只读展示。
2. **gate.ps1 接入 `-WithDiff` 一键（含 diff）并记录基线 exe 路径约定**。
3. **src 源清单单份化**（`sources.ps1`），消除 build/build_gen 双份维护。
4. submodule 递归、SHA-1 全链路、tools 收口。

## 7. 验证现状

- `gate=ok tests=621`（`-SkipBuild` 实测 ms≈68.7s）；smoke 621/621；build 46 源 0/0；capability 35（35/0/0）；help 82 行。
- tag `code-package-p145`。
