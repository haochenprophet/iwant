# 156 — P159：门禁基线自动归档与差分复跑

> 轮次：P159（goal 第 55 轮）｜写域：本文、`gate.ps1` 归档选项、README/状态计数｜状态：冻结于 smoke 632/632

## 1. 改动

- `gate.ps1` 新增 `-ArchiveBaseline`：门禁成功后把当前 `code_cli.exe` 复制为
  `validation/baseline/code_cli_<最近 tag>.exe`（tag 取自 `git describe --tags --abbrev=0`，无 git 时回退 `code_cli.exe` 名），并打印 `gate_archive=<path>`；复制失败不影响退出码。
- 与 P158 的「`-WithDiff` 优先从 `baseline/` 取最新 exe」配套：之后每轮可 `gate.ps1 -ArchiveBaseline` 固化基线，下一轮 `-WithDiff` 自动对比。
- 本轮归档验证：`code_cli_code-package-p158.exe`（2,061,824 B）落盘于 `validation/baseline/`（该目录已 gitignore）。

## 2. 差分复跑（实测）

```
powershell -File validation/diff.ps1 -Old validation/baseline/code_cli_code-package-p158.exe
diff_run side=old steps=224 / side=new steps=224
diff=ok steps=224          (exit 0)
```

- 归档基线（p158 构建）与当前 `code_cli.exe` 在 224 步矩阵上**输出、退出码、状态哈希完全一致**，说明 P158 之后无行为漂移。
- `gate.ps1 -SkipBuild -ArchiveBaseline`：`gate=ok tests=632 ms=76214` + `gate_archive=...p158.exe`。

## 3. 限制（如实）

- 归档文件不进 git（`.gitignore`），只在本地/CI 工作目录存在；换机后需重建基线。
- 归档命名用「最近 tag」，同一 tag 多次归档会覆盖；如需按提交区分应改用 `git describe --always`。
- 本轮无 src/smoke 语义变更。

## 4. P160 建议

1. **回归矩阵固化**：把 P159 的「归档 → 下轮 -WithDiff」写入 AGENTS §5 门禁流程（两行）。
2. **递归 submodule** 或 **SHA-1 全链路** 二选一推进（剩余 goal 轮次有限，优先影响面小者）。
3. 交互式 rebase、notes/bisect/worktree/LFS 仍为 planned。

## 5. 验证现状

- build 47 源 0/0、smoke **632/632**、`gate=ok tests=632`、`diff=ok steps=224`（基线 p158）、checkers=18、capability 35（35/0/0）
- docs 01–156；tag `code-package-p159`
