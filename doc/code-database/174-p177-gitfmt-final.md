# 174 — P177：git 风格输出收口（第 6 批 + 33/33 匹配完成）

> 轮次：P177（循环目标第 6 轮，最后一轮）｜写域：本文、`code_vcs_gitfmt.h/.cpp`（7 个维护命令 + help）、`code_vcs.cpp`（分发）、`gitfmt_matrix.json`、`gitfmt_smoke.py`、README/状态计数｜状态：smoke **641/641**、gitfmt **33/33 done**、gate=ok

## 1. 本轮实现（第 6 批：维护/子模块/帮助）

| vcs | git 参照 | 输出形状（实测） |
| --- | --- | --- |
| `gc` / `pack` / `unpack` / `verify` / `repack` / `pack-refs` | `git gc` / `pack-objects` / `unpack-objects` / `fsck` / `repack` / `pack-refs` | **静默**（成功无 stdout；与 git 的维护命令一致；副作用仍是机器命令的真实效果，如 `objects.pack` 落盘） |
| `submodule` | `git submodule status` | 每行子模块 path（git 的第二列；vcs 无 gitlink oid，见限制） |
| `help` | `git help`（man 页） | 输出与 `--machine help` 相同的 84 行用法表（形状=usage 列表） |

## 2. 循环目标收口：矩阵 33/33 全部匹配

`ai/code-package/validation/gitfmt_matrix.json` 的 33 个有 git 对应物的 vcs 子命令全部 `done`：

| 批次 | 子命令 |
| --- | --- |
| 第 1 批（P172） | init、add、commit、status、diff |
| 第 2 批（P173） | log、branch、tag、rev-list |
| 第 3 批（P174） | checkout、merge、cherry-pick、rebase |
| 第 4 批（P175） | remote、fetch、push、clone、reflog、reset |
| 第 5 批（P176） | hash-object、cat-file、rev-parse、ls-files、read-tree、write-tree |
| 第 6 批（P177） | gc、pack、unpack、verify、repack、pack-refs、submodule、help |

最终对照结果：`gitfmt=ok commands=33 pending=0 matrix=33`（`gitfmt_smoke.py`，与真实 git 逐项结构对照；哈希按形状归一化——vcs SHA-256 / git SHA-1）。

## 3. 实现机制回顾

- 打印层 `Ccode_vcs_gitfmt`：`dup2` 捕获命令的机器行（临时文件在 `%TEMP%`，不进工作区），解析后按 git 文本形状重画；
- 机器行合同完全不变：`code_cli.exe vcs ...`（smoke/diff/transport）仍走机器输出；`code_vcs.exe` 默认 git 风格，`--machine` 切回；
- 共享工具：`gitfmt_field`（`" key="` 边界匹配）、`gitfmt_split_lines`、`gitfmt_subject_of`（log 反查 subject）、`gitfmt_remote_url`（config 读 URL）、stderr 静默（cat-file 机器摘要）；
- 命令分发：`Ccode_vcs::cmd_*` 每个一行动态选择 git 渲染或机器 worker。

## 4. 最终验证

- `build_vcs.ps1` 0 warning（65 源）；`build.ps1` / `build_gen.ps1` 0 warning
- `smoke.ps1` **641/641**（`vcs git format layer` 断言：先重建 `code_vcs.exe`，再跑 gitfmt 对照）
- `gate.ps1` → **`gate=ok tests=641 ms=90568`**（build + build_gen + smoke + tools_check + help_consistency）
- `gitfmt_smoke.py` → **`gitfmt=ok commands=33 pending=0 matrix=33`**
- checkers：help 36、tools 18、capability 35/35/0/0、doc links 无 broken
- 文档 01–174；tag `code-package-p177`

## 5. 总体限制（跨批次汇总，如实）

- 哈希算法不同：vcs 用 SHA-256（64 位），git 用 SHA-1（40 位）；对照按结构/长度归一化，不要求字节一致；
- 作者/时间：vcs 默认 `iwant <iwant@localhost>`、验证构建时间戳固定 1700000000；
- 文本细节差异：部分命令未还原 git 的 diffstat、tracking 提示、reflog 的 `commit (initial):` 前缀、`merge` 策略名固定 `'ort'`；
- 不支持的命令行选项：`checkout -b`、`log --stat/--graph`、`branch -v`、`tag -n`、`rev-parse --verify`、`cat-file --batch`、`ls-files -o` 等；
- 维护命令在 git 风格下静默（git 实际把进度写 stderr），对象计数仍在机器行可见。

## 6. 收口结论

循环目标（把 vcs 各子命令输出对齐到 git 对应命令的打印格式，矩阵全部匹配后停止）**已完成**：33/33 匹配、全部门禁绿、文档与矩阵固化。后续可扩展项（非本目标）：更多命令行选项的形状、diffstat 细节、`git help` 的 man 页风格。
