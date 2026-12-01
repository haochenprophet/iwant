# 146 — P149：门禁基线固化与注释收口

> 轮次：P149（goal 第 45 轮）｜写域：本文、gate.ps1、code_vcs_status.cpp 注释、smoke +1、capability/README/状态计数｜状态：冻结于 smoke 627/627

## 1. 背景

P143 固化 `diff.ps1`、P145 固化 `gate.ps1`，P146–P148 连续三轮都以「旧 exe 为 -Old 跑 224 步差分」作为零漂移门禁，但基线 exe 的选择一直是手工约定（散落在 git 提交与工作日志中）。本轮回补：

- `gate.ps1` 增加 `-WithDiff`：未显式给 `-Old` 时自动取 `ai/code-package/validation/` 下最近修改的 `code_cli_p*.exe` 作为基线，输出 `gate_baseline=<path>`；找不到基线则 `gate_diff=skipped reason=no baseline exe`（不失败）。
- 修复 `src/code/code_vcs_status.cpp` 中 P148 之前的过时注释（text L1 index 一律 0100644），改为说明解析层对占位 gitlink oid 合成 `0160000`（P148 事实）。
- smoke 新增 1 条静态断言 `gate script exists`（`gate.ps1` 存在且可被 PowerShell 解析器解析）→ 627 → **627**。

## 2. 使用

```powershell
powershell -File ai/code-package/validation/gate.ps1 -WithDiff                 # 自动选基线
powershell -File ai/code-package/validation/gate.ps1 -Old prev.exe             # 显式基线
powershell -File ai/code-package/validation/gate.ps1 -SkipBuild -WithDiff      # 快速复跑
```

## 3. 验证（实测）

- `build.ps1`：0 error / 0 warning（47 源）
- `smoke.ps1`：**627/627 PASS**（含新增 `gate script exists`）
- `gate.ps1 -WithDiff -SkipBuild`：`gate_baseline=<最近 p*.exe>` → `diff=ok steps=224` → `gate=ok tests=627`（若无基线 exe 则为 `gate_diff=skipped`）
- `tools_check=ok checkers=17`、`help_consistency=ok commands=35`、capability 35（35/0/0）

## 4. 限制（如实）

- 自动基线只按「最近修改时间」选 `code_cli_p*.exe`，可能选中错误版本；显式 `-Old` 仍是权威口径。
- gate 的 diff 仍只证明行为一致而非正确性；diff.ps1 需 Windows/PowerShell 5.1，单次约 55–80 s。
- 未清理历史 `~RF*.TMP` 编辑器临时文件（不在本轮写域，属他人工作区残留）。

## 5. P150 建议

1. **基线归档约定**：把每轮验收 exe 复制为 `ai/code-package/validation/baseline/code_cli_<tag>.exe` 并纳入 .gitignore 约定，`-WithDiff` 默认取该目录最新。
2. **gate 结果记录**：`gate=ok` 行追加 `commit=<HEAD短梗>` 便于回填文档。
3. **gitlink add 前缀命中**（P148 遗留限制）与递归 submodule。
4. **能力总表刷新**：capability note 收口为 P106–P149 全量。

## 6. 验证现状

- build 47 源 0/0、smoke **627/627**、`gate=ok tests=627`（-WithDiff，自动基线）、capability 35（35/0/0）
- tag `code-package-p149`
