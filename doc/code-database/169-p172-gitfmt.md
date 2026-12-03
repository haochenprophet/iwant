# 169 — P172：vcs 子命令 git 风格输出（第 1 批：init/add/commit/status/diff）

> 轮次：P172（循环目标第 1 轮：按 git 打印格式输出 vcs 各子命令）｜写域：本文、`code_vcs_gitfmt.h/.cpp`、`code_vcs.h/.cpp`、`code_vcs_repo.cpp`、`build_vcs.ps1`/`vcs_main.cpp`、`gitfmt_matrix.json`、`gitfmt_smoke.py`、smoke/README 计数｜状态：smoke **641/641**、gitfmt **5/33 done**

## 1. 目标与机制

验证套件的机器可读行（`vcs_*`）是回归合同，不能改；因此新增**打印层** `Ccode_vcs_gitfmt`：

```
命令执行（原 worker，printf 机器行）
        │  dup2 把 fd 1 重定向到临时文件（临时文件放在 %TEMP%，不进工作区）
        ▼
捕获机器输出 ──► 解析字段/行 ──► 按 git 对应子命令的文本形状打印
```

- `code_vcs.exe` **默认启用** git 风格（`--machine` 切回机器行）；`code_cli.exe vcs` 保持机器行，smoke/diff/transport 零改动。
- 命令分发在 `Ccode_vcs::cmd_*` 一行动态选择：`if (this->gitfmt.enabled) return this->gitfmt.git_*()`。
- 对照测试 `gitfmt_smoke.py`：在 vcs 仓库与真实 git 仓库跑同一操作序列，比较标签行、条目集合、统计数字、diff 头（哈希归一化），而不是逐字节（vcs 是 SHA-256、git 是 SHA-1）。

## 2. 第 1 批 5 个命令（已匹配）

| vcs | git 参照 | 输出示例（vcs） |
| --- | --- | --- |
| `init` | `git init` | `Initialized empty iwant code repository in <path>/.code/` |
| `add` | `git add` | 静默（成功无输出） |
| `commit -m` | `git commit` | `[master (root-commit) 7e30f15] first commit`<br>` 2 files changed, 2 insertions(+)`<br>` create mode 100644 a.txt` |
| `status` | `git status` | `On branch master` / `No commits yet` / `Changes to be committed:`（`new file:`/`modified:`/`deleted:`）/ `Changes not staged for commit:` / `Untracked files:` / `nothing to commit, working tree clean`；`--porcelain` 输出 `A  `、`M  `、` M `、`?? ` |
| `diff` | `git diff` | `diff --git a/a.txt b/a.txt` / `--- a/` / `+++ b/` / `@@ -1 +1 @@`（单行侧省略 `,1`，与 git 一致） |

### 与 git 的实测对照（gitfmt_smoke 节选）

- init：单行、路径形状一致
- add：vcs 与 git 都静默
- status：未跟踪/已暂存/已修改/干净四态，section 标签与条目集合与 git 一致（真实 git 把未跟踪目录折叠为 `src/`，vcs 逐文件列出，属可接受差异）
- commit：`[master (root-commit) <oid>] first commit` 与 git 同行同形；统计 `2 files changed, 2 insertions(+)`、`1 file changed, 1 insertion(+), 1 deletion(-)` 与 git 数字一致；`create mode 100644` 行集合一致
- diff：`diff --git/---/+++/@@` 行序列与 git 一致（vcs 暂无 `index <old>..<new>` 行，后续批补）
- porcelain：` M a.txt` 与 git 完全一致

## 3. 使用

```bat
code_vcs.exe init .            :: git 风格
code_vcs.exe status
code_vcs.exe commit -m "msg"
code_vcs.exe --machine status  :: 验证套件的机器行
```

## 4. 矩阵与后续批次

`ai/code-package/validation/gitfmt_matrix.json`：33 项（有 git 对应物的 33 个子命令），当前 **done=5 / pending=28**。
后续轮次按批推进并逐批翻绿：

- 第 2 批：`log`/`branch`/`tag`/`rev-list`（git log 多行+stat、branch 星号、tag 列表、rev-list 纯列表）
- 第 3 批：`checkout`/`merge`/`cherry-pick`/`rebase`（`Switched to branch`、`Merge made by`、冲突提示）
- 第 4 批：`remote`/`fetch`/`push`/`clone`/`reflog`/`reset`
- 第 5 批：`hash-object`/`cat-file`/`rev-parse`/`ls-files`/`read-tree`/`write-tree`
- 第 6 批：`gc`/`pack`/`unpack`/`verify`/`repack`/`pack-refs`/`submodule`
- 第 7 批：`help` 与最终收口（全部 done 后停止循环）

## 5. 限制（如实）

- 哈希：vcs 用 SHA-256，显示 7 位缩写；与 git SHA-1 值不同，对照按结构归一化
- 提示语使用 `code_vcs` 子命令名（如 `use "code_vcs add <file>..."`），不冒用 `git`
- `diff` 暂缺 `index <old>..<new> <mode>` 行；`status` 未跟踪目录逐文件列出（git 折叠目录）
- `commit -a` 的统计取自暂存区 diff，可能少算工作区新增；后续批修正
- 捕获层依赖 fd 重定向（Windows `_dup2`），仅影响独立 exe；机器行路径完全不变

## 6. 验证现状

- 65 源 0/0（`build.ps1`/`build_gen.ps1`）、`build_vcs.ps1` 0/0
- `smoke.ps1` **641/641**（新增 `vcs git format layer`）；`gitfmt_smoke.py` **gitfmt=ok commands=5 pending=28 matrix=33**
- `help_consistency=ok commands=36`、`tools_check=ok checkers=18`、`capability 35/35/0/0`
- docs 01–169；tag `code-package-p172`
