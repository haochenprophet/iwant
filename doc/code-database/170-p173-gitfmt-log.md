# 170 — P173：vcs 子命令 git 风格输出（第 2 批：log/branch/tag/rev-list）

> 轮次：P173（循环目标第 2 轮）｜写域：本文、`code_vcs_gitfmt.h/.cpp`（4 个渲染器）、`code_vcs.cpp`（分发）、`gitfmt_matrix.json`、`gitfmt_smoke.py`、smoke/README 计数｜状态：smoke **641/641**、gitfmt **9/33 done**

## 1. 本轮实现

在打印层新增 4 个命令渲染器（仍走“捕获机器行 → 解析 → 按 git 形状重画”）：

| vcs（git 风格） | git 参照 | 输出形状 |
| --- | --- | --- |
| `log` | `git log` | `commit <64hex>` / `Author: iwant <iwant@localhost>` / `Date:   Tue Nov 14 22:13:20 2023 +0000` / 空行 / 4 空格缩进 subject，逐提交重复 |
| `log --oneline` | `git log --oneline` | `<7hex> <subject>` |
| `branch` | `git branch` | `  dev` / `* master`（当前分支星号） |
| `tag` | `git tag` | 每行一个标签名 |
| `rev-list` | `git rev-list HEAD` | 每行完整 oid；`--oneline` 缩 7 位；`--max-count N` 生效 |
| `rev-list --oneline --max-count 1` | 同 git | `<7hex>` 单行 |

实现要点：
- 打印层先**过滤 git 展示选项**（`--oneline`/`--max-count`/`-n`），再调用机器命令；`--max-count` 机器命令原生支持，`--oneline` 由渲染层缩写。
- `log` 行解析按 ` sha= tree= parents= author= date= subject=` 分段，subject 允许含空格；日期用 epoch 转 git 文本格式（UTC +0000；vcs 提交时间戳在验证构建中固定为 1700000000）。
- `branch`/`tag` 的创建/删除分支：静默执行原命令（git 风格下无输出），列表模式渲染；`branch -d` 的 "Deleted branch" 文本留待第 3 批。
- `rev-list` 默认 HEAD（git 该命令要求显式 rev，对照测试用 `git rev-list HEAD`）。

## 2. 实测对照（gitfmt_smoke.py，全部 PASS）

新增 11 项检查：
- `log`：commit 块数量、subject 列表、Author/Date 行与 git 一致
- `log --oneline`：subject 列表与 git 一致
- `branch`：分支名集合（去星号、排序）与 git 一致，且含 `* ` 当前标记
- `tag`：标签列表与 git 一致
- `rev-list`：oid 行数与 git 一致、每行是合法十六进制；`--max-count 1` 双方均 1 行；`--oneline` 均缩 7 位

输出示例（本机实测）：

```
commit 5983a63cd17f...
Author: iwant <iwant@localhost>
Date:   Tue Nov 14 22:13:20 2023 +0000

    second

commit 956b8017ab7b...
...
```

## 3. 门禁

- `build_vcs.ps1` 0 warning；`code_cli` 验证构建（65 源）0 warning
- `smoke.ps1` **641/641**（`vcs git format layer` 断言会先重建 `code_vcs.exe` 再跑 gitfmt 对照，避免陈旧 exe）
- `gitfmt_smoke.py`：**gitfmt=ok commands=9 pending=24 matrix=33**
- `help_consistency=ok commands=36`、`tools_check=ok checkers=18`、`capability 35/35/0/0`

## 4. 限制（如实）

- `log` 无 `--stat`/`--graph`/`--pretty` 变体；Date 以 UTC +0000 显示（提交时间戳在验证构建中固定）
- `branch -v`/`-a`、`tag -n` 未实现；创建/删除分支与标签在 git 风格下无输出（删除提示留待第 3 批）
- `rev-list` 无区间/排除语法（仅 `--max-count`/`--oneline`）
- `log` 作者固定为 iwant；与 git 的 SHA-1 值不同按结构对照

## 5. 后续批次

- 第 3 批：`checkout`（`Switched to branch`/`HEAD is now at`）、`merge`（`Merge made by`/冲突提示）、`cherry-pick`、`rebase`
- 第 4 批：`remote`/`fetch`/`push`/`clone`/`reflog`/`reset`
- 第 5 批：`hash-object`/`cat-file`/`rev-parse`/`ls-files`/`read-tree`/`write-tree`
- 第 6 批：`gc`/`pack`/`unpack`/`verify`/`repack`/`pack-refs`/`submodule`
- 第 7 批：`help` + 收口

## 6. 验证现状

- 65 源 0/0、smoke **641/641**、gitfmt **9/33 done**、checkers=18、capability 35（35/0/0）、docs 01–170
- tag `code-package-p173`
