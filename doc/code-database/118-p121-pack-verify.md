# 118 P121：`vcs pack` / `unpack` / `verify`（自研 VSPK/VSPI 容器）

> **轮次**：P121 = [117 §6 #1「packfile 只读」](117-p120-status-diff-workers.md) 的落地变体：
> 不实现 git packfile（zlib/deflate、OFS/REF delta、SHA-1、`.idx` v2），而是给本引擎已有的
> **SHA-256 raw 对象库**加一层**自研容器化**——单个 `VSPK` pack 文件 + `VSPI` 索引，
> 新增 `vcs pack` / `vcs unpack` / `vcs verify` 三个子命令，并让 `Ccode_vcs_odb` 的读取路径
> 变成「**loose 优先、pack 回退**」。排程来源：[104 §5.2](104-p107-code-folder-audit.md) 的
> worker 拆分表（odb 职责含“压缩外壳”）、[104 §5.2/§8](104-p107-code-folder-audit.md)
> 把 `verify-pack` 留作 P3 占位、[117 §6 #1](117-p120-status-diff-workers.md) 的
> 「packfile 只读（性能轮第一步）」连续顺延。
> **任务**：P120 结束时 22 个 vcs 文件 **11,319 行**（`code_vcs.cpp` **1,297**、
> `code_vcs.h` **205**），10 个 worker（odb/refs/index/tree/commit/merge/remote/gc/status/diff），
> **26 个业务子命令 + help**、`vcs help` **54 行**，smoke `Check` **568**，build/build_gen
> 源列表 **37**；对象**全部是 loose**：`<repo>/.code/objects/<sha[0:2]>/<sha[2:]>` 存
> `"<type> <size>\0<payload>"` 原始字节，oid = 该字节串的 **SHA-256**，**没有容器/压缩/打包**。
> **写域**：本文只新增 `doc/code-database/118-p121-pack-verify.md`；
> [capability.json](../../ai/code-package/validation/capability.json) 只在 `vcs-object-store` 的
> note 末尾追加 `; P121 pack/unpack/verify`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P121 实现轮（pack-worker）与 Lead 改，
> 本文不越界、只读校准。
> **P121 契约（Lead + pack-worker，2026-12-01 06:0x 同步）**：
> (a) 新增 `Ccode_vcs_pack`（`src/code/code_vcs_pack.{h,cpp}`），不实现 `deal_cmd`、不进动作表；
> (b) 容器固定单文件 `<repo>/.code/objects.pack` + `<repo>/.code/objects.pack.idx`；
> (c) `VSPK` = `"VSPK"` + u32 version=1 + u32 count + 定长 41B 记录头（type/32B oid/u64 payload 长度）
> + 原样 payload + 32B SHA-256 trailer；`VSPI` = `"VSPI"` + u32 version=1 + u32 count +
> count×(32B oid + u64 offset)，oid 升序，无 fan-out/CRC/trailer；
> (d) `vcs pack [--prune]`、`vcs unpack [--prune]`、`vcs verify [--pack]`，
> 输出 `vcs_pack=ok objects=N bytes=B path=...`、`vcs_unpack=ok objects=N`、
> `vcs_verify=ok objects=N source=loose|pack`；
> (e) 读取顺序 loose 优先、缺失回退 pack；pack 收**全部 loose**（非仅可达），
> gc 不变、无 pack 联动；remote 仍只扫描 loose；
> (f) build 源列表 **37 → 38**，`vcs help` **54 → 58 行**（pack 占两行），业务子命令 **26 → 29**，
> smoke **568 → 573**（5 条新断言）。
> **证据（P120 基线，2026-12-01 05:47 快照，只读实测）**：22 个 vcs 文件 **11,319 行** ——
> `code_vcs.cpp` **1,297**、`code_vcs.h` **205**、`code_vcs_odb.cpp/h` 1,307/137、
> `code_vcs_refs.cpp/h` 658/71、`code_vcs_index.cpp/h` 1,115/82、`code_vcs_tree.cpp/h` 747/101、
> `code_vcs_commit.cpp/h` 497/73、`code_vcs_merge.cpp/h` 2,578/163、
> `code_vcs_remote.cpp/h` 1,041/96、`code_vcs_gc.cpp/h` 397/50、
> `code_vcs_status.cpp/h` 347/76、`code_vcs_diff.cpp/h` 229/52；`vcs` 分派 **26 个业务子命令 + help**
> （[code_vcs.cpp](../../src/code/code_vcs.cpp)，P121 后 run() 位于 :99-158）；`vcs help` **54 行 printf**
> （P121 后 :161-221 为 58 行）；smoke `Check` **568**；
> build/build_gen 源列表 **37**；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳；
> `src/code` grep `VSPK|VSPI|pack_object` = 0（P121 前）。
> **P121 实现快照（pack-worker 落盘，2026-12-01 05:57 只读核对）**：新增
> [code_vcs_pack.h](../../src/code/code_vcs_pack.h) **124 行**、
> [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) **1,613 行**；
> [code_vcs.h](../../src/code/code_vcs.h) **205 → 220**、[code_vcs.cpp](../../src/code/code_vcs.cpp)
> **1,297 → 1,324**、[code_vcs_odb.cpp](../../src/code/code_vcs_odb.cpp) **1,307 → 1,312**；
> 24 个 vcs 文件合计 **13,103 行**（+1,784）；build/build_gen 源列表 **37 → 38**；
> `run()` 业务分派 **26 → 29**（[:99-158](../../src/code/code_vcs.cpp)，新增 `pack`/`unpack`/`verify`
> 三条分派与三个薄包装 [:1294-1309](../../src/code/code_vcs.cpp)）；`vcs help` **54 → 58 行**
> （[:161-221](../../src/code/code_vcs.cpp)，pack 占两行）；其余 19 个 vcs 文件零改动。
> smoke 573 与官方 build/自测由 Lead 集成后回填（§4.1、§4.4）。
> **输出契约**：P106–P120 全部 `vcs_*` stdout/stderr 行、退出码、对象 oid、`.code/` 既有文件字节
> **全部冻结**；P121 只**追加** `vcs_pack=`/`vcs_unpack=`/`vcs_verify=` 三类新行、help 加 4 行、
> `run()` 加 3 条分派；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21。

---

## 0. 结论摘要

1. **自研容器，不实现 git pack**：P121 给对象库加 `VSPK`（单 pack 文件）+ `VSPI`（索引）一对新格式，
   全部整数显式 **little-endian** 逐字节写入、无对齐/padding；payload **原样不压缩**、**无 delta**；
   pack 文件尾用 **SHA-256 trailer** 自校验；索引按 oid 升序、无 fan-out/CRC/trailer。
2. **单文件、固定路径**：`<repo>/.code/objects.pack` 与 `<repo>/.code/objects.pack.idx`
   （**不是** git 的 `objects/pack/pack-<hash>.{pack,idx}`，**不允许多 pack**）。
3. **三个子命令**：`vcs pack [--prune]`（loose → container，可选删 loose）、
   `vcs unpack [--prune]`（container → loose，可选删 pack）、`vcs verify [--pack]`
   （无参校验 loose / `--pack` 校验容器），成功/失败输出与退出码见 §2.10、§3。
4. **读取顺序：loose 优先、pack 回退**：`Ccode_vcs_odb::read_object` 先读 loose 文件，
   不存在才查 `objects.pack.idx` 并在 `objects.pack` 里重建对象字节；`has_object` = loose 存在
   **或** oid 在合法索引中。`cat-file`/`checkout`/`log`/`rev-parse`/`gc` 等既有命令因此自动
   能读 packed 对象，**旧输出零改动**。
5. **pack 选取 = 全部 loose + 既有 pack 对象**：扫描 `.code/objects/<2 hex>/<62 hex>` 全部 loose，
   并入既有合法 pack+idx 中的对象（单文件集成式 pack，**重新 pack 不丢对象**），按 oid 去重
   （**既有 pack 记录优先保留**，loose 中同 oid 的重复记录跳过；内容寻址下字节相同）；
   **不做可达性筛选**（非仅可达对象）、`gc` 语义不变。既有 pack 必须**通过完整 verify** 才能并入；
   没有 loose 时即使已有 pack 也报 `no objects to pack`（pack-only 仓库不能原地重 pack）。
6. **`--prune` 的原子序**：先写临时 pack（写完记录后对临时文件哈希得到 trailer 再追加）→ 写临时
   idx → fsync → 原子 rename 成 `objects.pack` → rename 成 `objects.pack.idx` → 成功后删已打包的
   loose 文件并清空空 fan 目录。pack/idx 任一 rename 前失败不删 loose；**两次 rename 之间失败会
   留下“新 pack + 旧 idx”的不一致对（不回滚）**，下一次 pack/verify 会报 `corrupt pack`（§5）。
   unpack `--prune` 只在全部对象写回且整包校验通过后删 pack+idx。
7. **verify 的双算法**：loose 模式逐对象重算 `SHA-256("<type> <size>\0<payload>")` 与文件名 oid 比对；
   `--pack` 模式校验头 magic/version/count、索引 oid 严格升序无重复、索引 count 等于 pack count、
   文件大小 `12+40*N`、offset 按物理序连续覆盖 pack 布局、每记录 type/oid/长度与索引一致、
   **逐对象重算 SHA-256** 等于记录 oid、**文件尾 SHA-256(前缀) 等于 trailer**。
   任一不符 → `vcs_error: corrupt ...` exit 1。
8. **pack 的结构校验与 verify 分工**：pack 只做 envelope 结构校验（`<type> <size>\0` 可解析、
   type 已知、size 与文件长一致），**不重算 SHA-256**（重算是 `verify` 的职责）；因此一个
   “结构合法但内容被改”的 loose 对象可能被打进 pack，但 `vcs verify --pack` 会报 corrupt。
9. **输出只追加、旧契约冻结**：新增三行汇总、**4 行 help（58 行）**、3 条分派；`vcs` 仍 `BIT20`、
   `CODE_ACTION_COUNT`=21、64 个壳类空壳；旧 568 条 smoke 断言零回归，新增 5 条（合计 **573**，§4.2）。
10. **与 git 完全不互通**：magic/字节序/记录头/文件命名/索引布局/SHA 算法（SHA-256 vs git 默认 SHA-1）
    均不同；本引擎也不能读 git `.pack`。原因与后续路线见 §2.9、§6。
11. **本轮不做**（P122+，见 §5/§6）：zlib/deflate 压缩、delta、多 pack/`multi-pack-index`、
    packed-refs、`gc` 的 repack/packed 对象 prune/年龄宽限、remote 的 pack 传输与 refspec/tag、
    真实 git pack 只读翻译层。
12. **快照口径**：本文 §2.1/§2.11 的行数为 **P121 落盘代码快照**（2026-12-01 05:57 只读核对）；
    官方 build/smoke 数字由 Lead 回填（§4.1、§4.5），文档子代理做只读核对与
    capability/doc_links 自测（§4.4），实现轮自测由 pack-worker 完成（§4.4）。

---

## 1. 背景

### 1.1 P120 之后：对象全是 loose，没有容器化

P106/P107 起 `code_vcs` 就是一个**内容寻址对象库**：对象文件路径
`<repo>/.code/objects/<sha[0:2]>/<sha[2:]>`，内容是 `"<type> <size>\0<payload>"` 的原始字节，
对象名（oid）= 该字节串的 SHA-256（**不是** git 默认的 SHA-1）。P107–P120 把命令面扩到
26 个业务子命令，但**存储层一直保持“一对象一文件”的 loose 形态**：

| 面 | P120 现状 | 证据 |
| --- | --- | --- |
| 对象路径 | `<repo>/.code/objects/<2 hex>/<62 hex>`，raw 字节 | [code_vcs_odb.cpp:807-812](../../src/code/code_vcs_odb.cpp) |
| 对象 oid | SHA-256 over `"<type> <size>\0<payload>"`，64 hex | [code_vcs_odb.cpp:874-963](../../src/code/code_vcs_odb.cpp) |
| 读对象 | `read_object` 只 `fopen` loose 路径；失败即 `object not found` | [code_vcs_odb.cpp:1047-1071](../../src/code/code_vcs_odb.cpp) |
| 存在性 | `has_object` 只判 loose 文件存在 | [code_vcs_odb.cpp:817-823](../../src/code/code_vcs_odb.cpp) |
| gc | 只遍历/删除 loose；注释明说“本引擎从不写 packfile” | [code_vcs_gc.cpp:12-15](../../src/code/code_vcs_gc.cpp)、[:223-287](../../src/code/code_vcs_gc.cpp) |
| remote | fetch/push/clone 只扫描/复制 loose 对象文件，注释明说 packfile 不是 native format | [code_vcs_remote.cpp:332-384](../../src/code/code_vcs_remote.cpp)、[:386-422](../../src/code/code_vcs_remote.cpp) |
| 声明 | P120 时头文件写 “Not implemented: packfiles, … zlib object storage, .git interoperability”（P121 已改写为自研容器说明）；odb 头仍写 “missing behavior: packfiles, zlib storage…” | [code_vcs_odb.h:91-95](../../src/code/code_vcs_odb.h) |
| 规模 | 22 个 vcs 文件 11,319 行；26 业务子命令 + help；help 54 行；smoke 568；build 37 源 | §0 证据段 |

- **为什么这是问题**：每个对象一个文件，先按 2 位 fan 目录再 62 位文件名，**元数据/目录项开销
  远大于小对象本身**；对象数一多（一次 rebase/merge 会新增大量 blob/tree/commit），
  loose 文件数量按对象数线性增长，`gc`/`status`/`log` 的目录扫描与文件打开次数随之线性增长。
  git 用 `gc/repack` 把它们收进 packfile 正是为了消除这个开销。
- **P121 之前的“容器化”是 0**：`src/code` 里 `grep zlib|inflate|deflate|PACK` = 0（除注释），
  `VSPK/VSPI` = 0；`.code` 下不存在任何 pack/idx 文件；`gc` 只做「删不可达 loose」，
  `remote` 只做「复制 loose」。P121 是这条存储演进线的第一步。

### 1.2 git pack 是什么（对照面）

git 的对象存储是「loose objects → packfile」两级：`git gc`/`git repack` 把 loose 收进
`objects/pack/pack-<hash>.{pack,idx}`，`clone/fetch` 下来的仓库默认就是 packed 形态。
本仓库已在 [ai/kb/git-research/01-internals.md §6](../../ai/kb/git-research/01-internals.md) 里
把 packed 格式逐字段记下来（P121 的“对照基线”）：

| 面 | git pack（本地 KB 记录） | 证据 |
| --- | --- | --- |
| 头 | `"PACK"` + u32be version=2/3 + u32be object_count | [01-internals.md:617-625](../../ai/kb/git-research/01-internals.md) |
| 对象头 | **变长**：首字节 bit7=续位、bit4..6=type、bit0..3=size 低 4 位；后续 7 位/字节拼接 | [01-internals.md:627-635](../../ai/kb/git-research/01-internals.md) |
| type | 1=commit 2=tree 3=blob 4=tag 6=OFS_DELTA 7=REF_DELTA | 同上 |
| 数据 | 每对象 **zlib 压缩**；`size` 是未压缩 payload 大小 | [01-internals.md:637-639](../../ai/kb/git-research/01-internals.md) |
| delta | OFS_DELTA（负相对偏移 varint）/ REF_DELTA（base oid），delta 数据也是 zlib；指令流 copy/insert | [01-internals.md:641-658](../../ai/kb/git-research/01-internals.md) |
| 文件名 | `pack-<hash>.{pack,idx}`，hash 是 pack 内容哈希；可多 pack 并存 | [01-internals.md:717](../../ai/kb/git-research/01-internals.md) |
| `.idx` v2 | magic `\377tOc` + version=2 + **fanout[256]** + 排序 oid 表 + **CRC32 表** + 32 位 offset 表（MSB→64 位大偏移表）+ 双 checksum（pack checksum + idx checksum） | [01-internals.md:660-676](../../ai/kb/git-research/01-internals.md) |
| 校验 | pack 尾 = `H(header+entries)`（SHA-1 20B / SHA-256 32B）；idx 表内 CRC32 | 同上 |
| 对象 id | 默认 SHA-1 over `"<type> <size>\0<payload>"`（SHA-256 仓为 32B） | [01-internals.md:32](../../ai/kb/git-research/01-internals.md) |
| gc | `git gc` → repack（`builtin/pack-objects.c`）/ prune / packed-refs | [02-source.md:487-488](../../ai/kb/git-research/02-source.md) |

- git 的 `.idx` 查找算法是 fan-out 定桶 + oid 二分；pack 读取是「偏移 → 变长头 → inflate →
  delta 链递归/迭代」。这套格式的**收益**是压缩率 + 对象数无关的文件数；**成本**是 zlib 依赖、
  delta 链复杂度、CRC/双 checksum/多表布局，以及**跨对象顺序依赖**（delta 必须基对象先可读）。
- 本仓库从 P106 起就**明确不做** git packfile（[104 §8 #4 把 `verify-pack` 留作 P3 占位](104-p107-code-folder-audit.md)），
  P120 的 [117 §6 #1](117-p120-status-diff-workers.md) 把它列为下一轮第一建议。

### 1.3 为什么 P121 选择「自研容器」而不是直接实现 git pack

| 约束/事实 | 直接实现 git pack 的问题 | P121 的选择 |
| --- | --- | --- |
| 构建面**无第三方库**：build.ps1 只喂 `src/**` 与 stub，仓库里 `zlib` = 0 命中 | 需要自带 inflate/deflate 实现（或引第三方库，破坏“零依赖”） | **不压缩**：payload 原样存，先把「对象数 → 文件数」降下来 |
| 对象 id 是 **SHA-256**（P106 起固定，`vcs_oracle` 对拍 git **sha256 模式**） | git 默认 SHA-1；SHA-256 仓的 `.idx` v3/多格式转换是另一套 | 沿用 SHA-256，容器 trailer 也用 SHA-256，与现有 oid 体系一致 |
| delta 需要「基对象先还原」的链式读取、深度上限、循环检测 | 实现/验证成本高，且本引擎的 `read_object_any` 接口是“返回完整对象” | V1 **无 delta**：每记录一个完整 payload，读取路径保持 O(1) |
| P121 的目标是**自家 loose 的收敛**，不是 `.git` 互读 | `.git` 互读还要 packed-refs/index v2 等一整套 | **单文件单 pack** + 自研索引，先把 pack/unpack/verify 闭环跑通 |
| 需要**可验证性**（本轮 5 条 smoke） | `.idx` v2 校验点太多、易引入兼容性 bug | 索引极简（oid 升序 + offset），校验靠 **pack trailer SHA-256** + 逐对象 oid 重算 |
| 失败模式要小 | 多 pack + packed-refs + repack 的删除序复杂 | 单 pack、原子 rename、`--prune` 显式开关；**旧 loose 路径完全保留**（loose 优先） |

- 一句话：P121 不追求「格式对齐 git」，而追求「**在本仓库零依赖、SHA-256、raw 对象模型内，
  用最小格式把对象收敛成单文件，并保留可逆的 unpack 与可校验的 verify**」。
  真实 git pack 只读翻译层留作 P122 建议（§6 #4）。

### 1.4 本轮范围与非目标

| 做（P121，契约） | 不做（P122+，见 §5/§6） |
| --- | --- |
| 新增 `Ccode_vcs_pack`：`cmd_pack`/`cmd_unpack`/`cmd_verify` + VSPK/VSPI 读写 | zlib/deflate 压缩、delta（OFS/REF）、多 pack/multi-pack-index |
| odb 读取回退：`read_object` loose 优先、pack 回退；`has_object` 认 pack | packed-refs、pack 的 gc/repack/年龄宽限、packed 对象 prune |
| `vcs pack [--prune]` / `unpack [--prune]` / `verify [--pack]` 三子命令 + 4 行 help | remote 的 pack 传输、refspec、tag 传输、`fetch --prune` |
| build/build_gen 37 → 38；smoke 568 → 573（+5 断言） | 真实 git `.pack` 只读翻译层、`.git` 互读 |
| capability note 追加一处（35/35/0/0） | 改 `vcs` 动作表/`BIT20`/`CODE_ACTION_COUNT`/64 壳类 |
| 旧 26 命令输出/退出码/`.code` 既有文件字节冻结 | 改旧 `vcs_*` 行格式、旧对象 oid、旧 `.code` 既有文件字节 |

---

## 2. 设计

### 2.1 文件布局与类图

**目录/文件布局**（P121 后）：

```text
src/code/
  code_vcs_pack.h            124 行（新增，build 第 38 个源）：VSPK/VSPI 常量 + 读侧 free function
                             声明 + Ccode_vcs_pack 类（cmd_pack/cmd_unpack/cmd_verify）
  code_vcs_pack.cpp          1,613 行（新增）：LE 读写、容器头/索引解析、record/envelope、
                             loose 枚举、pack 写（temp+rename）、整包校验、unpack、verify、
                             pack/unpack/verify 命令体、guarded main
  code_vcs.h/.cpp            命令层：include pack worker、值成员 pack、3 条 run() 分派、
                             3 个薄包装 cmd_pack/cmd_unpack/cmd_verify、help +4 行（58 行）
  code_vcs_odb.cpp           读取路径：read_object loose 缺失时回退 pack；
                             has_object 增加 pack 判断（旧行为不变）
  build.ps1/build_gen.ps1    源列表 37 → 38（code_vcs_diff.cpp 之后 += code_vcs_pack.cpp）
  （其余 19 个 vcs 文件零改动）
```

- **worker 对外读侧**（给 odb 回退用，见 [code_vcs_pack.h:63-75](../../src/code/code_vcs_pack.h)）：
  `code_vcs_pack_type_name`/`code_vcs_pack_type_value`（type 字节 ↔ 对象类型名）、
  `code_vcs_pack_read_object(repo_dir, oid, blob)`（重建 `"<type> <size>\0<payload>"`）、
  `code_vcs_pack_has_object(repo_dir, oid)`（oid 是否在合法索引中）。
- **worker 内部**（[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp)）：LE `put/get_u32/u64`、
  file helpers（seek/stat/read/cleanup）、容器头/索引读写、`code_vcs_pack_lookup`（裸文件二分）、
  `code_vcs_pack_read_record`/`build_envelope`/`sha256_*`（经临时文件的 SHA-256 助手）、
  `code_vcs_pack_list_loose`、`code_vcs_pack_write_pack_temp`/`_write_index_temp`、
  `code_vcs_pack_verify_file`（整包校验内核，pack/unpack/verify --pack 共用）。

**仓库布局**（P121 新增文件，固定路径、单 pack）：

```text
<repo>/.code/objects.pack       VSPK 容器（对象记录 + SHA-256 trailer）
<repo>/.code/objects.pack.idx   VSPI 索引（oid 升序 + offset）
<repo>/.code/objects/<2>/<62>   既有 loose 对象（pack --prune 前保留；读取优先）
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                 命令层（run() 分派 + help + 剩余子命令体）
 │    ├─ 值成员 ……（odb/refs/index/tree/commit/merge/remote/gc/status/diff）
 │    └─ 值成员 Ccode_vcs_pack pack;   P121 新增（持 odb/refs 指针与三路径）
 └─ Ccode_vcs_pack            pack/unpack/verify worker（不实现 deal_cmd、不进动作表；
                              读/写 .code/objects.pack 与 .code/objects.pack.idx）
```

- **组合而非继承**：`Ccode_vcs_pack` 直接派生 `Object`；命令对象以值成员持有，
  `my_init` 中接线指针（`pack.odb = &this->odb;` 等），`sync_repo()` 发布
  `repo_root/repo_dir`——沿用 P118/P119/P120 worker 的接线方式（[code_vcs.cpp:19-97](../../src/code/code_vcs.cpp)）。
- **不实现 `deal_cmd`、不进动作表**：三个子命令仍由 `Ccode_vcs::run()` 分派
  （[code_vcs.cpp:99-158](../../src/code/code_vcs.cpp)）；`vcs` 仍 `BIT20`、
  `CODE_ACTION_COUNT`=21（[code_action.i](../../src/code/code_action.i) 零改动）。
- **文件尾 guarded main**：`#ifndef CODE_VCS_PACK_TEST` / `#define CODE_VCS_PACK_TEST 0//1` +
  guarded `main`，沿用 AGENTS §2 与既有 worker 约定。
- **命令层薄包装**：`Ccode_vcs::cmd_pack`/`cmd_unpack`/`cmd_verify` 只做
  `return this->pack.cmd_xxx(args, *this);`（[code_vcs.cpp:1294-1309](../../src/code/code_vcs.cpp)）；
  `find_repo()` 守卫与输出都在 worker 内——与 P120 `cmd_status`/`cmd_diff` 的薄委托同风格，
  但 P121 的 worker 入口自己找仓库（命令对象只传 `*this`）。

### 2.2 VSPK 容器格式（逐字段）

**文件**：`<repo>/.code/objects.pack`（单文件、单 pack；不存在“pack 目录”与多 pack 概念）。
**字节序**：所有多字节整数**显式 little-endian、逐字节写入**，不依赖主机字节序、无结构体
memcpy、无对齐/padding。**payload 原样存储**：即 `<type> <size>\0` 之后的原始内容，
不压缩、不做 delta。

```text
offset   size          字段
0        4B            magic = 0x56 0x53 0x50 0x4B（"VSPK"）
4        u32le         version = 1
8        u32le         count = N（记录数）
12       变长          记录 #0 … #(N-1)，连续存放，每条 41 + P 字节：
           +0    1B       type：1=blob 2=tree 3=commit 4=tag（其它值视为 corrupt）
           +1    32B      oid：SHA-256 摘要的原始 32 字节（即 64 hex oid 的 raw 形态）
           +33   u64le    P：payload 字节数（= 对象头 "<type> <size>\0" 之后的 "<size>"）
           +41   P bytes  payload：原样对象内容（未压缩）
文件尾    32B           trailer = SHA-256(文件前 size-32 的全部字节)
                        = SHA-256("VSPK" 头 + 全部记录)
```

- **文件大小恒等式**：`size = 12 + Σ_{i<N}(41 + P_i) + 32`。
- **count 上限**：`N ≤ CODE_VCS_PACK_MAX_OBJECTS`（1,048,576，[code_vcs_pack.h:46](../../src/code/code_vcs_pack.h)）；
  容器头部读取时超过即报 `pack object count too large` / `index object count too large`，
  写入时超过报 `too many objects in one pack|index`（§5 #16）。
- **记录顺序**：既有 pack 的记录**原样在前**（保持上一次 pack 的物理顺序），新 loose 对象按
  **oid 原始 32 字节升序**接在后面；**记录本身不要求全局有序**（排序约束只加在 VSPI 上）。
- **payload 的 `size` 关系**：VSPK 记录里的 `P` 与对象头里的 `<size>` 相同（payload 即对象头
  之后的内容）；读取/校验时按记录 `P` 切分，不扫描 payload 内容；单对象 `P ≤ 64 MiB`
  （`CODE_VCS_MAX_FILE`），超限按 `object payload too large`（整包校验时）或
  `object too large: <oid>`（pack/unpack 读 loose 时）处理。
- **去重**：同一 oid 只出现一次；重复时**既有 pack 记录优先保留**（`pack` 跳过 loose 中同 oid 的
  文件；内容寻址下同 oid 同内容，字节等价）。
- **为什么 oid 存进 pack**：让 pack 自描述、可独立 verify（重算
  `SHA-256("<type> <P>\0<payload>")` 与记录 oid 比对）；代价是每对象 +32B（§5 限制）。
- **为什么 payload 不压缩**：零依赖（§1.3）；压缩留 P122 stored-block/后续 deflate（§6 #1）。

### 2.3 VSPI 索引格式（逐字段）

**文件**：`<repo>/.code/objects.pack.idx`（与 pack 严格配对；文件大小必须**恰好** `12 + 40*N`）。

```text
offset   size          字段
0        4B            magic = 0x56 0x53 0x50 0x49（"VSPI"）
4        u32le         version = 1
8        u32le         count = N（必须等于 VSPK 的 count）
12       N × 40B       条目：[32B raw oid][u64le offset]，按 oid 原始 32 字节严格升序
                        （无重复；与 64 位小写 hex 字典序等价）
                        offset = 该记录 type 字节在 objects.pack 中的绝对偏移
文件尾   无            无 trailer、无逐条 CRC、无 fan-out 表
```

- **加载期校验**（`code_vcs_pack_load_index`，pack/unpack/verify 共用）：magic/version、count 上限、
  **文件大小必须恰为 `12 + 40*N`**、oid **严格升序无重复**、每条 offset 落在
  `[12, pack_size-32]` 且 `offset+41` 不越过 trailer 区；任一不符 → `corrupt pack: <detail>`
  （如 `index not sorted at: <oid>`、`record offset out of range: <oid>`）。
- **布局约束**（`verify --pack` 在加载后再逐条检查）：
  - 索引 count 必须等于 pack count（`index object count mismatch: index=… pack=…`）；
  - 把索引 offset 按**升序（即 pack 物理顺序）**排列后，满足 `offset_0=12`、
    `offset_k = 12 + Σ_{j<k}(41+P_j)`，最后一条记录结束 == `pack_size - 32`
    （`record offset mismatch at: <oid>` / `record area size mismatch`）；
  - 每条记录 `(offset, oid)` 与 pack 中实际记录的 `type`/`oid`/`P` 一致
    （`object oid mismatch: <oid>`），且 `P ≤ 64 MiB` 不越界（`object payload out of range`）。
- **查找算法**：`lookup(oid)` 直接对 40B 定长行做**裸文件二分**（raw 32 字节 `memcmp`，
  不把索引整体读入内存），命中返回 offset；未命中 → 回退结束、返回旧错误 `object not found`。
  N 小时（本仓库对象量级）O(log N) 足够，因此**不加 fan-out[256]**（git `.idx` v2 的定桶在前缀
  分散时才明显）。
- **为什么没有 CRC**：pack 的 32B SHA-256 trailer 覆盖全部字节（含所有记录头与 payload），
  任意单字节损坏都会在 trailer 校验或逐对象 oid 重算中暴露；CRC32 只会加速“定位坏区”，
  V1 不需要（§5 #6）。
- **为什么索引也按 oid 排序而不按 pack 顺序**：unpack 要按 oid 升序**确定性**恢复；
  `cat-file` 用 oid 二分查找；pack 物理顺序由“既有记录在前 + 新对象升序”决定，两者解耦。

### 2.4 `vcs pack [--prune]` 语义

1. **入口守卫**：worker 内部先 `vcs.find_repo()`，失败 → 旧错误
   `vcs_error: not a repository (no .code directory from <cwd>)`；未知选项 →
   `vcs_error: unknown option: <opt>` + `vcs_error: usage: pack [--prune]`；多余位置参数 →
   仅 `usage: pack [--prune]`；均 exit 1（[code_vcs_pack.cpp:1231-1253](../../src/code/code_vcs_pack.cpp)）。
2. **loose 枚举**：扫描 `.code/objects/` 的 fan 目录——目录名必须 2 hex、文件名必须 62 hex 且
   拼出的 oid 合法才视为 loose 对象，其它文件（临时文件等）跳过；结果按 oid 排序
   （[code_vcs_pack.cpp:693-754](../../src/code/code_vcs_pack.cpp)）。
   `.code/objects` 不存在 → `vcs_error: object store not found: <path>` exit 1。
   **没有任何 loose 对象时直接 `vcs_error: no objects to pack` exit 1**——即使已有 pack 也不合并
   （所以 `pack --prune` 后的 pack-only 仓库不能原地重 pack；只能等新对象出现或先 unpack，
   §5 #19）。
3. **既有 pack 并入**：若 `objects.pack` 或 `objects.pack.idx` 任一存在：
   - 只存在一个 → `vcs_error: corrupt pack: index missing` exit 1；
   - 两个都存在 → 先跑**完整整包校验**（`code_vcs_pack_verify_file`，与 `verify --pack` 同一内核：
     头/索引/偏移/记录/envelope SHA-256/trailer），失败 → `vcs_error: corrupt pack: <detail>` exit 1；
   - 校验通过后把旧记录**原样保留**（旧 pack 的物理记录字节直接复制到新临时 pack），
     loose 中与旧记录同 oid 的对象**跳过**（不重复写入）；
   - 这意味着每次增量 pack 都要先完整校验旧 pack（成本见 §5 #18），换来“**单 pack 不丢对象**”。
   - 若 loose 全部已在旧 pack 中（例如 `pack` 后再执行 `pack --prune` 前又跑 `pack`）：
     新记录为空，仍会成功重写同一 pack 并（带 `--prune` 时）删除 loose——已由实现轮自测覆盖。
4. **loose 结构校验（不重算 SHA-256）**：对每个待新增 loose 对象只校验 envelope——
   `code_vcs_parse_header` 可解析（`<type> <size>\0`）、type ∈ {blob, tree, commit, tag}、
   `size` 与文件实际长度一致；错误文本分别
   `corrupt object: <oid>: invalid object header` / `: invalid object type`；
   单对象超过 64 MiB → `object too large: <oid>`；读失败 → `can not read loose object: <oid>`
   （[code_vcs_pack.cpp:1292-1329](../../src/code/code_vcs_pack.cpp)）。
5. **写容器（原子序，两步 rename）**：
   - 在 `.code/` 下建临时 pack（`code_vcs_open_temp`：同目录独占创建 + pid/计数命名，
     形如 `objects.pack_<pid>_<n>.tmp`）：写 VSPK 头 → 复制旧 pack 的记录区（若有）→
     写新记录（oid 升序）→ `fflush`/`fsync`；
   - **对临时 pack 文件整体求 SHA-256 得到 trailer**，再以 `ab` 追加 32B trailer
     （所以 pack 的哈希是对“无 trailer 前缀”做的，落在文件尾）；
   - 建临时 idx（`objects.pack.idx_<pid>_<n>.tmp`）：合并旧条目 + 新条目 → 按 oid 升序写
     `12+40*N` 字节 → fsync；
   - **先 rename pack**（`code_vcs_rename_replace`：Windows `MoveFileEx(REPLACE_EXISTING)` /
     POSIX `rename`），**再 rename idx**；rename 前失败清理两个临时文件、旧 pack/idx 不动；
   - **两次 rename 之间失败**（pack 已换新、idx 仍是旧）→ 只删除临时 idx、返回
     `can not rename temporary pack index to: <path>` exit 1；**不回滚已换新的 pack**，
     此时 pack/idx 成对性被破坏，下一次 `pack`/`unpack`/`verify --pack` 会报 `corrupt pack: …`
     （`index object count mismatch`/`record offset mismatch` 等，§5 #17）。
6. **`--prune`**：两次 rename 都成功后，删除**全部被枚举的 loose 对象文件**（含旧 pack 里已有的
   同 oid loose 副本），再尝试删除空 fan 目录（失败忽略，目录里有别的文件是正常的）；
   删除 loose 失败 → `vcs_error: can not remove loose object: <path>` exit 1
   （pack/idx 已生效，loose 未删是安全中间态，重跑 `pack --prune` 幂等补齐）。
   不带 `--prune` 时**不删任何 loose 文件**（loose 仍是读取主路径）。
7. **成功输出**：`vcs_pack=ok objects=<N> bytes=<B> path=<绝对 native 路径>`，其中
   `N = merged_entries.size()`（**合并后容器里的对象总数**，= 旧 pack 对象 + 新增对象，
   不是本次新增数），`B = pack_bytes`（最终 `objects.pack` 文件字节数，含 12B 头与 32B trailer），
   `path` = `.code\objects.pack` 的 native 绝对路径（[code_vcs_pack.cpp:1373-1375](../../src/code/code_vcs_pack.cpp)）。
8. **只读边界**：pack 只读 `.code/objects/**` 与旧 pack/idx，只写
   `<repo>/.code/objects.pack{,.idx}`（`--prune` 时删 loose）；不写 refs/HEAD/index/工作区。

### 2.5 `vcs unpack [--prune]` 语义

1. **入口守卫**：worker 内部 `find_repo()` 同上；`objects.pack` 不存在 →
   `vcs_error: pack not found: <path>` exit 1；idx 缺失（pack 在、索引不在）→
   `vcs_error: corrupt pack: index missing` exit 1；整包校验失败 → `vcs_error: corrupt pack: <detail>`
   exit 1；未知选项 → `unknown option` + `usage: unpack [--prune]`；多余位置参数 → 仅 usage。
2. **先整包校验、后逐对象写回**：`cmd_unpack` 先调用 `code_vcs_pack_verify_file`（与
   `verify --pack` 同一个内核：头/索引 count/order/offset/记录/envelope SHA-256/trailer 全部通过）
   才进入写回循环（[code_vcs_pack.cpp:1423-1433](../../src/code/code_vcs_pack.cpp)）。因此
   **任何损坏都在写任何 loose 之前被发现**，不会留下“被损坏 pack 污染”的 loose 对象。
3. **逐对象写回（按索引 oid 升序）**：
   - 读记录（type/oid/`P`/payload）→ 重建 `"<type> <size>\0<payload>"`；
   - 目标 loose = `.code/objects/<oid[0:2]>/<oid[2:]>`：不存在 → 交给
     `Ccode_vcs_odb::store_object` 原子写（临时文件 + rename）；
   - 已存在且字节**相同** → 跳过（`continue`）；字节**不同** → `remove` 后重新
     `store_object`（内容寻址下同 oid 应同字节，不同即本地损坏，重写即修复）；
     `remove` 失败 → `vcs_error: can not replace loose object: <path>` exit 1；
   - 逐对象读记录失败 → `vcs_error: corrupt pack: record at <oid>: <detail>` exit 1
     （正常不会发生，因为整包已校验；防御并发替换/磁盘错误）。
4. **`--prune`**：全部对象写回完成后先删 `objects.pack`（失败 →
   `can not remove pack: <path>`），再删 `objects.pack.idx`（失败 →
   `can not remove pack index: <path>`），均 exit 1；未删的 pack 可再次 unpack（幂等）。
5. **成功输出**：`vcs_unpack=ok objects=<N>`，N = 索引/pack 的对象数（= 整包校验得到的 count），
   与“本次实际写回/跳过”的细分无关（[code_vcs_pack.cpp:1488](../../src/code/code_vcs_pack.cpp)）。
6. **只读边界**：unpack 只读 pack/idx，只写 `.code/objects/**`（`--prune` 才删 pack/idx）；
   不写 refs/HEAD/index/工作区。

### 2.6 `vcs verify [--pack]` 语义与校验算法

1. **无参（loose 模式）**：`find_repo()` → `code_vcs_pack_list_loose` 枚举 `.code/objects/<2>/<62>`
   （`.code/objects` 不存在 → `object store not found: <path>`），逐个：
   - 读文件（上限 64 MiB + 头；超限 → `corrupt object: <oid>: object too large`，
     读失败 → `can not read loose object: <oid>`）；
   - `code_vcs_parse_header` 解析 envelope（失败 → `corrupt object: <oid>: invalid object header`）；
   - type ∈ {blob, tree, commit, tag}（失败 → `: invalid object type`）；
   - **重算 `SHA-256(整段 raw 字节)`**，必须等于文件名拼出的 oid（失败 →
     `: checksum mismatch`；哈希失败 → `can not hash object: <oid>: <err>`）；
   - 全部通过 → `vcs_verify=ok objects=<N> source=loose`，exit 0；
     空对象库（N=0）也算 ok。
2. **`--pack`（容器模式）**：`objects.pack` 不存在 → `pack not found: <path>` exit 1；否则
   `code_vcs_pack_verify_file` 按固定顺序校验（[code_vcs_pack.cpp:976-1105](../../src/code/code_vcs_pack.cpp)）：
   - **存在性**：pack 存在、idx 存在（idx 缺失 → `corrupt pack: index missing`）；
   - **VSPK 头**：文件 ≥ 12+32、magic == `"VSPK"`、version == 1、count ≤ 1,048,576；
   - **VSPI 加载**：magic == `"VSPI"`、version == 1、文件大小 == `12+40*N`、oid 严格升序、
     offset 在记录区范围内；
   - **count 一致**：`index count == pack count`；
   - **物理布局**：把索引按 offset 升序后逐条要求 `offset_i == expected`（首条 12，之后
     `+41+P` 累加），最后 `expected == pack_size-32`；
   - **逐记录**：`read_record` 校验 type 合法、`P ≤ 64 MiB`、payload 不越界；
     记录内 raw oid 必须等于索引行 oid（`object oid mismatch: <oid>`）；
   - **逐对象**：重建 `"<type> <P>\0<payload>"` 并重算 SHA-256，必须等于记录 oid
     （`object checksum mismatch: <oid>`）；
   - **trailer**：`SHA-256(pack[0, size-32)) == 文件尾 32B`（`trailer checksum mismatch`）；
   - 全部通过 → `vcs_verify=ok objects=<N> source=pack`，exit 0；
     任一失败 → `vcs_error: corrupt pack: <detail>` exit 1。
3. **`--pack` 但无 pack**：`vcs_error: pack not found: <path>` exit 1；未知选项 →
   `unknown option` + `usage: verify [--pack]`；多余位置参数 → 仅 usage。
4. **与 pack 的分工（重要）**：`pack` 只做 envelope 结构校验、**不重算 SHA-256**（性能与职责分离）；
   `verify` 是唯一会逐对象重算 SHA-256 的入口。因此「结构合法但内容被篡改」的 loose 对象
   可以被 `pack` 收进容器，但 `vcs verify --pack` 会报 `corrupt pack`。§4.2 的 smoke 第 5 条
   正是用“改一个字节 → verify 报错”覆盖这条路径。
5. **只读边界**：verify 完全不写仓库文件（不修复、不删除）；修复靠 `unpack` 重写 loose（§2.5 #3）。
   但实现上 SHA-256 助手走临时文件（`CfileHash` 只接受文件路径）：`verify --pack` 会把 pack
   前缀复制一份到 `%TEMP%` 再哈希、且每个对象重建的 envelope 也各写一个临时文件后哈希
   （[code_vcs_pack.cpp:509-669](../../src/code/code_vcs_pack.cpp)）——**仓库只读，但 TEMP 写入量
   约等于“pack 前缀 + Σ对象 envelope”**（≈2× pack 字节，§5 #15）。

### 2.7 odb 读取路径：loose 优先、pack 回退

改动集中在 `Ccode_vcs_odb`（[code_vcs_odb.cpp](../../src/code/code_vcs_odb.cpp)，+5 行净增）：

1. **`has_object(sha)`**（[code_vcs_odb.cpp:817-823](../../src/code/code_vcs_odb.cpp)）：
   `!code_vcs_is_sha` → false；loose 文件存在 → true；否则
   `code_vcs_pack_has_object(this->repo_dir, sha)`（查 `objects.pack.idx`）。
   旧调用方（gc 可达性、remote 复制、checkout 守卫）语义扩展为“对象在 pack 里也算存在”，
   其余不变。
2. **`read_object(sha, blob)`**（[code_vcs_odb.cpp:1047-1071](../../src/code/code_vcs_odb.cpp)）：
   - 先走旧路径 `read_file(object_path(sha), blob, 64MiB+头)`——**完全不变的代码与错误文本**
     （超限仍报 `object too large: <sha>` 并返回；普通读失败才进入下一步）；
   - loose 成功 → 直接返回（**loose 永远优先**，pack 不遮蔽本地 loose）；
   - loose 失败 → `code_vcs_pack_read_object(this->repo_dir, sha, blob)`: 内部
     `code_vcs_pack_lookup` 要求 `objects.pack` 与 `objects.pack.idx` **都存在**、索引头合法
     （magic/version/count/文件大小）、对 40B 行裸文件二分、offset 在记录区界内；
     命中后打开 pack 读 41B 记录头（type/raw oid/`P`），校验 type 合法、`P ≤ 64 MiB`、
     **记录 oid == 请求 oid**，重建 `"<type> <size>\0<payload>"` 返回；
   - pack miss（文件/索引缺失、索引不合法、oid 不在索引、记录校验失败）→
     **保持旧错误** `vcs_error: object not found: <sha>`（stdout/stderr 文本不变）；
   - **读路径不校验 pack trailer、不重算对象 SHA-256**（与 git“读路径不做 fsck”一致；
     完整校验走 `vcs verify --pack`）。
3. **`read_object_any`/`read_blob_payload`/`flatten_tree`/`parse_commit` 等**：全部经由
   `read_object`，因此 `cat-file -t/-p`、`log`、`checkout`、`reset --hard`、`gc` 的可达性遍历
   **自动**能读 packed 对象，**零改动**；`remote` 的 `read_object` 也会回退（但 remote 扫描
   仍只列 loose，§2.8）。
4. **性能边界**：pack 回退每次调用重新 `fopen` idx/pack、二分 + seek，**没有 mmap/缓存**、
   索引不常驻内存（与 loose 每次 `fopen` 同级，暂不优化，§5 #9）。
5. **不变量**：loose 与 pack 同 oid 时**永远读 loose**（用户可用 unpack 修复 loose，pack 不遮蔽）；
   内容寻址前提不变：读到的字节重建后 oid 应等于请求 oid，verify 负责证明。

### 2.8 `--prune`、gc 与 remote 的边界

| 面 | P121 行为 | 说明 |
| --- | --- | --- |
| `pack --prune` | pack+idx 原子落盘成功 → 删除已打包 loose → 清空空 fan 目录 | loose 优先读取下，删除后读取自动走 pack（§2.7）；pack 失败不删 |
| `unpack --prune` | 全部对象校验并写回 loose 成功 → 删除 pack+idx | 反向恢复；unpack 失败不删 pack |
| `gc` | **不变**：仍只遍历/删除 loose；`has_object` 回退让它能**看见** packed 对象（可达性正确），但不删 pack、不 repack packed 对象 | [code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp) 零改动；packed-only 不可达对象不会被清（§5 #10） |
| `gc --dry-run` | 不变：`reachable` 计数含 packed 对象（经 odb 回退），`pruned` 只数 loose | 输出行零改动 |
| `remote fetch/push/clone` | **仍只扫描/复制 loose 文件**（[code_vcs_remote.cpp:332-384](../../src/code/code_vcs_remote.cpp)） | `pack --prune` 后远端读不到 loose，需先 `vcs unpack`（§5 #11，P122 #2 修） |
| 旧命令输出 | `cat-file`/`log`/`checkout`/`rev-parse`/`status`/`diff` 等 stdout 全部不变 | pack 回退只影响“对象从哪读”，不影响任何输出行 |

### 2.9 与 git pack 的差异与不互通原因

| 面 | git `.pack` + `.idx` v2 | 本 P121 `VSPK` + `VSPI` |
| --- | --- | --- |
| magic/版本 | `"PACK"` + u32be version=2/3 | `"VSPK"` + **u32le** version=1 |
| 文件命名 | `objects/pack/pack-<hash>.{pack,idx}`，pack-<hash> 为内容哈希 | `.code/objects.pack` + `.code/objects.pack.idx`，**固定单文件** |
| 字节序 | 大端（多字节字段） | **小端**，逐字节显式写入 |
| 对象头 | **变长** varint（type 3 位 + size 4/7/… 位） | **定长 41B**：1B type + 32B oid + u64 size |
| type 编号 | 1=commit 2=tree 3=blob 4=tag（6/7=delta） | 1=**blob** 2=tree 3=commit 4=tag（**无 delta 类型**） |
| 压缩 | 每对象 **zlib deflate** | **不压缩**（payload 原样） |
| delta | OFS_DELTA / REF_DELTA + copy/insert 指令流 | **无 delta**，每记录一个完整对象 |
| 对象顺序 | 受 delta 基对象依赖约束 | 既有记录在前 + 新 loose oid 升序，无依赖 |
| 对象 id | 默认 **SHA-1**（20B；SHA-256 仓才 32B） | **SHA-256**（32B，与 `.code` 全部 oid 一致） |
| 索引 | v2：magic/version + **fanout[256]** + 排序 oid + **CRC32 表** + 32 位 offset（+大偏移表） + 双 checksum | `"VSPI"` + version/count + count×(32B oid + u64 offset)，**无 fan-out/CRC/trailer** |
| 容器校验 | pack 尾 `H(header+entries)`（SHA-1/SHA-256）+ idx 内两 checksum + 逐条 CRC32 | pack 尾 **SHA-256(全部前缀字节)**；idx 从属于 pack，无自身 checksum |
| gc/repack | `git gc` → repack/prune/packed-refs/commit-graph | 仅显式 `vcs pack`/`unpack`；gc 不变、不 repack |
| 多 pack | 支持，`multi-pack-index`/`pack-*.rev` 等 | **不支持**（单文件；重新 pack 合并进同一文件） |

**不互通原因（四条，缺一不可）**：
1. **字节布局不同**：magic、大小端、定长 41B 记录头 vs 变长 varint、payload 是否 zlib；
   git 看到 `.code/objects.pack` 会因 magic 不是 `"PACK"` 直接拒绝（且路径本就不在 `.git` 下）。
2. **SHA 算法不同**：本引擎对象 id 是 SHA-256；git 默认 SHA-1。即使字节布局一样，
   oid 也无法互换（除非目标 git 仓是 `--object-format=sha256`，而本引擎的 tree/commit
   字节虽对拍过 git sha256 模式，存储容器仍完全不同）。
3. **没有 delta/zlib 实现**：git pack 的“读”以 inflate 与 delta 链为前提；
   本引擎的“读”以 raw payload 为前提，双方都不能解析对方的对象数据。
4. **没有 `.idx` v2 与多 pack/packed-refs**：git 的 pack 定位、校验、删除（repack/prune）
   是整套生态；本 P121 只有单文件 + 极简索引，不具备 git 的包管理语义。
- 因此 `.code` 与 `.git` **不能互相打开**：本引擎不承诺 git 兼容（P106 起就是如此），
  P121 也没有改变这一点；真实 git pack 只读翻译层是 P122 建议（§6 #4）。

### 2.10 分派、help、常量与输出契约

| 面 | P120 | P121 |
| --- | --- | --- |
| `run()` 业务分派 | 26（`init`…`gc`）+ help 分支 | **29**（+`pack`/`unpack`/`verify`；[code_vcs.cpp:147-149](../../src/code/code_vcs.cpp) 新增 3 条 `else if`） |
| 命令层 | — | 3 个一行式薄包装 `cmd_pack`/`cmd_unpack`/`cmd_verify`（[:1294-1309](../../src/code/code_vcs.cpp)，`return this->pack.cmd_xxx(args, *this)`；worker 内部自己做 `find_repo`） |
| `vcs help` | 54 行 printf | **58 行**（+4 行：pack 两行、unpack 一行、verify 一行；[:216-219](../../src/code/code_vcs.cpp)） |
| worker 值成员 | 10（odb…diff） | **11**（+`Ccode_vcs_pack pack`：[code_vcs.h:169](../../src/code/code_vcs.h)） |
| build 源列表 | 37 | **38**（`code_vcs_pack.cpp`） |
| 动作表 | `vcs` = `BIT20`、`CODE_ACTION_COUNT`=21 | **零改动**（不新增动作） |
| 常量 | `CODE_VCS_MAX_FILE`(64 MiB)/`CODE_VCS_MAX_PATH`(4096)/`CODE_VCS_MAX_DEPTH`(128) | 新增 13 个 `CODE_VCS_PACK_*` 宏（只在本模块使用）：`MAGIC "VSPK"`/`INDEX_MAGIC "VSPI"`/`VERSION 1u`/`HEADER 12u`/`INDEX_HEADER 12u`/`RECORD_HEADER 41u`/`TRAILER 32u`/`INDEX_ENTRY 40u`/`MAX_OBJECTS 1048576u`/`TYPE_BLOB 1u`/`TYPE_TREE 2u`/`TYPE_COMMIT 3u`/`TYPE_TAG 4u`（[code_vcs_pack.h:38-50](../../src/code/code_vcs_pack.h)）；payload 上限复用 `CODE_VCS_MAX_FILE` |
| 新增 stdout 行 | — | `vcs_pack=ok objects=N bytes=B path=…`、`vcs_unpack=ok objects=N`、`vcs_verify=ok objects=N source=loose|pack` |
| 错误行 | `vcs_error:` + 既有文本 | 新增 `not a repository (…)`（三命令各自守卫）、`no objects to pack`、`object store not found: <path>`、`pack not found: <path>`、`corrupt pack: <detail>`（含 `index missing`/`trailer checksum mismatch` 等）、`corrupt object: <oid>: <detail>`、`can not remove loose object: <path>`、`can not remove pack|pack index: <path>`、`can not replace loose object: <path>`；**旧错误文本全部不变** |
| 退出码 | 0 成功 / 1 失败 | 同上（pack/unpack/verify 均 0/1，无“结果值当状态码”） |
| `.code` 文件 | — | 新增 `objects.pack`/`objects.pack.idx`；`--prune` 删除 loose/pack；**旧文件字节不变** |

**`vcs help` 新增 4 行原文**（[code_vcs.cpp:216-219](../../src/code/code_vcs.cpp)）：

```text
  pack [--prune]          write every loose object into .code/objects.pack + objects.pack.idx
                          --prune deletes the packed loose files and the empty fan directories
  unpack [--prune]        restore every packed object as a loose object; --prune deletes pack+index
  verify [--pack]         verify loose object ids (default) or the pack header/index/offsets/trailer
```

- **输出契约**：P106–P120 的 26 个命令 stdout/stderr/退出码/对象 oid **冻结**；P121 只追加上述新行。
  `vcs help` 加 4 行属于“追加”，§4.3 的旧/新差分需把 help 步骤计入预期差异（或排除）。
- **`vcs` 动作不变**：旧 shell 层无改动；64 个壳类保持空壳（`code_pack` 壳仍是词表，
  真正实现是 `Ccode_vcs_pack` worker）。

### 2.11 行数预算 / 实现快照

| 文件 | P120 基线 | P121 实现快照（2026-12-01 05:57） | 变化 |
| --- | --- | --- | --- |
| `code_vcs_pack.h` | — | **124** | 新增（常量、读侧 free function、类声明/职责注释/3 个 cmd 入口/生命周期） |
| `code_vcs_pack.cpp` | — | **1,613** | 新增（LE 读写、容器/索引/记录/envelope、loose 枚举、temp+rename 写、整包校验、unpack、verify、guarded main） |
| `code_vcs.h` | 205 | **220** | +15（include、值成员、3 个 `cmd_*` 声明、P121 注释段、Not implemented 改写） |
| `code_vcs.cpp` | 1,297 | **1,324** | +27（3 条分派、3 个薄包装、4 行 help、`my_init`/`sync_repo` 接线与注释） |
| `code_vcs_odb.cpp` | 1,307 | **1,312** | +5（`has_object` pack 判断、`read_object` 回退、include 与注释） |
| 其余 19 个 vcs 文件 | 8,510 | **零改动** | 0 |
| **合计** | **11,319（22 文件）** | **13,103（24 文件）** | **+1,784** |
| build 源列表 | 37 | **38** | +`code_vcs_pack.cpp` |
| smoke `Check` | 568 | **573** | +5（§4.2，由 Lead 集成回填） |
| `vcs help` printf | 54 | **58** | +4 |
| 业务子命令 | 26 | **29** | +3 |

> 上表取自 pack-worker 落盘代码快照；Lead 集成时若再修补，以最终代码为准。
> 行数不是契约，`run()`/help/输出行才是契约。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**
> 输出（`<...>` 为字段占位）。示例用**独立临时仓库**（`%TEMP%`）演示，不影响共享产物。

### 3.1 `vcs pack`：loose → VSPK/VSPI

```bash
$ vcs init .
$ echo hello > a.txt
$ vcs add a.txt
$ vcs commit -m one
$ vcs pack
vcs_pack=ok objects=3 bytes=390 path=E:\tmp\repo\.code\objects.pack
```

- `objects` 是**合并后容器里的对象总数**（= 旧 pack 对象 + 本次新增；一个 add+commit 的仓库是
  blob/tree/commit 共 3 个）；`bytes` 是 `objects.pack` 文件字节数（含 12B 头与 32B trailer）；
  `path` 是 native 绝对路径。
- 生成文件：`.code\objects.pack`（VSPK）与 `.code\objects.pack.idx`（VSPI）。
- **不带 `--prune` 时 loose 全部保留**；再跑一次 `vcs pack` 会先完整校验旧 pack、把旧记录原样
  并入，并追加期间新增的 loose（不丢对象；`objects=` 计合并后的总数）。
- 空仓库（没有任何 loose）→ `vcs_error: no objects to pack` exit 1，不产生空 pack 文件。

### 3.2 `vcs pack --prune` + `cat-file` 的 pack 回退

```bash
$ vcs pack --prune
vcs_pack=ok objects=3 bytes=390 path=E:\tmp\repo\.code\objects.pack
$ vcs cat-file -p <blob-oid>
hello                                        # loose 已删，读取自动回退 objects.pack
$ vcs verify --pack
vcs_verify=ok objects=3 source=pack
$ vcs log                                    # 旧命令零改动，历史仍可读
```

- `--prune` 先原子落盘 pack+idx，**成功后才**删 loose；`cat-file`/`log`/`checkout` 等经
  `read_object` 的 pack 回退继续工作，输出与之前逐字节相同。
- 若删除 loose 失败（权限/占用），命令报 `vcs_error: can not remove loose object: <path>` exit 1——
  pack 已生效、loose 未删是安全中间态，重跑 `vcs pack --prune` 幂等补齐。

### 3.3 `vcs unpack`：VSPK/VSPI → loose

```bash
$ vcs unpack
vcs_unpack=ok objects=3
$ vcs verify
vcs_verify=ok objects=3 source=loose
$ vcs unpack --prune
vcs_unpack=ok objects=3                     # 全部写回后删除 objects.pack{,.idx}
```

- unpack **先整包校验、后逐对象写回**（结构 + envelope SHA-256 == oid），目标已存在且字节相同
  则跳过，不同则删除后原子重写（修复被篡改的 loose）。
- `--prune` 只在全部写回成功后删 pack+idx；失败不删（§2.5 #3/#4）。

### 3.4 `vcs verify`：loose / pack 双模式

```bash
$ vcs verify
vcs_verify=ok objects=3 source=loose         # 逐 loose 重算 SHA-256
$ vcs verify --pack
vcs_verify=ok objects=3 source=pack          # 校验 VSPK 头/trailer/索引/逐对象 oid
```

- 无参模式要求仓库存在但**不要求有 pack**（松散仓库也能校验）；
  `--pack` 模式要求 `objects.pack` 与 `objects.pack.idx` 同时存在。
- 两种模式都**只读**：不修复、不删除任何文件；修复走 `unpack`（§2.5 #2）。

### 3.5 错误场景

```bash
$ cd E:\tmp\empty_repo                       # vcs init 过、没有任何 loose
$ vcs pack
vcs_error: no objects to pack                # stderr；exit 1
$ vcs verify --pack
vcs_error: pack not found: E:\tmp\empty_repo\.code\objects.pack    # exit 1
$ vcs pack --bogus
vcs_error: unknown option: --bogus           # stderr；exit 1
vcs_error: usage: pack [--prune]             # 第二行 usage
$ cd E:\tmp\not_a_repo
$ vcs verify
vcs_error: not a repository (no .code directory from E:\tmp\not_a_repo)   # exit 1
$ ...把 objects.pack 中间一个字节异或后...
$ vcs verify --pack
vcs_error: corrupt pack: trailer checksum mismatch    # 实际 detail（§2.6）
$ vcs unpack
vcs_error: corrupt pack: index object count mismatch: ...   # exit 1，不写 loose、不删 pack
$ ...把 objects.pack 的 magic 改掉...
$ vcs cat-file -p <oid>
vcs_error: object not found: <oid>           # 读路径回退 miss 保持旧错误文本
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

```text
<!-- LEAD: build.ps1 / build_gen.ps1 0 error / 0 warning，38 源 -->
<!-- LEAD: smoke.ps1 pass=573 fail=0（568 旧断言零回归 + 5 条新断言） -->
<!-- LEAD: 旧/新 exe 差分（既有命令序列）差异=0；help 步预期 +4 行（58 行） -->
<!-- LEAD: action_diff 20/20/20、vcs_oracle.ps1 结果不变 -->
<!-- LEAD: capability 35/35/0/0；doc_links broken=0 -->
```

### 4.2 smoke：568 + 5 = 573

P121 新增 5 条 `Check`（已由 Lead 落盘 [smoke.ps1:1616-1626](../../ai/code-package/validation/smoke.ps1)，标签与断言如下；旧 568 条不变，合计 **573**）：

| `Check` 标签 | 落盘断言（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)） |
| --- | --- |
| `vcs pack` | `vcs pack --prune` 退出 0 且 `vcs_pack=ok objects=3 bytes=[0-9]+` |
| `vcs cat-file from pack` | loose 已删后 `vcs cat-file -t <HEAD>` 退出 0 且 `vcs_type=commit`（覆盖 **odb pack 回退**） |
| `vcs verify pack` | `vcs verify --pack` 退出 0 且 `vcs_verify=ok objects=3 source=pack` |
| `vcs unpack` | `vcs unpack` 退出 0 且 `vcs_unpack=ok objects=3`（loose 恢复） |
| `vcs verify corrupt` | 向 `objects.pack` 末尾追加 1 字节后 `vcs verify --pack` 退出非 0 且输出含 `corrupt pack` |

- 旧 568 条断言**逐字节不变**（P106–P120 冻结）；新增 5 条全部走新命令，不改旧行。
- `vcs verify` 无参（loose 模式）未单独加断言——它由 `vcs unpack` 后置检查与实现轮自测覆盖；
  P122 建议补 `pack→verify→unpack→verify` 往返矩阵（§6 #7）。

### 4.3 旧/新差分（预期差异仅限新命令与 help）

- P121 追加 3 条新旧命令、4 行 help；既有 26 命令的输出/退出码/对象 oid/旧 `.code` 文件字节
  预期**零差异**。差分方法沿用 [117 §4.3](117-p120-status-diff-workers.md)：
  旧 exe（P120 构建）与新 exe（P121 构建）跑同一命令序列（≥100 步，**不含**新子命令），
  逐字节比较 stdout/stderr/退出码/对象 oid；`vcs help` 步预期 stdout **+4 行**（58 行，其余行相同）。
- 重点覆盖：pack 前后 `cat-file`/`log`/`checkout`/`reset`/`gc`/`merge`/`rebase` 的旧行为；
  以及 `gc --dry-run`/`gc` 在 packed 仓库上的输出（应不变，§2.8）。

### 4.4 本文实测（doc-worker45 / pack-worker，2026-12-01）

- **P120 基线只读核对**：22 个 vcs 文件 **11,319 行**（`code_vcs.cpp` 1,297、`code_vcs.h` 205）；
  26 业务子命令 + help、help **54** 行、build 源列表 **37**、smoke `Check` **568**、
  `src/code` grep `VSPK|VSPI` = 0（P121 前）。
- **P121 实现快照只读核对（doc-worker45）**：`code_vcs_pack.h` **124**、
  `code_vcs_pack.cpp` **1,613**（splitlines 口径）、`code_vcs.h` 205→**220**、
  `code_vcs.cpp` 1,297→**1,324**、`code_vcs_odb.cpp` 1,307→**1,312**；24 文件 **13,103 行**；
  build/build_gen 各 +1 源（37→38）；`run()` 业务分派 **29**；`vcs help` **58** 行
  （[code_vcs.cpp:216-219](../../src/code/code_vcs.cpp) 实测 4 条新 printf）。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（`items=35`），
  `vcs-object-store` note 末尾为 `; P121 pack/unpack/verify`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01）。
- **doc_links（本文加入后）**：`doc_links=ok files=123 links=1690`（无 broken，本文实测，
  2026-12-01；Lead 集成后复查）。
- **实现轮自测（pack-worker，隔离临时副本/`%TEMP%`）**：
  (a) 独立编译（Zig clang `-std=c++11 -Wall -Wextra`，38 源，输出
  `%TEMP%\code_cli_p121.exe`，**未覆盖共享 `code_cli.exe`**）**0 error / 0 warning**；
  `code_vcs_pack.cpp`/`code_vcs_odb.cpp` 单独 `-c` 也 0 warning；
  POSIX 分支 `-DWINDOWS_OS=0 -DLINUX_OS=1` 单文件编译通过；
  (b) 自测脚本（`%TEMP%\p121_selftest.ps1`）**47 项全 PASS**：pack / pack --prune / unpack /
  unpack --prune / verify loose / verify --pack / 损坏 pack / 损坏 idx / 损坏 loose / trailer 损坏 /
  length 字段损坏 / 累积 pack / 空仓库 / 缺 pack / 坏选项 / 仓库外；`pack --prune` 后
  `cat-file -p/-t`、`log`、`checkout master`、`rev-parse HEAD`、`gc --dry-run`（reachable=3）正常，
  `reset --hard HEAD` 可从 pack 恢复工作区文件；
  (c) smoke 回归：临时 validation 副本 + 临时构建的 exe → `code-cli: pass=568 fail=0`
  （旧 568 条零回归；5 条新断言由 Lead 落盘 [smoke.ps1:1616-1626](../../ai/code-package/validation/smoke.ps1)，
  断言文本见 §4.2）；
  (d) 实测输出样例（3 对象仓库）：`vcs_pack=ok objects=3 bytes=390 path=<repo>\.code\objects.pack`、
  `vcs_unpack=ok objects=3`、`vcs_verify=ok objects=3 source=loose|pack`；
  损坏样例：`vcs_error: corrupt pack: trailer checksum mismatch`、
  `corrupt pack: object checksum mismatch: <oid>`、`corrupt pack: index not sorted at: <oid>`、
  `corrupt pack: index size mismatch …`；**实现轮自测期间**共享
  `ai/code-package/validation/code_cli.exe` 未被覆盖（当时仍是 P120 构建，mtime 5:47；
  Lead 集成时重建）。
- **未覆盖**：官方 build/smoke 与共享 `code_cli.exe` 覆盖由 Lead 执行（§4.1）；
  本文不做实现轮独立编译（实现轮由 pack-worker 完成，数字见上）；smoke 新增 5 条的最终标签/
  断言文本以 Lead 集成结果为准（§4.5 #2）。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**38 源**）；
2. `smoke.ps1` 官方运行结果：**pass=573 fail=0**（5 条新断言已落盘
   [smoke.ps1:1616-1626](../../ai/code-package/validation/smoke.ps1)，断言见 §4.2）；
3. 旧/新差分官方结果（既有命令 ≥100 步差异=0；help 步 +4 行）；
4. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
5. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
6. README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–117 §7 的 smoke 573、文档索引 01–118 统一回填；
7. commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p121`，Lead 决定是否推送）；
8. 实现轮如对契约做修补，以最终代码为准，§2.11 行数/§2.10 行号随之校准。

---

## 5. 限制（如实）

1. **无压缩**：VSPK 的 payload 原样存储，容器体积 = 12 + Σ(41+P) + 32，
   小对象场景比 git pack 大（git 用 zlib 通常 2–5 倍压缩）；P121 的收益是**文件数/目录项**
   从 O(对象数) 降到 2 个文件，而不是体积（§6 #1 的 stored-block 是第一步）。
2. **无 delta**：每个对象存全量 payload；同一文件多次提交的历史 blob 不共享数据，
   大文件多版本时 pack 体积按版本数线性增长（§6 #1/#5）。
3. **单 pack、无多 pack/multi-pack-index**：每次 `vcs pack` 都**重写整个 `objects.pack`**
   （写临时文件 → 原子 rename），对象总量大时 pack 命令耗时/临时空间 = 全量对象字节；
   不支持并行多 pack、`.rev`/`.mtimes`/bitmap。
4. **与 git 完全不互通**：magic/字节序/记录头/命名/SHA 算法/索引布局均不同（§2.9）；
   本引擎不能读 git `.pack`/`.idx`，git 也不能读 `.code`。P121 不承诺 `.git` 互读。
5. **pack 不做 oid 校验**：只校验 envelope 结构，不重算 SHA-256；一个“结构合法但内容被篡改”
   的 loose 对象可被打进容器，直到 `vcs verify --pack` 才暴露（这是职责分离，不是漏洞：
   损坏对象在读取时也不会被静默当正确——旧读取路径本就不校验，verify 是显式入口）。
6. **索引无 fan-out/CRC/自身 checksum**：查找是 40B 行二分（N 大时每次 O(log N) 次随机读）；
   索引损坏只能通过 pack trailer + 结构校验间接发现，没有独立 CRC 快速定位。
7. **verify 是 O(对象总字节) 的重活**：要逐对象重算 SHA-256 且读全量 payload；
   大仓库/大对象（单对象上限 64 MiB）时耗时与内存随体积线性增长。
8. **pack 的对象选取不做可达性筛选**：`vcs pack` 收**全部 loose**（含不可达对象），
   不会顺手 prune 不可达对象；可达性清理仍归 `gc`（gc 只删 loose，不删 packed 对象，§2.8）。
9. **读取路径无缓存/无 mmap**：pack 回退每次 `fopen` idx+pack、二分、seek；
   与 loose 每次 `fopen` 同量级，未做 pack 句柄缓存或索引常驻（§6 #5）。
10. **gc 不感知 packed 对象**：packed-only 的不可达对象永远不会被 gc 删除；
   也不存在“pack 年龄宽限/repack”语义；`gc` 输出行不变（P119 契约冻结）。
11. **remote 仍只传 loose**：`fetch`/`push`/`clone` 扫描 `.code/objects/<2>/<62>`，
   看不到 `objects.pack`；`vcs pack --prune` 后远端**只能看到 0 个对象**（refs 仍会被写），必须先 `vcs unpack` 才能被远端读取
    （§2.8；P122 #2 修）。
12. **verify 无参只看 loose**：`pack --prune` 后的仓库没有 loose，`vcs verify` 会输出
    `vcs_verify=ok objects=0 source=loose`（“全部通过”但其实什么都没检查）；
    容器完整性必须显式 `vcs verify --pack`（§6 #6 建议加 `--loose/--all`）。
13. **平台限制沿 P106–P120**：Windows 分支实测、Linux 分支只编译未运行；
    长路径（未用 `\\?\`）、非 ACP 字符、UNC 路径在部分操作可能失败；单对象 64 MiB、
    路径 4096、递归深度 128 的既有上限不变。
14. **pack 的内存峰值 = 新增 loose 对象总字节**：`cmd_pack` 先把所有待新增 loose 的 payload
    读进 `std::vector<code_vcs_pack_new_object>`（[code_vcs_pack.cpp:1219-1329](../../src/code/code_vcs_pack.cpp)），
    再统一写临时 pack；因此峰值内存 ≈ Σ新增对象 payload（单对象 ≤64 MiB，但**总量无上限**）。
    大仓库（数万对象/GB 级 loose）可能 OOM，需要流式/分批写入（§6 #5）。
15. **SHA-256 助手走临时文件（磁盘放大）**：仓库里 `CfileHash::sha256_hex` 只接受文件路径，
    所以 pack 写 trailer、verify 逐对象重算、unpack 校验都把字节先 spool 到 `%TEMP%` 的临时文件
    （[code_vcs_pack.cpp:509-669](../../src/code/code_vcs_pack.cpp)）：`verify --pack` 的 TEMP
    写入量 ≈ pack 前缀一份 + Σ对象 envelope 一份（≈2× pack 字节）；`pack` 也要把临时 pack
    整体读一遍求 trailer（≈2× pack 读写）。大仓库 verify/pack 的磁盘 I/O 明显高于理论值
    （需实测确认具体倍数）。**仓库本身只读**，临时文件失败路径有清理。
16. **单 pack 对象数上限 1,048,576**（`CODE_VCS_PACK_MAX_OBJECTS`）：超过时 pack 报
    `too many objects in one pack|index`、头解析报 `object count too large` exit 1；
    这是 u32 count 与安全上限的双重约束（§6 #5 多 pack 解决）。
17. **两次 rename 之间的失败窗口不回滚**：pack 与 idx 是两次独立 rename
    （[code_vcs_pack.cpp:1345-1357](../../src/code/code_vcs_pack.cpp)），若 pack rename 成功、
    idx rename 失败，会留下**新 pack + 旧 idx** 的不一致对（命令报错 exit 1 但不恢复旧 pack）；
    下一次 `pack`/`unpack`/`verify --pack` 会报 `corrupt pack: …`。此时人工恢复方式：
    用 `verify` 定位、必要时删除 `objects.pack{,.idx}` 后从 loose/unpack 重建（§6 #6 建议加恢复命令）。
    崩溃/断电也可能在 `.code/` 留下 `objects.pack_<pid>_<n>.tmp` 临时文件（读路径不认这些名字，
    不影响正确性，只是占空间，需手动清理）。
18. **每次 pack 都要完整校验旧 pack**：既有 pack 必须通过 `code_vcs_pack_verify_file` 才能并入
    （[code_vcs_pack.cpp:1266-1291](../../src/code/code_vcs_pack.cpp)），因此增量 pack 的耗时 =
    校验整个旧 pack（O(pack 字节)，且按 §5 #15 有 TEMP 放大）+ 写新容器；对象多时“小增量”
    也会越来越慢（§6 #3 的 repack 设计要一并解决）。
19. **pack-only 仓库不能原地重 pack**：`pack` 先枚举 loose，**没有 loose 直接报
    `no objects to pack`**（[code_vcs_pack.cpp:1261-1265](../../src/code/code_vcs_pack.cpp)），
    即使已有合法 pack；`pack --prune` 之后想再 pack 必须等有新对象，或先 `unpack`。
20. **本轮不落 SQL / 不改动作表**：不新增 `code_v3_*` 表、不联动 tree/opt 工具；
    `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳；`code_pack` 壳仍是词表。
21. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–117 §7 的 smoke 573、
    capability note、文档索引 01–118 由 Lead 集成时统一回填（本文写域外）。

---

## 6. P122 建议

1. **zlib stored-block 压缩（最小一步）**：在 VSPK 记录头加 1B flags/压缩方式字段
   （VSPK v1 已留 version 演进位；或 v2），对 payload 用 **deflate stored block**
   （BTYPE=00，逐块拷贝 + 4B LEN/NLEN）包成 zlib 流（2B 头 + stored 块 + 4B adler32），
   换来“格式上兼容 zlib 读取器、体积不变但为真 deflate 铺路”；下一步再上 fixed/dynamic Huffman
   或引第三方 zlib（若允许）。
2. **remote 的 pack 传输 + refspec/tag（P118/P119 顺延）**：`fetch`/`push`/`clone` 在扫描
   loose 之外识别 `objects.pack`，直接复制/合并 pack（或 unpack 到对方 loose）；
   同时补 `.code/config` 的 `remote.<name>.fetch` refspec、tag 传输（`--tags`/`refs/tags/*`）、
   `fetch --prune`、`pull`、`push --force-with-lease`——这些在 [117 §6 #2](117-p120-status-diff-workers.md)
   已排过队，P121 的 pack 让 remote 必须先解决“容器怎么搬”。
3. **gc 集成 pack/repack**：把可达 loose 收敛进 `objects.pack`（等价 `git repack`）、
   packed 不可达对象的清理（需要重写 pack/索引）、`count-objects -v` 统计（loose/pack/大小）、
   `gc.pruneExpire` 宽限期、`.code/gc.lock` 并发保护、`gc --auto` 阈值；gc 输出行只能**追加**。
4. **真实 git pack 只读翻译层**：解析 git `.pack`/`.idx` v2（先 stored-block，后 full inflate；
   OFS/REF delta 链 + 深度上限），把 git SHA-1（或 sha256 仓）对象映射到内部读取接口，
   仅**只读**、不写；用于 `read-tree`/`ls-files` 之后的 `.git` 读路径与 `vcs_oracle` 扩展。
5. **容器增强**：VSPK v2 加 delta（复用同一对象库的相似 blob 或“同树相邻”）、
   `multi-pack-index`/多 pack、VSPI fan-out + CRC32（大 N/坏区定位）、`verify --verbose`
   （逐对象行/`--stat`）、`unpack --pack <id>`、`pack --reachable/--all` 选择、mmap/句柄缓存读加速。
6. **命令面增强**：`vcs count-objects`、`vcs repack`、`vcs verify --loose/--all`、
   `vcs pack --max-bytes`；输出行只**追加**，旧行冻结（AGENTS §6/104 §5.1 同口径）。
7. **单测/对拍固化**：把 5 条 smoke 扩成 pack→verify→unpack→verify 的往返断言、
   损坏点（头/记录/idx/trailer 各改一字节）矩阵写进 `CODE_VCS_PACK_TEST` guarded main 或
   `ai/code-package/validation/` 新脚本；`vcs_oracle.ps1` 加 `.code` 容器一致性检查（无 git 则 skipped）。
8. **配置/文档产品化**：`.code/config` 增加 `pack.*`（压缩开关/上限）、help 补 pack 段落；
   README/DEVELOPER-GUIDE/AGENTS 的“不支持 packfile”表述在 P121 后需改为
   “支持自研 VSPK，不支持 git pack”（由 Lead 集成时统一）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P121**（自研 VSPK/VSPI 容器 + `vcs pack`/`unpack`/`verify` + odb loose 优先/pack 回退；**不实现 git pack、不压缩、无 delta**） |
| 新增（文档） | `doc/code-database/118-p121-pack-verify.md`（本文，doc-worker45，task-116） |
| 新增（实现，写域外） | [code_vcs_pack.h](../../src/code/code_vcs_pack.h) **124 行**、[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) **1,613 行**（splitlines 口径；pack-worker 落盘） |
| 修改（实现，写域外） | [code_vcs.h](../../src/code/code_vcs.h) 205→**220**、[code_vcs.cpp](../../src/code/code_vcs.cpp) 1,297→**1,324**（值成员 + 3 分派 + 3 薄包装 + help 4 行 + 接线）、[code_vcs_odb.cpp](../../src/code/code_vcs_odb.cpp) 1,307→**1,312**（read_object 回退 / has_object pack 判断）、[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（各 +1 源，37 → 38） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P121 pack/unpack/verify`（条目 35 不变） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker45 实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=123 links=1690`（doc-worker45 实测，无 broken；Lead 集成后复查） |
| smoke | **568 → 573**（+5：`vcs pack`、`vcs cat-file from pack`、`vcs verify pack`、`vcs unpack`、`vcs verify corrupt`；旧 568 零回归） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，38 源 -->` |
| 旧/新差分 | `<!-- LEAD: 既有命令 ≥100 步差异=0；help 步预期 +4 行（58 行） -->` |
| action_diff | `<!-- LEAD: 20/20/20 不变 -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | **build 0/0（38 源，隔离 exe）、selftest 47/47 PASS、smoke 568/568、POSIX 分支编译通过**（pack-worker，`%TEMP%` 隔离；共享 `code_cli.exe` 未覆盖） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；P120 基线 05:47 快照；P121 实现 05:53–05:57 落盘并自测；官方门禁由 Lead 集成回填 |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p121`（Lead 决定是否推送） |

---

## 附录 A：VSPK/VSPI 字节布局速查（校验清单）

```text
objects.pack
  0       "VSPK"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B
  12      记录#0: 1B type | 32B oid | u64le P | P payload   (41+P)
  ...     记录#1..#N-1 首尾相接
  size-32 32B SHA-256(字节[0, size-32))    trailer
  恒等式  size == 12 + Σ(41+P_i) + 32

objects.pack.idx
  0       "VSPI"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B（== pack count）
  12      N × (32B oid | u64le offset)     40B/条，oid 32B 原始字节严格升序
  size    12 + 40*N                         无 trailer

校验顺序（verify --pack）
  1. 文件存在且互配（pack 与 idx 成对）
  2. VSPK magic/version/count；VSPI magic/version/count
  3. pack 尾 trailer == SHA-256(pack[0, size-32))
  4. idx oid 严格升序无重复；offset 首条 == 12
  5. offset 升序后与记录布局连续一致（41+P 累加，末条结束 == size-32）
  6. 逐记录 type∈1..4、oid==idx oid、P 与实际布局一致
  7. 逐对象 SHA-256("<type> <P>\0<payload>") == oid
```
