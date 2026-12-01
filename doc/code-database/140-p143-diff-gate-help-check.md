# 140 — P143：diff 门禁固化 + help 一致性检查

> **轮次**：P143（goal 第 38 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**纯工程化门禁轮**——把 P140–P142 只存在于实现轮临时目录的「旧/新 exe 逐命令差分」固化为入库脚本 [diff.ps1](../../ai/code-package/validation/diff.ps1)，并把「help 数据表 ↔ 分派链」的一致性校验固化为 [help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py)。**不改 `src/`、不改构建脚本、不新增 vcs 能力**；smoke **617 → 619**（+2 条门禁断言）。
> **依据**：P142 的下一轮建议 [139 §6](139-p142-help-data-diff.md)（diff.ps1 固化最高优先；help 与分派无一致性校验）；P141 的工程化遗留 [138 §7 #6](138-p141-work-worker.md)（差分固化、`sources.ps1`、单测）；P133 `roundtrip.ps1` 的 skip 契约先例 [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1)（`roundtrip=skipped reason=git not found`、exit 0）。
> **口径**：§1 的基线是 **2026-12-01 18:13 P142 集成后代码**的只读实测（build 46 源、`vcs help` 81 行、33 条业务子命令 + help、smoke 617 条 `Check`、tools_check 16 个检查器、capability 35 条）；§2 的接口/矩阵/输出行是 P143 实现轮落盘的 [diff.ps1](../../ai/code-package/validation/diff.ps1) 头注释与函数体契约；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

---

## 0. 结论摘要

1. **P143 = 把「每轮临时写的旧/新差分」升级成常设门禁**：新增 [diff.ps1](../../ai/code-package/validation/diff.ps1)（PowerShell 5.1、ASCII 正文、单文件矩阵、无外部夹具），一次调用对同一 VCS 命令矩阵用 `-Old`/`-New` 两个 `code_cli.exe` 各跑一遍并逐步骤比对。
2. **差分接口**：`-Old`（旧 exe，**省略即 skip**）、`-New`（默认 `$PSScriptRoot\code_cli.exe`）、`-WorkRoot`（临时根目录，C 盘紧张时指到 E:）、`-WithGit`（追加 import-git 成功链路，可选）、`-Keep`、`-TimeoutSec`（默认 120）、`-MaxReport`（默认 40）、`-ShowSteps`（逐步骤打印）。
3. **矩阵 = 7 个沙箱仓库（G1–G7，脚本头按 6 个语义组描述）、覆盖全部 33 个子命令**：objects/index/refs/tags/branches/history/status；merge/cherry-pick/rebase；冲突 continue/abort + diff3；pack/gc/refs；remote/push/fetch/clone；export-git/read-tree/import-git；非仓库/init 幂等/空仓库查询。核心矩阵 **224 步**（文档轮自测：P141/P142 两个隔离 exe，`diff=ok steps=224`；共享位置由 Lead 复跑）；`-WithGit` 打开时 **226 步**（+2）。
4. **判定是 4 字段字节级**：每步比较**退出码、stdout 原始字节 SHA-256、stderr 原始字节 SHA-256、步骤后整个运行目录的状态哈希**（相对路径 + 文件长度 + 文件字节 SHA-256，覆盖 `.code/`、`.git/`、工作区）；文本相同但落盘状态不同也会失败。
5. **skip 语义明确**：旧 exe 是构建产物、不在 git 里（`git show HEAD^:<exe>` 不可得），所以 `-Old` 事实必填；省略或文件缺失 → `diff_skipped_detail: ...` + `diff=skipped reason=no old exe`，**exit 0**。核心矩阵不依赖 git，缺 `git.exe` 不会 skip。
6. **help 一致性检查器**：解析 [code_vcs.cpp](../../src/code/code_vcs.cpp) `Ccode_vcs::run()` 的 `cmd == "..."` 分派（33 子命令 + `help`）与 [code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) 的 81 行 help 表（「恰好 2 个前导空格后的首个 token」为命令名），**双向集合校验 + 别名折叠（`-h`/`--help`/`/?`）+ 重复 dispatch/不可解析源码报错**（help 侧同一命令多行是允许的）；成功输出 `help_consistency=ok commands=34`（33 + help）。
7. **接入零注册改动**：[help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py) 按 tools_check 的 `*_check.py` 动态发现自动入列（[tools_check.py:216](../../ai/code-package/tools/tools_check.py)），检查器 **16 → 17**；smoke 既有断言 `tools check list` 里的 `checkers=16` 由实现轮改为 17（**改既有断言，不是新增**）。
8. **smoke +2 = 619**：新增 `Check 'help consistency'`（跑检查器，exit 0）与 `Check 'diff gate script exists'`（diff.ps1 存在，且 PowerShell AST `ParseInput` 错误数 = 0）；build 源列表不变（仍 46 源）。
9. **零行为漂移**：不改 `src/`、不改 [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、不覆盖共享 `code_cli.exe`、不 git；`vcs help` 81 行与全部 vcs 输出/退出码继续由 P140–P142 的冻结断言 + 新 diff.ps1 双重看守。
10. **限制（先写）**：diff 依赖旧 exe（跨机器/CI 需自备基线，缺基线只能 skip）；矩阵代表性非穷尽（无并发/崩溃窗口/Linux 运行）；help 解析基于源码文本模式（重构 dispatch/缩进会误报）；smoke 的 `checkers=17` 与动态发现耦合。P144 建议见 §6。

---

## 1. 背景

### 1.1 P142 之后的规模（只读基线，2026-12-01 18:13）

| 面 | P142 集成后现状 | 证据 |
| --- | --- | --- |
| 源/构建 | [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 各 **46 源**（P142 新增 `code_vcs_help.cpp` 为第 46 源） | [build.ps1:18-65](../../ai/code-package/validation/build.ps1) 源列表实测 |
| help | help 表 **81 行**（`code_vcs_help_lines[]`，`code_vcs_help_count` 由 `sizeof` 得出）；`vcs help` 输出 **81 行** | [code_vcs_help.cpp:10-94](../../src/code/code_vcs_help.cpp)；共享 `code_cli.exe vcs help` 实测 |
| 分派 | `run()` **33 条业务子命令 + help 四别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:81-114](../../src/code/code_vcs.cpp) |
| 命令名集合 | 分派 33 + help = **34**；help 表去重后 **34**，当前恰好一一对应 | 本文只读解析（§4.2） |
| smoke | **617 条 `Check`** | [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 全文计数 |
| 工具门禁 | tools_check 动态发现 **16 个检查器** | `python ai\code-package\tools\tools_check.py --list` 实测 |
| capability | **35 条**（35 supported / 0 partial / 0 planned），`vcs-object-store` note 已追加到 `; P142 help data/diff gate` | [capability.json:248](../../ai/code-package/validation/capability.json) |
| 文档 | `01`–`139`（[README.md](README.md) 计数） | [README.md:2](README.md) |

### 1.2 缺口一：差分脚本散落临时目录，每轮重写

P140–P142 的「旧/新 exe 命令级差分」都只存在于实现轮的临时目录，仓库里没有任何一份可复跑的门禁：

| 轮次 | 临时脚本（实现轮） | 大小 | 结果 |
| --- | --- | --- | --- |
| P137 | `E:\github\iwant_tmp\p137\diff.ps1` | 16,580 B | 139 命令步 0 差异 |
| P138 | `E:\github\iwant_tmp\p138\diff.ps1` | 24,055 B | `steps=147 diffs=0` |
| P139 | `E:\github\iwant_tmp\p139\diff.ps1` | 22,676 B | `steps=163 / diffs=0 / help_checks=3 / help_diffs=0` |
| P140 | `E:\github\iwant_tmp\p140\diff\p140_diff.ps1` | 23,410 B | **`command steps=203 / state checks=19 / checks passed=222 / failed=0`** |
| P141 | `E:\github\iwant_tmp\p141\diff\p141_diff.ps1` | 29,066 B | **`command steps=277 / state checks=20 / checks passed=297 / failed=0`** |
| P142 | 计划固化 `ai/code-package/validation/diff.ps1`，**未按期落盘**（[139 §5](139-p142-help-data-diff.md) 如实记录） | — | 本轮补 |

仓库根还留有两次半成品残迹（**0 字节**）：`diff.ps1`（15:41）与 `p140_diff.ps1`（16:40）。后果是：每轮重新写脚本、口径（比不比状态、归不归一化路径、skip 算什么）每轮靠人记，无法在 CI/他人机器上复跑；P141 [138 §7 #6](138-p141-work-worker.md) 已把「把差分固化为入库脚本并纳入门禁」列为工程化项。

### 1.3 缺口二：help 与分派是两份数据（且静态门禁不覆盖 VCS 命令面）

P142 把 `cmd_help` 的 81 行 `printf` 迁成数据表后，help 文本从「命令层代码」变成「另一份数据」，于是 VCS 有了两份真值：

- **分派真值**：[code_vcs.cpp](../../src/code/code_vcs.cpp) `Ccode_vcs::run()` 的 33 条 `cmd == "..."` 分支（+ help 别名）；
- **help 真值**：[code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) 的 81 行表；其中命令介绍行（恰好 2 个前导空格）去重后是 34 个命令名。

P142 后没有任何检查保证两者一致：新增子命令忘写 help、help 写了但分派没有、命令改名只改一处，都只能靠人眼或 smoke 的零散文本 match 发现（smoke 对 `vcs help` 只断言行数/关键字级别）。P142 文档 §5 已如实记下「命令帮助与命令实现仍是两份数据（表 + 分派），未做一致性校验脚本」。

`tools_check` 的 16 个检查器覆盖 capability / doc_links / help_text / lang_profile / opt_* / sql_* / tree_* / action_diff 等静态一致性，**不覆盖 VCS 命令面**；旧/新差分又不在 smoke 里（smoke 是行为 smoke，且旧 exe 是构建产物）。P143 选择「不改 `src/` 的纯工程化轮」把这两块补成常设门禁。

### 1.4 本轮范围与非目标

| 做（P143 写域/实现域） | 不做（P144+） |
| --- | --- |
| 新增 [diff.ps1](../../ai/code-package/validation/diff.ps1)：7 组矩阵、224 步、4 字段判定、skip/失败语义 | 改 `src/` 任何业务代码（本轮零行为改动） |
| 新增 [help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py)：help↔分派双向校验 | 新增 vcs 子命令/新 help 文本 |
| smoke +2 断言（617→619）；既有 `tools check list` 的 `checkers=16` → 17 | 改 [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（仍 46 源） |
| `AGENTS.md` 门禁清单补 `diff.ps1` 与 `tools_check`（实现轮改） | 覆盖共享 `code_cli.exe` / 执行 git |
| 本文、capability note、README 索引与计数 | 把 diff 矩阵放进 smoke/tools_check（依赖旧 exe，见 §5） |

---

## 2. 设计

### 2.1 文件布局

| 文件 | 状态 | 职责 |
| --- | --- | --- |
| [ai/code-package/validation/diff.ps1](../../ai/code-package/validation/diff.ps1) | **新增** | 旧/新 `code_cli.exe` 差分门禁：单文件矩阵 + 4 字段/步骤比对 + skip 语义 |
| [ai/code-package/tools/help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py) | **新增** | help 表 ↔ 分派链双向一致性检查器；被 tools_check 动态发现 |
| [ai/code-package/validation/smoke.ps1](../../ai/code-package/validation/smoke.ps1) | 修改（实现轮） | +2 断言（619）；既有 `tools check list` 的 `checkers=16` → 17 |
| [AGENTS.md](../../AGENTS.md) §5 | 修改（实现轮） | 门禁清单补 `diff.ps1`/`tools_check`/`help_consistency_check` 三行，smoke 注释改 619、标题 P0–P143 |
| [capability.json](../../ai/code-package/validation/capability.json) / [README.md](README.md) / 本文 | 文档轮 | note 追加 + 索引/计数 + 记录 |

### 2.2 diff.ps1 接口

| 参数 | 类型 | 默认 | 语义 |
| --- | --- | --- | --- |
| `-Old` | path | `''` | 旧 `code_cli.exe`；**省略或非文件 → skip**（exit 0），日志见 §2.5 |
| `-New` | path | `$PSScriptRoot\code_cli.exe` | 新 `code_cli.exe`；缺失/不可启动 → fail（exit 1） |
| `-WorkRoot` | dir | `%TEMP%` | 临时根目录；实际建 `<WorkRoot>\iwant_diff_gate_<guid8>\run`；C 盘紧张时传 `E:\github\iwant_tmp\p143` |
| `-WithGit` | switch | 关 | 追加 `import-git` 成功链路（需 `git.exe`，矩阵其余部分不依赖 git） |
| `-Keep` | switch | 关 | 保留临时目录并打印 `diff_work root=<dir> kept=1`（调试） |
| `-TimeoutSec` | int | `120` | 单步子进程超时（秒） |
| `-MaxReport` | int | `40` | 最多打印的 mismatch 行数；超出打印 `diff_mismatch_more=<K>` |
| `-ShowSteps` | switch | 关 | 逐步骤打印 `diff_step ...`（含 exit/state/out/err 摘要） |

- 隔离：运行目录在 `<WorkRoot 或 %TEMP%>\iwant_diff_gate_<guid8>` 下，结束删除（`-Keep` 除外）；**iwant 工作区只读两个 exe，从不写入**。
- 确定性：`VCS_AUTHOR_NAME=diffgate` / `VCS_AUTHOR_EMAIL=diffgate@example.com` / `VCS_AUTHOR_DATE=1700000000 +0800` 固定；矩阵不依赖当前时间或 git；old/new 两半在**同一绝对路径**上先清理再重跑，避免路径差异污染输出。

### 2.3 差分矩阵（7 个沙箱仓库 G1–G7，覆盖全部 33 个子命令）

> 矩阵**不是**一个平铺的命令列表：它依次在 `repo1`–`repo7` 七个沙箱仓库里跑命令序列；脚本头注释按 6 个语义组描述（G3 冲突专项是 G2 的冲突细分），实际落地为 7 个 repo。

| # | 组 | 覆盖点（脚本内代表步骤） | 判定面 |
| --- | --- | --- | --- |
| 1 | objects/index/refs/tags/branches/history/status | `init`、`help`/`-h`/空参数（错误面）、`hash-object`（含 `-w`/缺失文件）、`cat-file -t/-p`、`rev-parse`（HEAD/分支/refs/非法）、`status`（默认/`--short`/`--porcelain`）、`add`、`write-tree`、`commit -m`（含空）、`log`、`diff`（含 `--cached`）、`rev-list`（含 `--max-count`）、`branch`、`tag`、`checkout`、`ls-files`（含 `--stage`）、`reflog` | 输出行 + `.code` 对象/index/refs 字节 |
| 2 | merge/cherry-pick/rebase | fast-forward、三方合并、`--ff-only`/`--no-ff`、冲突后 `--continue`/`--abort`、`cherry-pick --no-commit`、rebase replay | 冲突标记/index stage/refs 状态 |
| 3 | 冲突专项（含 diff3） | merge、cherry-pick、rebase 的冲突 + `--continue`/`--abort`；`VCS_MERGE_CONFLICT_STYLE=diff3` 变体 | 标记文本 + index stage + 状态文件 |
| 4 | pack/gc/refs | `pack`/`unpack`/`verify`/`gc`/`repack`/`pack-refs`/`read-tree`，含 `--prune`/`--dry-run`/`--pack` 形式 | `.code/objects.pack`/`packed-refs` 字节 |
| 5 | remote/push/fetch/clone | `remote add/remove/list`、`push`（plain/`--all`/`--tags`/`--force-with-lease`）、`fetch`（`--tags`/`--prune`）、`clone`（ok/非空/缺失）、clone 侧观察 | 远端 `.code` 字节 + 跟踪 refs |
| 6 | git bridge | `export-git`（plain/`--packed-refs`/`--worktree`）、`read-tree --index`、`import-git` 错误路径；`-WithGit` + git.exe 时追加 `import-git` 成功链路（先 `git repack -a -d`） | `.git` 字节/映射 |
| 7 | misc | 非仓库报错、`init`/`init --bare` 幂等、空仓库查询（`branch`/`tag`/`rev-list`/`remote`/`gc --dry-run`/`repack --dry-run`） | 错误文本 + 退出码 + 状态不变 |

- **覆盖口径**：`src/code/code_vcs.cpp run()` 的 33 条子命令 + help/`-h`/空参数错误面全部出现在矩阵中；`vcs help` 的 81 行输出也作为步骤参与 stdout 逐字节比较。
- **步数**：核心矩阵 **224 步**（文档轮自测 `diff_run side=old steps=224` / `side=new steps=224` / `diff=ok steps=224`，约 56 s）；`-WithGit` 且 git 可用时 **226 步**（多 `import-git` 成功/`--dry-run` 两步），git 缺失时打印 `diff_note reason=git not found phase=import-git` 并跳过这两步。
- **身份/时间固定**：`VCS_AUTHOR_*` 三件套 + `VCS_MERGE_CONFLICT_STYLE` 在脚本内保存/恢复，避免外部环境泄漏。

### 2.4 判定规则（为什么是 4 字段）

每步收集 5 个可比较量、按 5 个字段报差异：

| 字段 | 来源 | 含义 |
| --- | --- | --- |
| `exit` | 子进程退出码 | 语义面：成功/失败路径一致 |
| `timeout` | 是否超时 | 超时也是行为差异 |
| `stdout` | stdout **原始字节 SHA-256**（另有长度） | 输出面逐字节一致 |
| `stderr` | stderr **原始字节 SHA-256**（另有长度） | 错误文本逐字节一致 |
| `state` | 步骤后整个运行目录的 **SHA-256 状态哈希**：排序后的相对路径 + 文件长度 + 文件字节 SHA-256（[diff.ps1](../../ai/code-package/validation/diff.ps1) `Get-TreeHash`） | 副作用面：文本相同但 `.code/`、`.git/`、工作区落盘不同也算失败 |

- 两半都跑完后 `Compare-Traces` 对齐步骤索引比较；`diffs` = 字段级 mismatch 总数，`steps` = 旧 exe 侧步数。
- 失败明细：`diff_mismatch step=<i> label="vcs <args>" field=<exit|timeout|stdout|stderr|state> old=<...> new=<...>`；stdout/stderr 差异附短哈希/长度/截断文本；`-MaxReport` 控制条数，超出 `diff_mismatch_more=<K>`。
- 判定：`diffs=0` → `diff=ok steps=N`、exit 0；否则 `diff=fail steps=N diffs=M`、exit 1。
- 口径说明（写在脚本头注释里）：门禁证明的是「新构建对给定旧构建**行为等价**」，不是「构建正确」；`-Old` 必须传已知良好版本。

### 2.5 skip 与失败语义

| 场景 | stdout | exit |
| --- | --- | --- |
| 未传 `-Old` | `diff_skipped_detail: -Old is required (the old binary is a build artifact, not in git)` + `diff=skipped reason=no old exe` | **0** |
| `-Old` 路径非文件 | `diff_skipped_detail: old exe not found: <path>` + `diff=skipped reason=no old exe` | **0** |
| `-New` 缺失 | `diff_error: new exe not found: <path>` + `diff=fail steps=0 diffs=0` | 1 |
| exe 不可启动 / 场景 0 步 / 步骤数不一致 | `diff_error: <detail>`（步骤数不一致时先报 `step count differs old=<n> new=<m>`）+ `diff=fail ...` | 1 |
| 单步超时 | `diff_mismatch ... field=timeout ...` + `diff=fail steps=N diffs=M` | 1 |
| 核心矩阵 + 缺 git（未 `-WithGit`） | 不 skip、不 note：核心矩阵无 git 依赖 | 正常 |
| `-WithGit` + 缺 git.exe | `diff_note reason=git not found phase=import-git`，跳过 2 步，其余照常比较 | 正常 |

- skip 只用于「旧 exe 不可得」这一种环境性缺失，且 **exit 0**（与 `roundtrip.ps1` 的 `roundtrip=skipped reason=git not found` 同风格），避免把构建产物缺失误判成回归。
- 失败一律 exit 1，stderr 不参与汇总行（诊断信息在 stdout），便于 `10th` 类脚本直接匹配 `diff=ok`/`diff=fail`。
- 输入回显：通过旧 exe 校验后先打印 `diff_input old=<path> new=<path>`，再打印每半的 `diff_run side=<old|new> steps=<N>`（比较前即可看出两半步数是否一致）。

### 2.6 help_consistency_check.py 解析规则

| 面 | 解析对象 | 规则 |
| --- | --- | --- |
| 分派侧 | [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp) `Ccode_vcs::run()` 函数体 | 在 `run()` 大括号体内逐行匹配 `\bcmd\s*==\s*"([^"]*)"`（扫描忽略 `//` 行注释）；别名 token（`-h`/`--help`/`/?`，以 `-` 或 `/` 开头）归到同一分支前面的规范名，**不要求独立 help 行、也不计入 commands** |
| help 侧 | [src/code/code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) `code_vcs_help_lines[]` | 取每行第一个字符串字面量并解码 C 转义；`^  (\S+)`（**恰好 2 个前导空格**后首个 token）为命令名；表在 `};` 结束；更深缩进续行、`usage:code_vcs ...`、`subcommands:` 不计 |
| 双向校验 | 两个集合 | 分派 ⊆ help（缺 help 行 → `missing`）且 help ⊆ 分派（有 help 行无分派 → `extra`）；同一命令多行 help 是允许的（如 `cat-file -t`/`-p`），**重复 dispatch 分支 / 分支以别名开头 / 源码不可解析**都算错误 |
| 成功 | — | `help_consistency=ok commands=34`，exit 0（`commands` = 去重后的分派子命令数，别名不计） |
| 失败 | — | 逐条 `help_consistency_error: <detail>`（如 `missing in help: 'x' is dispatched by run() but has no help row` / `no dispatch for help row: 'x' appears in help but run() has no branch` / `duplicate dispatch branch for 'x'`），末行 `help_consistency=fail commands=<n> missing=<M> extra=<K>`，exit 1 |

- 为什么用源码文本而不是编译/运行：本轮不改 `src/`、不引入构建依赖，静态解析两份源文件就能在任意机器上跑；代价是解析对写法敏感（§5）。
- 为什么是 34：33 条业务子命令 + `help` = 34；help 表 81 行中 **51 行**以「恰好两个空格」开头（命令行），按首 token 去重后正好是 34 个命令名（**17 行**是同一命令的第二种用法，如 `init --bare`/`cat-file -p`/`push --all`），其余 30 行是 `usage:`/`subcommands:` 与更深缩进说明续行。

### 2.7 tools_check 接入（动态发现，零注册改动）

- [tools_check.py:216](../../ai/code-package/tools/tools_check.py) 的 `discover_checkers()` 扫描 `tools` 目录下所有 `*_check.py`（按文件名排序）自动入列；[help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py) 命中该模式，**不需要改 tools_check.py 的 `EXTRA_CHECKERS`/`CHECKER_OPTIONS`**。
- 数量变化：**16 → 17**（本机 `--list` 实测 16；P143 落地后应为 17，以实际输出为准）。
- 与 smoke 的耦合：smoke 既有断言 `tools check list`（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)）硬编码 `tools_check_list=ok checkers=16`，实现轮把它改为 **17**——这是**修改既有断言**以反映新增检查器，不计入 +2。
- 只读边界：help checker 只读两份源码文本、无副作用，符合 tools_check 的「read-only gate」契约；`tools_check=ok checkers=17 failed=0`。

### 2.8 smoke +2 断言（617 → 619）

| 标签 | 判定 | 说明 |
| --- | --- | --- |
| `help consistency` | 运行 `python ai\code-package\tools\help_consistency_check.py`；`$LASTEXITCODE -eq 0` 且输出匹配 `help_consistency=ok commands=\d+` | 把 help↔分派一致性并入行为 smoke，失败时可从输出定位 missing/extra |
| `diff gate script exists` | [diff.ps1](../../ai/code-package/validation/diff.ps1) 存在，且 `[System.Management.Automation.Language.Parser]::ParseInput` 解析错误数 = 0 | 只验证脚本可用性；**不跑 7 组矩阵**（依赖旧 exe、分钟级耗时） |

- 计数：617 + 2 = **619**（`code-cli: pass=619 fail=0`）；build 源列表不变（46 源）。
- 为什么 smoke 不跑差分矩阵：差分需要「旧 exe + 448 次子进程（224 步 × 2 半）」，属于发布前门禁而非每 smoke 门禁；矩阵由维护者在有旧 exe 的机器上跑（§3）。

### 2.9 不变式（冻结面）

- **不改 `src/`**：无业务代码改动、无新命令、无 help 文本改动；`vcs help` 仍 81 行。
- **不改构建**：build/build_gen 仍 46 源；不覆盖共享 `code_cli.exe`（实现轮用隔离 exe 自测）。
- **help 数据表仍是 help 唯一真值、分派仍是命令唯一真值**；一致性由检查器断言，而不是把两份数据合并。
- **capability 条目 35 不变**（只追加 `vcs-object-store` note）。
- **临时目录只在 `-WorkRoot`/`%TEMP%` 下建唯一子目录并在退出路径清理**（`-Keep` 除外；删除前有安全路径断言）。

---

## 3. 使用示例

### 3.1 常规差分（旧 exe = P142 构建，新 exe = P143 构建）

```powershell
# C 盘紧张时把差分运行区放到 E:；默认是 %TEMP%
powershell -NoProfile -ExecutionPolicy Bypass -File ai\code-package\validation\diff.ps1 `
  -Old ai\code-package\validation\code_cli_p142.exe `
  -New ai\code-package\validation\code_cli.exe `
  -WorkRoot E:\github\iwant_tmp\p143\gate

# 输出（节选）
# diff_input old=...\code_cli_p142.exe new=...\code_cli.exe
# diff_run side=old steps=<N>
# diff_run side=new steps=<N>
# diff=ok steps=224            ← exit 0（文档轮自测值）
```

### 3.2 缺旧 exe：skip（exit 0）

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ai\code-package\validation\diff.ps1
# diff_skipped_detail: -Old is required (the old binary is a build artifact, not in git)
# diff=skipped reason=no old exe      ← exit 0
```

### 3.3 带 git 的扩展矩阵（import-git 成功链路）

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ai\code-package\validation\diff.ps1 `
  -Old ai\code-package\validation\code_cli_p142.exe `
  -New ai\code-package\validation\code_cli.exe `
  -WorkRoot E:\github\iwant_tmp\p143\gate -WithGit
# 缺 git.exe 时：diff_note reason=git not found phase=import-git（2 步跳过，其余照常）
```

### 3.4 调试：逐步输出 + 保留现场 + 限流报告

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ai\code-package\validation\diff.ps1 `
  -Old <old exe> -New <new exe> -WorkRoot E:\github\iwant_tmp\p143\gate `
  -ShowSteps -Keep -MaxReport 10
# 失败样例：
# diff_mismatch step=41 label="vcs push origin master" field=stdout old=... new=...
# diff_mismatch_more=3
# diff=fail steps=<N> diffs=<M>      ← exit 1
# diff_work root=E:\github\iwant_tmp\p143\gate\iwant_diff_gate_xxxxxxxx kept=1
```

### 3.5 help 一致性检查

```powershell
python ai\code-package\tools\help_consistency_check.py
# help_consistency=ok commands=34     ← exit 0
```

坏例（示意，不修改源码）：把 help 表中某条命令介绍行删掉，或给 `run()` 新增一个分支但不补 help，会得到：

```text
help_consistency_error: missing in help: export-git
help_consistency=fail commands=33 missing=1 extra=0
```

### 3.6 门禁组合（发布前）

```powershell
powershell -File ai\code-package\validation\build.ps1          # 46 源 0/0
powershell -File ai\code-package\validation\smoke.ps1          # code-cli: pass=619 fail=0
python ai\code-package\tools\tools_check.py                    # tools_check=ok checkers=17
python ai\code-package\tools\capability_check.py               # capability=ok total=35 ...
powershell -File ai\code-package\validation\diff.ps1 -Old <old exe>   # diff=ok steps=<N>
```

---

## 4. 验证

### 4.1 官方门禁（Lead 在共享位置回填）

<!-- LEAD: P143 共享位置复跑（2026-12-01，Lead 回填）：
- build.ps1 / build_gen.ps1：46 源，0 error / 0 warning
- smoke.ps1：code-cli: pass=619 fail=0
- diff.ps1（-Old=code_cli_p142.exe，-New=P143 code_cli.exe，-WorkRoot E:）：diff=ok steps=<N>（文档轮以 p141/p142 自测得 steps=224；共享位置复跑值待回填）
- python ai\code-package\tools\help_consistency_check.py：help_consistency=ok commands=34
- python ai\code-package\tools\tools_check.py：tools_check=ok checkers=17 failed=0 skipped=<K>
- python ai\code-package\tools\capability_check.py：capability=ok total=35 supported=35 partial=0 planned=0
- python ai\code-package\tools\doc_links_check.py：doc_links=ok files=<F> links=<L>
-->

### 4.2 文档轮只读实测（2026-12-01，本文写域内）

- **规模/门禁基线**：build.ps1/build_gen.ps1 源列表各 **46** 项；`code_vcs_help.cpp` 表 **81** 行且 `vcs help` 输出 **81** 行；`code_vcs.cpp run()` **33** 条业务子命令 + help 四别名；help 表按「两个前导空格」去重后 **34** 个命令名，与分派一一对应。
- **smoke**：P143 前 **617** 条 `Check`，P143 后实测 **619** 条（+2；实现轮 `code-cli: pass=619 fail=0`，共享位置由 Lead 复跑）；`tools_check --list` 实测 **16 → 17**（新增 `help_consistency_check`）。
- **tools_check（全量）**：`tools_check=ok checkers=17 failed=0 skipped=0`（2026-12-01 18:42 文档轮实测）。
- **help_consistency_check.py**：`help_consistency=ok commands=34`（exit 0，2026-12-01 18:30 实测）。
- **capability**：改前 `capability=ok total=35 supported=35 partial=0 planned=0`；改后同一结果（只追加 note，条目数不变）。
- **README**：索引新增 `140` 行、文档计数 `01`–`139` → `01`–`140`。
- **doc_links**：`doc_links=ok files=145 links=3594`（本文与 help checker 落盘后实测，0 broken）。
- **diff.ps1 自测（本文档轮实测）**：用两个隔离 exe（`code_cli_p141.exe` 作 `-Old`、`code_cli_p142.exe` 作 `-New`）在 `E:\github\iwant_tmp\doc143\gate2` 跑最终 1,023 行版本（2026-12-01 18:40，约 56 s）：`diff_run side=old steps=224` / `diff_run side=new steps=224` / **`diff=ok steps=224`**（exit 0，0 diffs）；共享位置 `-Old code_cli_p142.exe -New P143 code_cli.exe` 由 Lead 回填（§4.1）。
- **diff.ps1 负控（实现轮）**：把 P142 二进制里 `missing subcommand (try: help)` 与 help 行 `print this help` 各打一处文本补丁后跑同一矩阵 → **`diff=fail steps=224 diffs=3`**（exit 1；step 2 `vcs help` stdout、step 3 `vcs -h` stdout、step 4 `vcs (no subcommand)` stderr 各一处），证明门禁不是空跑。`-WithGit` 同 exe 自测 `diff=ok steps=226`（约 55 s）。
- **help_consistency_check.py 自测（实现轮 5 项）**：正常源 `commands=34`/命令行 51/表行 81；删 `log` 的 help 行 → `missing=['log']`；加伪造 help 行 → `extra=['bogus-cmd']`；加伪造 dispatch → `commands=35` 且 `missing=['bogus']`；别名 `-h`/`--help`//`/?` 解析正确。

### 4.3 待 Lead 回填清单

1. 共享位置 `build.ps1`/`build_gen.ps1`（46 源 0/0）、`smoke.ps1`（`pass=619 fail=0`）。
2. `diff.ps1 -Old code_cli_p142.exe -New code_cli.exe` 的 `diff=ok steps=N`（文档轮以 p141/p142 自测得 224）与耗时；`-WithGit` 版本（若本机有 git）。
3. `help_consistency_check.py`、`tools_check.py`（checkers=17）、`capability_check.py`、`doc_links_check.py` 的最终输出。
4. `AGENTS.md` §5 门禁清单补 `diff.ps1`/`tools_check` 两行后的口径复查；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p143`）由 Lead/用户决定。

---

## 5. 限制（如实，按落盘脚本核对）

1. **diff 依赖旧 exe**：`code_cli*.exe` 是构建产物、不在 git（`git show HEAD^:<exe>` 不可得），所以 `-Old` 事实上必填；缺基线只能 `diff=skipped`（exit 0），门禁强度降级。跨机器/CI 必须自备旧 exe（P142 快照或旧 tag 构建）。
2. **矩阵非穷尽**：覆盖全部 33 个子命令 + 代表性参数 + 错误面，但不是参数组合全集；不含并发、崩溃窗口、Linux 运行、真实网络；`-WithGit` 的 import-git 成功链路需要真实 `git.exe`（否则只跑确定性错误路径，`roundtrip.ps1` 覆盖 export→git→import 链）。
3. **判定依赖确定性**：固定 `VCS_AUTHOR_*` 三件套与同一绝对路径；若 exe 引入时间戳、随机 guid、用户配置等非确定输出，会误报；状态哈希只覆盖运行目录内容，不含注册表/环境变量/文件时间戳。
4. **help 解析基于源码文本模式**：依赖 `cmd == "..."` 写法与 help 表的「两个前导空格」缩进；重构 dispatch 风格、help 行缩进或字符串拼接方式会误报/漏报；不校验帮助文字质量、i18n、行数，也不检查 `code_v3_help_text.sql` 的 10 主题 help 数据通道（另一套数据，见 §6）。
5. **smoke 硬编码 `checkers=17`**：tools_check 是动态发现，但 smoke 的 `tools check list` 断言写死数量；以后再加 `*_check.py` 需同步 smoke（P143 已从 16 改 17）。
6. **diff.ps1 未进 smoke/tools_check 的日常执行**：smoke 只断言脚本存在且 AST 可解析；7 组矩阵（224 步 × 2 半 = 448 次子进程、分钟级）由维护者/Lead 手动跑，尚未接 CI。
7. **平台与语言**：diff.ps1 为 PowerShell 5.1/ASCII 正文、Windows 实测；help 检查器 Python 3.8+ 标准库、跨平台；Linux 分支本轮不运行（只保证不改坏）。
8. **不改 `src/` 的代价**：help 与输出字节仍靠 P142 的冻结 + 差分看守；本轮不新增 help 文本、不增强 vcs 能力，检查器只保「两份数据一致」，不保「help 写得对」。

---

## 6. P144 建议

1. **git index stat 回写（连续性最高）**：DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，降低大仓库 O(工作区) 扫描；注意 `.code/index` 字节会变，差分口径与 smoke 需同步更新。
2. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现，扩展现有 `find_index_repo`。
3. **SHA-1 全链路**：评估原生 sha1 仓库的 loose/pack 读写，或至少 sha1 仓库的 `clone/fetch/push`，避免 `import-git`/`export-git` 全量翻译。
4. **构建/门禁收口**：抽 `sources.ps1` 消除 `build.ps1`/`build_gen.ps1` 双份 46 源；把 `diff.ps1 -WithGit` 纳入发布前脚本；把 smoke 的 `tools check list` 改为从 `tools_check --list` 解析 `checkers=N`，消除硬编码。
5. **help 一致性扩展**：把检查器扩到 code CLI 的数据 help（`help_text.kdb` 10 主题）与 [code_v3_help_text.sql](code_v3_help_text.sql) 双源一致性；`vcs help` 行数/字节也纳入检查器。
6. **差分矩阵扩容**：`-Fast`/`-Full` 两档、错误文本清单、环境变量组合，以及把 `export-git`+`git fsck` 纳入 `-WithGit` 的 oracle 比对。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P143**（把 P140–P142 的旧/新差分固化为 [diff.ps1](../../ai/code-package/validation/diff.ps1) + help↔分派一致性检查器 [help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py)；纯工程化，不改 `src/`；smoke **617→619**；build **46 源不变**） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p143（是否推送由 Lead/用户决定） -->` |
| 新增（实现轮） | [ai/code-package/validation/diff.ps1](../../ai/code-package/validation/diff.ps1)（1,023 行 PowerShell，7 沙箱仓库 224 步）；[ai/code-package/tools/help_consistency_check.py](../../ai/code-package/tools/help_consistency_check.py)（241 行 Python，双向 34 命令检查器） |
| 修改（实现轮） | [smoke.ps1](../../ai/code-package/validation/smoke.ps1)：+2 断言（619）、既有 `tools check list` 的 `checkers=16`→17；[AGENTS.md](../../AGENTS.md) §5 门禁清单补 `diff.ps1`/`tools_check`/`help_consistency_check` 三行 |
| 修改（文档轮） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P143 diff gate/help check`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 `01`–`140`；新增本文 |
| 门禁目标 | `<!-- LEAD: 回填实测 -->` build 46 源 0/0；smoke 619/619；diff `diff=ok steps=224`（自测值，共享位置复跑）；help_consistency `commands=34`；tools_check `checkers=17`；capability 35/35/0/0；doc_links 0 broken |
| 证据 | 实现轮差分/help 探针 `E:\github\iwant_tmp\p143`（`debug_diff.ps1`、`help_selftest.py`/`.ps1`、`rename.ps1` 等）；本文档轮自测 `E:\github\iwant_tmp\doc143\gate2`（`diff=ok steps=224`） |
