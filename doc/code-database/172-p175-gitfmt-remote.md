# 172 — P175：vcs 子命令 git 风格输出（第 4 批：remote/fetch/push/clone/reflog/reset）

> 轮次：P175（循环目标第 4 轮）｜写域：本文、`code_vcs_gitfmt.h/.cpp`（6 个渲染器 + remote url 读取）、`code_vcs.cpp`（分发）、`gitfmt_matrix.json`、`gitfmt_smoke.py`、README/状态计数｜状态：smoke **641/641**、gitfmt **19/33 done**

## 1. 本轮实现（git 形状对照）

| vcs | git 参照 | 输出形状（实测） |
| --- | --- | --- |
| `remote` | `git remote` | 每行一个远端名 |
| `remote -v` | `git remote -v` | `<name>\t<url> (fetch)` / `<name>\t<url> (push)`（机器命令无 -v，渲染层合成） |
| `remote add/remove` | 同 | 静默（成功无输出） |
| `clone <src> <dir>` | `git clone` | `Cloning into '<dir>'...` + `done.` |
| `push <remote> <branch>`（新分支） | `git push` | `To <url>` + ` * [new branch]      <b> -> <b>` |
| `push`（已最新） | 同 | `To <url>` + `Everything up-to-date` |
| `push`（更新） | 同 | `To <url>` + `   <old7>..<new7>  <b> -> <b>` |
| `push --all/--tags` | 同 | `To <url>` + 每个 ref 一行（`* [new branch]` / `old..new`） |
| `fetch <remote>` | `git fetch` | `From <url>` + ` * [new branch]      <b> -> <remote>/<b>` / `   <old7>..<new7>  <b> -> <remote>/<b>` / ` * [new tag]` / ` - [deleted]`；**无新对象时静默**（与 git 一致） |
| `reflog` | `git reflog` | `<7hex> HEAD@{N}: <message>`（N 从 0 递增） |
| `reset --hard` | `git reset --hard` | `HEAD is now at <7hex> <subject>`；soft/mixed 静默（与 git 一致） |

实现要点：
- 新增 `gitfmt_remote_url(name)`：从 `.code/config` 的 `remote.<name>.url=` 读取 URL，供 fetch/push 的 `From/To` 行；
- fetch 渲染在命令前后用 `refs->list_refs` 对比 `refs/remotes/<name>` 与 `refs/tags`，据此生成 `[new branch]`/`old..new`/`[new tag]` 行；机器 `objects=0` 且无 prune/tag 变化时**不输出**（对齐 git 静默）；
- push 渲染解析 `vcs_push=ok`（单分支）与 `vcs_push_ref=ok`（--all/--tags）行还原 ref 行；
- reset --hard 的 subject 复用 `gitfmt_subject_of`（机器 log 反查）。

## 2. 实测对照（gitfmt_smoke.py 新增 9 项，全部 PASS）

- remote：add 静默、列表、`-v` 两列（fetch/push）
- push：新分支 `To ` + `-> master`；二次 push 双方 `Everything up-to-date`
- fetch：vcs 与 git 输出“有变化/无变化”类别一致（有变化时含 `From ` 与 `[new branch]`）
- reflog：每行匹配 `^<hex> HEAD@{N}: <msg>$`
- reset --hard：双方 `HEAD is now at `
- clone：双方以 `Cloning into '` 开头且含 `done.`

`gitfmt=ok commands=19 pending=14 matrix=33`

## 3. 门禁

- `build_vcs.ps1` 0 warning；`smoke.ps1` **641/641**
- checkers：help 36、tools 18、capability 35/35/0/0、doc links 无 broken
- 文档 01–172；`E:\github\iwant\code_vcs.exe` 已更新为第 4 批构建

## 4. 限制（如实）

- `push` 未打印 git 的 `branch 'x' set up to track ...` 提示与 diffstat；`fetch` 的 tag/prune 行只在有机器行/引用变化时出现
- `clone` 只输出 git 本地克隆的两行提示（`Cloning into` / `done.`），网络 clone 的进度/对象计数仍在机器行（`--machine` 可见）
- `remote -v` 由渲染层合成（机器命令无 -v）；`push --all/--tags` 的新 tag 行按 branch 措辞打印（git 用 `[new tag]`）
- reflog 的消息直接来自机器记录（如 `first` / `fetch origin`），未附加 git 的 `commit (initial):` 前缀

## 5. 后续

- 第 5 批：`hash-object`/`cat-file`/`rev-parse`/`ls-files`/`read-tree`/`write-tree`
- 第 6 批：`gc`/`pack`/`unpack`/`verify`/`repack`/`pack-refs`/`submodule`
- 第 7 批：`help` 与收口（33/33 后停止循环）
- 矩阵 19/33 done

## 6. 验证现状

- 65 源 0/0、smoke **641/641**、gitfmt **19/33 done**、checkers=18、capability 35（35/0/0）、docs 01–172
- tag `code-package-p175`
