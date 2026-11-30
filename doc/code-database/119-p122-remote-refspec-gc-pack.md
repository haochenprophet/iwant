# 119 P122：`fetch --tags/--prune` / `push --all/--tags` / `gc --pack`（refspec 起步 + 可达打包）

> **轮次**：P122 = [118 §6 #2/#3](118-p121-pack-verify.md) 的落地变体：把 remote 从「单分支 push、只传 loose、
> 无 tag ref」扩到**多引用（`--all`/`--tags`）与引用清理（`--prune`）**；把 gc 从「只删 loose」扩到
> **可达打包（`--pack`）**——可达遍历 → 删不可达 loose → 把剩下的（可达）loose 交给 P121 pack worker
> 追加进 `objects.pack` 并删 loose。仍然**不实现**网络协议、git 的 refspec 配置语法、git packfile/zlib/delta、
> **也不做 repack**（packed 的不可达对象仍不会被重写出去）。
> **任务**：P121 结束时 24 个 vcs 文件 **13,103 行**（`code_vcs.cpp` **1,324**、`code_vcs.h` **220**、
> `code_vcs_remote.cpp/h` **1,041/96**、`code_vcs_gc.cpp/h` **397/50**、`code_vcs_pack.cpp/h` **1,613/124**），
> 11 个 worker，**29 个业务子命令 + help**、`vcs help` **58 行**，smoke `Check` **573**，build/build_gen 源列表 **38**；
> remote 仍 `push <remote> <branch>`（单 ref）、fetch 对远端 tag 只计数不落 ref、无 prune
> （P121 版 [code_vcs_remote.cpp:686-893](../../src/code/code_vcs_remote.cpp)）；gc 只删 loose、不打包
> （[code_vcs_gc.cpp:311-380](../../src/code/code_vcs_gc.cpp)）。
> **写域**：本文只新增 `doc/code-database/119-p122-remote-refspec-gc-pack.md`；
> [capability.json](../../ai/code-package/validation/capability.json) 只在 `vcs-object-store` 的 note 末尾
> 追加 `; P122 remote refspec/tags + gc --pack`（条目数 35 不变）。
> `src/code/code_vcs*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P122 实现轮（remote2-worker）与 Lead 改，
> 本文不越界、只读校准。
> **P122 契约（实际落盘，Lead + remote2-worker，2026-12-01 06:09–06:10）**：
> (a) `fetch <remote> [--tags] [--prune]`：`--tags` 把远端 `refs/tags/*` 同步到本地 `refs/tags/*`
> （同 oid 跳过、不同 oid 冲突 → `tag conflict:` 且在写任何 local ref 之前失败）；`--prune` 删远端已不存在的
> 本地 `refs/remotes/<name>/*`（连同 reflog）；摘要行在 P118 前缀后追加 `tags=T pruned=P` 两个计数。
> (b) `push <remote> <branch>` 输出/语义逐字节不变；新增 `push <remote> --all` / `push <remote> --tags`
> （**不能同时给**）：**逐 ref 输出** `vcs_push_ref=ok|fail`，non-ff 分支/已存在且值不同的 tag **按 ref 拒绝但继续推其它 ref**，
> 有拒绝时以 `vcs_push=fail remote=<n> refs=<accepted> failed=<failed>` exit 1。
> (c) `gc [--dry-run] [--pack]`：`--pack` 在 P119 可达清理之后，把剩余（可达）loose 交给
> `Ccode_vcs_pack::cmd_pack({"pack","--prune"})`（stdout 重定向到 null 设备），对**累积** `objects.pack/idx`
> 追加并删 loose；输出单行 `vcs_gc=ok reachable=N pruned=P packed=K`；`--pack --dry-run` 不写不删、
> 报 projected 的 `pruned`/`packed`（普通 `--dry-run` 仍固定 `pruned=0`）。
> (d) packed 读取回退沿用 P121（loose 优先、pack 回退，[code_vcs_odb.cpp:815-821/1047-1071](../../src/code/code_vcs_odb.cpp)），
> P122 不改读取顺序；gc --pack 之后旧命令仍读 pack。
> (e) `vcs help` **58 → 64 行**（fetch +2、push +2、gc +2 行说明）；业务子命令 **29 不变**；
> `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；无新文件 → build 源列表 **38 不变**；smoke **573 → 578**（+5，Lead 落盘）。
> **证据（P121 基线，2026-12-01 05:57 快照，只读实测）**：24 个 vcs 文件 **13,103 行** ——
> `code_vcs.cpp` **1,324**、`code_vcs.h` **220**、`code_vcs_odb.cpp/h` 1,312/137、`code_vcs_refs.cpp/h` 658/71、
> `code_vcs_index.cpp/h` 1,115/82、`code_vcs_tree.cpp/h` 747/101、`code_vcs_commit.cpp/h` 497/73、
> `code_vcs_merge.cpp/h` 2,578/163、`code_vcs_remote.cpp/h` 1,041/96、`code_vcs_gc.cpp/h` 397/50、
> `code_vcs_status.cpp/h` 347/76、`code_vcs_diff.cpp/h` 229/52、`code_vcs_pack.cpp/h` 1,613/124；
> `run()` 业务分派 **29**（[code_vcs.cpp:99-158](../../src/code/code_vcs.cpp)）；`vcs help` **58 行**；
> smoke `Check` **573**（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)，1,634 行）；
> build/build_gen 源列表 **38**（[build.ps1:14-53](../../ai/code-package/validation/build.ps1)）；
> capability **35/35/0/0**。
> **P122 实现快照（remote2-worker 落盘，2026-12-01 06:09–06:10 只读核对）**：`code_vcs_remote.cpp`
> **1,041 → 1,392**（+351）、[code_vcs_remote.h](../../src/code/code_vcs_remote.h) **96 → 106**（+10）、
> [code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp) **397 → 496**（+99）、
> [code_vcs_gc.h](../../src/code/code_vcs_gc.h) **50 → 58**（+8）、
> [code_vcs.cpp](../../src/code/code_vcs.cpp) **1,324 → 1,330**（+6，help 6 行）、
> [code_vcs.h](../../src/code/code_vcs.h) **220 → 238**（+18，P122 注释段/Not implemented 改写）；
> `code_vcs_pack.*`/`code_vcs_refs.*`/`code_vcs_odb.*` 等 **18 个文件零改动**；
> 24 文件合计 **13,595 行**（+492）；`vcs help` **58 → 64 行**（[code_vcs.cpp:208-221](../../src/code/code_vcs.cpp)）；
> 业务分派 **29 不变**；无新增常量、无新 worker、无新 `.cpp`；**smoke 573 与官方 build 由 Lead 集成后回填**
> （§4.1、§4.5）。
> **输出契约**：P106–P121 的全部 `vcs_*` stdout/stderr 行、退出码、对象 oid、`.code/` 既有文件字节
> **全部冻结**，但 **fetch 摘要行是例外**：P122 在 P118 前缀 `vcs_fetch=ok remote=… refs=… objects=…` 之后
> **追加** `tags=<T> pruned=<P>` 两个字段（P118 smoke 的 `-match 'vcs_fetch=ok remote=origin refs='` 前缀断言
> 仍匹配，但逐字节比较会多出 ` tags=0 pruned=0`；见 §2.5/§5 #6）。单分支 push、普通 `gc`/`gc --dry-run`
> 的输出逐字节不变；`vcs help` 的 fetch/push/gc 三行被改写并扩为 6 行。

---

## 0. 结论摘要

1. **remote 补的是「引用面」不是「网络面」**：P122 不碰网络/认证，只把本地路径协议的引用同步补全：
   `fetch --tags`（远端 tag → 本地 `refs/tags/*`）、`fetch --prune`（删过期 `refs/remotes/<name>/*`）、
   `push --all`（全部本地分支）、`push --tags`（全部本地 tag）。
2. **tag 双向同步、冲突即拒绝**：fetch 的 tag 冲突**在复制对象与写任何 local ref 之前**预检
   （[code_vcs_remote.cpp:907-935](../../src/code/code_vcs_remote.cpp)），报 `tag conflict: <ref> local=… remote=…` exit 1；
   push 的 tag 冲突按 ref 拒绝（`vcs_push_ref=fail … reason=non-fast-forward`），不覆盖远端 tag。
3. **`push --all/--tags` 逐 ref 容错、不是 all-or-nothing**：每个 ref 独立判定/复制/更新，
   non-ff 分支或已存在不同值的 tag 被**单 ref 拒绝**，其它 ref 继续推；最后若 `failed>0` →
   `vcs_push=fail remote=<name> refs=<accepted> failed=<failed>` exit 1（已接受的 ref **不回滚**）。
4. **逐 ref 行只在 multi 模式出现**：单分支 `push <remote> <branch>` stdout 逐字节不变；
   multi 追加 `vcs_push_ref=ok branch=<b|tag t> from=<old|none> to=<new>` /
   `vcs_push_ref=fail branch=<b|tag t> from=<old> to=<new> reason=non-fast-forward`，
   摘要 `vcs_push=ok remote=<name> refs=<accepted> objects=<copied>`（无 mode 字段）。
5. **`fetch` 摘要追加两个计数**：`vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied> tags=<T> pruned=<P>`；
   `tags` = 远端 tags 总数（`--tags` 时；否则 0），`pruned` = 删除的过期 tracking ref 数（`--prune` 时；否则 0）。
   这是 P122 唯一被改写的「旧结果行」。
6. **`fetch --prune` 只清自己的命名空间**：只删 `refs/remotes/<name>/`（连同 `.code/logs/<ref>`），
   不碰 `refs/heads`、`refs/tags`、其它 remote；删除是直接 `remove()`（无 ref lock），失败即 exit 1。
7. **`gc --pack` = 可达清理 + 追加式打包，不是 repack**：先按 P119 删不可达 loose，再把剩余（可达）loose
   交给 P121 pack worker（`cmd_pack --prune`），对象**追加**进累积 `objects.pack`/`.idx` 后删 loose。
   **旧 pack 中不可达记录不会被清掉**（P121 §5 #10 未修复，是 P123 的 repack 建议）。
8. **`gc --pack` 只输出一行**：`vcs_gc=ok reachable=N pruned=P packed=K`（`K` = 交给 pack worker 的 loose 对象数，
   不是容器总数）；pack worker 的 stdout 在调用期间被重定向到 null 设备，`vcs_pack=ok …` 不会混进来；
   其 stderr（如 `corrupt pack:`）照常输出。
9. **`gc --pack --dry-run` 报 projected 计数**：`vcs_gc=ok reachable=N pruned=P packed=K dry_run=1`
   （`pruned` 是**预计**删除数，与普通 `--dry-run` 固定的 `pruned=0` 不同——只在 `--pack` 时改变）。
10. **读取路径不变**：P121 的 loose 优先 / pack 回退（[code_vcs_odb.cpp:1047-1071](../../src/code/code_vcs_odb.cpp)）
    是 P122 的全部前提——gc --pack 后 `cat-file`/`log`/`checkout`/`status`/`diff`/`rev-parse` 输出零改动，
    gc 自己的可达遍历、push 的本地对象收集（含 packed 本地仓库）也自动能读 packed 对象。
11. **不新增子命令**：业务子命令 29 不变、`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、无新 `.cpp` →
    build/build_gen 源列表 38 不变；只改 remote/gc 两个 worker + 命令层 help 与声明注释。
12. **本轮不做**（P123+，见 §5/§6）：网络传输/认证、refspec 配置/通配、packed-refs、git packfile/zlib/delta、
    `--force`/`--force-with-lease`、`push --prune/--delete`、tag 删除/覆盖、`--all --tags` 组合、
    **repack / packed 不可达对象清理**、reflog expire/宽限期、submodule、`count-objects`。

---

## 1. 背景

### 1.1 P121 之后：对象能打包了，remote 的引用面与 gc 的打包面没跟上

P121 给对象库加了自研容器 `VSPK`/`VSPI` 与 `pack`/`unpack`/`verify` 三个子命令，并让 odb 变成
「loose 优先、pack 回退」；但 **remote 仍只懂 loose、只懂单 ref**，**gc 仍只删 loose、不打包**：

| 面 | P121 现状 | 证据 |
| --- | --- | --- |
| `fetch` 语法 | 恰好 2 个参数 `fetch <remote>`，无 `--tags`/`--prune` | P121 版 [code_vcs_remote.cpp:707-711](../../src/code/code_vcs_remote.cpp) |
| `fetch` 对象 | 复制远端**全部 loose**（逐对象复算 oid），扫不到 `objects.pack` | P121 版 [:336-384](../../src/code/code_vcs_remote.cpp) |
| `fetch` ref | 每个远端 `refs/heads/*` → 本地 `refs/remotes/<name>/<branch>`；`refs/tags/*` **只读计数**、不落 ref；无 prune | P121 版 [:739-761](../../src/code/code_vcs_remote.cpp) |
| `fetch` 输出 | 一行 `vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<M>`，无逐 ref 行 | P121 版 [:762](../../src/code/code_vcs_remote.cpp) |
| `push` 语法 | 恰好 3 个参数 `push <remote> <branch>`（单 ref） | P121 版 [:791-796](../../src/code/code_vcs_remote.cpp) |
| `push` 策略 | fast-forward only（远端 oid 必须是新 tip 祖先，否则 `vcs_error: non-fast-forward`） | P121 版 [:865-874](../../src/code/code_vcs_remote.cpp) |
| tracking ref 删除 | 无（refs 层没有 delete/rename） | [code_vcs_refs.h:35](../../src/code/code_vcs_refs.h) |
| `gc` | 只遍历 refs/HEAD/reflog 的可达闭包并删**不可达 loose**；`--dry-run` 只报 `reachable`，`pruned` 固定 0 | P121 版 [code_vcs_gc.cpp:311-380](../../src/code/code_vcs_gc.cpp) |
| pack 能力 | `Ccode_vcs_pack` 已有「loose → 容器」「容器 → loose」「整包校验」内核；`pack` 收全部 loose + 旧 pack 记录（累积容器），**不做可达筛选**，无 loose 时报 `no objects to pack` | [code_vcs_pack.h:77-119](../../src/code/code_vcs_pack.h)、[code_vcs_pack.cpp:1209-1379](../../src/code/code_vcs_pack.cpp) |
| odb 读取 | `has_object`/`read_object` 已 loose 优先、pack 回退（P121） | [code_vcs_odb.cpp:815-821](../../src/code/code_vcs_odb.cpp)、[:1047-1071](../../src/code/code_vcs_odb.cpp) |
| 门禁 | smoke **573**；build/build_gen **38 源**；capability **35/35/0/0** | [smoke.ps1](../../ai/code-package/validation/smoke.ps1)、[build.ps1:14-53](../../ai/code-package/validation/build.ps1) |

**结论**：P121 之后「对象能不能打包」已有答案（能，自研容器），但 git 的日常闭环仍缺两块：

1. **引用同步**：只能推一个分支；拉取时远端 tag 只是计数；远端删掉的分支会在本地留下永久过期的
   `refs/remotes/<name>/<branch>`。这三件事决定 push/fetch 是否可用，且**不依赖网络与 pack 格式**。
2. **打包闭环**：`pack` 是「全量 loose 容器化」，不是 gc——它不筛可达，无 loose 时报错，且 packed 之后
   不可达对象再也删不掉（P121 §5 #10）。P122 让 gc 先做可达清理、再把剩余 loose 打包，是
   **复用 P119 遍历 + P121 容器内核**的最小闭环。

### 1.2 git 对照面（P122 只取语义骨架，不实现格式/协议）

| git 面 | git 语义 | P122 落地 | 差异（§5） |
| --- | --- | --- | --- |
| fetch refspec | `remote.<name>.fetch` 配置 `+refs/heads/*:refs/remotes/<name>/*`，支持通配/强制/多行 | 固定映射：远端 `refs/heads/*` → `refs/remotes/<name>/*` | 无配置语法、无通配、无强制位 |
| `git fetch --tags` | 额外抓 `refs/tags/*` 并写入本地 `refs/tags/*`（不覆盖同名本地 tag） | 同语义；冲突时**整个 fetch 在写任何 ref 前失败** | 无 `--no-tags`、无 tag 覆盖 |
| `git fetch --prune` | 删掉远端已不存在的 remote-tracking ref | 只删 `refs/remotes/<name>/*`，reflog 一并删 | 不 prune tags/本地分支；无 `--prune-tags` |
| `git push --all` | 推所有本地分支（refspec 快捷方式） | 逐个分支：non-ff 拒绝该 ref、其它继续，最终 exit 1 | 无 `--atomic`；已推 ref 不回滚 |
| `git push --tags` | 推所有本地 tag | 逐个 tag：同名不同值拒绝该 ref、其它继续 | 无 `--force`、无删除；`--all --tags` 不能组合 |
| `git push` non-ff | 默认拒绝（需 `--force`/`--force-with-lease`） | 默认拒绝 | 无 force 家族 |
| `git gc` / `git repack -ad` | repack 可达对象、prune 不可达*、reflog expire、packed-refs、commit-graph | 可达清理 + 剩余 loose **追加**进累积 pack + 删 loose | **无 repack**（packed 不可达保留）、无 reflog expire/宽限期、无 packed-refs/压缩/delta |
| `git count-objects -v` | 统计 loose/pack 数量与体积 | 不做 | `packed=K` 只是本次打包数（§6 #5） |

### 1.3 为什么 P122 选「refspec/tags + gc --pack」

1. **remote 的缺口是引用面**：P118 的本地路径协议、对象复制、non-ff 判定都已成立，缺的是
   「一条命令同步一组 ref」和「引用清理」；成本远低于网络协议，且能立刻用 smoke 做状态断言
   （远端 refs 文件、本地 tracking ref、tag ref 可见）。
2. **gc 的缺口是打包闭环**：P121 已有容器内核，但 `pack` 不是 gc（不筛可达、无 loose 报错、不能清
   packed 不可达对象）。`gc --pack` = P119 可达遍历 + P121 `cmd_pack --prune`，是改动最小、复用最大的
   闭环；真正的 repack 留到 P123（§6 #1）。
3. **两者共用同一套语义**：push/fetch 的引用集与 gc 的根集都是 refs；`gc --pack` 之后 remote 的行为
   （push 源仓库、fetch 目标）需要 packed 读取回退兜底——这正是 §2.6 显式记录的依赖面。
4. **网络/压缩/delta 继续后置**：它们分别需要协议设计（pkt-line/协商/认证）与 inflate/delta 链实现，
   规模远大于本轮；P123 建议里继续排队（§6）。

### 1.4 本轮范围与非目标

**范围**：`fetch --tags`/`--prune`、`push --all`/`--tags`、`gc --pack`/`--dry-run` projected 计数、
逐 ref 输出、help 6 行、capability note 追加、本文档。

**非目标**：网络传输/认证/TLS、refspec 配置语法与通配、`pull`/`ls-remote`/`FETCH_HEAD`、
packed-refs、git `.pack`/`.idx` 读写、zlib/delta 压缩、`--force`/`--force-with-lease`、
`push --prune`/`--delete`、tag 删除/覆盖、`--all --tags` 组合、**repack**、reflog expire/宽限期、
submodule、`fetch --depth`、多 pack/multi-pack-index、`count-objects`、`gc --auto`。

---

## 2. 设计

### 2.1 文件布局与类图（P122 实现快照，2026-12-01 06:09–06:10）

**不新增文件、不新增子命令、不新增常量**；P122 只扩 remote/gc 两个 worker 与命令层 help/注释：

| 组件 | P121 基线 | P122 变化 |
| --- | --- | --- |
| `Ccode_vcs_remote`（[code_vcs_remote.h](../../src/code/code_vcs_remote.h)） | `remote/fetch/push/clone` 单 ref，96 行 | `cmd_fetch` 加 `--tags/--prune`、`cmd_push` 加 `--all/--tags`（106 行）；新增 helper：`collect_object`（tag 感知遍历）、`tag_target`、`read_ref`、`delete_ref`、`remove_empty_parents` |
| `Ccode_vcs_gc`（[code_vcs_gc.h](../../src/code/code_vcs_gc.h)） | `cmd_gc [--dry-run]`，50 行 | `cmd_gc [--dry-run] [--pack]`（58 行）；include `code_vcs_pack.h`，用 `vcs.pack.cmd_pack` + stdout 重定向（不持有 pack 指针） |
| `Ccode_vcs_pack`（[code_vcs_pack.h](../../src/code/code_vcs_pack.h)） | `pack/unpack/verify`，124 行 | **零改动**：gc --pack 直接调用既有 `cmd_pack({"pack","--prune"})` |
| `Ccode_vcs_refs`（[code_vcs_refs.h](../../src/code/code_vcs_refs.h)） | 无 delete | **零改动**：fetch --prune 的删除 helper 放在 `code_vcs_remote.cpp`（直接 `remove()` ref/reflog） |
| `Ccode_vcs`（[code_vcs.cpp](../../src/code/code_vcs.cpp)） | 29 分派 + 58 行 help，1,324 行 | 分派不变；help **58 → 64 行**（+6），文件 1,330 行 |
| `Ccode_vcs` 头注释（[code_vcs.h](../../src/code/code_vcs.h)） | 220 行 | 238 行（P122 注释段 + Not implemented 改写） |

```text
Ccode_vcs（命令层：run/help/29 个子命令/merge 引擎）
  ├─ Ccode_vcs_odb    odb      对象字节/oid/文件助手（P121 起 loose 优先 + pack 回退）
  ├─ Ccode_vcs_refs   refs     ref 路径/lock+rename/reflog（P122 无改动）
  ├─ Ccode_vcs_remote remote   fetch/push/clone（P122：--tags/--prune/--all/逐 ref）
  ├─ Ccode_vcs_gc     gc       cmd_gc + 可达遍历（P122：--pack → 调 vcs.pack.cmd_pack）
  ├─ Ccode_vcs_pack   pack     cmd_pack/unpack/verify（P122 无改动，被 gc 复用）
  └─ …（index/tree/commit/merge/status/diff）
```

**数据流（gc --pack）**：

```text
gc: refs/heads + refs/tags + refs/remotes + HEAD + reflogs
      │  (P119 walk，经 odb 回退可读 packed)
      ▼
   reachable map
      ├─ prune 不可达 loose（P119 内核；--dry-run 只计数）
      ├─ packed = loose_objects - pruned        (剩余 loose 数，全可达)
      └─ packed>0 且非 dry-run：
             vcs.pack.cmd_pack({"pack","--prune"})   stdout → 空设备
               ├─ 校验既有 objects.pack（P121 累积容器；损坏 → corrupt pack）
               ├─ 旧记录原样保留 + 新 loose 追加（单文件累积 pack）
               ├─ 两次 rename 落盘 pack/idx
               └─ 删除已打包 loose + 空 fan 目录
      ▼
   vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]
```

### 2.2 `vcs fetch [--tags] [--prune]` 语义

1. **语法与解析**（[code_vcs_remote.cpp:846-876](../../src/code/code_vcs_remote.cpp)）：
   `fetch <remote> [--tags] [--prune]`；选项可出现在任意位置（先收集 flag，再取唯一位置参数）。
   - 未知选项 → `vcs_error: unknown option: <opt>` + `vcs_error: usage: fetch <remote> [--tags] [--prune]` exit 1；
   - 缺 remote 或第二个位置参数 → 仅 usage，exit 1；
   - `find_repo`/remote 名/`find_remote`/`locate` 守卫与 P118 完全相同（[:877-899](../../src/code/code_vcs_remote.cpp)），
     旧错误文本不变。
2. **执行序（实际代码顺序）**：
   1. 读远端 `refs/heads/*` 与 `refs/tags/*`（[:903-904](../../src/code/code_vcs_remote.cpp)）；
   2. **[--tags] 冲突预检**（[:905-935](../../src/code/code_vcs_remote.cpp)）：对每个远端 tag：
      - 非法 ref 名 → `vcs_error: invalid remote tag ref: <ref>` exit 1；
      - 本地不存在 → 记入 `tags_to_write`；
      - 本地存在且 oid 相同 → 跳过（不报错、无输出）；
      - 本地存在但 oid 不同 → `vcs_error: tag conflict: <ref> local=<sha> remote=<sha>` exit 1；
      - 读本地 tag 失败 → `vcs_error: can not read local tag: <ref>` exit 1；
      - **此步在任何对象复制与任何 local ref 写之前**，冲突时整个命令零写。
   3. 复制远端全部 loose 对象（`code_vcs_remote_scan_objects` + `copy_into`，每个对象复算 SHA-256 与 oid 比对，
      [:936-937](../../src/code/code_vcs_remote.cpp)）；
   4. 更新 `refs/remotes/<name>/<branch>`（P118 原逻辑逐字保留：oid 未变跳过，
      `update_ref_atomic` + reflog `fetch <name>`，[:940-955](../../src/code/code_vcs_remote.cpp)）；
   5. **[--tags] 写本地 tag**（[:956-967](../../src/code/code_vcs_remote.cpp)）：只写 `tags_to_write` 中的**缺失** tag：
      - 写前 `odb.has_object(tag_oid)`；缺失 → `vcs_error: remote tag object missing (run unpack on the remote): <ref>` exit 1
        （对象只存在于 packed 远端的场景；**此时 tracking ref 已更新**，属部分写，§5 #8）；
      - `create_ref_locked(ref, oid)`（与 `vcs tag` 一样不写 reflog）；
   6. `if (sync_tags) tags_synced = tags.size();`（[:968](../../src/code/code_vcs_remote.cpp)）——
      **`tags=` 计数是远端 tags 总数，不是本次新写数**（相等而跳过的也算在内）；
   7. **[--prune]**（[:969-986](../../src/code/code_vcs_remote.cpp)）：`list_refs("refs/remotes/<name>")`，
      对每个本地 tracking ref，若远端 heads 里没有对应 `refs/heads/<branch>`：
      - `code_vcs_remote_delete_ref`（[:638-666](../../src/code/code_vcs_remote.cpp)）：删 ref 文件 → 清空父目录
        （停在 `refs/remotes`，不会爬出命名空间）→ 删 `.code/logs/<ref>` 并清空父目录（停在 `logs`）；
      - 删 ref 失败 → `vcs_error: can not remove ref: <path>`；删 reflog 失败 →
        `can not remove ref log: <path>`；均 return 1（此时前面的 ref 可能已删，无事务）；
      - `pruned` 计数。
   8. 摘要行（[:987-989](../../src/code/code_vcs_remote.cpp)）：
      `vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied> tags=<T> pruned=<P>`。
3. **`--tags` 的对象范围**：fetch 复制的是远端**全部 loose**（P118 行为），不是「仅 tag 可达对象」；
   tag 目标通常已随对象复制到位；只存在于远端 pack 的目标由第 5 步拒绝（并提示 unpack 远端）。
4. **`--prune` 的边界**：只清 `refs/remotes/<name>/`；**不**删 `refs/heads/*`、`refs/tags/*`、
   其它 remote 的 tracking ref；没有 `--prune-tags`；不写 `FETCH_HEAD`。
5. **不改 HEAD/index/工作区**（P118 契约不变）：fetch 只写对象库与 refs/reflog。
6. **失败原子性**（详见附录 B）：tag 冲突/非法 ref 在**零写**阶段失败；对象复制后若 tag 目标缺失、
   prune 删除失败、创建 tag ref 失败，会留下「tracking ref 已更新、tag/prune 部分完成」的中间态（无事务）。

### 2.3 `vcs push --all / --tags` 语义与 non-ff 策略

1. **语法与解析**（[code_vcs_remote.cpp:1034-1059](../../src/code/code_vcs_remote.cpp)）：
   - `push <remote> <branch>`：单分支，P118 行为/输出逐字节不变；
   - `push <remote> --all`：推全部本地 `refs/heads/*`；
   - `push <remote> --tags`：推全部本地 `refs/tags/*`；
   - `--all` 与 `--tags` **只能二选一**，且必须恰好 3 个参数；`push origin --all --tags` →
     `vcs_error: unknown option: --tags` + usage，exit 1；
   - 缺参/第二位置参数以 `-` 开头 → `vcs_error: usage: push <remote> <branch> | push <remote> --all | push <remote> --tags`；
   - `find_repo`/remote 名/`find_remote`/`locate`/bare 自动初始化与 P118 相同
     （[code_vcs_remote.cpp:1060-1097](../../src/code/code_vcs_remote.cpp)，`vcs_push_init=bare path=…`）。
2. **目标解析与空集**（[:1101-1113](../../src/code/code_vcs_remote.cpp)）：
   - `--all` → `list_refs("refs/heads")`；`--tags` → `list_refs("refs/tags")`；按名字排序（`std::map`）；
   - 空集 → `vcs_error: no local branches to push` / `no local tags to push` exit 1（**不是** no-op）；
   - 逐 ref 的 display 名：`--all` 用短分支名（`master`）；`--tags` 用 `tag <name>`（**含空格**，
     smoke/解析要按整段匹配）。
3. **逐 ref 判定（按排序顺序，每个 ref 独立）**：
   1. `code_vcs_remote_read_ref` 读远端同名 ref（缺失 → 空，[:590-611](../../src/code/code_vcs_remote.cpp)）；
      远端 ref 内容非法 → `vcs_error: invalid ref value: <ref>`，**整个命令立即失败**（不是 per-ref 容错）；
   2. old 存在且 != new 时：
      - `--all`：`collect_ancestors(new)` 判定 old 是否祖先；不是 → **该 ref 拒绝**（non-ff）；
      - `--tags`：tag 不可变，old != new 即**该 ref 拒绝**（同名 tag 已存在且值不同）；
   3. 拒绝 → `vcs_push_ref=fail branch=<display> from=<old> to=<new> reason=non-fast-forward`，
      `failed++`，`continue`（**其它 ref 继续推**；注意 tag 冲突也复用 `reason=non-fast-forward` 文本）；
   4. 接受 → `code_vcs_remote_collect_object`（tag 感知遍历：commit→tree/parents、tree→children、
      tag→target、blob 叶，[:457-546](../../src/code/code_vcs_remote.cpp)）→ `copy_into`（远端已有跳过、
      复算 oid）→ `objects += copied`；
   5. old != new 时写远端 ref：`--all` 用 `update_ref_atomic`（reflog `push <short>`）；
      `--tags` 用 `create_ref_locked`（新建远端 tag，**不写 reflog**，与本地 `vcs tag` 一致）；
   6. 标记 pushed、记录第一个 accepted ref（`head_pick`）、`accepted++`，打印
      `vcs_push_ref=ok branch=<display> from=<old|none> to=<new>`。
4. **远端 HEAD**（[:1169-1182](../../src/code/code_vcs_remote.cpp)）：仅 `--all` 且 `accepted>0` 且远端 HEAD
   unborn 时设置：若 `refs/heads/master` 被推则指向 master，否则指向第一个 accepted ref
   （等价于「plain push master」的优先行为）；`--tags` 不动 HEAD。
5. **结果与退出码**（[:1183-1189](../../src/code/code_vcs_remote.cpp)）：
   - 有拒绝：`vcs_push=fail remote=<name> refs=<accepted> failed=<failed>`，**exit 1**；
   - 全部接受：`vcs_push=ok remote=<name> refs=<accepted> objects=<copied>`，exit 0；
   - 两种情况下**已接受的 ref 都已真实推送**（无回滚、无 `--atomic`）。
6. **单分支路径**（[:1191-1243](../../src/code/code_vcs_remote.cpp)）：守卫/远端 old 读取/non-ff 拒绝
   （旧文本 `vcs_error: non-fast-forward`）/对象收集（改为 tag 感知的 `collect_object`，对 commit 无差异）/
   ref 更新/HEAD unborn 全部与 P118 相同，输出行
   `vcs_push=ok remote=<name> branch=<b> from=<old|none> to=<new> objects=<M>` 逐字节不变。
7. **non-ff 策略小结**：
   | 场景 | 判定 | 结果 |
   | --- | --- | --- |
   | 单分支，远端 oid 非祖先 | `collect_ancestors` 不含远端 oid | `vcs_error: non-fast-forward`，exit 1，零写 |
   | `--all`，某分支非祖先 | 同上（逐分支） | 该 ref `vcs_push_ref=fail`，其它继续，最终 `vcs_push=fail` exit 1 |
   | `--tags`，远端同名 tag 存在且值不同 | tag 不可变 | 该 ref `vcs_push_ref=fail`（reason 复用 non-ff 文本），其它继续，exit 1 |
   | `--tags`，远端同名 tag 值相同 | old == new | 跳过 ref 写，仍打 `vcs_push_ref=ok`（from==to），计入 accepted |
   | `--all`，某分支已最新 | old == new | 跳过 ref 写，仍打行，`objects` 不计复制 |
   | 全部接受 | — | `vcs_push=ok … refs=accepted objects=copied` exit 0 |
8. **边界**：push 不写本地 `refs/remotes/*`（不自动更新 tracking ref）、不 fetch 回合并、不写 `FETCH_HEAD`；
   无 `--prune`/`--delete`/`--force`；不推 remote-tracking ref 与 notes/stash；多 ref 写阶段无事务（§5 #5）。

### 2.4 `vcs gc [--dry-run] [--pack]` 流程

1. **语法与守卫**（[code_vcs_gc.cpp:394-426](../../src/code/code_vcs_gc.cpp)）：
   `gc [--dry-run] [--pack]`（顺序不限）；未知选项 → `vcs_error: unknown option: <opt>` +
   `vcs_error: usage: gc [--dry-run] [--pack]`；位置参数 → 仅 usage；
   `find_repo`、`objects` 目录检查、错误文本与 P119 相同。
2. **不变部分（P119 原样）**：根集 = `refs/heads` + `refs/tags` + `refs/remotes` + HEAD + 所有 reflog 的
   old/new oid（0 oid 除外）；walk = commit→tree+parents、tree→entries、tag→target、blob 叶；
   缺失对象只 warn 不中断、损坏 tree/tag 中断且不进入删除（[:153-216](../../src/code/code_vcs_gc.cpp)）。
   P121 的 odb 回退让 packed 对象在 walk 中可读（`has_object`/`read_object_any`），**reachable 计数含 packed 对象**。
3. **`--pack` 流程（实际代码，[:441-463](../../src/code/code_vcs_gc.cpp)）**：
   1. 解析选项、守卫、收集根集、walk 得到 `reachable`（同上，零改动）；
   2. `code_vcs_gc_prune(..., &loose_objects)`：删不可达 loose（P119 内核）。
      P122 给 prune 内核加了一个输出参数：`loose_objects` = 枚举到的全部 loose 文件数，
      `pruned` = 不可达 loose 数——**--dry-run 时 pruned 也照常计数**（[:285](../../src/code/code_vcs_gc.cpp)，
      「caller decides whether to report it」）；
   3. `packed = loose_objects - pruned`（剩余 loose = 全部可达，因为不可达刚被删/会计数）；
   4. `!dry_run && packed > 0` → `code_vcs_gc_pack_quiet(vcs.pack, vcs)`
      （[:299-344](../../src/code/code_vcs_gc.cpp)）：
      - 构造 `{"pack","--prune"}` 调 P121 `Ccode_vcs_pack::cmd_pack`
        （[code_vcs_pack.cpp:1209-1379](../../src/code/code_vcs_pack.cpp)）：
        校验既有 `objects.pack`/`.idx` 成对且完整（P121 累积容器；损坏 → `corrupt pack: <detail>`）→
        旧记录原样保留 + 新 loose 追加 → 临时文件 + 两次 rename → 删已打包 loose + 空 fan 目录；
      - 调用期间把 **stdout 重定向到 null 设备**（Windows `_dup/_dup2` + `NUL`，POSIX `dup/dup2` + `/dev/null`），
        让 pack 的 `vcs_pack=ok …` 不混进 gc 的单行输出；**stderr 不重定向**（`corrupt pack:`/`can not …` 照常输出）；
      - 返回非 0 → gc 直接 `return 1`（此时不可达 loose 已删、pack 可能已部分落盘，§5 #11）；
   5. 输出单行（[:453-463](../../src/code/code_vcs_gc.cpp)）：
      ```text
      vcs_gc=ok reachable=<N> pruned=<P> packed=<K>              # 实跑
      vcs_gc=ok reachable=<N> pruned=<P> packed=<K> dry_run=1    # --dry-run（P/K 是投影值）
      ```
      其中 `K = packed`（交给 pack worker 的 loose 对象数，**不是**容器总对象数；容器总数用
      `vcs verify --pack` 的 `objects=` 或 `packed + 既有 pack 对象数` 推算）。
4. **`--pack` 的边界与空集**：
   - `packed == 0`（没有 loose：例如已 `pack --prune` 或空仓库）→ **不调用 pack worker**，
     输出 `packed=0`、exit 0；此时**既有 pack 不会被校验/重写**（即使它已损坏）；
   - `--pack` 不做 repack：旧 pack 里不可达记录被 P121 累积语义**原样保留**（P121 §5 #10 未修复，
     [code_vcs_gc.h:33-34](../../src/code/code_vcs_gc.h) 的 missing behavior、[code_vcs.h:167-170](../../src/code/code_vcs.h)；
     真正的 repack 是 P123 §6 #1）；
   - 空仓库：`reachable=0 pruned=0 packed=0` exit 0（不创建空 pack）；
   - 幂等：重跑 `gc --pack`（无新 loose）→ `packed=0`，不重写容器。
5. **`--pack` 的校验面**：`pack` 只做 envelope 结构校验（P121 语义），**不重算每个对象 SHA-256**
   （逐对象重算仍是 `vcs verify --pack` 的职责）；但既有 pack 会被 `cmd_pack` 整包校验，
   因此「旧容器损坏」会在 gc --pack 时报 `corrupt pack`（前提是 `packed>0`，见 #4）。
6. **`--dry-run` 语义**：
   - 普通 `gc --dry-run`：与 P119 **逐字节相同** `vcs_gc=ok reachable=N pruned=0 dry_run=1`（prune 内核
     虽然内部计了数，输出仍固定 0；[:465-478](../../src/code/code_vcs_gc.cpp)）；
   - `gc --pack --dry-run`：不删、不建临时文件、不重定向；报 projected 的 `pruned`（预计删除的不可达 loose 数）
     与 `packed`（预计打包的 loose 数），行尾 ` dry_run=1`。这是 P122 唯一的 dry-run 输出语义变化，
     只发生在 `--pack` 模式（§2.5、§5 #10）。
7. **只读/写边界**：gc 只写 `.code/objects/`（删不可达/已打包 loose）、`.code/objects.pack{,.idx}`
   （经 pack worker）；不写 refs/HEAD/index/工作区；不写 reflog。

### 2.5 输出契约（旧行 / 新行 / 错误 / 退出码）

| 命令 | P121 旧行 | P122 实际行 | 说明 |
| --- | --- | --- | --- |
| `fetch` | `vcs_fetch=ok remote=<n> refs=<heads+tags> objects=<M>` | `vcs_fetch=ok remote=<n> refs=<heads+tags> objects=<M> tags=<T> pruned=<P>` | **前缀冻结、尾部追加两个字段**；`tags` 只有 `--tags` 时非 0，`pruned` 只有 `--prune` 时非 0 |
| `push <remote> <branch>` | `vcs_push=ok remote=<n> branch=<b> from=<old|none> to=<new> objects=<M>` | **逐字节不变** | 单分支不产生 `vcs_push_ref` 行 |
| `push --all` | — | 每个分支一行 `vcs_push_ref=ok branch=<short> from=<old|none> to=<new>`，拒绝时 `vcs_push_ref=fail branch=<short> from=<old> to=<new> reason=non-fast-forward`；末尾 `vcs_push=ok remote=<n> refs=<accepted> objects=<M>` 或 `vcs_push=fail remote=<n> refs=<accepted> failed=<failed>` | `refs` = accepted 数（**不是**目标总数）；无 mode 字段；按名字排序 |
| `push --tags` | — | 每个 tag 一行 `vcs_push_ref=… branch=tag <name> …`（display **含空格**）；末尾同上 | tag 冲突复用 `reason=non-fast-forward` 文本 |
| `gc` | `vcs_gc=ok reachable=N pruned=P` | **逐字节不变** | 内部 prune 计数逻辑变了，输出不变 |
| `gc --dry-run` | `vcs_gc=ok reachable=N pruned=0 dry_run=1` | **逐字节不变** | P119 契约保留（固定 pruned=0） |
| `gc --pack` | — | `vcs_gc=ok reachable=N pruned=P packed=K` | 单行；pack worker 的 stdout 被吞 |
| `gc --pack --dry-run` | — | `vcs_gc=ok reachable=N pruned=P packed=K dry_run=1` | P/K 为投影值（**pruned 不再是 0**） |

**新增/关键错误行**（全部 `vcs_error: ` 前缀 + exit 1；未列出的旧文本不变）：

| 文本 | 场景 | 阶段 |
| --- | --- | --- |
| `tag conflict: <ref> local=<sha> remote=<sha>` | fetch --tags 本地同名 tag 不同值 | **零写**（复制对象前） |
| `invalid remote tag ref: <ref>` / `can not read local tag: <ref>` | fetch --tags 远端 tag ref 名非法 / 本地 tag 不可读 | 零写 |
| `remote tag object missing (run unpack on the remote): <ref>` | fetch --tags 目标只在 packed 远端 | tracking ref 已更新（部分写） |
| `can not remove ref: <path>` / `can not remove ref log: <path>` | fetch --prune 删除失败 | 已删部分 ref（部分写） |
| `no local branches to push` / `no local tags to push` | push --all/--tags 本地目标集为空 | 零写 |
| `vcs_push_ref=fail … reason=non-fast-forward`（stdout，非 stderr） | multi push 的 non-ff 分支/冲突 tag | 该 ref 零写，其它继续 |
| `invalid ref value: <ref>` / `can not read ref: <ref>` | 远端同名 ref 内容非法/不可读 | 整个 multi push 中止（可能已有 ref 推送） |
| `unknown option: <opt>` + `usage: fetch <remote> [--tags] [--prune]` / `usage: push <remote> <branch> | push <remote> --all | push <remote> --tags` / `usage: gc [--dry-run] [--pack]` | 选项解析 | 零写 |
| `corrupt pack: <detail>` / `can not remove loose object: <path>` | gc --pack 的 pack worker 失败（stderr 直通） | 不可达 loose 已删（部分写） |

- **退出码**：全部 0/1，无「结果值当状态码」（AGENTS §2.6）。
- **旧行冻结范围**：P106–P121 的 29 个命令 stdout/stderr、对象 oid、`.code/` 既有文件字节；
  P122 只有 **fetch 摘要行**被追加字段（§5 #6），其余旧结果行不变；`vcs help` 三行改写（§2.7）。

### 2.6 packed 对象读取回退（P121 已建，P122 的依赖面）

P122 **不改读取顺序**，但有三处依赖 P121 的「loose 优先、pack 回退」：

1. **gc 的 walk**：`pack --prune` 之后的仓库没有 loose，若没有回退，walk 会把 packed 对象当缺失
   （warn `missing object referenced by the repository`）且 `reachable` 计数错误。
   P121 的 `has_object`（[code_vcs_odb.cpp:815-821](../../src/code/code_vcs_odb.cpp)）与
   `read_object`（[:1047-1071](../../src/code/code_vcs_odb.cpp)）让 packed 对象对 walk 完全透明。
2. **push 的源仓库可以是 packed 的**：`push` 的对象收集 `code_vcs_remote_collect_object` 与 non-ff 判定
   `collect_ancestors` 都走 odb 读取；本地 `pack --prune` 之后仍可直接 push（P118 契约不变，
   P121 回退自动提供）；`gc --pack` 之后的本地分支 push 同理。
3. **gc --pack 之后的旧命令零改动**：`cat-file`/`log`/`rev-parse`/`checkout`/`reset --hard`/`status`/`diff`
   全部经 `read_object`/`has_object` 读容器；stdout/stderr 与 P121 逐字节相同（§4.3 差分重点）。

**仍不覆盖**：remote 的**对象枚举**只扫 `.code/objects/<2>/<62>`
（[code_vcs_remote.cpp:355-403](../../src/code/code_vcs_remote.cpp)），看不到 `objects.pack`；
因此 fetch/clone 从**packed 远端**拿不到对象（§5 #4）。P122 明确不把 pack 回退扩展到「枚举」
（那是 pack-aware transport，P123+）。
**gc --pack 自身也不读旧 pack 做重写**：它只把 loose 交给 pack worker；旧 packed 对象的保留/删除
完全由 P121 累积 pack 语义决定（§2.4 #4）。

### 2.7 分派、help、常量与守卫

| 面 | P121 | P122 |
| --- | --- | --- |
| `run()` 业务分派 | 29（[code_vcs.cpp:99-158](../../src/code/code_vcs.cpp)） | **29 不变**（不新增子命令，只加选项） |
| 命令层 | `cmd_fetch/cmd_push/cmd_gc` 薄委托 | 不变（选项解析在 worker 内） |
| `vcs help` | 58 行 printf | **64 行**（fetch 1→3、push 2→4、gc 1→3，[code_vcs.cpp:208-221](../../src/code/code_vcs.cpp)） |
| 动作表 | `vcs` = `BIT20`、`CODE_ACTION_COUNT`=21 | **零改动** |
| worker 值成员 | 11 | **11**（gc 未加指针成员，直接 `vcs.pack`） |
| build 源列表 | 38 | **38**（无新 `.cpp`） |
| 新增常量 | — | **0**（复用既有 `CODE_VCS_REMOTE_MAX_OBJECTS`/`CODE_VCS_MAX_*`） |

**`vcs help` 实际新增/改写的 6 行（58 → 64）**：

```text
  fetch <remote> [--tags] [--prune]  copy a local .code remote and update refs/remotes/<name>/<branch>
                          --tags also syncs refs/tags/* (a conflicting local tag fails the command)
                          --prune deletes the local tracking refs whose branch left the remote
  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD
                          a missing remote path is initialized with init --bare first
  push <remote> --all     push every local branch; a non-fast-forward ref is refused and the run fails
  push <remote> --tags    push every refs/tags/* ref (lightweight and annotated tags)
  gc [--dry-run]          prune loose objects unreachable from refs/HEAD/reflogs; --dry-run only reports
  gc --pack [--dry-run]   additionally pack the remaining loose objects into .code/objects.pack
                          (the packed loose files and empty fan directories are removed afterwards)
```

- 旧的 fetch/push/gc help 行被**改写**（不再是逐字节不变），属「用法说明」变更；结果行冻结（§2.5）。
- 守卫不变：merge/cherry-pick/rebase 进行中**不额外拦截** fetch/push/gc（与 P118 一致）；
  `find_repo`、remote 名规则、`locate` 错误文本全部沿用；`vcs` 动作、`deal_cmd` 六步、64 个壳类空壳不改。

### 2.8 行数预算 / 实现快照

> 下表为 **P122 落盘快照**（remote2-worker，2026-12-01 06:09–06:10，doc-worker46 只读核对）；
> 若 Lead 集成时再修补，以最终代码为准。行数不是契约，`run()`/help/输出行才是契约。

| 文件 | P121 基线 | P122 快照 | 变化 | 内容 |
| --- | --- | --- | --- | --- |
| `code_vcs_remote.h` | 96 | **106** | +10 | fetch/push 选项与输出契约注释、missing behavior 更新 |
| `code_vcs_remote.cpp` | 1,041 | **1,392** | +351 | fetch 选项/冲突预检/tag 写/prune 删除（:823-991）；push multi 逐 ref（:1006-1244）；`collect_object`/`tag_target`/`read_ref`/`delete_ref`/`remove_empty_parents`（:441-666） |
| `code_vcs_gc.h` | 50 | **58** | +8 | `--pack` 文档、missing behavior（no repack） |
| `code_vcs_gc.cpp` | 397 | **496** | +99 | 选项解析、prune 计数输出参数、`pack_quiet`（stdout 重定向）、`--pack` 分支与输出、dry-run projected 计数（:233-479） |
| `code_vcs.cpp` | 1,324 | **1,330** | +6 | help 6 行（:208-221）；分派/sync_repo 不变 |
| `code_vcs.h` | 220 | **238** | +18 | P122 注释段（:145-160）、Not implemented 改写（:167-170） |
| 其余 18 个 vcs 文件 | 10,096 | **零改动** | 0 | pack/refs/odb/index/tree/commit/merge/status/diff |
| **24 文件合计** | **13,103** | **13,595** | **+492** | |
| build 源列表 | 38 | **38** | 0 | 无新 `.cpp` |
| smoke `Check` | 573 | **578**（+5，§4.2，Lead 落盘） | +5 | 旧 573 零回归 |
| `vcs help` printf | 58 | **64** | +6 | fetch +2、push +2、gc +2 |
| 业务子命令 | 29 | **29** | 0 | 只加选项 |

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**输出
> （`<...>` 为字段占位）。示例用**独立临时仓库**（`%TEMP%`）演示，不影响共享产物。
> `<!-- LEAD: 以下 vcs_* 行为实现契约；官方 smoke 实测样例由 Lead 回填 -->`

### 3.1 准备：两个提交、两个分支、一个 annotated tag、一个 bare 远端

```bash
$ vcs init .
$ echo one > a.txt
$ vcs add a.txt
$ vcs commit -m one
$ echo two > b.txt
$ vcs add b.txt
$ vcs commit -m two
$ vcs branch topic HEAD~1          # topic 指向第一个提交
$ vcs tag v1 -m "release one"      # annotated tag：refs/tags/v1 = tag 对象 oid
$ vcs init --bare ..\srv
$ vcs remote add origin ..\srv
```

- 本地有 `refs/heads/master`、`refs/heads/topic`、`refs/tags/v1`（annotated，值为 tag 对象 oid），
  远端 `..\srv\.code` 是空 bare 仓库。

### 3.2 `push --all`：逐 ref 输出（首推空远端）

```bash
$ vcs push origin --all
vcs_push_init=bare path=E:\tmp\srv            # 仅当远端路径缺失/空目录时出现
vcs_push_ref=ok branch=master from=none to=<oid1>
vcs_push_ref=ok branch=topic from=none to=<oid2>
vcs_push=ok remote=origin refs=2 objects=5
```

- 按名字排序：`master` 先于 `topic`；`refs` = accepted 数；`objects` = 实际复制数。
- 首推空远端且 HEAD unborn → 远端 HEAD 指向 `refs/heads/master`（master 优先）。

### 3.3 `push --tags`：annotated tag 连同 tag 对象/目标链一起推

```bash
$ vcs push origin --tags
vcs_push_ref=ok branch=tag v1 from=none to=<tag-oid>
vcs_push=ok remote=origin refs=1 objects=2

$ vcs push origin --all --tags                # 不允许组合
vcs_error: unknown option: --tags             # stderr；exit 1
vcs_error: usage: push <remote> <branch> | push <remote> --all | push <remote> --tags
```

- tag 行的 display 是 `tag <name>`（**含空格**）；`to` 是 tag 对象 oid（annotated）或 commit oid（lightweight）。
- 远端 tag 通过 `create_ref_locked` 新建，不写 reflog（与本地 `vcs tag` 一致）。

### 3.4 `fetch --tags`：远端 tag → 本地 `refs/tags/*`

```bash
$ cd E:\tmp\clone2
$ vcs init .
$ vcs remote add origin E:\tmp\srv
$ vcs fetch origin --tags
vcs_fetch=ok remote=origin refs=3 objects=7 tags=1 pruned=0
$ vcs tag
vcs_tag_line v1 <commit-oid>                  # 列表会 peel annotated tag
vcs_tag=ok tags=1
```

- `refs` 仍是「远端 heads 数 + tags 数」；`tags` 是远端 tag 总数（`--tags` 时），`pruned` 无 `--prune` 时为 0。
- 本地已有同 oid tag → 跳过（不打行，但 `tags=` 仍计入）；不同 oid → 见 §3.8。

### 3.5 `fetch --prune`：清过期的 remote-tracking ref

```bash
# 模拟远端删除 topic（当前引擎无 push --delete，示例直接删除远端 ref 文件）
$ Remove-Item E:\tmp\srv\.code\refs\heads\topic
$ vcs fetch origin --prune
vcs_fetch=ok remote=origin refs=3 objects=0 tags=0 pruned=1
# refs/remotes/origin/topic 与其 reflog（.code\logs\refs\remotes\origin\topic）已删除
```

- prune 只动 `refs/remotes/<name>/*`：`refs/heads/*`、`refs/tags/*`、其它 remote 的 tracking ref 不受影响。
- `pruned` = 删除数；删除是直接 `remove()`（无 `.lock`），失败会报 `can not remove ref:` exit 1。

### 3.6 `gc --pack`：可达清理 + 追加打包 + 删 loose + 读取回退

```bash
$ vcs init .
$ echo pack > a.txt
$ vcs add a.txt
$ vcs commit -m pack
$ vcs hash-object -w orphan.txt                       # 写一个不可达对象，验证 pruned
$ vcs gc --pack
vcs_gc=ok reachable=3 pruned=1 packed=3

$ vcs cat-file -t <HEAD>                               # loose 已删，读取自动回退 objects.pack
vcs_type=commit
$ vcs log                                              # 旧命令零改动
$ vcs verify --pack
vcs_verify=ok objects=3 source=pack
```

- `reachable=3`（blob/tree/commit）、`pruned=1`（孤儿）、`packed=3`（交给 pack worker 的 loose 数）。
- pack worker 的 `vcs_pack=ok …` 行被重定向吞掉；`gc --pack` 只输出这一行。
- 旧 pack 中不可达记录**不会**被清掉（累积语义，§2.4 #4）。

### 3.7 `gc --pack --dry-run` 与普通 `gc --dry-run` 的差异

```bash
$ vcs gc --pack --dry-run
vcs_gc=ok reachable=3 pruned=1 packed=3 dry_run=1     # pruned/packed 是投影值

$ vcs gc --dry-run
vcs_gc=ok reachable=3 pruned=0 dry_run=1              # P119 契约：固定 pruned=0
```

- `--pack --dry-run` 不删、不建临时文件、不重定向；只报「真跑会删多少、会打包多少」。
- 没有 loose（已 packed）时：`vcs_gc=ok reachable=3 pruned=0 packed=0`（`--pack` 不重写容器，也不校验旧 pack）。

### 3.8 错误场景

```bash
# 1) fetch --tags：本地同名 tag 与远端不同 → 整条命令在零写时失败
$ vcs fetch origin --tags
vcs_error: tag conflict: refs/tags/v1 local=<a> remote=<b>      # stderr；exit 1

# 2) fetch --tags：远端 tag 目标只存在 packed 对象里（远端做过 pack --prune）
$ vcs fetch origin --tags
vcs_error: remote tag object missing (run unpack on the remote): refs/tags/v1   # exit 1
# 注意：tracking ref 此时可能已更新（部分写，§5 #8）；需要在远端仓库先 vcs unpack

# 3) push --all：某分支 non-fast-forward → 该 ref 拒绝，其它继续，最终 exit 1
$ vcs push origin --all
vcs_push_ref=ok branch=master from=<old> to=<new>
vcs_push_ref=fail branch=topic from=<old2> to=<new2> reason=non-fast-forward
vcs_push=fail remote=origin refs=1 failed=1

# 4) push --tags：远端同名 tag 冲突
$ vcs push origin --tags
vcs_push_ref=fail branch=tag v1 from=<old> to=<new> reason=non-fast-forward
vcs_push=fail remote=origin refs=0 failed=1

# 5) push --all：本地没有分支
$ vcs push origin --all
vcs_error: no local branches to push                             # exit 1

# 6) 选项错误
$ vcs gc --bogus
vcs_error: unknown option: --bogus
vcs_error: usage: gc [--dry-run] [--pack]
$ vcs fetch origin --bogus
vcs_error: unknown option: --bogus
vcs_error: usage: fetch <remote> [--tags] [--prune]

# 7) 远端仍是 packed 的（fetch 只扫 loose）
$ vcs fetch origin                                     # 不报错，但 objects=0，tracking ref 照写
vcs_fetch=ok remote=origin refs=2 objects=0 tags=0 pruned=0
# → 需要先在远端仓库执行 vcs unpack（§5 #4）
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

```text
<!-- LEAD: build.ps1 / build_gen.ps1 0 error / 0 warning，38 源（P122 无新 .cpp） -->
<!-- LEAD: smoke.ps1 pass=578 fail=0（573 旧断言零回归 + 5 条新断言，§4.2） -->
<!-- LEAD: 旧/新 exe 差分：既有命令序列差异=0（fetch 步预期 +" tags=0 pruned=0"）；
     单分支 push / 普通 gc / gc --dry-run 逐字节不变；help 步 +6 行（64 行） -->
<!-- LEAD: action_diff 20/20/20、vcs_oracle.ps1 结果不变（无 git 则 skipped） -->
<!-- LEAD: capability 35/35/0/0；doc_links broken=0 -->
<!-- LEAD: POSIX 分支（-DWINDOWS_OS=0 -DLINUX_OS=1）单文件编译通过 -->
```

### 4.2 smoke：573 + 5 = 578（新断言设计）

P122 新增 5 条 `Check`（建议加在 `$vcsRepo10`/`$vcsRepo11` 之后的 `$vcsRepo13`，**旧 573 条逐字节不变**）：

| `Check` 标签（建议） | 场景 | 落盘断言（对照实际输出） |
| --- | --- | --- |
| `vcs fetch tags` | A 推 tag 到 bare 远端；B `fetch origin --tags` | exit 0、`vcs_fetch=ok .* tags=[1-9]`、本地 `vcs tag` 列表含 v1 |
| `vcs fetch prune` | 删远端 `refs/heads/topic` 后 `fetch origin --prune` | exit 0、`vcs_fetch=ok .* pruned=[1-9]`、本地 `refs/remotes/origin/topic` 文件不存在 |
| `vcs push all` | 两个本地分支 → `push origin --all` | exit 0、两行 `vcs_push_ref=ok branch=master ` / `branch=topic `、`vcs_push=ok remote=origin refs=2 objects=` |
| `vcs push tags` | `push origin --tags`（含 annotated tag） | exit 0、`vcs_push_ref=ok branch=tag v1 `、远端 `refs/tags/v1` 存在且值 == 本地 tag oid |
| `vcs gc pack` | 提交 + 孤儿 loose → `gc --pack` | exit 0、`vcs_gc=ok reachable=[0-9]+ pruned=[0-9]+ packed=[0-9]+`；随后 `cat-file -t <HEAD>` 仍 `vcs_type=commit`（pack 回退）、`verify --pack` ok |

```text
<!-- LEAD: 5 条断言文本/标签以 Lead 落盘 smoke.ps1 为准；旧 573 条零回归，合计 578 -->
<!-- LEAD: smoke 集成后 `code-cli: pass=578 fail=0` -->
```

### 4.3 旧/新差分（预期差异仅限 fetch 追加字段、新选项、新行与 help）

- 旧 29 命令（`fetch/push/gc` 的**不带新选项**路径优先）输出/退出码/对象 oid/旧 `.code` 文件字节预期：
  单分支 `push`、普通 `gc`、`gc --dry-run` **零差异**；**fetch 步预期 stdout +`" tags=0 pruned=0"`**
  （前缀与前三个字段不变）；`vcs help` 步预期 +6 行（64 行）。
- 重点覆盖：`gc`/`gc --dry-run` 在 packed 仓库上的旧输出（应不变）；`fetch`/`push` 单分支旧路径；
  `pack --prune` 后 `cat-file`/`log`/`checkout`/`gc` 的旧行为；`gc --pack` 后再跑 `pack`/`unpack`/`verify`
  的互操作（容器格式未变，P121 命令照常工作）。

### 4.4 本文实测（文档轮 doc-worker46，2026-12-01 06:1x）

- **P121 基线只读核对**：24 个 vcs 文件 **13,103 行**、`run()` 分派 29、`vcs help` 58 行、
  smoke `Check` 573、build 源 38、capability 35/35/0/0（与 [118](118-p121-pack-verify.md) 快照一致）。
- **P122 实现快照只读核对（06:09–06:10 落盘）**：`code_vcs_remote.cpp/h` 1,041/96 → **1,392/106**、
  `code_vcs_gc.cpp/h` 397/50 → **496/58**、`code_vcs.cpp` 1,324 → **1,330**、`code_vcs.h` 220 → **238**；
  24 文件 **13,595 行**（+492）；`vcs help` **64 行**；业务分派 **29**；无新常量/worker/源文件。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（items=35），
  `vcs-object-store` note 末尾为 `; P122 remote refspec/tags + gc --pack`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01）。
- **doc_links（本文加入后）**：`doc_links=ok files=124 links=1775`（无 broken；Lead 集成后复查）。
- **未覆盖**：P122 的行为实跑（fetch/push/gc 新选项）在文档轮**未做**——实现由 remote2-worker 落盘，
  文档轮只校准代码契约；官方 build/smoke 与共享 `code_cli.exe` 由 Lead 执行（§4.1、§4.5）。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**38 源**）；
2. `smoke.ps1` 5 条新断言落盘后的标签/断言文本与 `pass=578 fail=0`；
3. `vcs help` 实际行数（本文快照 64）与三个 usage 文本最终形态；
4. 旧/新 exe 差分（单分支 push/普通 gc/gc --dry-run 零差异、fetch +2 字段、help +6 行）；
5. `action_diff`、`vcs_oracle`、POSIX 分支编译结果；
6. 实现轮自测记录（remote2-worker 的隔离编译/selftest，若存在）；
7. `capability_check.py` 与 `doc_links_check.py` 最终输出；
8. commit message（一行英文 ≤72 字符）与 tag `code-package-p122`（是否推送由 Lead 定）。

---

## 5. 限制（如实）

1. **只有本地路径协议**：remote 是本地 `.code` 仓库路径（[115](115-p118-remote-push-fetch.md) §5 沿用的
   网络/认证/超时/断点续传缺失全部不变）；URL 不做 scheme 识别，`https://…` 会被当路径解析后报
   `remote repository not found`。
2. **无 refspec 配置**：`.code/config` 只有 `remote.<name>.url`；没有 `remote.<name>.fetch`/`push` 多行
   refspec、没有通配匹配、没有 `+`/`:` 语法。fetch 映射固定 `refs/heads/* → refs/remotes/<name>/*`，
   push 固定同名；`--tags/--prune/--all` 是**命令行开关**，不落配置。
3. **tags 冲突拒绝、无覆盖/删除**：fetch 本地同名不同 oid → 整条 fetch 在零写时失败；push 远端同名
   不同 oid → 该 tag 被单 ref 拒绝（`vcs_push_ref=fail`）；没有 `--force`/`--force-with-lease`，
   没有 tag 删除/改名/覆盖，也没有 `--no-tags`/`--prune-tags`。
4. **packed 远端需先 unpack**：fetch/clone/push 的对象**枚举**只扫 `.code/objects/<2>/<62>`
   （[code_vcs_remote.cpp:355-403](../../src/code/code_vcs_remote.cpp)），看不到 `objects.pack`。
   `pack --prune` 之后远端对 fetch 表现为 `objects=0`（tracking ref 照写）；`fetch --tags` 在这种情况下
   会因 tag 目标缺失报 `remote tag object missing (run unpack on the remote)`（且 tracking ref 可能已更新）。
   需要在远端仓库显式 `vcs unpack`（P123+ 才可能做 pack-aware transport）。
5. **multi push 是逐 ref 容错、无事务**：每个 ref 独立复制/更新；有拒绝时其它 ref 照推、最终 exit 1，
   **已接受的 ref 不回滚**；没有 `--atomic`。写阶段遇到硬错误（对象不可读、ref 写失败）会立即中止，
   同样可能留下已推 ref。
6. **fetch 摘要行被改写**：P118 的 `vcs_fetch=ok remote=… refs=… objects=…` 逐字节冻结被打破，
   P122 追加 ` tags=<T> pruned=<P>`；旧 smoke 的 `-match 'vcs_fetch=ok remote=origin refs='` 前缀断言仍匹配，
   但逐字节差分/严格脚本需要适配。单分支 push、普通 gc/gc --dry-run 不受影响。
7. **`fetch --tags` 的 `tags=` 计数口径**：`tags_synced` 在 `--tags` 时被赋为「远端 tags 总数」
   （[code_vcs_remote.cpp:968](../../src/code/code_vcs_remote.cpp)），相等而跳过的 tag 也算；
   无 `--tags` 时为 0。它不是「本次新写 ref 数」。
8. **fetch 的部分写**：tag 冲突/非法 ref 检查在零写阶段，但「更新 tracking ref → 写 tag → prune」之间
   无事务；tag 目标缺失、`create_ref_locked` 失败、prune 删除失败都会留下已更新的 tracking ref
   （甚至已删的部分 stale ref）。
9. **fetch --prune 无锁删除**：删除用裸 `remove()`（ref 与 reflog），不建 `.lock`、不 CAS；
   并发写 ref 时可能竞争；删除失败即 exit 1；只清 `refs/remotes/<name>/`（不 prune tags/heads）。
10. **gc --pack 不做 repack**：对象是**追加**进 P121 累积 `objects.pack`（旧记录原样保留），
    所以旧 pack 里已经不可达的对象**永远不会被清掉**（P121 §5 #10 未修复，
    [code_vcs_gc.h:33-34](../../src/code/code_vcs_gc.h)）；真正的 repack/年龄宽限是 P123 §6 #1。
11. **gc --pack 的写序是破坏性的**：先删不可达 loose，再调 pack worker；若 pack 失败
    （如既有 `objects.pack` 损坏 → `corrupt pack:`，或删 loose 失败），不可达 loose 已删、无回滚，
    且 pack 可能已部分落盘（P121 两次 rename 窗口）。重跑可恢复幂等，但不能撤销已删对象。
12. **gc --pack 只在 `packed>0` 时调用 pack worker**：没有 loose 时不校验/不重写既有 pack；
    一个已损坏的 pack 在 packed-only 仓库里不会被 `gc --pack` 发现（要显式 `vcs verify --pack`）。
13. **gc --pack 的 `packed=K` 只是一次打包数**：`K = loose_objects - pruned`（调用前目录枚举），
    不是容器总对象数，也不是字节数；容器总数/体积要靠 `vcs verify --pack`（objects=）或文件大小。
    扫描与调用之间新出现的 loose 对象可能被 pack worker 顺带打包但**不计入 K**（状态断言时注意时序）。
14. **gc --pack 依赖 stdout 重定向**：靠 `_dup/_dup2`/`dup2` 把 pack worker 的 stdout 指向 null 设备；
    若重定向建立失败（极罕见），worker 会正常输出，于是 gc --pack 可能多出一行 `vcs_pack=ok …`
    （gc 自己的计数仍正确，[code_vcs_gc.cpp:299-344](../../src/code/code_vcs_gc.cpp) 注释已声明）。
15. **`gc --pack --dry-run` 的 projected 计数**：`pruned` 不再是普通 dry-run 固定的 0（只在 `--pack` 时改变）；
    投影基于目录枚举/可达 map，不做 SHA-256、不验证 pack 内容，「dry-run 报 ok」不等于真跑一定成功。
16. **pack 无压缩/无 delta（P121 限制沿用）**：VSPK payload 原样存储，`gc --pack` 的收益是**文件数**
    （loose O(N) → 2 个文件）与可达清理，不是体积压缩；容器体积 ≥ git 压缩后体积。
17. **P121 的容器/原子性限制全部沿用**：单 pack、两次 rename 之间的失败不回滚（新 pack + 旧 idx 不一致，
    下一次 pack/unpack/verify/gc --pack 报 `corrupt pack`）、SHA-256 助手走 `%TEMP%` 的 I/O 放大
    （P121 §5 #15/#16）、单对象 ≤64 MiB、对象数 ≤1,048,576；`pack` 不重算对象 SHA-256（verify 负责）。
18. **可 reachable 集含 reflog、无 reflog expire**：P119 的根集包含所有 reflog 的 old/new oid，
    P122 不实现 reflog 过期；被 `reset`/`rebase` 丢弃的提交只要 reflog 还在就**一直可达**、
    一直留在 pack 里——gc --pack 的实际瘦身效果受 reflog 长度限制（§6 #3）。
19. **tags 支持范围**：push 的对象遍历 `collect_object` 支持 tag→target 链（target 类型须为
    blob/tree/commit/tag），但带签名（`gpgsig`）的 tag 不解析/不生成；tag 名规则沿用 refs 校验；
    fetch --tags 落本地 `refs/tags/*`（没有 remote-tracking tag 命名空间）。
20. **push --all 不推 tracking ref / notes / stash**：只推 `refs/heads/*`；`--tags` 只推 `refs/tags/*`；
    远端多出来的 ref 不删除（没有 push --prune/--delete）；push 也不更新本地 `refs/remotes/*`；
    `--all` 与 `--tags` 不能组合。
21. **help 旧行被改写**：fetch/push/gc 三行 help 文本被替换并扩为 6 行（`vcs help` 58 → 64），
    只保证结果行冻结（fetch 例外见 #6）。
22. **平台限制沿用**：Windows 分支实测、Linux 分支只编译未运行；长路径（未用 `\\?\`）、非 ACP 字符、
    UNC 路径在部分操作可能失败；stdout 重定向在 Windows 用 `_dup/_dup2`（`<io.h>`），POSIX 用 `dup/dup2`。
23. **文档索引/README/AGENTS §5 未同步**：smoke 578、capability note、文档索引 01–119 由 Lead 集成时统一回填
    （本文写域外）。

---

## 6. P123 建议

1. **repack（gc 闭环的最后一块）**：`gc --pack` 目前是「可达清理 + 追加 pack」，旧 packed 不可达对象
   永远留下（§5 #10）。P123 应做**重建式 repack**：以可达闭包为新容器内容（流式读、逐对象重算 SHA-256、
   写临时 VSPK/VSPI、rename 覆盖旧 pack），使 `gc --pack` 真正收敛存储；顺带输出 `bytes=`/`loose_pruned=`、
   `vcs count-objects -v`、`gc --auto` 阈值。
2. **pack 压缩（存储性能第一步）**：给 VSPK 记录头加 1B flags/压缩方式（VSPK v2 或用 version 演进位），
   对 payload 先用 **deflate stored block**（BTYPE=00，zlib 流壳，体积不变但格式通向真 deflate），
   再上 fixed/dynamic Huffman 或引第三方 zlib；repack 输出可追加 `ratio=`（只追加字段）。
3. **reflog expire + 宽限期**：`vcs reflog expire --expire=<date>`、`gc --expire=<date>`/`gc.pruneExpire` 宽限期
   （不可达对象保留 N 天，loose 与 packed 都要）、packed 不可达对象的年龄宽限；没有 expire 时
   gc 的瘦身上限就是 reflog 长度（§5 #18）。
4. **真实 git pack 只读翻译层**：解析 git `.pack`/`.idx` v2（先 stored-block，后 full inflate；
   OFS/REF delta 链 + 深度上限），把 git SHA-1/256 对象映射到内部读取接口（只读不写），
   用 `vcs_oracle.ps1` 扩展对拍；这是「`.code` 与 `.git` 互读」的唯一入口，也是最大的一块。
5. **submodule 起步**：tree entry mode `160000`（gitlink）读写、`vcs submodule add/status/list`、
   `.code/config` 的 `submodule.<name>.url`、clone/fetch 的 `--recurse` 边界、index mode 160000、
   递归 depth/路径安全；先做**只读检出**（能 clone 出含 submodule 的工作区）再谈更新。
6. **命令面补全（顺延项）**：`push --force-with-lease`、`push --prune/--delete`、`--all --tags` 组合、
   fetch refspec 配置、`pull`、`ls-remote`、`FETCH_HEAD`、pack-aware remote transport（packed 远端免 unpack）、
   网络传输（[115](115-p118-remote-push-fetch.md) §6 队列）。
7. **测试固化**：把 §4.2 的 5 条扩成「push --all/--tags → clone/fetch → 断言 refs/oid → gc --pack →
   verify --pack → unpack → verify」的往返矩阵；`vcs_oracle.ps1` 增 `.code` 容器一致性检查
   （无 git 则 skipped）；fetch 摘要行/help 的旧新差分脚本更新。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P122**（`fetch --tags/--prune`、`push --all/--tags`（逐 ref 输出 + 每 ref 容错）、`gc --pack`（可达清理 + 追加打包 + projected dry-run 计数）；**不实现网络/refspec 配置/git pack/zlib/delta/repack/--force/reflog expire/submodule**） |
| 新增（文档） | `doc/code-database/119-p122-remote-refspec-gc-pack.md`（本文，doc-worker46，task-117） |
| 新增（实现，写域外） | 无新文件（扩 `code_vcs_remote.{h,cpp}`、`code_vcs_gc.{h,cpp}`、`code_vcs.cpp`、`code_vcs.h`；build 源 38 不变） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P122 remote refspec/tags + gc --pack`（条目 35 不变） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker46 实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=124 links=1775`（doc-worker46 实测，2026-12-01；Lead 集成后复查） |
| smoke | **573 → 578**（+5：fetch tags / fetch prune / push all / push tags / gc pack；旧 573 零回归；设计见 §4.2） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，38 源 -->` |
| 旧/新差分 | `<!-- LEAD: 单分支 push/普通 gc/gc --dry-run 差异=0；fetch 步预期 +" tags=0 pruned=0"；help 步 +6 行（64 行） -->` |
| action_diff | `<!-- LEAD: 20/20/20 不变（不动动作表） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok（无 git 则 skipped） -->` |
| 实现轮自测 | `<!-- LEAD: remote2-worker 隔离编译 0/0、selftest 全 PASS、smoke 573 零回归、共享 exe 未覆盖 -->` |
| 实现快照 | remote.cpp/h **1,392/106**、gc.cpp/h **496/58**、code_vcs.cpp/h **1,330/238**、24 文件 **13,595 行**、help **64 行**（2026-12-01 06:09–06:10 只读核对） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；P121 基线 05:57 快照；P122 实现 06:09–06:10 落盘；官方门禁由 Lead 集成回填 |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p122`（Lead 决定是否推送） |

---

## 附录 A：P122 选项 / 输出 / 退出码速查

| 命令 | 选项 | 语义要点 | 成功行 | 失败 |
| --- | --- | --- | --- | --- |
| `vcs fetch <remote>` | — | P118 原样：复制 loose + 更新 tracking ref，tags 只同步计数 | `vcs_fetch=ok remote=… refs=… objects=… tags=0 pruned=0` | 旧错误 |
| `vcs fetch <remote> --tags` | `--tags` | 同步 `refs/tags/*`；冲突在零写阶段拒绝 | 上面 + `tags=<远端 tag 数>` | `tag conflict:` / `remote tag object missing …` |
| `vcs fetch <remote> --prune` | `--prune` | 删 `refs/remotes/<name>/*` 中远端已无者（含 reflog） | 上面 + `pruned=<删除数>` | `can not remove ref:` / `can not remove ref log:` |
| `vcs push <remote> <branch>` | — | P118 原样单 ref；non-ff 拒绝（整条命令） | `vcs_push=ok remote=… branch=… from=… to=… objects=…` | `non-fast-forward` |
| `vcs push <remote> --all` | `--all` | 全部本地分支；non-ff 单 ref 拒绝、其它继续 | `vcs_push_ref=ok branch=<b> …` ×N + `vcs_push=ok remote=… refs=accepted objects=copied` | `vcs_push_ref=fail …` + `vcs_push=fail …` exit 1；空集 `no local branches to push` |
| `vcs push <remote> --tags` | `--tags` | 全部本地 tag（annotated 带 tag 对象/目标链）；冲突单 ref 拒绝 | `vcs_push_ref=ok branch=tag <name> …` ×N + `vcs_push=ok …` | 同上（空集 `no local tags to push`） |
| `vcs gc` | — | P119 原样：可达遍历 + 删不可达 loose | `vcs_gc=ok reachable=N pruned=P` | 旧错误 |
| `vcs gc --dry-run` | `--dry-run` | P119 原样：只报 reachable | `vcs_gc=ok reachable=N pruned=0 dry_run=1` | 旧错误 |
| `vcs gc --pack` | `--pack` | 可达清理 + 剩余 loose 追加进累积 pack + 删 loose | `vcs_gc=ok reachable=N pruned=P packed=K` | pack worker 的 `corrupt pack:` / `can not remove loose object:`（stderr） |
| `vcs gc --pack --dry-run` | `--pack --dry-run` | 不写不删，报 projected pruned/packed | `vcs_gc=ok reachable=N pruned=P packed=K dry_run=1` | usage/旧错误 |

## 附录 B：预检 / 写序 / 失败点

| 命令 | 写序 | 失败点与后果 |
| --- | --- | --- |
| `fetch --tags/--prune` | ① 读远端 refs → ② tag 冲突/名合法预检 → ③ 复制对象 → ④ 更新 tracking refs → ⑤ 写 tag refs → ⑥ prune 删除 → ⑦ 摘要 | ② 失败 = **零写**；③ 之后失败（tag 目标缺失/写 tag ref 失败/prune 删除失败）= tracking ref 已更新（甚至部分 tag/prune 完成），无事务 |
| `push <branch>` | ① 本地 ref/remote 守卫 → ② 远端 old → ③ non-ff 判定 → ④ 复制可达对象 → ⑤ 原子更新远端 ref → ⑥ 远端 HEAD（unborn） | P118 原样：non-ff 在任何写之前；ref 是唯一原子点 |
| `push --all/--tags` | 对每个 ref（排序）依次：① 读远端 old → ② non-ff/tag 不可变判定 → ③ 拒绝则打 fail 行 continue → ④ 收集/复制对象 → ⑤ 更新/创建远端 ref → ⑥ 打 ok 行；全部之后：⑦ HEAD（仅 --all，unborn，master 优先）→ ⑧ 汇总行/退出码 | 单 ref 的 non-ff/冲突**不中止**其它 ref；硬错误（对象不可读/ref 写失败）立即 return 1；无回滚、无跨 ref 事务：已 accepted 的 ref 保留 |
| `gc --pack` | ① 解析/守卫 → ② 可达 walk → ③ 删不可达 loose（dry-run 只计数）→ ④ packed>0 时调 pack worker（stdout 重定向）→ ⑤ 输出单行 | ③ 失败 = 部分不可达已删；④ 失败（旧 pack 损坏/删 loose 失败）= 不可达已删、pack 可能部分落盘（P121 两次 rename 窗口），exit 1；⑤ 输出前无额外校验 |
| `gc --pack --dry-run` | ① walk → ② 计数（pruned/packed）→ ③ 输出 | 不写不删；投影不校验内容（§5 #15） |
