# 133 — P136：push 写侧并入远端 packed（VSPK 折叠、`packed=P`、loose 清理）

> **轮次**：P136（goal 第 31 轮）｜**写域**：本文、capability note｜**状态**：remote 写侧 packed —— P132 读侧早已闭环、P135 命令层拆分之后最优先的写侧缺口。
> **依据**：P132 读侧 [129](129-p132-fetch-prune-packed-objects.md) §2.8（push 写 loose 的显式冻结）、P135 的下一轮建议 [132](132-p135-repo-worker.md) §7 #1、P134 能力矩阵 [131](131-p134-vcs-git-matrix.md) §4「远程写侧 packed = P2」。
> **口径**：P136 实现轮（`packwrite-worker`）已定稿（15:16，仅注释措辞微调）；本文 §2 的锚点/行数按 **2026-12-01 15:16 最终代码只读核对**（`code_vcs_remote.cpp` **1,697** / `code_vcs_remote.h` **162** / `code_vcs_pack.cpp` **3,139** / `code_vcs_pack.h` **213** / `code_vcs.cpp` **1,276** / `code_vcs.h` **394**；`vcs help` **81** 行）；§1.2 的「P136 前现状」是 **14:59** 共享 `code_cli.exe`（size **2,011,136**，mtime **14:45:41**，P136 落盘前）的只读实测，§3/§4.2 的 P136 行为是 **独立构建**（`E:\github\iwant_tmp\p136doc\code_cli_p136.exe`，size 2,015,744，未覆盖共享 exe；最终代码重建后行为一致）的实测；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

---

## 0. 结论摘要

1. **写侧缺口**：P132 之后 fetch/clone 已能直读远端 `objects.pack`，但 push 仍只写 loose（[code_vcs_remote.cpp:43-47](../../src/code/code_vcs_remote.cpp) 原话：`push still writes loose object files ... the transport never rewrites the remote pack`，P132 把它写成显式冻结策略 [129 §2.8](129-p132-fetch-prune-packed-objects.md)）。一个 packed 远端每被 push 一次，就以 loose 文件形式累积一次完整可达对象集——**pack 字节不变、loose 单调增长**，远端存储膨胀且读取优先级被 loose 拖慢。
2. **P136 = 把 push 的最后一步补成折叠**：对象复制 → 远端 ref/HEAD 更新 → **检测远端 packed store → 合并「远端全部 loose ∪ 旧 pack 记录」→ 原子重写 `objects.pack` + `objects.pack.idx`（v3）→ 删除 loose 与空 fan 目录** → 打印成功行。
3. **触发条件（不主动创建 pack）**：远端 `.code/objects.pack` 与 `.code/objects.pack.idx` **任一存在**即视为 packed store 并折叠；**两者都不存在时不创建 pack**（成功行只多一个 `packed=0`，数据行为与 P132 完全一致）；**只有一个存在 = 损坏**，fail-closed 报错。
4. **折叠语义**：先对旧 pair 做完整 verify（复用 P121/P123/P124 的容器校验）→ 旧 pack 全部记录 + 合并前远端全部 loose 对象 → 去重后写临时 v3 pack/idx → **先 rename pack、后 rename idx**（与 `pack`/`repack`/`gc --pack` 同一约定）→ 删 loose 与空 fan 目录。v1/v2 旧包在这一步被重编码为 v3。
5. **输出加法**：单分支 `vcs_push=ok remote=<name> branch=<b> from=<old> to=<new> objects=<n> packed=<P>`；`--all/--tags` `vcs_push=ok remote=<name> refs=<N> objects=<M> packed=<P>`。旧字段/顺序逐字节不变，只在行尾追加 `packed=P`。`P` = **折叠前远端 loose 对象文件数**（含与旧 pack 记录重复的 loose 副本，它们也被删除；无 pack 时 `0`）。
6. **失败面**：折叠失败 → `vcs_error: remote pack update failed: <detail>` + exit 1，**不打印成功行**；不承诺回滚（对象/ref 已写则保留）。rename 前失败时旧 pair 原样，重试幂等收敛；**pack rename 成功、idx rename 失败**是 P121 单文件对固有窗口，pair 不一致需人工恢复（§5 #5）。
7. **规模/冻结面**：pack 侧新增 free function `code_vcs_pack_merge_repo`（显式 `repo_dir`，内部自建 `Ccode_vcs_odb` 读 loose，不依赖本地 `Ccode_vcs` 状态；`cmd_pack` 保持 P121/P123 原实现不动），remote 侧新增 static `code_vcs_remote_update_pack` + 单分支/多 ref 两处调用；`code_vcs.cpp/h` 只加 push help 2 行与契约注释（+2 / +18 行）；**无新 `.cpp`**（build/build_gen **40 源不变**）、`vcs help` **79 → 81 行**（纯加法）、动作表/`CODE_ACTION_COUNT`/对象格式不变。
8. **门禁目标**：build/build_gen **0 error / 0 warning**；smoke **613 + 4 = 617**（4 条断言已由 Lead 落盘，见 §4.3；实现轮自测用独立编译 + E: 临时仓库手工对拍）；capability **35/35/0/0**（条目数不变，note 追加）；doc_links 由 Lead 集成后复跑。
9. **限制（先写）**：远端必须**已有** pack 才触发（首次 push 不会自动建包）；折叠是**全量内存重写**（无增量、无 delta、无流式）；**无跨进程锁/CAS**（两个并发 push 可能丢更新）；折叠按「全部 loose ∪ 旧 pack」而不是可达性（不回收不可达对象，也不留 grace）；写放大 O(远端总对象)；坏远端 pack 从 P132 的「忽略并重复写 loose」升级为** fail-closed 报错**。
10. **P137 建议**：git index stat cache（DIRC v2 写侧/refresh）、SHA-1 全链路、submodule/gitlink、reflog expire；另建议 push 只折叠**增量**（跳过远端 pack 已有对象）以消除「每次 push 全量 loose 化 + 全量折叠」的写放大（§6 #5）。

---

## 1. 背景

### 1.1 P132 之后：读侧闭环、写侧仍是 loose-only

| 能力 | P135 末现状 | 位置 |
| --- | --- | --- |
| 远端 ref 读（loose 优先 → packed-refs 兜底） | P130 共享读取器 | [code_vcs_refs.h](../../src/code/code_vcs_refs.h) |
| 远端对象枚举（loose fan 目录 ∪ `objects.pack.idx`） | P132 `scan_objects`/`scan_pack` | [remote.cpp:483-655](../../src/code/code_vcs_remote.cpp) |
| 远端对象读（loose 优先 → VSPK v1/v2/v3 回退） | P121/P132 ODB 回退 | [code_vcs_pack.cpp:2260](../../src/code/code_vcs_pack.cpp)、[odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp) |
| **push 对象写** | **只写远端 loose，从不碰远端 pack** | [remote.cpp:43-47](../../src/code/code_vcs_remote.cpp)、[remote.cpp:656-691](../../src/code/code_vcs_remote.cpp) `copy_into(..., prefer_loose=true)` |
| push 输出 | `vcs_push=ok ... objects=<copied>`，无 pack 计数 | [remote.cpp:1545](../../src/code/code_vcs_remote.cpp)、[:1482](../../src/code/code_vcs_remote.cpp) |

`copy_into` 的 `prefer_loose` 是 P132 的写侧决定（[remote.cpp:632-636](../../src/code/code_vcs_remote.cpp) 注释）：目标（远端）pack 里的对象**不跳过**，仍然写出 loose 副本，因为「读侧 loose 优先、传输层不重写远端 pack」。这在 P132 时是正确的兼容策略，但也意味着 **每次 push 都把本次可达对象全部 loose 化**——包含远端 pack 里早就有的对象。

### 1.2 现状实测：packed 远端被 push 后「pack 不动、loose 膨胀」

夹具（本文档轮实测，2026-12-01 14:59，`E:\github\iwant_tmp\p136doc\baseline`；共享 `code_cli.exe` = P136 落盘前，`vcs` 序列无 git 操作）：

```text
# A: repoA push --all → bare 远端 remoteA.git（首次 3 loose）
> code_cli.exe vcs push origin --all
vcs_push=ok remote=origin refs=1 objects=3    ← P136 前：无 packed= 字段，也不创建 pack
> code_cli.exe vcs pack --prune                    （在 remoteA.git 内执行）
vcs_pack=ok objects=3 bytes=389 path=…\remoteA.git\.code\objects.pack
# remoteA：objects.pack 389 B / objects.pack.idx 132 B / loose=0
> code_cli.exe vcs push origin master               （工作区新增 c2 后）
vcs_push=ok remote=origin branch=master from=f81178…59b0 to=9b9722…f887ce objects=6
# push 后 remoteA：pack size=389 mtime 14:59:40.776 未变；loose=6
#   4376…/8cbd…/9b97…/9d50…/9de9…/f811…，其中 f811…/9de9…/4376… 三项旧 pack 里已有
> code_cli.exe vcs clone <remoteA.git> cloneA
vcs_clone=ok from=…\remoteA.git to=…\cloneA refs=1 objects=6 files=2
```

即：**6 个 loose 对象 = c2 的 3 个新对象 + 3 个旧 packed 对象的 loose 副本**，`objects=6` 把两者都算进「复制」；clone 仍正确（P132 读侧 loose ∪ pack）——数据没错，错的是**写侧把本可留在 pack 里的对象又写了一份**，且下一次 push 会在 6 个 loose 之上继续叠加。这就是本轮的动机。

**对照：从未 pack 过的远端**（同轮实测，fixture B）：push 后 `.code/objects.pack` / `.idx` **都不存在**、loose=3。P136 必须保持这个行为（不主动建包），只在远端**已经**有 packed store 时折叠。

### 1.3 push 路径现状（最终代码锚点）

两种形式的成功路径都在 [cmd_push](../../src/code/code_vcs_remote.cpp)（[:1265-1549](../../src/code/code_vcs_remote.cpp)），对象复制与 ref 更新**交错**，最后打印汇总行：

| 形式 | 对象复制 | ref/HEAD 写 | 汇总行 |
| --- | --- | --- | --- |
| 单分支 `push <remote> <branch> [--force-with-lease]` | `collect_object` [:1528](../../src/code/code_vcs_remote.cpp) → `copy_into` [:1529](../../src/code/code_vcs_remote.cpp) | `update_ref_atomic` [:1534](../../src/code/code_vcs_remote.cpp)、HEAD [:1537-1541](../../src/code/code_vcs_remote.cpp) | [:1545-1547](../../src/code/code_vcs_remote.cpp) |
| 多 ref `push <remote> --all/--tags` | 循环内每个 accepted ref 各一次 `collect_object`+`copy_into` [:1435-1436](../../src/code/code_vcs_remote.cpp) | 循环内 `update_ref_atomic`/`create_ref_locked` [:1445-1451](../../src/code/code_vcs_remote.cpp)；HEAD [:1462-1473](../../src/code/code_vcs_remote.cpp) | 成功 [:1481-1483](../../src/code/code_vcs_remote.cpp)、失败 [:1474-1478](../../src/code/code_vcs_remote.cpp) |

P136 在这两处成功行之前插入同一个折叠步骤（多 ref 只折叠一次），所以折叠加在 **ref/HEAD 已经写完之后**——见 [remote.cpp:1479-1481](../../src/code/code_vcs_remote.cpp)（多 ref）与 [:1542-1544](../../src/code/code_vcs_remote.cpp)（单分支；实现轮确认的写序，§2.4）。

### 1.4 为什么现在做（三个条件同时成立）

1. **写侧是 P132 显式遗留**：[129 §2.8](129-p132-fetch-prune-packed-objects.md) 把「不写、不删、不 repack 远端 pack」写成冻结策略，并把「远程写侧 packed」列入 P133 建议；P133/P134/P135 连续三轮没做，[131 §4](131-p134-vcs-git-matrix.md) 仍标 **P2**，[132 §7 #1](132-p135-repo-worker.md) 把它列为 P136 第一建议。
2. **复用条件已具备**：`pack` 命令（`cmd_pack`，[pack.cpp:2573-2715](../../src/code/code_vcs_pack.cpp)）内部已经完整实现「旧 pack 记录 + 全部 loose → 重写 pack/idx → 删 loose」的 verify/reader/writer 链路；P136 以**独立 free function**（`code_vcs_pack_merge_repo`）复用同一组 static helper（`code_vcs_pack_verify_file` / `read_pack_objects` / `write_pack_temp` / `write_index_temp` / `list_loose`），`cmd_pack` 本身不改——不需要新格式、不需要新 writer。
3. **读侧已保证折叠后的正确性**：折叠把对象从 loose 移进 pack，本地/远端所有读取都走 `Ccode_vcs_odb::read_object` 的 loose→pack 回退（[odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)）；fetch/clone 的远端枚举也已包含 pack（P132）。折叠后远端仍然可 fetch/clone/log/checkout。
4. **输出是加法**：既有 613 条 smoke 断言对 push 行都用 `-match 'vcs_push=ok remote=origin ...'` 前缀匹配（如 [smoke.ps1:1793](../../ai/code-package/validation/smoke.ps1)、[:1865](../../ai/code-package/validation/smoke.ps1)），行尾追加 `packed=` 不破坏任何既有断言。

### 1.5 本轮范围与非目标

| 做（P136 契约） | 不做（P137+，见 §5/§6） |
| --- | --- |
| push 成功后检测远端 packed store 并把 loose 折叠进 pack | 远端首次 push 自动建 pack（**明确不做**：无 pack 不创建） |
| `code_vcs_pack_merge_repo`（pack 侧 free function，显式 repo_dir） | 增量 pack / delta 编码 / 多 pack / 流式折叠（全量内存重写） |
| `code_vcs_remote_update_pack` + 单分支/多 ref 两处调用 | 网络传输（https/ssh）、协议协商、`push --delete` |
| 成功行追加 `packed=P`（单分支 / --all / --tags） | 远端并发锁 / CAS / lease 之外的原子性 |
| 错误面 `vcs_error: remote pack update failed: <detail>` | 可达性 repack / gc / reflog expire（折叠不回收不可达对象） |
| 本文 + capability note（条目 35 不变） | smoke.ps1 断言（Lead 落盘）、README/DEVELOPER-GUIDE/AGENTS/其他 doc |

---

## 2. 设计

### 2.1 改动面

| 文件 | P135 末（本文实测） | P136 落盘（最终代码实测） | 角色 |
| --- | --- | --- | --- |
| [code_vcs_pack.h](../../src/code/code_vcs_pack.h) | **189** | **213**（+24；`code_vcs_pack_merge_repo` 声明 + P136 契约注释，`missing behavior` 更正） | 折叠 API |
| [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) | **2,998** | **3,139**（+141；merge_repo 实现；`cmd_pack` 不变） | 折叠实现 |
| [code_vcs_remote.h](../../src/code/code_vcs_remote.h) | **141** | **162**（+21；P136 契约段 + push 行注释） | 契约注释 |
| [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) | **1,635** | **1,697**（+62；`code_vcs_remote_update_pack` + 两处调用 + `packed=` 输出 + 注释） | 折叠接线 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) / [code_vcs.h](../../src/code/code_vcs.h) | 1,274 / 376 | **1,276 / 394**（+2 / +18；push help 2 行 + 契约注释；无新命令/参数） | 命令层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **613 断言** | **617**（613+4，§4.3；Lead 已落盘，实现轮不改） | 门禁 |
| [build.ps1](../../ai/code-package/validation/build.ps1) / build_gen | **40 源** | **40 源不变**（不新增 `.cpp`） | 编译门禁 |
| [capability.json](../../ai/code-package/validation/capability.json) | 35 条（note 末 `P135 repo worker`） | **35 条**（note 追加 `; P136 remote packed write`） | 能力矩阵（本文写域） |

> 行数为 2026-12-01 只读实测（P135 末列 = 本文档轮 14:58 基线；P136 列 = **15:16 最终代码** `ReadAllLines().Length`）；六个 vcs 文件合计 **+268 行**（24+141+21+62+2+18）。`vcs help` **79 → 81 行**（push 段新增 2 行折叠说明，[code_vcs.cpp:194-195](../../src/code/code_vcs.cpp)）；`<!-- LEAD: 官方门禁回填后如有集成增删，以最终 diff 为准 -->`。

### 2.2 触发条件：只折叠「已存在」的 packed store

| 远端 `.code/` 状态 | 判定 | 行为 |
| --- | --- | --- |
| `objects.pack` 与 `objects.pack.idx` **都不存在** | 未 packed | **不折叠、不创建**，`packed=0`，push 成功行其余字段照旧 |
| 两者都存在 | packed store | 折叠（§2.3）；失败 → `vcs_error: remote pack update failed: <detail>` + exit 1 |
| **只有 pack、没有 idx** | 损坏 | 同上报错（detail = `incomplete packed object store: <repo_dir>`，最终代码 [pack.cpp:2444-2451](../../src/code/code_vcs_pack.cpp)） |
| **只有 idx、没有 pack** | 损坏 | 同上（同一个 detail 文本，pair 完整性在 merge 入口统一检查） |
| pack/idx 存在但内容坏（magic/版本/尺寸/排序/offset/trailer） | 损坏 | 同上报错（detail 来自 §2.3 第 1 步 verify） |

**为什么「无 pack 不创建」**：① push 的语义是「传输」，不是「整理远端存储」；首次 push 时建 pack 会让一个纯写操作承担全量索引构建，失败面与耗时都变大；② P132 起「远端从未 pack」是完全合法的存储形态（读侧 loose 优先即可）；③ 显式 `vcs pack`/`vcs gc --pack` 才是建包入口，与 git 的 `git gc`/`receive.autogc` 默认不阻塞 push 的思路一致（git 的 auto-gc 失败也不影响 push，本引擎更保守：不自动建）。

### 2.3 折叠算法（`code_vcs_pack_merge_repo`）

签名（最终代码，[pack.h:110-131](../../src/code/code_vcs_pack.h)）：

```cpp
//P136: fold the loose objects of `repo_dir` into its existing objects.pack + .idx: verify the
//old pair, rewrite the v3 pack as the union of the old records and every loose object
//(same-directory temp files renamed over the pair, pack first), then delete the folded loose
//files. Neither pack file present = a no-op success (a push never creates a pack); a half or
//corrupt pair = an error with the detail in err. packed = folded loose files (incl. loose
//copies of already packed objects), objects = new pack record count, removed = deleted loose
//files. Same two-rename window as pack/repack; no cross-process lock.
int code_vcs_pack_merge_repo(const std::string &repo_dir, unsigned long long &packed,
    unsigned long long &objects, unsigned long long &removed, std::string &err);
```

**执行步骤**（锚点 = 最终代码）：

| 步 | 动作 | 复用/依据 |
| --- | --- | --- |
| 0 | 检查 pair 完整性：`objects.pack` 与 `objects.pack.idx` 都不存在 → 直接返回 0（不创建、不改任何文件）；只有其一 → `incomplete packed object store: <repo_dir>` | [pack.cpp:2444-2451](../../src/code/code_vcs_pack.cpp) |
| 1 | **完整 verify 旧 pair**：pack header（`VSPK`、版本 1/2/3、count）、index（`VSPI`、版本 1、精确尺寸、oid 严格升序、record offset 在记录区、count 一致）、每条记录（v1 逐字节 / v2 stored zlib / v3 deflate、inflate 长度、adler32、envelope SHA-256）与包尾 SHA-256 trailer | `code_vcs_pack_verify_file`（[pack.cpp:2096](../../src/code/code_vcs_pack.cpp)）；任何失败 → 旧 pair 原样，错误返回 |
| 2 | 枚举远端 loose oid（`objects/<2hex>/<62hex>`，62 hex 文件名 + sha 校验；临时文件不匹配）并记录路径/fan 目录；**loose 为空 → 直接返回 0**（pack 对字节不变） | `code_vcs_pack_list_loose`（[pack.cpp:1825](../../src/code/code_vcs_pack.cpp)）、[pack.cpp:2456-2462](../../src/code/code_vcs_pack.cpp) |
| 3 | 解码旧 pack 全部记录（payload 全文读入内存，`old_entries` 已在 verify 时得到）；用 `kept` 集合按 oid 去重 | `code_vcs_pack_read_pack_objects`（[pack.cpp:2363](../../src/code/code_vcs_pack.cpp)）、[pack.cpp:2464-2477](../../src/code/code_vcs_pack.cpp) |
| 4 | 逐 loose 对象：**与旧 pack 记录重名 → 不读 payload，只留待删除**；新对象读 loose 文件并**重算 envelope SHA-256 必须等于 oid**（内容地址校验） | `code_vcs_pack_read_loose_object`（[pack.cpp:2319](../../src/code/code_vcs_pack.cpp)）、[pack.cpp:2478-2490](../../src/code/code_vcs_pack.cpp) |
| 5 | `packed = oids.size()`（合并前全部 loose 文件数，含重复副本）；`objects = merged.size()`（union 记录数） | [pack.cpp:2491-2492](../../src/code/code_vcs_pack.cpp) |
| 5a | **`added == 0`（loose 全是旧 pack 已有对象）→ 跳过重写**，pack/idx 字节与 mtime 都不变（只删 loose） | [pack.cpp:2493-2515](../../src/code/code_vcs_pack.cpp) |
| 6 | `added > 0` 时写临时 v3 pack（`objects.pack_<rand>`）+ 临时 v3 idx，**v1/v2 旧记录在这里被重新编码为 v3**（writer 只写 v3，[pack.h:39-40](../../src/code/code_vcs_pack.h)） | `code_vcs_pack_write_pack_temp`（[pack.cpp:1901](../../src/code/code_vcs_pack.cpp)）、`code_vcs_pack_write_index_temp`（[pack.cpp:2022](../../src/code/code_vcs_pack.cpp)）；同目录 exclusive create（`code_vcs_open_temp`，[odb.cpp:463](../../src/code/code_vcs_odb.cpp)） |
| 7 | **先 rename pack**：临时 pack → `objects.pack`；**后 rename idx**：临时 idx → `objects.pack.idx` | `code_vcs_rename_replace`（[odb.cpp:419](../../src/code/code_vcs_odb.cpp)）、[pack.cpp:2502-2514](../../src/code/code_vcs_pack.cpp) |
| 8 | 删除已折叠的 loose 文件（`removed` 逐条计数，失败即错误返回）；删除空 fan 目录（非空/失败忽略，与 `pack --prune` 一致） | [pack.cpp:2516-2530](../../src/code/code_vcs_pack.cpp)、`code_vcs_pack_remove_dir`（[pack.cpp:1177](../../src/code/code_vcs_pack.cpp)） |

**计数口径**（实现轮确认，本文 §3/§4.2 已实测）：

- `packed`（= 推送汇总行的 `packed=`）＝**合并前远端 loose 对象文件数**：全部折叠并删除，**含与旧 pack 记录重复的 loose 副本**；远端无 pack 时 `0`。
- `objects`＝**重写后 pack 的记录总数**（旧 pack 记录 ∪ loose，按 oid 去重，重复不双计）；`added==0` 的 no-op 折叠时包不重写，`objects` 仍报旧包记录数（该值不打印，只用于内部记账）。
- `removed`＝**本次实际删除的 loose 文件数**（正常 == `packed`；删除失败即错误返回）。

### 2.4 写序与幂等（push 全流程，P136 后）

| 步 | 动作 | 失败后果 |
| --- | --- | --- |
| 1 | 解析参数 / 定位远端 / 自动 `init --bare`（既有） | 无写入 |
| 2 | 收集可达对象 + `copy_into`（写远端 loose，prefer_loose=true 不变） | 远端多出部分 loose，ref 未动（既有语义） |
| 3 | 远端 ref/HEAD 更新（lock+rename / reflog / HEAD） | ref 未动或部分动（既有非事务语义） |
| 4 | **P136：检测 packed store → 折叠**（单分支一次；`--all/--tags` 在全部 ref 处理完后一次） | 见 §2.6；旧 pair 在 rename 前保持原样 |
| 5 | 打印成功行（尾部 `packed=P`） | 折叠失败则不打印成功行，exit 1 |

**为什么折叠放在 ref 之后**（实现轮确认）：P136 不改既有 ref 写序（P118–P133 的逐 ref 语义、「non-ff 拒绝但其他 ref 继续」、HEAD 只在 unborn 时写），折叠只是**对象存储整理**；把它插在 ref 之后、成功行之前，失败时 ref 已更新但对象至少以 loose 形式存在（不产生「ref 指向缺失对象」），重试可收敛。

**幂等/重试**：

- **pack rename 之前失败**（verify 失败 / 临时文件写入失败 / pack rename 失败）：旧 pack+idx 原样，loose 全在。重试 push 时 `old==new`（非快进守卫放行）、`copy_into` 见 loose 已存在即跳过、折叠成功 → 收敛。✅
- **pack rename 之后、idx rename 之前失败**：pack 已是新文件、idx 仍旧文件 → **pair 不一致**，重试仍会失败（verify 不过），需要人工恢复（重新 `vcs pack` 或删不一致对后 `vcs unpack`/`vcs verify --pack` 诊断）。这是「pack + idx 两个 rename」的固有窗口（P121 起就有，P136 不引入新机制），见 §5 #5。⚠️
- **删除 loose 阶段失败**：pack+idx 已一致（新包完整、可读），残留 loose 是冗余副本（读侧 loose 优先、内容相同），重试折叠会再次尝试删除 → 收敛。

### 2.5 输出契约：行尾追加 `packed=P`

**单分支**（旧行逐字节 + 尾部一个字段）：

```text
vcs_push=ok remote=<name> branch=<b> from=<old> to=<new> objects=<n> packed=<P>
```

**多 ref**（`--all` / `--tags`，旧行逐字节 + 尾部一个字段）：

```text
vcs_push=ok remote=<name> refs=<N> objects=<M> packed=<P>
```

| 字段 | 语义 | 例 |
| --- | --- | --- |
| `objects=<n>` | 本次 `copy_into` 真正写进远端对象库的对象数（P132 起包含「只在远端 pack 里」的对象的 loose 副本；**语义不变**） | `objects=6` |
| `packed=<P>` | 折叠前远端 loose 对象文件数（含重复副本；全部折叠并删除）；无 pack / 未折叠 = `0` | `packed=6` |

**不变式**：

1. 旧字段、顺序、分隔符逐字节不变，`packed=` **只在行尾追加**；`vcs_push=fail remote=<name> refs=<N> failed=<F>` 行**不追加**（多 ref 有被拒 ref 时不做折叠，[remote.cpp:1474-1478](../../src/code/code_vcs_remote.cpp) 原文不变；§4.2 已实测）。
2. 只有折叠**成功**才打印成功行；任何折叠错误 → `vcs_error:` + exit 1，无 `vcs_push=ok`。`objects`/`removed`（新包记录数、删除 loose 数）**不打印**，只用于内部记账（[code_vcs_remote.cpp:704-718](../../src/code/code_vcs_remote.cpp)）。
3. `packed=0` 的两种可观测含义：远端无 packed store（不创建，§4.2 #4）；远端有 pack 但折叠时恰好无 loose（merge 直接返回、不重写）。本次实测的 push 路径中后者未出现（每次 push 至少复制 1 个 loose）；pack 字节在两种情况下都保持原样。
4. `P` 与 `objects` 语义独立：**通常相等**（P132 的 prefer_loose 让本次可达对象全部 loose 化，§4.2 实测 `objects=6 packed=6`），但两者不互为替代——折叠失败后重试时 `objects=0`（loose 已存在、copy 全部跳过）而 `P=残留 loose 数`（§4.2 实测 `objects=0 packed=15`）；重名 loose 副本计入 `P` 但不重复计入新包记录数。

### 2.6 错误面（`vcs_error: remote pack update failed: <detail>`）

| 场景 | 期望 | detail（最终代码文本；§4.2 已实测其中 3 类） |
| --- | --- | --- |
| 远端无 pack 对 | 成功，`packed=0`，不创建 | — |
| pack 存在 / idx 缺失、idx 存在 / pack 缺失 | exit 1 | `incomplete packed object store: <repo_dir>` |
| 旧 pack header 坏（too small / magic / 版本 / count） | exit 1 | `pack too small` / `invalid pack magic` / `unsupported pack version: N` / `pack object count too large: N` |
| 旧 index 坏（too small / magic / 版本 / 尺寸 / 未排序 / offset 越界） | exit 1 | `index too small` / `invalid index magic` / `unsupported index version: N` / `index size mismatch: expected N bytes, found M`（实测）/ `index not sorted at: <oid>` / `record offset out of range: <oid>` |
| 旧记录解码失败 / trailer 坏 / pack 尾部被追加字节 | exit 1 | `record at <oid>: <decode detail>` / `object checksum mismatch: <oid>` / `record area size mismatch`（实测）/ `trailer checksum mismatch` 等（来自 verify） |
| pack/index 对象数不一致 | exit 1 | `index object count mismatch: index=N pack=M` |
| loose 对象内容地址不符（损坏） | exit 1 | `can not hash object: <oid>` / `object checksum mismatch: <oid>`（verify 口径） |
| 临时 pack/idx 创建或写入失败 | exit 1 | `can not create temporary pack under: …` / `can not write pack record: <oid>` 等 |
| rename 失败 | exit 1 | `can not rename temporary pack to: …` / `can not rename temporary pack index to: …` |
| 删除 loose 失败 | exit 1 | `can not remove loose object: <path>`（pack 已一致，数据可读，重试收敛） |
| 折叠成功 | exit 0 | —（成功行尾部 `packed=P`） |

判定口径：① 折叠失败一律 `vcs_error:` 前缀 + exit 1，**绝不**打印成功行；② 旧 pair 的完整性只在**覆盖之前**校验（rename 前失败旧 pair 原样）；③ 错误文本细节不逐字冻结（沿用 P121/P129/P132 口径），前缀 `vcs_error: remote pack update failed: ` 与 exit 1 冻结；④ 这是相对 P132 的**行为强化**：P132 的 `has_object` light lookup 把坏 index 当「not found」，push 重复写 loose 也能成功（[129 §2.8](129-p132-fetch-prune-packed-objects.md) 如实记录），P136 起坏远端 pack 会让 push **fail-closed**。

### 2.7 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | 只有远端**已有** pack 对才折叠；两者都没有时不创建任何 pack 文件 | 首次 push 变成隐式全量建包，失败面/耗时爆炸 |
| **I2** | 折叠前完整 verify 旧 pair；rename 前失败不覆盖旧 pair | 坏包被覆盖成「看似正常」的新包，丢数据 |
| **I3** | 新 pack/idx 经同目录临时文件 + rename 安装，**pack 先、idx 后** | 半安装对；reader 读到不一致存储 |
| **I4** | 折叠 = 旧 pack 记录 ∪ 远端全部 loose（**按 oid 去重**），对象 oid/字节不变（v1/v2→v3 重编码不换 oid） | 对象丢失 / 内容地址漂移 |
| **I5** | 每个对象重算 envelope SHA-256 必须等于 oid | 把损坏对象折进新包 |
| **I6** | 成功行旧字段/顺序不变，只追加 `packed=P`；失败不打印成功行 | 破坏既有 613 条 smoke 断言 / 输出说谎 |
| **I7** | 无新命令/参数/动作表项/源文件：build 40 源、`vcs`=BIT20、`CODE_ACTION_COUNT` 不变；`vcs help` 只 **79 → 81 行**（push 段 2 行加法） | 冻结面漂移 |
| **I8** | 折叠只接收显式 `repo_dir`（内部自建 `Ccode_vcs_odb` 读 loose），不依赖本地 `Ccode_vcs` 状态、不改本地对象库/refs | push 污染本地仓库状态 |
| **I9** | `packed` 与 `removed` 正常相等；`packed` 计入重复 loose 副本 | 计数说谎 / 清理不彻底 |
| **I10** | 折叠按「全部 loose ∪ 旧 pack」而非可达性；不递归 walk 引用、不删不可达对象 | 把 push 变成 gc/repack，改变对象生命周期语义 |

### 2.8 复用与边界（pack 侧 / remote 侧）

- **pack 侧**：新增 free function `code_vcs_pack_merge_repo`（[pack.cpp:2406-2532](../../src/code/code_vcs_pack.cpp)），复用 `code_vcs_pack_verify_file` / `read_pack_objects` / `read_loose_object` / `write_pack_temp` / `write_index_temp` / `list_loose` / `remove_dir` 一组既有 static helper；它用显式 `repo_dir`（内部自建一个 `Ccode_vcs_odb` 只用于读 loose 文件，[pack.cpp:2429](../../src/code/code_vcs_pack.cpp)），不 include `code_vcs.h`、不碰 `Ccode_vcs` 状态。**`cmd_pack` 保持 P121/P123 原实现不动**（[pack.cpp:2573-2715](../../src/code/code_vcs_pack.cpp)）——两份「合并并重写」逻辑并存，本轮不做命令体重构（§6 #8 工程化项）。
- **remote 侧**：新增 static `code_vcs_remote_update_pack(const std::string &remote_code, unsigned long long &packed)`（[remote.cpp:693-718](../../src/code/code_vcs_remote.cpp)，函数体 [:704-717](../../src/code/code_vcs_remote.cpp)）——只调 `merge_repo` 并失败转 `vcs_error: remote pack update failed: <detail>`；单分支在成功行前 [:1542-1544](../../src/code/code_vcs_remote.cpp)、多 ref 在成功行前 [:1479-1481](../../src/code/code_vcs_remote.cpp) 各调用一次。remote worker 仍**不持有** pack worker 指针（`Ccode_vcs_pack` 是命令对象的值成员；free function 无需指针，与 P135 repo worker「用 free function 取路径/骨架」的风格一致）。
- **不复制格式知识**：merge 不新增任何 VSPK/VSPI 字节解析，全部复用 pack.cpp 既有 verify/reader/writer；remote 侧只做「检测 + 错误包装 + 计数透传」。

---

## 3. 使用示例

> **口径**：以下命令与输出为 **P136 最终代码的独立构建**（`E:\github\iwant_tmp\p136doc\code_cli_p136.exe`，size 2,015,744，15:21:21 构建，**未覆盖共享 `code_cli.exe`**）在 `E:\github\iwant_tmp\p136doc\verify` 的实测；夹具都是临时 `.code` 仓库，不触碰工作区、不执行 git 写操作。共享 exe 仍为 P136 前的 14:45:41 构建，Lead 集成后可用它复跑对照。

### 3.1 夹具：A（工作区仓）+ bare 远端，远端先做一次 `pack --prune`

```powershell
$cli = "E:\github\iwant_tmp\p136doc\code_cli_p136.exe"   # P136 最终代码的独立构建（15:21:21）
cd E:\github\iwant_tmp\p136doc\verify
& $cli vcs init .
"one" > repoA\a.txt; Push-Location repoA
& $cli vcs add a.txt; & $cli vcs commit -m "c1"
& $cli vcs init --bare ..\remoteA.git
& $cli vcs remote add origin ..\remoteA.git
& $cli vcs push origin --all
# 实测：vcs_push_ref=ok branch=master from=none to=<c1>
#       vcs_push=ok remote=origin refs=1 objects=3 packed=0
Pop-Location
Push-Location remoteA.git; & $cli vcs pack --prune; Pop-Location
# 实测：vcs_pack=ok objects=3 bytes=389 path=…\remoteA.git\.code\objects.pack
#       remoteA：objects.pack 389 B / idx 132 B / loose=0
```

### 3.2 向 packed 远端 push 一个提交（折叠 + `packed=`，本文实测）

```powershell
Push-Location repoA
"two" > b.txt; & $cli vcs add b.txt; & $cli vcs commit -m "c2"
& $cli vcs push origin master
# 实测（旧字段不变、行尾 packed=6）：
#   vcs_push=ok remote=origin branch=master from=<c1> to=<c2> objects=6 packed=6
Pop-Location
# 远端核验：loose 清空；pack 记录 = 旧 3 ∪ 新 3 = 6，字节 389 → 843
& $cli vcs clone remoteA.git cloneA
# 实测：vcs_verify=ok objects=6 source=pack；vcs_clone=ok ... objects=6 files=2（读侧走 pack 回退）
```

> 同一提交再 push 一次（old==new）实测 `objects=6 packed=6`：P132 的 prefer_loose 会先把 6 个可达对象重新 loose 化、折叠时发现全是旧包记录（`added==0`）→ **pack 字节保持不变**、loose 再次清空。即「no-op push 也有一次全量 loose 写 + 删除」，见 §5 #8。

### 3.3 多 ref：`--all` / `--tags` 只折叠一次

```powershell
Push-Location repoA
& $cli vcs push origin --all
# 实测（c3 提交后，packed 远端）：vcs_push=ok remote=origin refs=1 objects=9 packed=9（pack 9 记录 1337 B）
& $cli vcs tag v1; & $cli vcs push origin --tags
# 实测：vcs_push=ok remote=origin refs=1 objects=9 packed=9（tag 指向已有对象，added==0）
# 冲突场景：远端已有 v1=<c3>，本地 v1 改为 <c5> 后 push --tags：
#   vcs_push_ref=fail branch=tag v1 ... reason=non-fast-forward
#   vcs_push=fail remote=origin refs=0 failed=1        ← 不追加 packed=，不做折叠
Pop-Location
```

### 3.4 失败面：坏远端 idx → fail-closed + 重试收敛（本文实测）

```powershell
# 远端 objects.pack.idx 末尾追加坏字节，源仓新增 commit 后 push：
& $cli vcs push origin master
# 实测 exit 1：vcs_error: remote pack update failed: index size mismatch: expected 372 bytes, found 379
#   不打印 vcs_push=ok；旧 pack/idx 未覆盖（rename 前失败），新对象以 loose 留在远端
# 恢复 idx 后直接重试同一 push：
& $cli vcs push origin master
# 实测：vcs_push=ok remote=origin branch=master from=<oid> to=<oid> objects=0 packed=15
#   （loose 已由失败那次写好 → copy 全跳过 objects=0；折叠 15 个 loose → pack 15 记录）
```

半 pair（只有 `objects.pack`、缺 `.idx`）实测：`vcs_error: remote pack update failed: incomplete packed object store: <repo_dir>` + exit 1。修复方式：远端重新 `vcs pack`（重建 idx），或删坏 pair 后 `vcs unpack`/`vcs verify --pack` 诊断。

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | P135 冻结值 | P136 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 各 40 源 0 error / 0 warning | **各 40 源 0 error / 0 warning**（无新 `.cpp`） | 实现轮自测 **0 warning**；文档轮独立构建 **40 源 exit 0 / 0 warning**（均未覆盖共享 exe）；共享 `code_cli.exe` 已重建（15:21:21，size 2,015,744），官方共享位置 `<!-- LEAD: 复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **613/613** | **617/617**（613+4，§4.3） | Lead 于 **15:20:59** 落盘 4 条断言（613 → 617，[smoke.ps1:1905-1930](../../ai/code-package/validation/smoke.ps1)）；文档轮对最终构建以补丁副本复跑 **617/617 pass**；官方共享位置 `<!-- LEAD: 复跑 -->` |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) | `roundtrip=ok steps=7` | 不变（折叠不改对象字节） | `<!-- LEAD: 回填 -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | ok | 不变 | `<!-- LEAD: 回填 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §4.4 实测 |
| Linux 分支 | 0 error / 0 warning | 三个改动 TU 编译 0 warning | 实现轮 POSIX（`-DWINDOWS_OS=0 -DLINUX_OS=1 -c`）**0 warning**；官方（zig `x86_64-linux-musl`）`<!-- LEAD: 回填 -->` |

### 4.2 文档轮自测（独立构建 + E: 临时仓库对拍，已执行）

构建：`E:\github\iwant_tmp\p136doc\code_cli_p136.exe`（P136 最终代码，40 源，**exit 0 / 0 warning**，size 2,015,744，15:21:21；未覆盖共享 exe）。夹具与日志：`E:\github\iwant_tmp\p136doc\verify`（C: 盘紧张，不用 `%TEMP%`）。

| # | 场景 | 实测结果 |
| --- | --- | --- |
| 1 | packed 远端 + 新提交 push | `vcs_push=ok ... objects=6 packed=6`；远端 loose=0；pack **389 → 843 B / 3 → 6 记录**（pack 头 `VSPK version=3 count=6`、idx `VSPI` count=6，fan 目录 0；本地仓库无新增 pack）；新包 `vcs verify --pack` → `vcs_verify=ok objects=6 source=pack`；clone → `vcs_clone=ok objects=6 files=2` |
| 2 | 再 push 同一提交（old==new） | `objects=6 packed=6`；pack SHA-256 **不变**（`added==0` 不重写）、loose 再次清空（no-op 也做一次全量 loose 化，§5 #8） |
| 3 | 从未 packed 的远端 push | `vcs_push=ok remote=origin refs=1 objects=3 packed=0`；`.code/objects.pack` 与 `.idx` **均不创建**；loose=3 |
| 4 | 坏远端 idx / 半 pair | 坏 idx → `vcs_error: remote pack update failed: index size mismatch: expected 372 bytes, found 379`；半 pair → `... incomplete packed object store: <repo_dir>`；均 exit 1、无成功行 |
| 5 | 修复 idx 后重试同一 push | `objects=0 packed=15`；pack 15 记录 / 2,438 B；**收敛**（失败那次写的 loose 被折叠） |
| 6 | v1/v2 旧包升级为 v3 | 代码路径确定（writer 只写 v3、verify 接受 1/2/3），但本轮未用 v1/v2 夹具实测 → `<!-- LEAD: 需实测确认（用 P121/P123 旧包夹具） -->` |
| 7 | `--tags` 冲突（多 ref 拒绝） | `vcs_push_ref=fail ... reason=non-fast-forward` + `vcs_push=fail remote=origin refs=0 failed=1`；**不折叠、不追加 `packed=`** |

> 这是**文档轮**在 E: 独立构建上的自测；实现轮自测与官方共享位置 `build.ps1`/`build_gen.ps1`/`smoke.ps1` 结果由 Lead 回填（`<!-- LEAD: ... -->`）。实现轮不写共享 `smoke.ps1`；更新后的 617 条断言已在最终构建上复跑通过（§4.4）。

### 4.3 smoke 新增 4 条断言（Lead 已落盘，613 → 617）

| # | 标签（[smoke.ps1:1905-1930](../../ai/code-package/validation/smoke.ps1)） | 夹具 | 断言要点 |
| --- | --- | --- | --- |
| 1 | `vcs push no pack` | 空 bare 远端，源仓 commit 后 `push origin master` | exit 0 且 `vcs_push=ok .*packed=0` |
| 2 | `vcs push folds remote pack` | bare 远端先 `gc --pack`，源仓新增 commit 后再 push | exit 0 且 `vcs_push=ok .*packed=[1-9]` |
| 3 | `vcs push remote loose cleared` | 接 #2：fold 后远端 `.code\objects` 递归找 62-hex loose 文件 | 数量为 **0** |
| 4 | `vcs push corrupt remote pack` | 接 #3：向远端 `objects.pack` 追加一个字节后 push | 非 0 且输出含 `remote pack update failed` |

> 既有 613 条不断言 `packed=`，也不修改；`vcs push packed remote`（[:1865](../../ai/code-package/validation/smoke.ps1)）等前缀匹配断言行尾追加后仍通过。目标 **613 + 4 = 617**，已在最终构建上实测 **617/617 pass**（§4.4）。

### 4.4 文档轮实测（2026-12-01）

- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P136 remote packed write`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**；`python ai\code-package\tools\doc_links_check.py` → **`doc_links=ok files=138 links=3077`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **P136 最终代码快照（15:16 定稿，只读核对）**：`code_vcs_remote.cpp` **1,697** / `code_vcs_remote.h` **162** / `code_vcs_pack.cpp` **3,139** / `code_vcs_pack.h` **213** / `code_vcs.cpp` **1,276** / `code_vcs.h` **394**（六文件 **+268 行**）；新增 `code_vcs_pack_merge_repo`（[pack.cpp:2406](../../src/code/code_vcs_pack.cpp)）与 `code_vcs_remote_update_pack`（[remote.cpp:693-718](../../src/code/code_vcs_remote.cpp)）；`vcs help` **81 行**（+2）；`cmd_pack` 未重构。
- **独立构建**：40 源 `zig c++ -std=c++11 -Wall -Wextra` → **exit 0 / 0 warning**（size 2,015,744；最终代码重建后行为一致，未覆盖共享 `code_cli.exe`）。
- **行为实测**：§3 全部示例 + §4.2 七项场景在 E: 临时仓库跑通（日志 `E:\github\iwant_tmp\p136doc\verify\verify.log`），含 no-op push、坏 idx、半 pair、修复重试；**更新后的 smoke 617/617** 在最终构建上以补丁副本复跑通过（`pass=617 fail=0`，未写共享 `smoke.ps1`）；实现轮独立自测 **47/47**（`E:\github\iwant_tmp\p136`）；v1/v2 旧包升级未实测（§4.2 #6）。
- **待回填**：`<!-- LEAD: 官方 build/build_gen/smoke 617 复跑、roundtrip/oracle/action_diff、Linux 分支、commit/tag -->`。

### 4.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1` / `build_gen.ps1` 复跑（40 源 0 error / 0 warning）；
2. 共享位置官方 `smoke.ps1`：4 条断言行已由 Lead 落盘（15:20:59，613 → 617），复跑 **617/617** 确认（实现轮不写 smoke.ps1）；
3. `roundtrip.ps1`（steps=7）、`vcs_oracle.ps1`、`action_diff`（20/20/20）；
4. 用集成后的共享 `code_cli.exe` 复跑 §3 示例（应逐字节一致；本文已用最终代码独立构建实测）与 `vcs help` 81 行；
5. `doc_links_check.py` 与 capability 集成后复查；
6. README（文档索引 133 已回填）与 AGENTS §5（已更新 P0–P136 / smoke 617）已由 Lead 更新；131 §4（P2 → done）、104 §7、DEVELOPER-GUIDE、39-p37 归档的计数/下一轮建议待统一回填；
7. commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p136`，是否推送由 Lead/用户决定）。

---

## 5. 限制（如实，按契约与最终代码核对）

1. **远端必须已有 pack 才触发**：对**没有 pack 的远端**首次 push 只写 loose（`packed=0`）。要让远端回到「单 pack」形态，必须先显式 `vcs pack --prune` 或 `vcs gc --pack`（远端仓内执行）。P136 **刻意不自动建包**（§2.2），所以「push 之后远端始终有 pack」并不成立。
2. **全量内存重写**：折叠在内存里持有**旧 pack 全部 payload + 合并前全部 loose payload**，再序列化新包；无增量 append、无 delta、无流式、无 mmap。对象数上限：`CODE_VCS_PACK_MAX_OBJECTS`（1,048,576，[pack.h:69](../../src/code/code_vcs_pack.h)）与 `code_vcs_pack_verify_file` 的内存边界；超大仓库/超大 blob 下峰值内存与耗时都是 O(远端总对象字节数)。有新增对象时重写整包（`added==0` 时跳过重写，但旧包+loose 仍被全量校验/解码），**写放大 O(远端对象总量)**。
3. **无跨进程锁/无 CAS**：折叠与并发 push/fetch 之间没有锁。两个进程同时折叠同一远端：都读旧 pair → 各自写临时文件 → 各自 rename，**后 rename 者覆盖**，可能丢掉另一个进程刚折进去的对象分片（对象仍以 loose 或旧 pack 存在与否取决于交错，最坏是「新包的记录集比双方预期都小」）。与既有 ref 锁（只串行化 rename）同一级别，不是事务。
4. **折叠不回收不可达对象**：折叠集合是「旧 pack 记录 ∪ 远端全部 loose」，**不按可达性**。已经 loose 在远端的不可达对象会被折进 pack 继续保留；旧 pack 里的不可达记录也保留。回收是 `vcs repack`/`vcs gc --pack` 的职责（它们按可达性重建），P136 不混入。
5. **pack/idx 两个 rename 之间的窗口**：pack rename 成功后、idx rename 失败（或崩溃）会留下**不一致 pair**；引擎其他命令（fetch/clone/verify）会把它当「corrupt pack」报错，需要人工恢复（重新 `vcs pack` 或用临时目录重建后替换）。这是固定单文件名 + 两文件对的固有代价，P121 起一致，P136 未新增机制。
6. **失败不回滚**：折叠在对象复制与 ref/HEAD 写之后执行；失败时远端可能「ref 已更新 + loose 部分/全部保留」，push 返回 1 且不打印成功行。数据可读（loose 优先），重试大多收敛（§2.4），但「exit 1 的 push 已经改了远端 ref」这一点必须如实告知。
7. **坏远端 pack 从「忽略」升级为「报错」**：P132 的 push 遇坏 index 仍能成功（`has_object` 当 not found，重复写 loose）；P136 折叠前必须 verify 旧 pair，**坏 pack 直接让 push fail-closed**。这是有意的强化（否则无法安全重写），但确实是行为变化。
8. **写侧仍不做增量（no-op push 也有全量 loose 写删）**：P132 的 `copy_into(prefer_loose=true)` 未改——每次 push（包括 old==new 的重复 push）都先把本次**全部可达对象**（含远端 pack 里已有的）写成 loose，再整体折叠（实测重复 push `objects=6 packed=6`、pack 字节不变但 6 个 loose 写入后又删除）。写放大是 O(可达对象数 × push 次数)，而不是 O(增量)；真正的增量优化（跳过远端 pack 已有对象、只折叠新 loose）留 P137（§6 #5）。
9. **只支持单 pack 固定名**：`objects.pack` + `objects.pack.idx`（git 的多 pack 目录、multi-pack-index 不支持）；折叠后仍是单个 v3 包。
10. **平台/传输沿旧**：远端仍是**本地路径协议**（无 https/ssh/认证/协议协商）；Windows 实测、Linux 只编译；长路径（未用 `\\?\`）、UNC、非 ACP 字符限制沿 AGENTS §8。
11. **并发 ref 语义与可观测性沿旧**：折叠不改变「read-compare-write，不是 CAS」的性质（[remote.h:108](../../src/code/code_vcs_remote.h)），`--force-with-lease` 仍是读取后比较（P133）；没有折叠耗时/字节数输出（只有 `packed=P` 计数），大远端 push 的耗时增长未测量（需实测确认）。

---

## 6. P137 建议

1. **git index stat cache（最高价值/连续性）**：P135 §6 #5 已列「index 写侧 worker（DIRC v2 写/stat cache/add stage 收口）」；当前 `.code/index` 文本 L1、`read-tree/ls-files` 只读 DIRC，`add` 每次都重扫工作区。下一步：DIRC v2/v3 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。
2. **SHA-1 全链路**：当前对象库固定 SHA-256（[pack.h:52-54](../../src/code/code_vcs_pack.h) 明示与 git 差异）；与 git 的互操作靠 `import-git`/`export-git` 翻译（P126/P127）。P133 曾建议「sha1 全链路」，建议 P137 起评估：`--object-format=sha1` 仓库的**原生**读写（loose/pack 双格式），或至少 `sha1` 原生仓库的 clone/fetch/push 方案，避免每次互操作都全量翻译。
3. **submodule/gitlink**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 把仓库发现收口进 repo worker 后，这是边际成本最低的下一块。
4. **reflog expire**：`logs/HEAD`、`logs/refs/**` 只增不减；`gc` 不清理。建议 `vcs reflog expire [--expire <time>] [--all]` + `gc` 联动（对齐 git `reflog expire --expire=now --all`），同时给可达性 walk 的 reflog 根一个时间边界。
5. **push 增量折叠（P136 的直接后续）**：既然读侧已 loose→pack 透明，push 的 `copy_into` 可对「远端 pack 已有」的对象直接跳过（P132 的 prefer_loose 曾经的必要性已消失），折叠只处理新 loose；`packed=` 语义不变但写放大从 O(远端总对象) 降到 O(增量)。风险：需要确认「跳过 packed 对象后远端 odb 内容地址仍完整」（P132 的 copy 校验语义要保留）。
6. **远端锁 / 折叠 CAS**：给 `objects.pack` 重写加 `.lock`（与 ref 锁同款）或「锁文件 + 旧 pair hash 校验」的 compare-and-swap，避免并发 push 丢更新；同时把 `push` 的 read-compare-write 升级为锁内 CAS。
7. **网络传输与认证**：https/ssh（P118 起即是本地路径协议；131 §4 P1）；
8. **工程化**：`build.ps1`/`build_gen.ps1` 的重复源列表抽 `sources.ps1`；把 P120/P130/P135/P136 的旧/新差分固化为 `vcs_split_diff.ps1`；给 `code_vcs_pack_merge_repo` 加 guarded main 单测（`CODE_VCS_PACK_TEST`）；**消除 `cmd_pack` 与 `merge_repo` 的重复合并逻辑**（同一段「verify 旧包 → 读旧记录+loose → 写临时 pair → rename → 删 loose」目前两份实现，可抽 `code_vcs_pack_write_merged` 公共 helper，约 −100 行重复）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P136**（push 写侧并入远端 packed：检测 packed store → 合并旧 pack ∪ 远端 loose → 原子重写 v3 pack/idx → 清 loose；成功行追加 `packed=P`；无 pack 不创建；坏 pair fail-closed） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p136（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | [code_vcs_pack.h](../../src/code/code_vcs_pack.h) **189 → 213**（`code_vcs_pack_merge_repo` 声明 + P136 契约）、[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) **2,998 → 3,139**（free function；`cmd_pack` 不变）、[code_vcs_remote.h](../../src/code/code_vcs_remote.h) **141 → 162**（P136 契约/`missing behavior`）、[code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) **1,635 → 1,697**（`code_vcs_remote_update_pack` + 两处调用 + `packed=` 输出）、[code_vcs.cpp](../../src/code/code_vcs.cpp) **1,274 → 1,276** + [code_vcs.h](../../src/code/code_vcs.h) **376 → 394**（push help 2 行 + 契约注释）；六文件 **+268 行** |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P136 remote packed write`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/133-p136-remote-packed-write.md`（本文） |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | **`doc_links=ok files=138 links=3077`**（本文写出后实测，无 broken；Lead 集成后复跑） |
| build / build_gen | 实现轮自测 **0 warning**；文档轮独立构建 **40 源 exit 0 / 0 warning**（均未覆盖共享 exe）；官方共享位置 `<!-- LEAD: 回填 -->` |
| smoke | **617/617**（613 + 4，§4.3；Lead 已落盘断言，文档轮对最终构建补丁副本复跑实测；官方共享位置 `<!-- LEAD: 复跑 -->`） |
| 自测 | 实现轮 **47/47**；文档轮独立构建 + E: 临时仓库对拍 **7 项**（§4.2：折叠/重复 push/坏 idx/半 pair/重试收敛/无 pack 不创建/`--tags` 冲突/verify+clone）；v1/v2 旧包升级待实测 |
| roundtrip / oracle / action_diff | `<!-- LEAD: 回填 -->` |
| Linux 分支 | 只编译不运行（zig `x86_64-linux-musl`）；`<!-- LEAD: 回填 warning 数 -->` |
| 平台 / C++ 标准 | Windows 实测、Linux 只编译；C++11；Zig clang 构建（AGENTS §5） |

---

## 附录 A：P136 契约速查

| 面 | 契约 |
| --- | --- |
| 触发 | 远端 `.code/objects.pack` 或 `.code/objects.pack.idx` 任一存在即折叠；两者都无 → 不创建、`packed=0`；只有其一 → 损坏报错 |
| 折叠集合 | 旧 pack 全部记录 ∪ 合并前远端全部 loose（按 oid 去重，重复 loose 副本也删除） |
| 版本 | 旧 v1/v2 记录被重编码为 v3（writer 只写 v3）；oid/对象字节不变 |
| 安装 | 同目录临时文件 + rename：**pack 先、idx 后** |
| 清理 | 折叠后删除 loose 文件与空 fan 目录（非空/失败忽略）；`added==0` 时只删 loose、**不重写 pack**（字节不变） |
| 输出 | 单分支 `vcs_push=ok ... objects=<n> packed=<P>`；多 ref `vcs_push=ok ... refs=<N> objects=<M> packed=<P>`；`P`=折叠前远端 loose 文件数，无 pack=0 |
| 成功判定 | 折叠成功才打印成功行；`vcs_push=fail` 行不追加 `packed=` |
| 错误 | `vcs_error: remote pack update failed: <detail>` + exit 1；rename 前失败旧 pair 原样，可重试收敛 |
| 计数 | `packed`=折叠 loose 数（输出 P）、`objects`=新 pack 记录数、`removed`=删除 loose 数（正常 == packed；后两者不打印） |
| 冻结面 | `vcs help` **81 行**（79+2，push 段加法）、动作表、`CODE_ACTION_COUNT`、build 40 源、对象格式 VSPK/VSPI v1/v2/v3 |

## 附录 B：P132 → P136 写侧对照

| 面 | P132（P136 前） | P136（新） |
| --- | --- | --- |
| 远端对象写 | 只写 loose（`prefer_loose=true`，pack 里的对象也再写一份） | 先写 loose（不变），成功后折叠进 pack |
| 远端 `objects.pack`/`.idx` | **不写、不删、不重写**（P132 显式冻结） | **原子重写**（union 旧记录 + loose，v3） |
| 远端 loose | 单调累积 | 折叠后清空（含旧 packed 对象的重复副本） |
| 坏远端 pack/index | `has_object` 当 not found → push 重复写 loose 仍成功 | 折叠前 verify → **fail-closed 报错** + exit 1 |
| push 输出 | `objects=N` | `objects=N packed=P`（行尾追加） |
| 读侧 | loose 优先 → pack 回退（P121/P132） | **不变**（折叠后远端仍可 fetch/clone/log/checkout） |
| 失败语义 | 对象复制失败即退出；ref 写各自原子 | 折叠失败在 ref 写后 → exit 1、不回滚、重试多数收敛 |
| 并发 | 无锁（ref 锁只串行化 rename） | 不变（折叠重写同样无锁） |
| 对象生命周期 | 折叠只由 `pack`/`repack`/`gc --pack` 触发 | push 也会折叠（但**只折叠已有 pack**，不建包、不回收不可达） |
