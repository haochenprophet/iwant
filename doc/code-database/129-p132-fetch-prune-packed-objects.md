# 129 P132：fetch --prune 接入 delete_ref + 远端 packed 对象（VSPK v1/v2/v3 直读、`vcs_fetch_prune_line` 逐行输出）

> **轮次**：P132 = P131（[128-p131-ref-delete.md](128-p131-ref-delete.md)）之后的续轮。
> P131 已在 refs 层落盘 `Ccode_vcs_refs::delete_ref`（loose + packed 双删、`^peeled` 行随删、
> reflog/空目录清理、坏 packed fail-closed，[code_vcs_refs.h:101](../../src/code/code_vcs_refs.h)、
> [code_vcs_refs.cpp:1023-1097](../../src/code/code_vcs_refs.cpp)），但 fetch `--prune` 仍走 P122 的
> remote.cpp 内 `code_vcs_remote_delete_ref`（只删 loose 文件与 reflog，
> [code_vcs_remote.cpp:633-661](../../src/code/code_vcs_remote.cpp)），**本地 packed-only 的 tracking ref 删不掉**
> （[128 §5 #5](128-p131-ref-delete.md) 原话：`fetch --prune` 尚未接入 `delete_ref`）；
> 同时对象传输自 P118 起只扫描远端 **loose** 对象（[code_vcs_remote.cpp:362-410](../../src/code/code_vcs_remote.cpp)），
> P121 的 VSPK `objects.pack`（v1/v2/v3，[code_vcs_pack.h:9-56](../../src/code/code_vcs_pack.h)）**必须远端先
> `vcs unpack` 才能被 fetch/push/clone 看见**（P130 只统一了 ref 读侧，不碰对象读，[127 §5 #2](127-p130-remote-packed-refs.md)；
> [code_vcs_pack.h:143-147](../../src/code/code_vcs_pack.h) 的 `missing behavior` 原话）。
> **任务**：① 把 fetch `--prune` 的删除路径切到 `delete_ref`（loose + packed + reflog 双删）并新增
> `vcs_fetch_prune_line <ref> <old>` 逐行输出；② 让 fetch/clone 的对象枚举覆盖远端 **loose ∪ VSPK pack**
> （逐对象读取仍走 ODB 既有的 loose 优先 → VSPK v1/v2/v3 回退），坏 pack/index **fail-closed**；
> ③ push 写侧保持「只写 loose、不重写/不 repack 远端 pack」；④ **tags 不参与 prune**。
> **输出契约**：P0–P131 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与 `help` 既有行
> **全部不变**；本轮只做**加法**（1 类新逐行输出）与 **4 处行为修复**（packed-only tracking ref 真正被删、
> 远端 packed 对象不再需要先 unpack、坏远端 pack/index 不再被当成空、远端 ref tip 对象到位校验）。`vcs help` **74 行不变**、
> build **39 源不变**、动作表/枚举不变、capability **35 条只改 note**、smoke **605 + 4 = 610**
> （4 条断言由 Lead 在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 落盘，见 §4.2）。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json) 只在
> `vcs-object-store` 的 note 末尾追加 `; P132 fetch prune packed objects`（条目数 **35 不变**）。
> `src/code/code_vcs_remote.*`、`src/code/code_vcs_pack.*`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1)、
> [build.ps1](../../ai/code-package/validation/build.ps1) 由 P132 实现轮与 Lead 持有，本文只读校准；
> **不执行任何 git 写操作**。
> **口径**：本文是**设计/契约文档**（P132 实现落盘前的合同 + 落盘核对）。§1/§2 的行号基于 2026-12-01
> P131 末基线（`code_vcs_remote.h` **115** 行、`code_vcs_remote.cpp` **1,375** 行、`code_vcs_pack.h` **189** 行、
> `code_vcs_pack.cpp` **2,998** 行、`code_vcs_refs.h` **114** 行、`code_vcs_refs.cpp` **1,212** 行、
> `code_vcs.cpp` **1,531** 行、`code_vcs.h` **339** 行；`vcs help` **74** 行、smoke **605** 断言、
> build **39 源**、capability **35/35/0/0**），落盘后行号会移动、**以最终代码为准**；
> 实现轮实测、官方 build/build_gen/smoke、自测/对拍全部用 `<!-- LEAD: ... -->` 标出（§4/§7），由 Lead 回填。

---

## 0. 结论摘要

1. **两个缺口、一个共同根因**：P131 之后「删 ref」在 refs 层已经有了（`delete_ref`），但 fetch `--prune`
   没有接线；P121 之后「读 packed 对象」在 ODB 层也已经有了（`Ccode_vcs_odb::read_object` 的
   loose→pack 回退，[code_vcs_odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)），但远端传输层
   **只按 loose 文件枚举对象名**。两者都不是「缺能力」，而是**缺接线/缺枚举**：本轮补的就是这两条接线，
   不新增对象格式、不新增 refs 存储语义。
2. **prune 接入 `delete_ref`**：fetch 的 prune 段（[code_vcs_remote.cpp:962-980](../../src/code/code_vcs_remote.cpp)）
   把 `code_vcs_remote_delete_ref` 换成 `Ccode_vcs_refs::delete_ref(ref, found)`，并删除 remote.cpp 里的
   三个专用 helper（`code_vcs_remote_remove_dir`/`remove_empty_parents`/`delete_ref`，
   [:608-661](../../src/code/code_vcs_remote.cpp)）。删除顺序沿用 P131：**先 packed 重写、后删 loose**，
   所以任意中间失败只会留下「ref 仍在（旧值）」，**不会让被删的 tracking ref 从 packed 复活旧值**。
3. **现状 bug（本文实测，P131 末 `code_cli.exe`，§1.2）**：手工构造 packed-only tracking ref 后执行
   `vcs fetch origin --prune` → `vcs_fetch=ok ... pruned=1` **exit 0**，但 `.code/packed-refs` 里该行仍在，
   `vcs rev-parse refs/remotes/origin/topic` 仍返回旧 oid——**pruned 计数说谎、被删 ref 复活**。
   这就是「delete_ref 已存在但未接入」的直接后果。
4. **逐行输出 `vcs_fetch_prune_line <ref> <old>`**：每真正删掉一条 stale tracking ref 打印一行（stdout），
   满足「可审计的 prune」；汇总行 `vcs_fetch=ok remote=... refs=N objects=M tags=T pruned=P`
   **格式与字段顺序逐字节不变**（[code_vcs_remote.cpp:982-983](../../src/code/code_vcs_remote.cpp)），
   `pruned=P` 仍只统计真正删掉的条数。
5. **tags prune 语义：`--prune` 永远不删本地 `refs/tags/*`**（加不加 `--tags` 都一样）。`--tags` 仍是
   P122 的加性同步（缺则写、同 oid 跳过、不同 oid 冲突且**在任何本地写之前**失败，[:899-929](../../src/code/code_vcs_remote.cpp)）；
   远端 tag 消失时本地 tag 保留（只是不再被更新）。理由：本引擎没有 tag 归属/远端 tracking-tag 命名空间，
   删用户本地 tag 不可安全判定；git 的 `fetch --prune` 同样只剪 tracking 分支，剪 tag 要 `--prune-tags`（P133）。
6. **远端 packed 对象：枚举补全、读取复用既有回退**。fetch/clone 的对象名集合从「远端 loose fan 目录」
   扩成「远端 loose ∪ `objects.pack.idx`」：新增 pack 层只读 lister
   `code_vcs_pack_list_objects(repo_dir, oids, err)`（复用 P121 的 index 校验/加载，§2.5）；
   逐对象读取**不需要新读路径**——`remote_odb.repo_dir` 已指向远端 `.code`（[code_vcs_remote.cpp:894](../../src/code/code_vcs_remote.cpp)），
   `code_vcs_remote_copy_into` 的 `from_odb.read_object` 自然走 loose 文件优先、缺失回退
   `code_vcs_pack_read_object`（[pack.cpp:2254-2292](../../src/code/code_vcs_pack.cpp)），后者按容器版本
   **v3（49 字节头 + 真 deflate）/ v2（stored-block zlib）/ v1（逐字节 payload）** 解码，
   再与 index/记录 oid 比对；copy_into 还会重哈希校验内容地址（[:436-443](../../src/code/code_vcs_remote.cpp)）。
7. **现状 bug（本文实测，§1.3）**：远端 `vcs pack --prune` 后——`vcs clone` **exit 1**
   `object not found: <head>`；`vcs fetch` **exit 0 且 objects=0**（静默复制 0 个对象，却更新了 tracking ref，
   本地留下指向缺失对象的 ref）；`vcs fetch --tags` **exit 1**
   `remote tag object missing (run unpack on the remote): refs/tags/v1`（[:950-958](../../src/code/code_vcs_remote.cpp)）；
   远端 `objects.pack.idx` 损坏时 fetch 也 **exit 0 objects=0**（坏 index 被 `code_vcs_pack_lookup` 吞成
   「not found」，[pack.cpp:1366-1390](../../src/code/code_vcs_pack.cpp)）。P132 把以上几类全部改成
   **fail-closed 或成功复制**，不允许「静默 0 对象」。
8. **push 写侧不变（策略固定下来）**：push 的对象写仍是「远端已有（loose ∪ pack index 的 `has_object`）就跳过，
   缺的写 loose」（[remote.cpp:1145-1147](../../src/code/code_vcs_remote.cpp)、[:1209-1211](../../src/code/code_vcs_remote.cpp)）；
   ref 仍写 loose（lock+rename），HEAD 只在 unborn 时改；**不写、不删、不 repack 远端 `objects.pack`**。
   实测（§1.4）：向已 `pack --prune` 的远端再 push 一个提交 → `vcs_push=ok ... objects=3` exit 0，
   新对象以 3 个 loose 文件写入，远端 pack/index 字节与 mtime 未变，`rev-parse` 正常。
   另外 fetch 在写 ref 前新增 **ref tip 对象到位校验**（§2.7、§2.2 第 5.5 步），避免在远端损坏时把 tracking ref
   写成指向缺失对象。
9. **冻结面**：无新子命令/无新参数/无新 help 行（`--tags`/`--prune` 语义与帮助文本不变）、无新 `.cpp`
   （build 39 源不变）、无新动作表/枚举（`vcs`=BIT20、`CODE_ACTION_COUNT`=21 不变）、capability 35 条只改 note；
   `code_vcs.cpp`/`code_vcs.h`/`code_vcs_refs.*` **零改动**（`delete_ref` 已由 P131 落盘）；smoke 只**新增** 4 条断言
   （605 → 610），既有 605 条断言的期望值不修改。
10. **规模（设计目标，落盘观测以 Lead 为准）**：`code_vcs_remote.h` 115 → **约 120**（P132 契约注释）、
    `code_vcs_remote.cpp` 1,375 → **约 1,400**（prune 切 delete_ref + 行输出 + 对象枚举合并；删除 3 个 prune helper）、
    `code_vcs_pack.h` 189 → **约 195**（`code_vcs_pack_list_objects` 声明/契约）、
    `code_vcs_pack.cpp` 2,998 → **约 3,050**（lister + index 校验复用）、`smoke.ps1` 1,840 → **约 1,890 行**（+4 断言 + 夹具）；
    `vcs help` **74 行**、build **39 源**、capability **35 条**。
11. **限制（先写在前面）**：远端仍是**本地路径协议**（无网络/认证）；push 写入的 loose 对象**不会自动 repack**
    进远端 pack；`prune` 只删 ref，**不递归回收对象、不写 reflog 删除记录**；**远端 tag peel 不支持**
    （`--tags` 只比 raw oid，不消费远端 `^peeled`、不递归 peel tag→tag→commit）；**tags 不参与 prune**
    （无 `--prune-tags`/归属跟踪）；`pack-refs` 仍只折叠 `refs/heads|tags`，packed-only tracking ref
    只来自手工/外部构造；坏远端 pack 在 fetch 枚举时 fail-closed，但 push 的 `has_object` 仍把坏 index
    当「不存在」（重复写 loose，幂等但不报错）；无 CAS/跨进程锁；逐对象读 pack 无缓存。

---

## 1. 背景

### 1.1 P129–P131 落盘后的三层存储：refs 已双写、对象已双读、远端传输仍 loose-only

P129 给 `.code` 建了 packed-refs，P130 把 loose+packed 合并读提升为 refs 层共享读取器，
P131 补了 ref 删除。2026-12-01 P131 末基线的职责边界：

| 能力 | 现有实现 | 位置 |
| --- | --- | --- |
| 单 ref 合并读（loose 优先 → packed 回退） | `code_vcs_read_repo_ref` | [refs.h:41-44](../../src/code/code_vcs_refs.h)、[refs.cpp:416-466](../../src/code/code_vcs_refs.cpp) |
| 前缀枚举（loose ∪ packed，loose 覆盖，递归） | `code_vcs_list_repo_refs` | [refs.cpp:468](../../src/code/code_vcs_refs.cpp) |
| **删 ref（loose + packed 双删 + reflog/空目录）** | `Ccode_vcs_refs::delete_ref` | [refs.h:101](../../src/code/code_vcs_refs.h)、[refs.cpp:1023-1097](../../src/code/code_vcs_refs.cpp) |
| **删 tracking ref（仅 loose）+ reflog（fetch prune 专用）** | remote.cpp 内 `code_vcs_remote_delete_ref` | [remote.cpp:633-661](../../src/code/code_vcs_remote.cpp) |
| 远端 ref 读（push 旧值/HEAD/枚举） | P130 共享读取器 | [remote.cpp:895-898](../../src/code/code_vcs_remote.cpp)、[:1121](../../src/code/code_vcs_remote.cpp)、[:1198](../../src/code/code_vcs_remote.cpp) |
| 对象读（loose 优先 → VSPK pack v1/v2/v3 回退） | `Ccode_vcs_odb::read_object` → `code_vcs_pack_read_object` | [odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)、[pack.cpp:2254-2292](../../src/code/code_vcs_pack.cpp) |
| 对象存在性（loose ∪ pack index） | `Ccode_vcs_odb::has_object` | [odb.cpp:814-822](../../src/code/code_vcs_odb.cpp) |
| **远端对象名枚举（仅 loose fan 目录）** | `code_vcs_remote_scan_objects` | [remote.cpp:362-410](../../src/code/code_vcs_remote.cpp) |
| **远端 pack 对象名枚举** | **不存在**（本轮新增 pack lister） | 本轮 |
| 对象写（loose 原子写） | `Ccode_vcs_odb::store_object` | [remote.cpp:444](../../src/code/code_vcs_remote.cpp) |

也就是说：**对象层的「双读」已经完整，缺的是远端传输层的「枚举」**——fetch/clone 只问
「`objects/<2hex>/<62hex>` 有哪些文件」，从不去看 `objects.pack.idx`；而 prune 的删除路径
还是 P122 的 loose-only helper，没有跟上 P131 的 `delete_ref`。这两条都是**接线缺口**，不是格式/存储缺口。

### 1.2 现状实测 A：`fetch --prune` 只删 loose，packed-only tracking ref 复活

P131 末 `code_cli.exe`（`ai/code-package/validation/code_cli.exe`，2026-12-01 12:04:36 构建），
`%TEMP%` 临时仓库、未执行 git：

```text
# 夹具：A 仓 commit → push 到 bare 远端 origin（master/topic）→ fetch 得到两条 tracking ref
> code_cli.exe vcs fetch origin
vcs_fetch=ok remote=origin refs=2 objects=0 tags=0 pruned=0        exit 0

# 把 refs/remotes/origin/topic 做成「只在 packed-refs 里」：
#   写 .code\packed-refs: "# pack-refs with: peeled fully-peeled sorted\n<topic oid> refs/remotes/origin/topic"
#   删除 .code\refs\remotes\origin\topic（loose）
# 再删远端 branch topic（bare 远端上 vcs branch -D topic），然后：
> code_cli.exe vcs fetch origin --prune
vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=1        exit 0
# 但 .code\packed-refs 中 refs/remotes/origin/topic 那行仍在：
> code_cli.exe vcs rev-parse refs/remotes/origin/topic
vcs_rev=<topic oid>                                                exit 0   ← 被 prune 掉的 ref 从 packed 复活
```

**根因**：`code_vcs_remote_delete_ref` 只做 `remove(<repo>/.code/refs/remotes/...)` 与 reflog 删除
（[remote.cpp:636-660](../../src/code/code_vcs_remote.cpp)），不碰 packed-refs；而读取顺序是 loose 优先、
**缺失回退 packed**（[refs.cpp:416-466](../../src/code/code_vcs_refs.cpp)），所以 packed 行立刻把旧值复活。
这正是 P131 §5 #5 记录、§6 #3 建议的正解（接 `delete_ref`）。

### 1.3 现状实测 B：远端 packed 对象必须先在远端 `vcs unpack`（或静默 0 对象 / 直接失败）

同一 P131 末 exe，`%TEMP%` 临时仓库（源仓 commit + tag v1/v2 后 `vcs pack --prune`，源仓 loose 对象数归 0，
只剩 `objects.pack`/`objects.pack.idx`）：

```text
> code_cli.exe vcs clone <packed-source> clone1
vcs_error: object not found: <head commit oid>                     exit 1

> code_cli.exe vcs fetch origin                                    # 目标仓 init + remote add 后
vcs_fetch=ok remote=origin refs=3 objects=0 tags=0 pruned=0        exit 0   ← 静默成功但 0 对象

> code_cli.exe vcs fetch origin --tags
vcs_error: remote tag object missing (run unpack on the remote): refs/tags/v1   exit 1

# 远端 objects.pack.idx 写成 'garbage' 后（pack 本身完好）：
> code_cli.exe vcs fetch origin
vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=0        exit 0   ← 坏 index 被当空 pack
```

**根因**：① `code_vcs_remote_scan_objects` 只遍历 loose fan 目录
（[remote.cpp:362-410](../../src/code/code_vcs_remote.cpp)），远端 loose 已被 `pack --prune` 清空时
枚举结果就是 0 个 oid；② fetch 的 tags 写回前用「本地对象库是否已有 tag 对象」做检查
（[:950-958](../../src/code/code_vcs_remote.cpp)），packed 远端永远过不了；③ 坏 index 在
`code_vcs_pack_lookup` 里被当成「not found」（[pack.cpp:1366-1390](../../src/code/code_vcs_pack.cpp) 注释原话
`a missing or unreadable index is reported as "not found"`），于是 fetch 把坏存储当空存储。
三者合起来正是 P130 §5 #2、[127 §6 #5](127-p130-remote-packed-refs.md)、[126 §6 #9](126-p129-pack-refs.md)
反复点名的「远端 packed 对象传输」缺口。

### 1.4 现状实测 C：push 到 packed 远端今天就能工作（写侧策略应保留）

同样是 P131 末 exe：

```text
# bare 远端先被 push 一次，然后在远端 vcs pack --prune（objects.pack/.idx 已存在）
> code_cli.exe vcs push origin master                              # 本地新增一个提交后
vcs_push=ok remote=origin branch=master from=<old> to=<new> objects=3   exit 0
# 远端 pack/index 字节与 mtime 未变；远端 objects/ 下多出 3 个新 loose 文件；远端 rev-parse master 正常
```

原因：push 的对象拷贝用 `to_odb.has_object` 跳过远端已有对象（[odb.cpp:814-822](../../src/code/code_vcs_odb.cpp)
= loose ∪ pack index），缺的写 loose；ref 写 loose 覆盖 packed 旧值（P129 loose-first 语义）。
所以 P132 **不改 push 写侧**，只把这条策略写进契约（§2.8），避免实现轮「顺手」把远端 pack 也重写了。

### 1.5 为什么必须现在补（P131 / P130 / P121 的遗留）

1. **P131 的删除正解没有闭环**：[128 §5 #5](128-p131-ref-delete.md) 明确 `delete_ref` 只作用于本地
   `branch -d`/`tag -d`，fetch `--prune` 仍是 loose-only；[128 §6 #3](128-p131-ref-delete.md) 把
   「fetch `--prune` 接入 `delete_ref`」列为下一轮第一建议。不接，则 P131 的「双删」在 prune 路径上不存在。
2. **P130 的 packed-refs 读侧只解决了一半**：远端 refs 能读 packed，但远端 **objects.pack** 仍要手工
   `unpack`；一个 `pack --prune` 过的远端对 fetch/clone 而言是「refs 在、对象不在」的半个仓库。
3. **静默 0 对象是正确性 bug，不只是能力缺口**：fetch exit 0 却更新了 tracking ref，本地仓库随后
   `log`/`checkout`/`gc` 会遇到缺失对象；clone 则直接 exit 1。**坏 index 当空**同样危险——
   它把「存储损坏」伪装成「远端是空仓库」。P132 必须让这两类变成显式错误。
4. **对象格式已稳定，成本低**：VSPK v1/v2/v3 的读侧在 P121–P126 已收敛到唯一入口
   `code_vcs_pack_read_object`（[pack.cpp:2254-2292](../../src/code/code_vcs_pack.cpp)），
   ODB 的 loose→pack 回退已存在（[odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)），
   本轮只需补「对象名集合」的枚举，不动任何字节格式。

### 1.6 git 语义参照（本轮的对照基准，git 2.45.2）

| git 行为 | 语义 | 本项目对应 |
| --- | --- | --- |
| `git fetch --prune` | 删除远端已不存在的 `refs/remotes/<name>/*` tracking 分支 | `vcs fetch <remote> --prune`：删 `refs/remotes/<name>/**`（loose+packed 双删），**新逐行输出** |
| `git fetch --prune --tags` | 仍只剪 tracking 分支，**不删本地 tag**（删 tag 要 `--prune-tags`） | 同：`--prune` 不删 `refs/tags/*`；`--tags` 加性同步 |
| `git fetch-tags` / tag 不可变 | 本地已有同值 tag 跳过，不同值拒绝 | P122 既有语义不变（raw oid 比较，不 peel） |
| git 读 packed 对象 | 仓库对象层透明（loose/pack 由 odb 层统一） | P132 让远端传输层也透明：枚举 loose ∪ pack，读取走既有回退 |
| `git push` 到 packed 仓库 | 新对象写成 loose（或由 receive-pack 自行 repack），不要求先 unpack | 同：push 写 loose，不重写远端 pack（不自动 repack） |
| `git fetch` 遇到坏 pack | 报错（`fatal: ...`），不会当成空仓库 | P132 fail-closed：坏远端 pack/index = `vcs_error` + exit 1（不再静默 0 对象） |

与 git 的差异（如实）：本引擎远端是本地路径协议，没有 network transport/negotiation；prune 的
tracking ref 布局是 `refs/remotes/<name>/<branch>`（与 git 同构），但 tag 没有 tracking 命名空间；
`--prune` 的逐行输出格式是本引擎自有（`vcs_fetch_prune_line`），git 只有 stderr 的 `- [deleted]` 行。

### 1.7 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **新增行为** | fetch `--prune` 走 `delete_ref` 双删；`vcs_fetch_prune_line <ref> <old>` 逐行输出；fetch/clone 枚举并复制远端 packed 对象（VSPK v1/v2/v3 直读）；坏远端 pack/index fail-closed |
| **修复** | ① packed-only tracking ref 不再复活（pruned 计数如实）；② packed 远端 clone 不再 `object not found`；③ packed 远端 fetch 不再静默 objects=0/不再报 `run unpack on the remote`；④ 坏 index 不再被当空 |
| **不变** | 既有全部子命令/输出/退出码/对象 oid/VSPK 字节/help 74 行/动作表/枚举/build 39 源；push 写侧；tags 同步语义；clone 只复制 `refs/heads`；fetch 汇总行字段与顺序 |
| **不做** | 网络 transport/auth、协议协商、force/force-with-lease/CAS、`push --delete`/远端 ref 删除同步、`--prune-tags`/tag 归属、远端 packed 写/自动 repack、`pack-refs` 折叠 `refs/remotes`、`--dry-run`、对象回收（gc）、submodule/gitlink |

---

## 2. 设计

### 2.1 改动面（P131 末基线 → P132 设计目标）

| 文件 | P131 末（本文实测） | P132 目标 | 角色 |
| --- | --- | --- | --- |
| [code_vcs_remote.h](../../src/code/code_vcs_remote.h) | **115** | **约 120**（P132 契约注释：prune 行、packed 对象枚举/读取、push 写侧策略；`missing behavior` 更新） | 契约注释 |
| [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) | **1,375** | **约 1,400**（prune 切 `delete_ref` + 逐行输出；对象枚举 = loose ∪ pack index；删 3 个 prune helper；错误面） | prune/传输 |
| [code_vcs_pack.h](../../src/code/code_vcs_pack.h) | **189** | **约 195**（新增 `code_vcs_pack_list_objects` 声明与契约；`missing behavior` 更正） | pack 读 API |
| [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) | **2,998** | **约 3,050**（lister：复用 `open_read`/`read_pack_header`/`load_index`，pack 缺失=空、坏 index=错误） | pack 读 API 实现 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,531** | **1,531 不变**（无新命令/参数/help 行；`vcs help` 仍 74 行） | 命令层 |
| [code_vcs.h](../../src/code/code_vcs.h) | **339** | **339 不变**（P122/P130 注释已覆盖 fetch 契约，P132 只补 remote/pack 注释） | 契约注释 |
| [code_vcs_refs.h/.cpp](../../src/code/code_vcs_refs.h) | 114 / 1,212 | **不变**（`delete_ref` 由 P131 提供，本轮只调用） | refs 层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **605 断言**（1,840 行） | **610**（+4，§4.2；由 Lead 落盘） | 门禁断言（实现轮/Lead 写域） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源**（73 行） | **39 源不变**（不新增 `.cpp`） | 编译门禁 |
| [capability.json](../../ai/code-package/validation/capability.json) | **35 条**（`vcs-object-store` note 末条 `P131 branch/tag delete`） | **35 条**（note 追加 `; P132 fetch prune packed objects`） | 能力矩阵（本文写域） |

> 行数为 2026-12-01 本文档轮的 `([System.IO.File]::ReadAllLines(...)).Length` 实测；
> P132 落盘后的真实行数、help 行数与门禁输出以 Lead 回填为准（`<!-- LEAD: ... -->`）。

### 2.2 prune 流程：枚举远端 refs → 本地 tracking refs 差集 → `delete_ref` 双删

**执行顺序（fetch 全流程，prune 在最后一步）**：

| 步 | 动作 | 现状/改动 | 依据 |
| --- | --- | --- | --- |
| 1 | 解析 `--tags`/`--prune` 与 remote 名（语法逐字节不变） | 不变 | [remote.cpp:840-870](../../src/code/code_vcs_remote.cpp) |
| 2 | `find_repo()` + 定位远端 `.code`（`code_vcs_remote_locate`） | 不变 | [:871-893](../../src/code/code_vcs_remote.cpp) |
| 3 | **枚举远端 refs**：`code_vcs_list_repo_refs(remote_code, "refs/heads", heads)`、`"refs/tags", tags`（loose ∪ packed，P130） | 不变 | [:895-898](../../src/code/code_vcs_remote.cpp) |
| 4 | `--tags` 冲突预检（在任何本地写之前完成） | 不变 | [:899-929](../../src/code/code_vcs_remote.cpp) |
| 5 | **枚举+复制远端对象**：`scan_objects`（loose）**∪ `code_vcs_pack_list_objects`（pack）** → 合并去重 → `copy_into`（逐对象 loose→pack 读、重哈希、写本地 loose） | **改**（§2.5/§2.6） | [:930-933](../../src/code/code_vcs_remote.cpp) |
| 5.5 | **校验远端 ref tip 对象已就位**：第 3 步枚举出的每个 heads/tags tip（annotated tag 是 tag 对象 oid）在本地 odb 中必须 `has_object` 为真，否则 `vcs_error: object not found: <oid>` + exit 1（不把 tracking ref 写成指向缺失对象；tags 沿用 P122 的 `remote tag object missing` 检查） | **新增**（fail-closed 面，§2.7） | 设计 |
| 6 | 更新 `refs/remotes/<name>/<branch>`（`update_ref_atomic`，loose + reflog） | 不变 | [:934-949](../../src/code/code_vcs_remote.cpp) |
| 7 | 写 `refs/tags/*`（`create_ref_locked`；tag 对象已随第 5 步复制，既有「本地对象库是否已有该对象」检查**保留**——它只对真正悬空的远端 tag ref 报错，packed 远端不再误报） | 改：检查保留，仅语义恢复正确 | [:950-961](../../src/code/code_vcs_remote.cpp) |
| 8 | **prune**：`this->refs->list_refs("refs/remotes/<name>", tracking_refs)`（本地 loose ∪ packed）→ 与第 3 步 heads 差集 → 逐条 `delete_ref` + 逐行输出 | **改**（§2.2 表下） | [:962-980](../../src/code/code_vcs_remote.cpp) |
| 9 | 汇总行（不变） | 不变 | [:981-984](../../src/code/code_vcs_remote.cpp) |

**prune 段的目标实现**（替换现有 963-980 行）：

```cpp
//P132: prune goes through Ccode_vcs_refs::delete_ref (P131): both stores lose the ref
//(a loose-only delete would let a stale packed line resurrect it through the loose-first
//read), the ref reflog is removed with it and a packed-only tracking ref is finally
//deletable. The old value is read first for the "vcs_fetch_prune_line <ref> <old>" line;
//a ref that vanished between the list and the delete (found=false) is skipped, not an
//error. The object transfer and the tracking ref updates above already succeeded, so a
//prune failure leaves the fetched data in place and only the remaining stale refs
//deleted - a retry converges.
std::string tracking_root = std::string(CODE_VCS_REMOTE_REF_PREFIX) + name;
std::map<std::string, std::string> tracking_refs;
if (this->refs->list_refs(tracking_root, tracking_refs) != 0) return 1;
for (it = tracking_refs.begin(); it != tracking_refs.end(); ++it)
{
    std::string branch = it->first.substr(tracking_root.size() + 1);
    std::string old_sha;
    bool found = false;
    bool deleted = false;

    if (heads.find("refs/heads/" + branch) != heads.end()) continue;
    if (code_vcs_read_repo_ref(this->repo_dir, it->first, old_sha, found) != 0) return 1;
    if (!found) continue;//concurrently removed: nothing to report, not an error
    if (this->refs->delete_ref(it->first, deleted) != 0) return 1;
    if (!deleted) continue;
    printf("vcs_fetch_prune_line %s %s\n", it->first.c_str(), old_sha.c_str());
    ++pruned;
}
```

**删除顺序不变式**（沿用 P131，[refs.cpp:1023-1027](../../src/code/code_vcs_refs.cpp) 注释原话）：
`delete_ref` 先严格校验 packed → 过滤目标行与其 `^peeled` 行 → 原子整份重写 packed → 删 loose 文件 →
清空目录 → 删 reflog。**先 packed 后 loose** 保证任意中间失败只可能是「ref 仍在（旧值）」，
不会出现「loose 已删、packed 旧值复活」——这正是 §1.2 bug 的反面。

**要删除的旧 helper**（本轮不再有调用者，净减约 40 行）：

| helper | 位置 | 处理 |
| --- | --- | --- |
| `code_vcs_remote_remove_dir` | [remote.cpp:608-616](../../src/code/code_vcs_remote.cpp) | 删除（`delete_ref` 内部有 P131 的空目录清理） |
| `code_vcs_remote_remove_empty_parents` | [:618-631](../../src/code/code_vcs_remote.cpp) | 删除（同上） |
| `code_vcs_remote_delete_ref` | [:633-661](../../src/code/code_vcs_remote.cpp) | 删除（被 `Ccode_vcs_refs::delete_ref` 取代） |
| 段注释 "local/remote ref helpers (P122 tag sync, prune …)" | [:599-606](../../src/code/code_vcs_remote.cpp) | 改写为 P132 说明（tag sync 仍在，prune helper 已删） |

**为什么 prune 放在最后**：① 对象/ref 复制失败时**不产生任何删除**；② `--tags` 冲突检查在第 4 步，
失败时既不改 ref 也不 prune（P122 既有「fail before writing any ref」语义）；③ prune 只删被第 3 步
确认「远端不再有」的 ref，与第 6 步更新的 ref 集合天然不相交。

### 2.3 `vcs_fetch_prune_line` 输出契约

**格式（stdout，每删一条一行，位于汇总行之前）**：

```text
vcs_fetch_prune_line <tracking-ref> <old-oid>
```

| 字段 | 含义 | 例 |
| --- | --- | --- |
| `<tracking-ref>` | 被删的完整 tracking ref 名 | `refs/remotes/origin/topic` |
| `<old-oid>` | 删除前该 ref 的旧值（64 hex 小写；来自 `code_vcs_read_repo_ref`，loose ∪ packed） | `27cefb48…b712` |

理由：与既有逐行输出同构（`vcs_remote_line <name> <path>`、`vcs_branch_line <name> <oid>`、
`vcs_tag_line <name> <oid>`），一行两字段、无需解析长句；输出完整 ref 名是因为 tracking ref 的
`<branch>` 允许嵌套（`feature/x` → `refs/remotes/origin/feature/x`），短名有歧义。

**不变式**：
1. 只有**真正删掉**的 ref 打印该行；`found=false`（list 与 delete 之间被并发删掉）既不打印也不计数。
2. 汇总行 `vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied> tags=<synced> pruned=<deleted>`
   **逐字节不变**（字段/顺序/前缀都不动）；`pruned` 与逐行条数严格相等。
3. 顺序：按 `std::map` 字节序（`list_refs` 的既有顺序），与 `vcs remote`/`vcs branch` 列表一致；
   不保证与远端 refs 顺序相关。
4. 该行属于**加法**：既有 smoke 断言（如 [smoke.ps1:1655](../../ai/code-package/validation/smoke.ps1)
   `vcs fetch prune` 只匹配 `vcs_fetch=ok .* pruned=[0-9]+`）不受影响。

**错误/失败面**：任何一条删除失败（坏 packed、loose/reflog 删除失败、IO）→ 立即 `vcs_error` + exit 1，
**不打印汇总行**；已删除的前几条保持已删（非事务，与 git 一致），重跑收敛。

### 2.4 tags prune 语义：`--prune` 永远不删本地 tag

| 命令 | tracking 分支 | 本地 `refs/tags/*` |
| --- | --- | --- |
| `fetch origin` | 更新 | 不动 |
| `fetch origin --prune` | 更新 + **删远端已无的** | **不动**（远端 tag 消失也不删本地 tag） |
| `fetch origin --tags` | 更新 | 加性同步：缺则写；同 raw oid 跳过；不同 raw oid = `tag conflict`，**在任何本地写之前** exit 1 |
| `fetch origin --prune --tags` | 更新 + 删 | 加性同步；**不 prune tag** |

**判定理由**：
1. 本引擎没有「这个 tag 是从远端 fetch 来的」的归属信息：`refs/tags/*` 是用户命名空间，本地 `vcs tag`
   创建的 tag 与 fetch 同步的 tag 无法区分；删一个用户本地 tag 是不可接受的破坏。
2. 没有 `refs/remotes/<name>/tags/*` 形式的远端 tracking-tag 命名空间（P118 起 fetch 只写
   `refs/remotes/<name>/<branch>`，[remote.h:55-61](../../src/code/code_vcs_remote.h)），因此「远端 tag
   消失」没有可安全删除的 tracking 对象。
3. 与 git 对齐：`git fetch --prune`（不带 `--prune-tags`）只剪 tracking 分支；tag 删除是显式
   `--prune-tags` 语义（本引擎 P133 建议，§6 #5）。
4. **`--tags` 冲突预检仍在 prune 之前**：若远端某 tag 与本地不同值，命令整体失败，**一个 ref 都不写、
   一条都不 prune**（P122 既有 [remote.cpp:899-929](../../src/code/code_vcs_remote.cpp) 语义不变）。

**输出**：`tags=T` 的语义不变（`--tags` 时为远端 tags 总数；否则 0，[:962](../../src/code/code_vcs_remote.cpp)）；
tag 同步的逐条输出不存在（P122 起就没有），故 P132 无需新增 tag 行。

### 2.5 远端对象枚举：loose ∪ VSPK index（新增 `code_vcs_pack_list_objects`）

**新增 API**（[code_vcs_pack.h](../../src/code/code_vcs_pack.h)，与 `code_vcs_pack_read_object` 并列）：

```cpp
//P132: list every object name of the repository pack store (the fixed pair
//<repo>/.code/objects.pack + <repo>/.code/objects.pack.idx) for the local remote transport.
//An absent pack pair is an empty list (return 0): a remote that never packed still works.
//A pack that exists but has no usable index - missing/unreadable index, bad magic or
//unsupported version, exact size mismatch, unsorted entries, record offset out of the pack
//record area - is an error (return 1 with the structural detail in `err`) instead of an
//empty list, so fetch/clone never silently treat a corrupt packed store as an empty one.
//Only the names are returned (index order, already validated: one entry per object); the
//records themselves are decoded by code_vcs_pack_read_object (v1 verbatim / v2 stored zlib /
//v3 real deflate), so this function adds no second decoders and no new pack format.
int code_vcs_pack_list_objects(const std::string &repo_dir, std::vector<std::string> &oids,
    std::string &err);
```

**实现要点**（复用 `code_vcs_pack.cpp` 既有 static helper，不复制格式知识）：

| 步 | 动作 | 复用 |
| --- | --- | --- |
| 1 | 解析 `<repo>/.code/objects.pack` 与 `.idx` 路径 | `code_vcs_pack_path_of`/`code_vcs_pack_index_path_of` |
| 2 | pack 与 idx **都不存在** → `oids.clear()`、`return 0`（空 pack，不是错误） | `code_vcs_file_exists` |
| 3 | 只有其一存在 → 错误：`corrupt pack: index missing` / `corrupt pack: pack missing`（P121 verify 同款文本，[pack.cpp:2495](../../src/code/code_vcs_pack.cpp)、[:2879](../../src/code/code_vcs_pack.cpp)） | 新分支 |
| 4 | 打开 pack + 读 pack header（magic `VSPK`、版本 1/2/3、count ≤ 1,048,576） | `code_vcs_pack_open_read` [:1149](../../src/code/code_vcs_pack.cpp)、`code_vcs_pack_read_pack_header` [:1219](../../src/code/code_vcs_pack.cpp) |
| 5 | 加载并严格校验 index（`VSPI`、版本 1、文件尺寸 = 12+40×count、oid 严格升序、offset 在记录区、index count 与 pack header count 一致） | `code_vcs_pack_load_index` [pack.cpp:1279-1335](../../src/code/code_vcs_pack.cpp)；count 比对沿用 verify 口径（[pack.cpp:2135-2141](../../src/code/code_vcs_pack.cpp) `index object count mismatch`） |
| 6 | 输出 `entries[i].oid`（P121 保证 index 每对象一项、按 oid 升序） | — |
| 7 | 失败：`err` 携带既有结构错误文本（`invalid index magic` / `unsupported index version: N` / `index size mismatch: …` / `index not sorted at: <oid>` / `record offset out of range: <oid>` / `pack too small` / `unsupported pack version: N`），调用者转 `vcs_error: corrupt pack: <detail>` + exit 1 | 同 4/5 |

**remote.cpp 的枚举合并**：

```cpp
//P132: the remote object name set is the loose fan tree UNION the VSPK index. Before this
//round only the loose tree was enumerated, so a remote folded by "vcs pack --prune" looked
//empty: fetch printed objects=0 (exit 0) and clone failed on the first object read. A
//corrupt remote pack/index is a hard error here (fail-closed), never an empty store.
std::vector<std::string> loose_oids;
std::vector<std::string> packed_oids;
std::string pack_err;
if (code_vcs_remote_scan_objects(remote_code, loose_oids) != 0) return 1;
if (code_vcs_pack_list_objects(remote_code, packed_oids, pack_err) != 0)
{
    code_vcs_error("corrupt pack: " + pack_err);
    return 1;
}
oids = loose_oids;
oids.insert(oids.end(), packed_oids.begin(), packed_oids.end());
std::sort(oids.begin(), oids.end());
oids.erase(std::unique(oids.begin(), oids.end()), oids.end());
```

**语义/计数**：`objects=M` 仍是 `copy_into` 的 `copied`（**只统计真正写进本地对象库的新对象**，
[remote.cpp:419-445](../../src/code/code_vcs_remote.cpp)），不是「枚举到多少」；同一远端重复 fetch 第二次
`objects=0` 的既有行为不变。`CODE_VCS_REMOTE_MAX_OBJECTS`（100,000，[remote.h:16](../../src/code/code_vcs_remote.h)）
上限对合并后的集合生效（`copy_into` 既有检查，[remote.cpp:420-424](../../src/code/code_vcs_remote.cpp)）。
**clone 复用同一枚举**（[remote.cpp:1311-1312](../../src/code/code_vcs_remote.cpp) 改调用同一 helper），
因此「clone packed 远端」与 fetch 同时修好。

### 2.6 远端对象读取：loose 优先 → VSPK v1/v2/v3 回退（复用既有 ODB 回退）

**不需要新读路径**，只需把枚举结果喂给既有 `copy_into`。逐对象读取链路：

| 步 | 行为 | 依据 |
| --- | --- | --- |
| 1 | `copy_into(remote_odb, local_odb, oids, copied)`；`remote_odb.repo_dir = remote_code` | [remote.cpp:894](../../src/code/code_vcs_remote.cpp)、[:930-931](../../src/code/code_vcs_remote.cpp) |
| 2 | 本地已有该 oid → 跳过（内容地址幂等） | [:436](../../src/code/code_vcs_remote.cpp) |
| 3 | `remote_odb.read_object(oid)`：先读 loose 文件 `<remote>/.code/objects/<2hex>/<62hex>` | [odb.cpp:1047-1062](../../src/code/code_vcs_odb.cpp) |
| 4 | loose 缺失 → `code_vcs_pack_read_object(remote_code, oid, blob)`（**VSPK 回退**） | [odb.cpp:1063-1066](../../src/code/code_vcs_odb.cpp)、[pack.cpp:2254-2292](../../src/code/code_vcs_pack.cpp) |
| 5 | pack header：magic `VSPK`、版本 **1/2/3**（`read_pack_header`，v1/v2 只读、writer 只写 v3） | [pack.cpp:1219-1242](../../src/code/code_vcs_pack.cpp)、[code_vcs_pack.h:57-67](../../src/code/code_vcs_pack.h) |
| 6 | 按 index 二分定位 record（`code_vcs_pack_lookup`），再按版本解码 record | [pack.cpp:1366-1439](../../src/code/code_vcs_pack.cpp)、[:1470-1598](../../src/code/code_vcs_pack.cpp) |
| 6a | **v3**：49 字节 record 头（type + raw oid + P + C）+ C 字节 zlib 流 → `inflate`（stored/fixed/dynamic Huffman 都支持）→ 校验解码长度 = P、帧长 = C、adler32 | 同上 |
| 6b | **v2**：41 字节头 + canonical stored-block zlib 帧（长度由 P 唯一决定）→ 解 stored blocks | 同上 |
| 6c | **v1**：41 字节头 + P 字节逐字节 payload | 同上 |
| 7 | record 内 raw oid 必须等于查询 oid（index/记录一致性） | [pack.cpp:2286-2289](../../src/code/code_vcs_pack.cpp) |
| 8 | 重建原生对象字节 `"<type> <size>\0<payload>"` | [pack.cpp:1600-1618](../../src/code/code_vcs_pack.cpp) |
| 9 | `copy_into` 对 envelope 重算 SHA-256，必须等于 oid（**内容地址校验**，坏对象在这里暴露） | [remote.cpp:437-443](../../src/code/code_vcs_remote.cpp) |
| 10 | `local_odb.store_object(oid, blob)` 写本地 loose（同目录临时文件 + rename 原子写，P106/P107） | [remote.cpp:444](../../src/code/code_vcs_remote.cpp) |

**关键口径**：
1. **不复制远端 pack 文件字节**：`.code` 的对象包是固定单文件 `objects.pack`（P121 设计，
   [code_vcs_pack.h:41-56](../../src/code/code_vcs_pack.h)），本地可能已有自己的 pack，不能覆盖/合并文件；
   P132 的语义是「**在内存里逐记录解包，按内容地址把对象写成本地 loose**」——等价于「fetch 时自动做一次
   只读 unpack」。远端对象库**不被修改**。
2. **pack 读路径不校验整包 trailer**：`code_vcs_pack_read_object` 只校验 record 结构/oid/内容地址
   （P121 注释：[pack.h:100-103](../../src/code/code_vcs_pack.h) `the envelope hash is not re-checked here
   (verify owns the integrity check)`）；但 fetch 的 `copy_into` 会重哈希 envelope → oid，
   所以**内容完整性在传输边界上仍然成立**；整包 trailer 的完整校验仍是 `vcs verify --pack` 的职责。
3. **不消费版本升级**：v1/v2/v3 都只是「读」；远端不因 fetch 被重写为 v3（writer 只写 v3 的规则不变）。

### 2.7 读失败错误面（fail-closed，判定口径冻结、文本细节不逐字冻结）

| 场景 | 期望 | 文本（设计口径） |
| --- | --- | --- |
| 远端无 pack（从未 `vcs pack`） | 正常：只枚举 loose ∪ 空 pack 列表 | —（`code_vcs_pack_list_objects` 返回 0/空） |
| **pack 存在但 idx 缺失** | **错误**（不再当空） | `vcs_error: corrupt pack: index missing`（P121 verify 同款，[pack.cpp:2495](../../src/code/code_vcs_pack.cpp)） |
| **idx 存在但 pack 缺失** | **错误** | `vcs_error: corrupt pack: pack missing`（[pack.cpp:2879](../../src/code/code_vcs_pack.cpp)） |
| pack 太小/坏 magic/版本不是 1/2/3 | **错误** | `vcs_error: corrupt pack: pack too small` / `invalid pack magic` / `unsupported pack version: N` |
| idx 坏 magic/版本/尺寸/未排序/offset 越界/超对象数/count 不一致 | **错误** | `vcs_error: corrupt pack: invalid index magic` / `unsupported index version: N` / `index size mismatch: …` / `index not sorted at: <oid>` / `record offset out of range: <oid>` / `index object count mismatch: index=X pack=Y` |
| pack 记录解码失败（zlib 坏/长度不符/oid 不符） | **错误**（不再静默 0） | `vcs_error: object not found: <oid>`（ODB 回退失败文本，[odb.cpp:1066](../../src/code/code_vcs_odb.cpp)）；实现可选择带 `corrupt pack:` 细节，判定口径 = `vcs_error` + exit 1 |
| loose 对象存在但过大/不可读 | **错误**（既有文本） | `vcs_error: object too large: <oid>`（[odb.cpp:1057-1061](../../src/code/code_vcs_odb.cpp)）/ 读失败文本 |
| 对象两库都没有（远端 ref 悬空/竞态） | **错误**（fetch 不得留下指向缺失对象的 ref） | 第 5.5 步的 tip 校验：`vcs_error: object not found: <oid>`（实现可带 `remote ref <ref>` 上下文；文本细节不冻结）；tags 悬空沿用 P122 的 `remote tag object missing (run unpack on the remote): <ref>` |
| `--tags` 时 tag 对象只在 pack 里（P131 末行为） | **修复：正常复制**；旧错误不再误报 | `remote tag object missing (run unpack on the remote): <ref>`（[remote.cpp:950-958](../../src/code/code_vcs_remote.cpp)）在 packed 远端**不再出现**（第 5 步已把 pack 里的 tag 对象复制成本地 loose，检查通过）；该文本只在「远端 tag ref 悬空、对象两库都没有」时保留（文本冻结，不改） |
| 远端 packed-refs 坏（P130 既有） | **错误**（不变） | P129/P130 既有 packed-refs 文本 |
| 汇总行 | 任何上述错误 → 不打印 `vcs_fetch=ok`，exit 1 | — |

**判定口径**：① 存储损坏（坏 pack/index/packed-refs）= `vcs_error` + exit 1，**绝不降级为空**；
② 缺失对象 = 错误（fetch 的契约是「ref 更新前对象必须就位」）；③ 文本细节不逐字冻结（P129/P130 同款），
不过前缀 `vcs_error:` 与 exit 1 冻结；④ `run unpack on the remote` 不再对 packed 远端出现
（文本保留，只用于「远端 tag ref 悬空」场景）。

### 2.8 push 写侧策略（保持 loose-only 写，显式冻结）

| 写对象 | 策略 | 依据 |
| --- | --- | --- |
| 对象 | 从**本地** odb 收集可达对象（commit/tree/blob/tag 链，annotated tag 跟随 target）；远端 `has_object`（loose ∪ pack index）已存在 → 跳过；缺的写**远端 loose**（`objects/<2hex>/<62hex>`，原子写 + 内容地址校验） | [remote.cpp:1145-1147](../../src/code/code_vcs_remote.cpp)、[:1209-1211](../../src/code/code_vcs_remote.cpp)、[odb.cpp:814-822](../../src/code/code_vcs_odb.cpp) |
| ref | 写远端 **loose**：单分支 `update_ref_atomic`（lock + reflog + rename）/ 多 ref 同；tag 用 `create_ref_locked`（无 reflog）；packed 旧值被 loose 覆盖（P129 loose-first 语义） | [:1152](../../src/code/code_vcs_remote.cpp)、[:1158](../../src/code/code_vcs_remote.cpp)、[:1215](../../src/code/code_vcs_remote.cpp) |
| HEAD | 仅远端真正 unborn 时指向第一个被推分支（P130 共享读取器判 unborn） | [:1169-1180](../../src/code/code_vcs_remote.cpp)、[:1218-1222](../../src/code/code_vcs_remote.cpp) |
| **远端 `objects.pack`/idx** | **不写、不删、不 repack、不追加记录**；push 后远端 store = 旧 pack + 新 loose，读取 loose 优先 → 正确；下一次远端 `vcs pack`/`vcs repack`/`gc --pack` 才折叠（P121/P123 的累计 pack 语义） | 本轮冻结 |
| 非快进/tag 冲突 | 既有守卫不变：单分支 `vcs_error: non-fast-forward`；多 ref `vcs_push_ref=fail ... reason=non-fast-forward` + exit 1 | [:1199-1208](../../src/code/code_vcs_remote.cpp)、[:1121-1144](../../src/code/code_vcs_remote.cpp) |
| 坏远端 pack/index | `has_object` 的 light lookup 把坏 index 当「not found」（[pack.cpp:1366-1370](../../src/code/code_vcs_pack.cpp)）→ push 可能把对象**重复写成 loose**（同内容地址，幂等，不破坏数据），push 不被坏 pack 阻塞；坏存储在下一次 fetch/`verify --pack` 暴露（P133 建议 push 也 fail-closed） | 本轮如实记录 |

**为什么 push 不写远端 pack**：① 远端 pack 是固定单文件 + 累计格式，写它需要「读旧包→重建→原子替换」
（P121 writer 已有，但 push 没有这条事务路径），会把一个网络写操作变成整包重写；② P118 起 push 的
失败面是「per-ref 拒绝、其它 ref 继续」，整包重写在失败时回滚代价高；③ loose 写入已是原子、
内容地址幂等、读取正确；④ 「remote packed 写/自动 repack」列入 P133（§6 #3）。
**实测依据**：§1.4 的 push 到 packed 远端成功、pack 字节不变。

### 2.9 关键不变式（正确性/安全）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | prune 的删除**只走** `Ccode_vcs_refs::delete_ref`（loose + packed 双删） | 只删 loose → packed 旧值复活（§1.2 现状 bug） |
| **I2** | **先对象、后 ref、prune 最后**：对象复制或 tag 冲突失败时**不产生任何删除**，也不留下半更新的 tracking ref | 失败路径删了 ref/写了半个 fetch，数据不可恢复 |
| **I3** | packed 删除前严格校验（P131）：坏 packed fail-closed，不静默重写 | 丢掉别人的 ref 行 / 把坏文件改得更坏 |
| **I4** | 逐行输出与计数一致：`vcs_fetch_prune_line` 条数 = `pruned=P`；`found=false` 不计数 | 输出说谎（现状 bug 的另一种形态） |
| **I5** | 远端对象枚举 = loose ∪ pack index；**坏 pack/index = 错误**，绝不当空；ref 写入前校验 tip 对象已就位 | 静默 objects=0 / clone 半仓库 / tracking ref 指向缺失对象（§1.3 现状 bug） |
| **I6** | 每个传输对象都按内容地址重哈希校验（envelope → oid） | 复制进坏对象，破坏 content-addressing |
| **I7** | push 不修改远端 pack/index 字节；新对象只写 loose；ref 只写 loose | 破坏远端 pack 一致性 / 需要重写整包的事务 |
| **I8** | 输出冻结：P0–P131 全部既有 stdout/stderr/退出码/对象 oid/help 行不变；唯一新增 = `vcs_fetch_prune_line` | 破坏 605 条既有 smoke 断言 |
| **I9** | tags 不参与 prune：`--prune` 不删任何 `refs/tags/*`；`--tags` 冲突在本地写前失败 | 删用户本地 tag / 半同步 tag 命名空间 |
| **I10** | 无新命令/参数/help 行/动作表项/源文件：build 39 源、help 74 行、`CODE_ACTION_COUNT`=21 不变 | 冻结面漂移 |

---

## 3. 使用示例

> **口径说明**：P132 实现仍在落盘中；以下命令按 §2 契约编写，成功/错误输出由实现轮提供样例后由 Lead
> 校正（`<!-- LEAD: ... -->`）。夹具在 `%TEMP%` 的临时 `.code` 仓库，**不触碰工作区、不执行 git**。
> 为简洁省略 `vcs add`/`vcs commit` 的中间输出。

### 3.0 夹具：A（工作区仓）+ B（bare 远端）

```powershell
$cli = "E:\github\iwant\ai\code-package\validation\code_cli.exe"
mkdir E:\work\p132; cd E:\work\p132
& $cli vcs init .
"one" > a.txt; & $cli vcs add a.txt; & $cli vcs commit -m "c1"
& $cli vcs branch topic
& $cli vcs init --bare remote.git
& $cli vcs remote add origin remote.git
& $cli vcs push origin --all
# 预期：vcs_push_ref=ok branch=master ...、vcs_push_ref=ok branch=topic ...、
#       vcs_push=ok remote=origin refs=2 objects=3
& $cli vcs fetch origin
# 预期：vcs_fetch=ok remote=origin refs=2 objects=0 tags=0 pruned=0
```

### 3.1 `fetch --prune`：删 loose tracking ref（既有行为 + 新逐行输出）

```powershell
# 远端删掉 branch topic（bare 仓直接删 ref）
Push-Location remote.git; & $cli vcs branch -D topic; Pop-Location
& $cli vcs fetch origin --prune
# 预期（新增一行 + 汇总行不变）：
#   vcs_fetch_prune_line refs/remotes/origin/topic <topic oid>
#   vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=1        exit 0
Test-Path .code\refs\remotes\origin\topic
# 预期：False
& $cli vcs rev-parse refs/remotes/origin/topic
# 预期：vcs_error: unknown revision: refs/remotes/origin/topic       exit 1
```

### 3.2 `fetch --prune`：删 packed-only tracking ref（本轮修复，画面对照 §1.2）

```powershell
# 手工构造一条「只在 packed-refs 里」的历史遗留 tracking ref（本地 packed-only 场景）：
& $cli vcs fetch origin                       # 得到 refs/remotes/origin/master
$topicOid = (& $cli vcs rev-parse refs/remotes/origin/master) -replace '^vcs_rev=',''
Set-Content .code\packed-refs "# pack-refs with: peeled fully-peeled sorted`n$topicOid refs/remotes/origin/topic"
Remove-Item .code\refs\remotes\origin\topic -Force -ErrorAction SilentlyContinue
& $cli vcs fetch origin --prune
# 预期（§1.2 现状是 pruned=1 但 packed 行残留；P132 后）：
#   vcs_fetch_prune_line refs/remotes/origin/topic <topic oid>
#   vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=1        exit 0
Select-String .code\packed-refs -Pattern 'refs/remotes/origin/topic'
# 预期：无匹配（packed 行已删；header / 其它行逐字节保留）
& $cli vcs rev-parse refs/remotes/origin/topic
# 预期：vcs_error: unknown revision: refs/remotes/origin/topic       exit 1（不再复活）
```

### 3.3 `fetch --prune --tags`：不删本地 tag

```powershell
& $cli vcs tag v1
& $cli vcs push origin --tags                     # 远端有 v1
& $cli vcs fetch origin --tags
# 预期：vcs_fetch=ok remote=origin refs=2 objects=0 tags=1 pruned=0
Push-Location remote.git; & $cli vcs tag -d v1; Pop-Location   # 远端删 tag
& $cli vcs fetch origin --prune --tags
# 预期：pruned 只统计 tracking 分支；本地 tag 保留：
#   vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=0
& $cli vcs tag
# 预期：vcs_tag_line v1 <oid>、vcs_tag=ok tags=1（本地 tag 不因 --prune 消失）
```

### 3.4 fetch：远端 packed 对象直读（不再需要远端 `unpack`）

```powershell
# 远端（B）先 pack --prune，loose 对象清空、只剩 VSPK 包：
Push-Location remote.git; & $cli vcs pack --prune; Pop-Location
(Get-ChildItem remote.git\.code\objects -Recurse -File | Measure-Object).Count
# 预期：0（loose 已清空；objects.pack/idx 存在）

# 目标 C 仓从 packed 远端 fetch：
mkdir E:\work\p132\c; cd E:\work\p132\c
& $cli vcs init .; & $cli vcs remote add origin ..\remote.git
& $cli vcs fetch origin
# 预期：vcs_fetch=ok remote=origin refs=1 objects=3 tags=0 pruned=0   exit 0
& $cli vcs cat-file -t (& $cli vcs rev-parse refs/remotes/origin/master)
# 预期：vcs_type=commit（对象已从远端 VSPK v3 解出并写成本地 loose）
```

### 3.5 clone：packed 远端直接可克隆（§1.3 现状 exit 1 的修复）

```powershell
& $cli vcs clone ..\remote.git clone1
# 预期：vcs_clone=ok from=... to=... refs=1 objects=3 files=1        exit 0
Push-Location clone1; & $cli vcs rev-parse HEAD; Pop-Location
# 预期：vcs_rev=<远端 master oid>
```

### 3.6 push：写侧仍 loose，远端 pack 不变（策略冻结）

```powershell
# A 仓继续提交 c2 后推回已 packed 的远端：
Set-Content -Path a.txt -Value "two" -NoNewline
& $cli vcs add a.txt; & $cli vcs commit -m "c2"
& $cli vcs push origin master
# 预期：vcs_push=ok remote=origin branch=master from=<old> to=<new> objects=3   exit 0
Push-Location remote.git
(Get-ChildItem .code\objects.pack*, .code\objects\* -Recurse -File | Measure-Object).Count
# 预期：远端 pack/idx 字节与 mtime 不变；objects\ 下新增 3 个 loose 文件
& $cli vcs rev-parse master
# 预期：vcs_rev=<新 master oid>（loose 覆盖 packed 旧值，读取正确）
Pop-Location
```

### 3.7 错误场景

```powershell
# 远端 pack 存在但 idx 缺失/损坏：fetch/clone 必须失败，不能当空
Remove-Item remote.git\.code\objects.pack.idx -Force
& $cli vcs fetch origin
# 预期：vcs_error: corrupt pack: index missing                        exit 1
& $cli vcs clone ..\remote.git clone2
# 预期：vcs_error: corrupt pack: index missing                        exit 1（不创建半仓库）

# tag 冲突仍在任何本地写之前失败（P122 语义不变）
& $cli vcs tag v2                                     # 本地 v2 = 本地 HEAD
Push-Location remote.git; & $cli vcs tag v2 -m "x"; Pop-Location   # 远端 v2 = 另一 tag 对象
& $cli vcs fetch origin --tags --prune
# 预期：vcs_error: tag conflict: refs/tags/v2 local=<oid> remote=<oid>   exit 1
#       不删任何 tracking ref、不写任何 tag、不打印 vcs_fetch=ok
```

### 3.8 输出/状态一致性

```powershell
# prune 后：
& $cli vcs fetch origin --prune
# 预期：无 stale ref → pruned=0、无 vcs_fetch_prune_line 行、exit 0
# 汇总行仍可被既有断言匹配：
#   vcs_fetch=ok remote=origin refs=1 objects=0 tags=0 pruned=0
& $cli vcs verify
# 预期：vcs_verify=ok objects=<n>（本地 loose 对象完整）
& $cli vcs log
# 预期：vcs_log=ok commits=<n>（fetch 后历史可读）
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | `<!-- LEAD: build 0/0 sources=39 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=610 fail=0**（605 + 4 条 P132 断言，§4.2） | `<!-- LEAD: smoke 605+4=610 -->` |
| `vcs help` | **74 行不变**（无新命令/参数/help 行） | `<!-- LEAD: help 74 -->` |
| action_diff | 动作表/枚举不变（`vcs`=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | **35/35/0/0**（只追加 note，条目数不变） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01，§4.5） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=134 links=2803`（本文档轮实测，2026-12-01；Lead 集成后复跑 `<!-- LEAD: doc_links=ok files=134 links=2803 -->`） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | `<!-- LEAD: POSIX 0 error -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式/对象 oid 无回归（P132 不改对象格式） | `<!-- LEAD: vcs_oracle=ok 或 skipped -->` |
| 死代码检查 | `code_vcs_remote_delete_ref`/`remove_empty_parents`/`remove_dir` 已无引用 | `<!-- LEAD: grep 0 引用 -->` |
| 自测（prune/packed 矩阵） | §4.3 的 S1–S13 全部符合预期 | `<!-- LEAD: 自测 PASS=N/N，见 §4.3 -->` |
| 一致性/对拍 | §4.4 的对象/refs/文件三方一致 | `<!-- LEAD: roundtrip=ok cases=N -->` |

### 4.2 4 条新增 smoke 断言（设计草案，由 Lead 落盘到 smoke.ps1）

建议放在 P131 的 `$vcsRepo20` 断言（[smoke.ps1:1809-1835](../../ai/code-package/validation/smoke.ps1)）
之后、最终汇总（[:1837-1840](../../ai/code-package/validation/smoke.ps1)）之前，新增独立夹具 `$vcsRepo21`：

1. **`vcs fetch prune packed ref`**：建 A+B 夹具 → push `master`/`topic` → fetch（得到两条 tracking ref）→
   把 `refs/remotes/origin/topic` 写成 packed-only（`.code\packed-refs` 一行 + 删 loose 文件）→ 远端
   `vcs branch -D topic` → `vcs fetch origin --prune` 退出 **0**，输出匹配
   `vcs_fetch_prune_line refs/remotes/origin/topic [0-9a-f]{64}`，且 `packed-refs` 不再含该 ref、
   `refs/remotes/origin/topic` 已不可 `rev-parse`（**双删 + 不复活的闭环**）。
2. **`vcs fetch prune tags kept`**：本地 tag `v1` 已 push 到远端 → 远端 `vcs tag -d v1` →
   `vcs fetch origin --prune --tags` 退出 **0**，本地 `vcs tag` 仍列出 `v1`（tags 不参与 prune）。
3. **`vcs fetch packed objects`**：远端 `vcs pack --prune` 后，新目标仓 `vcs fetch origin` 退出 **0** 且
   `vcs_fetch=ok .* objects=[1-9]`，`vcs cat-file -t <head oid>` 匹配 `vcs_type=commit`（不再需要远端 unpack）。
4. **`vcs clone packed source`**：对 packed 源 `vcs clone` 退出 **0**、`vcs_clone=ok .* refs=[1-9] objects=[1-9]`、
   clone 内 `vcs rev-parse HEAD` 等于源 HEAD（P131 末该命令仍 exit 1，属本轮修复）。

`<!-- LEAD: 4 条断言的最终标签/文本/落点以 smoke.ps1 落盘为准（605+4=610）；若断言数量不同，请回填实际数与原因 -->`

### 4.3 自测矩阵（可复现，PowerShell，全部在 `%TEMP%`）

| 编号 | 场景 | 期望 |
| --- | --- | --- |
| **S1** | loose-only tracking ref 被远端删除后 `fetch --prune` | exit 0，`vcs_fetch_prune_line` + `pruned=1`，loose 文件消失，`rev-parse` 失败 |
| **S2** | **packed-only tracking ref** 被远端删除后 prune（§3.2） | exit 0，`pruned=1`，packed 行消失，`rev-parse` 失败（**本轮核心**） |
| **S3** | 同名 tracking ref 同时存在 loose + packed 行，prune | exit 0，两处都消失（不复活）；其它 packed 行逐字节保留 |
| **S4** | 无 stale ref 时 `fetch --prune` | `pruned=0`，无 `vcs_fetch_prune_line`，exit 0 |
| **S5** | `--prune` 且远端删 branch/tag 各一 | 只删 tracking 分支；本地 tag 保留；`pruned` 只计分支 |
| **S6** | `--prune --tags`，远端 tag 消失 | 本地 tag 保留；`tags=T` 按远端现有 tag 数；exit 0 |
| **S7** | packed 远端 fetch（§3.4） | exit 0，`objects>0`，cat-file/log 可读，工作区不变 |
| **S8** | packed 远端 clone（§3.5） | exit 0，`files=1`，HEAD oid 与源一致 |
| **S9** | packed 远端 fetch `--tags` | exit 0，annotated tag 的 tag 对象可 `cat-file -t` 为 `tag`，**无** `run unpack` 错误 |
| **S10** | push 到 packed 远端（§3.6） | exit 0，远端 pack/index 字节与 mtime **不变**，新对象为 loose，远端新旧提交都可 `log` |
| **S11** | 远端 idx 缺失/写坏、pack 截断/坏 magic | fetch/clone **exit 1** + `vcs_error: corrupt pack: ...`；本地 ref 不被更新 |
| **S12** | 远端 ref 悬空（指向两库都没有的 oid） | fetch **exit 1** `object not found: <oid>`；不留下指向缺失对象的 tracking ref |
| **S13** | P130 回归：远端只有 packed-refs（无 loose refs） | push 旧值/non-ff/HEAD/枚举行为不变；fetch/clone 输出与 P130 断言一致 |

### 4.4 一致性/对拍（不执行 git 写操作）

1. **对象一致性**：packed 远端 fetch 后，本地 `vcs cat-file -t/-s` 的每个对象与源仓对象 oid 一致；
   `vcs verify` 全绿（`copy_into` 已重哈希，等价于对拍内容地址）。
2. **refs 一致性**：fetch 后 `refs/remotes/origin/<branch>` 集合 = 远端 `refs/heads/*`（prune 后）；
   `vcs branch` 列表与源仓一致；被 prune 的 ref 在 `rev-parse`/`reflog` 两侧都不可见。
3. **文件一致性**：clone 后工作区文件数/内容与源仓 `export-git --worktree`（P128）一致。
4. **pack 不变性（push 写侧）**：push 前后对远端 `objects.pack`/`objects.pack.idx` 取 SHA-256，
   必须不变（§1.4 实测依据）。
5. **可选 git 对拍**：把 packed 远端 `vcs export-git out.git`（P127，读路径覆盖 pack）后，
   真实 git 2.45.2 能 `git log`/`git fsck --no-dangling`；本步骤由 Lead 执行，结果
   `<!-- LEAD: export-git 对拍 PASS/差异 -->`。

### 4.5 文档轮证据（2026-12-01，P131 末基线）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 基线行数 | `remote.h` **115**、`remote.cpp` **1,375**、`pack.h` **189**、`pack.cpp` **2,998**、`refs.h` **114**、`refs.cpp` **1,212**、`code_vcs.cpp` **1,531**、`code_vcs.h` **339** | 逐文件 `ReadAllLines().Length` 实测 |
| smoke 断言 | **605** 条 `Check '...'`（1,840 行；P131 新增 4 条在 [smoke.ps1:1823-1832](../../ai/code-package/validation/smoke.ps1)） | 静态计数 |
| build 源 | **39 源**（[build.ps1:18-58](../../ai/code-package/validation/build.ps1) 的 sources 数组，73 行） | 静态计数 |
| `vcs help` | **74 行**（P131 末 `code_cli.exe` 实测；P132 目标不变） | `code_cli.exe vcs help` 计数 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0` | 本文档轮实测 |
| doc_links 基线 | `doc_links=ok files=133 links=2662`（本文写出前）→ `doc_links=ok files=134 links=2803`（本文写出后，2026-12-01 实测） | 本文档轮实测 |
| 现状 A（prune） | `fetch --prune` → `vcs_fetch=ok ... pruned=1` exit 0，但 packed 行残留、`rev-parse` 复活旧 oid | §1.2 隔离 `%TEMP%` 实测 |
| 现状 B（packed 远端） | clone exit 1 `object not found`；fetch exit 0 `objects=0`；`fetch --tags` exit 1 `remote tag object missing (run unpack on the remote)` | §1.3 实测 |
| 现状 C（坏 idx） | idx 写 `garbage` 后 fetch exit 0 `objects=0`（坏存储当空） | §1.3 实测 |
| 现状 D（push 写侧） | push 到 packed 远端 exit 0 `objects=3`；远端 pack/index 字节与 mtime 不变，新增 3 个 loose 对象 | §1.4 实测 |
| 实现/自测证据 | `<!-- LEAD: smoke 610 + 自测 S1–S13 + roundtrip 证据 -->` | — |

### 4.6 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. 官方 `smoke.ps1` 复跑确认 **pass=610 fail=0**（若 4 条断言未落盘则回填实际数）；
3. `vcs help` 行数确认 **74**（无变化）；
4. `action_diff`（动作表/枚举不变）与 POSIX 分支编译结果；
5. 自测 S1–S13 的实测输出（尤其 S2 packed-only 双删、S3 双删不复活、S7/S8 packed 远端、S11 fail-closed、S12 悬空 ref）；
6. `code_vcs_pack_list_objects` 的最终签名/错误文本与 §2.5 的偏差；
7. `vcs_fetch_prune_line` 的最终字段/格式与 §2.3 的偏差（若实现轮改了格式，smoke 断言同步改）；
8. 旧 `code_vcs_remote_delete_ref` 等 3 个 helper 是否已删净（`grep` 0 引用）；
9. §4.4 的对象/refs/文件一致性与（可选）export-git 对拍结论；
10. 实现文件最终行数与 §2.1/§7 设计目标的偏差（remote.h/remote.cpp/pack.h/pack.cpp/smoke.ps1）；
11. `capability_check.py` / `doc_links_check.py` 最终输出；
12. commit message（一行英文 ≤72 字符）与 tag（`code-package-p132`，是否推送由 Lead 定）；
13. `doc/code-database/README.md` 的文档索引（01–128 → 01–129，P132 行）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **远端仍是本地路径协议**：remote 只是「配置里的本地目录」，没有网络/认证/协议协商/refspec 配置；
   P132 只补对象枚举与 prune 删除路径，不改变 P118 的传输层边界。
2. **packed 写入后远端不自动 repack**：push 的新对象永远写 loose（§2.8）；远端 `objects.pack` 保持旧内容，
   直到用户显式执行 `vcs pack`/`vcs repack`/`gc --pack`。pack 是累计格式（P121/P123），
   折叠前旧记录一直存在；push 后远端 store = 「旧 pack + 新 loose」的混合态（读取正确）。
3. **`prune` 无递归回收**：只删 ref（及其 reflog 文件），不递归删除对象；被删 tracking ref 独占的
   commit/tree/blob 仍留在本地对象库，直到 `vcs gc`（与 git 删 ref 不 gc 一致）。
4. **`prune` 无 reflog 删除记录**：`delete_ref` 不追加 `<old> <zero>` 行（P131 既有），只删该 ref 的 reflog
   文件；`vcs reflog` 看不到 prune 事件；HEAD reflog 不动。
5. **远端 tag peel 不支持**：`fetch --tags` 只比较**原始 oid**（远端 tag ref 值 vs 本地 ref 值），
   不消费远端 packed-refs 的 `^peeled`（P130 只校验跳过）、不递归 peel tag→tag→commit；
   因此「peel 后相同但 tag 对象不同」会被判 `tag conflict`，远端 tag 的 peel 结果也不参与任何判断。
6. **tags 不参与 prune**：无 `--prune-tags`、无 `refs/remotes/<name>/tags/*` 命名空间、无 tag 归属跟踪；
   远端 tag 消失只会让本地 tag 停止更新，不会删除（P133 §6 #5）。
7. **`pack-refs` 仍只折叠 `refs/heads|tags`**（P129，[refs.cpp:950-952](../../src/code/code_vcs_refs.cpp)）
   —— 因此 **packed-only tracking ref 常态下不会由本引擎产生**，只来自手工/外部构造（P130 §5 #3 同款）；
   P132 的「双删不复活」是为该状态与未来扩折叠范围准备的正确性保证（P133 §6 #6）。
8. **坏远端 pack 在 fetch 枚举时 fail-closed，但 push 不 fail-closed**：push 的 `has_object` 走 light
   lookup，坏 index 被当「不存在」→ 可能重复写 loose（同内容地址，幂等），push 不报错；
   坏存储要到下一次 fetch/`verify --pack` 才暴露（P133 §6 #3 建议统一 fail-closed）。
9. **无 CAS / 无跨进程锁**：`list_refs` → 读旧值 → `delete_ref` 之间仍有并发窗口（删了一条刚被重建的 ref /
   漏删刚出现的 stale ref）；`delete_ref` 内部「读 packed → 重写 → 删 loose」也不是跨进程原子的。
   单进程 CLI/测试可接受（P131 §5 #7 同款）。
10. **fetch 非事务**：对象复制/tracking ref 更新/tag 同步/prune 是多步写；中途失败已写的部分不回滚
    （prune 在最后，失败时前面已删的 stale ref 保持删除态），重跑收敛（与 git fetch 的 best-effort 类似）。
11. **远端 pack 只认 VSPK v1/v2/v3**：不认 git pack（需先 `vcs import-git`，P126）、不认多 pack/
   增量 pack/bitmap；`objects.pack` 固定单文件（P121 设计）。
12. **逐对象读无缓存**：每个 packed 对象都要重新 open pack/idx + 读 header + 二分查找 + 读记录
    （[pack.cpp:2254-2292](../../src/code/code_vcs_pack.cpp)），fetch N 个对象是 O(N × 文件解析)；
    本地路径协议/通常规模可接受，网络协议前需要批量/缓存读（P133 §6 #7）。
13. **`refs=` 计数语义不变**：`vcs_fetch` 的 `refs=` 是「远端 heads + tags 读到的总数」
    （[remote.cpp:981](../../src/code/code_vcs_remote.cpp)），不是「本次写了多少本地 ref」；
    `objects=` 只统计真正复制的新对象。
14. **clone 仍只复制 `refs/heads`**：不复制 tags/remotes（P118 起；P132 不改命名空间集合）；
    clone 的 HEAD 保留判定仍按目标仓库 loose refs 检查（[:1320-1347](../../src/code/code_vcs_remote.cpp)）。

---

## 6. P133 建议

1. **round-trip 固化**（本轮验证的下一步）：把 §4.3 的 S1–S13 与 §4.4 的 packed 远端 fetch/clone/push/prune
   写进 [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 或 smoke 的可跳过分支：
   「packed 远端 ↔ fetch/clone ↔ prune 双删 ↔ 远端 pack 字节不变」做成一条可复跑矩阵，
   并在有 git 的环境里用 `export-git` 的产物做 `git log/fsck` 对拍（P127/P128 的延续）。
2. **force / force-with-lease + CAS**：在 ref lock 内**重新读取并比较**旧值（compare-and-swap），
   消灭 P118 起「读旧值不在锁内复核」的并发窗口；同时给 fetch 的 prune 删除加「读-删」原子性
   （P131 §6 #3 的同一件事）。
3. **remote packed 写 + 自动 repack**：让 push 在远端已有 pack 时按 P121 writer 做「读旧包 → 合并新对象 →
   原子替换」或写增量 pack；并给远端 `vcs pack`/`repack` 加「push 后自动折叠」的可选策略；
   同时给 pack 读路径加「一次打开、批量读」的缓存入口（限制 #12）。
4. **submodule / gitlink**：`160000` gitlink 对象映射（import/export 不丢）、`.gitmodules`、嵌套仓库、
   递归物化（P128 §6 #4 的延续）；远端传输层要能按 submodule 递归 fetch（当前 clone/fetch 都是单仓）。
5. **`--prune-tags` 与 tag 归属**：新增 `refs/remotes/<name>/tags/*`（或归属元数据），使
   「远端 tag 消失 → 删对应本地 tag」可安全判定；在此之前 tags 不参与 prune（§2.4）。
6. **`pack-refs` 折叠 `refs/remotes/**`**：让 packed-only tracking ref 成为真实可产生的常态
   （当前只能手工构造），并用真实 workflow 反复验证 prune 的双删；同时 `vcs_pack_refs=ok refs=N pruned=P`
   的计数语义要随之定义。
7. **传输层批量/缓存 + 并发**：对象枚举/读取的批量接口、pack 读缓存、并行复制；
   为未来的网络协议（socket/认证/协商）留出对象集合与错误面契约。
8. **`--dry-run` 与机器可读输出**：`fetch --prune --dry-run` 只报告将删的 tracking ref（可先给
   `vcs_fetch_prune_line` 的 dry_run 变体）；`fetch --json` 汇总对象/refs/prune 计数，方便 CI。
9. **reflog 删除记录**：为 prune/branch -d/tag -d 追加 `<old> <zero>` 行并在 `vcs reflog` 显示
   （P131 §6 #5 的延续），让删除可追溯。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P132**（fetch `--prune` 接入 `Ccode_vcs_refs::delete_ref` 双删 + `vcs_fetch_prune_line <ref> <old>`；远端对象枚举 loose ∪ VSPK v1/v2/v3 index，逐对象读取走既有 loose-first→pack 回退；坏远端 pack/index fail-closed；tags 不参与 prune；push 写侧只写 loose、不重写远端 pack；无新命令/参数/help 行/`.cpp`） |
| 实现提交 | `<!-- LEAD: 一行英文 ≤72 字符 + commit hash -->` |
| 修改（实现，写域外） | [code_vcs_remote.h](../../src/code/code_vcs_remote.h)（115 → 约 120：P132 契约注释）；[code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp)（1,375 → 约 1,400：prune 切 `delete_ref` + 逐行输出、对象枚举 loose ∪ pack、删 3 个 prune helper、错误面）；[code_vcs_pack.h](../../src/code/code_vcs_pack.h)（189 → 约 195：`code_vcs_pack_list_objects` 声明/契约）；[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp)（2,998 → 约 3,050：lister + index 校验复用）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（605 → 610，+4 断言，Lead 落盘）。`code_vcs.cpp`/`code_vcs.h`/`code_vcs_refs.*`/`build.ps1` 不变（落盘后以 Lead 回填为准） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P132 fetch prune packed objects`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/129-p132-fetch-prune-packed-objects.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=134 links=2803`（本文写出后实测，2026-12-01；Lead 集成后复跑） |
| build | `<!-- LEAD: build 39 源 0 error / 0 warning；build_gen ok -->` |
| smoke | `<!-- LEAD: pass=610 fail=0（605+4） -->` |
| help | `<!-- LEAD: 74 行（无变化） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| 一致性/对拍 | `<!-- LEAD: §4.4 roundtrip=ok cases=N（对象 oid / refs 集合 / clone 文件 / push 前后 pack SHA-256） -->` |
| 实测（自测矩阵） | `<!-- LEAD: S1–S13 PASS 数 + 关键输出 -->` |
| 规模基线（P131 末） | `remote.h` 115、`remote.cpp` 1,375、`pack.h` 189、`pack.cpp` 2,998、`refs.h` 114、`refs.cpp` 1,212、`code_vcs.cpp` 1,531、`code_vcs.h` 339；help 74；smoke 605；build 39 源；capability 35/35/0/0 |
| 规模（P132 设计目标） | remote.h 约 120、remote.cpp 约 1,400、pack.h 约 195、pack.cpp 约 3,050；help 74；smoke 610；build 39 源；`<!-- LEAD: 最终行数 -->` |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；P131 末 `code_cli.exe`（2026-12-01 12:04:36）；git 2.45.2.windows.1（仅对拍用，未对 iwant 仓库执行 git 写操作）；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p132`（Lead 决定是否推送） |

---

## 附录 A：P132 契约速查

```text
fetch（语法/既有输出不变；prune 删除路径 + 对象枚举变化）
  vcs fetch <remote> [--tags] [--prune]
    1 枚举远端 refs：code_vcs_list_repo_refs(remote_code, "refs/heads"|"refs/tags")   loose ∪ packed
    2 --tags 冲突预检（本地写之前失败）
    3 对象枚举：scan_objects(loose) ∪ code_vcs_pack_list_objects(VSPK index) → 去重排序
    4 逐对象复制：remote_odb.read_object = loose 文件优先 → code_vcs_pack_read_object(v1/v2/v3)
                   envelope 重哈希 = oid → 写本地 loose；坏 pack/index = vcs_error + exit 1
    4.5 校验远端 heads/tags tip 在本地 odb 中已就位，否则 object not found: <oid> + exit 1
    5 update_ref_atomic(refs/remotes/<name>/<branch>)；写 refs/tags/*
    6 prune：list_refs("refs/remotes/<name>") 与 heads 差集 → delete_ref（loose+packed+reflog）
             每删一条：stdout "vcs_fetch_prune_line <ref> <old>"；found=false 跳过不计数
    7 "vcs_fetch=ok remote=<r> refs=<heads+tags> objects=<copied> tags=<synced> pruned=<deleted>"
      （字段/顺序逐字节不变）

pack lister（新增，code_vcs_pack.h/.cpp）
  code_vcs_pack_list_objects(repo_dir, oids, err)
    pack 与 idx 都不存在 → 空列表，return 0
    只有其一 / 坏 magic/版本/尺寸/未排序/offset 越界 → return 1 + err（调用者转 corrupt pack: <detail>）
    v1/v2/v3 容器都接受（只列名字，不解码；解码仍归 code_vcs_pack_read_object）

push 写侧（不变，冻结）
  对象：远端 has_object(loose ∪ pack index) 已存在跳过，缺的写远端 loose（原子 + 内容地址校验）
  ref ：写远端 loose（update_ref_atomic/create_ref_locked）；packed 旧值被 loose 覆盖
  pack：不写、不删、不 repack；下次远端 vcs pack/repack/gc --pack 才折叠

tags
  --prune 不删任何 refs/tags/*（有无 --tags 都一样）
  --tags 加性同步（缺则写/同 oid 跳过/不同 oid 冲突，本地写前失败）
```

## 附录 B：P132 错误面速查（细节不逐字冻结）

```text
远端对象枚举/读取（P132 新增面；fail-closed）
  corrupt pack: index missing                     （pack 存在、idx 缺失）
  corrupt pack: pack missing                      （idx 存在、pack 缺失；P121 verify 同款）
  corrupt pack: pack too small / invalid pack magic / unsupported pack version: N
  corrupt pack: invalid index magic / unsupported index version: N
  corrupt pack: index size mismatch: expected X bytes, found Y
  corrupt pack: index not sorted at: <oid>
  corrupt pack: record offset out of range: <oid>
  corrupt pack: index object count mismatch: index=X pack=Y
  object not found: <oid>                         （loose 缺失且 pack 记录读不出 / 两库都无 / 悬空 ref）
  object too large: <oid>                         （loose 存在但超限；既有文本）

prune 删除（复用 P131/P129/P122 文本）
  can not read packed-refs: <path>
  invalid packed-refs line: <path> / invalid packed-refs peel line: <path> / ...
  can not remove ref: <path> / can not remove ref log: <path>
  invalid ref name: <ref_name>                    （tracking ref 已在 fetch 内校验，正常不触发）

P132 后不再对 packed 远端误报（文本本身保留）
  remote tag object missing (run unpack on the remote): <tag-ref>
    ← 只在「远端 tag ref 悬空、对象 loose/pack 两库都没有」时出现；packed 远端已随枚举复制

既有（不变）
  not a repository (no .code directory from <cwd>)
  unknown remote: <name>
  remote repository not found: <url>
  not a .code repository: <url>
  usage: fetch <remote> [--tags] [--prune]
  tag conflict: <ref> local=<oid> remote=<oid>
  vcs_error: non-fast-forward                      （push 单分支）
  vcs_push_ref=fail ... reason=non-fast-forward    （push 多 ref）

兼容性
  判定口径：存储损坏/缺失对象 = vcs_error + exit 1；missing ref 不是错误（from=none/found=false）；
  P0–P131 冻结的 stdout/退出码/对象 oid/help 不变；P132 唯一新增行 = vcs_fetch_prune_line
```

## 附录 C：P131 → P132 的接口对照

| 能力 | P131 末实现 | P132 实现 |
| --- | --- | --- |
| 删本地 ref（loose+packed） | `Ccode_vcs_refs::delete_ref` | **不变**（fetch prune 开始调用） |
| 删 tracking ref（loose）+ reflog | remote.cpp `code_vcs_remote_delete_ref`（P122 helper） | **删除 helper**，改调 `delete_ref`（双删） |
| prune 逐行输出 | 不存在 | **新增** `vcs_fetch_prune_line <ref> <old>` |
| 远端对象名枚举 | `code_vcs_remote_scan_objects`（仅 loose） | loose ∪ **新增 `code_vcs_pack_list_objects`**（VSPK index） |
| 远端对象读 | ODB loose→pack 回退已存在（P121），但没人喂 packed oid | **复用**（copy_into 的 `from_odb.read_object`） |
| 坏远端 pack/index | 被当「not found」→ 静默空 | **fail-closed**（`vcs_error: corrupt pack: ...` + exit 1） |
| 远端 ref tip 对象校验 | 无（tracking ref 直接写） | **新增**（heads：`object not found: <oid>`；tags：P122 检查保留） |
| `fetch --tags` 的 tag 对象检查 | 本地对象库没有 → `run unpack on the remote` | **保留检查**（悬空 ref 的安全网）；packed 对象已复制，不再误报 |
| 远端 push 写侧 | 对象/ref 写 loose，`has_object` 看 loose ∪ pack | **不变**（策略显式冻结） |
| tags prune | 不 prune | **不变**（明确语义 + 文档化） |
| 动作表/help/`CODE_ACTION_COUNT` | 不变 | **不变**（无新命令/参数/help 行） |
| 对象/refs 存储格式（VSPK/VSPI/packed-refs） | P121/P129 冻结 | **不变**（只读既有格式） |

## 附录 D：P132 交付口径（实现轮落盘后由 Lead 校正）

> 说明：本文是 P132 的**设计/契约文档**，实现由 P132 实现轮落盘、Lead 集成；本附录记录
> 「设计契约 → 最终实现」的差异，作为 §2 各段的注脚。实现轮落盘后请按最终代码校正本文并回填
> §4/§7 的 `<!-- LEAD: ... -->`。

- **实现轮必须保住的契约**：
  1. prune 删除只走 `delete_ref`（双删），旧 helper 删除且无残留引用；
  2. `vcs_fetch_prune_line <ref> <old>` 逐行输出，条数 = `pruned`，汇总行逐字节不变；
  3. tags 不参与 prune（`--prune` 不删任何 `refs/tags/*`）；`--tags` 冲突仍在本地写之前失败；
  4. 对象枚举 = loose ∪ `code_vcs_pack_list_objects`；坏 pack/index = `vcs_error` + exit 1；
  5. 对象读取走 ODB 既有 loose-first→VSPK v1/v2/v3 回退，传输对象重哈希 = oid；
  6. packed 远端不再触发 `remote tag object missing (run unpack on the remote)`（对象已复制）；
     该检查保留，只对真正悬空的远端 tag ref 报错（文本冻结不改）；
  7. push 写侧不变：远端 pack/index 字节不变，新对象写 loose。
- **待校正清单**：
  1. `code_vcs_pack_list_objects` 的最终签名（`err` 是 `std::string &` 还是 `std::string *`）
     与错误文本细节（`corrupt pack:` 前缀是否保留）；
  2. `vcs_fetch_prune_line` 的最终字段（完整 ref 名 vs 短 branch 名）与旧 oid 是否存在；
  3. prune 段是否保留「先读旧值再删」的两步（若实现改为 delete_ref 返回旧值，需同步 §2.2）；
  4. `objects=` 计数在 packed 远端首次/二次 fetch 的实测值；
  5. 坏 pack 在 push 路径的实测行为（是否重复写 loose、是否报错）；
  6. smoke 四条断言的最终标签/文本/总条数（605+4=610）；
  7. 自测 S1–S13 的实测输出（尤其 S2/S3/S7/S8/S11/S12）；
  8. 实现文件最终行数与 §2.1/§7 设计目标的偏差；
  9. `code_vcs_remote.h` 的 `missing behavior` 注释是否同步（P132 落盘后应删掉
     「a VSPK packed remote object store still has to be unpacked first」一句）。
- **实现轮自测证据**：`<!-- LEAD: 自测脚本实际路径 + PASS 数 + roundtrip/对拍结论 -->`。
