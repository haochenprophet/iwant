# 130 P133：push --force-with-lease（refs/remotes 期望值闸门）+ roundtrip.ps1（.code → git → .code round-trip）

> **轮次**：P133 = P132（[129-p132-fetch-prune-packed-objects.md](129-p132-fetch-prune-packed-objects.md)）之后的续轮，
> **实现已落盘**：commit `9f23396b`、tag `code-package-p133`（2026-12-01）。
> P132 已让 fetch/clone 直读远端 packed 对象、fetch `--prune` 双删 tracking ref（[code_vcs_remote.cpp:33-54](../../src/code/code_vcs_remote.cpp)），
> 但 push 的保护仍只有「non-fast-forward 拒绝」：**没有任何覆盖机制**——amend/rebase/squash 后的历史重写无法推回远端，
> 而裸 `--force`（无条件覆盖）是 P118 起就明确不做的危险项（[115 §5](115-p118-remote-push-fetch.md)）。
> P133 补的是**安全覆盖**：只有当「远端仍是我 fetch 下来的那个值」时才允许覆盖。
> **本轮交付**：① `push <remote> <branch> --force-with-lease`（期望值 = 本地 `refs/remotes/<name>/<branch>`，
> 远端旧值 = P130 的 loose+packed 统一读，两者**连同存在性**匹配才允许非 ff 更新，否则
> `vcs_error: failed to push some refs (stale info)` 拒绝；**仅单分支**，不与 `--all`/`--tags` 组合）；
> ② round-trip 固化脚本 [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1)：单链路
> **`.code`（2 commit + annotated tag）→ `export-git --worktree` → git `fsck`/`status`/`repack` → `import-git` → `.code`**，
> 逐对象/逐 ref 对拍，输出 `roundtrip=ok steps=7`（实测 `objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2`）；
> git 缺失时 `roundtrip=skipped reason=git not found`（exit 0，不失败）。
> **输出契约**：P0–P132 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、help 既有行、动作表/枚举、
> build 39 源、capability 条目数 **全部不变**；本轮只做**加法**（1 个新选项 + 3 条 help 行 + 1 个可选脚本）
> 与 3 处**新失败面**（stale info、组合误用、未知/重复选项）。`smoke` **610 + 3 = 613**
> （3 条断言已由 Lead 落盘到 [smoke.ps1](../../ai/code-package/validation/smoke.ps1)，见 §2.7/§4.2）。
> **写域**：本文只改本文件；[capability.json](../../ai/code-package/validation/capability.json) 在 P133 实现轮已追加
> `vcs-object-store` note `; P133 force-with-lease/roundtrip`（条目数 **35 不变**，本轮不再触碰）。
> `src/code/code_vcs_remote.*`、`src/code/code_vcs.cpp`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1)、
> [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) 均已由实现轮落盘，本文只读核对；
> **不执行任何 git 写操作**（本轮实测只在 `%TEMP%` 隔离目录跑 `code_cli.exe` 与项目脚本）。
> **口径**：本文是 **P133 实现后终稿**（设计契约 → 落盘结果核对）。§1/§2 行号基于 commit `9f23396b`
> 落盘代码实测：`code_vcs_remote.h` **141** 行、`code_vcs_remote.cpp` **1,635** 行、`code_vcs_refs.h` **114** 行、
> `code_vcs_refs.cpp` **1,212** 行、`code_vcs.cpp` **1,536** 行、`code_vcs.h` **364** 行；
> `vcs help` **79** 行（`code_cli.exe` 2026-12-01 13:48:28 实测）、smoke **613** 断言（1,907 行）、
> build **39 源**（73 行）、capability **35/35/0/0**、[roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) **547** 行；
> 门禁中由 Lead 回填的实测值与未被本轮复测的项用 `<!-- LEAD: ... -->` 标出（§4/§7）。
> **两处与 brief 的口径差（以代码为准）**：① `vcs help` 实测 **79** 行（brief 记 77；force-with-lease 是 **3 行**说明块，
> 76 + 3 = 79）；② git 缺失时脚本实际输出 **`roundtrip=skipped reason=git not found`**（brief 记 `roundtrip_git=skipped`），
> 两者都是「跳过且 exit 0」，但文本以实现为准。另：129 文档记的 `vcs help` 74 行与 P132 末实测 76 行不符，
> P132 落盘已加 fetch 续行，本文按实测 76 → 79 记录。

---

## 0. 结论摘要

1. **缺口是「安全覆盖」不是「覆盖」**：P118 起单分支 push 只做 ancestor guard
   （[code_vcs_remote.cpp:1459-1468](../../src/code/code_vcs_remote.cpp)），non-ff 一律
   `vcs_error: non-fast-forward` exit 1；P133 前 `--force`/`--force-with-lease` 解析层都不认。
   P133 只补 lease，**不补裸 `--force`**：amend/rebase 后的分支现在可以「看准了再覆盖」。
2. **lease 语义一句话**：期望值 `E` = 本地 `refs/remotes/<remote>/<branch>`（fetch 写入的 tracking ref，
   经 `Ccode_vcs_refs::read_ref_value` 的 P130 合并读）；远端实际值 `A` = 远端 `refs/heads/<branch>`
   （`code_vcs_read_repo_ref` 统一读，loose+packed）。`E` 与 `A` **连同存在性完全相等**才允许非 ff 更新；
   任一不匹配 = **stale 拒绝**：`vcs_error: failed to push some refs (stale info)` exit 1，
   **不复制对象、不写远端 ref**（[remote.cpp:1437-1458](../../src/code/code_vcs_remote.cpp)）。
3. **为什么不用裸 `--force`**：`--force` 让「覆盖」变成无条件——一次手滑就抹掉别人的提交；lease 把覆盖绑定到
   「我看到的远端值」：只要远端在我 fetch 之后有人推过，`E != A`，命令直接失败，要求先 fetch 再决策。
   这是「默认安全、显式覆盖」的最小增量，也符合 P118 起「不做危险面」的既有冻结口径。
4. **判定表（§2.3）**：`E==A` → 允许；`E`/`A` 双 none → 允许（新建分支）；`E!=A`、`E=none & A`、`E & A=none`
   三种 → stale 拒绝。**检查发生在对象复制与远端写之前**，所以 stale 是零副作用失败。
5. **语法（§2.2）**：`vcs push <remote> <branch> --force-with-lease`，选项只能出现在 branch **之后**
   （`args[3..]` 循环解析，重复/未知选项 exit 1）；**仅单分支形式**，`--all`/`--tags` 不接受该选项
   （报 `unknown option` + `--force-with-lease is supported for one branch only` + usage）；
   不支持 git 的 `--force-with-lease=<ref>:<expect>`、`--force-if-includes`、选项前置形式。
6. **实现前现状（P132 末实测，§1.2）**：non-ff push → exit 1 `vcs_error: non-fast-forward`；
   `push origin master --force-with-lease` / `--force` → exit 1 usage；fetch 后 tracking 已指向远端 tip
   仍无覆盖路径。**实现后（§1.3 实测）**：stale/lease/组合误用行为与本文契约一致，non-ff 无选项行为逐字节不变。
7. **round-trip 现状与交付**：P132 的「对象/refs/文件三方一致 + 可选 git 对拍」此前只是一次性手工核对
   （[129 §4.4](129-p132-fetch-prune-packed-objects.md) 第 5 条「本步骤由 Lead 执行」）。
   P133 交付 [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1)：**`.code → git → .code` 内容地址闭环**
   （7 个 stage：source / export / fsck / status / pack / import / compare），实测
   `roundtrip=ok steps=7`，compare 阶段 `objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2`。
   **远端/packed/lease 的 R1–R10 十用例矩阵没有实现**，列为「未来可扩展」（§2.6、§5 #10、§6）。
8. **输出面**：成功汇总行逐字节不变（单分支 `vcs_push=ok remote=... branch=... from=... to=... objects=...`）；
   **没有新增成功行**（lease 只改变失败判定，不改变成功文本）；新增失败面
   `vcs_error: failed to push some refs (stale info)`（stale）、
   `unknown option: --force-with-lease` + `--force-with-lease is supported for one branch only`（组合）、
   `unknown option: <arg>`（未知/重复选项）、`invalid remote-tracking ref: <ref>`（tracking 名非法）。
   `vcs help` **76 → 79**（push 段新增 3 行 force-with-lease 说明块，源码 [:222-228](../../src/code/code_vcs.cpp)）。
9. **门禁（§4.1）**：build **0 error / 0 warning（39 源）**、smoke **613/613**（+3 断言）、
   roundtrip **ok steps=7**、self-test **24/24**、capability **35/35/0/0**、action_diff **ok**
   （`actions=20 enum_bits=20 table_words=20`）、无新子命令/动作表/`.cpp`。
10. **限制（§5）**：无裸 `--force`、无 `--force-if-includes`、lease 仅单分支（无逐 ref expect 变体）、
    期望值依赖 fetch 更新（push 成功**不**更新 `refs/remotes`，连续 lease 之间要 fetch）、
    **无跨进程 CAS 锁**（检查→更新之间仍有窗口；`update_ref_atomic` 不比对旧值，
    [refs.cpp:761-837](../../src/code/code_vcs_refs.cpp)、[remote.h:104-105](../../src/code/code_vcs_remote.h) 原话
    "read-compare-write … not a CAS"）。
11. **roundtrip.ps1 的边界**：它验证的是 **export/import 内容地址闭环**（`.code ↔ git pack`），
    不是远端 fetch/push/prefetch 矩阵；依赖真实 git（import-git 只读 git pack），
    git 缺失 = `roundtrip=skipped` exit 0（门禁上「跳过不算通过」，§5 #10）。
12. **规模（落盘实测）**：remote.h 129 → **141**、remote.cpp 1,568 → **1,635**、code_vcs.cpp 1,533 → **1,536**（help +3）、
    code_vcs.h 353 → **364**（契约注释）、refs/pack 不变、smoke 1,875 → **1,907** 行（610 → 613 断言）、
    roundtrip.ps1 **新增 547 行**、build 39 源、capability 35 条。

---

## 1. 背景

### 1.1 P133 落盘后的能力边界：读侧透明、写侧补上「安全覆盖」

2026-12-01 P133 末基线（行号为本文实测，基于 commit `9f23396b`）：

| 能力 | 现有实现 | 位置 |
| --- | --- | --- |
| refs 合并读（loose 优先 → packed 回退） | `code_vcs_read_repo_ref` / `code_vcs_list_repo_refs` | [refs.h:41-44](../../src/code/code_vcs_refs.h)、[refs.cpp:416-466](../../src/code/code_vcs_refs.cpp) |
| ref 原子写 | `update_ref_atomic`：`<path>.lock` 独占创建 + reflog 先追加 + `rename` 替换；**不比对旧值** | [refs.h:90-91](../../src/code/code_vcs_refs.h)、[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp) |
| ref 删除 | `delete_ref`（loose + packed + reflog/空目录清理） | [refs.h:101](../../src/code/code_vcs_refs.h)、[refs.cpp:1023-1097](../../src/code/code_vcs_refs.cpp) |
| 远端 ref 读 | P130 起远端旧值也走统一合并读 | [remote.cpp:1436](../../src/code/code_vcs_remote.cpp) |
| 远端对象传输 | fetch/clone 枚举 loose ∪ VSPK index 并逐对象直读；push 只写 loose、不动远端 pack | [remote.cpp:33-54](../../src/code/code_vcs_remote.cpp) |
| push 单分支保护（默认） | ancestor guard：远端旧值不是新提交祖先 → non-ff 拒绝 | [remote.cpp:1459-1468](../../src/code/code_vcs_remote.cpp) |
| **push 安全覆盖（P133）** | `--force-with-lease`：tracking 期望值 vs 远端旧值，全等才跳过 non-ff guard | [remote.cpp:1437-1458](../../src/code/code_vcs_remote.cpp)、[remote.h:94-105](../../src/code/code_vcs_remote.h) |
| push 多 ref 保护 | 逐 ref 检查：分支 non-ff 拒绝、tag 不可变；不接受 lease | [remote.cpp:1330-1400](../../src/code/code_vcs_remote.cpp) |
| refs/objects 传输 | 本地路径协议；对象内容地址重哈希 | [remote.cpp:9-63](../../src/code/code_vcs_remote.cpp) |
| round-trip 验证 | `roundtrip.ps1`：`.code → export-git → git repack → import-git → .code` 逐对象/逐 ref 对拍 | [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) |

一句话：**读侧（远端 refs / packed 对象）早已透明；P133 把写侧的「只拒绝」补成了「默认拒绝 + lease 看准后允许」**。

### 1.2 实现前现状（P132 末实测）：non-ff 只有拒绝，lease/force 选项根本不存在

**测试环境**：2026-12-01（Asia/Shanghai），Windows；P132 末 `ai/code-package/validation/code_cli.exe`
（构建时间 2026-12-01 13:28:28）；夹具在 `%TEMP%\p133_ev_743e3b32\{A,B,C}`，**不触碰工作区、不执行 git**。
A 为普通仓、B 为 bare 远端、C 为 clone。关键命令与输出（原样摘录）：

```text
# A：init + c1 + 推 B（首推）
vcs_push=ok remote=origin branch=master from=none to=ae6688ad…dcfc9 objects=3        exit 0
# C：clone B 后 commit c2；A 又 commit c3 并 fast-forward 推到 B（B=c3）
# C 把 c2 推回 B（c3 不含 c2 → 非快进）：
vcs_error: non-fast-forward                                                           exit 1
# C 先 fetch 拿到 tracking（refs/remotes/origin/master=c3），再尝试各种覆盖写法：
vcs_fetch=ok remote=origin refs=1 objects=3 tags=0 pruned=0                           exit 0
vcs rev-parse refs/remotes/origin/master  -> 139d6a95…d27525（=远端 c3，期望值已就绪）
push origin master --force-with-lease -> vcs_error: usage: push <remote> <branch> | push <remote> --all | push <remote> --tags   exit 1
push origin master --force            -> vcs_error: usage: push <remote> <branch> | push <remote> --all | push <remote> --tags   exit 1
push origin --all --force-with-lease  -> vcs_error: unknown option: --force-with-lease + usage                                 exit 1
```

**结论（历史背景）**：① non-ff 的拒绝面正确且稳定；② 覆盖选项在解析层不存在；
③ 即使 `refs/remotes/origin/master` 已经是远端当前值，也没有任何命令能吃这个期望值。
这就是 P133 补上的洞；实现后行为见 §1.3。

### 1.3 P133 落盘后实测：lease 行为、失败文本、help 与 roundtrip

**测试环境**：2026-12-01；P133 `code_cli.exe`（2026-12-01 13:48:28）；夹具同款 `%TEMP%` 隔离。
A（master）与 B（bare）建立 c1；clone 出 C 后 **C 必须先 `vcs remote add origin <B>`**（clone 不复制 remote 配置），
C 提交 c2 推 B；A 在 c1 上再提交 c3（与 c2 分叉）后：

```text
# 不带选项：non-ff 拒绝（P118 冻结面不变）
vcs_error: non-fast-forward                                                           exit 1
# A 的 tracking 仍停 c1、远端已是 c2：lease stale 拒绝（P133 新失败面）
vcs_error: failed to push some refs (stale info)                                      exit 1
# A fetch（tracking=c2）后 lease 覆盖成功：成功行仍是既有单分支格式
vcs_push=ok remote=origin branch=master from=22b03d25…d8a17 to=8543ec2f…8f2c2 objects=3   exit 0
# 组合/未知选项（解析层拒绝，零远端写）
push origin --all --force-with-lease:
  vcs_error: unknown option: --force-with-lease
  vcs_error: --force-with-lease is supported for one branch only
  vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags      exit 1
push origin master --force:
  vcs_error: unknown option: --force
  vcs_error: usage: ...                                                               exit 1
push origin --force-with-lease master:
  vcs_error: usage: ...（选项必须后置）                                                exit 1
push origin master --force-with-lease --force-with-lease:
  vcs_error: unknown option: --force-with-lease（重复） + usage                         exit 1
# 新建分支（tracking none + 远端 none）：lease 允许创建
vcs_push=ok remote=origin branch=newb from=none to=<oid> objects=0                    exit 0
```

**roundtrip.ps1 实测**（本轮直接运行项目脚本，git 2.45.2 存在）：

```text
roundtrip_step=ok stage=source
roundtrip_step=ok stage=export head=3c946d56…54ed
roundtrip_step=ok stage=fsck
roundtrip_step=ok stage=status
roundtrip_step=ok stage=pack packs=1
roundtrip_step=ok stage=import objects=9
roundtrip_step=ok stage=compare objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2
roundtrip=ok steps=7                                                                  exit 0
```

git 缺失模拟（清空 PATH 后运行）：`roundtrip=skipped reason=git not found`，**exit 0**（不失败）。
注意：brief 记的 `roundtrip_git=skipped` 与实现不符，**以代码/实测为准**。

### 1.4 round-trip 从一次性手工到可复跑脚本

P132 的验证矩阵（S1–S13 与 §4.4 三方一致）是在实现轮由人工/临时命令跑过的，
[129 §4.4](129-p132-fetch-prune-packed-objects.md) 第 5 条原话是「本步骤由 Lead 执行」；
[128 §6 #1](128-p131-ref-delete.md)、[129 §6 #1](129-p132-fetch-prune-packed-objects.md) 连续两轮建议固化。
P133 落盘的 [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) 选择了**内容地址闭环**这一条最强对拍链路：

```text
.code（2 commit + 1 annotated tag）→ export-git --worktree → 真实 git（fsck/status/repack）
                                   → import-git → 新 .code，与源 .code 逐对象/逐 ref/HEAD 对比
```

它不是「远端 fetch/push 矩阵」（那部分 R1–R10 蓝图未实现，§2.6「未来可扩展」），但覆盖了
P126/P127/P128 三套 git 互转代码的端到端正确性：只要 export 或 import 的任何一处字节/oid/ref 映射走样，
脚本就会在 compare 阶段失败。git 只是链路中间件（`import-git` 读 git pack），不是可选 oracle，
所以 git 缺失时脚本**整体跳过**而不是只跳一段。

### 1.5 git 语义参照（本轮的对照基准，git 2.45.2）

| git 行为 | 语义 | 本项目对应 |
| --- | --- | --- |
| `git push` non-ff | 默认拒绝，要求先 fetch/merge | P118 起既有（不变） |
| `git push --force` | 无条件覆盖远端 | **不做**（P133 仍不做；危险面冻结） |
| `git push --force-with-lease` | 仅当 remote-tracking ref 的值 = 远端当前值才覆盖；否则 `stale info` 拒绝 | **P133 单分支实现**；stale 文本 `vcs_error: failed to push some refs (stale info)` |
| `--force-with-lease=<ref>:<expect>` | 逐 ref 指定期望值（可指定空/不存在） | 不做（P134 顺延，§6） |
| `--force-if-includes` | 要求远端 tip 已出现在本地 reflog「已见过」集合（更强 lease） | 不做（P134 顺延） |
| `git push` 成功后 | 更新对应 remote-tracking ref | **本项目不更新**（push 从 P118 起不写 `refs/remotes`），所以连续 lease 之间必须 fetch（§5 #4） |

与 git 的差异（如实）：本引擎远端是**本地路径协议**（无网络/认证/协议协商）；选项**后置**于 branch；
没有 remote-tracking 自动刷新；lease 检查与 ref 写不是跨进程原子（§5 #5）。

### 1.6 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **新增行为** | `push <remote> <branch> --force-with-lease`（单分支）；expected 取本地 `refs/remotes/*`、actual 取远端统一读，匹配才允许 non-ff；stale 拒绝；3 条 smoke 断言；`roundtrip.ps1`（`.code→git→.code` 7 stage 对拍） |
| **不变（冻结）** | 不带选项的单分支 push 输出/退出码/判定逐字节不变；`--all`/`--tags` 全部行为不变；对象传输（push 只写 loose、不动远端 pack）；refs/对象存储格式；fetch/clone/prune；help 既有行；动作表/枚举；build 39 源；capability 条目数 |
| **不做** | 裸 `--force`、`--force-if-includes`、`--force-with-lease=<ref>:<expect>`、选项前置形式、`--all`/`--tags` 组合、`push --delete`/远端 ref 删除、`--dry-run`、网络 transport/auth、跨进程 CAS、push 后自动更新 tracking ref、roundtrip 的 R1–R10 远端/packed 矩阵 |

---

## 2. 实现设计（`9f23396b` 落盘核对）

### 2.1 改动面（P132 末基线 → P133 落盘实测）

| 文件 | P132 末 | P133 落盘（实测） | 角色 |
| --- | --- | --- | --- |
| [code_vcs_remote.h](../../src/code/code_vcs_remote.h) | 129 | **141**（P133 契约注释：lease 语义/期望值来源/stale 文本/`not a CAS`；`missing behavior` 更正） | 契约注释 |
| [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) | 1,568 | **1,635**（P133 顶部注释 + 选项解析 + lease 读取/比较 + 错误面） | 命令/传输 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | 1,533 | **1,536**（`push` help 段 +3 行；3 处 usage 文本加 `[--force-with-lease]`；无新子命令/分发不变） | 帮助/用法 |
| [code_vcs.h](../../src/code/code_vcs.h) | 353 | **364**（契约注释补充，无新命令/动作） | 契约注释 |
| [code_vcs_refs.h/.cpp](../../src/code/code_vcs_refs.h) | 114 / 1,212 | **不变**（复用 `read_ref_value` / `update_ref_atomic`，不改 refs 层） | refs 层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | 610 断言（1,875 行） | **613 断言（1,907 行）**（+3，`$vcsRepo22`，§2.7） | 门禁（Lead 写域） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 39 源（73 行） | **39 源不变**（不新增 `.cpp`） | 编译门禁 |
| [capability.json](../../ai/code-package/validation/capability.json) | 35 条 | **35 条**（note 追加 `; P133 force-with-lease/roundtrip`，实现轮已落盘） | 能力矩阵 |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) | 不存在 | **新增 547 行**（7 stage 的 `.code→git→.code` 对拍） | 独立门禁 |

### 2.2 CLI 语法与解析规则（落盘实现）

```text
vcs push <remote> <branch>                         现状：fast-forward only（逐字节不变）
vcs push <remote> <branch> --force-with-lease      P133：lease 匹配时允许 non-ff
vcs push <remote> --all                            不变（不接受 --force-with-lease）
vcs push <remote> --tags                           不变（不接受 --force-with-lease）
```

**解析实现**（[remote.cpp:1241-1289](../../src/code/code_vcs_remote.cpp)）：先校验 `args[1]` remote、
`args[2]` 是 branch 或 `--all`/`--tags`；单分支形态下从 `args[3]` 起**循环**只接受 `--force-with-lease`
（重复出现按未知选项处理），其他一律 `unknown option` + usage。

| 输入形态 | 实际结果（§1.3 实测） |
| --- | --- |
| `args.size()==3` | 单分支（现状，无 lease） |
| `args.size()==4` 且 `args[3]=="--force-with-lease"` | 单分支 + lease |
| 单分支且 `args[3..]` 出现其他选项 | `vcs_error: unknown option: <arg>` + usage，exit 1 |
| 单分支且 `--force-with-lease` 重复 | `vcs_error: unknown option: --force-with-lease` + usage，exit 1 |
| `args[2]=="--all"`/`"--tags"` 且 `args.size()!=3` | `unknown option: <args[3]>`；若该选项是 `--force-with-lease`，再补一行 `--force-with-lease is supported for one branch only`，最后 usage，exit 1 |
| `push origin --force-with-lease master` | `args[2]` 以 `-` 开头 → usage，exit 1（选项必须后置） |
| 其他（`args.size()<3`、remote 以 `-` 开头等） | usage + exit 1 |

**为什么选项后置**：本引擎所有带选项的命令都把选项放在必选参数之后
（`fetch <remote> [--tags] [--prune]`、`merge <branch> [--ff-only]`、`branch -d|-D <name>`），
`push` 的必选参数是 `<remote> <branch>`，所以 lease 只能跟在 branch 之后；这与 git 的
`git push [--force-with-lease] <remote>` 位置相反，文档与 help 必须写清（§5 #3）。

### 2.3 lease 语义：两个值的来源与判定表

**两个值（都在比较前读取，缺一不可）**：

| 值 | 名字 | 读取方式 | 来源 |
| --- | --- | --- | --- |
| 期望值 `E` | `lease_oid` | `this->refs->read_ref_value(tracking_ref, ...)`（P130 合读：loose 优先 → packed 回退） | **本地** `.code` 的 `refs/remotes/<name>/<branch>`（fetch 写入；clone 不复制 remote 配置/tracking） |
| 远端实际值 `A` | `old_oid` | `code_vcs_read_repo_ref(remote_code, "refs/heads/<branch>", ...)` | **远端** `.code` 的 branch；与 non-ff guard **同一个读**（P130 统一 loose+packed） |

实现还会先校验 tracking ref 名（`code_vcs_is_valid_ref_name`），非法时
`vcs_error: invalid remote-tracking ref: <ref>`（[remote.cpp:1447-1451](../../src/code/code_vcs_remote.cpp)）。
两个读都走 P130 共享合并读，所以「远端旧值在 packed-refs」「tracking 在 packed-refs」都被同一口径覆盖
（[refs.h:28-44](../../src/code/code_vcs_refs.h)）。

**判定表**（`found` 参与比较，不只看 oid；[remote.cpp:1441-1458](../../src/code/code_vcs_remote.cpp)）：

| 期望 `E` | 远端 `A` | 判定 | 动作 |
| --- | --- | --- | --- |
| found，且 `E == A` | found | **匹配** | 允许：跳过 ancestor guard，进入对象复制 + ref 更新（ff 或非 ff 都更新） |
| none | none | **匹配（双 none）** | 允许：等价于「新建远端分支」（现状 `from=none`） |
| found，`E != A` | found | **stale** | `vcs_error: failed to push some refs (stale info)` + exit 1 |
| none | found | **stale** | 同上（fetch 之后远端新建了同名分支/从未 fetch） |
| found | none | **stale** | 同上（远端分支被删除/改名） |

**检查时机**：读取远端旧值之后、**对象复制之前**、远端 ref 写之前（§2.4 第 5 步）。
所以 stale 是「零副作用」失败：不复制对象、不写远端 ref、不动远端 HEAD；重跑前先 fetch 即可收敛。
**即使 `old == new`（无操作）也先判 stale**——lease 的语义是「我看到的就是远端当前值」，不是「值相同就放行」。

**不带该选项时**：完全走 P118/P130 路径（含 ancestor guard），输出/退出码逐字节不变。

### 2.4 push 执行顺序（单分支，含 lease 分支；落盘实现）

| 步 | 动作 | 现状/改动 | 依据 |
| --- | --- | --- | --- |
| 1 | 解析 `<remote> <branch> [--force-with-lease]` | **改**（§2.2） | [remote.cpp:1241-1289](../../src/code/code_vcs_remote.cpp) |
| 2 | `find_repo()`；remote 名/路径校验；定位远端 `.code`；缺失路径自动 `init --bare` | 不变 | [:1290-1324](../../src/code/code_vcs_remote.cpp) |
| 3 | 本地分支存在性 + `resolve_rev` → `new_oid` | 不变 | [:1427-1433](../../src/code/code_vcs_remote.cpp) |
| 4 | 读远端旧值 `old_oid`（`code_vcs_read_repo_ref(remote_code, ref_name)`，统一读） | 不变 | [:1434-1436](../../src/code/code_vcs_remote.cpp) |
| 5 | **lease 检查（仅带选项时）**：校验 tracking ref 名 → `read_ref_value` 读本地期望值 → 与 `old_oid` 比较（含存在性）；stale → `failed to push some refs (stale info)` exit 1 | **新增** | [:1437-1458](../../src/code/code_vcs_remote.cpp) |
| 6 | **ancestor guard（仅不带选项时）**：`old_found && old != new` 且 old 不是 new 祖先 → `non-fast-forward` exit 1 | **改**（加 `!force_with_lease` 条件） | [:1459-1468](../../src/code/code_vcs_remote.cpp) |
| 7 | `collect_object` 收集可达对象 + `copy_into` 复制（远端已有跳过、缺的写 loose） | 不变 | [:1469-1470](../../src/code/code_vcs_remote.cpp) |
| 8 | `read_ident` + `update_ref_atomic(ref, new, old, ident, "push <branch>")`；`old == new` 时跳过更新（`old` 仅用于 reflog 行） | 不变 | [:1471-1477](../../src/code/code_vcs_remote.cpp)；[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp) |
| 9 | 远端 unborn 时把 HEAD 指向该分支 | 不变 | [:1478-1482](../../src/code/code_vcs_remote.cpp) |
| 10 | 汇总行 `vcs_push=ok remote=... branch=... from=... to=... objects=...` | 不变（逐字节） | [:1483-1485](../../src/code/code_vcs_remote.cpp) |

**关键不变式**：第 5 步失败时第 7/8 步都未执行；第 6 步只在无选项的默认路径生效。
实现注释（[remote.cpp:1437-1440](../../src/code/code_vcs_remote.cpp)、[remote.h:104-105](../../src/code/code_vcs_remote.h)）明确：
这是 **read-compare-write，不是 CAS**——ref lock 只串行化 rename。

### 2.5 输出与错误面契约（落盘实现）

**成功输出（逐字节不变，不新增行）**：

```text
vcs_push=ok remote=<name> branch=<branch> from=<old-oid|none> to=<new-oid> objects=<copied>
```

**理由**：P118 起单分支成功行就是契约，smoke 与下游脚本可继续匹配；lease 只改变「能不能推」，
不改变「推成功长什么样」。可审计性由 ① help 的 3 行说明、② stale 失败文本、③ roundtrip 矩阵提供。

**新增失败面（stderr，exit 1，均解析/检查期，零远端写）**：

```text
vcs_error: failed to push some refs (stale info)                       （lease 不匹配）
vcs_error: unknown option: --force-with-lease                         （--all/--tags 组合的第一行）
vcs_error: --force-with-lease is supported for one branch only        （--all/--tags 组合的第二行）
vcs_error: unknown option: <arg>                                      （单分支未知/重复选项）
vcs_error: invalid remote-tracking ref: <ref>                         （tracking 名非法；正常不触发）
vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags
```

**help 变更（落盘实测 79 行，brief 记 77，以代码为准）**：`push` 段在既有 2 行后新增 3 行说明块
（源码 [code_vcs.cpp:222-228](../../src/code/code_vcs.cpp)）：

```text
  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD
                          a missing remote path is initialized with init --bare first
  push <remote> <branch> --force-with-lease  force update only when the remote old value
                          equals refs/remotes/<remote>/<branch> (no tracking ref = none);
                          otherwise "vcs_error: failed to push some refs (stale info)" exit 1
  push <remote> --all     push every local branch; a non-fast-forward ref is refused and the run fails
  push <remote> --tags    push every refs/tags/* ref (lightweight and annotated tags)
```

**契约注释**：[code_vcs_remote.h:94-105](../../src/code/code_vcs_remote.h) 记录 P133 语义与
`read-compare-write … not a CAS`；`missing behavior`（[:106-112](../../src/code/code_vcs_remote.h)）已更新为
"no plain --force, no lease variant with an explicit expected oid" 等，不再声称没有 force-with-lease。

### 2.6 roundtrip.ps1 契约（已落盘，实际实现）

> 位置：[ai/code-package/validation/roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1)（**547 行**，ASCII 正文，PowerShell 5.1）。
> 本文 §1.3 已实测运行：`roundtrip=ok steps=7`。

**目的**：把 P127/P128/P126 的 `.code ↔ git` 互转做成**内容地址闭环**的可复跑对拍：只要 export 或 import
的任何一处字节/oid/ref 映射走样，compare 阶段必然失败。它与「远端 fetch/push 矩阵」是两条不同的验证线，
后者（R1–R10 蓝图）**未实现**，列在下方「未来可扩展」。

**调用与隔离**：

```text
powershell -File ai/code-package/validation/roundtrip.ps1 [-Exe <code_cli.exe>]
  默认 -Exe = <script dir>\code_cli.exe；唯一参数（没有 -Keep/-SkipGit）
  工作目录 = %TEMP%\roundtrip_<guid>\{source, export, run}
  环境：保存/恢复 VCS_AUTHOR_*、GIT_CONFIG_GLOBAL/SYSTEM/NOSYSTEM、GIT_TERMINAL_PROMPT；
        固定 VCS_AUTHOR_DATE=1700000000 +0800；git 全局/系统配置指向空的临时文件
  结束（含失败）时 Remove-Item 整个 %TEMP% 目录；不写工作区、不对 iwant 仓库执行 git 命令
```

**链路（7 个 stage，[roundtrip.ps1:330-525](../../ai/code-package/validation/roundtrip.ps1)）**：

| stage | 动作 | 断言 |
| --- | --- | --- |
| **source** | `vcs init` → 2 次 commit（`a.txt`、`sub/b.txt`）→ `vcs tag v1 -m ...`（annotated tag） | `vcs_rev_list=ok commits=2`；`vcs_tag_line v1` 存在 |
| **export** | `vcs export-git <dir> --worktree` | `vcs_export_git=ok objects=N refs=N head=<40hex> index=1 worktree=1`；`.git/HEAD` 存在；`sub/b.txt` 已物化 |
| **fsck** | 真实 git：`git -C <export> fsck --strict` | exit 0（可选 git 的**强校验**） |
| **status** | `git -C <export> status --porcelain` | 输出为空（导出工作区与 index 完全一致） |
| **pack** | `git -C <export> repack -a -d` | 至少 1 个 `.idx`（import-git 只读 git pack，这是必要桥接） |
| **import** | 在 neutral cwd 执行 `vcs import-git <export>` | `vcs_import_git=ok objects=9 trees=3 commits=2 tags=1 refs=2 map=<export>/.code/import.map`；`objects>=1`；map 路径必须落在 `<export>/.code/import.map` |
| **compare** | 源 `.code` vs 导入 `.code` 五重对拍 | ① 对象 oid 集合**逐一相等**（SHA-256 内容地址）；② blob 字节逐一相等；③ tree/commit/tag 规范化后相等（tree entry oid、commit tree/parent oid、tag object oid 抹掉）；④ refs 名集合映射后相等（`refs/imported/<b>`→`refs/heads/<b>`、`refs/imported/tags/<t>`→`refs/tags/<t>`，兼容 ref `refs/heads/imported/<b>` 不参与比对）；⑤ HEAD 分支映射相等（imported/HEAD）；另外要求 commits≥2、tags≥1 |

**输出契约（实测）**：

```text
roundtrip_step=ok stage=source
roundtrip_step=ok stage=export head=3c946d56…54ed
roundtrip_step=ok stage=fsck
roundtrip_step=ok stage=status
roundtrip_step=ok stage=pack packs=1
roundtrip_step=ok stage=import objects=9
roundtrip_step=ok stage=compare objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2
roundtrip=ok steps=7                                               exit 0

# 失败（任一 stage 内断言 throw）：
stderr: roundtrip_error: <detail>
stdout: roundtrip=fail stage=<stage>                                exit 1
        （setup 阶段失败也输出 stage=setup；code_cli.exe 不存在同样走这条路）

# git 缺失：
roundtrip=skipped reason=git not found                              exit 0
```

**判定规则**：
1. `Get-Command git` 在脚本最前面探测；**缺失即跳过**（`roundtrip=skipped`，exit 0），不安装/不下载/不重试；
   `import-git` 本身依赖 git pack，所以这里的 git 是链路中间件而不是可选 oracle。
2. 每个 stage 失败即中止（异常 → `roundtrip_error:` + `roundtrip=fail stage=<name>`，exit 1），
   `finally` 仍清理临时目录并恢复环境变量；没有 `-Keep` 现场保留开关。
3. 对象内容规范化时**只抹 oid、不抹内容字段**：tree 的 `<mode> <name>` 前缀、commit 的 author/committer/message、
   tag 的 tag/tagger/message 全部参与比较——这样 export/import 的重序列化偏差不会被掩盖。
4. `steps=` 等于成功完成的 stage 数（正常路径恒为 7）；compare 的 `objects=/blobs=/trees=/commits=/tags=/refs=`
   同时充当「源仓规模」与「对拍通过规模」两个证据。

**未来可扩展（不在本轮，R1–R10 蓝图未实现）**：远端 lease 矩阵（匹配允许 non-ff / stale 拒绝 /
tracking 缺失 / 双 none 创建 / `--all`/`--tags` 组合拒绝 / `--force-if-includes` 拒绝）、
packed 远端 fetch/clone/push 回归、`fetch --prune` 双删、push 前后远端 pack SHA-256 不变——这些是
后续把「远端传输」也纳入同一脚本时可按 §6「其余顺延」扩展的用例，**当前仓库中不存在这些用例**，不要按已实现引用。

### 2.7 3 条新增 smoke 断言（已落盘到 smoke.ps1）

位置：[smoke.ps1:1873-1902](../../ai/code-package/validation/smoke.ps1) 的独立夹具 `$vcsRepo22`，位于 P132 的
`$vcsRepo21` 之后、汇总（[:1904-1907](../../ai/code-package/validation/smoke.ps1)）之前：

```powershell
$vcsRepo22 = Join-Path $env:TEMP ('vcsrepo22_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo22 | Out-Null
$vcsBare5 = Join-Path $vcsRepo22 'remote5.git'
$vcsClone5 = Join-Path $vcsRepo22 'clone5'
Push-Location $vcsRepo22
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'lease-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c1')
$r = Run @('vcs', 'init', '--bare', $vcsBare5); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)
$r = Run @('vcs', 'push', 'origin', 'master'); $r = Run @('vcs', 'fetch', 'origin')
$r = Run @('vcs', 'clone', $vcsBare5, $vcsClone5)
Push-Location $vcsClone5
$r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)    # clone 不复制 remote 配置，必须补
Set-Content -Path 'c.txt' -Value 'clone-work' -NoNewline
$r = Run @('vcs', 'add', 'c.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c4')
$r = Run @('vcs', 'push', 'origin', 'master')
Pop-Location
Set-Content -Path 'a.txt' -Value 'lease-two' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c2')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push non-ff lease base' ($r.Code -ne 0 -and $r.Out -match 'non-fast-forward') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')
Check 'vcs force-with-lease stale' ($r.Code -ne 0 -and $r.Out -match 'stale') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'fetch', 'origin')
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')
Check 'vcs force-with-lease ok' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master') $r.Out
```

**夹具要点（Lead 特别指出）**：clone 出来的 `clone5` **没有** remote 配置，所以必须
`vcs remote add origin <bare>` 之后才能 `push`；主仓 A 在 clone 提交 c4 之后又提交 c2（与 c4 分叉），
于是 ① 无选项 push 复现 non-ff、② lease 用旧 tracking（c1）复现 stale、③ fetch 后 lease 用新 tracking（c4）
覆盖成功，三条断言语义分别覆盖「基线 / stale / 允许」。
**既有 610 条断言的期望值不修改**；最终 `code-cli: pass=613 fail=0`。

### 2.8 不变式（冻结面）

1. **不带选项的单分支 push**：输出行、退出码、non-ff 判定、对象复制计数、HEAD 行为**逐字节不变**。
2. **`--all`/`--tags`**：解析、逐 ref 拒绝、汇总失败行（`vcs_push=fail ... failed=F`）全部不变；lease 不可组合。
3. **对象传输**：push 仍只写 loose、不写/不重写/不 repack 远端 `objects.pack`（P132 策略冻结）；
   fetch/clone 的对象枚举与 fail-closed 行为不变。
4. **refs 语义**：`update_ref_atomic` 的 lock+rename+reflog 顺序不变；本轮的 lease 检查**不改变** refs 层代码。
5. **help 其余行**：除 push 段（新增 3 行，`.code` 说明块）外 76 行不变；`help` 总行 79。
6. **命令面**：无新子命令、无新动作/枚举、`vcs`=BIT20、`CODE_ACTION_COUNT`=21 不变；不新增 `.cpp`（build 39 源）。
7. **capability**：35 条条目数不变，只追加 note。
8. **roundtrip.ps1**：独立脚本、默认不进 smoke、依赖 git（缺失即 `roundtrip=skipped` exit 0）。

---

## 3. 使用示例

> 夹具均在 `%TEMP%` 的临时 `.code` 仓库，**不触碰工作区**；git 只在 roundtrip 场景由项目脚本在临时目录内使用。
> §3.1–§3.6 为 2026-12-01 P133 `code_cli.exe` 实测；oid 用缩写示意。

### 3.0 夹具：A（工作仓）+ B（bare 远端）+ C（clone）

```powershell
$exe = "ai\code-package\validation\code_cli.exe"
$root = Join-Path $env:TEMP ("p133_" + [guid]::NewGuid().ToString('N').Substring(0,8))
$A = Join-Path $root 'A'; $B = Join-Path $root 'B'; $C = Join-Path $root 'C'
New-Item -ItemType Directory -Path $A,$C | Out-Null
Push-Location $A
& $exe vcs init .                                    # vcs_init=ok repo=...\A
Set-Content a.txt 'one' -NoNewline
& $exe vcs add a.txt; & $exe vcs commit -m c1        # vcs_commit=ok sha=<c1> ...
& $exe vcs init --bare $B                            # vcs_init=ok repo=...\B bare=1
& $exe vcs remote add origin $B                      # vcs_remote_add=ok name=origin path=...\B
& $exe vcs push origin master                        # vcs_push=ok ... from=none to=<c1> objects=3
& $exe vcs fetch origin                              # vcs_fetch=ok ...（A 的 tracking 就位）
Pop-Location
& $exe vcs clone $B $C                               # vcs_clone=ok ... refs=1 objects=3 files=1
Push-Location $C
& $exe vcs remote add origin $B                      # clone 不带 remote 配置，必须补
```

### 3.1 非快进 + 不带选项：拒绝（P118 冻结面，实测）

```powershell
# C 提交 c2 并推 B；A 在 c1 上再提交 c3 后：
Push-Location $A
& $exe vcs push origin master
# 实测：
#   vcs_error: non-fast-forward                                      exit 1
Pop-Location
```

### 3.2 fetch 后 `--force-with-lease`：允许一次非快进（P133 新增，实测）

```powershell
Push-Location $A
& $exe vcs fetch origin
# 实测：vcs_fetch=ok remote=origin refs=1 objects=3 tags=0 pruned=0
& $exe vcs push origin master --force-with-lease
# 实测：
#   vcs_push=ok remote=origin branch=master from=22b03d25…d8a17 to=8543ec2f…8f2c2 objects=3   exit 0
Pop-Location
```

### 3.3 stale lease：tracking 未刷新 / 远端已前进 → 拒绝（实测）

```powershell
Push-Location $A
# A 的 refs/remotes/origin/master 仍是 c1，远端已是 c2：
& $exe vcs push origin master --force-with-lease
# 实测：
#   vcs_error: failed to push some refs (stale info)                 exit 1
# 远端 ref/对象均未改变；重新 `vcs fetch origin` 后再决定是否覆盖。
Pop-Location
```

### 3.4 选项误用矩阵（解析层拒绝，零远端写，实测）

```text
push origin --all --force-with-lease:
  vcs_error: unknown option: --force-with-lease
  vcs_error: --force-with-lease is supported for one branch only
  vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags   exit 1
push origin --tags --force-with-lease   -> 同上三行                                          exit 1
push origin master --force              -> unknown option: --force + usage                    exit 1
push origin --force-with-lease master   -> usage（选项必须后置）                              exit 1
push origin master --force-with-lease --force-with-lease
                                        -> unknown option: --force-with-lease（重复） + usage exit 1
```

### 3.5 没有 tracking ref 的新分支：双 none → 允许创建（实测）

```powershell
Push-Location $A
& $exe vcs branch newb
& $exe vcs push origin newb --force-with-lease
# 实测：
#   vcs_push=ok remote=origin branch=newb from=none to=<oid> objects=0          exit 0
# 反之：远端已有 newb、本地从未 fetch → 同一行变成 stale 拒绝（expected=none，remote=<oid>）。
Pop-Location
```

### 3.6 roundtrip.ps1（落盘实测）

```powershell
powershell -File ai\code-package\validation\roundtrip.ps1
# 实测输出：
#   roundtrip_step=ok stage=source
#   roundtrip_step=ok stage=export head=3c946d56…54ed
#   roundtrip_step=ok stage=fsck
#   roundtrip_step=ok stage=status
#   roundtrip_step=ok stage=pack packs=1
#   roundtrip_step=ok stage=import objects=9
#   roundtrip_step=ok stage=compare objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2
#   roundtrip=ok steps=7                                                          exit 0

# 无 git 环境（模拟：清空 PATH）：
#   roundtrip=skipped reason=git not found                                        exit 0
```

### 3.7 help（落盘实测 79 行）

```text
push <remote> <branch> --force-with-lease  force update only when the remote old value
                        equals refs/remotes/<remote>/<branch> (no tracking ref = none);
                        otherwise "vcs_error: failed to push some refs (stale info)" exit 1
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | **0 error / 0 warning（39 源）**（实现轮门禁，Lead 回填） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=613 fail=0**（610 + 3 条 P133 断言，§2.7） | **613/613**（新增断言 `push non-ff lease base` / `force-with-lease stale` / `force-with-lease ok`；Lead 回填） |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) | `roundtrip=ok steps=7`（git 缺失不失败） | **`roundtrip=ok steps=7`**（本文实测，2026-12-01；compare `objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2`） |
| `vcs help` | **79 行**（76 + 3 行 force-with-lease 说明块；brief 记 77，以代码为准） | **79 行**（`code_cli.exe` 2026-12-01 13:48:28 实测） |
| action_diff | 动作表/枚举不变（`vcs`=BIT20、`CODE_ACTION_COUNT`=21） | **`action_diff=ok actions=20 enum_bits=20 table_words=20`**（本文实测） |
| capability | **35/35/0/0**（只追加 note，条目数不变） | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文实测） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=135 links=2909`（本文档轮实测，2026-12-01；Lead 集成后复跑） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | `<!-- LEAD: POSIX 0 error -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式/对象 oid 无回归（P133 不改对象格式） | `<!-- LEAD: vcs_oracle=ok 或 skipped -->` |
| force-with-lease 自测 | 24/24 | **24/24**（实现轮自测，Lead 回填；覆盖 §4.3 场景） |
| 实现 commit / tag | 一行英文 ≤72 字符 / tag | **`9f23396b` / `code-package-p133`**（Lead 回填） |
| 基线校正 | 129 记的 help 74 与实测不符（P132 末 76、P133 79） | 本文按实测记录；129 口径由 Lead 校正（§4.6） |

### 4.2 3 条新增 smoke 断言（已落盘）

§2.7 的三条断言实现与夹具已落盘于 [smoke.ps1:1873-1902](../../ai/code-package/validation/smoke.ps1)：
① `vcs push non-ff lease base`（无选项非快进 → `non-fast-forward`）；
② `vcs force-with-lease stale`（tracking 未刷新 → stale）；
③ `vcs force-with-lease ok`（fetch 后 lease 非 ff → 成功）。
夹具关键点：clone 后必须 `vcs remote add origin <bare>` 才能 push；既有 610 条断言的期望值不修改；
最终 `code-cli: pass=613 fail=0`（Lead 回填实测）。

### 4.3 force-with-lease 自测（24/24，实现轮实测）

实现轮对 lease 行为做了 24 条断言的隔离自测（全部通过，Lead 回填 24/24），覆盖：

| 覆盖类别 | 场景 |
| --- | --- |
| 匹配允许 | tracking 与远端一致时覆盖 non-ff（from/to 正确、远端 tip 更新） |
| 匹配且 ff / 无操作 | lease 不改变 ff 行为；`old == new` 时成功且不写 ref |
| stale 拒绝 | 期望落后远端、期望领先远端（远端被删）、tracking 缺失但远端存在 |
| 双 none | 远端与 tracking 都无 → 允许创建（`from=none`） |
| packed 读 | tracking 与远端旧值分别落在 packed-refs 时仍能正确判定 |
| 误用拒绝 | `--all`/`--tags` 组合、裸 `--force`、选项前置、重复/未知选项 → exit 1 且零远端写 |
| 回归 | 无选项 non-ff 拒绝与 P132 输出逐字节一致；`--all`/`--tags` 全行为不变 |

> 24 条断言的逐条明细以实现轮自测记录为准；本文记录总数与覆盖面。

### 4.4 round-trip 实测（`roundtrip.ps1`，2026-12-01）

1. **链路**：source `.code`（2 commit + annotated tag）→ `export-git --worktree` → `git fsck --strict` →
   `git status --porcelain`（空）→ `git repack -a -d`（1 pack）→ `import-git` → compare。
2. **实测输出**（原样）：`roundtrip=ok steps=7`；compare 阶段
   `objects=9 blobs=3 trees=3 commits=2 tags=1 refs=2`。
3. **对拍口径**：对象 oid 集合全等（内容地址）+ blob 字节全等 + tree/commit/tag 去 oid 后全等 +
   refs 名集合映射后全等 + HEAD 分支映射全等。
4. **git 缺失**：`roundtrip=skipped reason=git not found`，exit 0；门禁上「跳过 ≠ 通过」（§5 #10）。
5. **失败契约**：任 stage 失败 → stderr `roundtrip_error: <detail>` + stdout `roundtrip=fail stage=<stage>`，
   exit 1；临时目录与 VCS/GIT 环境变量在 `finally` 恢复清理。

### 4.5 文档轮证据（2026-12-01，P133 落盘后基线）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 落盘 commit / tag | `9f23396b` / `code-package-p133` | Lead 回填 |
| 基线行数 | `remote.h` **141**、`remote.cpp` **1,635**、`refs.h` **114**、`refs.cpp` **1,212**、`code_vcs.cpp` **1,536**、`code_vcs.h` **364**、`pack.h` **189**、`pack.cpp` **2,998**、`roundtrip.ps1` **547** | 逐文件 `ReadAllLines().Length` 实测 |
| smoke 断言 | **613** 条（1,907 行；P133 夹具 `$vcsRepo22` 在 [:1873-1902](../../ai/code-package/validation/smoke.ps1)） | 静态计数 `Check` |
| build 源 | **39 源**（[build.ps1](../../ai/code-package/validation/build.ps1) 73 行） | 静态计数 |
| `vcs help` | **79** 行（`code_cli.exe` 实测；brief 记 77，以代码为准） | `code_cli.exe vcs help` 计数 |
| `code_cli.exe` | 2026-12-01 13:48:28（P133 落盘后） | 文件时间戳 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0` | 本文档轮实测 |
| action_diff | `action_diff=ok actions=20 enum_bits=20 table_words=20` | 本文档轮实测 |
| lease 实测 | non-ff → `non-fast-forward` exit 1；stale → `failed to push some refs (stale info)` exit 1；fetch 后 lease → `vcs_push=ok ... from=<old> to=<new>` exit 0；组合/`--force`/前置/重复 → 解析期 exit 1 | §1.3 `%TEMP%` 隔离实测 |
| roundtrip 实测 | `roundtrip=ok steps=7`；`roundtrip=skipped reason=git not found`（无 git 模拟，exit 0） | §1.3/§4.4 实测 |
| 实现/自测证据 | build 0/0（39 源）、smoke 613/613、self-test 24/24（Lead 回填）；roundtrip 本文实测 | — |

### 4.6 回填结果与剩余待办

**已回填（本终稿）**：

1. build **0 error / 0 warning（39 源）**；smoke **613/613**（3 条新断言名与 clone 后 `remote add origin` 夹具已写入 §2.7/§4.2）；
2. 实现 commit **`9f23396b`**、tag **`code-package-p133`**；
3. roundtrip **`roundtrip=ok steps=7`** + compare 计数（本文实测，§4.4）；
4. force-with-lease 自测 **24/24**（§4.3）；
5. `vcs help` **79 行**（纠正 brief 的 77；3 行 force-with-lease 说明块已写入 §2.5）；
6. stale 文本纠正为 **`vcs_error: failed to push some refs (stale info)`**（§2.5/§4.1）；
7. action_diff / capability / doc_links 实测（§4.1）；
8. roundtrip 契约按实际实现重写（7 stage 单链路；R1–R10 改为「未来可扩展」，§2.6）。

**剩余待办（写域外）**：

1. [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、POSIX 分支编译、[vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 的最终结果回填（本轮未复跑）；
2. [README.md](README.md) 文档索引（01–129 → 01–130，P133 行）；
3. [129](129-p132-fetch-prune-packed-objects.md) 的 `vcs help` 行数口径校正（记 74，P132 末实测 76，P133 79）；
4. 本文档收口 commit（一行英文 ≤72 字符）由 Lead 提交。

---

## 5. 限制（如实）

1. **无裸 `--force`**：P133 只实现 `--force-with-lease`；`--force` 仍是未知选项（`unknown option: --force` + usage，exit 1）。
   这是刻意的安全口径（§1.4），不是遗漏。
2. **无 `--force-if-includes`**：不检查「远端 tip 是否已进入本地 reflog 的已见集合」，
   本地看到的 lease 值仍可能被更复杂的并发场景绕过（git 用 `--force-if-includes` 强化 lease）。
3. **lease 仅单分支**：不与 `--all`/`--tags` 组合（报 `unknown option` + `--force-with-lease is supported for one branch only`）；
   没有 `--force-with-lease=<ref>[:<expect>]` 逐 ref 形式；选项只能后置在 `<branch>` 之后（不是 git 的选项前置）。
4. **期望值依赖 fetch 更新**：`--force-with-lease` 的 expected 来自本地 `refs/remotes/<name>/<branch>`；
   push **成功也不更新** tracking（P118 既有语义），clone 也不复制 remote 配置/tracking。
   所以：**连续两次 lease push 之间必须 fetch**，否则第二次会被误判 stale（§3.5 的镜像）。
   这是与 git 最明显的差异（git push 成功会更新 remote-tracking）。
5. **无并发 CAS 锁**：lease 是「读 expected → 读 actual → 比较 → 后面再写」，
   `update_ref_atomic` 只做 lock+rename，**不比对旧值**（[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp)），
   所以检查与写入之间仍有窗口：两个进程同时 lease 同一分支时，后写者可能覆盖先写者
   （[remote.h:104-105](../../src/code/code_vcs_remote.h) 原话：*the check is a read-compare-write …
   not a CAS*）。要真正消灭窗口，需要 ref lock 内重读比较（P134 顺延）。
6. **stale 检查不写 reflog**：stale 失败只在 stderr 打一行错误；lease 成功时的 reflog 行与普通 push 相同
   （`push <branch>`），不区分是否 lease。
7. **成功输出不区分 lease**：没有 `lease=...` 字段/行；审计依赖 help、失败文本与 roundtrip 矩阵。
8. **本地路径协议不变**：无网络 transport/认证/refspec 配置；lease 只对本地目录 remote 有意义。
9. **tracking ref 名非法时的错误面**：`invalid remote-tracking ref: <ref>` 属于实现路径；
   remote 名已有校验（[remote.h:15-26](../../src/code/code_vcs_remote.h)），正常不触发。
10. **roundtrip.ps1 的验证范围与依赖**：它验证 `.code → git → .code` 内容地址闭环，**不验证**
    远端 fetch/push/prune/packed 矩阵（R1–R10 未实现，§2.6）；依赖真实 git（`import-git` 读 git pack），
    无 git 时整体 `roundtrip=skipped` exit 0（**跳过不等于通过**，CI 需注意）；
    没有 `-Keep` 现场保留开关（失败后现场被清理，只有 `roundtrip_error:` 一行 detail）；
    单链路固定 2 commit + 1 tag 的小夹具，不能替代大仓库/边界对象测试。
11. **不自动回滚**：检查期失败零副作用；但更新阶段（对象已复制、ref 写失败）不回滚已复制对象，
    重跑幂等收敛（与既有 push 的 best-effort 一致）。

---

## 6. P134 建议

1. **远程 packed 写入 + 自动 repack**：push 在远端已有 `objects.pack` 时，按 P121 writer
   「读旧包 → 合并新对象 → 原子替换」或写增量 pack，并在 push 后可选自动折叠；
   与 P132 冻结的「push 只写 loose、不重写远端 pack」是同一件事的下一步
   （[129 §6 #3](129-p132-fetch-prune-packed-objects.md)、[121-p124-deflate.md](121-p124-deflate.md)、
   [124-p127-export-git.md](124-p127-export-git.md)）。
2. **sha1 全链路**：当前 `.code` 是 SHA-256，git 互通靠 P126 `import-git` / P127 `export-git` 的
   20B↔32B 翻译映射；P133 的 roundtrip.ps1 已经把「export→git→import」的内容地址闭环固定成门禁，
   P134 把 SHA-1 做成**可配置的对象/refs/index/pack 全链路**（对象哈希、refs 值、reflog、index、pack 容器统一算法，
   往返不丢），为未来真实 git remote/网络协议铺路（[123-p126-gitpack-import.md](123-p126-gitpack-import.md)、
   [124-p127-export-git.md](124-p127-export-git.md)、[125-p128-git-index-export.md](125-p128-git-index-export.md)）。
3. **submodule / gitlink**：`160000` gitlink 对象映射（import/export 不丢）、`.gitmodules`、嵌套仓库、
   递归物化；远端传输层要能按 submodule 递归 fetch/clone（当前均为单仓）
   （[129 §6 #4](129-p132-fetch-prune-packed-objects.md)、[125-p128-git-index-export.md](125-p128-git-index-export.md)）。
4. **reflog expire**：当前 reflog 只追加、删除不写 `<old> <zero>` 记录、无过期清理；
   P134 实现 `reflog expire --expire=<time>`（可配默认 90 天）并与 `gc`/`gc --pack` 联动，
   让删除/改名/lease 覆盖都可追溯（[128 §6 #5](128-p131-ref-delete.md)、
   [129 §6 #9](129-p132-fetch-prune-packed-objects.md)、[116-p119-reflog-reset-gc.md](116-p119-reflog-reset-gc.md)）。

> **其余顺延（不占 P134 四条）**：ref lock 内重读旧值的 CAS（§5 #5）、`--force-with-lease=<ref>:<expect>`
> 与 `--force-if-includes`、`push --delete`/远端 ref 删除、`--dry-run`、push 后自动更新 tracking ref、
> **roundtrip.ps1 的远端/packed/lease 矩阵扩展**（§2.6 的 R1–R10 蓝图）。若 P134 只做上述四条，
> 这些继续留在 P135+ 的建议池。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P133**（`push <remote> <branch> --force-with-lease`：expected 取本地 `refs/remotes/<name>/<branch>`、actual 取远端统一读，存在性+值匹配才允许 non-ff，stale 拒绝（`failed to push some refs (stale info)`）；仅单分支、不与 `--all`/`--tags` 组合；无裸 `--force`/`--force-if-includes`/逐 ref 形式；round-trip 固化为 `roundtrip.ps1`（`.code→export-git→git→import-git→.code`，7 stage，`roundtrip=ok steps=7`，git 缺失 `roundtrip=skipped` exit 0）；help +3 行） |
| 实现提交 | **`9f23396b`**（Lead 回填） |
| tag | **`code-package-p133`**（Lead 回填） |
| 修改（实现，写域外） | [code_vcs_remote.h](../../src/code/code_vcs_remote.h)（129 → **141**：P133 契约注释/`missing behavior` 更正）；[code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp)（1,568 → **1,635**：顶部注释 + 选项解析 + lease 读取/比较 + 错误面）；[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,533 → **1,536**：help +3 行、usage 文本 ×3）；[code_vcs.h](../../src/code/code_vcs.h)（353 → **364**：契约注释）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（610 → **613** 断言，1,907 行，Lead 落盘）；[roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) **新增 547 行**。`code_vcs_refs.*` / `pack.*` / `build.ps1` / 动作表不变 |
| 修改（P133 实现轮，本文外） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P133 force-with-lease/roundtrip`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/130-p133-force-with-lease.md`（本文） |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=135 links=2909`（本文写出后实测，2026-12-01；Lead 集成后复跑） |
| build | **0 error / 0 warning（39 源）**（Lead 回填） |
| build_gen | `<!-- LEAD: build_gen 结果 -->` |
| smoke | **613/613**（610+3；Lead 回填） |
| roundtrip | **`roundtrip=ok steps=7`**（本文实测；git 缺失 `roundtrip=skipped reason=git not found` exit 0） |
| help | **79 行**（76 + 3；本文实测；brief 记 77，以代码为准） |
| action_diff | **`action_diff=ok actions=20 enum_bits=20 table_words=20`**（本文实测） |
| 自测（force-with-lease） | **24/24**（实现轮自测，Lead 回填） |
| 规模基线（P132 末） | remote.h 129、remote.cpp 1,568、refs.h 114、refs.cpp 1,212、code_vcs.cpp 1,533、code_vcs.h 353、pack.h 189、pack.cpp 2,998；help 76；smoke 610；build 39 源；capability 35/35/0/0 |
| 规模（P133 落盘） | remote.h 141、remote.cpp 1,635、code_vcs.cpp 1,536、code_vcs.h 364、smoke 1,907 行/613 断言、roundtrip.ps1 547 行；help 79；build 39 源；capability 35 条 |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；P133 `code_cli.exe`（2026-12-01 13:48:28）；git 2.45.2.windows.1（仅 `roundtrip.ps1` 在 `%TEMP%` 内使用，未对 iwant 仓库执行 git 写操作）；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |

---

## 附录 A：P133 契约速查

```text
push 单分支（语法/既有输出不变；新增一个选项与三类失败面）
  vcs push <remote> <branch> [--force-with-lease]
    1 parse：args[2] = branch 或 --all/--tags；单分支时 args[3..] 只接受 --force-with-lease
             （重复/未知选项 = unknown option + usage；--all/--tags + lease = unknown option
               + "--force-with-lease is supported for one branch only" + usage；exit 1）
    2 find_repo / remote locate / auto init-bare（不变）
    3 local ref exists + resolve_rev → new_oid（不变）
    4 old = code_vcs_read_repo_ref(remote_code, "refs/heads/<branch>")     loose ∪ packed（P130）
    5 [lease] expected = this->refs->read_ref_value("refs/remotes/<name>/<branch>")（P130 merge）
        expected/old 存在性与 oid 全等 → 继续；否则
        vcs_error: failed to push some refs (stale info) + exit 1（零副作用）
    6 [!lease] ancestor guard（P118 不变）：old 不在 new 祖先集 → non-fast-forward + exit 1
    7 collect + copy objects（远端已有跳过；缺的写 loose；P132 冻结）
    8 update_ref_atomic(ref, new, old, ident, "push <branch>")；old==new 跳过（不变）
    9 remote unborn → HEAD 指向该分支（不变）
   10 vcs_push=ok remote=<r> branch=<b> from=<old|none> to=<new> objects=<copied>（逐字节不变）

lease 判定表
  E==A（均 found）        → 允许（可 non-ff）
  none == none            → 允许（新建分支）
  E!=A / none vs found / found vs none → stale（failed to push some refs (stale info)）exit 1

--all / --tags（不变）
  逐 ref 政策（分支 non-ff 拒绝、tag 不可变）；不接受 --force-with-lease
  vcs_push=fail remote=<r> refs=<ok> failed=<fail>（exit 1）

roundtrip.ps1（新增，独立门禁）
  powershell -File ai/code-package/validation/roundtrip.ps1 [-Exe <exe>]
  stage 1 source  : .code init + 2 commit + annotated tag v1
  stage 2 export  : export-git --worktree（git 仓库 + 工作区 + index）
  stage 3 fsck    : git fsck --strict（exit 0）
  stage 4 status  : git status --porcelain（空）
  stage 5 pack    : git repack -a -d（import-git 只读 git pack）
  stage 6 import  : import-git → <export>/.code（objects=9 trees=3 commits=2 tags=1 refs=2）
  stage 7 compare : 对象 oid 集合 / blob 字节 / tree·commit·tag 归一化内容 / refs 映射 / HEAD
  输出：roundtrip_step=ok stage=<name> … → roundtrip=ok steps=7（exit 0）
       失败：roundtrip_error: <detail>（stderr）+ roundtrip=fail stage=<name>（exit 1）
       git 缺失：roundtrip=skipped reason=git not found（exit 0）
```

## 附录 B：P133 错误面速查（细节不逐字冻结）

```text
P133 新增（stderr，exit 1；解析/检查期，零远端写）
  vcs_error: failed to push some refs (stale info)        （lease 不匹配）
  vcs_error: unknown option: --force-with-lease           （--all/--tags 组合第一行）
  vcs_error: --force-with-lease is supported for one branch only   （组合第二行）
  vcs_error: unknown option: <arg>                        （单分支未知/重复选项；裸 --force 也在此列）
  vcs_error: invalid remote-tracking ref: <ref>           （tracking 名非法；正常不触发）
  vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags

既有（不变，P0–P132 冻结）
  vcs_error: non-fast-forward                                     （单分支 non-ff，不带 lease）
  vcs_error: unknown branch: <branch>
  vcs_error: unknown remote: <name>
  vcs_error: not a repository (no .code directory from <cwd>)
  vcs_push_ref=fail branch=<b> from=<old> to=<new> reason=non-fast-forward   （--all）
  vcs_push=fail remote=<r> refs=<ok> failed=<fail>                （--all/--tags）

roundtrip.ps1
  roundtrip=fail stage=<stage> + stderr roundtrip_error: <detail>  （exit 1）
  roundtrip=skipped reason=git not found                           （exit 0）

判定口径
  lease 不匹配 = 显式错误（不降级、不静默跳过、不自动 fetch）；
  stale 是「用户可修复」的失败：重新 fetch 再看期望值；
  解析期误用 = usage/unknown option，同样零远端写。
```

## 附录 C：P132 → P133 对照

| 能力 | P132 末实现 | P133 落盘 |
| --- | --- | --- |
| 单分支 non-ff 保护 | ancestor guard only（拒绝） | **默认不变**；lease 匹配时可覆盖 |
| 覆盖机制 | 无（`--force`/`--force-with-lease` 均 usage error） | **`--force-with-lease`**（仅单分支，选项后置） |
| lease 期望值来源 | 无 | 本地 `refs/remotes/<name>/<branch>`（`read_ref_value`，loose∪packed） |
| 远端旧值读 | `code_vcs_read_repo_ref`（P130 统一读） | **复用同一读**（口径统一） |
| stale 失败文本 | 无 | `vcs_error: failed to push some refs (stale info)` |
| CAS / 锁内重读 | 无（[remote.h:104-105](../../src/code/code_vcs_remote.h)） | **仍无**（检查→更新窗口保留；§5 #5，P134 顺延） |
| 成功输出 | `vcs_push=ok ... from/to/objects` | **逐字节不变**（无新行） |
| help | 76 行 | **79 行（+3）** |
| smoke | 610 断言 | **613 断言（+3）** |
| round-trip | 129 §4.4 一次性手工 | **`roundtrip.ps1` 可复跑（`.code→git→.code`，7 stage，`steps=7`）** |
| 动作表/枚举/build 源 | 不变 | **不变**（39 源，`vcs`=BIT20，`CODE_ACTION_COUNT`=21） |

## 附录 D：P133 交付口径（落盘核对）

> 说明：本文是 P133 的**实现后终稿**，以 commit `9f23396b` 为权威。本附录记录
> 「初稿契约 → 最终实现」的差异与保留项。

**实现保住/超出的契约**：

1. lease 只在单分支、选项后置的形态下生效；`--all`/`--tags` 组合、裸 `--force`、重复/未知选项全部 exit 1
   且零远端写；
2. expected 只从本地 `refs/remotes/<name>/<branch>` 读、actual 只从远端统一读（P130），
   存在性 + oid 全等才允许；不匹配 = stale **在任何对象复制/ref 写之前**；
3. 不带选项的单分支 push 输出/退出码/判定逐字节不变；`--all`/`--tags` 全不变；
4. 成功输出不新增行（`vcs_push=ok ... from/to/objects` 原样）；
5. 远端对象写侧仍只写 loose、不重写 pack（P132 冻结）；
6. help push 段 +3 行（76 → 79），其余 help 行不变；
7. capability 35 条只改 note；无新子命令/动作/`.cpp`（build 39 源）；
8. roundtrip.ps1 按「单链路 `.code→git→.code`」落盘（7 stage），git 缺失跳过（exit 0），
   失败 `roundtrip=fail stage=<name>` exit 1。

**与初稿/ brief 的差异（以代码为准）**：

1. stale 文本：初稿设计 `stale lease: <ref> expected=... remote=...`，实现为
   **`vcs_error: failed to push some refs (stale info)`**（git 风格；smoke 匹配 `stale`）；
2. roundtrip 形态：初稿 R1–R10「远端 fetch/push/prune 矩阵」未实现，实际落盘的是
   **`.code→export-git→git→import-git→.code` 单链路 7 stage**；R1–R10 改为「未来可扩展」（§2.6/§6）；
3. help 行数：brief 记 77，实际 **79**（3 行 force-with-lease 说明块；76+3）；
4. git 缺失输出：brief 记 `roundtrip_git=skipped`，实际 **`roundtrip=skipped reason=git not found`**（exit 0）；
5. 解析形态：初稿固定 `args[3]`，实现为 `args[3..]` 循环（重复/未知选项均拒绝），语义相同但错误面更全。

**剩余待校正（写域外）**：

1. [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、POSIX 分支、[vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 的最终门禁结果；
2. 129 文档 `vcs help` 74 行口径（P132 末实测 76、P133 79）；
3. [README.md](README.md) 索引 01–130；
4. 本文档收口 commit。
