# 120 P123：`vcs repack` / VSPK v2 zlib stored-block 压缩（可达集合重建 pack）

> **轮次**：P123 = [119 §6 #1](119-p122-remote-refspec-gc-pack.md) + [118 §6 #1](118-p121-pack-verify.md) 的落地：
> 给自研容器 `VSPK` 升到 **version 2**——每条记录的 payload 外包一层**每对象一个 zlib stored-block 帧**
> （`78 01` + deflate stored block + adler32，不做真实压缩，体积略增），并新增 **`vcs repack [--dry-run]`**
> 做**重建式打包**：以 P119 的可达闭包为新容器内容 → 写新 v2 pack/idx → 原子替换 → 丢弃旧 pack 中不可达记录
> （`dropped=`）→ 删除已打包的可达 loose 副本；`gc --pack` 从 P122 的「可达清理 + **追加式**打包」
> 改为同一套「可达集合 → **重建** v2 pack」语义（输出行文本不变）。仍然**不实现**真实 deflate/inflate、
> delta、多 pack、packed-refs、reflog expire、git `.pack`/`.idx` 互读与网络传输。
> **任务**：P122 结束时 24 个 vcs 文件 **13,595 行**（`code_vcs_pack.cpp/h` **1,613/124**、
> `code_vcs_gc.cpp/h` **496/58**、`code_vcs.cpp` **1,330**、`code_vcs.h` **238**），11 个 worker，
> **29 个业务子命令 + help**、`vcs help` **64 行**，smoke `Check` **579**，build/build_gen 源列表 **38**；
> VSPK **version=1**、payload 原样（P122 版 [code_vcs_pack.h](../../src/code/code_vcs_pack.h)）；
> `gc --pack` 只做「删不可达 loose → 把剩余 loose **追加**进累积 pack」
> （P122 版 [code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp) `--pack` 分支），
> 旧 packed 不可达对象永不清理（[119 §5 #10](119-p122-remote-refspec-gc-pack.md)）。
> **写域**：本文只新增 `doc/code-database/120-p123-repack-compression.md`；
> [capability.json](../../ai/code-package/validation/capability.json) 只在 `vcs-object-store` 的 note 末尾
> 追加 `; P123 repack/zlib stored-block`（条目数 35 不变）。
> `src/code/code_vcs*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P123 实现轮（repack-worker）与 Lead 改，
> 本文不越界、只读校准。
> **P123 契约（repack-worker 定稿设计，2026-12-01 06:2x；落盘后以其最终快照为准）**：
> (a) **VSPK v2**：pack 头字段不变（`"VSPK"` + u32le version=**2** + u32le count）；记录头**仍是 41B**
> `1B type(1..4) | 32B raw SHA-256 oid | u64le 原始 payload 长度 P`；payload 区是**每对象一个 zlib
> stored-block 帧**（无 per-record flag，靠 pack 头 version 区分 v1/v2）；文件尾 32B SHA-256 trailer 不变；
> **VSPI 索引布局与 version=1 完全不变**（version 字段仍写 1），v2 pack 复用同一索引格式。
> (b) **stored-block 帧**：`78 01`（CMF/FLG）→ 若干 deflate stored block（块头 1B：BFINAL 在 bit0、
> BTYPE=00 在 bit1-2，非末块 `0x00`、末块 `0x01`；LEN 2B 小端；NLEN 2B 小端 = `~LEN`；≤65535 字节原文；
> P>65535 分块，P=0 写一个 LEN=0 的末块）→ adler32(payload) 4B **大端**。帧长可精确推导：
> `stored = 6 + P + 5×blocks`，`blocks = P==0 ? 1 : ceil(P/65535)`；v2 记录大小 = `41 + stored`。
> (c) **子命令**：新增 `vcs repack [--dry-run]`；`vcs pack` 只写 v2（遇到旧 v1 pack 先解码再整体重写为 v2，
> 仍是累积语义）；`vcs unpack` 读 v1/v2；`vcs verify --pack` 接受 version∈{1,2}；`gc --pack` 改「可达集合 →
> 重写 v2 pack（只保留可达对象）→ 原子替换 → 删不可达旧记录/可达 loose」。
> (d) **输出**：`vcs_repack=ok objects=N dropped=M bytes=B`；dry-run
> `vcs_repack=ok objects=N dropped=M dry_run=1`（不写任何文件）；`vcs_pack=ok objects=N bytes=B path=…`、
> `vcs_unpack=ok objects=N`、`vcs_verify=ok objects=N source=pack`、
> `vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]` **文本全部不变**。
> (e) **dropped 口径**：重构前对象存储里存在、但不属于可达集合因而未写入新 pack 的**去重对象数**
> （旧 pack 不可达记录 + loose 不可达对象都计入；旧 pack 记录被真正移除，unreachable loose 文件保留给后续 gc）。
> (f) **工程**：不新增 worker / 不新增 `.cpp`；build/build_gen 源列表 **38 不变**；新增
> `Ccode_vcs_pack::cmd_repack`、`Ccode_vcs::cmd_repack`（dispatch+help）、
> `Ccode_vcs_gc::collect_reachable`（gc/repack 共用可达性）；常量
> `CODE_VCS_PACK_VERSION=2`、`CODE_VCS_PACK_VERSION_LEGACY=1`、`CODE_VCS_PACK_INDEX_VERSION=1`、
> `CODE_VCS_PACK_ZLIB_CMF=0x78`、`CODE_VCS_PACK_ZLIB_FLG=0x01`、`CODE_VCS_PACK_ZLIB_BLOCK_MAX=65535`、
> `CODE_VCS_PACK_ZLIB_ADLER=4`；业务子命令 **29 → 30**；`vcs help` **64 → 66 行**
> （repack 占 2 行 + gc --pack 说明改写；Lead 契约曾按 +1 预估，最终落盘为 +2，以落盘为准）；
> smoke **579 → 584**（+5，Lead 落盘）。
> **P123 实现快照（repack-worker 最终落盘，2026-12-01 06:24–06:32；06:37 只读复核）**：
> `code_vcs_pack.cpp/h` **1,613/124 → 2,119/158**（+506/+34）、`code_vcs_gc.cpp/h` **496/58 → 509/63**
> （+13/+5）、`code_vcs.cpp` **1,330 → 1,339**（+9，+1 分派 +5 薄委托/注释 +2 help）、
> `code_vcs.h` **238 → 256**（+18，P123 注释段）；其余 18 个 vcs 文件零改动；
> 24 文件合计 **13,595 → 14,180 行**（+585）；`vcs help` **64 → 66 行**
> （[code_vcs.cpp:162-231](../../src/code/code_vcs.cpp)）；业务子命令 **29 → 30**；无新 worker/`.cpp`；
> **smoke 584 与官方 build 由 Lead 集成后回填**（§4.1、§4.5）。
> **证据（P122 基线，2026-12-01 06:23 快照，只读实测）**：24 个 vcs 文件 **13,595 行** ——
> `code_vcs.cpp` **1,330**、`code_vcs.h` **238**、`code_vcs_odb.cpp/h` 1,312/137、`code_vcs_refs.cpp/h` 658/71、
> `code_vcs_index.cpp/h` 1,115/82、`code_vcs_tree.cpp/h` 747/101、`code_vcs_commit.cpp/h` 497/73、
> `code_vcs_merge.cpp/h` 2,578/163、`code_vcs_remote.cpp/h` 1,392/106、`code_vcs_gc.cpp/h` 496/58、
> `code_vcs_status.cpp/h` 347/76、`code_vcs_diff.cpp/h` 229/52、`code_vcs_pack.cpp/h` 1,613/124；
> `run()` 业务分派 **29**（P122 版 [code_vcs.cpp](../../src/code/code_vcs.cpp)）；`vcs help` **64 行**
> （P122 版 [code_vcs.cpp](../../src/code/code_vcs.cpp)）；smoke `Check` **579**（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)，
> 1,669 行）；build/build_gen 源列表 **38**；capability **35/35/0/0**；VSPK/VSPI 均为 version=1。
> **输出契约**：P106–P122 的全部 `vcs_*` stdout/stderr 行、退出码、对象 oid、`.code/` 既有文件字节
> **全部冻结**（`gc --pack` 行文本不变、语义按 §2.6 变更）；P123 只**追加** `vcs_repack=` 新行、
> help **+2 行（64 → 66）**、`run()` 加 1 条分派；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、
> 64 个壳类保持空壳。

---

## 0. 结论摘要

1. **stored-block 不是压缩，是"zlib 外壳"**：v2 每条记录的 payload 被包成合法 zlib 流
   （`78 01` + stored block + adler32），但数据仍是原样拷贝；体积**不降反升**（每对象 +11B 起，
   见 §2.2），收益是**格式通向真实 deflate/inflate 与 git zlib 读路径**，不是省空间。
2. **v2 记录头保持 41B，不存压缩长度**：帧长由原始长度 P **精确推导**
   （`stored = 6 + P + 5×blocks`），所以记录头仍只需 `type/oid/P`；v1/v2 只靠 pack 头 version 区分，
   没有 per-record flag，索引 `VSPI` **完全不变**（version 仍 1）。
3. **`vcs repack` 是重建式打包**：以 P119 可达闭包（refs/heads+tags+remotes、HEAD、全部 reflog old/new）
   为新容器内容重新写 v2 pack/idx → 两次 rename 原子替换 → 删已打包的可达 loose 副本；
   旧 pack 里**不可达记录被真正移除**（P121/P122 遗留的"packed 不可达对象永不清理"在本轮收敛）。
4. **`dropped` 是去重对象数，不是字节数**：旧 pack 不可达记录 + 不可达 loose 文件都计入、同一 oid 只算一次；
   unreachable loose **文件不删**（repack 不是 gc），留给后续 `gc`/`gc --pack` 清理。
5. **`gc --pack` 语义换成 repack，但输出行文本冻结**：`vcs_gc=ok reachable=N pruned=P packed=K`
   下，K 仍是「被写入容器的**可达 loose** 数（旧 pack 中已有对象重写不计入）」；
   内部从"追加 pack"改为"重建 reachable-only v2 pack"，`vcs_repack=ok` 被 stdout 重定向吞掉。
6. **packed-only 仓库现在也能 gc --pack**：P122 只在 `packed>0` 时调用 pack worker（旧 pack 不校验/不重写，
   [119 §5 #12](119-p122-remote-refspec-gc-pack.md)）；P123 只要**旧 pack 存在**就重建（不可达记录被清掉），
   这是本轮对旧行为的修复，也是 `gc --pack` 唯一的语义变更面。
7. **`vcs pack` 只写 v2、累积语义不变**：旧 v1 pack 必须先通过完整 verify，再把旧记录解码、逐对象重包成
   v2 帧整体重写；输出行 `vcs_pack=ok objects=N bytes=B path=…` 不变，`bytes` 因帧开销略增。
8. **v1 容器继续可读/可 verify**：读取路径按 pack 头 version 分支（v1 verbatim payload、v2 解帧）；
   `verify --pack` 接受 version 1 与 2；下一次 `pack`/`repack` 会把 v1 升级成 v2（写入只写 v2）。
9. **verify 新增 v2 帧校验**：除 P121 的 magic/count/idx 排序/offset/trailer/envelope SHA-256 外，
   逐对象校验 `78 01`、块头 BFINAL/BTYPE=00、LEN/NLEN 互补、分块数/帧长=公式、adler32、解压长度=P；
   任一不符 → `vcs_error: corrupt pack: <detail>` exit 1。
10. **repack dry-run 只读**：不建临时文件、不 rename、不删 loose，仍会（只读）校验旧 pack 与可达闭包，
    输出 `vcs_repack=ok objects=N dropped=M dry_run=1`（dry-run **不带** bytes 字段）。
11. **错误面最小**：新增 `vcs_error: no objects to repack`（无 pack 且无 loose）；旧 pack 损坏在写任何临时文件前
    `corrupt pack:` exit 1；两次 rename 之间失败沿用 P121 的"不回滚、下一次报 corrupt"。
12. **本轮不做**（P124+，见 §5/§6）：真实 deflate/inflate、delta、多 pack/multi-pack-index、packed-refs、
    `reflog expire`/年龄宽限、pack-aware remote transport、git `.pack`/`.idx` 互读、网络传输。

---

## 1. 背景

### 1.1 P122 之后：容器有了，但「不压缩 + 只追加不重建」

P121 给对象库加了自研容器 `VSPK`/`VSPI` 与 `pack`/`unpack`/`verify`，并让 odb 变成「loose 优先、pack 回退」；
P122 让 `gc --pack` 把可达 loose 交给 pack worker **追加**进累积容器。但两轮都**没有压缩**，也**没有重建**：

| 面 | P122 现状 | 证据 |
| --- | --- | --- |
| VSPK 版本 | version=1；记录 `41B 头 + payload 原样`，无压缩、无 delta | P122 版 [code_vcs_pack.h](../../src/code/code_vcs_pack.h) |
| VSPI 版本 | version=1；`12 + 40N` 字节，oid 升序，无 fan-out/CRC/trailer | P122 版 [code_vcs_pack.h](../../src/code/code_vcs_pack.h) |
| `pack` 选取 | 全部 loose + 既有 pack 对象；**不做可达筛选**；旧 pack 必须完整 verify 才并入 | P122 版 [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) `cmd_pack` |
| `gc --pack` | 删不可达 loose → 剩可达 loose **追加**进累积 pack → 删 loose；单行 `packed=K` | P122 版 [code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp) `--pack` 分支 |
| packed 不可达 | 旧 pack 记录原样保留，**永远删不掉**（P121 §5 #10 / P122 §5 #10） | [119 §5 #10](119-p122-remote-refspec-gc-pack.md) |
| packed-only 仓库 | `gc --pack` 在 `packed==0` 时**不校验/不重写**旧 pack（损坏也发现不了） | [119 §5 #12](119-p122-remote-refspec-gc-pack.md) |
| `verify --pack` | 结构校验（头/索引/偏移/记录/envelope SHA-256/trailer），不认压缩 | P122 版 [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) `verify_file` |
| 体积 | `size = 12 + Σ(41+P) + 32`，无压缩收益 | [118 §2.2](118-p121-pack-verify.md) |
| 门禁 | smoke **579**；build/build_gen **38 源**；capability **35/35/0/0** | [smoke.ps1](../../ai/code-package/validation/smoke.ps1)、[build.ps1:14-53](../../ai/code-package/validation/build.ps1) |

**结论**：P121/P122 之后「对象能进容器、容器能读能校验、gc 能把可达 loose 收敛进容器」已经成立，缺两块：

1. **存储编码**：payload 一直是明文。P121 §6 #1 已把「zlib stored-block 帧」列为最小一步：
   零依赖、40–60 行、格式合法、且为后续 inflate/deflate 与 git 读路径铺路（[118 §6 #1](118-p121-pack-verify.md)）。
2. **重建**：`pack`／`gc --pack` 都是"累积追加"，`objects.pack` 只会变大；旧 packed 不可达对象
   永远无法删除，`gc --pack` 的实际瘦身上限是"loose 数量"，不是"对象存储总量"
   （[119 §5 #18](119-p122-remote-refspec-gc-pack.md)）。真正的 `repack` 是 P123 §6 #1 的排程
   （[119 §6 #1](119-p122-remote-refspec-gc-pack.md)）。

### 1.2 git 对照面（P123 只取语义骨架，不实现格式/协议）

| git 面 | git 语义 | P123 落地 | 差异（§5） |
| --- | --- | --- | --- |
| loose 对象编码 | zlib deflate（RFC1950 流，默认 fixed/dynamic Huffman） | payload 套 **zlib stored-block** 流（`78 01`，不压缩） | 只写 stored，读不懂 fixed/dynamic；不压缩 |
| `git repack -ad` | 以可达闭包重建 pack，删除冗余 pack/不可达对象 | 可达闭包 → 新 v2 单 pack → 原子替换 → 删不可达旧记录 | 单 pack；无 delta；不删 unreachable loose |
| `git gc` | prune + repack + reflog expire + packed-refs + commit-graph | `gc --pack` = 可达清理 + **重建** v2 pack | 无 reflog expire/宽限、无 packed-refs/commit-graph |
| `git verify-pack` | 校验 pack/idx 结构与逐对象 CRC/SHA | `verify --pack` 校验头/索引/帧/adler32/envelope SHA-256/trailer | 无 CRC32、无 delta 链 |
| `git count-objects -v` | 统计 loose/pack 数量与体积 | 不做（`packed=K` 只是本次打包的可达 loose 数） | 见 §6 #5 |
| pack 命名 | `objects/pack/pack-<sha>.{pack,idx}`，可多 pack | 固定单文件 `.code/objects.pack` + `.idx` | 无多 pack/multi-pack-index |

### 1.3 为什么 P123 选「stored-block 帧 + 重建式 repack」

1. **stored-block 是零依赖、可验证的最小 zlib 兼容层**：`78 01 + stored block + adler32` 的写出规则
   在本仓库已有调研与实测记录（[ai/kb/29-git-internals-kb.md §1.9](../../ai/kb/29-git-internals-kb.md)、
   [ai/kb/git-research/04-minimal-impl.md §3.2](../../ai/kb/git-research/04-minimal-impl.md)），
   用 ~40 行即可写出合法 zlib 流；本轮不引第三方库，也不做真正压缩，风险可控。
2. **重建必须复用 P119 可达遍历**：`gc` 已有完整的根集定义（refs/heads+tags+remotes、HEAD、全部 reflog）
   和 walk（commit→tree+parents、tree→entries、tag→target、blob 叶，[code_vcs_gc.cpp:93-216](../../src/code/code_vcs_gc.cpp)）。
   repack 只是把同一闭包换成"新容器内容 + dropped 统计"，不需要新语义。
3. **P122 的 `gc --pack` 是最小改动点**：它已经持有 reachable map 与 prune 计数器，
   把「剩余 loose 交给 append 式 `cmd_pack --prune`」换成「reachable 交给 repack 内核」即可；
   输出行保持冻结，旧 smoke 只有 1 条 `vcs gc pack` 需要改断言细节（§4.3）。
4. **继续避开网络/协议/delta**：它们是独立的大块（协议、inflate、delta 链），
   与"容器自己先闭环"正交；P123 的 repack 做完后，`gc` 才真正有"收敛存储"的能力。

### 1.4 本轮范围与非目标

**范围**：VSPK v2（stored-block 帧）+ v1 兼容读取、`vcs repack [--dry-run]`、
`gc --pack` 重建语义、`pack` 写 v2（旧 v1 升级）、`verify --pack` 帧校验、
help 1 行、dispatch 1 条、capability note、本文档。

**非目标**：真实 deflate/inflate（fixed/dynamic Huffman）、delta 对象/链、多 pack/multi-pack-index、
packed-refs、reflog expire/年龄宽限、`gc --auto`/`count-objects`、pack-aware remote transport、
git `.pack`/`.idx` 读写、网络协议/认证、`--force`、submodule。

---

## 2. 设计

### 2.1 文件布局与类图（P123 实现面；行数快照以落盘为准）

**不新增文件、不新增 worker、不新增 `.cpp`**；P123 扩 pack/gc 两个 worker 与命令层 help/注释：

| 组件 | P122 基线 | P123 快照（2026-12-01 06:27 只读核对） |
| --- | --- | --- |
| `Ccode_vcs_pack`（[code_vcs_pack.h](../../src/code/code_vcs_pack.h)） | `pack/unpack/verify` + v1 格式，124 行 | **158 行**：格式常量 v2/legacy/index/zlib、stored-block 帧 encode/decode、`cmd_repack`；`pack` 写 v2 且升级旧 v1；`unpack`/`verify` 兼容 v1/v2 |
| `Ccode_vcs_pack` 实现（[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp)） | 1,613 行 | **2,119 行**（+506）：帧 helper、版本化记录读写、`read_pack_objects`、repack 内核、v1→v2 重写、缺目录/半对容器的守卫 |
| `Ccode_vcs_gc`（[code_vcs_gc.h](../../src/code/code_vcs_gc.h)） | `cmd_gc [--dry-run] [--pack]`，58 行 | **63 行**（+5）：`collect_reachable` 公开、P123 注释 |
| `Ccode_vcs_gc` 实现（[code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp)） | 496 行 | **509 行**（+13）：抽出 `collect_reachable`、`--pack` 改调 `repack_quiet` |
| `Ccode_vcs`（[code_vcs.cpp](../../src/code/code_vcs.cpp)） | 29 分派 + 64 行 help，1,330 行 | **1,339 行**（+9）：分派 +1（`repack`，[:150](../../src/code/code_vcs.cpp)）、`cmd_repack` 薄委托（[:1321-1324](../../src/code/code_vcs.cpp)）、help **64 → 66 行**（[:162-231](../../src/code/code_vcs.cpp)） |
| `Ccode_vcs` 头注释（[code_vcs.h](../../src/code/code_vcs.h)） | 238 行 | **256 行**（+18）：P123 注释段（VSPK v2/repack 语义）+ Not implemented 改写 |
| `code_vcs_odb`（[code_vcs_odb.cpp](../../src/code/code_vcs_odb.cpp)） | loose 优先、pack 回退（P121） | **零改动**：回退接口 `code_vcs_pack_read_object` 内部按 version 分支 |
| build/build_gen | 38 源 | **38 不变** |
| 其余 18 个 vcs 文件 | 9,736 行 | **零改动** |

```text
Ccode_vcs（命令层：run/help/30 个业务子命令/merge 引擎）
  ├─ Ccode_vcs_odb    odb      对象字节/oid/文件助手（读取：loose 优先 + pack 回退，P123 不变）
  ├─ Ccode_vcs_refs   refs     ref 路径/lock+rename/reflog
  ├─ Ccode_vcs_remote remote   fetch/push/clone（P123 零改动）
  ├─ Ccode_vcs_gc     gc       可达遍历 + loose prune（P123：collect_reachable 公开、--pack 转 repack）
  ├─ Ccode_vcs_pack   pack     VSPK v2 容器：pack/unpack/verify/repack（P123 核心）
  └─ …（index/tree/commit/merge/status/diff）
```

**数据流（repack）**：

```text
repack:
  refs/heads + refs/tags + refs/remotes + HEAD + 全部 reflog old/new
      │   Ccode_vcs_gc::collect_reachable（P119 walk；经 odb 回退可读 v1/v2 packed 对象）
      ▼
  reachable map（oid → 1；缺失对象只 warn 不中断）
      ├─ 旧 pack 存在 → 先完整 verify（损坏 → corrupt pack exit 1，零写）
      ├─ 新 v2 pack = reachable 中的对象（按 oid 升序，逐对象 payload 包 stored-block 帧）
      ├─ dropped = (旧 pack 记录 oid ∪ loose 文件 oid) 去掉 reachable 后的去重对象数
      ├─ 写临时 objects.pack + objects.pack.idx（.code 同目录）→ rename pack → rename idx
      └─ 删已写进新容器的可达 loose 文件 + 空 fan 目录（unreachable loose 保留）
      ▼
  vcs_repack=ok objects=N dropped=M bytes=B[ dry_run=1]
```

**数据流（gc --pack，P123 重建语义）**：

```text
gc --pack:
  roots/walk（同 P119，reachable=N）
      ├─ prune 不可达 loose（pruned=P；--dry-run 只计数）
      ├─ packed = loose_objects - pruned（= 剩余可达 loose 数，P122 口径）
      ├─ !dry_run && (旧 pack 存在 || packed>0)：
      │      repack 内核（新 v2 pack = reachable；旧 packed 不可达记录被丢弃；
      │                  stdout 重定向到 null，vcs_repack=ok 不混入）
      │      → 原子替换 pack/idx → 删已打包 loose
      ▼
  vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]     （文本与 P122 完全相同）
```

### 2.2 VSPK v2 容器格式（逐字段）

**文件**：`<repo>/.code/objects.pack`（固定单文件；**不是** git 的 `objects/pack/pack-<sha>.pack`）。
**字节序**：所有多字节整数**显式 little-endian、逐字节写入**，不依赖主机字节序、无对齐/padding。
**version**：v2 新写；v1 只读兼容（§2.4）。**索引**：`objects.pack.idx` 的 `VSPI` 布局与 version 字段
**完全不变**（仍 version=1，§2.3）。

```text
objects.pack（VSPK version=2）
offset   size          字段
0        4B            magic = 0x56 0x53 0x50 0x4B（"VSPK"）              ← 与 v1 相同
4        u32le         version = 2                                      ← 唯一版本差异
8        u32le         count = N（记录数）
12       变长          记录 #0 … #(N-1)，连续存放，每条 41 + stored 字节：
           +0    1B       type：1=blob 2=tree 3=commit 4=tag（其它值 corrupt）
           +1    32B      oid：SHA-256 摘要的原始 32 字节
           +33   u64le    P：**原始 payload 长度**（未压缩长度，= 对象头 "<type> <size>\0" 的 size）
           +41   stored    zlib stored-block 帧（§2.3），长度由 P 精确推导：
                          stored = 6 + P + 5×blocks，blocks = P==0 ? 1 : ceil(P/65535)
文件尾    32B           trailer = SHA-256(文件前 size-32 的全部字节)      ← 与 v1 相同
                       = SHA-256("VSPK" 头 + 全部记录)
```

- **文件大小恒等式**：`size = 12 + Σ(41 + stored_i) + 32 = 12 + Σ(47 + P_i + 5×blocks_i) + 32`。
- **不存压缩方式/flag**：v1/v2 由 pack 头 version 区分；v2 的 payload 区**一律**是 stored-block 帧，
  因此记录头保持 41B、帧长可从 P 推导（也意味着 verify 无需额外长度字段）。
- **记录顺序**：v2 由 repack/pack 写出时按 **oid 原始 32 字节升序**；读取路径不依赖记录顺序
  （只有 `VSPI` 索引要求 oid 升序）。
- **去重**：同一 oid 只出现一次；内容寻址下同 oid 同内容。
- **与 v1 的体积差**：每对象 `47 + P + 5×blocks` 对 `41 + P`，即 **+`6 + 5×blocks` 字节**：
  - `P ≤ 65535`（含 P=0）→ blocks=1 → **+11B/对象**；
  - `P = 70000` → blocks=2 → +16B；`P = 131071` → blocks=2 仍 +16B；
  - 大对象相对开销趋近 0（每 65535 字节 +5B ≈ 0.0076%），但**任何对象都不会变小**
    （stored 不压缩：体积 = 原字节 + zlib 头 2 + 块头 5×blocks + adler32 4）。
- **为什么 payload 只包一层"合法但不压缩"的 zlib 流**：零依赖、可读可校验、格式上与 git loose 对象同源，
  下一轮把 stored 换成 fixed/dynamic Huffman（或嵌入 inflate）即可压缩，无需再改容器布局。
- **count 上限**：`CODE_VCS_PACK_MAX_OBJECTS`（1,048,576）沿用。

### 2.3 zlib stored-block 帧（逐字段）

**位置**：VSPK v2 每条记录 `+41` 起的 payload 区；**每个对象一个独立 zlib 流**（不是整包一个流）。
**用途**：把原始 payload 包成合法 RFC1950 zlib 流，但不压缩（deflate **stored block**，BTYPE=00）。

```text
zlib 流（每对象一个）
+0    2B     zlib 头 = 78 01
             CMF=0x78：CM=8（deflate）、CINFO=7（32K 窗口）
             FLG=0x01：FCHECK 使 (0x78<<8 | 0x01) = 0x7801 能被 31 整除；FDICT=0、FLEVEL=0
+2    变长   deflate stored block 序列，每块：
             1B  块头：bit0=BFINAL，bit1-2=BTYPE，bit3-7=0
                  非末块 0x00（BFINAL=0、BTYPE=00）
                  末块   0x01（BFINAL=1、BTYPE=00）
             u16le LEN   = 本块原始字节数（0 ≤ LEN ≤ 65535）
             u16le NLEN  = (~LEN) & 0xFFFF（LEN 的按位取反）
             LEN 字节    原样 payload 片段
末块后  4B    adler32(payload) = ((b << 16) | a)，大端（big-endian）写出
             a=1, b=0；逐字节：a=(a+byte)%65521；b=(b+a)%65521（mod 65521）
```

**分块规则**：

1. `blocks(P) = 1`（P==0）或 `ceil(P/65535)`（P>0）；`P = 65535` 恰好 1 块。
2. 每块 `LEN = min(65535, P - 已写字节)`；除最后一块外 `BFINAL=0`，最后一块 `BFINAL=1`；
   **有且只有最后一块** BFINAL=1。
3. `P == 0`：写一个 `BFINAL=1`、`LEN=0` 的末块（帧长 = 2 + 5 + 0 + 4 = 11B）。
4. 帧长恒等式：`stored = 2 + Σ(5 + LEN_i) + 4 = 6 + P + 5×blocks`。
5. 写出固定 `78 01`；读取/校验按 `78 01` 与 BFINAL/BTYPE=00 解析（BTYPE=01/10 即 fixed/dynamic
   Huffman → `corrupt pack`；本引擎不实现 inflate，§5 #3）。

**帧示例**（payload = `61 62 63`，P=3）：

```text
78 01                zlib 头
01                   block 头：BFINAL=1、BTYPE=00
03 00                LEN=3
FC FF                NLEN=~3=0xFFFC（小端 FC FF）
61 62 63             原样字节
02 4D 01 27          adler32("abc")=0x024D0127（大端）
→ 共 14B = 6 + 3 + 5
```

**多块示例**（P=70000，blocks=2，帧长 70016）：

```text
78 01
00  FF FF  00 00     block#0：非末块，LEN=65535，NLEN=0x0000
   <65535 字节数据>
01  71 11  8E EE     block#1：末块，LEN=4465（0x1171），NLEN=~4465=0xEE8E
   <4465 字节数据>
<adler32 4B 大端>
```

### 2.4 v1 兼容读取与写侧升级

1. **读 pack 头**：v2 容器头 `VSPK + version + count` 与 v1 相同，只是 version=2；
   读取/verify 接受 `version ∈ {1, 2}`（`CODE_VCS_PACK_VERSION_LEGACY=1`），其它值
   `unsupported pack version: <n>` → `corrupt pack: …` exit 1。
2. **记录读取分支**（`code_vcs_pack_read_object` / `lookup` / verify 共用同一记录解码函数）：
   - version=1：记录 = `41B 头 + P 字节 payload（verbatim）`，与 P121 完全一致；
   - version=2：记录 = `41B 头`，`+41` 起是 `stored(P)` 字节 stored-block 帧；解析帧 → payload，
     校验 `78 01`、块结构、LEN/NLEN、`ΣLEN == P`、adler32，再重建
     `"<type> <P>\0<payload>"`；帧解析失败 → 读失败（`read_object` 回退结束、旧 `object not found` 语义，
     不输出半截对象）。
3. **索引**：`VSPI` 只接受 **version=1**（v1/v2 pack 共用）；`offset` 仍指记录 type 字节的绝对偏移；
   `12 + 40×N` 文件大小约束、oid 升序、offset 落在记录区（`[12, size-32]`）全部沿用。
4. **写侧只写 v2**：
   - `vcs pack` 遇到旧 v1 pack：先按 P121 规则完整 verify（结构/envelope SHA-256/trailer），
     再把旧记录逐条**解码成 payload**、以 v2 帧重新编码，与新 loose 对象（oid 升序）一起写新 v2 容器
     （累积语义不变：旧对象全部保留）；旧 v1 容器在下一次 `pack` 时被升级为 v2（`bytes` 会因帧开销增加）。
   - `vcs repack` 只产出 v2 容器（新写）。
   - 不写"v1 记录 + v2 记录"混排的文件（version 字段全局决定记录布局）。
5. **loose 对象**：完全不受影响（仍是 raw `"<type> <size>\0<payload>"`）；压缩只发生在容器内，
   对象 oid 仍是对 loose/envelope 字节的 SHA-256，**压缩不参与 oid 计算**。

### 2.5 `vcs repack [--dry-run]` 流程

1. **语法与守卫**：`repack [--dry-run]`（顺序不限；未知选项 → `vcs_error: unknown option: <opt>` +
   `vcs_error: usage: repack [--dry-run]`；多余位置参数 → 仅 usage；均 exit 1）。
   `find_repo()` 失败沿用旧错误 `not a repository (no .code directory from <cwd>)`。
   **`.code/objects` 目录缺失时按"零 loose"处理**（不报错、不单独报 `object store not found`）：
   只要旧 pack 存在就照常重建；`.code/objects` 与旧 pack 都不存在才走 #2 的 `no objects to repack`。
2. **空存储守卫**：**旧 pack 不存在且没有 loose 对象** → `vcs_error: no objects to repack` exit 1
   （不创建空容器）。
3. **旧 pack 校验（写前）**：`objects.pack`/`objects.pack.idx`：
   - 只有 idx 而 pack 缺失 → `vcs_error: corrupt pack: pack missing` exit 1；
   - 只有 pack 而 idx 缺失 → `vcs_error: corrupt pack: index missing` exit 1（沿用 P121 文本）；
   - 两个都存在 → 先跑**完整整包校验**（同一 verify 内核，含 v1/v2 分支），失败 →
     `vcs_error: corrupt pack: <detail>` exit 1。**此步在任何临时文件创建之前**，旧 pack/idx 字节不动。
4. **可达闭包**：`Ccode_vcs_gc::collect_reachable(reachable)`——根集与 walk 与 P119 `gc` **完全相同**
   （refs/heads + refs/tags + refs/remotes + HEAD + 全部 reflog old/new；commit→tree+parents、tree→entries、
   tag→target、blob 叶；缺失对象只 warn、不中断、不进入集合）。repack 与 `gc --pack` 共用本函数，
   保证两条命令的可达定义不会漂移。
5. **新容器内容**：`reachable` 中的对象——旧 pack 里的可达记录直接从旧容器解码
   （`read_pack_objects` 只解 `keep` 集合内的记录，**不会**为将被丢弃的记录解帧），
   reachable 的 loose 对象经 `odb` 读取（envelope → type/payload）；两者合成记录集后
   按 oid 原始 32 字节升序逐条写出：每对象 payload 包 stored-block 帧，写 v2 记录
   （§2.2/§2.3）；同时写临时 `objects.pack.idx`（`12 + 40N`，oid 升序）。
   `objects=N` = 新容器记录数 = 写出的可达对象数。
6. **`dropped` 口径**：重构前对象存储里的对象 oid 集合
   （旧 pack 记录 oid ∪ loose 文件 oid，**按 oid 去重**）减去 `reachable` 后的大小。
   - 旧 pack 中的不可达记录被**真正移除**（新容器不再包含它们）；
   - 不可达 loose **文件保留**（repack 不是 gc；留给后续 `gc`/`gc --pack` 删除），但计入 dropped；
   - 同一 oid 同时出现在旧 pack 与 loose 时只算 1（dropped 是对象数，不是文件数/字节数）。
7. **原子替换（沿用 P121 kernel）**：临时 pack 写完后对文件求 SHA-256 得 trailer 再追加 →
   临时 idx → fsync → **先 rename pack、再 rename idx**（`code_vcs_rename_replace`）。
   - 两次 rename 之间失败：只删临时 idx、命令 exit 1，**不回滚已换新的 pack**（pack/idx 不再成对，
     下一次 pack/unpack/verify/repack 报 `corrupt pack`，§5 #7）。
   - rename 前失败：清理两个临时文件，旧容器不动。
8. **loose 清理**：替换成功后，删除**已写入新容器的可达 loose 副本**（`<repo>/.code/objects/<2>/<62>`）
   与现在为空的 fan 目录；失败 → `vcs_error: can not remove loose object: <path>` exit 1
   （容器已生效，loose 未删是安全中间态，重跑 repack 幂等补齐）。**unreachable loose 不删**。
9. **`--dry-run`**：只读——可达 walk + 旧 pack 校验（只读），**不建临时文件、不 rename、不删 loose**；
   输出 `vcs_repack=ok objects=N dropped=M dry_run=1`（**不带 bytes**，因为不真正写容器）。
   dry-run 的 `objects/dropped` 是基于当前存储的投影；"dry-run 报 ok"不等于真跑一定成功
   （磁盘满、rename 失败等仍需实测，§5 #12）。
10. **边界**：旧 pack 存在但可达集为空 → 仍写出 `count=0` 的空 v2 容器（12B 头 + 32B trailer = **44B**；
    idx 12B），`vcs_repack=ok objects=0 dropped=<全部旧存储去重对象数> bytes=44`；仓库仍可 `verify --pack`。
    只有 loose、没有旧 pack 时允许 repack（等价"从 loose 建 v2 容器"：objects=可达 loose 数、
    dropped=不可达去重对象数；实跑后可达 loose 副本被删、不可达 loose 文件保留给后续 gc；
    dry-run 不删）。只有"无旧 pack **且**无 loose"才报 `no objects to repack` exit 1。

### 2.6 `gc --pack` 语义变更联动

`gc` 的 walk/prune/普通输出完全沿用 P119；P123 只改 `--pack` 分支的**后半段**：

| 阶段 | P122（追加式） | P123（重建式） |
| --- | --- | --- |
| 可达遍历 | P119 walk，`reachable=N` | **相同**（复用 `collect_reachable`） |
| 删不可达 loose | `prune`，`pruned=P`（dry-run 也计数） | **相同** |
| `packed` 计数 | `loose_objects - pruned` | **相同**（= 剩余可达 loose 数） |
| 容器写入 | 剩余 loose 调 `cmd_pack --prune` **追加**进累积 pack | 以 `reachable` 调 **repack 内核**：新 v2 pack **只含可达对象**（旧 packed 不可达记录被丢弃），再原子替换 |
| 旧 packed 不可达 | **永远保留**（P121 §5 #10 未修复） | **被真正移除**（`dropped` 内部统计，gc 行不显示） |
| packed-only 仓库 | `packed==0` 时不校验/不重写（发现不了损坏） | 旧 pack 存在即重建（先完整 verify；损坏 → `corrupt pack` exit 1） |
| stdout | `vcs_pack=ok …` 重定向到 null 设备 | `vcs_repack=ok …` 同样重定向到 null 设备 |
| 摘要行 | `vcs_gc=ok reachable=N pruned=P packed=K` | **文本不变**：`K` = 被写入新容器的**可达 loose** 数（旧 pack 中已有对象重写不计入）；`dropped` 不出现在 gc 行 |

1. **触发条件**：`!dry_run && (旧 objects.pack 存在 || packed > 0)` → 重建;两者都不成立（空仓库/纯空存储）
   → 不写容器，输出 `packed=0`（P119/P122 空仓库语义不变）。
2. **`--pack --dry-run`**：不删、不建临时文件、不重定向；报 projected 的 `pruned`/`packed`，
   行尾 ` dry_run=1`（与 P122 文本一致；投影不含 dropped）。普通 `gc --dry-run` 仍固定 `pruned=0`。
3. **失败面**：旧 pack 损坏（rebuild 前 verify）→ `corrupt pack: <detail>` exit 1；
   不可达 loose 已删（P119 prune 先执行）是既有行为，无回滚；rebuild 的两次 rename 窗口同 §2.5 #7。
4. **语义变更的兼容性**：输出行文本与字段名不变，但 `gc --pack` 在 packed-only 仓库上现在会
   **重写容器**（P122 不会）；依赖 P122 "packed=0 不写" 的脚本需知悉（§5 #13）。
   `vcs_gc=ok … packed=K` 的 K 仍是 loose 口径，**不是**容器总对象数——容器总数用 `verify --pack` 的
   `objects=` 或直接看 pack 头 count。

### 2.7 `vcs pack` / `unpack` / odb 读取路径

1. **`vcs pack [--prune]`**：输出行不变 `vcs_pack=ok objects=N bytes=B path=<repo>/.code/objects.pack`；
   - 枚举全部 loose（P121 规则）+ 既有合法 pack（v1/v2，先完整 verify）；
   - 既有记录**解码后按 v2 重编码**（v1 → v2 升级；v2 记录同样解码重编码，保证输出容器全局 v2）；
   - 新 loose 对象（与旧记录同 oid 跳过）按 oid 升序追加；`objects = 旧记录数 + 新对象数`；
   - `bytes = 新 pack 文件字节`（含 12B 头 + 32B trailer；因帧开销比 P121 的 v1 同内容容器略大）；
   - `--prune` 仍删除全部被枚举 loose 副本与空 fan 目录；
   - **不做可达筛选**（`pack` 不是 gc；不可达对象也会被写进容器，直到 `repack`/`gc --pack` 清理）。
2. **`vcs unpack [--prune]`**：输出行不变 `vcs_unpack=ok objects=N`；逐条记录解码（v1 verbatim / v2 解帧）→
   重建 envelope → 写 loose（相同字节跳过/不同替换，P121 语义）；`--prune` 在全部写回后删 pack+idx。
3. **odb 读取回退**：[code_vcs_odb.cpp:814-822](../../src/code/code_vcs_odb.cpp) 的 `has_object` 与
   [:1047-1068](../../src/code/code_vcs_odb.cpp) 的 `read_object` **接口与顺序不变**（loose 优先、pack 回退）；
   `code_vcs_pack_read_object`/`code_vcs_pack_has_object` 内部按 pack 头 version 分支。
   因此 `cat-file`/`log`/`checkout`/`status`/`diff`/`rev-parse`/`gc` 在 v2 pack 上**零改动**。

### 2.8 `vcs verify --pack` 校验项

`verify --pack` 输出行不变 `vcs_verify=ok objects=N source=pack`；接受 version 1/2：

| # | 校验项 | v1 | v2 | 失败细节（`corrupt pack: <detail>`） |
| --- | --- | --- | --- | --- |
| 1 | pack/idx 成对存在；VSPK/VSPI magic；version ∈ {1,2} | ✓ | ✓ | `pack too small` / `invalid pack magic` / `unsupported pack version` |
| 2 | count ≤ 1,048,576；idx 文件大小恰 `12+40N`；oid 严格升序无重复 | ✓ | ✓ | `index size mismatch` / `index not sorted at: <oid>` |
| 3 | idx count == pack count；offset 落在 `[12, size-32]` | ✓ | ✓ | `index object count mismatch` / `record offset out of range` |
| 4 | offset 升序后布局连续：v1 步长 `41+P`，v2 步长 `41+stored(P)`，末条结束 == `size-32` | ✓ | ✓ | `record offset mismatch at:` / `record area size mismatch` |
| 5 | 记录 type ∈ 1..4；记录 oid == idx oid；`P ≤ 64 MiB`（`CODE_VCS_MAX_FILE`） | ✓ | ✓ | `object type invalid` / `object oid mismatch` / `object payload too large` |
| 6 | v2 帧：头字节恰为 `78 01`；块头 bit3-7=0、BTYPE=00、仅末块 BFINAL=1；**canonical 分块**（块数 == `blocks(P)`，前 blocks-1 块 LEN=65535、末块 LEN=余数，P=0 单块 LEN=0）；LEN/NLEN 互补；`ΣLEN == P`；帧长 == `stored(P)` | — | ✓ | `invalid zlib header` / `invalid zlib stored block header` / `invalid zlib stored block length` / `truncated zlib stored block[ data]` / `zlib stored frame size mismatch` |
| 7 | v2 帧尾 adler32 == `adler32(payload)`（4B 大端） | — | ✓ | `invalid zlib adler32 trailer` / `zlib adler32 mismatch` / `zlib payload length mismatch` |
| 8 | 重建 envelope `"<type> <P>\0<payload>"` 的 SHA-256 == 记录 oid | ✓ | ✓ | `object checksum mismatch` |
| 9 | 文件尾 trailer == SHA-256(文件前 `size-32` 字节) | ✓ | ✓ | `trailer checksum mismatch` |

- **帧长度可推导**是 v2 校验的关键：不需要记录里的"存储长度"字段；若实际帧字节数与
  `stored(P)` 不符（多/少字节、截断、尾部多余），直接按布局错/帧长错报坏。
- **BTYPE != 00**（真实 deflate/fixed/dynamic）→ `corrupt pack`（本引擎不内嵌 inflate，§5 #3）。
- v1 容器的校验项与 P121 **逐项相同**（帧相关 #6/#7 不适用）。
- 所有错误走 `vcs_error: corrupt pack: <detail>` exit 1；v2 帧错误在 verify 内按
  `record at <oid>: <err>` 包装（实际 `<err>` 例如 `invalid zlib header`、
  `invalid zlib stored block header`、`invalid zlib stored block length`、
  `truncated zlib stored block data`、`zlib stored frame size mismatch`、
  `invalid zlib adler32 trailer`、`zlib adler32 mismatch`、`zlib payload length mismatch`；
  本表不逐字冻结细节文本）。

### 2.9 输出契约（旧行 / 新行 / 错误 / 退出码）

| 命令 | P122 旧行 | P123 行 | 说明 |
| --- | --- | --- | --- |
| `pack [--prune]` | `vcs_pack=ok objects=N bytes=B path=<path>` | **逐字节同格式** | 内容改 v2；`bytes` 略增；旧 v1 容器升级 v2 |
| `unpack [--prune]` | `vcs_unpack=ok objects=N` | **逐字节不变** | 读 v1/v2 |
| `verify [--pack]` | `vcs_verify=ok objects=N source=pack` | **逐字节不变** | 新增 v2 帧校验，v1 仍可 |
| `repack` | — | `vcs_repack=ok objects=N dropped=M bytes=B` | 新行；`objects`=新容器记录数、`dropped`=去重不可达对象数、`bytes`=新 pack 字节 |
| `repack --dry-run` | — | `vcs_repack=ok objects=N dropped=M dry_run=1` | 不写任何文件；**无 bytes 字段** |
| `gc` | `vcs_gc=ok reachable=N pruned=P` | **逐字节不变** | 内部走 collect_reachable，输出不变 |
| `gc --dry-run` | `vcs_gc=ok reachable=N pruned=0 dry_run=1` | **逐字节不变** | P119 契约保留 |
| `gc --pack` | `vcs_gc=ok reachable=N pruned=P packed=K` | **文本不变，语义变**（§2.6） | pack 重建（reachable-only）；`vcs_repack` 行被吞 |
| `gc --pack --dry-run` | `vcs_gc=ok reachable=N pruned=P packed=K dry_run=1` | **文本不变** | projected；不重建 |

**新增/关键错误行**（全部 `vcs_error: ` 前缀 + exit 1；未列出的旧文本不变）：

| 文本 | 场景 | 阶段 |
| --- | --- | --- |
| `no objects to repack` | `vcs repack`：旧 pack 不存在且无 loose | 零写 |
| `corrupt pack: <detail>` | repack/pack/gc --pack/verify 的旧容器损坏（含 v2 帧/adler32/长度错） | repack 在写临时文件前；verify 只读 |
| `unknown option: <opt>` + `usage: repack [--dry-run]` | repack 选项解析 | 零写 |
| `can not remove loose object: <path>` | repack 成功替换后删除可达 loose 副本失败 | 容器已生效，部分 loose 未删（可重跑） |
| `can not rename temporary pack to: <path>` / `can not rename temporary pack index to: <path>` | 两次 rename 之一失败 | 旧容器可能已被替换/不再成对（无回滚） |
| `corrupt pack: pack missing` / `corrupt pack: index missing` | repack/pack/gc --pack：旧容器只有一半（idx-only / pack-only） | 写临时文件前零写 |
| `not a repository (no .code directory from <cwd>)` | 旧守卫文本（`find_repo` 失败） | 零写 |

- **退出码**：全部 0/1，无"结果值当状态码"（AGENTS §2.6）。
- **旧行冻结范围**：P106–P122 的 29 个命令 stdout/stderr、退出码、对象 oid、`.code/` 既有文件字节；
  P123 只有 **help 文本改写（64 → 66 行）**（§2.10）与 `gc --pack` 内部语义变化，结果行文本全部不变；
  新命令 `repack` 只追加新行。

### 2.10 分派、help、常量与行数预算

| 面 | P122 | P123 |
| --- | --- | --- |
| `run()` 业务分派 | 29（[code_vcs.cpp:121-150](../../src/code/code_vcs.cpp)） | **30**（+`repack`：[:150](../../src/code/code_vcs.cpp)） |
| 命令层 | `cmd_pack/cmd_unpack/cmd_verify/cmd_gc` 薄委托 | +`cmd_repack` 薄委托（`this->pack.cmd_repack(args, *this)`，[:1321-1324](../../src/code/code_vcs.cpp)） |
| `vcs help` | 64 行 printf | **66 行**（+2）：repack 占 2 行（[:227-228](../../src/code/code_vcs.cpp)）；gc --pack/pack/verify 三行说明被改写 |
| 动作表 | `vcs` = `BIT20`、`CODE_ACTION_COUNT`=21 | **零改动** |
| worker 值成员 | 11 | **11**（pack/gc 无新增成员；可达集合作为参数传递） |
| build 源列表 | 38 | **38**（无新 `.cpp`） |
| 新增常量 | — | `CODE_VCS_PACK_VERSION=2`、`CODE_VCS_PACK_VERSION_LEGACY=1`、`CODE_VCS_PACK_INDEX_VERSION=1`、`CODE_VCS_PACK_ZLIB_CMF=0x78`、`CODE_VCS_PACK_ZLIB_FLG=0x01`、`CODE_VCS_PACK_ZLIB_BLOCK_MAX=65535`、`CODE_VCS_PACK_ZLIB_ADLER=4` |
| smoke `Check` | 579 | **584**（+5，§4.2，Lead 落盘） |

**`vcs help` 实际改写/新增行（64 → 66）**：

```text
  gc --pack [--dry-run]   prune unreachable loose objects, then rebuild .code/objects.pack with the
                          reachable objects only (v2 records) and remove the packed loose copies
  pack [--prune]          write every loose object into .code/objects.pack + objects.pack.idx (v2)
  ...
  verify [--pack]         verify loose object ids (default) or the pack header/index/records/adler32/trailer
  repack [--dry-run]      rebuild .code/objects.pack with only the reachable objects (v2) and remove
                          the unreachable pack records and the packed loose copies; --dry-run only reports
```

> 上表为**落盘代码的实际文本**（[code_vcs.cpp:220-228](../../src/code/code_vcs.cpp)，06:27 只读核对）。
> 契约曾按 "help +1 行（65）" 预估，实际 repack 占 2 行 → **66 行**，以落盘为准。
> 行数快照不是契约：`code_vcs_pack.*`/`code_vcs_gc.*`/`code_vcs.cpp`/`code_vcs.h` 的
> P123 行数见 §2.1/§7，`run()` 分派/help 行/输出行才是契约。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**输出
> （`<...>` 为字段占位）。示例用**独立临时仓库**（`%TEMP%`）演示，不影响共享产物。
> `<!-- LEAD: 以下 vcs_* 行为实现契约；官方 smoke 实测样例由 Lead 回填 -->`

### 3.1 准备：一次提交 + 一个不可达对象

```bash
$ vcs init .
$ echo hello > a.txt
$ vcs add a.txt
$ vcs commit -m first
$ vcs hash-object -w orphan.txt          # 写一个不可达 blob（用于 dropped 验证）
$ vcs pack --prune
vcs_pack=ok objects=4 bytes=<B_v2> path=E:\tmp\r1\.code\objects.pack
$ vcs verify --pack
vcs_verify=ok objects=4 source=pack
```

- `objects=4` = blob(a.txt) + tree + commit + orphan blob（`pack` **不做可达筛选**，不可达对象也进容器）。
- `bytes` 是 v2 容器字节；与 P121 同内容的 v1 容器相比每对象 +11B（本场景 +44B 左右，取决于 payload 大小）。

### 3.2 `vcs pack`：写 v2 + 读取回退 + v1 升级

```bash
$ vcs cat-file -t <HEAD>                  # loose 已被 --prune 删除，走 pack 回退（v2 解帧）
vcs_type=commit
$ vcs unpack --prune
vcs_unpack=ok objects=4                   # v2 帧解码回 loose；--prune 删 pack+idx
$ vcs pack                                 # 重新写 v2（旧容器是 v2 时同样解码重编码）
vcs_pack=ok objects=4 bytes=<B_v2> path=E:\tmp\r1\.code\objects.pack
```

- 若旧容器是 P121 的 **v1**（payload verbatim），本次 `pack` 会先完整 verify、再把旧记录升级成 v2 帧；
  输出行不变，`bytes` 因每对象 +11B 起而略增（§2.4 #4）。

### 3.3 多块 payload（P > 65535；另起仓库 B）

```bash
$ vcs init r2                              # 仓库 B
$ vcs hash-object -w big.txt               # big.txt 70000 字节 → blob P=70000，blocks=2
$ vcs pack --prune
vcs_pack=ok objects=1 bytes=<B_v2> path=E:\tmp\r2\.code\objects.pack
$ vcs verify --pack
vcs_verify=ok objects=1 source=pack
$ vcs cat-file -p <big-blob-oid>
...（70000 字节原样输出）
```

- 该对象 v2 记录 = `47 + 70000 + 5×2 = 70057` 字节（v1 为 70041，+16B）；帧长 = 70016（§2.3 示例）。

### 3.4 `vcs repack`：丢弃不可达、清理已打包 loose（接 §3.1 的仓库 A，未做 §3.3）

```bash
$ vcs repack
vcs_repack=ok objects=3 dropped=1 bytes=<B_v2'>    # orphan 不在可达集合 → dropped=1，新容器只剩 3 个对象
$ vcs verify --pack
vcs_verify=ok objects=3 source=pack
$ vcs cat-file -t <HEAD>
vcs_type=commit
```

- `objects=3`（blob/tree/commit）、`dropped=1`（orphan：旧 pack 记录被移除；其 loose 副本若存在也计入同一 oid，
  但 **unreachable loose 文件不删**）。`bytes` 是新容器字节。
- 旧 pack 中"不可达但曾被 gc --pack 保留"的记录在 repack 后被真正清掉（P121 §5 #10 收敛）。

### 3.5 `vcs repack --dry-run`：只报投影（仓库 A，§3.4 之前）

```bash
$ vcs repack --dry-run
vcs_repack=ok objects=3 dropped=1 dry_run=1        # 不写文件、不删 loose；无 bytes 字段
$ vcs verify --pack                                 # 容器仍是上一次的状态（objects=4，含 orphan）
vcs_verify=ok objects=4 source=pack
```

- dry-run 仍会（只读）校验旧 pack：旧容器损坏时 `corrupt pack: <detail>` exit 1，且零写。

### 3.6 `gc --pack`：重建式（输出行不变；另起仓库 C）

```bash
$ vcs init r3                              # 仓库 C
$ echo hello > a.txt
$ vcs add a.txt
$ vcs commit -m first
$ vcs hash-object -w orphan.txt            # 容器里会留下一个不可达记录
$ vcs pack                                 # 不加 --prune：4 条记录进 pack，loose 仍在
vcs_pack=ok objects=4 bytes=<B3> path=E:\tmp\r3\.code\objects.pack
$ vcs gc --pack
vcs_gc=ok reachable=3 pruned=1 packed=3    # pruned=1 删孤儿 loose；packed=3 是写入新容器的可达 loose 数
$ vcs verify --pack
vcs_verify=ok objects=3 source=pack        # 旧 packed 不可达记录已被重建清掉
```

- 与 P122 的差别：P122 的 `objects.pack` 会保留旧不可达记录（`objects` 只增不减）；P123 重建后
  `objects=3` = 可达闭包大小。`vcs_repack=ok …` 行被 stdout 重定向吞掉，gc 只输出一行。
- packed-only 仓库（无 loose）：`vcs gc --pack` → `vcs_gc=ok reachable=N pruned=0 packed=0`，
  但容器会被重建（旧 packed 不可达记录被清；旧容器损坏 → `corrupt pack:` exit 1）——P122 不会。
- 空仓库：`vcs gc --pack` → `vcs_gc=ok reachable=0 pruned=0 packed=0`（不创建容器）。

### 3.7 `gc --pack --dry-run` 与错误场景

```bash
$ vcs gc --pack --dry-run
vcs_gc=ok reachable=3 pruned=1 packed=3 dry_run=1   # 仓库 C 真跑前：projected（不写不删、不重建）

$ vcs repack
vcs_error: no objects to repack                     # 空仓库（无 pack 无 loose）exit 1

$ vcs repack --bogus
vcs_error: unknown option: --bogus
vcs_error: usage: repack [--dry-run]                # exit 1

# 旧容器损坏：在写任何临时文件前失败，旧文件字节不变
$ vcs repack
vcs_error: corrupt pack: trailer checksum mismatch  # exit 1

# v2 帧损坏（如把某对象 adler32 改一字节）→ verify 报坏
$ vcs verify --pack
vcs_error: corrupt pack: record at <oid>: zlib adler32 mismatch    # exit 1
```

- `vcs pack` 在旧容器损坏时同样 `corrupt pack:` exit 1（P121 行为不变）。
- v1 容器损坏的 v1 场景仍走 P121 校验项（`object checksum mismatch`/`trailer checksum mismatch`），
  但消息前缀仍是 `corrupt pack:`。

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

```text
<!-- LEAD: build.ps1 / build_gen.ps1 0 error / 0 warning，38 源（P123 无新 .cpp） -->
<!-- LEAD: smoke.ps1 pass=584 fail=0（579 旧断言零回归 + 5 条新断言，§4.2） -->
<!-- LEAD: 旧/新 exe 差分：既有命令序列差异=0；pack 行文本不变、repack 只追加新行；
      help 步 +2 行（66 行）、gc --pack 步语义变化在断言内（§4.3） -->
<!-- LEAD: action_diff 20/20/20、vcs_oracle.ps1 结果不变（无 git 则 skipped） -->
<!-- LEAD: capability 35/35/0/0；doc_links broken=0 -->
<!-- LEAD: POSIX 分支（-DWINDOWS_OS=0 -DLINUX_OS=1）单文件编译通过 -->
```

### 4.2 smoke：579 + 5 = 584（新断言设计）

P123 新增 5 条 `Check`（建议加在 P122 的 `$vcsRepo11`/`$vcsRepo13` 之后的新仓库块，
**旧 579 条逐字节不变**；标签按 Lead 给定）：

| `Check` 标签 | 场景 | 落盘断言（对照实际输出） |
| --- | --- | --- |
| `vcs repack` | 提交 + 不可达 blob → `pack`（含不可达）→ `repack` | exit 0、`vcs_repack=ok objects=[0-9]+ dropped=[1-9] bytes=[0-9]+`；随后 `verify --pack` ok |
| `vcs pack v2 verify` | `pack` 后 `verify --pack`（容器 version=2，帧结构通过） | exit 0、`vcs_verify=ok objects=[0-9]+ source=pack` |
| `vcs cat-file packed v2` | `pack --prune` 后 `cat-file -t <HEAD>`（v2 帧解码 + loose 回退） | exit 0、`vcs_type=commit` |
| `vcs repack dry-run` | `repack --dry-run`（容器不变） | exit 0、`vcs_repack=ok .* dropped=[0-9]+ dry_run=1`、无 `bytes=`；随后 `verify --pack` objects 数不变 |
| `vcs repack drops unreachable` | 旧 pack 含不可达记录（先 `pack` 后制造不可达）→ `repack` → `verify --pack` | `objects` 比 repack 前少、`dropped=[1-9]`、`vcs_verify=ok objects=<repack 后数> source=pack` |

```text
<!-- LEAD: 5 条断言文本/标签以 Lead 落盘 smoke.ps1 为准；旧 579 条零回归，合计 584 -->
<!-- LEAD: smoke 集成后 `code-cli: pass=584 fail=0` -->
```

> 说明：`gc --pack` 的旧断言 `vcs gc pack`（`packed=[1-9]`）与 `vcs gc pack readable` 在 P123 下**仍然成立**
> （文本不变；readable 仍读 v2 pack）。P123 不新增 `gc` 断言，重建语义用 `verify --pack` 的 objects 数断言
> 或列为手动用例。

### 4.3 旧/新差分（预期差异仅 repack 新行、help +1 行、gc --pack 内部语义）

- 旧 29 命令（`pack`/`unpack`/`verify`/`gc` 的不带新选项路径）输出/退出码/对象 oid 预期：
  - `pack` 输出行文本不变（`bytes` 因 v2 帧变大，属于字段值变化不是行格式变化）；
  - `unpack`/`verify`/`verify --pack` 行逐字节不变；
  - `gc`/`gc --dry-run` 逐字节不变；`gc --pack`/`gc --pack --dry-run` 文本不变，
    **断言值可能变化**：`packed=K` 语义不变（可达 loose 数），但 packed-only 仓库由"不写"变"重建"；
  - `vcs help` 步 **+2 行（64 → 66）**，gc --pack/pack/verify 说明改写（文本变化属用法说明，结果行冻结）。
- 重点覆盖：v1 fixture（手工构造 v1 pack）→ `verify --pack`/`cat-file`/`unpack`/`repack` 均可读；
  v1 → `pack` 升级 v2 后 `verify --pack` ok 且 `cat-file` 不变；>65535 payload 多块往返；
  v2 帧损坏矩阵（78 01/块头/LEN/NLEN/adler32/截断各改一处）→ `verify --pack` 只报 `corrupt pack` 不崩溃；
  repack 两次幂等（第二次 `dropped=0`、`objects` 不变）。

### 4.4 本文实测（文档轮 doc-worker47，2026-12-01 06:2x；只读）

- **P122 基线只读核对**：24 个 vcs 文件 **13,595 行**、`run()` 业务分派 29、`vcs help` 64 行、
  smoke `Check` 579、build/build_gen 源 38、capability 35/35/0/0、VSPK/VSPI version=1。
- **P123 实现快照只读复核（06:24–06:32 落盘，06:37 复核）**：`code_vcs_pack.cpp/h` 1,613/124 → **2,119/158**、
  `code_vcs_gc.cpp/h` 496/58 → **509/63**、`code_vcs.cpp` 1,330 → **1,339**、`code_vcs.h` 238 → **256**；
  24 文件 **14,180 行**（+585）；help **66 行**；业务分派 **30**；build 源 38 不变；
  VSPK `CODE_VCS_PACK_VERSION=2`、索引 `CODE_VCS_PACK_INDEX_VERSION=1`。
- **实现轮自测（repack-worker 报告，待 Lead 复核）**：38 TU build 0 warning；selftest **79/79**；
  旧 smoke **579/579**；v2 帧用 Python `zlib.decompress` **全部解压成功**且 oid 重算一致
  （证明写出的是合法 zlib 流）；自测在独立 exe/隔离副本中进行，未覆盖共享 `code_cli.exe`。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（items=35），
  `vcs-object-store` note 末尾为 `; P123 repack/zlib stored-block`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`。
- **doc_links（本文加入后）**：`doc_links=ok files=125 links=1825`（doc-worker47 实测，无 broken）。
- **未覆盖**：P123 的行为实跑（repack/v2 读写）在文档轮**未做**——实现由 repack-worker 落盘，
  文档轮只校准契约；官方 build/smoke 与共享 `code_cli.exe` 由 Lead 执行（§4.1、§4.5）。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**38 源**）；
2. `smoke.ps1` 5 条新断言落盘后的标签/断言文本与 `pass=584 fail=0`；
3. `vcs help` 实际行数（落盘 **66**，见 §2.10；契约曾估 65）与 repack/gc --pack 两行最终 printf 文本；
4. 旧/新 exe 差分（pack/unpack/verify/gc 零差异、repack +1 行、help **+2 行（64 → 66）**、
   gc --pack 语义变化是否触发旧断言改动）；
5. `action_diff`、`vcs_oracle`、POSIX 分支编译结果；
6. 实现轮自测记录（repack-worker 的隔离编译/v1 fixture/帧损坏矩阵/多块 payload 自测）；
7. capability_check.py 与 doc_links_check.py 最终输出；
8. repack-worker 最终快照与 §2.1/§7 数字的一致性（若落盘后继续改动，以最终代码回填）；
9. commit message（一行英文 ≤72 字符）与 tag `code-package-p123`（是否推送由 Lead 定）。

---

## 5. 限制（如实）

1. **stored-block 不做真实压缩，体积反而增加**：v2 每对象比 v1 多 `6 + 5×ceil(P/65535)` 字节
   （`P ≤ 65535` 时 +11B，P=0 也 +11B；每多一块再 +5B），大对象才趋近 0 开销。
   `bytes` 字段会比同内容 v1 容器大；本轮的收益是"格式合法 + 可校验 + 通向 inflate/deflate"，
   **不是**省空间。
2. **repack 是全量内存/全量 I/O（非流式）**：repack 先把**全部可达对象的 payload** 解码进内存
   （旧 pack 可达记录直接解帧、可达 loose 经 odb 读取），再逐对象编码写临时 pack；峰值约
   **可达对象 payload 总字节 + 单对象帧缓冲 + N×（oid/索引条目）**——不流式、也不按批释放。
   旧 pack 中**不可达记录不解帧**（不占 payload 内存，但整包 verify 仍要读一遍）。
   `pack` 同样持有旧记录 + 新 loose 的全部 payload。大仓库（数万对象/GB 级）需要先评估内存与
   `.code` 临时空间（单对象 ≤64 MiB、对象数 ≤1,048,576 的既有上限不变）。**需实测确认**具体峰值倍数。
3. **与 git pack 仍不互通**：stored-block 只是 zlib 流帧，git 能读"zlib 包着的 loose 对象"；
   但 VSPK 的记录头/单文件命名/SHA-256/索引布局与 git `.pack`/`.idx` 完全不同，且 git 的 pack
   默认用 fixed/dynamic Huffman + OFS/REF delta。本引擎不能读 git pack，git 也不能读 `.code` 容器；
   互通需要 P124 的 git pack 翻译层（§6 #2）。`ai/kb` 里"stored-zlib 可被 git 读"的实测是
   **loose 对象文件**场景，不能外推到 VSPK 容器。
4. **只读 BTYPE=00，无 inflate**：v2 verify/读取遇到 fixed/dynamic Huffman（BTYPE=01/10）一律按
   `corrupt pack` 处理；读不了 git 默认压缩流，也没有 zlib bomb 防护（因为没有解压输出膨胀，
   stored 的 LEN 上限 65535 天然有界，但仍应在引入 inflate 时补防护）。
5. **无 delta**：每个对象存全量 payload（包在 stored 帧里）；同一文件多版本历史仍线性增长。
6. **单 pack、无多 pack/multi-pack-index**：repack 仍重写唯一 `objects.pack`；不支持并行 pack、
   `.rev`/`.mtimes`/bitmap/commit-graph。
7. **两次 rename 窗口不回滚**（沿用 P121）：pack 已 rename、idx rename 失败时命令报错但不恢复旧 pack，
   留下 pack/idx 不成对（下一次 pack/unpack/verify/repack 报 `corrupt pack`）；人工恢复需
   删除 `objects.pack{,.idx}` 后从 loose 重建（或 `unpack` 旧 idx 可用时导出）。
8. **旧 pack 损坏时 repack/gc --pack 直接失败**：先 verify 再写，损坏 → `corrupt pack` exit 1，
   不做"尽力抢救可达对象"；需要先修复/`unpack`（若 idx 仍可读）或人工处理。
9. **`dropped` 是对象数不是字节数**：去重统计（旧 pack 记录 ∪ loose），不反映回收字节；
   unreachable loose 文件不删（留给 `gc`），所以 repack 之后 `dropped>0` 不代表磁盘已完全回收。
10. **repack 只删"已打包的可达 loose"**：不可达 loose 保留；想彻底清干净要再跑 `gc`/`gc --pack`。
11. **v1 兼容是只读旧容器**：写入只写 v2；v1 容器下一次 `pack`/`repack` 会被整体升级为 v2
    （v1 无压缩记录升级后每对象 +11B 起）。v1 的 verify 仍走 P121 校验项，但**不能**用 v2 帧校验
    去要求 v1 记录。
12. **`repack` dry-run 是投影**：不写临时文件、不做 SHA-256 重算；"dry-run 报 ok"不等于真跑必然成功
    （磁盘空间、rename 失败、清理失败等仍需实测，§2.5 #9）。
13. **`gc --pack` 的语义变更对旧脚本可见**：输出行文本不变，但 packed-only 仓库现在会 rebuild
    （P122 是 `packed==0` 不写）；`packed=K` 仍是 loose 口径而不是容器总数；`dropped` 不出现在 gc 行，
    需要对象数变化请用 `verify --pack` 前后对比或 `pack` 头 count。
14. **`gc --pack` 依赖 stdout 重定向**：靠 `_dup/_dup2`/`dup2` 把 repack 内核的 stdout 指向 null 设备；
    若重定向建立失败（极罕见），会多出一行 `vcs_repack=ok …`（gc 计数仍正确，
    [code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp) 的 `repack_quiet` 注释已声明同类风险）。
15. **可达集含 reflog、无 expire**：P119 根集包含所有 reflog old/new oid，P123 不实现 `reflog expire`；
    被 `reset`/`rebase` 丢弃的提交只要 reflog 还在就**一直可达**、一直留在新容器里——
    repack 的瘦身效果仍受 reflog 长度限制（P123 §6 #3）。同理无年龄宽限期。
16. **repack/pack 无并发锁**：与 P121 相同，无 `gc.lock`/pack lock；并发写对象/ref 时行为未定义
    （repack 以 walk 时的快照为准；期间新建的 loose 对象不在新容器里，但文件保留、不丢数据）。
17. **`dropped` 的边界语义**：旧 pack 存在但可达集为空时写 `count=0` 的空容器
    （pack 44B = 12B 头 + 32B trailer，idx 12B；`objects=0`、`bytes=44`、dropped=全部旧存储去重对象数），
    空容器是合法 VSPK，`verify --pack` 仍 ok；只有"无 pack **且**无 loose"才报 `no objects to repack`。
    空容器/空索引的读路径（二分 0 条、`has_object`=false）与 `unpack`（`objects=0`）均按空集处理。
18. **平台限制沿用**：Windows 分支实测、Linux 分支只编译未运行；长路径（未用 `\\?\`）、
    非 ACP 字符、UNC 路径在部分操作可能失败；单对象 64 MiB、路径 4096、递归深度 128 上限不变。
19. **文档索引/README/AGENTS §5 未同步**：smoke 584、capability note、文档索引 01–120 由 Lead 集成时
    统一回填（本文写域外）。
20. **无真实压缩的"ratio"输出**：P121 §6 #2 提到可追加 `ratio=` 字段；P123 不做（stored 帧不压缩，
    ratio 无意义），留到真实 deflate 轮。

---

## 6. P124 建议

1. **真实 deflate/inflate**：把 v2 的 stored 帧升级为 **fixed/dynamic Huffman**（写出）并实现
   读取端 inflate（或嵌 `puff.c`/`miniz`/系统 zlib，注意零依赖取舍）；`78 01 → 78 9C/78 DA`
   由压缩级别/策略决定；verify 接受 BTYPE=01/10 并按 zlib 规范解压后重算 oid；同时补
   zlib bomb 防护（声明长度上限 + 输出不超 P）。这是压缩率的真正来源（预期 2–5×）。
2. **git pack 只读翻译层**：解析 git `.pack`/`.idx` v2（stored 先行、再 inflate；OFS/REF delta 链 +
   深度上限、CRC32、fan-out、SHA-1/256 双宽度），把 git 对象映射到内部 `read_object` 接口
   （只读不写），扩展 `vcs_oracle.ps1` 对拍；这是 `.code` 与 `.git` 互读的唯一入口。
3. **reflog expire + 宽限期**：`vcs reflog expire --expire=<date>`、`gc --expire=<date>`/
   `gc.pruneExpire`、packed 不可达对象的年龄宽限；没有 expire 时 repack 的 dropped 上限就是
   reflog 长度（§5 #15）。
4. **remote packed 支持**：fetch/push/clone 的对象枚举识别 `objects.pack`（v1/v2）：
   直接搬运 v2 容器或解帧到对方 loose；pack-aware transport 让 packed 远端免 `unpack`；
   与 P122 的 refspec/tags 组合成"推/拉一个完整对象库"。
5. **容器与命令面增强**：`vcs count-objects -v`（loose/pack 数量与字节、dropped 累计）、
   `gc --auto` 阈值、`verify --stat/--verbose`（逐对象行）、`repack --quiet`/`--window`、
   `.code/config` 的 `pack.*`（压缩开关/上限/宽限）、多 pack + `multi-pack-index`、VSPI fan-out/CRC。
6. **delta 与流式内存**：同树/相似 blob 的 delta（先不做 base 链也至少做 `REF_DELTA` 的只读侧），
   以及把 repack/pack 的"全量内存"改成逐对象流式/分批写入（§5 #2）。
7. **测试固化**：把 v1 fixture、v2 帧损坏矩阵（78 01/BFINAL/BTYPE/LEN/NLEN/adler32/截断）、
   >65535 多块 payload、repack 幂等（第二次 dropped=0）、repack/pack/unpack/verify 往返写成
   `CODE_VCS_PACK_TEST` guarded main 或 `ai/code-package/validation/` 脚本；
   `vcs_oracle.ps1` 加 `.code` 容器一致性检查（无 git 则 skipped）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P123**（VSPK v2 stored-block 帧 + `vcs repack [--dry-run]` + `gc --pack` 重建语义 + v1 兼容读取 + verify 帧校验；**不实现真实 deflate/inflate、delta、多 pack、git pack 互读、reflog expire、remote packed**） |
| 新增（文档） | `doc/code-database/120-p123-repack-compression.md`（本文，doc-worker47，task-118） |
| 新增（实现，写域外） | 无新文件（扩 `code_vcs_pack.{h,cpp}`、`code_vcs_gc.{h,cpp}`、`code_vcs.cpp`、`code_vcs.h`；build 源 38 不变） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P123 repack/zlib stored-block`（条目 35 不变） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker47 实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=125 links=1825`（doc-worker47 实测，2026-12-01；Lead 集成后复查） |
| smoke | **579 → 584**（+5：`vcs repack` / `vcs pack v2 verify` / `vcs cat-file packed v2` / `vcs repack dry-run` / `vcs repack drops unreachable`；旧 579 零回归；设计见 §4.2） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，38 源 -->` |
| 旧/新差分 | `<!-- LEAD: pack/unpack/verify/gc 行文本差异=0（bytes 值变大）；repack +1 行；help 步 +2 行（64 → 66 行）；gc --pack packed-only 仓库改为重建 -->` |
| action_diff | `<!-- LEAD: 20/20/20 不变（不动动作表） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok（无 git 则 skipped） -->` |
| 实现轮自测 | `<!-- LEAD: repack-worker 隔离编译 0/0、v1 fixture/v2 帧损坏矩阵/多块 payload/repack 幂等自测、smoke 579 零回归、共享 exe 未覆盖 -->` |
| 实现快照 | `code_vcs_pack.cpp/h` **2,119/158**、`code_vcs_gc.cpp/h` **509/63**、`code_vcs.cpp/h` **1,339/256**；24 文件合计 **14,180 行**（P122 13,595，+585）；help **66 行**、业务分派 **30**（repack-worker 最终落盘 2026-12-01 06:24–06:32，06:37 只读复核；Lead 集成后以最终代码为准） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；P122 基线 06:23 快照；官方门禁由 Lead 集成回填 |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p123`（Lead 决定是否推送） |

---

## 附录 A：VSPK v1/v2 字节布局速查（校验清单）

```text
objects.pack（v1，P121；P123 只读兼容）
  0       "VSPK"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B
  12      记录#0: 1B type | 32B oid | u64le P | P payload（verbatim）   (41+P)
  ...     记录#1..#N-1 首尾相接
  size-32 32B SHA-256(字节[0, size-32))    trailer
  恒等式  size == 12 + Σ(41+P_i) + 32

objects.pack（v2，P123 写出）
  0       "VSPK"                           4B magic
  4       u32le version=2                  4B
  8       u32le count=N                    4B
  12      记录#0: 1B type | 32B oid | u64le P | stored(P) 字节帧   (41+stored)
  ...     记录#1..#N-1 首尾相接
  size-32 32B SHA-256(字节[0, size-32))    trailer
  恒等式  size == 12 + Σ(41+stored_i) + 32
  stored(P) = 6 + P + 5×blocks(P)，blocks(P)= P==0 ? 1 : ceil(P/65535)

zlib stored-block 帧（每对象一个）
  +0  78 01                               2B zlib 头（CM=8，FCHECK 合法）
  +2  block#0: 1B 0x00/0x01 | LEN u16le | NLEN=~LEN u16le | LEN 字节
  ... block#1..#k-1（最后一块 0x01，其余 0x00；每块 LEN ≤65535）
  末块后 adler32(payload) 4B 大端
  帧长 = 2 + Σ(5 + LEN_i) + 4 = stored(P)

objects.pack.idx（VSPI；v1/v2 共用，version 仍 1）
  0       "VSPI"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B（== pack count）
  12      N × (32B oid | u64le offset)     40B/条，oid 原始 32 字节严格升序
  size    12 + 40*N                         无 trailer

校验顺序（verify --pack，P123）
  1. pack/idx 成对存在；magic；version ∈ {1,2}；count 上限
  2. idx 大小 == 12+40N；oid 严格升序；idx count == pack count；offset 范围
  3. offset 升序后记录布局连续：v1 步长 41+P；v2 步长 41+stored(P)；末条结束 == size-32
  4. 逐记录 type∈1..4、oid 与 idx 一致、P ≤ 64 MiB
  5. v1: 重建 envelope，SHA-256 == oid
     v2: 帧 78 01 → 块结构（仅末块 BFINAL=1、BTYPE=00、LEN/NLEN 互补、块数/帧长==公式）
         → ΣLEN == P → adler32 == 帧尾 → 重建 envelope SHA-256 == oid
  6. pack 尾 trailer == SHA-256(pack[0, size-32))
```

## 附录 B：repack / gc --pack 写序与失败点

| 命令 | 写序 | 失败点与后果 |
| --- | --- | --- |
| `vcs repack` | ① 选项/仓库守卫 → ② 旧 pack 完整 verify（只读） → ③ 可达 walk → ④ 写临时 pack（v2 记录 + trailer）→ ⑤ 写临时 idx（12+40N）→ ⑥ fsync → ⑦ rename pack → ⑧ rename idx → ⑨ 删可达 loose 副本 + 空 fan 目录 → ⑩ `vcs_repack=ok …` | ② 失败 = 零写（旧文件字节不变）；③ 缺失对象只 warn；④/⑤ 失败 = 清理临时文件、旧容器不动；⑦/⑧ 之间失败 = 新 pack + 旧 idx 不一致，命令 exit 1 **不回滚**；⑨ 失败 = 容器已生效、部分 loose 未删（exit 1，重跑幂等） |
| `vcs repack --dry-run` | ① 守卫 → ② 旧 pack verify → ③ 可达 walk → ④ 输出投影 | 全程只读；② 损坏仍 `corrupt pack` exit 1 |
| `vcs gc --pack` | ① 解析/守卫 → ② 可达 walk → ③ prune 不可达 loose（dry-run 只计数）→ ④ `旧pack存在或packed>0` 时调 repack 内核（stdout 重定向）→ ⑤ 输出单行 | ③ 失败 = 部分不可达已删；④ 失败（旧 pack 损坏/rename/删 loose 失败）= 不可达已删、容器可能部分落盘（P121 两次 rename 窗口），exit 1；⑤ 输出前无额外校验 |
| `vcs gc --pack --dry-run` | ① walk → ② 计数（pruned/packed，投影）→ ③ 输出 | 不写不删、不 verify 容器（投影不校验内容） |
| `vcs pack`（P123） | ① 守卫/枚举 loose → ② 旧容器 verify + 解码重编码（v1→v2）→ ③ 写临时 pack/idx → ④ rename pack → ⑤ rename idx → ⑥ `--prune` 删 loose → ⑦ 输出 | 与 P121 相同（② 失败 = 零写；④/⑤ 之间失败 = 不成对、不回滚；⑥ 失败 = 容器已生效、loose 部分删） |
