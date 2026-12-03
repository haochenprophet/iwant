# 171 — P174：vcs 子命令 git 风格输出（第 3 批：checkout/merge/cherry-pick/rebase）

> 轮次：P174（循环目标第 3 轮）｜写域：本文、`code_vcs_gitfmt.cpp`（4 个渲染器）、`code_vcs.cpp`（分发）、`gitfmt_matrix.json`、`gitfmt_smoke.py`、README/状态计数｜状态：smoke **641/641**、gitfmt **13/33 done**

## 1. 本轮实现（输出形状对照 git）

| vcs | git 参照 | 输出（实测，git 风格层） |
| --- | --- | --- |
| `checkout <branch>` | `git checkout dev` | `Switched to branch 'dev'`；已在当前分支 → `Already on 'dev'`；detached → `HEAD is now at <7hex>` |
| `merge <branch>`（快进） | `git merge dev` | `Updating 0cb76c8..0ffad30` + `Fast-forward` |
| `merge`（已最新） | 同 | `Already up to date.` |
| `merge`（三方） | 同 | `Merge made by the 'ort' strategy.` |
| `merge`（冲突） | 同 | `Auto-merging a.txt` / `CONFLICT (content): Merge conflict in a.txt` / `Automatic merge failed; fix conflicts and then commit the result.`（exit 1） |
| `cherry-pick <rev>` | `git cherry-pick` | `[master 949278b] pick me`（`[<branch> <abbrev>] <subject>`） |
| `cherry-pick`（冲突） | 同 | `CONFLICT (content): Merge conflict in a.txt` + `error: could not apply the picked commit`（exit 1） |
| `rebase <upstream>` | `git rebase dev` | `Successfully rebased and updated refs/heads/master.`；up-to-date → `Current branch <b> is up to date.`；ff → `Fast-forwarded <b> to <abbrev>.` |
| `rebase`（冲突） | 同 | `CONFLICT (...)` + `error: could not apply ...` + `hint: Resolve all conflicts manually...` |

实现要点：
- 渲染前先 `vcs.find_repo()`（修 bug：`checkout` 需要在切换**前**读当前分支，否则 "Already on" 永远不生效）；
- `merge`/`cherry-pick`/`rebase` 的冲突信息从捕获的 `vcs_merge_conflict`/`vcs_cherry_pick_conflict`/`vcs_rebase_conflict` 行解析；
- cherry-pick 成功后从机器 `log` 输出按 source oid 反查 subject，还原 `[branch abbrev] subject` 头；
- `--abort`/`--continue` 走原命令并静默（git 同路径也无额外输出）。

## 2. 实测对照（gitfmt_smoke.py 新增 7 项，全部 PASS）

- checkout：`Switched to branch 'dev'`、再次切换 `Already on 'dev'`（与 git 同标签）
- merge fast-forward：双方均含 `Updating `、`Fast-forward`；再次 merge 双方均 `Already up to date.`
- cherry-pick：双方头行均为 `[master <oid>] cherry work`（哈希归一化后相同）
- rebase：双方均 `Successfully rebased and updated refs/heads/master.`
- 冲突 merge：双方均 `CONFLICT (content): Merge conflict in a.txt` + `Automatic merge failed`
- 测试后 `merge --abort` 恢复干净状态

`gitfmt=ok commands=13 pending=20 matrix=33`

## 3. 门禁

- `build_vcs.ps1` 0 warning；`smoke.ps1` **641/641**（gitfmt 断言会先重建 exe）
- checkers：help 36、tools 18、capability 35/35/0/0、doc links 无 broken
- 文档 01–171；`E:\github\iwant\code_vcs.exe` 已更新为第 3 批构建

## 4. 限制（如实）

- `merge`/`rebase` 输出未还原 git 的 diffstat（`x | N +` 行与 `N files changed` 汇总），只保留状态标签行
- `cherry-pick` 只打印头行（git 还有 stat 行与 create mode 行）；冲突时 `error:` 行不含真实 subject
- `checkout -b` 不支持（机器命令无此选项）；`merge --continue`/`rebase --continue` 走静默路径
- 三方 merge 统一显示 `'ort'` 策略名（git 2.45 实际策略名随版本/配置变化）

## 5. 后续

- 第 4 批：`remote`/`fetch`/`push`/`clone`/`reflog`/`reset`
- 第 5 批：`hash-object`/`cat-file`/`rev-parse`/`ls-files`/`read-tree`/`write-tree`
- 第 6 批：`gc`/`pack`/`unpack`/`verify`/`repack`/`pack-refs`/`submodule`
- 第 7 批：`help` 与收口（矩阵 33/33 后停止）

## 6. 验证现状

- 65 源 0/0、smoke **641/641**、gitfmt **13/33 done**、checkers=18、capability 35（35/0/0）、docs 01–171
- tag `code-package-p174`
