# 130 P133：push --force-with-lease（refs/remotes 期望值闸门）+ roundtrip.ps1（远端 round-trip 固化）

> **轮次**：P133 = P132（[129-p132-fetch-prune-packed-objects.md](129-p132-fetch-prune-packed-objects.md)）之后的续轮。
> P132 已让 fetch/clone 直读远端 packed 对象、fetch `--prune` 双删 tracking ref（[code_vcs_remote.cpp:33-54](../../src/code/code_vcs_remote.cpp)），
> 但 push 的保护仍只有「non-fast-forward 拒绝」：**没有任何覆盖机制**——amend/rebase/squash 后的历史重写无法推回远端，
> 而裸 `--force`（无条件覆盖）是 P118 起就明确不做的危险项（[115 §5](115-p118-remote-push-fetch.md)）。
> P133 补的是**安全覆盖**：只有当「远端仍是我 fetch 下来的那个值」时才允许覆盖。
> **任务**：① 给 `push <remote> <branch>` 增加 `--force-with-lease`（期望值 = 本地 `refs/remotes/<name>/<branch>`，
> 远端旧值 = P130 的 loose+packed 统一读，两者**连同存在性**匹配才允许非 ff 更新，否则 stale 拒绝；
> **不与 `--all`/`--tags` 组合**）；② 把 P132 只做过一次性手工核对的 round-trip 固化为可复跑脚本
> `ai/code-package/validation/roundtrip.ps1`（[129 §4.4](129-p132-fetch-prune-packed-objects.md)、[128 §6 #1](128-p131-ref-delete.md)），
> 真实 git 只作**可选 oracle**，缺失时跳过且不失败。
> **输出契约**：P0–P132 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、help 既有行、动作表/枚举、
> build 39 源、capability 条目数 **全部不变**；本轮只做**加法**（1 个新选项 + 1 条 help 续行 + 1 个可选脚本）
> 与 3 处**新失败面**（stale lease、无跟踪值、组合/选项误用）。`smoke` **610 + 3 = 613**
> （3 条断言由 Lead 在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 落盘，见 §4.2）。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json) 只在
> `vcs-object-store` 的 note 末尾追加 `; P133 force-with-lease/roundtrip`（条目数 **35 不变**）。
> `src/code/code_vcs_remote.*`、`src/code/code_vcs.cpp`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1)、
> [build.ps1](../../ai/code-package/validation/build.ps1)、`roundtrip.ps1` 由 P133 实现轮与 Lead 持有，本文只读校准；
> **不执行任何 git 写操作**。
> **口径**：本文是**设计/契约文档**（P133 实现落盘前的合同 + 落盘核对）。§1/§2 行号基于 2026-12-01 P132 末基线
> （`code_vcs_remote.h` **129** 行、`code_vcs_remote.cpp` **1,568** 行、`code_vcs_refs.h` **114** 行、
> `code_vcs_refs.cpp` **1,212** 行、`code_vcs.cpp` **1,533** 行、`code_vcs.h` **353** 行；
> `vcs help` **76** 行（实测）、smoke **610** 断言（1,875 行）、build **39 源**（73 行）、capability **35/35/0/0**），
> 落盘后行号会移动、**以最终代码为准**；实现轮实测、官方 build/build_gen/smoke、roundtrip 全部用
> `<!-- LEAD: ... -->` 标出（§4/§7），由 Lead 回填。
> **两处基线校正**：① `vcs help` 实测 **76** 行，与 [129 §4.5/§7](129-p132-fetch-prune-packed-objects.md) 记的
> **74** 行差 2 行（P132 落盘把 fetch `--prune` 的 3 条续行写进 help，同时替换了 1 条旧行），**以代码/实测为准**，
> 请 Lead 校正 129 的 74 口径；② 本文写作时 `ai/code-package/validation/roundtrip.ps1` **尚未落盘**，
> §2.6 是 Lead brief 契约的草案（落盘后由 Lead 校正并回填 §4.4）。

---

## 0. 结论摘要

1. **缺口是「安全覆盖」不是「覆盖」**：P118 起单分支 push 只做 ancestor guard
   （[code_vcs_remote.cpp:1392-1401](../../src/code/code_vcs_remote.cpp)），non-ff 一律
   `vcs_error: non-fast-forward` exit 1；`--force`/`--force-with-lease` 解析层都不认
   （[:1219-1244](../../src/code/code_vcs_remote.cpp)，本文实测 §1.2）。因此 amend/rebase 后的分支
   **只能重建远端**，没有安全推回路径。P133 只补 lease，不补裸 `--force`。
2. **lease 语义一句话**：期望值 `E` = 本地 `refs/remotes/<remote>/<branch>`（fetch 写入的 tracking ref，
   loose+packed 读）；远端实际值 `A` = 远端 `refs/heads/<branch>`（P130 统一读，loose+packed）。
   `E` 与 `A` **连同存在性完全相等**才允许非 ff 更新；任一不匹配 = **stale 拒绝**（exit 1，不复制对象、不写远端 ref）。
3. **为什么不用裸 `--force`**：`--force` 让「覆盖」变成无条件——一次手滑就抹掉别人的提交；lease 把覆盖绑定到
   「我看到的远端值」：只要远端在我 fetch 之后有人推过，`E != A`，命令直接失败，要求先 fetch 再决策。
   这是「默认安全、显式覆盖」的最小增量，也符合 P118 起「不做危险面」的既有冻结口径。
4. **判定表（§2.3）**：`E==A` → 允许；`E`/`A` 双 none → 允许（新建分支）；`E!=A`、`E=none & A`、`E & A=none`
   三种 → stale 拒绝。**检查发生在对象复制与远端写之前**，所以 stale 不产生任何半成品。
5. **语法（§2.2）**：`vcs push <remote> <branch> --force-with-lease`，选项固定在 branch 之后（与既有
   `fetch <remote> [--tags] [--prune]` 的「后置选项」风格一致）；**仅单分支形式**，`--all`/`--tags` 不接受该选项；
   不支持 git 的 `--force-with-lease=<ref>:<expect>`、`--force-if-includes`、选项前置形式。
6. **实测现状（本文，P132 末 `code_cli.exe`，`%TEMP%` 隔离夹具，§1.2）**：non-ff push → exit 1
   `vcs_error: non-fast-forward`；`push origin master --force-with-lease` 与 `--force` → exit 1
   `vcs_error: usage: push <remote> <branch> | push <remote> --all | push <remote> --tags`；
   `push origin --all --force-with-lease` → `vcs_error: unknown option: --force-with-lease`。
   fetch 之后 tracking 值已经指向远端 tip，仍**没有任何路径**能把重写后的历史推上去。
7. **round-trip 现状**：P132 的「对象/refs/文件三方一致 + 可选 git 对拍」是 Lead 手工做的一次性核对
   （[129 §4.4](129-p132-fetch-prune-packed-objects.md) 第 5 条「本步骤由 Lead 执行」），没有可复跑脚本；
   [128 §6 #1](128-p131-ref-delete.md)、[129 §6 #1](129-p132-fetch-prune-packed-objects.md) 连续两轮都建议固化。
   P133 交付 `roundtrip.ps1`：10 个引擎 case（R1–R10）+ 1 个可选 git case（G1，缺失跳过），
   汇总 `roundtrip=ok cases=10`（§2.6）。
8. **输出面**：成功汇总行逐字节不变（单分支 `vcs_push=ok remote=... branch=... from=... to=... objects=...`）；
   **没有新增成功行**（lease 只改变失败判定，不改变成功文本）；新增失败面
   `vcs_error: stale lease: <ref> expected=<oid|none> remote=<oid|none>`；`vcs help` 76 → **77**（push 段 +1 续行）。
9. **门禁目标**：capability **35 条只改 note**；无新子命令/动作表/枚举/`.cpp`（build **39 源不变**）；
   smoke **610 + 3 = 613**（§4.2 三条断言：lease 允许非 ff、stale 拒绝、组合误用拒绝）；
   `roundtrip.ps1` 独立门禁 `roundtrip=ok cases=10`（§4.4）。
10. **限制先写在前面（§5）**：无裸 `--force`、无 `--force-if-includes`、lease 仅单分支、
    期望值依赖 fetch 更新（push 成功**不**更新 `refs/remotes`，连续 lease 之间要 fetch）、
    **无跨进程 CAS 锁**（检查→更新之间仍有窗口，`update_ref_atomic` 不比对旧值，
    [refs.cpp:816-835](../../src/code/code_vcs_refs.cpp)、[remote.cpp:12-14](../../src/code/code_vcs_remote.cpp) 原话）。
11. **基线校正**：`vcs help` 实测 76 行（不是 129 记的 74）；`roundtrip.ps1` 写作时未落盘。
12. **规模（设计目标，落盘观测以 Lead 为准）**：`remote.h` 129 → 约 135（P133 契约注释）、
    `remote.cpp` 1,568 → 约 1,600（选项解析 + lease 检查 + 注释）、`code_vcs.cpp` +1 help 行（76 → 77）、
    `smoke.ps1` 610 → 613、`roundtrip.ps1` 新增约 330–380 行；build 39 源、capability 35 条不变。

---

## 1. 背景

### 1.1 P132 落盘后的能力边界：读侧已透明、写侧仍只有「拒绝」

2026-12-01 P132 末基线的职责边界（行号为本文实测）：

| 能力 | 现有实现 | 位置 |
| --- | --- | --- |
| refs 合并读（loose 优先 → packed 回退） | `code_vcs_read_repo_ref` / `code_vcs_list_repo_refs` | [refs.h:41-44](../../src/code/code_vcs_refs.h)、[refs.cpp:416-466](../../src/code/code_vcs_refs.cpp) |
| ref 原子写 | `update_ref_atomic`：`<path>.lock` 独占创建 + reflog 先追加 + `rename` 替换；**不比对旧值** | [refs.h:90-91](../../src/code/code_vcs_refs.h)、[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp) |
| ref 删除 | `delete_ref`（loose + packed + reflog/空目录清理） | [refs.h:101](../../src/code/code_vcs_refs.h)、[refs.cpp:1023-1097](../../src/code/code_vcs_refs.cpp) |
| 远端 ref 读 | P130 起远端旧值也走统一合并读 | [remote.cpp:1112](../../src/code/code_vcs_remote.cpp)、[:1391](../../src/code/code_vcs_remote.cpp) |
| 远端对象传输 | fetch/clone 枚举 loose ∪ VSPK index 并逐对象直读；push 只写 loose、不动远端 pack | [remote.cpp:33-54](../../src/code/code_vcs_remote.cpp)、[:1095](../../src/code/code_vcs_remote.cpp) |
| push 单分支保护 | 仅 ancestor guard：远端旧值不是新提交祖先 → non-ff 拒绝 | [remote.cpp:1392-1401](../../src/code/code_vcs_remote.cpp) |
| push 多 ref 保护 | 逐 ref 检查：分支 non-ff 拒绝、tag 不可变 | [remote.cpp:1315-1334](../../src/code/code_vcs_remote.cpp) |
| push 覆盖机制 | **无**：`--force` / `--force-with-lease` 均解析失败 | [remote.cpp:1219-1244](../../src/code/code_vcs_remote.cpp) |
| round-trip 验证 | 129 §4.4 一次性手工核对（对象/refs/文件 + 可选 export-git 对拍） | [129 §4.4](129-p132-fetch-prune-packed-objects.md) |

一句话：**读侧（远端 refs / packed 对象）已经透明，写侧（push 的覆盖能力）仍停在「只拒绝、不覆盖」**。
这不是 bug，而是 P118 的保守设计；P132 之后所有前置条件（远端旧值统一读、tracking ref 就位）
都已具备，补 lease 的边际成本最低。

### 1.2 现状实测：non-ff 只有拒绝，lease/force 选项根本不存在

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

**结论**：① non-ff 的拒绝面正确且稳定；② 覆盖选项在解析层就不存在（连「参数接受但拒绝」都没有）；
③ 即使 `refs/remotes/origin/master` 已经是远端当前值，也没有任何命令能吃这个期望值。
这就是 P133 要补的洞。

### 1.3 round-trip 只做过一次性手工验证

P132 的验证矩阵（S1–S13 与 §4.4 三方一致）是在实现轮由人工/临时命令跑过的，
[129 §4.4](129-p132-fetch-prune-packed-objects.md) 第 5 条原话是「本步骤由 Lead 执行」；
[129 §4.6](129-p132-fetch-prune-packed-objects.md) 待回填清单里也留着「实现/自测证据」占位。
再往前两轮的 P133 建议里已连续提出固化：

- [128 §6 #1](128-p131-ref-delete.md)：把 P127/P128 的 `.code → export-git → 真实 git` 对拍做成可复跑脚本；
- [129 §6 #1](129-p132-fetch-prune-packed-objects.md)：把 S1–S13 与 packed 远端 fetch/clone/push/prune
  写进 `vcs_oracle.ps1` 或 smoke 的可跳过分支，做成一条可复跑矩阵。

P133 把它落成独立的 `ai/code-package/validation/roundtrip.ps1`：不绑定 smoke（smoke 只放 3 条最小断言），
默认不要求 git（缺失即 `roundtrip_git=skipped`，退出码仍 0），有 git 时追加 `export-git → git log/fsck` 对拍。

### 1.4 git 语义参照（本轮的对照基准，git 2.45.2）

| git 行为 | 语义 | 本项目对应 |
| --- | --- | --- |
| `git push` non-ff | 默认拒绝，要求先 fetch/merge | P118 起既有（不变） |
| `git push --force` | 无条件覆盖远端 | **不做**（P133 仍不做；危险面冻结） |
| `git push --force-with-lease` | 仅当 remote-tracking ref 的值 = 远端当前值才覆盖；否则 `stale info` 拒绝 | **P133 单分支实现**：期望值 = `refs/remotes/<name>/<branch>`；不匹配 = `stale lease` 拒绝 |
| `--force-with-lease=<ref>:<expect>` | 逐 ref 指定期望值（可指定空/不存在） | 不做（P134 顺延，见 §6「其余顺延」） |
| `--force-if-includes` | 要求远端 tip 已出现在本地 reflog「已见过」集合（更强 lease） | 不做（P134 顺延） |
| `git push` 成功后 | 更新对应 remote-tracking ref | **本项目不更新**（push 从 P118 起不写 `refs/remotes`），所以连续 lease 之间必须 fetch（§5 #4） |

与 git 的差异（如实）：本引擎远端是**本地路径协议**（无网络/认证/协议协商）；选项**后置**于 branch；
没有 remote-tracking 自动刷新；lease 检查与 ref 写不是跨进程原子（§5 #5）。

### 1.5 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **新增行为** | `push <remote> <branch> --force-with-lease`（单分支）；expected 取本地 `refs/remotes/*`、actual 取远端统一读，匹配才允许 non-ff；stale 拒绝；3 条 smoke 断言；`roundtrip.ps1`（10 引擎 case + 可选 git） |
| **不变（冻结）** | 不带选项的单分支 push 输出/退出码/判定逐字节不变；`--all`/`--tags` 全部行为不变；对象传输（push 只写 loose、不动远端 pack）；refs/对象存储格式；fetch/clone/prune；help 既有行；动作表/枚举；build 39 源；capability 条目数 |
| **不做** | 裸 `--force`、`--force-if-includes`、`--force-with-lease=<ref>:<expect>`、选项前置形式、`--all`/`--tags` 组合、`push --delete`/远端 ref 删除、`--dry-run`、网络 transport/auth、跨进程 CAS、reflog 自动更新、push 后自动更新 tracking ref |

---

## 2. 设计

### 2.1 改动面（P132 末基线 → P133 设计目标）

| 文件 | P132 末（本文实测） | P133 目标 | 角色 |
| --- | --- | --- | --- |
| [code_vcs_remote.h](../../src/code/code_vcs_remote.h) | **129** | **约 135**（P133 契约注释：lease 语义/期望值来源/stale 错误面；`missing behavior` 更正） | 契约注释 |
| [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) | **1,568** | **约 1,600**（选项解析 + lease 读取/比较 + 错误面 + 顶部 P133 注释） | 命令/传输 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,533** | **约 1,534**（`push` help 段 +1 续行；3 处 usage 文本加 `[--force-with-lease]`；无新子命令/分发不变） | 帮助/用法 |
| [code_vcs.h](../../src/code/code_vcs.h) | **353** | **353 不变**（无新命令/动作；P133 只需 remote/push 注释） | 契约注释 |
| [code_vcs_refs.h/.cpp](../../src/code/code_vcs_refs.h) | 114 / 1,212 | **不变**（复用 `code_vcs_read_repo_ref` / `update_ref_atomic`，不改 refs 层） | refs 层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **610 断言**（1,875 行） | **613**（+3，§4.2；由 Lead 落盘） | 门禁（Lead 写域） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源**（73 行） | **39 源不变**（不新增 `.cpp`） | 编译门禁 |
| [capability.json](../../ai/code-package/validation/capability.json) | **35 条**（`vcs-object-store` note 以 `P132 fetch prune packed objects` 结尾） | **35 条**（note 追加 `; P133 force-with-lease/roundtrip`） | 能力矩阵（本文写域） |
| `ai/code-package/validation/roundtrip.ps1` | **不存在**（本文写作时） | **新增约 330–380 行**（§2.6 契约：10 引擎 case + 可选 git case） | 独立门禁（实现轮/Lead 写域） |

> 行数为 2026-12-01 本文档轮的 `(Get-Content).Count` / `ReadAllLines().Length` 实测；
> P133 落盘后的真实行数、help 行数与门禁输出以 Lead 回填为准（`<!-- LEAD: ... -->`）。

### 2.2 CLI 语法与解析规则

```text
vcs push <remote> <branch>                         现状：fast-forward only（逐字节不变）
vcs push <remote> <branch> --force-with-lease      P133：lease 匹配时允许 non-ff
vcs push <remote> --all                            不变（不接受 --force-with-lease）
vcs push <remote> --tags                           不变（不接受 --force-with-lease）
```

**解析规则**（替换 [remote.cpp:1219-1244](../../src/code/code_vcs_remote.cpp) 的解析段）：

| 输入形态 | 结果 |
| --- | --- |
| `args.size()==3` 且 `args[2]` 非 `-` | 单分支（现状，无 lease） |
| `args.size()==4` 且 `args[3]=="--force-with-lease"` | 单分支 + lease（新增） |
| `args.size()==4` 且 `args[3]` 是其他选项 | `vcs_error: unknown option: <args[3]>` + 新 usage，exit 1 |
| `args.size()>4`（单分支） | 同上，报 `unknown option: <args[3]>`（多余参数不静默丢弃） |
| `args[2]=="--all"` / `"--tags"` 且 `args.size()!=3` | 现状：`unknown option: <args[3]>` + usage，exit 1（lease 落此分支 = 组合被拒） |
| `push origin --force-with-lease master` | `args[2]` 以 `-` 开头 → usage，exit 1（选项必须后置） |
| 其他 | usage + exit 1 |

**为什么选项后置**：本引擎所有带选项的命令都把选项放在必选参数之后
（`fetch <remote> [--tags] [--prune]`、`merge <branch> [--ff-only]`、`branch -d|-D <name>`），
`push` 的必选参数是 `<remote> <branch>`，所以 lease 只能跟在 branch 之后；这与 git 的
`git push [--force-with-lease] <remote>` 位置相反，文档与 help 必须写清（§5 #3）。

**验收口径**：`push origin master --force-with-lease` 是唯一接受的写法；
`--all`/`--tags` 与 lease 的组合、`--force`、`--force-if-includes`、多余参数全部 exit 1，
且**不产生任何远端写/对象复制**（解析期失败）。

### 2.3 lease 语义：两个值的来源与判定表

**两个值（都在比较前读取，缺一不可）**：

| 值 | 名字 | 读取方式 | 来源 |
| --- | --- | --- | --- |
| 期望值 `E` | `expected` | `code_vcs_read_repo_ref(this->repo_dir, "refs/remotes/<name>/<branch>", ...)` | **本地** `.code` 的 tracking ref（fetch 写入，P118/P122 布局 `refs/remotes/<name>/<branch>`，[remote.h:17](../../src/code/code_vcs_remote.h)） |
| 远端实际值 `A` | `old` | `code_vcs_read_repo_ref(remote_code, "refs/heads/<branch>", ...)` | **远端** `.code` 的 branch；与既有 non-ff guard **同一个读**（P130 统一 loose+packed） |

两个读都走 P130 共享合并读（loose 文件优先，`<repo>/.code/packed-refs` 回退），
所以「远端旧值统一读」与「期望值在 packed-refs 里」两种情况都被同一口径覆盖
（[refs.h:28-44](../../src/code/code_vcs_refs.h)）。

**判定表**（`found` 参与比较，不只看 oid）：

| 期望 `E` | 远端 `A` | 判定 | 动作 |
| --- | --- | --- | --- |
| found，且 `E == A` | found | **匹配** | 允许：跳过 ancestor guard，直接进入对象复制 + ref 更新（ff 或非 ff 都更新） |
| none | none | **匹配（双 none）** | 允许：等价于「新建远端分支」（现状 `from=none`） |
| found，`E != A` | found | **stale** | `vcs_error: stale lease: <ref> expected=<E> remote=<A>` + exit 1 |
| none | found | **stale** | 同上，`expected=none`（fetch 之后远端新建了同名分支） |
| found | none | **stale** | 同上，`remote=none`（远端分支被删除/改名） |

**检查时机**：读取远端旧值之后、**对象复制之前**、远端 ref 写之前（§2.4 第 5 步）。
所以 stale 是「零副作用」失败：不复制对象、不写远端 ref、不动远端 HEAD；重跑前先 fetch 即可收敛。
**即使 `old == new`（无操作）也先判 stale**——lease 的语义是「我看到的就是远端当前值」，不是「值相同就放行」。

**不带该选项时**：完全走 P118/P130 路径（含 ancestor guard），输出/退出码逐字节不变。

### 2.4 push 执行顺序（单分支，含 lease 分支）

| 步 | 动作 | 现状/改动 | 依据 |
| --- | --- | --- | --- |
| 1 | 解析 `<remote> <branch> [--force-with-lease]` | **改**（§2.2） | [remote.cpp:1219-1244](../../src/code/code_vcs_remote.cpp) |
| 2 | `find_repo()`；remote 名/路径校验；定位远端 `.code`；缺失路径自动 `init --bare` | 不变 | [:1245-1285](../../src/code/code_vcs_remote.cpp) |
| 3 | 本地分支存在性 + `resolve_rev` → `new_oid` | 不变 | [:1382-1388](../../src/code/code_vcs_remote.cpp) |
| 4 | 读远端旧值 `old_oid`（`code_vcs_read_repo_ref(remote_code, ref_name)`，统一读） | 不变 | [:1391](../../src/code/code_vcs_remote.cpp) |
| 5 | **lease 检查（仅带选项时）**：读本地 `refs/remotes/<name>/<branch>` 作为 expected；按 §2.3 判定；stale → 错误 exit 1 | **新增** | 设计 |
| 6 | **ancestor guard（仅不带选项时）**：`old_found && old != new` 且 old 不是 new 祖先 → `non-fast-forward` exit 1 | **改**（加 `!force_with_lease` 条件） | [:1392-1401](../../src/code/code_vcs_remote.cpp) |
| 7 | `collect_object` 收集可达对象 + `copy_into` 复制（远端已有跳过、缺的写 loose） | 不变 | [:1402-1403](../../src/code/code_vcs_remote.cpp) |
| 8 | `update_ref_atomic(ref, new, old, ident, "push <branch>")`；`old == new` 时跳过更新 | 不变（`old` 仍只用于 reflog 行） | [:1404-1410](../../src/code/code_vcs_remote.cpp)；[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp) |
| 9 | 远端 unborn 时把 HEAD 指向该分支 | 不变 | [:1411-1415](../../src/code/code_vcs_remote.cpp) |
| 10 | 汇总行 `vcs_push=ok remote=... branch=... from=... to=... objects=...` | 不变（逐字节） | [:1416-1418](../../src/code/code_vcs_remote.cpp) |

**目标实现草案**（解析 + 检查两段；实现轮可等价调整，但 §4 附录 A 的契约必须保住）：

```cpp
//P133: force-with-lease is the single branch form's only override. The option must follow the
//branch: "--all"/"--tags" never take it (multi ref pushes keep the P122 per ref policy).
bool force_with_lease = false;
...
if (args[2] == "--all" || args[2] == "--tags")
{
    if (args.size() != 3)
    {
        code_vcs_error("unknown option: " + args[3]);
        code_vcs_error("usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags");
        return 1;
    }
    ...
}
else
{
    if (args.size() == 4 && args[3] == "--force-with-lease")
    {
        force_with_lease = true;
    }
    else if (args.size() != 3 || args[2].empty() || args[2][0] == '-')
    {
        code_vcs_error(args.size() > 3 ? "unknown option: " + args[3]
            : "usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags");
        return 1;
    }
    ...
}
...
ref_name = "refs/heads/" + branch;
...
if (code_vcs_read_repo_ref(remote_code, ref_name, old_oid, old_found) != 0) return 1;
if (force_with_lease)
{
    //the expected value is the local tracking ref, read through the same P130 merge reader so a
    //packed-only tracking ref still leases correctly; existence participates in the comparison
    std::string expected;
    bool expected_found = false;
    if (code_vcs_read_repo_ref(this->repo_dir,
        std::string(CODE_VCS_REMOTE_REF_PREFIX) + name + "/" + branch,
        expected, expected_found) != 0) return 1;
    if (expected_found != old_found || (expected_found && expected != old_oid))
    {
        code_vcs_error("stale lease: " + ref_name +
            " expected=" + (expected_found ? expected : std::string("none")) +
            " remote=" + (old_found ? old_oid : std::string("none")));
        return 1;
    }
}
else if (old_found && old_oid != new_oid)
{
    //fast-forward means the remote oid is still an ancestor of the pushed commit
    if (this->commit->collect_ancestors(new_oid, ancestors) != 0) return 1;
    if (ancestors.find(old_oid) == ancestors.end())
    {
        code_vcs_error("non-fast-forward");
        return 1;
    }
}
```

> 注意：`expected` 读的是 `this->repo_dir`（本地 `.code` 目录），P130 共享读接受
> 「持有 `.code` 的仓库根或 `.code` 目录本身」两种入参（[refs.h:29-31](../../src/code/code_vcs_refs.h)），
> 与远端 `remote_code` 的读法一致。

### 2.5 输出与错误面契约

**成功输出（逐字节不变，不新增行）**：

```text
vcs_push=ok remote=<name> branch=<branch> from=<old-oid|none> to=<new-oid> objects=<copied>
```

**理由**：P118 起单分支成功行就是契约，smoke 与下游脚本可继续匹配；lease 只改变「能不能推」，
不改变「推成功长什么样」。可审计性由 ① help 里的说明、② stale 失败文本、③ roundtrip 矩阵提供。

**新增失败面（stderr，exit 1，均发生在任何远端写之前）**：

```text
vcs_error: stale lease: refs/heads/<branch> expected=<oid|none> remote=<oid|none>
vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags
vcs_error: unknown option: --force-with-lease        （--all/--tags 组合时，既有 unknown option 文本）
```

**help 变更**：`vcs help` 76 → **77** 行（push 段：第 222 行加 `[--force-with-lease]`，
并新增 1 条续行说明「仅当 refs/remotes/<name>/<branch> 仍匹配远端时允许 non-ff」）；
其余 76 行逐字节不变。help 文本细节以实现轮为准，行数目标 77，`<!-- LEAD: help 77 -->` 回填。

**契约注释**：[code_vcs_remote.h](../../src/code/code_vcs_remote.h) 的 `Ccode_vcs_remote` 契约注释
（[:49-100](../../src/code/code_vcs_remote.h)）在 push 段补 P133 语义，并更正
`missing behavior`（[:95-100](../../src/code/code_vcs_remote.h)）：把 "no force/force-with-lease"
改成 "no bare --force, no --force-if-includes and no per-ref --force-with-lease=<ref>:<expect>;
--force-with-lease is single-branch only"，避免注释与代码漂移。

### 2.6 roundtrip.ps1 契约（本文写作时未落盘）

> **存在性标注**：2026-12-01 本文写作时 `ai/code-package/validation/roundtrip.ps1` **不存在**
> （`Get-ChildItem ai/code-package/validation` 无该文件；全仓仅 `ai/object-factory/e2e_roundtrip_test.cpp`
> 同名旧测试，与本脚本无关）。以下为 Lead brief 契约的可落盘草案，**实现轮落盘后由 Lead 校正并回填 §4.4**。

**目的**：把 129 §4.3 的自测矩阵与 §4.4 的对象/refs/文件三方一致 + P133 的 lease 矩阵固化成**一条可复跑、失败可见**的脚本；
真实 git 只作可选 oracle（[vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 的同类模式），不再依赖一次性手工。

**调用与隔离**：

```text
powershell -File ai/code-package/validation/roundtrip.ps1 [-Cli <code_cli.exe>] [-Keep] [-SkipGit]
  默认 -Cli = <script dir>\code_cli.exe；脚本目录 = ai/code-package/validation
  工作目录 = %TEMP%\code_roundtrip_<guid>\{A,B,C,D,E}（A 工作仓 / B bare 远端 / C clone / D fetch 目标 / E 第二写者）
  VCS_AUTHOR_NAME/EMAIL/DATE 固定（同 smoke.ps1），保证提交 oid 可复现
  结束（含失败）时 Remove-Item 整个 %TEMP% 目录；-Keep 保留现场；脚本 ASCII 正文、PowerShell 5.1
```

**隔离三不**：不写工作区（`doc/`、`src/`、`ai/` 只读）；不执行 git 写操作到 iwant 仓库；
不依赖网络。

**步骤与断言（10 个引擎 case R1–R10 + 1 个可选 git case G1）**：

| case | 场景 | 关键命令 | 断言 |
| --- | --- | --- | --- |
| **R1** | 初始化 + 首推 | A `init` → 写 `a.txt` → `add`/`commit` c1；B `init --bare`；A `remote add origin B`；`push origin master` | exit 0；`vcs_push=ok ... from=none to=c1`；B `rev-parse master` == c1 |
| **R2** | clone round-trip | `clone B C` | exit 0；`vcs_clone=ok ... refs=1 objects>0`；C HEAD == c1；`vcs log` commits=1；工作区 `a.txt` 内容 == A；`vcs status --porcelain` 为空 |
| **R3** | fetch 落 tracking | A `fetch origin` | exit 0；`refs/remotes/origin/master` == c1（lease 期望值来源就位） |
| **R4** | 非 ff 无选项回归 | C `remote add origin B`；C commit c2 推 B；A commit c3（父 c1）后 `push origin master` | exit 1；`vcs_error: non-fast-forward`；B master 仍 c2（P118 冻结面不变） |
| **R5** | lease 允许非 ff | A `fetch`（tracking=c2）；A `push origin master --force-with-lease` | exit 0；`vcs_push=ok ... from=c2 to=c3`；B master == c3 |
| **R6** | stale 拒绝 | A `fetch`（tracking=c3）；C `fetch`+commit c4+`push`（B=c4）；A（仍 c3）`push master --force-with-lease` | exit 1；`vcs_error: stale lease: refs/heads/master expected=<c3> remote=<c4>`；B master == c4；远端 ref 未写 |
| **R7** | 无 tracking + 远端有 → 拒 | A 建 `topic`；C 先推 `topic` 到 B；A **不 fetch** 直接 `push topic --force-with-lease` | exit 1；`stale lease ... expected=none remote=<oid>`；B topic 不变 |
| **R8** | 无 tracking + 远端无 → 允许 | A 从 master 建 `newb`（远端无、无 tracking）；`push newb --force-with-lease` | exit 0；`from=none`；B `newb` == 本地 oid |
| **R9** | 选项误用矩阵 | `push origin --all --force-with-lease`；`push origin --tags --force-with-lease`；`push origin master --force`；`push origin master --force-with-lease extra` | 全部 exit 1；`unknown option`/`usage` 至少命中一条；B refs 集合不变 |
| **R10** | packed 远端 round-trip（P132 回归） | B `pack --prune`；`clone B D`；D HEAD == B master；A ff 推 c5 → B 成功；对 B `objects.pack`/`objects.pack.idx` 取 SHA-256 前后对比；D `fetch` | B pack/idx **SHA-256 不变**（push 只写 loose）；新对象以 loose 出现；D fetch 后 tracking == c5、`cat-file -t c5` == commit |
| **G1** | git 可选对拍 | 解析 git（PATH → `C:\Program Files\Git\cmd\git.exe`）；B `export-git <tmp>`；`git -C <tmp> log --oneline`、`git -C <tmp> fsck --no-dangling` | git 存在：exit 0 且 log 条数 == `vcs log` 条数、fsck exit 0；git 缺失：`roundtrip_git=skipped reason=git not found`，**不失败** |

**输出契约**：

```text
roundtrip_case=R5 ok
roundtrip_case=R6 ok
...
roundtrip_git=skipped reason=git not found        （或 roundtrip_git=ok exported=<tmp>）
roundtrip=ok cases=10                             （全部通过；exit 0）
roundtrip=fail cases=<已跑到第几个> failed=1      （fail-fast；exit 1）
```

**判定规则**：
1. 每个 case 依次执行，**fail-fast**：第一个断言失败即停止后续 case（后续 case 依赖同一夹具状态，
   继续跑只会产生级联假失败）；先打印 `roundtrip_case=<id> fail detail=<一行>` 再打印汇总失败行。
2. `cases=` 只统计**引擎 case**（R1–R10 = 10）；G1 用独立 `roundtrip_git=` 行，不改变 `cases=`。
   实现轮若把 G1 计入 cases，需同步改 §4.1/§4.4 的期望值（Lead 回填）。
3. 断言只用 **exit code + stdout/stderr 正则 + `rev-parse` 的 64 hex 等值 + 文件内容 + pack 文件 SHA-256**，
   不解析「人类可读长句」之外的格式；所有命令都经 `& $cli @args 2>&1` 捕获（同 smoke.ps1 的 `Run`）。
4. 临时目录在 `finally` 清理（失败也清），`-Keep` 时打印路径供排查。

**git 缺失跳过策略（brief 重点）**：

1. **git 不是必需依赖**：R1–R10 全绿即 `roundtrip=ok cases=10`，退出码 0；
   git 只影响 G1 的 `roundtrip_git=` 行。
2. **解析顺序**：先 `Get-Command -Name 'git.exe' -CommandType Application`（PATH），
   再回退 `C:\Program Files\Git\cmd\git.exe`（与 [vcs_oracle.ps1:180-203](../../ai/code-package/validation/vcs_oracle.ps1) 同一模式）。
3. **缺失行为**：打印 `roundtrip_git=skipped reason=git not found`，**不报错、不失败、不重试**、退出码仍 0；
   `-SkipGit` 可强制跳过（无 git 的 CI 无需探测）。
4. **存在但失败**：`export-git` 非 0、git log 条数不匹配、`git fsck` 非 0 → `roundtrip_git=fail detail=...`，
   最终 `roundtrip=fail` exit 1（可选依赖失败 ≠ 可忽略）。
5. **不安装/不下载 git、不走网络**；git 只在 `%TEMP%` 的导出目录里跑，绝不针对 iwant 仓库执行。

**与 smoke 的分工**：smoke 只加 3 条**冒烟级** lease 断言（§4.2，跑得快、门禁必过）；
`roundtrip.ps1` 是完整矩阵（默认不并入 smoke、不新增 build 源、不改动作表），
由 Lead 决定是否纳入 tools/CI（§4.6 #9）。

### 2.7 3 条新增 smoke 断言（设计草案，由 Lead 落盘到 smoke.ps1）

建议放在 P132 的 `$vcsRepo21` 断言之后、最终汇总（[smoke.ps1:1866-1875](../../ai/code-package/validation/smoke.ps1)）
之前，新增独立夹具 `$vcsRepo22`（骨架同 `$vcsRepo21`）：

```powershell
$vcsRepo22 = Join-Path $env:TEMP ('vcsrepo22_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo22 | Out-Null
$vcsBare5 = Join-Path $vcsRepo22 'remote5.git'
$vcsClone5 = Join-Path $vcsRepo22 'clone5'
Push-Location $vcsRepo22
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'p133-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'p133 c1')
$r = Run @('vcs', 'init', '--bare', $vcsBare5); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)
$r = Run @('vcs', 'push', 'origin', 'master')
$r = Run @('vcs', 'clone', $vcsBare5, $vcsClone5)
Push-Location $vcsClone5
$r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)
Set-Content -Path 'a.txt' -Value 'p133-two' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'p133 c2')
$r = Run @('vcs', 'push', 'origin', 'master')
Pop-Location
$r = Run @('vcs', 'fetch', 'origin')                       # tracking = c2
$r = Run @('vcs', 'reset', '--hard', (($r.Out | Select-String 'vcs_rev=').Line))  # 回到 c1（或用 c1 oid）
Set-Content -Path 'a.txt' -Value 'p133-three' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'p133 c3 diverged')
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')
Check 'vcs push force-with-lease non-ff' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master from=[0-9a-f]{64} to=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')   # tracking 仍 c2、远端已 c3 → stale
Check 'vcs push force-with-lease stale' ($r.Code -ne 0 -and $r.Out -match 'stale lease') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'push', 'origin', '--all', '--force-with-lease')
Check 'vcs push force-with-lease combination' ($r.Code -ne 0 -and $r.Out -match 'unknown option: --force-with-lease') "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo22 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue
```

> 三条断言的**语义**固定：① lease 允许一次 non-ff（从 `from=<旧>` 到 `to=<新>`）；② 同一次会话里
> tracking 未刷新 → 第二次 lease = stale 拒绝（也验证「push 不更新 tracking」的冻结语义）；
> ③ `--all` 组合被解析层拒绝。最终标签/文本/落点以 Lead 落盘的 smoke.ps1 为准
> （`<!-- LEAD: smoke 610+3=613 -->`；若实现轮断言数不同，请回填实际数与原因）。

### 2.8 不变式（冻结面）

1. **不带选项的单分支 push**：输出行、退出码、non-ff 判定、对象复制计数、HEAD 行为**逐字节不变**。
2. **`--all`/`--tags`**：解析、逐 ref 拒绝、汇总失败行（`vcs_push=fail ... failed=F`）全部不变；lease 不可组合。
3. **对象传输**：push 仍只写 loose、不写/不重写/不 repack 远端 `objects.pack`（P132 策略冻结）；
   fetch/clone 的对象枚举与 fail-closed 行为不变。
4. **refs 语义**：`update_ref_atomic` 的 lock+rename+reflog 顺序不变；本轮的 lease 检查**不改变** refs 层代码。
5. **help 其余行**：除 push 段（+1 行、第 222 行加选项）外 76 行不变；`help` 总行 77。
6. **命令面**：无新子命令、无新动作/枚举、`vcs`=BIT20、`CODE_ACTION_COUNT`=21 不变；不新增 `.cpp`（build 39 源）。
7. **capability**：35 条条目数不变，只追加 note。
8. **roundtrip.ps1**：独立脚本、默认不进 smoke、不要求 git/网络；缺失 git 时 exit 0。

---

## 3. 使用示例

> 夹具均在 `%TEMP%` 的临时 `.code` 仓库，**不触碰工作区、不执行 git**。§3.1/§3.2/§3.6 为 2026-12-01
> P132 末实测；§3.3/§3.4/§3.5 为 P133 设计预期输出（实现轮落地后由 Lead 校正）。
> 命令中的 `<oid>` 为 64 hex 小写缩写示意。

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
Pop-Location
& $exe vcs clone $B $C                               # vcs_clone=ok ... refs=1 objects=3 files=1
```

### 3.1 普通 fast-forward push：不变

```powershell
Push-Location $A
Set-Content a.txt 'two' -NoNewline
& $exe vcs add a.txt; & $exe vcs commit -m c2
& $exe vcs push origin master
# 预期（与 P118 完全一致）：
#   vcs_push=ok remote=origin branch=master from=<c1> to=<c2> objects=3     exit 0
Pop-Location
```

### 3.2 非快进 + 不带选项：拒绝（P118 冻结面）

```powershell
# C 从 c1 提交 c2' 并（在 B 已前进到 c2 后）推回：
Push-Location $C
& $exe vcs remote add origin $B
& $exe vcs fetch origin
Set-Content a.txt 'c2-other' -NoNewline
& $exe vcs add a.txt; & $exe vcs commit -m "c2 other"
& $exe vcs push origin master
# 预期（P132 末实测）：
#   vcs_error: non-fast-forward                                             exit 1
Pop-Location
```

### 3.3 fetch 后 `--force-with-lease`：允许一次非快进（P133 新增）

```powershell
Push-Location $C
& $exe vcs fetch origin
# 预期：vcs_fetch=ok remote=origin refs=1 objects=... tags=0 pruned=0
& $exe vcs rev-parse refs/remotes/origin/master
# 预期：vcs_rev=<远端当前 oid>（这就是 lease 的期望值）
& $exe vcs push origin master --force-with-lease
# 预期：vcs_push=ok remote=origin branch=master from=<远端旧值> to=<本分支 tip> objects=<N>   exit 0
```

### 3.4 stale lease：fetch 之后远端又前进 / tracking 未刷新 → 拒绝

```powershell
# 场景 A：别人（另一个工作仓）在 A fetch 之后又推了 c4，A 的 tracking 仍停在 c3
Push-Location $C
& $exe vcs push origin master --force-with-lease
# 预期（期望 tracking 值 != 远端当前值）：
#   vcs_error: stale lease: refs/heads/master expected=<c3> remote=<c4>     exit 1
# 远端 ref/对象均未改变；重新 `vcs fetch origin` 后再决定是否覆盖。

# 场景 B：远端分支已被删除（expected 有、remote 无）：
#   vcs_error: stale lease: refs/heads/<branch> expected=<oid> remote=none  exit 1
```

### 3.5 没有 tracking ref（从未 fetch / clone 不配置 remote）→ 拒绝

```powershell
# 新 clone 出来的仓没有 remote 配置与 refs/remotes；直接 lease push：
& $exe vcs remote add origin $B
& $exe vcs push topic --force-with-lease
# 预期（远端已有 topic、本地没有 refs/remotes/origin/topic）：
#   vcs_error: stale lease: refs/heads/topic expected=none remote=<oid>     exit 1
# 先 `vcs fetch origin` 让 tracking 就位再推。
```

### 3.6 选项误用矩阵（解析层拒绝，零副作用）

```text
push origin --all --force-with-lease   -> vcs_error: unknown option: --force-with-lease + usage   exit 1
push origin --tags --force-with-lease  -> vcs_error: unknown option: --force-with-lease + usage   exit 1
push origin master --force             -> vcs_error: usage: push <remote> <branch> [--force-with-lease] | ...  exit 1
push origin master --force-if-includes -> vcs_error: usage: push <remote> <branch> [--force-with-lease] | ...  exit 1
push origin --force-with-lease master  -> usage（选项必须后置）                                   exit 1
push origin master --force-with-lease extra -> unknown option: extra + usage                      exit 1
```

### 3.7 roundtrip.ps1（落盘后）

```powershell
powershell -File ai/code-package/validation/roundtrip.ps1
# 预期：
#   roundtrip_case=R1 ok ... roundtrip_case=R10 ok
#   roundtrip_git=skipped reason=git not found     （无 git 环境；有 git 时为 roundtrip_git=ok）
#   roundtrip=ok cases=10                          exit 0

powershell -File ai/code-package/validation/roundtrip.ps1 -Keep -SkipGit
# 保留 %TEMP%\code_roundtrip_<guid>\ 现场；强制跳过 git，只跑 R1–R10。
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | <!-- LEAD: build 0/0 sources=39 --> |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | <!-- LEAD: [build_gen] ok --> |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=613 fail=0**（610 + 3 条 P133 断言，§4.2） | <!-- LEAD: smoke 610+3=613 --> |
| `roundtrip.ps1`（§2.6，落盘后） | `roundtrip=ok cases=10`（git 缺失不失败） | <!-- LEAD: roundtrip=ok cases=10 --> |
| `vcs help` | **77 行**（76 + 1 条 push 续行） | <!-- LEAD: help 77（若实现轮不改 help 则回填 76 并说明） --> |
| action_diff | 动作表/枚举不变（`vcs`=BIT20、`CODE_ACTION_COUNT`=21） | <!-- LEAD: action_diff ok，表不变 --> |
| capability | **35/35/0/0**（只追加 note，条目数不变） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01，§4.5） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=135 links=2894`（本文档轮实测，2026-12-01；Lead 集成后复跑 <!-- LEAD: doc_links=ok files=135 links=2894 -->） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | <!-- LEAD: POSIX 0 error --> |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式/对象 oid 无回归（P133 不改对象格式） | <!-- LEAD: vcs_oracle=ok 或 skipped --> |
| 自测（lease 矩阵 S1–S12） | §4.3 全部符合预期 | <!-- LEAD: 自测 PASS=N/N，见 §4.3 --> |
| 一致性/对拍 | §4.4 的 round-trip 矩阵 | <!-- LEAD: roundtrip=ok cases=10 --> |
| 基线校正 | 129 记的 help 74 与实测 76 差 2 行（本文 §0 第 11 条） | <!-- LEAD: 129 的 help 口径已校正为 76 --> |

### 4.2 3 条新增 smoke 断言（设计草案，由 Lead 落盘到 smoke.ps1）

§2.7 的三条断言：① `vcs push force-with-lease non-ff`（exit 0，`vcs_push=ok ... from/to`）；
② `vcs push force-with-lease stale`（exit 1，`stale lease`）；③ `vcs push force-with-lease combination`
（exit 1，`unknown option: --force-with-lease`）。夹具 `$vcsRepo22` 隔离在 `%TEMP%`，
断言后删除目录并清理 `VCS_AUTHOR_*` 环境变量；**既有 610 条断言的期望值不修改**。

`<!-- LEAD: 3 条断言的最终标签/文本/落点以 smoke.ps1 落盘为准（610+3=613）；若断言数量不同，请回填实际数与原因 -->`

### 4.3 自测矩阵（可复现，PowerShell，全部在 `%TEMP%`；由实现轮/Lead 执行并回填）

| 编号 | 场景 | 期望 |
| --- | --- | --- |
| **S1** | lease 匹配 + 远端旧值在后（b 为 a 祖先）：允许 non-ff | exit 0，`from=<a> to=<b>`，远端 ref 更新 |
| **S2** | lease 匹配 + 实际是 fast-forward | exit 0，行为与不带选项一致（不因 lease 改变输出） |
| **S3** | lease 匹配 + `old == new`（无操作） | exit 0，`from == to`，无 ref 写（既有跳过逻辑） |
| **S4** | stale（expected 落后远端一个提交） | exit 1，`stale lease ... expected=<旧> remote=<新>`；远端 ref 不变 |
| **S5** | stale（expected 领先远端 / 远端被删除） | exit 1，`expected=<oid> remote=none`；不重建分支 |
| **S6** | stale（tracking 不存在、远端存在） | exit 1，`expected=none remote=<oid>`；远端不变 |
| **S7** | 双 none（远端与 tracking 都没有） | exit 0，`from=none`，创建分支（等价既有新建语义） |
| **S8** | 远端只有 packed-refs（P130 场景） | lease 的 expected/actual 都从 packed 正确读出；行为同 S1/S4 |
| **S9** | 本地 tracking 在 packed-refs 里（手工构造） | expected 由 P130 合并读正确得到（loose-only 实现会误判 stale） |
| **S10** | `--all --force-with-lease` / `--tags --force-with-lease` | exit 1，unknown option/usage；远端 refs 集合不变 |
| **S11** | 裸 `--force` / `--force-if-includes` / 选项前置 / 多余参数 | 全部 exit 1（usage/unknown option），零远端写 |
| **S12** | 无选项 non-ff 回归（P118 冻结面） | exit 1 `vcs_error: non-fast-forward`；输出与 P132 逐字节一致 |

### 4.4 一致性/round-trip（`roundtrip.ps1` 落盘后执行；由 Lead 回填）

1. **对象一致性**：R2 clone 后 `vcs cat-file -t/-s` 与源仓同 oid；`vcs verify` 全绿
   （`copy_into` 已重哈希，等价于内容地址对拍）。
2. **refs 一致性**：R1/R5/R6 后远端 `rev-parse` 与输出 `to=` 严格相等；stale 后远端 ref 不变；
   `refs/remotes/*` 只由 fetch 更新（push 不更新，验证冻结语义）。
3. **文件一致性**：R2/R10 的 worktree 文件内容逐字节与源一致；`status --porcelain` 为空。
4. **pack 不变性**：R10 对远端 `objects.pack`/`objects.pack.idx` 前后取 SHA-256，必须不变；
   新对象以 loose 出现（P132 冻结面）。
5. **可选 git 对拍（G1）**：`vcs export-git` 产物交给真实 git 2.45.2 做 `log`/`fsck`；
   git 缺失 → `roundtrip_git=skipped`，不影响 `roundtrip=ok`。
6. **结果行**：`<!-- LEAD: roundtrip=ok cases=10 -->`（或实际 cases 数）。

### 4.5 文档轮证据（2026-12-01，P132 末基线）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 基线行数 | `remote.h` **129**、`remote.cpp` **1,568**、`refs.h` **114**、`refs.cpp` **1,212**、`code_vcs.cpp` **1,533**、`code_vcs.h` **353**、`pack.h` **189**、`pack.cpp` **2,998** | 逐文件 `(Get-Content).Count` 实测 |
| smoke 断言 | **610** 条（1,875 行；P132 夹具 `$vcsRepo21` 在尾部） | 静态计数 `Check` |
| build 源 | **39 源**（[build.ps1](../../ai/code-package/validation/build.ps1) 73 行） | 静态计数 |
| `vcs help` | **76** 行（`code_cli.exe` 实测；129 记 74，差 2 行见 §0 第 11 条） | `code_cli.exe vcs help` 计数 |
| `code_cli.exe` | 2026-12-01 13:28:28（P132 末） | 文件时间戳 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0` | 本文档轮实测（§4.1） |
| 现状：non-ff | exit 1 `vcs_error: non-fast-forward` | §1.2 `%TEMP%` 隔离实测 |
| 现状：lease/force 选项 | `push origin master --force-with-lease` / `--force` → exit 1 usage；`--all --force-with-lease` → unknown option | §1.2 实测 |
| 现状：tracking | fetch 后 `refs/remotes/origin/master` = 远端 tip，但无覆盖路径 | §1.2 实测 |
| roundtrip.ps1 | **未落盘**（本文写作时）；§2.6 为契约草案 | 目录列表实测 |
| 实现/自测证据 | <!-- LEAD: smoke 613 + 自测 S1–S12 + roundtrip=ok cases=10 --> | — |

### 4.6 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. 官方 `smoke.ps1` 复跑确认 **pass=613 fail=0**（若 3 条断言未落盘则回填实际数与原因）；
3. `vcs help` 行数确认 **77**（若实现选择不改 help 则回填 76 并说明）；
4. `action_diff`（动作表/枚举不变）与 POSIX 分支编译结果；
5. 自测 S1–S12 的实测输出（尤其 S4/S5/S6/S8/S9/S10）；
6. `stale lease` 的最终字段/文本与 §2.5 的偏差（smoke 断言需同步改）；
7. lease 解析的最终形态（选项是否确实后置、`args.size()>4` 的报错文本）与 §2.2 的偏差；
8. `roundtrip.ps1` 落盘后的实际 case 数/输出契约，以及是否纳入 tools/CI；
9. capability 只追加 note、条目数 35 的复核；
10. `capability_check.py` / `doc_links_check.py` / `vcs_oracle.ps1` 最终输出；
11. commit message（一行英文 ≤72 字符）与 tag（`code-package-p133`，是否推送由 Lead 定）；
12. [README.md](README.md) 文档索引（01–129 → 01–130，P133 行）与 **129 的 help 74 → 76 校正**由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **无裸 `--force`**：P133 只实现 `--force-with-lease`；`--force` 仍是未知选项（解析层 exit 1）。
   这是刻意的安全口径（§1.4），不是遗漏。
2. **无 `--force-if-includes`**：不检查「远端 tip 是否已进入本地 reflog 的已见集合」，
   本地看到的 lease 值仍可能被更复杂的并发场景绕过（git 用 `--force-if-includes` 强化 lease）。
3. **lease 仅单分支**：不与 `--all`/`--tags` 组合；没有 `--force-with-lease=<ref>[:<expect>]`
   逐 ref 形式；选项只能后置在 `<branch>` 之后（不是 git 的选项前置）。
4. **期望值依赖 fetch 更新**：`--force-with-lease` 的 expected 来自本地 `refs/remotes/<name>/<branch>`；
   push **成功也不更新** tracking（P118 既有语义），clone 也不复制 remote 配置/tracking。
   所以：**连续两次 lease push 之间必须 fetch**，否则第二次会被误判 stale（§3.4 场景 B 的镜像）。
   这是与 git 最明显的差异（git push 成功会更新 remote-tracking）。
5. **无并发 CAS 锁**：lease 是「读 expected → 读 actual → 比较 → 后面再写」，
   `update_ref_atomic` 只做 lock+rename，**不比对旧值**（[refs.cpp:761-837](../../src/code/code_vcs_refs.cpp)），
   所以检查与写入之间仍有窗口：两个进程同时 lease 同一分支时，后写者可能覆盖先写者
   （[remote.cpp:12-14](../../src/code/code_vcs_remote.cpp) 原话：*the old remote oid is read before the
   copy and is not re-checked under the lock (no CAS)*）。若要真正消灭窗口，需要 ref lock 内重读比较（P134 顺延）。
6. **stale 检查不写 reflog**：stale 失败不产生任何记录（与 git 的 stderr 一样只有一行错误）；
   lease 成功时的 reflog 行与普通 push 相同（`push <branch>`），不区分是否 lease。
7. **成功输出不区分 lease**：没有 `lease=...` 字段/行；审计依赖 help、失败文本与 roundtrip 矩阵。
8. **本地路径协议不变**：无网络 transport/认证/refspec 配置；lease 只对本地目录 remote 有意义。
9. **不自动回滚**：解析/检查失败零副作用；但更新阶段（对象已复制、ref 写失败）不回滚已复制对象，
   重跑幂等收敛（与既有 push 的 best-effort 一致）。
10. **roundtrip.ps1 本文写作时未落盘**：§2.6 为契约草案；实际文件、case 数、输出行由实现轮/Lead 落盘后回填。

---

## 6. P134 建议

1. **远程 packed 写入 + 自动 repack**：push 在远端已有 `objects.pack` 时，按 P121 writer
   「读旧包 → 合并新对象 → 原子替换」或写增量 pack，并在 push 后可选自动折叠；
   与 P132 冻结的「push 只写 loose、不重写远端 pack」是同一件事的下一步
   （[129 §6 #3](129-p132-fetch-prune-packed-objects.md)、[121-p124-deflate.md](121-p124-deflate.md)、
   [124-p127-export-git.md](124-p127-export-git.md)）。
2. **sha1 全链路**：当前 `.code` 是 SHA-256，git 互通靠 P126 `import-git` / P127 `export-git` 的
   20B↔32B 翻译映射；P134 把 SHA-1 做成**可配置的对象/refs/index/pack 全链路**（对象哈希、refs 值、
   reflog、index、pack 容器统一算法，往返不丢），为未来真实 git remote/网络协议铺路
   （[123-p126-gitpack-import.md](123-p126-gitpack-import.md)、[124-p127-export-git.md](124-p127-export-git.md)、
   [125-p128-git-index-export.md](125-p128-git-index-export.md)）。
3. **submodule / gitlink**：`160000` gitlink 对象映射（import/export 不丢）、`.gitmodules`、嵌套仓库、
   递归物化；远端传输层要能按 submodule 递归 fetch/clone（当前均为单仓）
   （[129 §6 #4](129-p132-fetch-prune-packed-objects.md)、[125-p128-git-index-export.md](125-p128-git-index-export.md)）。
4. **reflog expire**：当前 reflog 只追加、删除不写 `<old> <zero>` 记录、无过期清理；
   P134 实现 `reflog expire --expire=<time>`（可配默认 90 天）并与 `gc`/`gc --pack` 联动，
   让删除/改名/lease 覆盖都可追溯（[128 §6 #5](128-p131-ref-delete.md)、
   [129 §6 #9](129-p132-fetch-prune-packed-objects.md)、[116-p119-reflog-reset-gc.md](116-p119-reflog-reset-gc.md)）。

> **其余顺延（不占 P134 四条）**：ref lock 内重读旧值的 CAS（§5 #5）、`--force-with-lease=<ref>:<expect>`
> 与 `--force-if-includes`、`push --delete`/远端 ref 删除、`--dry-run`、push 后自动更新 tracking ref。
> 若 P134 只做上述四条，这些继续留在 P135+ 的建议池。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P133**（`push <remote> <branch> --force-with-lease`：expected 取本地 `refs/remotes/<name>/<branch>`、actual 取远端统一读，存在性+值匹配才允许 non-ff，stale 拒绝；仅单分支、不与 `--all`/`--tags` 组合；无裸 `--force`/`--force-if-includes`/逐 ref 形式；round-trip 固化为 `roundtrip.ps1`（10 引擎 case + 可选 git/缺失跳过）；help +1 行） |
| 实现提交 | <!-- LEAD: 一行英文 ≤72 字符 + commit hash --> |
| 修改（实现，写域外） | [code_vcs_remote.h](../../src/code/code_vcs_remote.h)（129 → 约 135：P133 契约注释/`missing behavior` 更正）；[code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp)（1,568 → 约 1,600：选项解析 + lease 读取/比较 + 错误面 + 顶部注释）；[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,533 → 约 1,534：help +1 行、usage 文本 ×3）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（610 → 613，+3 断言，Lead 落盘）；`roundtrip.ps1` 新增约 330–380 行。`code_vcs_refs.*` / `code_vcs.h` / `build.ps1` / 动作表不变（落盘后以 Lead 回填为准） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P133 force-with-lease/roundtrip`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/130-p133-force-with-lease.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=135 links=2894`（本文写出后实测，2026-12-01；Lead 集成后复跑） |
| build | <!-- LEAD: build 39 源 0 error / 0 warning；build_gen ok --> |
| smoke | <!-- LEAD: pass=613 fail=0（610+3） --> |
| roundtrip | <!-- LEAD: roundtrip=ok cases=10（git 路径/跳过） --> |
| help | <!-- LEAD: 77 行（76+1） --> |
| action_diff | <!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） --> |
| 实测（自测矩阵） | <!-- LEAD: S1–S12 PASS 数 + 关键输出 --> |
| 规模基线（P132 末） | remote.h 129、remote.cpp 1,568、refs.h 114、refs.cpp 1,212、code_vcs.cpp 1,533、code_vcs.h 353、pack.h 189、pack.cpp 2,998；help 76；smoke 610；build 39 源；capability 35/35/0/0 |
| 规模（P133 设计目标） | remote.h 约 135、remote.cpp 约 1,600、code_vcs.cpp 约 1,534、smoke 613、roundtrip.ps1 约 330–380 行；help 77；build 39 源；<!-- LEAD: 最终行数 --> |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；P132 末 `code_cli.exe`（2026-12-01 13:28:28）；git 2.45.2.windows.1（仅作 roundtrip 可选 oracle，本轮未对 iwant 仓库执行 git 写操作）；Zig clang（build 工具链） |
| commit（文档收口） | <!-- LEAD: 一行英文 ≤72 字符 --> |
| tag | `code-package-p133`（Lead 决定是否推送） |

---

## 附录 A：P133 契约速查

```text
push 单分支（语法/既有输出不变；新增一个选项与三类失败面）
  vcs push <remote> <branch> [--force-with-lease]
    1 parse：option 仅 args[3]；--all/--tags 不接受；其余形态 = unknown option/usage + exit 1
    2 find_repo / remote locate / auto init-bare（不变）
    3 local ref exists + resolve_rev → new_oid（不变）
    4 old = code_vcs_read_repo_ref(remote_code, "refs/heads/<branch>")   loose ∪ packed（P130）
    5 [lease] expected = code_vcs_read_repo_ref(this->repo_dir,
                 "refs/remotes/<name>/<branch>")                          loose ∪ packed
        expected/old 存在性与 oid 全等 → 继续；否则
        vcs_error: stale lease: <ref> expected=<oid|none> remote=<oid|none> + exit 1（零副作用）
    6 [!lease] ancestor guard（P118 不变）：old 不在 new 祖先集 → non-fast-forward + exit 1
    7 collect + copy objects（远端已有跳过；缺的写 loose；P132 冻结）
    8 update_ref_atomic(ref, new, old, ident, "push <branch>")；old==new 跳过（不变）
    9 remote unborn → HEAD 指向该分支（不变）
   10 vcs_push=ok remote=<r> branch=<b> from=<old|none> to=<new> objects=<copied>（逐字节不变）

lease 判定表
  E==A（均 found）        → 允许（可 non-ff）
  none == none            → 允许（新建分支）
  E!=A / none vs found / found vs none → stale 拒绝（exit 1）

--all / --tags（不变）
  逐 ref 政策（分支 non-ff 拒绝、tag 不可变）；不接受 --force-with-lease
  vcs_push=fail remote=<r> refs=<ok> failed=<fail>（exit 1）

roundtrip.ps1（新增，独立门禁；本文写作时未落盘）
  powershell -File ai/code-package/validation/roundtrip.ps1 [-Cli <exe>] [-Keep] [-SkipGit]
  R1 首推 / R2 clone / R3 fetch tracking / R4 non-ff 无选项拒绝 / R5 lease 允许 non-ff /
  R6 stale 拒绝 / R7 无 tracking+远端有拒绝 / R8 双 none 允许 / R9 选项误用 / R10 packed 远端回归
  G1 export-git → git log/fsck（可选）
  roundtrip=ok cases=10（exit 0）；git 缺失 → roundtrip_git=skipped（不失败）
```

## 附录 B：P133 错误面速查（细节不逐字冻结）

```text
P133 新增（stderr，exit 1；发生在对象复制/远端写之前）
  vcs_error: stale lease: <ref> expected=<oid|none> remote=<oid|none>
  vcs_error: usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags
  vcs_error: unknown option: --force-with-lease        （--all/--tags 组合；文本沿用既有 unknown option）
  vcs_error: unknown option: <arg>                     （单分支多余参数/未知选项）

既有（不变，P0–P132 冻结）
  vcs_error: non-fast-forward                          （单分支 non-ff，不带 lease）
  vcs_error: unknown branch: <branch>
  vcs_error: unknown remote: <name>
  vcs_error: not a repository (no .code directory from <cwd>)
  vcs_push_ref=fail branch=<b> from=<old> to=<new> reason=non-fast-forward   （--all）
  vcs_push=fail remote=<r> refs=<ok> failed=<fail>     （--all/--tags）

判定口径
  lease 不匹配 = 显式错误（不降级、不静默跳过、不自动 fetch）；
  stale 是「用户可修复」的失败：重新 fetch 再看期望值；
  解析期误用 = usage/unknown option，同样零远端写。
```

## 附录 C：P132 → P133 对照

| 能力 | P132 末实现 | P133 实现 |
| --- | --- | --- |
| 单分支 non-ff 保护 | ancestor guard only（拒绝） | **默认不变**；lease 匹配时可覆盖 |
| 覆盖机制 | 无（`--force`/`--force-with-lease` 均 usage error） | **新增 `--force-with-lease`**（仅单分支） |
| lease 期望值来源 | 无 | 本地 `refs/remotes/<name>/<branch>`（loose∪packed） |
| 远端旧值读 | `code_vcs_read_repo_ref`（P130 统一读） | **复用同一读**（口径统一） |
| CAS / 锁内重读 | 无（[remote.cpp:12-14](../../src/code/code_vcs_remote.cpp)） | **仍无**（检查→更新窗口保留；§5 #5，P134 顺延） |
| 成功输出 | `vcs_push=ok ... from/to/objects` | **逐字节不变**（无新行） |
| 失败面 | non-ff / unknown branch 等 | +stale lease / 组合误用 / 无 tracking |
| help | 76 行 | **77 行（+1）** |
| smoke | 610 断言 | **613（+3）** |
| round-trip | 129 §4.4 一次性手工 | `roundtrip.ps1` 可复跑矩阵（10 case + 可选 git） |
| 动作表/枚举/build 源 | 不变 | **不变**（39 源，`vcs`=BIT20，`CODE_ACTION_COUNT`=21） |

## 附录 D：P133 交付口径（实现轮落盘后由 Lead 校正）

> 说明：本文是 P133 的**设计/契约文档**，实现由 P133 实现轮落盘、Lead 集成；本附录记录
> 「设计契约 → 最终实现」的差异，作为 §2 各段的注脚。实现轮落盘后请按最终代码校正本文并回填
> §4/§7 的 `<!-- LEAD: ... -->`。

**实现轮必须保住的契约**：

1. lease 只在单分支、选项后置的形态下生效；`--all`/`--tags` 组合、裸 `--force`、
   `--force-if-includes`、多余参数全部 exit 1 且零远端写；
2. expected 只从本地 `refs/remotes/<name>/<branch>` 读，actual 只从远端统一读（P130）读，
   两者**存在性 + oid** 全等才允许；不匹配 = `stale lease` exit 1，且发生在对象复制/ref 写之前；
3. 不带选项的单分支 push 输出/退出码/判定逐字节不变；`--all`/`--tags` 全不变；
4. 成功输出不新增行（`vcs_push=ok ... from/to/objects` 原样）；
5. 远端对象写侧仍只写 loose、不重写 pack（P132 冻结）；
6. help push 段 +1 行（76 → 77），其余 help 行不变；
7. capability 35 条只改 note；无新子命令/动作/`.cpp`（build 39 源）；
8. `roundtrip.ps1`：R1–R10 引擎 case + G1 可选 git；git 缺失打印
   `roundtrip_git=skipped reason=git not found` 且**不失败**；最终 `roundtrip=ok cases=10` exit 0。

**待校正清单**：

1. `stale lease` 的最终字段顺序/文本（`expected=`/`remote=` 是否保留、`none` 的写法）；
2. lease 解析的最终形态（`args.size()>4` 的报错文本、是否也接受其他等价写法）；
3. help 实际行数（目标 77）与 push 段文本；
4. smoke 三条断言的最终标签/文本/总条数（610+3=613）；
5. `roundtrip.ps1` 落盘后的真实 case 数、`roundtrip_git=` 行格式、是否 `-SkipGit`；
6. 自测 S1–S12 的实测输出（尤其 S4/S5/S6/S8/S9/S10）；
7. 实现文件最终行数与 §2.1/§7 设计目标的偏差（remote.h/remote.cpp/code_vcs.cpp）；
8. [code_vcs_remote.h](../../src/code/code_vcs_remote.h) 的 `missing behavior` 是否已删掉
   「no force/force-with-lease」整句并改成 P133 口径；
9. [129](129-p132-fetch-prune-packed-objects.md) 的 help 74 口径校正（实测 76）；
10. `doc/code-database/README.md` 索引（01–129 → 01–130）与 capability/门禁最终输出。
