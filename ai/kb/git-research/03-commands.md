# 03 Git 命令语义 / 退出码 / 边界矩阵（官方文档研究）

> 研究口径：`git/git` master（GIT-VERSION-GEN = `v2.56.GIT`，2026-12-01 拉取）的官方命令文档 `Documentation/git-*.adoc`、
> 官方测试套 `t/t*.sh` 的用法断言，以及本机 `git 2.45.2.windows.1` 实测记录（本仓库 `ai/kb/git-research/04-minimal-impl.md` §1.1/§4.5/§4.7）。
> **产出统计**：命令矩阵 **52 条**（porcelain 37 + plumbing 15）；P0 八命令精确行为清单 **129 条**可测断言（含输出行、退出码、边界断言）；引用 URL 见 §5。
>
> 本仓库 `ai/kb/git-research/` 其余文档：01 = 对象/索引/引用/pack 格式；02 = 源码结构与数据流；04 = 最小实现与 C++ 落地。本文只回答三个问题：**每个命令对外承诺什么（语义）、失败/负结果怎么用退出码表达、最容易在哪些边界上翻车**。
> 所有“文档未写死”的结论都显式标注来源级别：`文档` / `源码` / `测试` / `实测` / `惯例` / `需实测`。实现与 oracle 对比时，**以退出码 + 机器可解析输出为准，不比对 fatal 文本**（见 04 §4.6）。

## 0. 一页速览（给实现者的 10 条结论）

1. **退出码只有三个稳定语义**：`0` 成功；`1` “预期的负结果/普通失败”（如无差异、无匹配、无可提交内容）；`128` die/fatal（致命错误）；`129` usage 语法错误。官方文档**只对极少数命令单列了退出码**（stash、remote、symbolic-ref、grep -q、ls-files --error-unmatch、rev-parse --parseopt、bisect run、cat-file -e、diff --exit-code/--quiet、update-index --test-untracked-cache、rm --ignore-unmatch），其余全部是 `惯例/源码`。**不存在“退出码即结果”的命令**（diff/grep 的 1 是布尔式负结果，不是结果值）。
2. **P0 八命令构成最小闭环**：`init`（仓库骨架）→ `hash-object`（内容→对象）→ `add`（对象+索引）→ `commit`（tree+commit+refs）→ `log`（遍历）；`cat-file`/`rev-parse`/`status` 是读侧的三根支柱。其余 44 条命令都是这层核心之上的“语法糖或历史编辑”。
3. **输出稳定性分层**（决定哪些能当测试契约）：
   - 稳定可解析（跨版本/配置不变）：`status --porcelain=v1/v2`、`--format`/`--pretty`、`rev-parse` 的逐行输出、`cat-file --batch*` 行、`ls-tree`/`ls-files` 行、`hash-object` 的 oid 行。
   - 不稳定（官方明确“随时可能变”）：`status` 长格式（文档原话：contents and format are subject to change at any time）、`commit` 摘要、rebase/merge 进度文案、长格式提示语（advice.* 可配置）。
4. **“unborn HEAD”（init 后无提交）是最大边界面**：HEAD 是符号引用但指向不存在的 ref。`status` 正常输出 `No commits yet`；`log` 默认 die 128；`commit` 创建 root-commit；`rev-parse HEAD` 失败；`symbolic-ref HEAD` 成功返回 `refs/heads/master`。**每条命令都要单独定义此状态下的行为**，不能统一按“空”处理。
5. **detached HEAD** 是第二边界面：`status` 显示 `HEAD (no branch)`；`branch` 无当前分支；`commit` 摘要头是 `[detached HEAD <h>]`；`rev-parse --abbrev-ref HEAD` 输出 `HEAD`；`symbolic-ref --quiet HEAD` 退出码 1。
6. **`--` 是路径与修订的硬分界**：不带 `--` 时 `git log foo`、`git checkout foo`、`git reset foo` 都可能把“文件名”解释成“修订/分支”。实现里必须显式维护“歧义消解”规则（gitrevisions 的消解顺序），失败时 die 128。
7. **冲突不是“失败”而是“中间态”**：merge/cherry-pick/rebase/am 冲突时都会在 index 留 stage 1/2/3，并留下状态文件/目录（`MERGE_HEAD`、`CHERRY_PICK_HEAD`、`rebase-apply/`、`rebase-merge/`），此时 `status` 用 `U*`/`u` 行表达，且 `commit` 被拒绝（除非冲突已解决）。实现最小版本可以**只报告冲突而不自动续跑**（04 §3.1 取舍表）。
8. **同一退出码 1 承载两种含义**（diff/grep 的“负结果” vs commit 的“失败”），因此**不要用退出码区分失败细节**；细节只能靠 stderr 文本（不稳定）或改用 `--exit-code`/`-q`/porcelain 组合。iwant 的 `AGENTS.md §2.6` 三态返回约定（<0 失败、==0 成功、>0 结果）正是为了避免这种重载。
9. **优先级划分依据**（P0→P3 = 依赖自底向上，不是受欢迎程度）：P0 对象/索引/refs 读写闭环；P1 = 树/提交构造 + 引用操作 + diff（“能看能查能切”）；P2 = 历史编辑与维护（merge/rebase/cherry-pick/am/apply/stash/rm/mv/clean/gc/worktree 等）；P3 = 传输/协议（clone/fetch/pull/push/fetch-pack/send-pack/verify-pack）与只读分析（grep/blame）。
10. **网络命令的退出码官方没写**：实测/源码惯例是“0 成功（含 Everything up-to-date）、1 被拒或失败、128 致命（坏 URL/无仓库）”。协议层 `fetch-pack`/`send-pack` 更接近 0/1，且它们的输出是协议文本，**不要解析**；一切以高层 `fetch/push` 的退出码 + refs 实际状态为准。

## 1. 调研口径与通用退出码模型

### 1.1 版本基线

| 事实 | 值 | 来源 |
| --- | --- | --- |
| 本文档基线文档 | `git/git` master，`Documentation/git-*.adoc`（2026-12-01 拉取） | raw.githubusercontent.com（见 §5） |
| 本机 oracle 版本 | `git 2.45.2.windows.1` | 04 §4.6 |
| 文档中“最新版本”标签 | git-init 等页面标注 last updated in 2.54.0 / 2.56.x | git-scm.com |
| 默认初始分支 | `master`（Git 3.0 起将改为 `main`；可用 `init.defaultBranch` / `-b` 覆盖） | git-init 文档 |
| 默认对象格式 | `sha1`；`sha256` 需显式 `--object-format=sha256`（与 SHA-1 仓库不互通） | git-init 文档 |

### 1.2 通用退出码模型（源码级）

| 退出码 | 含义 | 触发点（源码） | 备注 |
| --- | --- | --- | --- |
| `0` | 成功（含“无事可做”的成功，如 init 重初始化、status 有变更、push 已最新、stash 无改动） | 各 cmd 返回 0 | 有变更/有差异/有匹配**不改变** 0 的语义，除非命令显式提供 `--exit-code`/`-q` 类开关 |
| `1` | 预期负结果或普通失败：diff/grep 无差异无匹配、`commit` 无可提交内容、`cat-file -e` 对象不存在、`symbolic-ref` 非符号引用、`ls-files --error-unmatch` 未命中、stash apply 冲突、push 被拒、apply/am 补丁失败 | `usage.c` 之外的各命令 return 1 | **不能**据此区分“成功但结果为空”和“真失败”，必须结合命令语义与 stderr |
| `2` | 少数命令的专用失败（如 `merge` 源码内部 `return 2`；`remote add/rename/remove` 找不到 remote） | `builtin/merge.c`、`builtin/remote.c` | 官方文档只对 `git remote` 明确 2/3 |
| `3` | `git remote add/rename` 时 remote 已存在 | `git-remote` EXIT STATUS | 文档 |
| `128` | fatal/die：非仓库、未知修订、对象不存在、参数致命错误（如 -w 无仓库）、目标目录已存在等 | `usage.c`：`die_builtin()` → `exit(128)` | 最常用的“失败”码 |
| `129` | usage 错误：未知选项、互斥选项、参数个数错等 | `usage.c`：`usage_builtin()` → `exit(129)`；`rev-parse --parseopt` 文档也明确 129 | 不要把 129 当 128 处理 |
| `>=128` 且非 128/129 | 进程被信号终止（POSIX shell 惯例 128+signum） | 非 git 主动返回 | Windows 上被强杀通常表现为 `[exit code: 1]`（见 DSH 约定），**不要**用它推断 git 语义 |
| bisect `run` 脚本码 | `0`=good、`1..127`=bad、`125`=skip、其他=终止 bisect | `git-bisect` 文档 | 是脚本退出码约定，不是 git 自身退出码 |

> 源码入口：<https://raw.githubusercontent.com/git/git/master/usage.c>（`usage_builtin`/`die_builtin`）。README 级结论：
> **git 没有全局统一的“错误码枚举”**，实现自己的 VCS 时建议：内部 `-1/0/>0` 三态，CLI 层再映射为 0/1/128/129（与 04 §4.5 的契约一致）。

### 1.3 输出稳定性分级（哪些可以写进测试断言）

| 级别 | 输出面 | 依据 | 用法 |
| --- | --- | --- | --- |
| A 稳定 | `status --porcelain[=v1\|v2]`（含 `-z`） | git-status 文档：porcelain “will remain stable across Git versions and regardless of user configuration” | 直接逐行断言 |
| A 稳定 | `--format=<fmt>` / `--pretty=<fmt>`（log/rev-list/show） | pretty-formats 文档 | 逐行断言 |
| A 稳定 | `rev-parse` 各类模式输出（oid、true/false、路径、refname） | git-rev-parse 文档 | 逐行断言 |
| A 稳定 | `cat-file -t/-s/-p/--batch*` 行协议 | git-cat-file 文档 OUTPUT/BATCH OUTPUT | 逐行断言（`-p` 内容按类型） |
| A 稳定 | `ls-tree` 默认格式 `%(objectmode) %(objecttype) %(objectname)%x09%(path)`；`ls-files -s` 行 | git-ls-tree / git-ls-files 文档 | 逐行断言 |
| A 稳定 | `hash-object` 输出 = 完整十六进制 oid 一行 | git-hash-object 文档 | 断言长度/大小写/值 |
| B 半稳定 | `commit` 摘要（`[branch (root-commit) h] subj` + stats 行） | 源码格式固定，但缩写长度/身份提示行受配置影响 | 断言前缀/正则，不比对整段 |
| C 不稳定 | `status` 长格式、advice 提示、rebase/merge/am 进度文案、fatal 文本、错误提示 | git-status 文档明说格式随时可变；git 不承诺错误文本 | **只断言退出码 + 关键词**，不要逐字 |

### 1.4 跨命令通用边界清单（每条命令的矩阵列都会引用）

| 边界 | 典型表现 | 涉及命令 |
| --- | --- | --- |
| 非仓库目录 | `fatal: not a git repository (or any of the parent directories): .git`，exit 128 | 除 init/clone 外几乎所有命令 |
| unborn HEAD（空仓库） | HEAD 指向不存在 ref；status 输出 `No commits yet`；log die 128；rev-parse HEAD 失败；commit 生成 root-commit | status/log/rev-parse/commit/branch/symbolic-ref |
| detached HEAD | `HEAD (no branch)`；无“当前分支”；commit 摘要 `[detached HEAD <h>]` | status/branch/commit/rev-parse/checkout/switch |
| bare 仓库 | 无工作区：`status`/`commit`/`checkout` 等报 `fatal: this operation must be run in a work tree`；log/cat-file/rev-parse 可用 | 全部 |
| 索引冲突（stage 1/2/3） | status 显示 `U*`/`u` 行；commit 拒绝；merge/cherry-pick/rebase/am 进入中间态 | commit/status/merge/rebase/am |
| 路径不存在 | 视命令而定：`add` die 128；`diff`/`log -- <path>` 空输出 0；`blame` die 128；`rm` fatal（可用 --ignore-unmatch 0） | add/diff/log/blame/rm/restore |
| 非 fast-forward | push 被拒（`! [rejected]`），exit 1；需 `--force-with-lease` | push/fetch-pack/send-pack |
| 目标已存在 | `clone` 到非空目录 die 128；`tag` 重名 die 128；`remote add` 已存在 exit 3 | clone/tag/remote |
| 未跟踪文件挡路 | checkout/switch/merge 拒绝（error 提示 + 非 0），需清理或 `-f` | checkout/switch/merge/clean |
| 忽略文件 | `add` 拒绝（需 `-f`）；status 默认不显示（`--ignored` 才显示 `!!`） | add/status/clean/ls-files |
| 换行/过滤器 | CRLF 转换由 `core.autocrlf` + `.gitattributes` 决定，**影响 blob oid**；`hash-object --no-filters` 绕过 | hash-object/add/diff/blame |
| 大小写不敏感文件系统（Windows） | `git mv a A` 可能不生效/需两步；核心 git 也有 `core.ignorecase` 行为差异 | mv/add/status |
| 锁竞争 | `index.lock`/`refs/*.lock` 已存在 → fatal；并发写 ref 第二个失败（`update-ref` 事务/CAS） | update-ref/add/commit/gc |
| 语言环境 | git 消息会按 locale 翻译，**断言必须固定 `LC_ALL=C`/`LANG=C` 或只查退出码** | 全部 |

## 2. 命令矩阵（52 条：porcelain 37 + plumbing 15）

> 列说明：**退出码语义** 中 `文档`=官方 adoc 明确写了；`源码`=从 git 源码行为推出；`测试`=官方 t/t*.sh 断言；`实测`=04 文档的本机 git 2.45 实测；`惯例`=按 1.2 通用模型推定；`需实测`=尚无直接证据，实现前必须验证。
> 优先级定义见 §0 第 9 条与 §2.3。

### 2.1 porcelain 命令（37）

| 命令 | 目标语义（一句话） | 关键参数 | 退出码语义 | 典型边界/错误 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| `init` | 创建或重初始化一个空仓库骨架（.git/HEAD、refs、objects、config） | `-q` `--bare` `--template=<dir>` `--separate-git-dir` `-b/--initial-branch` `--object-format=sha1\|sha256` `--ref-format=files\|reftable` `--shared[=perm]` `[<dir>]` | 0 成功（含已存在仓库重初始化）；128 致命（目录不可写、非法对象格式等）（源码/测试） | 非空目录可 init 且安全；unborn HEAD；默认分支 master（3.0 改 main）；成功输出绝对路径且带尾斜杠；`-q` 静默（错误仍进 stderr） | P0 |
| `add` | 把工作区内容写入索引（暂存），有 pathspec 时按 pathspec | `-A/--all` `-u/--update` `-p/--patch` `-n/--dry-run` `-f/--force` `-N/--intent-to-add` `--ignore-errors` `--sparse` `-v` `--chmod=(+\|-)x` `--pathspec-from-file` | 0 成功（含“无参数只提示”）；非 0 失败：pathspec 不匹配 die 128、忽略文件拒绝（通常 1）、`--ignore-errors` 下部分失败仍非 0（源码/文档/测试） | 空 pathspec：stderr 提示 + exit 0；不匹配 pathspec：`fatal: pathspec 'x' did not match any files` exit 128；删除需 `-A`/`-u`；ignored 需 `-f`；过滤器改变 blob；冲突文件 add 后标记解决 | P0 |
| `status` | 比较 HEAD tree / index / worktree，报告待提交、未暂存、未跟踪 | `-s/--short` `-b/--branch` `--porcelain[=v1\|v2]` `-u[no\|normal\|all]` `--ignored[=mode]` `-z` `-v` `--show-stash` `--ahead-behind` `--renames/--no-renames` | 0（有变更也是 0，`--porcelain` 同）；128 非仓库；bare 仓库 128 `this operation must be run in a work tree`（源码/测试） | unborn：`No commits yet` / `## No commits yet on <b>`；detached：`HEAD (no branch)`；porcelain 路径恒相对仓库根；`-z` NUL 且不转义；长格式不稳定；冲突用 `U*`/`u` 表达 | P0 |
| `commit` | 用当前索引生成 tree+commit 对象，并推进 HEAD 指向的分支 | `-m <msg>` `-F <file>` `-a` `--amend` `--allow-empty` `--allow-empty-message` `--no-edit` `--author` `--date` `--dry-run` `-q` `--signoff` `--no-verify` `--short/--porcelain/--long`（dry-run 用） | 0 成功；1 无可提交内容/空消息/钩子拒绝/`--dry-run` 无内容；128 致命（源码 `return 1`、测试 `test_must_fail`） | unborn 首提交带 `(root-commit)`；detached 摘要头部不同；未解决冲突拒绝；`--amend` 改当前提交；身份缺失自动推断并加 `Committer:` 行；hook 可阻断 | P0 |
| `log` | 沿提交图输出历史（默认从 HEAD 可达） | `-n/--max-count` `--oneline` `--graph` `--format/--pretty` `--all` `--decorate` `-p` `--stat` `--grep` `--author` `--since/--until` `--follow` `--no-merges` `--reverse` | 0（正常；输出为空也是 0）；128 unborn HEAD 或未知修订（源码/测试） | unborn：`fatal: your current branch 'x' does not have any commits yet`；detached 正常；bare 正常；`--` 之后才是路径；路径不存在 → 空输出 0；`--all` 空仓库需实测 | P0 |
| `diff` | 比较两棵树/索引/工作区/两文件并输出补丁或统计 | `--cached/--staged` `--stat` `--numstat` `--name-only` `--name-status` `--exit-code` `--quiet` `-U<n>` `--no-index` `--diff-filter` `--find-renames` `<rev>..<rev>` `-- <path>` | 0 无差异；1 有差异（`--exit-code`/`--quiet`；`--no-index` 同）；128 错误（文档 `--exit-code/--quiet`） | 默认不含 untracked；裸仓库无工作区比较；`--no-index` 允许仓库外；路径不存在 → 空 0；二进制/CRLF/attributes 影响 diff | P1 |
| `branch` | 列出、创建、删除、改名分支，维护 upstream | `-a` `-r` `-d/-D` `-m/-M` `-c/-C` `-u/--set-upstream-to` `-v/--verbose` `--contains` `--merged` `--no-merged` `--show-current` `--format` `--sort` | 0 成功；1 拒绝（删除未合并分支、删除不存在分支）；128 致命（非法名/当前分支）（源码/惯例） | detached 无当前分支；不能删除当前分支；`-d` 保护未合并；`-D` 强删；`--merged` 用于清理 | P1 |
| `tag` | 列出、创建、删除轻量/附注/签名标签 | `-l/--list` `-a` `-m` `-F` `-s` `-u` `-d` `-f` `-n` `--contains` `--points-at` `--sort` `--format` | 0 成功；1 删除不存在标签（惯例）；128 重名 `fatal: tag 'x' already exists`（源码） | 轻量 tag 直接指对象，附注 tag 是 tag 对象（含 tagger/消息）；`-l` 列出；已有 tag 需 `-f`；签名依赖 GPG | P1 |
| `checkout` | 切换分支/分离 HEAD，或恢复路径到工作区+索引 | `-b` `-B` `--orphan` `--detach` `-f` `-m` `-t/--track` `--ours/--theirs` `-p` `-- <path>` `--pathspec-from-file` | 0 成功；1 拒绝（本地改动会被覆盖、untracked 挡路）；128 致命（分支/修订不存在）（源码/惯例） | `checkout -- <path>` 是路径模式（同时写索引+工作区）；分支名与文件名歧义需 `--`；dirty 文件阻止切换；detached HEAD | P1 |
| `switch` | 只做分支切换（不含路径恢复，语义更严格） | `-c/-C` `--create` `--detach` `--orphan` `-t/--track` `-f/--force` `--discard-changes` `-m` `-` | 0 成功；1 拒绝（本地改动/untracked 会被覆盖）；128 致命（分支不存在）（源码/惯例） | `-` 切回上个分支；不支持路径恢复；不自动 stash（用 `-m`）；与 checkout 的差异要写清 | P1 |
| `merge` | 把另一条历史合并进当前分支（快进或生成 merge commit） | `--no-ff` `--ff-only` `--squash` `--abort` `--continue` `-m` `-s <strategy>` `-X<opt>` `--allow-unrelated-histories` `--autostash` | 0 成功/已最新（`Already up to date.`）；1 冲突（MERGE_HEAD 保留）；2 源码内部失败；128 致命（源码/惯例） | 非 ff 生成 merge commit；冲突后 `--continue/--abort`；无关历史需 `--allow-unrelated-histories`；dirty 拒绝；bare 不可 | P2 |
| `reset` | 移动 HEAD 并可选重置索引/工作区；或路径模式下只重置索引 | `--soft` `--mixed`（默认） `--hard` `--merge` `--keep` `-q` `<commit>`；`-- <path>` | 0 成功；128 致命（未知修订、`--soft` 遇未解决冲突）（源码/惯例） | `--hard` 丢 tracked 改动（不删未跟踪）；路径模式只改索引；unborn HEAD 特例；`reset --hard` 可当“还原” | P1 |
| `restore` | 从索引或 `--source` 树恢复工作区/暂存区文件 | `-s/--source=<tree>` `--staged` `-W/--worktree` `--ours/--theirs` `-m` `--conflict` `-p` `--overlay` `--ignore-unmatch` `-q` | 0 成功；128 致命（未知源/路径不匹配，除 `--ignore-unmatch`）（源码/惯例） | 默认只恢复工作区；`--staged` 恢复索引；两者同给≈checkout 路径模式；必须 `--` 分隔 | P1 |
| `stash` | 把 dirty 工作区/索引暂存进 stash 栈，稍后恢复 | `push` `list` `show` `pop` `apply` `drop` `clear` `branch` `create` `store`；`-m` `-u/--include-untracked` `-a` `--staged` `-k/--keep-index` `-p` | 0 成功；1 `apply`/`pop`/`branch` 因冲突失败（条目保留）；其他失败为非 1 的非 0（文档 EXIT STATUS） | 无改动 `No local changes to save` 仍 0；无 stash 时 pop 报错；`-u` 含未跟踪；stash 条目是提交对象；不处理 ignored 除非 -a | P2 |
| `remote` | 管理 remote 名称/URL/跟踪分支/HEAD | `add` `rename` `remove` `set-url` `get-url` `set-head` `show` `prune` `update` `-v` | 0 成功；2 remote 不存在（add/rename/remove）；3 remote 已存在；其他非 0（文档 EXIT STATUS） | 无 remote 时 fetch/push 报错；`remote.*` 与 `branch.*.remote` 配置；纯元数据操作不需要网络 | P3 |
| `fetch` | 从远程下载对象并更新远程跟踪引用 | `<remote>` `[<refspec>...]` `--all` `--prune` `--tags/--no-tags` `--depth` `--shallow-since` `--dry-run` `-f` `-j` `--atomic` | 0 成功；非 0 失败（网络/认证/无 remote，实测通常 128）（惯例/需实测） | 不更新当前分支和工作区；无 upstream；`--prune` 删除已消失的跟踪引用；浅克隆交互 | P3 |
| `pull` | fetch 后集成（默认 merge；可 rebase/ff-only/squash） | `--rebase[=...]` `--no-rebase` `--ff-only` `--no-ff` `--squash` `--autostash` `--allow-unrelated-histories` `--all` `--no-commit` | 0 成功；1 冲突/拒绝（ff-only 失败）；128 致命（惯例/需实测） | 未配置 upstream 报错；dirty 工作区拒绝；分叉需策略；rebase 冲突保留中间态 | P3 |
| `push` | 上传对象并更新远端引用 | `<remote>` `[<refspec>...]` `-u/--set-upstream` `--all` `--tags` `--delete` `--mirror` `-f` `--force-with-lease` `--dry-run` `--atomic` `-o/--push-option` `--no-verify` | 0 成功（含 `Everything up-to-date`）；1 推送失败（非 ff 被拒 `! [rejected]`、hook 拒绝、部分失败）；128 致命（坏 URL/无 remote）（惯例/需实测） | 非 ff 默认拒绝；删除分支用 `:branch`/`--delete`；detached HEAD 需显式 refspec；`push.default` 决定默认行为；原子推送 | P3 |
| `clone` | 复制远程仓库到本地新目录（含 refs、config、可选工作区） | `--bare` `--mirror` `--depth` `-b` `-o/--origin` `--single-branch` `--no-tags` `--recursive` `--no-checkout` `--separate-git-dir` `--local` `--shared` `--filter` | 0 成功；128 致命（目标已存在且非空：`fatal: destination path 'x' already exists and is not an empty directory`）（源码/需实测） | 空目录可克隆；默认 origin + tracking；`--bare` 无工作区；浅/部分克隆需服务端支持；本地克隆可硬链接 | P3 |
| `show` | 显示对象：commit=日志+diff，tree=ls-tree，blob=内容，tag=tag+对象 | `<object>...` `--stat` `-p` `-s/--no-patch` `--format/--pretty` `--name-only` `--name-status` `--oneline` | 0 成功；128 致命（坏对象；空仓库默认 HEAD）（源码/惯例） | 默认 HEAD；tree 走 `ls-tree --name-only` 语义；blob 输出原文；tag 显示解引用；merge commit 用 combined 格式 | P1 |
| `blame` | 逐行输出最后一次修改该行的提交与作者 | `-L <start,end>` `-M` `-C` `-w` `--porcelain` `--line-porcelain` `--reverse` `-s` `-e` `--first-parent` `--since` `--root` | 0 成功；128 致命（路径不存在/未跟踪文件）（源码/惯例） | 未跟踪文件 `fatal: no such path`；二进制；merge 归属；`-L` 范围解析；`--reverse` 输出顺序 | P3 |
| `grep` | 在工作区、索引或指定树中搜索内容 | `-n` `-i` `-w` `-l` `-L` `-c` `-q` `-e` `--and/--or` `--all-match` `-E/-F/-G/-P` `-A/-B/-C` `--cached` `--no-index` `-p` `<tree>...` | 0 有匹配；1 无匹配（`--quiet` 同；测试 `test_expect_code 1`）；128 致命（文档 -q/测试） | 无匹配是 1 不是错误；`--cached` 搜索引；树模式搜树；`--no-index` 搜工作区外；路径限制 | P3 |
| `ls-files` | 列出索引中的文件（可附未跟踪/忽略/未合并/stat 信息） | `-c` `-o` `-i` `-m` `-d` `-u` `-s/--stage` `-t` `-z` `--error-unmatch` `--exclude-standard` `-x` | 0 成功；1 `--error-unmatch` 且路径不在索引（文档）；128 致命 | bare 仓库可用；冲突条目分 stage 1/2/3；`-z` 处理特殊字符；输出相对路径 | P1 |
| `rm` | 从索引和工作区删除已跟踪文件 | `-r` `--cached` `-f` `-n/--dry-run` `--ignore-unmatch` `--sparse` `--pathspec-from-file` | 0 成功（`--ignore-unmatch` 未匹配也 0）；1 拒绝（本地修改/未合并）；128 fatal（pathspec 无匹配、未跟踪文件）（文档/惯例） | `--cached` 仅删索引；本地修改需 `-f`；已暂存修改也需 `-f`；未跟踪文件不走 rm；删目录需 `-r` | P2 |
| `mv` | 移动/改名文件、目录、符号链接并更新索引 | `-f/--force` `-k` `-n/--dry-run` `-v` | 0 成功；128 fatal（源不存在/目标存在且非 `-f`）（源码/惯例） | 只对已跟踪文件；目录整体移动；真实文件系统先动；子模块 gitfile 需更新 | P2 |
| `clean` | 删除工作区中未跟踪（可选 ignored）文件/目录 | `-f` `-d` `-x` `-X` `-n/--dry-run` `-i/--interactive` `-e/--exclude` | 0 成功；128 fatal（未给 `-f/-n/-i` 时保护拒绝：`clean.requireForce`）（源码/惯例） | 默认保护；`-x` 删 ignored，`-X` 只删 ignored；目录需 `-d`；嵌套仓库需 `-ff`；`-n` 永远安全 | P2 |
| `archive` | 从 tree 生成 tar/zip 归档（不依赖工作区） | `--format=tar\|zip` `-o/--output` `--prefix=<p>/` `--add-file` `--add-virtual-file` `--worktree-attributes` `--remote=<repo>` `-l/--list` | 0 成功；128 fatal（未知格式/无法读树）（源码/惯例） | 与工作区无关；`.gitattributes` 的 `export-ignore/-subst` 生效；tar 默认；zip 需 zlib；远程归档需 upload-archive | P2 |
| `gc` | 清理松散对象、打包、维护仓库元数据 | `--prune=<date>` `--aggressive` `--auto` `--quiet` `--no-detach` `--keep-largest-pack` | 0 成功；128 fatal（锁冲突/坏对象）（惯例） | reflog 未过期对象受保护；后台运行；并发/锁；坏仓库可能无法完成 | P2 |
| `reflog` | 查看/过期/删除引用变更日志（HEAD 与分支） | `show` `expire` `delete` `exists`；`-n` `--all` `--date` `--expire=<date>` `--expire-unreachable` `--dry-run` `-v` | 0 成功；`exists`：有 reflog 0 / 无 reflog 非 0（文档）；其余 0/非 0（文档） | reflog 只增；`--expire` 删旧记录；HEAD 与 branch 各一条 reflog；bare 仓库也有 | P2 |
| `describe` | 用最近可达 tag 生成人类可读名（`<tag>-<n>-g<hash>`） | `--tags` `--always` `--long` `--exact-match` `--contains` `--match` `--exclude` `--dirty` `--abbrev` `--first-parent` `--candidates` | 0 成功；128 fatal（无可用 tag 且未给 `--always`：`No names found, cannot describe anything.`）（源码/惯例） | 默认只用附注 tag（`--tags` 才含轻量）；`--dirty` 加后缀；`--always` 回退短 oid；浅克隆可能找不到 tag | P2 |
| `cherry-pick` | 把指定提交的变更应用到当前分支（生成新提交） | `<commit>...` `-n/--no-commit` `-x` `-m <parent>` `-e` `--allow-empty` `--continue` `--skip` `--abort` `--quit` | 0 成功；1 冲突（CHERRY_PICK_HEAD 保留）；128 fatal（坏修订/工作区脏）（源码/惯例） | 冲突解决后 `--continue`；merge commit 需 `-m`；`-x` 追加来源行；空提交默认跳过（`--allow-empty` 保留） | P2 |
| `rebase` | 把当前分支的提交重放到新基（可交互） | `-i` `--onto` `<upstream>` `[<branch>]` `--continue` `--skip` `--abort` `--quit` `--autostash` `--root` `--rebase-merges` `-x` `--exec` `--no-verify` `--update-refs` | 0 成功；1 冲突/中断（rebase 中间态保留）；128 fatal（dirty 工作区/未知修订）（惯例/需实测） | dirty 拒绝；冲突暂停；`--abort` 恢复；交互式 todo；`--onto` 三参数形式；fork-point | P2 |
| `bisect` | 二分查找引入问题的提交 | `start` `bad` `good` `skip` `reset` `run <cmd>` `log` `visualize` `terms` `replay`；`--term-new/--term-old` `--no-checkout` | 子命令 0 正常；128 fatal（状态错/未知修订）；`run` 脚本：0=good、1..127=bad、125=skip、其他终止（文档明确 125） | 无法测试用 125；`exit(-1)` 截断为 255；bisect 状态存 refs/bisect/*；`--no-checkout` 只跑命令不改树 | P2 |
| `worktree` | 管理同一仓库的多个工作区（同 .git，多 checkout） | `add <path> [<branch>]` `list` `remove` `prune` `move` `lock` `unlock` `repair`；`--detach` `-b` `-f` `--porcelain` `-z` | 0 成功；128 fatal（分支已被检出 `'x' is already checked out`；路径非空）（源码/惯例） | 同一分支默认不能被两个 worktree 检出；bare 不能 add；元数据在 .git/worktrees；lock 保护 | P2 |
| `apply` | 把 diff 补丁应用到工作区/索引（不提交） | `--check` `--stat` `--numstat` `--summary` `--index` `--cached` `-R` `-p<n>` `--3way` `--reject` `--whitespace` `--directory` `--exclude/--include` `-z` | 0 成功；非 0（1）补丁不适用/冲突（`--check` 0=可应用，1=不可）；128 fatal/usage（惯例/需实测） | `--check` 不改文件；`--index` 同步索引；`--3way` 冲突留标记；`-p` 前缀；二进制补丁 | P2 |
| `am` | 把邮箱格式补丁（format-patch/mbox）应用为提交 | `-3/--3way` `-s/--signoff` `-k/--keep` `--scissors` `-p<n>` `--directory` `--exclude/--include` `--continue` `--skip` `--abort` `--quit` `--retry` `--empty=drop\|keep\|stop` `-q` | 0 成功；非 0（1）补丁失败/冲突（rebase-apply 保留）；128 fatal（惯例/需实测） | 冲突解决后 `--continue`；`--skip` 跳过；`--abort` 回滚；非 mbox 输入拒绝；空补丁策略 | P2 |
| `format-patch` | 把提交区间导出为 mailbox 补丁文件（供 am/邮件） | `-o <dir>` `--stdout` `--cover-letter` `--numbered` `-1/-n` `<range>` `--subject-prefix` `--start-number` `-M` `-C` `--suffix` `--base` `--thread` | 0 成功（无提交可导出时可能不产出文件）；128 fatal（坏范围）（惯例/需实测） | 默认每提交一个文件；merge 默认跳过（`--rebase-merges` 另说）；`--stdout` 管道；二进制/附件 | P2 |
> 注：porcelain 实计 37 条（init/add/status/commit/log/diff/branch/tag/checkout/switch/merge/reset/restore/stash/remote/fetch/pull/push/clone/show/blame/grep/ls-files/rm/mv/clean/archive/gc/reflog/describe/cherry-pick/rebase/bisect/worktree/apply/am/format-patch = 37），plumbing 实计 15 条，合计 52 条。

### 2.2 plumbing 命令（15）

| 命令 | 目标语义（一句话） | 关键参数 | 退出码语义 | 典型边界/错误 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| `hash-object` | 计算内容的对象 ID（默认 blob），可选 `-w` 落盘 | `-t <type>` `-w` `--stdin` `--stdin-paths` `--path=<file>` `--no-filters` `--literally` | 0 成功（stdout 为十六进制 oid 一行，**退出码不承载结果**）；128 fatal（`-w` 且不在仓库、非法 type、文件读取失败）（源码/实测） | 无 `-w` 可在仓库外（nongit）；`-w` 必须仓库；stdin 与 stdin-paths 互斥；过滤器（CRLF）影响 oid；`--literally` 允许写垃圾对象 | P0 |
| `cat-file` | 读对象内容/类型/大小/存在性，或 batch 批量查询 | `<type> <object>` `-t` `-s` `-e` `-p` `--batch[=fmt]` `--batch-check[=fmt]` `--batch-command` `--batch-all-objects` `--buffer` `--follow-symlinks` `-Z` `--textconv/--filters` | 0 存在/成功；1 `-e` 对象不存在（源码）；128 fatal（`Not a valid object name`、非仓库；实测）（源码/实测） | `-e` 静默无输出；`-p` 按类型美化；batch 缺对象输出 `<input> missing`；batch 默认 `<oid> <type> <size>`；`-Z` NUL 分隔 | P0 |
| `rev-parse` | 把修订/选项解析为 oid 或模式化输出（也用于选项解析） | `--verify [-q]` `--short[=n]` `--abbrev-ref[=strict\|loose]` `--symbolic[-full-name]` `--show-toplevel` `--git-dir` `--absolute-git-dir` `--is-inside-work-tree` `--is-bare-repository` `--show-prefix` `--show-cdup` `--sq` `--parseopt` `--not` `--default <arg>` `--path-format` | 0 成功；128 fatal（`Needed a single revision`/不在仓库）；`--verify -q` 无效 → 1；`--parseopt` 语法错 → 129（文档/源码） | unborn HEAD 无 oid；`--verify` 要求恰好一个参数；`--` 后是路径；歧义短 oid；`--show-toplevel` 在 .git 内失败；Git 2.45 对未知参数会先原样打印到 stdout 再 fatal（实测，实现可不模仿） | P0 |
| `rev-list` | 按提交图遍历并输出提交/对象列表（所有历史的引擎） | `<commit>...` `--all` `--count` `--max-count/-n` `--skip` `--reverse` `--objects` `--parents` `--first-parent` `--left-right` `--cherry-pick` `--topo-order` `--date-order` `--since/--until` `--grep` `--author` `--no-merges` `--pretty` `--header` `--boundary` `--quiet` | 0（空集合也 0）；128 fatal（坏修订）（惯例/需实测） | 默认逆时间序；`--count` 输出一行十进制；`--objects` 附带路径；替换引用/浅克隆影响可达集 | P1 |
| `ls-tree` | 列出树对象的条目（文件/目录） | `<tree-ish>` `[<path>...]` `-r` `-t` `-d` `-l/--long` `-z` `--name-only` `--name-status` `--object-only` `--abbrev` `--full-tree` `--full-name` `--format` | 0 成功；128 fatal（非树对象/坏修订）（惯例） | 默认格式等价 `%(objectmode) %(objecttype) %(objectname)%x09%(path)`；路径相对 cwd（`--full-tree` 忽略）；目录 mode 显示 `040000`/`40000` 差异注意；`-d` 只列目录本身 | P1 |
| `update-index` | 低层更新索引：添加/删除/替换条目、写入缓存信息、刷新 stat | `--add` `--remove` `--replace` `--cacheinfo <mode>,<oid>,<path>` `--index-info` `--stdin` `-z` `--chmod=(+\|-)x` `--refresh` `--really-refresh` `--assume-unchanged` `--skip-worktree` `--intent-to-add` `--split-index` `--untracked-cache` `--test-untracked-cache` `-q` | 0 成功；`--test-untracked-cache` 成功 0 / 失败 1（文档）；128 fatal（格式错/非法 mode/未合并状态）（文档/惯例） | `--cacheinfo` 需对象存在（`--info-only` 例外）；`--refresh` 检测 stat；assume-unchanged/skip-worktree 语义不同；`--index-info` 输入格式严格 | P1 |
| `write-tree` | 把当前索引序列化成树对象（递归） | `--missing-ok` `--prefix=<prefix>/` | 0 成功（stdout 树 oid）；非 0 失败（索引有未合并条目）；128 fatal（惯例） | 空索引 → 空树 oid `4b825dc642cb6eb9a060e54bf8d69288fbee4904`；索引必须 fully merged；`--prefix` 只写子目录 | P1 |
| `read-tree` | 把树对象读入索引（可合并、可更新工作区） | `-m` `-u` `--reset` `-i` `--prefix=<p>/` `--index-output=<f>` `--empty` `--aggressive` `-v` | 0 成功；非 0（合并冲突保留 3-way 状态）；128 fatal（惯例） | `-u` 需 `-m`；`--reset` 丢弃未合并条目；`--empty` 清空；冲突写 stage 1/2/3 | P1 |
| `commit-tree` | 由树+父提交+消息创建 commit 对象（不改 HEAD） | `<tree>` `-p <parent>...` `-m <msg>...` `-F <file>...` `-S[<keyid>]` `--no-gpg-sign` | 0 成功（stdout 提交 oid）；128 fatal（无树/父不存在/身份缺失）（惯例） | 从 stdin 读消息；无 `-p` 即根提交；可建任意历史；时间/身份来自环境与配置；改引用要另用 update-ref | P1 |
| `update-ref` | 原子更新/删除引用（带 old 值 CAS） | `<ref> <newvalue> [<oldvalue>]` `-d` `--no-deref` `-m <reason>` `--create-reflog` `--stdin` `-z` | 0 成功；128 fatal（old 值不匹配/ref 被锁/非法 refname）（惯例） | old 值 CAS；`--no-deref` 不跟随符号引用；删除 ref；`--stdin` 批量事务全成全败；reflog 记录 | P1 |
| `symbolic-ref` | 读/写/删除符号引用（如 HEAD） | `[-q] [--short] [--recurse/--no-recurse] <name>`；`<name> <ref>`；`--delete` `-m <reason>` `-d` | 0 打印/设置成功；1 name 不是符号引用（detached HEAD；`--quiet` 静默）；128 其他错误（文档） | HEAD → refs/heads/x；detached HEAD；`--short` 去 refs/heads/；`--delete HEAD`；设置到不存在的 ref 允许但无提交 | P1 |
| `for-each-ref` | 遍历 refs 并按格式/排序输出（机器可解析） | `--format=<fmt>` `--sort=<key>` `--count=<n>` `--contains <commit>` `--merged` `--no-merged` `--points-at <obj>` `--shell` `--perl` `--python` `--tcl` `[<pattern>...]` | 0（无匹配 ref → 空输出 0）；128 fatal（坏格式/坏排序键）（惯例） | `%(refname)`/`%(objectname)`/`%(HEAD)`/`%(refname:short)` 等原子；排序默认 refname；pattern 前缀匹配；`--count` | P1 |
| `verify-pack` | 校验 pack/index 完整性并可列出对象（默认不列） | `-v/--verbose` `-s/--stat-only` `[--] <pack>.idx...` | 0 成功；128 fatal（文件缺失/idx 损坏/无法打开 pack）（惯例） | 只读；`-v` 输出对象行（含 delta base 与深度）；`-s` 仅直方图；校验包内一致性 | P3 |
| `fetch-pack` | 低层协议：从远端拉取缺失对象（fetch 的底层） | `[--all] [--stdin] [-q] [--keep] [--thin] [--include-tag] [--upload-pack=<path>] [--depth=<n>] [--shallow-since] [--shallow-exclude] [--deepen-relative] [--refetch] [--no-progress] [-v] <repository> [<refs>...]` | 0 成功；1 失败；128 fatal（协议/连接错误）（惯例/需实测） | 需远端 `upload-pack`；浅/过滤；`--all` 全部 refs；`--stdin` refs 列表；输出是协议文本，不要解析 | P3 |
| `send-pack` | 低层协议：向远端推送对象并更新 refs（push 的底层） | `[--all] [--stdin] [--dry-run] [--force] [--verbose] [--thin] [--atomic] [--receive-pack=<path>] [--signed] [--push-option=<s>] [<host>:]<directory> (--all / <ref>...)` | 0 成功；1 被拒/失败；128 fatal（惯例/需实测） | refspec `src:dst`；非 ff 需 `--force`；`--atomic` 全成全败；远端 hook 可拒绝；`--signed` 签名推送 | P3 |

### 2.3 优先级统计与依据

| 优先级 | 数量 | 命令 | 划分依据 |
| --- | --- | --- | --- |
| P0 | 8 | init、hash-object、cat-file、rev-parse、status、add、commit、log | 最小 git 闭环：建仓（init）→ 内容变对象（hash-object）→ 对象进索引（add）→ 索引变提交并推进 ref（commit）→ 遍历历史（log）；读侧三支柱 cat-file/rev-parse/status 是测试与其他命令的基础（04 §1.1 同口径） |
| P1 | 18 | diff、branch、tag、checkout、switch、reset、restore、show、ls-files、rev-list、ls-tree、update-index、write-tree、read-tree、commit-tree、update-ref、symbolic-ref、for-each-ref | 对象/索引/引用的**可构造面**：tree/commit 构造（write-tree/read-tree/commit-tree/update-index）、refs 操作（update-ref/symbolic-ref/for-each-ref/branch/tag）、工作区切换/还原（checkout/switch/reset/restore）、查看（diff/show/rev-list/ls-tree/ls-files）。P0 之后第二批必须做的“能看能查能切” |
| P2 | 16 | merge、stash、rm、mv、clean、archive、gc、reflog、describe、cherry-pick、rebase、bisect、worktree、apply、am、format-patch | 历史编辑与维护：都建立在 P0/P1 的 tree/commit/refs 原语上，逻辑可后置；其中 merge/rebase/cherry-pick/am/apply 是冲突中间态的主要来源，建议先实现“能识别冲突并清楚报错”，再考虑自动续跑 |
| P3 | 10 | clone、remote、fetch、pull、push、fetch-pack、send-pack、verify-pack、grep、blame | 传输/网络（需要协议、认证、URL 处理，实现成本最高，且可先用本地文件系统或“导入导出”替代）与只读分析（grep/blame 不影响写路径，可最后补） |

## 3. P0 八命令精确行为清单

> 断言约定：所有断言默认在**隔离环境**下执行（`GIT_CONFIG_GLOBAL`/`GIT_CONFIG_SYSTEM` 指向临时空文件、`user.name/user.email` 显式给、`LC_ALL=C`、`--no-pager`、`core.autocrlf=false`、`core.filemode=false`）；`<h>` 表示 4~40 位小写十六进制缩写，`<oid>` 表示完整 40（sha1）/64（sha256）位小写十六进制。
> 每条断言编号格式 `P0.<命令序>.<序号>`，可在实现测试里直接当用例 ID 引用。行号引用为 git master 文档/源码，见 §5。

### 3.1 `init`

**语法**：`git init [-q] [--bare] [--template=<dir>] [--separate-git-dir <dir>] [--object-format=<fmt>] [--ref-format=<fmt>] [-b <branch>] [--shared[=perm]] [<directory>]`

**输出行（精确）**：
- 新建：`Initialized empty Git repository in <绝对路径>/.git/`（路径绝对、**带尾斜杠**；`git init init-path` 的期望输出见 `t/t0001-init.sh:1280-1283`）。
- 重初始化：`Reinitialized existing Git repository in <绝对路径>/.git/`（`t/t0001-init.sh:166-173` + `builtin/init-db.c:242-255`）。
- `--shared` 时前缀变为 `Initialized empty shared Git repository in ...` / `Reinitialized existing shared Git repository in ...`（源码字符串）。
- `-q`：完全不输出上述行（`builtin/init-db.c:242` 的 `if (!quiet)`）。
- 成功时 **stderr 为空**（`t/t0001-init.sh:172-173` 断言 err 为空）。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 新建成功 / 重初始化成功 / 已存在仓库 | 0 | 源码 `init-db.c` 末尾 `return 0` + 测试 |
| 目录不可创建/不可写、`--object-format` 非法、GIT_DIR 非法 | 128 | 惯例 die（`usage.c`） |
| 未知选项/参数个数错 | 129 | 惯例 usage |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.1.1 | 空父目录中 `git init d` | exit 0；stdout 恰为 `Initialized empty Git repository in <abs>/d/.git/` + LF；stderr 空 |
| P0.1.2 | 对 P0.1.1 的仓库再执行 `git init` | exit 0；stdout 恰为 `Reinitialized existing Git repository in <abs>/d/.git/` + LF |
| P0.1.3 | `git init -q d2` | exit 0；stdout 为空；stderr 为空 |
| P0.1.4 | `git init -b main d3` | exit 0；`d3/.git/HEAD` 内容恰为 `ref: refs/heads/main` + LF |
| P0.1.5 | 无 `-b` 且无 `init.defaultBranch` 配置 | HEAD 内容为 `ref: refs/heads/master` + LF（git < 3.0 行为；3.0 计划改 main） |
| P0.1.6 | `git init --bare b.git` | exit 0；`b.git/` 下直接有 HEAD/config/objects/refs；无工作区；`git --git-dir=b.git rev-parse --is-bare-repository` 输出 `true`（也可读 config 的 `bare = true`） |
| P0.1.7 | 在已含文件的目录里 `git init` | exit 0；不覆盖已有文件；仓库可用 |
| P0.1.8 | 成功初始化后检查骨架 | `.git/objects/`、`.git/refs/heads/`、`.git/refs/tags/` 存在；`.git/index` 不存在（尚未 add）；`config` 含 `core.repositoryformatversion`/`core.filemode`/`core.bare = false`/`core.logallrefupdates` |
| P0.1.9 | `git init --object-format=sha256 d4` | exit 0；`git -C d4 rev-parse --show-object-format` 输出 `sha256` |
| P0.1.10 | `git init --object-format=md5 d5` | 非 0（die 128），stderr 含 `fatal:`；不留下半成品仓库 |
| P0.1.11 | 未知选项 `git init --nope` | exit 129（usage）；stderr 含 `usage:` |
| P0.1.12 | `git init` 于已有仓库（无参数，重复执行 N 次） | 每次 exit 0，输出 `Reinitialized existing ...`，仓库内容不变（幂等） |

**边界/错误**：非空目录安全；`<directory>` 不存在时自动创建；unborn HEAD 是 init 的正常结果；template 目录复制（sample hooks 不带可执行后缀）；`--separate-git-dir` 生成 gitfile；`--shared` 设置 `core.sharedRepository`。
**需实测确认**：Windows 上输出路径的分隔符（git 通常统一用 `/`）与盘符大小写；`--ref-format=reftable` 的骨架差异；模板目录的默认内容清单。

### 3.2 `hash-object`

**语法**：`git hash-object [-t <type>] [-w] [--path=<file> | --no-filters] [--stdin [--literally]] [--] <file>...`；`git hash-object [-t <type>] [-w] --stdin-paths [--no-filters]`

**输出行（精确）**：stdout 每对象一行：完整十六进制对象 ID（小写，sha1=40 位、sha256=64 位）+ LF（`builtin/hash-object.c:34` `printf("%s\n", oid_to_hex(&oid))`）。无其他正常输出。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 计算完成（有无 `-w` 都一样） | 0 | 源码 `return 0` |
| `-w` 但不在仓库中 | 128 | 源码 `setup_git_directory`（`hash-object.c:102-105`）|
| 非法 `-t` 类型、文件读取失败、写入失败 | 128 | 源码 `die()` |
| `--stdin` 与 `--stdin-paths` 互斥、未知选项 | 129（usage） | `t/t1007-hash-object.sh` 用 `test_must_fail` 断言失败 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.2.1 | 仓库内 `printf 'hello\n' \| git hash-object --stdin` | exit 0；stdout 恰为 `ce013625030ba8dba906f756967f9e9ca394464a` + LF（04 §4.7 实测；git-cat-file 文档示例同值） |
| P0.2.2 | `printf '' \| git hash-object --stdin` | exit 0；stdout 恰为 `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391` + LF（空 blob 固定值） |
| P0.2.3 | `git hash-object a.txt`（内容 `hello\n`） | exit 0；输出同上 `ce0136…`；对象库**不新增**对象（未给 `-w`） |
| P0.2.4 | `git hash-object -w a.txt` | exit 0；输出 oid；随后 `git cat-file -t <oid>` 输出 `blob`，`git cat-file -s <oid>` 输出 `6` |
| P0.2.5 | 在**非仓库**目录执行 `git hash-object --stdin < a.txt`（不带 -w） | exit 0；输出 oid（源码 nongit 分支允许） |
| P0.2.6 | 在非仓库目录执行 `git hash-object -w --stdin < a.txt` | 非 0（die 128）；stderr 含 `fatal:` |
| P0.2.7 | `git hash-object --stdin --stdin-paths` | 非 0（usage 129）；stderr 含 `usage:` |
| P0.2.8 | `git hash-object --stdin-paths`，stdin 为两行文件名 | exit 0；stdout 两行 oid，顺序与输入行一致 |
| P0.2.9 | `git hash-object --stdin file1 < file0` | exit 0；先输出 stdin（file0 内容）的 oid，再输出 file1 的 oid（`t/t1007` 测试名明确先后顺序） |
| P0.2.10 | `git hash-object no-such-file` | 非 0（128）；stderr 含 `fatal:`；stdout 无 oid |
| P0.2.11 | `git hash-object -t blob --stdin` 与 `-t tree --stdin`（喂合法 tree 载荷） | 分别输出对应类型的 oid；可用于 oracle 对比对象身份（04 §4.6） |
| P0.2.12 | sha256 仓库中同样输入 | 输出 64 位小写十六进制；空 blob = `473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813`（04 §4.7 实测） |
| P0.2.13 | `printf 'x\r\n' \| git hash-object --stdin` vs `--path=f --stdin` | 过滤器生效时后者可能不同（blob 为转换后内容）；`--no-filters` 恒为原文（文档） |
| P0.2.14 | `git hash-object -t nope a.txt` | 非 0（die 128）；stderr 含 `fatal:` |

**边界/错误**：无 `-w` 可在仓库外（nongit）；`-w` 必须仓库；输出宽度随 `--object-format`；重定向/管道输入按字节处理（二进制安全）；同名文件多次输出同 oid；`--literally` 仅对 `--stdin` 有意义。
**需实测确认**：非法 type 的精确 stderr 文本；`--stdin` 之后的文件参数在 `--stdin-paths` 组合下的行为；Windows 下控制台编码对文件名参数影响。

### 3.3 `cat-file`

**语法**：`git cat-file <type> <object>`；`git cat-file (-e | -p | -t | -s) <object>`；`git cat-file (--textconv | --filters) ...`；`git cat-file (--batch | --batch-check | --batch-command) [--batch-all-objects] ...`

**输出行（精确）**：
- `-t`：对象类型一行（`commit`/`tree`/`blob`/`tag`）+ LF。
- `-s`：十进制字节数 + LF（`hello\n` → `6`）。
- `-e`：**无输出**（对象存在时），仅退出码表达存在性。
- `-p`：按类型美化——blob=原始内容逐字节；commit=`tree <oid>` / `parent <oid>`（可多行）/ `author ...` / `committer ...` / 空行 / 消息；tag=`object`/`type`/`tag`/`tagger`/空行/消息；tree=`<mode> <type> <oid>\t<name>` 行。
- `<type> <object>` 旧式：输出该类型对象的原始（未压缩）内容。
- `--batch-check` 默认行：`<oid> <type> <size>`；`--batch`：信息行 + 对象内容 + LF；无法解析：`<输入名> missing`（文档 BATCH OUTPUT）。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 对象存在且成功 | 0 | 文档 |
| `-e` 且对象不存在 | 1 | 源码 `cat-file.c:189-191`（`ret = !odb_has_object(...)`） |
| `-t/-s/-p` 对象不存在 | 128 + stderr `fatal: Not a valid object name <name>` | 04 §1.1 实测 |
| 非仓库执行 | 128 | 04 §4.5 |
| 选项组合非法/未知选项 | 129（usage） | `t/t1006-cat-file.sh` 有 usage 测试 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.3.1 | 有 1 个提交的仓库：`git cat-file -t HEAD` | 输出 `commit` + LF；exit 0 |
| P0.3.2 | `git cat-file -t <blob-oid>` | 输出 `blob` + LF；exit 0 |
| P0.3.3 | `git cat-file -s <blob-oid>`（内容长度 6） | 输出 `6` + LF；exit 0 |
| P0.3.4 | `git cat-file -p <blob-oid>`（内容 `hello\n`） | 输出恰为 `hello\n`（6 字节，无额外换行）；exit 0 |
| P0.3.5 | `git cat-file -p <commit-oid>` | 首行 `tree <oid>`；含 `author `、`committer ` 行；空行后为消息；行序固定 |
| P0.3.6 | `git cat-file -e <valid>` | stdout/stderr 均为空；exit 0 |
| P0.3.7 | `git cat-file -e <missing>` | stdout/stderr 均为空；exit 1 |
| P0.3.8 | `git cat-file -t <missing>` | exit 128；stderr 含 `fatal: Not a valid object name <missing>` |
| P0.3.9 | 非仓库目录 `git cat-file -t HEAD` | exit 128；stderr 含 `fatal: not a git repository` |
| P0.3.10 | `printf '<blob-oid>\n<missing>\n' \| git cat-file --batch-check` | 第 1 行 `<oid> blob 6`；第 2 行 `missing missing`；exit 0（batch 不因单条缺失失败，需实测确认退出码） |
| P0.3.11 | `git cat-file --batch <<< '<blob-oid>'` | 信息行 `<oid> blob 6` + LF + 内容 `hello\n` |
| P0.3.12 | `git cat-file -p <tree-oid>` | 每行 `<mode> <type> <oid>\t<name>`（与 ls-tree 一致） |
| P0.3.13 | `git cat-file --batch-all-objects`（**未给** `--batch`/`--batch-check`） | 用法错误，非 0（129）；stderr 含 `usage:` |
| P0.3.14 | 简写唯一 oid 前缀（如 7 位） | 能解析为唯一对象并输出；歧义前缀 → 非 0（128） |

**边界/错误**：`-e` 完全静默；`-p` 对 tree/commit/tag 是美化而非原始；batch 模式单条失败不终止（输出 missing/ambiguous 行）；`-Z` 把行终止换成 NUL；`--follow-symlinks` 只影响 `<tree-ish>:<path>` 形式；submodule 条目可能输出 `<oid> submodule`。
**需实测确认**：batch 模式遇到 missing 时的整体退出码（预期 0）；`--batch-all-objects` 的对象顺序（默认按 oid 排序，`--unordered` 不保证）；`-p` 对 tag 的精确字段顺序。

### 3.4 `rev-parse`

**语法**：`git rev-parse [<options>] <arg>...`（大部分模式要求位于仓库/工作区内）

**输出行（精确）**：每行一个结果；oid 输出为完整小写十六进制；布尔模式输出 `true`/`false`+LF；路径模式输出路径+LF；`--short` 输出唯一缩写；`--abbrev-ref` 输出短 refname（无歧义时）；`--symbolic-full-name` 输出 `refs/...` 全名。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 解析成功 | 0 | 文档 |
| `--verify` 参数不是恰好一个或无法解析 | 128（`fatal: Needed a single revision`） | 源码 `die` |
| `--verify -q` 且无效 | 1（静默，无 stderr） | 文档 + 源码 `exit(1)` |
| 非仓库执行大部分模式 | 128 | 文档 + 04 §4.5 |
| `--show-toplevel` 在无工作区（.git 内/bare） | 128 | 文档 + `t/t1500-rev-parse.sh` |
| `--parseopt` 模式语法错误 | 129（usage 到 stderr） | 文档明确 129 |
| 未知选项 | 129 | 惯例 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.4.1 | `git rev-parse HEAD`（有提交） | stdout 恰为 40 位小写十六进制 + LF；exit 0 |
| P0.4.2 | `git rev-parse --verify HEAD` | 同 P0.4.1 的 oid；exit 0 |
| P0.4.3 | `git rev-parse --verify nosuchrev` | exit 128；stderr 含 `fatal: Needed a single revision`（Git 2.45 还会先把参数原样打到 stdout，实现可不模仿，见 04 §1.1） |
| P0.4.4 | `git rev-parse --verify -q nosuchrev` | exit 1；stdout/stderr 均为空 |
| P0.4.5 | `git rev-parse --short HEAD` | 输出十六进制缩写，长度 ≥4（默认取 `core.abbrev`，通常 7+）+ LF |
| P0.4.6 | `git rev-parse --abbrev-ref HEAD`（在分支上） | 输出分支短名（如 `master`）+ LF；detached HEAD 时输出 `HEAD` |
| P0.4.7 | `git rev-parse --symbolic-full-name HEAD` | 输出 `refs/heads/<branch>` + LF |
| P0.4.8 | `git rev-parse --show-toplevel`（工作区内） | 输出工作区根绝对路径 + LF；exit 0 |
| P0.4.9 | 在 `.git` 目录内执行 `git rev-parse --show-toplevel` | 非 0（128）；stderr 含 `fatal:` |
| P0.4.10 | `git rev-parse --is-inside-work-tree` | 输出 `true` + LF；在 bare 仓库外/无工作区输出 `false`；exit 0 |
| P0.4.11 | `git rev-parse --is-bare-repository` | 普通仓库 `false`；bare 仓库 `true`（+LF，exit 0） |
| P0.4.12 | 子目录中 `git rev-parse --show-prefix` / `--show-cdup` | prefix = 相对仓库根的当前目录（末尾带 `/`，可为空）；cdup = 回根的相对路径（可为空） |
| P0.4.13 | `git rev-parse --git-dir` / `--absolute-git-dir` | 前者输出 `.git`（相对/绝对视环境），后者绝对规范路径；exit 0 |
| P0.4.14 | `printf 'f=1\n' \| git rev-parse --parseopt --` 后接非法参数 | exit 129；stderr 含 `usage:` |
| P0.4.15 | 空仓库（unborn HEAD）`git rev-parse HEAD` | 非 0（128）；stderr 含 `fatal:`；stdout 无 40 位 oid |
| P0.4.16 | `git rev-parse HEAD^{tree}`（有提交） | 输出 tree oid；`^{commit}` 类型不匹配时非 0 |
| P0.4.17 | `git rev-parse --sq -- a b` | 单行 shell 引号输出（可 `eval`） |

**边界/错误**：`--verify` 严格要求一个参数并完整解析；`--` 之后一律按路径/原样处理；短 oid 歧义要报错；`--path-format=absolute|relative` 影响路径类输出；`--default <arg>` 用于空参数回退；`--parseopt` 是给脚本的独立模式（错误码 129）；`--show-object-format` 可查 sha1/sha256。
**需实测确认**：unborn HEAD 下 `--abbrev-ref HEAD` 的退出码与输出；`--all` 的输出顺序（不承诺排序，机器解析建议用 `for-each-ref`）；空参数 `git rev-parse` 的退出码/输出。

### 3.5 `status`

**语法**：`git status [<options>] [--] [<pathspec>...]`

**输出行（精确、以 porcelain v1/v2 为准；长格式只作人工可读）**：
- 长格式（不稳定，文档明确随时可变）：`On branch <b>`；unborn 时下一行 `No commits yet`；分区标题 `Changes to be committed:` / `Changes not staged for commit:` / `Untracked files:`；干净时 `nothing to commit, working tree clean`。
- 短格式（`-s`）：每个条目 `<XY> <path>` 或 `<XY> <orig> -> <path>`；`-b` 时首行 `## <branch> <tracking-info>`；unborn 首行 `## No commits yet on <branch>`；detached 首行 `## HEAD (no branch)`；有 upstream 时 `## main...origin/main [ahead 1, behind 2]`。
- porcelain v1：与短格式相同的 `XY` 记录，但路径恒相对仓库根、忽略颜色/相对路径配置；`-z` 时 NUL 分隔、路径不转义、rename 字段顺序反转（`<to>\0<from>\0`）。
- porcelain v2：头部 `# branch.oid <oid>|(initial)`、`# branch.head <branch>|(detached)`、`# branch.upstream <u>`、`# branch.ab +N -M`、`# stash <N>`；条目 `1 <XY> <sub> <mH> <mI> <mW> <hH> <hI> <path>`、`2 <XY> <sub> ... <X><score> <path><TAB><origPath>`、`u <XY> <sub> <m1> <m2> <m3> <mW> <h1> <h2> <h3> <path>`、`? <path>`、`! <path>`。
- XY 码：`A` 新增、`M` 修改、`D` 删除、`R` 重命名、`C` 复制、`T` 类型改变、`U` 未合并、`?` 未跟踪、`!` 忽略；X=index vs HEAD，Y=worktree vs index（冲突时 XY 表示两侧相对共同祖先的状态）。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 任何工作区状态（干净/修改/冲突） | 0 | 04 §1.1 实测 + t7508 用法 |
| 非仓库 | 128（`fatal: not a git repository ...`） | 04 §4.5 |
| bare 仓库 | 128（`fatal: this operation must be run in a work tree`） | 惯例 |
| 未知选项 | 129 | 惯例 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.5.1 | 干净仓库 `git status` | exit 0；stdout 含 `On branch ` 与 `nothing to commit`（长格式不稳定，只查关键词）；stderr 空 |
| P0.5.2 | 有已暂存新增/工作区修改/未跟踪三类 | exit 0（**有变更不改变退出码**）；`git status --porcelain` 输出可解析记录 |
| P0.5.3 | 非仓库目录 `git status` | exit 128；stderr 含 `fatal: not a git repository` |
| P0.5.4 | bare 仓库 `git status` | exit 128；stderr 含 `must be run in a work tree` |
| P0.5.5 | unborn 仓库 `git status` | exit 0；stdout 含 `No commits yet` |
| P0.5.6 | unborn 仓库 `git status --short -b` | 首行恰为 `## No commits yet on <branch>` |
| P0.5.7 | 干净分支 `git status --short -b` | 首行 `## <branch>`；无其他行 |
| P0.5.8 | detached HEAD `git status --short -b` | 首行 `## HEAD (no branch)` |
| P0.5.9 | 有 upstream 且 ahead 1/behind 2 | 首行含 `...origin/main [ahead 1, behind 2]`（文档格式） |
| P0.5.10 | 新文件 add 后：`git status --porcelain` | 记录恰为 `A  <path>`（X=A，Y=空格） |
| P0.5.11 | 已跟踪文件改后未暂存 | 记录恰为 ` M <path>` |
| P0.5.12 | 已暂存删除 | 记录 `D  <path>`；未暂存删除 ` D <path>` |
| P0.5.13 | 未跟踪文件 | 记录 `?? <path>`；`--untracked-files=no` 时该行消失 |
| P0.5.14 | 暂存重命名（R） | `R  <old> -> <new>`（v1）；`-z` 时为 `<new>\0<old>\0` |
| P0.5.15 | `git status --porcelain=v2 -b`（干净，有提交） | 含 `# branch.oid <oid>`、`# branch.head <branch>`；普通条目以 `1 ` 开头且字段数固定 |
| P0.5.16 | 冲突状态（merge 冲突后） | 无 exit 非 0；`--porcelain` 出现 `UU <path>` 或 v2 的 `u ` 行 |
| P0.5.17 | `--ignored` 且有被 ignore 文件 | 记录 `!! <path>` |
| P0.5.18 | 子目录中 `--porcelain` vs 长格式 | porcelain 路径相对仓库根；长格式默认相对 cwd（`status.relativePaths`） |

**边界/错误**：unborn/detached/bare 三态；冲突中间态；`-u` 模式（no/normal/all）只影响未跟踪展示；`-z` 禁止转义/路径必须原样；rename 检测受 `--renames/--no-renames` 与阈值影响；子模块状态码（`M`/`m`/`?`）。
**需实测确认**：`--porcelain=v2` 在冲突时的 `u` 行字段（文档给了格式，字段值需实测核对）；`-b` 在 upstream 丢失（gone）时的输出；`--show-stash` 的 `# stash N` 行。

### 3.6 `add`

**语法**：`git add [<options>] [--] <pathspec>...`

**输出行（精确）**：
- 正常（非 dry-run）：**无输出**，仅退出码。
- `-n/--dry-run`：每个动作一行，`add '<path>'`（新增/修改）或 `remove '<path>'`（删除），路径按原样/引号规则输出（`t/t3700-add.sh` 断言 `add 'track-this'`）。
- 无 pathspec：stderr 两段：`Nothing specified, nothing added.` + advice（`Maybe you wanted to say 'git add .'?`，可被 `advice.addEmptyPathspec` 关闭），**exit 0**（`builtin/add.c:559-564`）。
- `-v/--verbose`：额外把动作行写到 stdout（与 dry-run 类似的 `add '<path>'`）。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 成功（含无 pathspec 只提示） | 0 | 源码 `add.c` |
| pathspec 无匹配 | 128（`fatal: pathspec '<x>' did not match any files`） | `t/t3700-add.sh` + 源码 die |
| 忽略文件未 `-f` | 非 0（通常 1；stderr 列出忽略路径 + hint） | 源码/需实测 |
| `--ignore-errors` 下部分失败 | 非 0（仍有失败项） | 文档 |
| 未知选项/非法组合 | 129 | 惯例 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.6.1 | 新文件 `git add new.txt` | exit 0；stdout/stderr 空；`git status --porcelain` 为 `A  new.txt` |
| P0.6.2 | 承接 P0.6.1：`git ls-files --stage` | 出现 `<mode> <blob-oid> 0\tnew.txt`（mode 通常 100644） |
| P0.6.3 | `git add -n new2.txt` | exit 0；stdout 恰为 `add 'new2.txt'` + LF；索引不变（status 仍 `??`） |
| P0.6.4 | `git add`（无参数） | exit 0；stderr 含 `Nothing specified, nothing added.`；stdout 空；索引不变 |
| P0.6.5 | `git add no-such-path` | exit 128；stderr 含 `fatal: pathspec 'no-such-path' did not match any files`；stdout 空 |
| P0.6.6 | 修改已跟踪文件后 `git add -u` | exit 0；只更新已跟踪条目（含删除），不新增未跟踪文件 |
| P0.6.7 | 删除已跟踪文件后 `git add -A` | exit 0；`git status --porcelain` 为 `D  <path>`（暂存删除） |
| P0.6.8 | 已修改并已暂存文件内容，再 `git add` 同一路径 | exit 0；index 中 blob 更新为工作区当前内容 |
| P0.6.9 | 被 .gitignore 命中：`git add ignored.txt` | 非 0（通常 1）；stderr 列出被忽略路径并给 `-f` 提示；索引不变 |
| P0.6.10 | `git add -f ignored.txt` | exit 0；`git ls-files` 含该路径 |
| P0.6.11 | `git add -N new.txt` | exit 0；index 出现 intent-to-add 条目（无内容）；`git diff` 可显示其内容；`git status --porcelain` 的 XY 需实测确认 |
| P0.6.12 | `git add --chmod=+x f` | exit 0；`git ls-files --stage f` 显示 mode `100755` |
| P0.6.13 | 冲突文件（stage>0）上 `git add <path>` | exit 0；该路径 index 冲突 stage 清零（视为已解决） |
| P0.6.14 | 仓库外执行 `git add` | exit 128；stderr 含 `fatal: not a git repository` |
| P0.6.15 | `git add --nope`（未知选项） | 129（usage）；stderr 含 `usage:` |

**边界/错误**：`add .` 与 `add -A`/`-u` 的 pathspec 范围不同（`-A` 覆盖全仓库、`.` 覆盖当前目录）；`.gitignore`/`core.excludesFile` 生效；`.gitattributes` 过滤器（CRLF/textconv）影响入库 blob；超长路径/符号链接/junction 要设限（见 01/02）；冲突文件 add 即“标记解决”而非拒绝。
**需实测确认**：intent-to-add 的 `status --porcelain` XY 具体字符；忽略文件的退出码是 1 还是 128；`add .` 是否暂存当前目录下的删除（与 `-A` 的差异）；`--ignore-errors` 的部分失败码。

### 3.7 `commit`

**语法**：`git commit [<options>] [--] [<pathspec>...]`；`git commit --amend [<options>]`

**输出行（精确，`git commit` 摘要）：**
- 首行（源码 `sequencer.c:1463,1507-1520`）：
  - 普通：`[<branch> <abbrev-hash>] <subject>`
  - root：`[<branch> (root-commit) <abbrev-hash>] <subject>`
  - detached：`[detached HEAD <abbrev-hash>] <subject>`
- 统计行（`diff.c:2880-2908`）：
  - ` <N> file changed, <M> insertion(+), <K> deletion(-)`（单数/复数按 1 处理：`1 file changed, 1 insertion(+)`）
  - 新增文件行：` create mode 100644 <path>`；删除：` delete mode 100644 <path>`；改名/重写：` rename <old> => <new> (<score>%)`（名称/百分比随 diff 配置）
- 可选行（`sequencer.c:1469-1488`）：作者≠提交者时 ` Author: <name> <email>`；身份自动推断时 ` Committer: <name> <email>` + 提示。
- `-q` 抑制以上摘要（stdout 空）。
- 失败时 stdout 可能是状态长格式（`nothing to commit` 等），stderr 才是致命信息。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 提交成功（含 root/amend/allow-empty） | 0 | 源码 + 04 §1.1 实测 |
| 无可提交内容 | 1 | 源码 `builtin/commit.c`（不可提交时 `return 1`）+ `t/t7501` `test_must_fail` |
| 空消息（未 `--allow-empty-message`） | 1 + stderr `Aborting commit due to empty commit message.` | 源码 `commit.c:1904-1907` |
| `--dry-run` 无可提交内容 | 1；有内容 0 且不创建提交 | 源码 `dry_run_commit`：`return committable ? 0 : 1` |
| hook 拒绝（pre-commit/commit-msg 非 0） | 非 0（通常 1），不创建提交 | githooks 文档 + 惯例 |
| 未解决冲突 | 非 0（源码 fatal 路径，需实测确认是 1 还是 128） | 需实测 |
| 非仓库/bare | 128 | 惯例 |
| unknown option | 129 | 惯例 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.7.1 | 空仓库中 `echo hi > a.txt && git add a.txt && git commit -m 'first commit'` | exit 0；stdout 第 1 行为 `[<branch> (root-commit) <h>] first commit`；第 2 行匹配 ` 1 file changed, 1 insertion(+)`；第 3 行匹配 ` create mode 100644 a.txt` |
| P0.7.2 | 承接 P0.7.1 再提交一次（新文件 b.txt） | stdout 第 1 行不含 `(root-commit)`：`[<branch> <h>] <subject>` |
| P0.7.3 | detached HEAD 下提交 | 第 1 行为 `[detached HEAD <h>] <subject>`（源码确认） |
| P0.7.4 | `git commit --author='X <x@y>' -m m`（提交者与作者不同） | 摘要含 ` Author: X <x@y>` 行（源码确认） |
| P0.7.5 | `git commit -q -m m` | exit 0；stdout 为空（摘要被抑制） |
| P0.7.6 | 干净仓库 `git commit -m m` | exit 1；不创建提交（`git rev-parse HEAD` 不变）；stdout 含 `nothing to commit`（长格式文本，不稳定） |
| P0.7.7 | 仅未跟踪文件存在 `git commit -m m` | exit 1；stdout 提示 `untracked files present`（不稳定） |
| P0.7.8 | `git commit -m ""` | exit 1；stderr 恰为 `Aborting commit due to empty commit message.` + LF；无提交 |
| P0.7.9 | `git commit --allow-empty -m empty`（干净树） | exit 0；创建空提交（tree 不变，父为原 HEAD） |
| P0.7.10 | `git commit --dry-run`：有暂存内容 | exit 0；不创建提交（HEAD 不变） |
| P0.7.11 | `git commit --dry-run`：无内容 | exit 1；不创建提交 |
| P0.7.12 | `git commit -a -m m`（仅已跟踪文件修改） | exit 0；修改被自动暂存并提交，摘要统计正确 |
| P0.7.13 | `git commit -m m` 后再 `git cat-file -p HEAD` | 对象首段 `tree <oid>`，随后 `parent <oid>`（非 root）、`author ...`、`committer ...`、空行、消息 |
| P0.7.14 | 承接 P0.7.1，检查 HEAD | `git rev-parse --abbrev-ref HEAD` 输出当前分支；`git rev-parse HEAD` 输出新提交 oid |
| P0.7.15 | `git commit --amend -m new` | exit 0；新 oid ≠ 旧 oid；提交数不变；root 提交 amend 后仍是 root（无 parent） |
| P0.7.16 | `git commit --allow-empty-message -m ""` | exit 0（允许空消息；需实测确认输出摘要行） |
| P0.7.17 | 未解决冲突（手动制造 index stage>0）`git commit -m m` | 非 0；不创建提交（具体码需实测） |
| P0.7.18 | pre-commit hook 返回 1 时 `git commit -m m` | 非 0；不创建提交；`--no-verify` 可跳过 |
| P0.7.19 | 非仓库目录 `git commit -m m` | exit 128；stderr 含 `fatal: not a git repository` |
| P0.7.20 | `git commit --nope` | exit 129（usage） |

**边界/错误**：unborn 首提交；detached HEAD；空提交（`--allow-empty`）；空消息（`--allow-empty-message`）；hook 链（pre-commit/commit-msg/post-commit）；`--amend` 不改父；`-a` 只处理已跟踪；身份与时间来自配置/环境（`GIT_AUTHOR_DATE`/`GIT_COMMITTER_DATE` 可固定，04 §4.6）；校验：author/committer 行格式 `<name> <email> <unix-ts> <tz>`。
**需实测确认**：空提交（`--allow-empty`）是否打印统计行；未解决冲突时的精确退出码/文案；hook 失败时传播的退出码；`--amend` 在 unborn HEAD 上的错误。

### 3.8 `log`

**语法**：`git log [<options>] [<revision-range>] [[--] <path>...]`

**输出行（精确，默认 = medium 格式，`pretty-formats.adoc` 定义）**：
```
commit <40-hex>
Author: <name> <email>
Date:   <author-date>

    <title-line>

    <full-commit-message>
```
- `Date:` 后固定 **3 个空格**；消息每行缩进 4 空格；title 与 body 之间一个空行；每条提交输出后有空行。
- `--oneline`：`<abbrev-hash> <title-line>`（每提交一行）。
- `--format=<fmt>`：按 `%H %h %T %s %b %an %ae %ad %cn %ce %cd %D %d` 等占位符逐行输出；每条提交一行（除 `%b` 可含换行）。
- `--oneline --decorate`：`<abbrev> (HEAD -> <branch>, tag: v1) <subject>`。
- `--graph`：每行前缀 `*`/`|`/`/` 等画图字符。

**退出码**：

| 场景 | 退出码 | 依据 |
| --- | --- | --- |
| 正常输出（含 `--grep` 无匹配导致的空输出） | 0 | 惯例 |
| unborn HEAD（空仓库、无参数） | 128 + `fatal: your current branch '<b>' does not have any commits yet` | 源码 `revision.c` die + 公开资料 |
| 未知修订 | 128 + `fatal: ambiguous argument '<x>': unknown revision or path not in the working tree.`（+ `--` 提示） | 惯例/需实测 |
| 非仓库 | 128 | 惯例 |
| 未知选项/非法 format | 129（usage）/128（die） | 惯例 |

**可测断言**：

| ID | 输入/前置 | 期望 |
| --- | --- | --- |
| P0.8.1 | 1 个提交的仓库 `git log` | 行 1 恰为 `commit <40hex>`；行 2 `Author: <name> <email>`；行 3 以 `Date:   `（3 空格）开头；随后空行 + 4 空格缩进的消息；exit 0 |
| P0.8.2 | `git log --oneline` | 恰为 `<abbrev> <subject>` + LF（单提交）；exit 0 |
| P0.8.3 | `git log --oneline -n 1`（多提交仓库） | 只输出 1 行；exit 0 |
| P0.8.4 | `git log --format=%H` | 每行一个 40 位十六进制 oid，顺序新→旧；exit 0 |
| P0.8.5 | `git log --format='%H\|%s\|%an\|%ae'` | 每行四字段以 `\|` 分隔；与 `--oneline` 的 subject 一致 |
| P0.8.6 | `git log --format=%T -n 1` | 输出该提交 tree 的 oid（可用于交叉验证 commit 对象） |
| P0.8.7 | `git log --oneline --decorate` | 首条行含 `(HEAD -> `（当前分支装饰） |
| P0.8.8 | 空仓库 `git log` | exit 128；stderr 含 `fatal: your current branch '<b>' does not have any commits yet`；stdout 空 |
| P0.8.9 | `git log nosuchrev` | exit 128；stderr 含 `fatal: ambiguous argument 'nosuchrev'` |
| P0.8.10 | `git log -- <path>`（路径存在且有触及提交） | 只输出触及该路径的提交；exit 0 |
| P0.8.11 | `git log -- <不存在的路径>` | stdout 空；exit 0（路径按 pathspec 处理，不报错） |
| P0.8.12 | `git log --reverse --format=%H` | 顺序为旧→新（与默认相反） |
| P0.8.13 | `git log --no-merges --format=%H` | 输出中不含 merge commit 的 oid |
| P0.8.14 | `git log --grep=<不匹配串>` | stdout 空；exit 0 |
| P0.8.15 | `git log -p` / `--stat` / `-s` | `-p` 含 `diff --git`；`--stat` 含 `file changed`；`-s` 无 diff 输出 |
| P0.8.16 | bare 仓库（有提交）`git log --oneline` | 正常输出；exit 0 |
| P0.8.17 | `git log --oneline --graph`（有分叉） | 行前缀含 `*` 与 `\|`（图形字符，不逐字断言） |
| P0.8.18 | `git log`（多提交） | 提交之间有空行分隔；每条首行 `commit <oid>` |
| P0.8.19 | `git log --all`（空仓库、无任何 ref） | 预期 stdout 空、exit 0（**需实测确认**，与无参数 log 的 128 不同） |

**边界/错误**：unborn HEAD 与 `--all` 的差异；detached HEAD 正常；bare 仓库正常；`--` 之后是路径；`--follow` 仅限单路径并追踪 rename；`--grep/--author` 是“提交过滤”不是内容搜索；`-p`/`--stat` 触发 diff（大仓库性能）；日期/时区按提交内记录渲染；`--format=%ad` 受 `--date=` 影响。
**需实测确认**：`git log --all` 在空仓库的行为；`--oneline --decorate` 在有 tag 时的确切格式；`--graph` 的整体输出（不建议逐字断言）；`git log -n 0` 的行为；`--follow` 的重命名阈值。

## 4. 待实测确认清单（汇总，实现/写测试前逐项验证）

1. 所有“需实测确认”的文案/退出码：`add` 忽略文件码、`commit` 未解决冲突码、`am/apply` 失败码、`fetch/pull/push` 网络失败码、`rebase` 冲突码。
2. `log --all` 在空仓库（unborn、无 refs）下的输出与退出码；`log -- <不存在路径>` 的退出码。
3. `status --porcelain=v2`：（`1/2/u/?/!` 行）在冲突、rename、submodule 下的字段值。
4. `add -N`（intent-to-add）的 `status --porcelain` XY 字符；`add .` 与 `add -A` 对删除的差异。
5. `cat-file --batch-check` 单条 missing 时整体退出码；`--batch-all-objects` 的默认顺序。
6. `rev-parse` 空参数、unborn HEAD 下 `--abbrev-ref`、`--all` 输出顺序。
7. Windows 特有：`init` 输出路径分隔符/盘符大小写；大小写不敏感文件系统的 `mv/checkout`；CRLF 对 `hash-object` 的 oid 影响（`core.autocrlf`）。
8. 语言环境：`LC_ALL=C` 是否足以固定 git 消息（Git for Windows 的 locale 处理）。
9. 各命令 `--help`/未知选项的 usage 退出码是否都统一 129（git 内部有 `parse_options` 与手工 usage 两种路径）。
10. `merge` 冲突/拒绝时对外可观察退出码（源码有 1 与 2 两条路径）。

## 5. 引用 URL

### 5.1 官方命令文档（git-scm.com，本文矩阵的直接依据）

porcelain（37）：

- init：<https://git-scm.com/docs/git-init>
- add：<https://git-scm.com/docs/git-add>
- status：<https://git-scm.com/docs/git-status>
- commit：<https://git-scm.com/docs/git-commit>
- log：<https://git-scm.com/docs/git-log>
- diff：<https://git-scm.com/docs/git-diff>（`--exit-code`/`--quiet` 等选项文本见同页 DIFF OPTIONS 部分）
- branch：<https://git-scm.com/docs/git-branch>
- tag：<https://git-scm.com/docs/git-tag>
- checkout：<https://git-scm.com/docs/git-checkout>
- switch：<https://git-scm.com/docs/git-switch>
- merge：<https://git-scm.com/docs/git-merge>
- reset：<https://git-scm.com/docs/git-reset>
- restore：<https://git-scm.com/docs/git-restore>
- stash：<https://git-scm.com/docs/git-stash>
- remote：<https://git-scm.com/docs/git-remote>
- fetch：<https://git-scm.com/docs/git-fetch>
- pull：<https://git-scm.com/docs/git-pull>
- push：<https://git-scm.com/docs/git-push>
- clone：<https://git-scm.com/docs/git-clone>
- show：<https://git-scm.com/docs/git-show>
- blame：<https://git-scm.com/docs/git-blame>
- grep：<https://git-scm.com/docs/git-grep>
- ls-files：<https://git-scm.com/docs/git-ls-files>
- rm：<https://git-scm.com/docs/git-rm>
- mv：<https://git-scm.com/docs/git-mv>
- clean：<https://git-scm.com/docs/git-clean>
- archive：<https://git-scm.com/docs/git-archive>
- gc：<https://git-scm.com/docs/git-gc>
- reflog：<https://git-scm.com/docs/git-reflog>
- describe：<https://git-scm.com/docs/git-describe>
- cherry-pick：<https://git-scm.com/docs/git-cherry-pick>
- rebase：<https://git-scm.com/docs/git-rebase>
- bisect：<https://git-scm.com/docs/git-bisect>
- worktree：<https://git-scm.com/docs/git-worktree>
- apply：<https://git-scm.com/docs/git-apply>
- am：<https://git-scm.com/docs/git-am>
- format-patch：<https://git-scm.com/docs/git-format-patch>

plumbing（15）：

- hash-object：<https://git-scm.com/docs/git-hash-object>
- cat-file：<https://git-scm.com/docs/git-cat-file>
- rev-parse：<https://git-scm.com/docs/git-rev-parse>
- rev-list：<https://git-scm.com/docs/git-rev-list>
- ls-tree：<https://git-scm.com/docs/git-ls-tree>
- update-index：<https://git-scm.com/docs/git-update-index>
- write-tree：<https://git-scm.com/docs/git-write-tree>
- read-tree：<https://git-scm.com/docs/git-read-tree>
- commit-tree：<https://git-scm.com/docs/git-commit-tree>
- update-ref：<https://git-scm.com/docs/git-update-ref>
- symbolic-ref：<https://git-scm.com/docs/git-symbolic-ref>
- for-each-ref：<https://git-scm.com/docs/git-for-each-ref>
- verify-pack：<https://git-scm.com/docs/git-verify-pack>
- fetch-pack：<https://git-scm.com/docs/git-fetch-pack>
- send-pack：<https://git-scm.com/docs/git-send-pack>

辅助文档：

- 修订语法：<https://git-scm.com/docs/gitrevisions>
- 格式化占位符：<https://git-scm.com/docs/pretty-formats>（源：<https://raw.githubusercontent.com/git/git/master/Documentation/pretty-formats.adoc>）
- 命令行约定：<https://git-scm.com/docs/gitcli>
- 命令行汇总：<https://git-scm.com/docs/git>
- 钩子：<https://git-scm.com/docs/githooks>

### 5.2 源码 / 官方测试（精确输出行与退出码的直接证据）

- init 输出行与 `-q`：<https://raw.githubusercontent.com/git/git/master/builtin/init-db.c>（`Initialized empty Git repository in %s%s` / `Reinitialized existing Git repository in %s%s` / `if (!quiet)`）
- init 绝对路径与重初始化断言：<https://raw.githubusercontent.com/git/git/master/t/t0001-init.sh>（`Initialized empty Git repository in $(pwd)/init-path/.git/`；`Reinitialized existing`）
- hash-object 输出与 nongit：<https://raw.githubusercontent.com/git/git/master/builtin/hash-object.c>（`printf("%s\n", oid_to_hex(&oid))`；`setup_git_directory_gently`）
- hash-object 用法测试：<https://raw.githubusercontent.com/git/git/master/t/t1007-hash-object.sh>
- cat-file `-e` 退出码：<https://raw.githubusercontent.com/git/git/master/builtin/cat-file.c>（`ret = !odb_has_object(...)`）
- cat-file 用法/批处理测试：<https://raw.githubusercontent.com/git/git/master/t/t1006-cat-file.sh>
- rev-parse `--verify` 错误/`-q` 码：<https://raw.githubusercontent.com/git/git/master/builtin/rev-parse.c>（`die("Needed a single revision")`、`exit(1)`、`exit(128)`）
- rev-parse `--show-toplevel` 于 .git 内失败：<https://raw.githubusercontent.com/git/git/master/t/t1500-rev-parse.sh>
- rev-parse `--verify` 行为：<https://raw.githubusercontent.com/git/git/master/t/t1503-rev-parse-verify.sh>
- status 短格式分支行/`No commits yet`：<https://raw.githubusercontent.com/git/git/master/wt-status.c>（`"## "`、`No commits yet on `、`HEAD (no branch)`）
- status 测试：<https://raw.githubusercontent.com/git/git/master/t/t7508-status.sh>
- add 无参数退出 0：<https://raw.githubusercontent.com/git/git/master/builtin/add.c>（`Nothing specified, nothing added.` 后 `return 0`）
- add dry-run/忽略/pathspec 测试：<https://raw.githubusercontent.com/git/git/master/t/t3700-add.sh>
- commit 摘要格式：<https://raw.githubusercontent.com/git/git/master/sequencer.c>（`printf("[%s%s "`、`format:%h] %s`、`detached HEAD`、`Author: `/`Committer: ` 行）
- commit 统计行：<https://raw.githubusercontent.com/git/git/master/diff.c>（`print_stat_summary_inserts_deletes`、`file changed`/`insertion(+)`/`deletion(-)`）
- commit 空消息 abort 与不可提交 return 1：<https://raw.githubusercontent.com/git/git/master/builtin/commit.c>（`Aborting commit due to empty commit message.`；`dry_run_commit` 返回 `committable ? 0 : 1`）
- commit 无可提交测试：<https://raw.githubusercontent.com/git/git/master/t/t7501-commit-basic-functionality.sh>（`test_must_fail git commit ...`）
- log 默认 medium/oneline 格式：<https://raw.githubusercontent.com/git/git/master/Documentation/pretty-formats.adoc>
- log unborn HEAD die：<https://raw.githubusercontent.com/git/git/master/revision.c>（`die(_("your current branch '%s' does not have any commits yet"))`）
- 通用退出码：<https://raw.githubusercontent.com/git/git/master/usage.c>（`usage_builtin` → `exit(129)`、`die_builtin` → `exit(128)`）
- 引用操作退出码（symbolic-ref 0/1/128）：<https://raw.githubusercontent.com/git/git/master/Documentation/git-symbolic-ref.adoc>
- 文档级 EXIT STATUS：<https://raw.githubusercontent.com/git/git/master/Documentation/git-stash.adoc>、<https://raw.githubusercontent.com/git/git/master/Documentation/git-remote.adoc>
- grep 退出码测试：<https://raw.githubusercontent.com/git/git/master/t/t7810-grep.sh>（`test_expect_code 1 git grep ...`）
- ls-files `--error-unmatch` 返回 1：<https://raw.githubusercontent.com/git/git/master/Documentation/git-ls-files.adoc>
- diff `--exit-code`/`--quiet`：<https://raw.githubusercontent.com/git/git/master/Documentation/diff-options.adoc>
- merge/cherry-pick/rebase 冲突中间态与源码码：<https://raw.githubusercontent.com/git/git/master/builtin/merge.c>
- clone 目标非空 die 文本：<https://raw.githubusercontent.com/git/git/master/builtin/clone.c>
- checkout 覆盖本地改动错误：<https://raw.githubusercontent.com/git/git/master/unpack-trees.c>
- branch 未合并删除 / tag 重名 / describe 无 tag：<https://raw.githubusercontent.com/git/git/master/builtin/branch.c>、<https://raw.githubusercontent.com/git/git/master/builtin/tag.c>、<https://raw.githubusercontent.com/git/git/master/builtin/describe.c>
- bisect 125 约定：<https://raw.githubusercontent.com/git/git/master/Documentation/git-bisect.adoc>

### 5.3 本文引用的仓库内文档

- 本仓库 `ai/kb/git-research/01-internals.md`：对象/索引/引用/pack 格式（commit 对象字段顺序、tree 排序等）。
- `ai/kb/git-research/02-source.md`：git 源码分层与数据流（§11.4 亦列出命令文档清单）。
- `ai/kb/git-research/04-minimal-impl.md`：本机 git 2.45.2.windows.1 实测（§1.1 P0 语义、§4.5 退出码契约、§4.6 oracle 方法、§4.7 测试向量）。

## 6. 一句话总结

**git 命令的“语义”是三层合同——退出码（0/1/128/129 + 少数专用码）、机器可解析输出（porcelain/format/batch/oid 行）、以及边界状态机（unborn/detached/bare/冲突/锁）**；矩阵把 52 条命令（porcelain 37 + plumbing 15）按“最小闭环（P0）→ 构造与切换（P1）→ 历史编辑与维护（P2）→ 传输与分析（P3）”分层，P0 八命令给出 129 条可测断言，后续实现（04）应先满足这些断言再用真实 git 作 oracle（04 §4.6）。
