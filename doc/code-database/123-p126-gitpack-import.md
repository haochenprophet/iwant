# 123 P126：git pack 只读导入翻译层（.git SHA-1 pack/idx v2 → .code SHA-256 对象）

> **轮次**：P126 = P125（[122-p125-gate-recovery.md](122-p125-gate-recovery.md)）之后的主线轮：
> 把真实 git 仓库的 `.git/objects/pack/*.idx` + `*.pack`（**SHA-1 世界**）**只读**翻译成 C++ `code`
> 包的 **SHA-256** 对象存储（`.code`），让 P106–P125 的 vcs 只读能力（cat-file / log / rev-list /
> checkout / status / diff）能消费真实 git 历史，而**永不写 `.git/`**。
> **任务**：P124 冻结的 VSPK v3 容器（[121-p124-deflate.md](121-p124-deflate.md)）与 git pack
> 不互通；P125 建议 §5.1 给出「git pack 只读翻译层」的读侧清单。本轮落地
> `Ccode_vcs_gitpack` worker + `vcs import-git <git-dir> [--dry-run]`：idx v2 逐字段解析、pack 头与
> 对象头 varint、OFS/REF_DELTA 重建、tree/commit/tag 引用翻译（20B→32B / 40 hex→64 hex）、
> `import.map` 持久化、`refs/imported/*` 与 `imported/HEAD` 写入、既有 HEAD/`refs/heads/*` 不覆盖。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json)
> 只在 `vcs-object-store` 的 note 末尾追加 `; P126 git pack import`（条目数 **35 不变**）。
> `src/code/code_vcs_gitpack.*`、`code_vcs_pack.*`、`code_vcs.*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 gitpack-worker 与 Lead 持有，
> 本文只读校准（源码快照 **2026-12-01 07:36–07:42**）；**不执行任何 git 写操作**。
> **证据**：`gitpack.h` **94 行** / `gitpack.cpp` **2,504 行**（07:36/07:42）；
> `code_vcs_pack.h` **180 行**（+12，新增 `inflate_zlib`）、`code_vcs_pack.cpp` **2,972 行**（+22）；
> `code_vcs.h` **274 行**（+13）、`code_vcs.cpp` **1,352 行**（+13，接线 `import-git`）；
> [build.ps1:52](../../ai/code-package/validation/build.ps1) 新增 `code_vcs_gitpack.cpp`（**38 → 39 源**）；
> `vcs help` 的 printf 行 **66 → 67**（加 1 行 `import-git` 说明）。
> 并以上述最终构建（`code_cli.exe` 2026-12-01 07:53:39，1,912,832 B）在临时 **git 2.45.2** 仓库
> 完成端到端实测：7 对象/4 refs 导入、重复导入稳定、既有 `.code` HEAD 不覆盖、坏包写前拒绝（§3/§4.4）。
> **输出契约**：P0–P125 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；本轮只**新增** 1 个源文件对、1 个子命令、1 行 help、5 条 smoke 断言
> （584 → **587**）、capability 35 条不变。`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。

---

## 0. 结论摘要

1. **只读翻译层成立**：新增 [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)（94 行）/
   [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp)（2,504 行）与子命令
   `vcs import-git <git-dir> [--dry-run]`。读侧只打开 `.git` 下的 `*.idx`/`*.pack`/`packed-refs`/`HEAD`，
   写侧只写 `<repo>/.code/`；`.git` 一个字节都不写。
2. **先校验、后落盘**：idx v2 的 magic/version/fan-out/oid 升序/CRC32/32+64 位 offset/两个 SHA-1
   与 pack 的 magic/version/对象数/trailer SHA-1/入口偏移连续/逐对象 CRC32 **全部**在第一次写对象前
   校验完；损坏的 pack/idx 报 `vcs_error: invalid git pack: <detail>` 退出 1（§2.2/§2.9）。
3. **pack 对象头是 git 自己的 varint**：首字节 `bit7=续位`、`bits6-4=type`、`bits3-0=size 低 4 位`，
   后续每字节 7 位递推；type 1/2/3/4 为 commit/tree/blob/tag，6/7 为 OFS_DELTA/REF_DELTA。
   zlib 流边界由**相邻对象 offset** 切出，不靠“读完为止”猜测。
4. **P124 inflate 直接复用**：把 P124 内部 `code_vcs_pack_zlib_inflate` 泛化为
   `size_known` 参数并公开 `Ccode_vcs_pack::inflate_zlib`（[code_vcs_pack.h:160-169](../../src/code/code_vcs_pack.h)/
   [code_vcs_pack.cpp:1038-1055](../../src/code/code_vcs_pack.cpp)）：stored/fixed/dynamic 三种 BTYPE、
   zlib 头、adler32、**整段输入必须恰好消费**；输出上界 `min(in × 13108 + 64, 1 GiB)`。
5. **delta 两种基址都支持**：OFS_DELTA 用 git 的负偏移 varint（`((v+1)<<7)|(c&0x7f)`）定位同 pack
   内更早的入口；REF_DELTA 用 20 字节基对象名在**全部 pack** 的对象表里查找（跨 pack 也成立）。
   delta 负载 = 两个 varint（base size/result size）+ copy/insert 指令；深度上限 **1024**、环检测、
   结果 ≤64 MiB、总解码 ≤1 GiB（§2.5）。
6. **翻译规则**：blob payload **逐字节不变**；tree 每条 `<mode> <name>\0` 后的 **20B oid → 32B**
   （mode/name 原样，顺序不动）；commit 的 `tree `/`parent ` 行 **40 hex → 64 hex**，其余 header
   （author/committer/encoding/gpgsig 续行）与 message 原样；tag 的 `object ` 行映射、`type ` 必须与
   目标对象类型一致；最后按 `<type> <len>\0<payload>` 重建信封重算 **SHA-256 oid**（§2.6）。
7. **自底向上**：递归翻译保证 tree 先于父 tree/commit、parent 先于子 commit、tag 目标先于 tag；
   状态机 0/1/2 同时做依赖环检测。`import.map` 以 `<40 hex sha1> <64 hex sha256>`（sha1 升序、
   原子重写）持久化；重复导入时 map 命中且 loose 文件存在的对象**不重译**，objects 计数保持平稳（§2.7）。
8. **引用面**：先读 `.git/packed-refs` 再走 loose `refs/heads`、`refs/tags`（loose 覆盖 packed）；
   分支写 `.code/refs/imported/<branch>`、标签写 `.code/refs/imported/tags/<tag>`，另写兼容 ref
   `.code/refs/heads/imported/<branch>`（**不覆盖**，值不同只 warn）；`.code/imported/HEAD` 记录
   `ref: refs/imported/<默认分支>`（或 detached oid / 兜底 master）。**既有 `.code/HEAD` 与
   `refs/heads/*` 永不覆盖**；只有本命令新建 `.code` 时才把新 HEAD 指向导入分支（§2.8）。
9. **输出只有两类**：正常
   `vcs_import_git=ok objects=N trees=T commits=C tags=G refs=R map=<path>`，
   `--dry-run` 为 `vcs_import_git=ok objects=N dry_run=1`（不写一个文件）。失败统一
   `vcs_error: ...` 退出 1；usage/未知选项/非 git 仓库/无 pack/链接工作树/损坏 pack 都在写之前失败。
10. **命令面最小增量**：`vcs` 子命令 30 → **31**（`import-git`），help printf 66 → **67** 行；
    动作表/枚举/`CODE_ACTION_COUNT`/壳类数量不变；build 源列表 38 → **39**
    （[build.ps1:52](../../ai/code-package/validation/build.ps1)）。smoke 预计 **584 + 5 = 587**。
11. **规模**：vcs 相关文件 24 → **26**，P124 基线 15,027 行 → **17,685 行**
    （`gitpack.cpp/h` 2,598 + `pack` +34 + `code_vcs` +26）；`import-git` 的解析、delta、翻译、
    refs、map 全在一个 worker 内，未改动 P121–P124 的 pack 容器读写行为（§2.10）。
12. **限制（先写在前面）**：只读导入、**不做反向导出**；不支持 git `replace` refs、loose `.git`
    对象（须先 `git gc`/`git repack`）、multi-pack-index/bitmap/alternates/commit-graph、reflog/config
    导入、remote refs、自动 checkout；多 pack 按**全量逐个解码**（无 bitmap 子集），大 pack 全量入内存
    （pack ≤512 MiB、单对象 ≤64 MiB、总解码 ≤1 GiB）；无 SHA-1 碰撞防护。详见 §5。
13. **文档轮端到端实测通过**：用 P126 构建（`code_cli.exe` 07:53:39）在临时 git **2.45.2** 仓库上
    导入 7 对象/4 refs；commit 的 tree/parent 映射与 author/committer/message 保真、2/2 blob 逐字节
    一致、4/4 refs 映射正确；`--dry-run` 不建 `.code`；既有 `.code` 的 HEAD/master 未被覆盖；
    坏 pack 写前 `exit 1`；`checkout imported/master` 后可 `log` 出 2 个导入 commit（§3/§4.4）。

---

## 1. 背景

### 1.1 P124 之后：VSPK v3 压缩有了，和 git 仍不互通

P124 给 `.code` 的 pack 容器升到 **VSPK v3**：每条记录一个真实 zlib 流（stored/fixed/dynamic 全解码），
容器 `12 + Σ(49+C) + 32` 字节。但容器层与 git pack **不互通**（[121 §1.2/§5 #5](121-p124-deflate.md)）：

| 面 | git pack/idx | `.code`（P121–P124 VSPK/VSPI） |
| --- | --- | --- |
| 文件布局 | `objects/pack/pack-<sha>.pack` + 同名 `.idx`，可多对 | 固定单文件 `objects.pack` + `objects.pack.idx` |
| 头 | `PACK` + BE version + BE 对象数 | `VSPK` + **LE** version + LE 对象数 |
| 对象头 | 变长 type/size varint + OFS/REF delta | 固定 49B 记录头（type/oid/P/C）+ 每对象独立 zlib 流 |
| 对象命名 | **SHA-1**（20B，idx 内 20B 排序） | **SHA-256**（32B，VSPI 内 32B 排序） |
| 索引 | idx v2：256 fan-out + oid 表 + CRC32 + 32/64 位 offset + 两个 SHA-1 | VSPI：固定 40B 条目（oid+offset），无 CRC/fan-out |
| delta | OFS_DELTA / REF_DELTA 链 | 无 delta |
| 完整性 | 每对象 CRC32 + pack trailer SHA-1 + idx SHA-1 | 每对象 envelope SHA-256 + pack trailer SHA-256 |

结论：**zlib 流本身可以互解**（P124 已验证 git loose 流能被 C++ inflate），但容器/命名/索引层面
必须有一层**翻译**，而且两边的对象名不是同一个哈希（§1.2）。

### 1.2 两个 oid 世界：git 20B SHA-1 vs iwant 32B SHA-256

两边对象模型一致的部分是信封：`<type> <decimal size>\0<payload>`；不一致的是**对象名**：

| 对象 | git（SHA-1 世界） | `.code`（P106 起 SHA-256） |
| --- | --- | --- |
| blob | `SHA-1("blob <n>\0" + bytes)` 40 hex | `SHA-256(同一信封)` 64 hex |
| tree payload | 每条 `<mode> <name>\0` + **20B 原始 oid** | 每条 `<mode> <name>\0` + **32B 原始 oid** |
| commit payload | `tree <40 hex>` / `parent <40 hex>` | `tree <64 hex>` / `parent <64 hex>` |
| tag payload | 首行 `object <40 hex>` + `type <name>` | `object <64 hex>` + `type <name>` |

因此导入不是“换一种压缩存同一批字节”，而是**内容翻译**：tree/commit/tag 的 payload 内引用必须
改为映射后的 32B/64 hex 值，payload 长度随之变化，最后按新 payload 重算 SHA-256 作为 `.code` 对象名。
blob 的 payload 不变，但它的 `.code` 名字仍是 SHA-256（与 git 的 SHA-1 名一一映射，映射持久化在
`import.map`）。

### 1.3 为什么是「只读导入」而不是「双向互通」

- **安全边界**：`.git` 是用户真实仓库；任何写回（pack 重写、ref 移动）都会破坏 git 语义与用户数据。
  本轮只读 `.git`、只写 `.code`，失败最多留下 `.code` 内部分对象（内容寻址，可重跑补齐）。
- **语义边界**：`.code` 的 oid 是 SHA-256，git 的 oid 是 SHA-1，无法把 SHA-256 历史“原样”推回 git；
  反向导出需要重新映射/重打包，是独立问题（§6）。
- **验收边界**：P125 已经冻结「24 个 vcs 文件、584 条断言、38 源、help 66 行」；P126 只新增
  worker + 子命令，不动既有行为，门禁增量可审计（+1 源、+5 断言、+1 help 行）。

### 1.4 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读** | `.git/objects/pack/*.idx`（v2）与匹配 `*.pack`；`.git/packed-refs`；`.git/refs/heads/**`、`.git/refs/tags/**`；`.git/HEAD` |
| **校验** | idx/pack 全部字段、SHA-1 校验和、fan-out、oid 升序、CRC32、offset 连续、入口 varint、zlib 流、delta 链与依赖存在性、tree/commit/tag 结构 |
| **写** | `.code/objects/<2>/<62>`（翻译后的 SHA-256 loose 对象）、`.code/import.map`、`.code/refs/imported/**`、`.code/refs/heads/imported/**`、`.code/imported/HEAD`；新建 `.code` 时写 `.code/HEAD` |
| **不做** | 写 `.git`、反向导出、git loose 对象、multi-pack-index/bitmap/alternates/commit-graph、replace refs、reflog/config/remote refs 导入、自动 checkout、SHA-1 碰撞防护 |

---

## 2. 设计

### 2.1 文件布局与类图（P126 实现面；行数以落盘为准）

| 文件 | 行数 | P126 角色 |
| --- | --- | --- |
| [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h) | **94** | 契约注释（读侧 idx/pack、翻译、refs、输出）+ `class Ccode_vcs_gitpack`（`cmd_import_git`） |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | **2,504** | SHA-1/SHA-256/CRC32、idx/pack 解析、delta、tree/commit/tag 解析与重写、refs、import.map、命令 |
| [code_vcs_pack.h](../../src/code/code_vcs_pack.h) | **180**（+12） | 新增公开 `int inflate_zlib(const std::string &in, std::string &out, std::string &err)`（[:160-169](../../src/code/code_vcs_pack.h)） |
| [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) | **2,972**（+22） | `code_vcs_pack_zlib_inflate` 增 `size_known` 参数（容器路径仍按 P 精确），公开 `inflate_zlib`（[:1038-1055](../../src/code/code_vcs_pack.cpp)） |
| [code_vcs.h](../../src/code/code_vcs.h) | **274**（+13） | `#include "code_vcs_gitpack.h"`（[:16](../../src/code/code_vcs.h)）、P126 契约注释（[:184-194](../../src/code/code_vcs.h)）、成员 `Ccode_vcs_gitpack gitpack`（[:221](../../src/code/code_vcs.h)）、`cmd_import_git`（[:260](../../src/code/code_vcs.h)） |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,352**（+13） | `sync_repo` 发布 cwd/repo（[:97-99](../../src/code/code_vcs.cpp)）、`run` 分派 `import-git`（[:154](../../src/code/code_vcs.cpp)）、help 行（[:233](../../src/code/code_vcs.cpp)）、`cmd_import_git` 薄委托（[:1331-1338](../../src/code/code_vcs.cpp)） |

`Ccode_vcs_gitpack` 与其它 worker 同构：`Object` 派生、`name/alias`、三个路径字段由
`Ccode_vcs::sync_repo` 发布；命令对象只做参数校验与转交，真活全在 worker 内。

### 2.2 `.idx` v2 逐字段与校验项

文件布局（**全部大端**，`N` = 对象数，`L` = 64 位 offset 表条目数）：

| 偏移 | 大小 | 字段 | 校验（[code_vcs_gitpack.cpp:782-909](../../src/code/code_vcs_gitpack.cpp)） |
| --- | --- | --- | --- |
| 0 | 4 | magic `FF 74 4F 63` | `invalid git pack index magic` |
| 4 | 4 | version = **2** | 只接受 2（`unsupported git pack index version`） |
| 8 | 1,024 | 256 × u32 fan-out（累计计数） | 逐桶重算：`seen`（首字节 ≤ fan 的对象数）必须等于表值（`fan-out table mismatch`） |
| 1,032 | 20·N | SHA-1 oid 表，**严格升序** | 逐项比较前项（`object names are not strictly ascending`） |
| 1,032+20N | 4·N | CRC32 表 | 与 pack 入口字节的 CRC32 逐项对拍（§2.3） |
| 1,032+24N | 4·N | 32 位 offset 表 | 见下方 32/64 位规则 |
| 1,032+28N | 8·L | 64 位 offset 表 | 被引用的下标必须 < L，且值必须 ≥ 2^31（`large offset is not above 2 GiB`） |
| size−40 | 20 | pack 的 SHA-1 | 必须等于 pack trailer（`index does not name the pack`） |
| size−20 | 20 | idx 的 SHA-1 | `SHA-1(idx[0, size−20))` 自校验（`checksum mismatch`） |

文件大小恒等式：`size = 1,032 + 28N + 8L + 40`；代码用
`fixed = 1,032 + 28N + 40`、`L = (size − fixed)/8` 反推，`(size−fixed) % 8 != 0` 或 size 过小直接拒绝
（[:833-841](../../src/code/code_vcs_gitpack.cpp)）。对象数上限复用
`CODE_VCS_PACK_MAX_OBJECTS = 1,048,576`。

**32/64 位 offset 规则**（[:861-882](../../src/code/code_vcs_gitpack.cpp)）：32 位表项最高位
（`0x80000000`）为 1 时，低 31 位是 64 位表的**下标**；否则 32 位表项本身就是 offset。
被引用的 64 位值必须 ≥ 2^31（git 规范：大 offset 只用于放不下的情况），否则判损坏。

### 2.3 `.pack` 头与对象头 varint

`.pack` 布局（**全部大端**，与 VSPK 的小端相反）：

| 偏移 | 大小 | 字段 | 校验（[code_vcs_gitpack.cpp:1014-1136](../../src/code/code_vcs_gitpack.cpp)） |
| --- | --- | --- | --- |
| 0 | 4 | `"PACK"` | magic 不符 → `invalid git pack magic` |
| 4 | 4 | version | 接受 **2**；**3** 按相同布局容忍（`unsupported git pack version`） |
| 8 | 4 | 对象数 | 必须等于 idx 的 `N`（`object count ... does not match the index count`） |
| 12…size−20 | — | 逐对象入口（见下） | offset 必须从 12 开始、严格递增、连续覆盖到 `size−20` |
| size−20 | 20 | pack 的 SHA-1 | `SHA-1(pack[0, size−20))` 自校验，并等于 idx 记录的 pack SHA-1 |

**入口边界**：把 idx 的 offset 升序排序后，第 `i` 个入口的数据区
`[offset_i, offset_{i+1})`（最后一个到 `size−20`）。这样每个入口的 varint 头、delta 基址和
zlib 流都在**已知字节区间**内，读取端不依赖“流自己结束”。

**对象头 varint**（[:922-1004](../../src/code/code_vcs_gitpack.cpp)）：

```
首字节 c:
  bit7      = 是否有后续字节
  bits6-4   = type（1 commit / 2 tree / 3 blob / 4 tag / 6 OFS_DELTA / 7 REF_DELTA；0、5、>7 非法）
  bits3-0   = size 低 4 位
后续字节 c: size |= (c & 0x7f) << (4 + 7×i)，直到 bit7=0；shift ≥64 → overflow
```

- OFS_DELTA 紧跟**负偏移 varint**：`d = c&0x7f; while c&0x80: d = ((d+1)<<7)|(next&0x7f)`；
  `base_offset = entry.offset − d`，必须 `0 < d ≤ offset`；在 pack 的 offset 表里二分查找（[:1247-1266](../../src/code/code_vcs_gitpack.cpp)），
  基对象必须位于当前入口之前。
- REF_DELTA 紧跟 **20 字节基对象 SHA-1**，在 `ctx.objects`（全部 pack 的并集）里查找，允许跨 pack。
- `size` 是**解压后的负载长度**：普通对象即 payload 长度；delta 对象是 **delta 指令流**长度
  （不是重建后的对象长度），重建结果长度在 delta 头里另有 varint。
- 逐入口 `CRC32(入口字节[offset, data_end))` 必须等于 idx 的 CRC32 表项；入口字节含 varint 头/
  delta 基址/zlib 流，但不含下一个入口。
- 上限：pack 文件 ≤ **512 MiB**、单对象（解压后/重建后）≤ **64 MiB**
  （`CODE_VCS_MAX_FILE`）、单次导入总解码 ≤ **1 GiB**。

### 2.4 三种 BTYPE：直接复用 P124 inflate

P124 的 inflate 已经支持 stored（BTYPE=00）/fixed（01）/dynamic（10）三种块、zlib 头
（CM=8、CINFO≤7、FCHECK、FDICT=0）、adler32 与块结构校验（[121 §2.5](121-p124-deflate.md)）。
P126 需要的是**“长度未知”的流式入口**（git pack 的 zlib 流没有显式长度，长度由入口边界给出）：

- [code_vcs_pack.h:160-169](../../src/code/code_vcs_pack.h) 新增公开
  `int Ccode_vcs_pack::inflate_zlib(const std::string &in, std::string &out, std::string &err)`；
- 内部把原来的 `code_vcs_pack_zlib_inflate(frame, P, size_known=1, …)` 增加 `size_known` 参数：
  容器路径仍传 1（按记录头 `P` 精确校验，行为不变），翻译层传 0（`P` 只作为输出上限）；
- 翻译层把 `[data_offset, data_end)` 整段交给 `inflate_zlib`：**整个输入必须恰好消费**
  （reader.pos == in.size），所以“相邻入口边界”不会把下一个对象吞进来；
- 输出上限 = `min(in × 13,108 + 64, 1 GiB)`：13,108 是 RFC1951 最坏扩张比
  （5 字节 stored 块头 + 65,535 数据 => 65,535/5），1 GiB 是 `CODE_VCS_PACK_INFLATE_MAX_OUTPUT`
  （[code_vcs_pack.h:80-81](../../src/code/code_vcs_pack.h)）；
- 解压后长度必须等于对象头里的 `size`（delta 对象即 delta 指令流长度），否则
  `object size mismatch at <sha1>`。错误细节包装为
  `corrupt zlib stream at object <sha1>: <detail>`（[:1290-1302](../../src/code/code_vcs_gitpack.cpp)）。

> 复用边界：`Ccode_vcs_pack` 的容器读写逻辑（pack/unpack/verify/repack/gc --pack）没有改语义；
> `size_known` 分支只影响新入口。P124 的 v1/v2/v3 兼容矩阵与 smoke 断言不受影响。

### 2.5 delta 解析：OFS_DELTA / REF_DELTA 与 copy/insert

两类 delta 的区别只在**基对象定位**，负载格式相同（[:1138-1244](../../src/code/code_vcs_gitpack.cpp)）：

| 类型 | 基址编码 | 定位范围 | 约束 |
| --- | --- | --- | --- |
| OFS_DELTA(6) | 负偏移 varint（`((v+1)<<7)|(c&0x7f)`） | **同一 pack**、当前入口之前 | 基 offset 必须在 offset 表里精确命中（二分），且 `base_index < entry_index` |
| REF_DELTA(7) | 20 字节 SHA-1 基对象名 | 全部已加载 pack 的对象表 | 基对象必须已收集；允许跨 pack |

delta 负载（先 inflate，再按指令重建）：

```
varint base_size       必须 == 基 payload 的字节数（delta base size mismatch）
varint result_size     重建结果长度；> 64 MiB 直接拒绝（delta result too large）
循环到负载结束:
  op = next byte
  op & 0x80: copy 指令
    bits0-3  = offset 的第 0-3 字节是否存在（小端拼接）
    bits4-6  = size 的第 0-2 字节是否存在（小端拼接）
    size == 0 => 取 0x10000（git 的 64 KiB 约定）
    校验 copy_offset/copy_size 落在基对象内，输出不超 result_size
  op != 0: insert 指令
    op & 0x7f = 字面量长度（1..127），随后同样多的字节直接拷贝
  op == 0: 非法（invalid delta instruction 0）
结束时 out.size() 必须 == result_size（delta result size mismatch）
```

递归解析（[:1269-1379](../../src/code/code_vcs_gitpack.cpp)）：`state=1` 表示解析中（再做一次即
**delta cycle**），`state=2` 表示完成；`depth > 1024` 报 `delta chain too deep`。delta 的最终
类型继承基对象类型（`object_type = base.object_type`），因此 delta 链可以跨类型编码但仍以基类型落盘。
解析完成后再做一次 `payload ≤ 64 MiB` 与总量检查。

**多 pack 一致性**：同一 SHA-1 出现在多个 pack 时，第一次遇到的作为规范入口；其余入口解析后必须
与规范入口**类型与 payload 逐字节一致**，否则 `invalid git pack: duplicated object <sha1> differs
between git packs`（[:2240-2258](../../src/code/code_vcs_gitpack.cpp)）。这防止两个 pack 对同一对象
给出不同内容（理论上只有损坏或碰撞才会发生）。

### 2.6 引用翻译：payload 内 20B→32B 与 oid 重算

翻译在 `Ccode_vcs_gitpack::translate_object`（[:1799-1948](../../src/code/code_vcs_gitpack.cpp)）内按
对象类型分派：

| git 类型 | payload 变换 | 长度变化 | 新 oid |
| --- | --- | --- | --- |
| blob(3) | **不变**（逐字节拷贝） | 0 | `SHA-256("blob <n>\0"+payload)` |
| tree(2) | 逐条解析 `<mode> <name>\0`；mode 文本与 name 原样保留，**20B oid → 映射后的 32B**；若解析出的对象是子树，先递归翻译子树 | 每条 +12B | SHA-256 重算 |
| commit(1) | 仅替换 `tree ` 与 `parent ` 行里的 **40 hex 对象名 → 64 hex**；author/committer/encoding/`gpgsig` 续行/message 全部原样 | 每个引用 +24B | SHA-256 重算 |
| tag(4) | 首行 `object <40 hex> → 64 hex`；`type <name>` 与目标对象最终类型比对（不一致即损坏）；其余字节（tagger、message、签名）原样 | +24B | SHA-256 重算 |

细节：

- **tree 解析**（[:525-586](../../src/code/code_vcs_gitpack.cpp)）：mode 只允许 `0-7` 文本、长度 1..6；
  name 非空、不含 `/`；`\0` 后必须还剩 ≥20B；不重新排序（沿用 git 的 `base_name_compare` 顺序）。
- **commit 解析**（[:588-651](../../src/code/code_vcs_gitpack.cpp)）：只在 header 段（第一个空行前）
  找 `tree `（恰好 1 行）与 `parent `（0..N 行）；以空格开头的续行（gpgsig）跳过；空行后的 message
  不解析。大小写统一为小写 hex；`tree`/`parent` 的 hex 逐字符校验。
- **tag 解析**（[:655-706](../../src/code/code_vcs_gitpack.cpp)）：首行必须是 `object <40 hex>`；
  `type ` 行记录目标类型；签名/消息原样保留。
- **重写**（[:744-778](../../src/code/code_vcs_gitpack.cpp)）：按记录下来的 `(offset, sha1)` span 顺序
  拼接，span 越界/数量不匹配立即失败；映射值必须是 64 hex 且解码为 32B。
- **信封与 oid**（[:718-740](../../src/code/code_vcs_gitpack.cpp)）：`<type> <新 payload 长度>\0<payload>`
  → SHA-256 → `.code` 对象名；`odb.store_object` 写入 loose 文件，同名文件已存在则跳过
  （内容寻址：同名必同字节）。

> 翻译后的 commit/tree/tag 与 git 原对象**不可能逐字节相同**（名字变长），这是 SHA-1↔SHA-256
> 双世界的必然结果；blob 是唯一 payload 逐字节一致的类别。

### 2.7 自底向上顺序、`import.map` 与重复导入幂等

- **顺序**：`translate_object` 先递归 tree 条目/commit 的 tree+parent/tag 的 object，再写自己，
  因此任何父对象落盘时其依赖已映射完成；状态机 `0 untranslated / 1 translating / 2 translated`
  同时承担依赖环检测（`object dependency cycle at <sha1>`）。
- **import.map**：`.code/import.map`，每行 `<40 hex sha1> <64 hex sha256>`，按 sha1 升序
  （`std::map` 序），原子写入（`code_vcs_write_file_locked`：临时文件 + fsync + rename）。
  读取时逐行校验长度/空格/hex 与重复项（[:1699-1771](../../src/code/code_vcs_gitpack.cpp)）。
- **预加载**（[:1773-1793](../../src/code/code_vcs_gitpack.cpp)）：map 中存在且对应 loose 文件存在
  的对象直接标成 `state=2`，不重读 pack、不重算哈希；所以**重复导入不会重写对象**，
  `objects=N` 保持平稳（计数仍是本次 pack 里的唯一对象数，而不是新增数）。
- **map 合并**：本次翻译结果并入旧 map 后整体重写；旧 map 中不属于本 pack 的条目保留。
- **写序**：pack/idx 解析、delta 重建、对象结构校验、refs 收集/校验全部完成后，才进入
  “建 `.code` → 翻译写对象 → 写 refs → 写 imported/HEAD → 写 map”的阶段；`--dry-run` 在
  建 `.code` 之前就返回（§2.9）。翻译阶段若磁盘写失败，可能留下部分 loose 对象（内容寻址，
  重跑补齐），但不会写 map/refs。

### 2.8 `refs/imported/*` 与 `imported/HEAD`（不覆盖既有 HEAD）

**读 git refs**（[:1490-1693](../../src/code/code_vcs_gitpack.cpp)）：

1. `.git/HEAD`：`ref: refs/heads/<b>` → 记录默认分支名；40 hex → 记录 detached oid；
2. `.git/packed-refs`：跳过 `#` 注释行与 `^` 剥离行，其余 `<sha1> <refname>` 加入；
3. 递归遍历 `.git/refs/heads/**` 与 `.git/refs/tags/**`，跳过 `*.lock`；**loose 覆盖 packed**
   （同名的后写覆盖）；
4. 只导入 `refs/heads/` 与 `refs/tags/` 两个命名空间，其它（remotes/notes/...）静默忽略；
5. 校验：branch 必须指向 commit；tag 可指向任意已导入对象；detached HEAD 指向的缺失对象只
   `vcs_warn` 并清空；任一 branch/tag 指向缺失对象 → 写前失败。

**写 `.code` refs**（[:1953-2016](../../src/code/code_vcs_gitpack.cpp)）：

| 目标 | 内容 | 覆盖策略 |
| --- | --- | --- |
| `.code/refs/imported/<branch>` | 翻译后的 commit SHA-256 | 可更新：值相同跳过，值不同重写 |
| `.code/refs/imported/tags/<tag>` | 翻译后的 tag 对象（annotated）或目标对象（lightweight） | 可更新：同上 |
| `.code/refs/heads/imported/<branch>` | 兼容 ref，让 `checkout imported/<branch>` 能解析 | **不覆盖**：已存在且值不同 → `vcs_warn("existing ref kept: ...")` 并保留 |
| `.code/imported/HEAD` | `ref: refs/imported/<默认分支>\n`；detached 时写翻译后的 oid；都缺省时兜底 `ref: refs/imported/master\n` | 每次导入重写（这是 P126 自己的元数据文件） |
| `.code/HEAD` | 仅当**本命令新建** `.code` 时写入 `imported/HEAD` 的同一内容 | 既有 `.code/HEAD` **永不覆盖** |

默认分支选择：`.git/HEAD` 的符号引用若在 heads 里则用它；否则取 heads 里字典序第一个；否则 detached
oid；否则 master 兜底。**不自动 checkout**：导入只落对象和 ref，工作树保持原样（用户可
`vcs checkout imported/<branch>` 显式切换）。

`.code` 目标位置（[:2073-2114](../../src/code/code_vcs_gitpack.cpp)）：当前目录向上能找到 `.code`
就用它；否则在 git 工作树根（`.git` 的父目录）或裸仓库目录内 `init --bare` 出 `.code` 骨架。

### 2.9 输出契约与错误面

| 场景 | stdout | exit |
| --- | --- | --- |
| 正常导入 | `vcs_import_git=ok objects=N trees=T commits=C tags=G refs=R map=<path>`（一行） | 0 |
| `--dry-run` | `vcs_import_git=ok objects=N dry_run=1`（解析/校验全做，不写文件） | 0 |
| 参数错误 | `vcs_error: usage: import-git [--dry-run] <git-dir>` 或 `vcs_error: unknown option: <opt>` | 1 |
| 非 git 仓库 | `vcs_error: not a git repository: <path>` | 1 |
| 链接工作树（`.git` 是文件） | `vcs_error: linked git work tree metadata is not supported: <path>` | 1 |
| 无 pack | `vcs_error: no git pack found: <dir>` | 1 |
| pack/idx 损坏 | `vcs_error: invalid git pack: <detail>` | 1 |
| import.map 损坏 | `vcs_error: <detail>`（如 `invalid import map line in: <path>`） | 1 |
| ref 写入失败 | `vcs_error: can not write ref: <name>` 等 | 1 |

`objects` = 本次 pack 中唯一 SHA-1 对象数；`trees/commits/tags` = 最终类型计数；
`refs` = 导入的 heads + tags 数；`map` = `.code/import.map` 绝对路径。
`<detail>` 的文本类别见附录 B（细节文本不逐字冻结）。

### 2.10 分派、常量与行数预算

- **分派**：`Ccode_vcs::run` 增加 `else if (cmd == "import-git") ret = this->cmd_import_git(args);`
  （[:154](../../src/code/code_vcs.cpp)）；`cmd_import_git` 只做
  `return this->gitpack.cmd_import_git(args, *this);`（[:1334-1337](../../src/code/code_vcs.cpp)）。
- **help**：`cmd_help` 增加一行
  `import-git <git-dir> [--dry-run]  read-only translate a git pack (sha1) into .code sha256 objects`
  （[:233](../../src/code/code_vcs.cpp)）；help printf 行数 66 → **67**。
- **动作表/枚举不变**：`import-git` 是 `vcs` 子命令，不新增 action；`vcs` 仍 `BIT20`、
  `CODE_ACTION_COUNT`=21、64 个壳类空壳不变。
- **常量**（[:13-41](../../src/code/code_vcs_gitpack.cpp)）：

| 常量 | 值 | 含义 |
| --- | --- | --- |
| `CODE_VCS_GITPACK_IDX_MAGIC` | `FF 74 4F 63` | idx v2 magic |
| `CODE_VCS_GITPACK_IDX_VERSION` | 2 | idx 版本 |
| `CODE_VCS_GITPACK_PACK_MAGIC` | `PACK` | pack magic |
| `CODE_VCS_GITPACK_PACK_VERSION` / `_3` | 2 / 3 | 读侧接受 2，3 同布局容忍 |
| `CODE_VCS_GITPACK_IDX_HEADER` | 8 + 4×256 = **1,032** | magic+version+fan-out |
| `CODE_VCS_GITPACK_TRAILER` | 40 | pack SHA-1 + idx SHA-1 |
| `CODE_VCS_GITPACK_OFFSET_LARGE` | `0x80000000` | 32 位 offset 的大值标志 |
| `CODE_VCS_GITPACK_PACK_HEADER` / `_TRAILER` | 12 / 20 | PACK 头 / pack SHA-1 |
| `CODE_VCS_GITPACK_MAX_PACK` | 512 MiB | 单 pack 上限 |
| `CODE_VCS_GITPACK_MAX_OBJECT` | 64 MiB | 单对象上限（= `CODE_VCS_MAX_FILE`） |
| `CODE_VCS_GITPACK_MAX_TOTAL` | 1 GiB | 单次导入 pack 字节/解码总量上限 |
| `CODE_VCS_GITPACK_MAX_DELTA_DEPTH` | 1024 | delta 链深度上限 |
| `CODE_VCS_GITPACK_TYPE_*` | 1/2/3/4/6/7 | commit/tree/blob/tag/OFS/REF |
| `CODE_VCS_GITPACK_IMPORTED_HEAD` / `_IMPORT_MAP` | `imported/HEAD` / `import.map` | `.code` 内相对路径 |

---

## 3. 使用示例

> 以下输出为**文档轮实测**（2026-12-01，`code_cli.exe` 07:53:39 / 1,912,832 B 的 P126 构建；
> git 2.45.2.windows.1；夹具见 §3.0）。官方门禁的汇总数字仍由 Lead 回填（§4.1），同一套实测的
> 完整结果见 §4.4。

### 3.0 文档轮实测夹具

```powershell
git init repo; cd repo
git config user.name p126; git config user.email p126@example.com
"hello p126" > a.txt; git add a.txt; git commit -m "first commit"
"second line" >> a.txt; git commit -am "second commit"
git tag v1                          # 轻量标签 -> commit
git tag -a v2 -m "release v2"       # annotated tag -> tag 对象
git branch topic
git gc --aggressive --prune=now     # loose -> 单个 pack（import-git 只读 pack）
```

夹具对象：2 blob + 2 tree + 2 commit + 1 tag = **7**；refs：`master`/`topic`（同一 commit）、
`v1`（轻量）、`v2`（annotated）。导入统计 `objects=7 trees=2 commits=2 tags=1 refs=4`（§3.3）。

### 3.1 准备：先把 git 对象收进 pack

P126 只读 **pack**，不读 `.git/objects/<2>/<62>` 的 loose 对象；真仓库先打包：

```powershell
git -C E:\work\repo gc --aggressive --prune=now   # 或 git repack -ad
```

导入源可以是：工作树路径（含 `.git`）、`.git` 目录本身、或 `--bare` 裸仓库（§2.8）。

### 3.2 dry-run：只校验不落盘

```powershell
cd repo
code_cli.exe vcs import-git . --dry-run
# vcs_import_git=ok objects=7 dry_run=1
# exit=0；目录下不会创建 .code（实测 .code 不存在）
```

`--dry-run` 完成 idx/pack 解析、delta 重建、tree/commit/tag 结构校验与 refs 收集，**不写任何文件**；
适合先确认 pack 是否可被本引擎接受。

### 3.3 导入到新建 `.code`

```powershell
cd repo                     # 无 .code 的 git 工作树
code_cli.exe vcs import-git .
# vcs_import_git=ok objects=7 trees=2 commits=2 tags=1 refs=4 map=<repo>\.code\import.map
```

写入内容（文档轮实测）：

```text
.code/objects/<2>/<62>            7 个 SHA-256 loose 对象（2 blob + 2 tree + 2 commit + 1 tag）
.code/refs/imported/master        翻译后的 commit d0b6764a…
.code/refs/imported/topic         同一 commit
.code/refs/imported/tags/v1       轻量标签 -> 翻译后的 commit d0b6764a…
.code/refs/imported/tags/v2       annotated 标签 -> 翻译后的 tag 对象 a96b0134…
.code/refs/heads/imported/{master,topic}  兼容 ref（不覆盖已有同名分支）
.code/imported/HEAD               "ref: refs/imported/master\n"
.code/HEAD                        "ref: refs/imported/master\n"（仅本次新建 .code）
.code/import.map                  7 行 "<40 hex sha1> <64 hex sha256>"（sha1 升序）
```

### 3.4 导入到已有 `.code`：不覆盖 HEAD

文档轮在**另一个已有 `.code` 的仓库**（自带 1 个 native commit）上导入同一 git 夹具：

```powershell
cd E:\work\iwant-code       # 已有 .code 工作仓库
code_cli.exe vcs import-git E:\work\other-repo
# vcs_import_git=ok objects=7 trees=2 commits=2 tags=1 refs=4 map=E:\work\iwant-code\.code\import.map
# 既有 .code/HEAD 与 .code/refs/heads/master 前后逐字节相同（实测 HEAD_preserved=True）
```

导入结果只出现在 `refs/imported/*` 与兼容 `refs/heads/imported/*` 下。之后显式切换（实测）：

```powershell
code_cli.exe vcs checkout imported/master
# vcs_checkout=ok target=imported/master mode=branch files=1
code_cli.exe vcs log
# vcs_log sha=d0b6764a… subject=second commit
# vcs_log sha=8af79068… subject=first commit
# vcs_log=ok commits=2
```

### 3.5 重复导入：输出稳定、不重译对象

```powershell
code_cli.exe vcs import-git .
# vcs_import_git=ok objects=7 trees=2 commits=2 tags=1 refs=4 map=…（与第一次逐字相同）
```

`import.map` 命中且 loose 对象存在的对象直接标记为已翻译（§2.7）；输出里的 `objects` 是**本次 pack
的唯一对象数**，不是新增数。只有 refs/imported 与 imported/HEAD 会按当前 git 状态重写。

### 3.6 读取导入历史

文档轮实测（映射后的对象可直接被既有 vcs 命令消费）：

```powershell
code_cli.exe vcs cat-file -t <sha256>       # vcs_type=commit / tree / blob / tag
code_cli.exe vcs cat-file -p <sha256>
# commit: tree/parent 已是 64 hex 的翻译值，author/committer/message 与 git 原对象一致
# tree:   "100644 a.txt\0<32B oid>"（size=45）
# tag v2: "object d0b6764a…\ntype commit\ntag v2\n…\nrelease v2"
code_cli.exe vcs log                        # 跟随 .code/HEAD 或 checkout 后的 refs/heads/imported/*
code_cli.exe vcs status --porcelain         # 导入/切换后工作树与 index 的三态
```

实测交叉核对（§4.4）：commit 的 tree/parent 行映射正确、author/committer/message 逐字节不变；
2/2 blob 与 `git cat-file blob` 逐字节相同；4/4 refs 的 SHA-1→SHA-256 映射正确。

### 3.7 错误场景（文档轮实测）

```powershell
code_cli.exe vcs import-git C:\empty-dir
# vcs_error: not a git repository: C:\empty-dir                          exit 1
code_cli.exe vcs import-git .        # 只有 loose 对象、还没 gc 的仓库
# vcs_error: no git pack found: <repo>\.git\objects\pack                 exit 1
code_cli.exe vcs import-git .        # linked worktree（.git 是文件）
# vcs_error: linked git work tree metadata is not supported: <wt>        exit 1
code_cli.exe vcs import-git .        # pack 被追加 1 字节
# vcs_error: invalid git pack: git pack checksum mismatch: <pack>        exit 1
# 且 .code 未被创建（坏包在第一次写之前失败）
code_cli.exe vcs import-git . --bogus
# vcs_error: unknown option: --bogus
# vcs_error: usage: import-git [--dry-run] <git-dir>                     exit 1
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| `build.ps1` | **39 源**（38+`code_vcs_gitpack.cpp`）、0 error / 0 warning | `<!-- LEAD: build 0 error / 0 warning，39 源 -->` |
| `build_gen.ps1` | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| `smoke.ps1` | **pass=587 fail=0**（584 + 5 条 P126 断言） | `<!-- LEAD: pass=587 fail=0，vcs 断言全绿 -->` |
| `vcs help` | **67 行**（66 + import-git 1 行） | `<!-- LEAD: vcs help 67 行 -->` |
| action_diff | 动作表/枚举不变（vcs=BIT20、CODE_ACTION_COUNT=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| `vcs_oracle.ps1` / git 2.45.2 对拍 | 对象集合/refs/payload 与 git 一致 | `<!-- LEAD: git 2.45.2 对拍通过（命令见 §4.3） -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，见 §7） |
| POSIX 分支 | 只编译不运行（沿用既有边界） | `<!-- LEAD: POSIX compile -->` |

### 4.2 5 条新增 smoke 断言口径

P126 的 5 条断言应覆盖「能导入、能读、幂等、不覆盖、坏包拒绝」五个面（具体断言文本以
[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 落盘为准）：

1. `import-git --dry-run` 成功：输出 `vcs_import_git=ok objects=[0-9]+ dry_run=1`，且不创建
   `.code/import.map`；
2. `import-git` 正常导入：输出匹配
   `vcs_import_git=ok objects=[0-9]+ trees=[0-9]+ commits=[0-9]+ tags=[0-9]+ refs=[0-9]+ map=`
   且 `.code/refs/imported/<branch>` 与 `.code/imported/HEAD` 存在；
3. 导入后可读：`cat-file -t/-p` 对翻译后的 commit/tree/blob 成功（tree 内 oid 为 64 hex）；
4. 重复导入幂等：第二次 `objects` 与第一次相同，loose 对象/`import.map` 未被重写（或 mtime 不变）；
5. 损坏 pack：对 `.pack` 改 1 字节后 `git-import` 退出 1 且输出 `invalid git pack`。

`<!-- LEAD: 以上为断言口径；实际 5 条 Check 文本与 pass=587 以 smoke.ps1 落盘/复跑为准 -->`

### 4.3 git 2.45.2 对拍方法

用真实 git（本机 **git 2.45.2.windows.1**）造仓库、打包、导入，再逐项对拍：

1. **对象集合**：`git rev-list --objects --all` 给出可达 SHA-1 集合；`import.map` 的 sha1 列应
   覆盖该集合（pack 可能还含不可达对象，所以是“可达 ⊆ 导入”）；
2. **blob 字节**：对每个 blob `git cat-file blob <sha1>` 与
   `code_cli.exe vcs cat-file -p <map[sha1]>` 逐字节相同；
3. **tree 结构**：`git ls-tree <sha1>` 的 `(mode, name)` 序列与
   `code_cli.exe vcs cat-file -p <map[sha1]>` 的条目一一对应，oid 列等于 `map[tree_entry_sha1]`；
4. **commit 结构**：`git cat-file commit <sha1>` 的 tree/parent 行映射后应与翻译后的 commit
   除 oid 文本外逐字节一致（author/committer/message 不动）；
5. **refs**：`git show-ref` 的每个 `refs/heads/<b>`/`refs/tags/<t>` 的 sha1，
   经 `import.map` 后应等于 `.code/refs/imported/<b>`/`refs/imported/tags/<t>` 的内容；
6. **对象数/类型**：`git verify-pack -v <idx>` 的对象数/类型计数与
   `vcs_import_git=ok objects=N trees=T commits=C tags=G` 对拍；
7. **损坏矩阵**：idx/pack 截断、改 magic/version、改 CRC、改 offset、坏 zlib、delta 基缺失、
   delta 环、tree 引用缺失对象 → 全部 `invalid git pack: <detail>` exit 1，且不写 `.code` 文件。

### 4.4 文档轮证据（源码快照 + 端到端实测，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 新增文件 | `code_vcs_gitpack.h` **94 行** / `code_vcs_gitpack.cpp` **2,504 行** | 落盘实测（07:36 / 07:42） |
| P126 改动文件 | `code_vcs_pack.h` 180（+12）、`code_vcs_pack.cpp` 2,972（+22）、`code_vcs.h` 274（+13）、`code_vcs.cpp` 1,352（+13） | 落盘实测（07:40 / 07:41） |
| vcs 规模 | **26 文件 / 17,685 行**（P124 基线 24 文件 / 15,027 行，+2,658） | `Get-ChildItem src\code\code_vcs*` 逐文件计数 |
| build 源列表 | **39**（[build.ps1:52](../../ai/code-package/validation/build.ps1) 新增 `<root>\src\code\code_vcs_gitpack.cpp`） | 静态读取 |
| 分派/接线 | `run` → `cmd_import_git` → `gitpack.cmd_import_git`；`sync_repo` 发布三路径 | [code_vcs.cpp:154](../../src/code/code_vcs.cpp)/[:1331-1338](../../src/code/code_vcs.cpp) |
| help | `cmd_help` printf **67** 行（P124 为 66） | 静态计数 |
| 运行环境 | `code_cli.exe` **07:53:39**（P126 构建，1,912,832 B）；git **2.45.2.windows.1**；Zig clang 构建 | `Get-Item` / `git --version` |
| 端到端导入（夹具 §3.0） | `vcs_import_git=ok objects=7 trees=2 commits=2 tags=1 refs=4`；`--dry-run` 输出 `objects=7 dry_run=1` 且不建 `.code`；重复导入输出逐字相同 | 临时仓库实测（§3.2/§3.3/§3.5） |
| 翻译对拍 | commit 的 tree/parent 行映射 **True**、author/committer/message 相同 **True**；**2/2** blob 与 `git cat-file blob` 逐字节一致；**4/4** refs 的 SHA-1→SHA-256 映射正确 | 临时仓库实测（§4.3 #2/#4/#5） |
| 既有 `.code` | HEAD/master 前后不变（`HEAD_preserved=True`）；`checkout imported/master` → `vcs_checkout=ok … files=1`，随后 `log` 2 个导入 commit | 第二个临时仓库实测（§3.4） |
| 坏包/错误面 | pack 追加 1 字节 → `invalid git pack: git pack checksum mismatch` 且 `.code` 未创建；非仓库/无 pack/linked worktree/`--bogus` 均 exit 1 | 临时仓库实测（§3.7） |
| 官方门禁 | **build/smoke/oracle 汇总数字由 Lead 回填（§4.1）**；本文只给文档轮实测 | — |

> 文档轮同时观测到 `src\code\code_vcs.h~RF1d215516.TMP` 编辑临时文件（273 行，非产物），
> 提交前应由 Lead 清理（不在本文写域，§5 #16）。

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（**39 源**）与 `build_gen.ps1` 结果；
2. `smoke.ps1` **pass=587 fail=0** 及 5 条新增断言的文本/覆盖；
3. `vcs help` 落盘行数（应 **67**）与 import-git 行文本；
4. `action_diff` / `vcs_oracle` / POSIX 分支编译结果；
5. git 2.45.2 对拍（对象集合、blob 字节、tree/commit 结构、refs 映射、verify-pack 计数）；
6. 损坏 pack 矩阵实测（§4.3 #7）；
7. `capability_check.py` / `doc_links_check.py` 最终输出；
8. gitpack-worker 最终快照与本文 §2.1/§7 数字一致性（若落盘后继续改，以最终代码为准）；
9. commit message（一行英文 ≤72 字符）与 tag（`code-package-p126`，是否推送由 Lead 定）。

---

## 5. 限制（如实）

1. **只读导入、不做反向导出**：`.git` 永不写；SHA-256 历史回到 git 需要重新映射/重打包，是 P127+
   的独立问题（§6 #3）。
2. **只读 pack，不读 loose `.git` 对象**：`import-git` 只枚举 `objects/pack/*.idx`；只有 loose 对象的
   仓库报 `no git pack found`，须先 `git gc`/`git repack`。
3. **不支持 git replace refs**：`refs/replace/*` 的对象名替换不被识别；导入的是 pack 里的真实 SHA-1
   对象。同理不读 `.git/info/grafts`、不读 commit-graph 的替代历史。
4. **多 pack 全量解码、无 multi-pack-index/bitmap/alternates**：会逐个读取 `objects/pack` 下所有
   `.idx` 全量导入，不能像 git 那样用 bitmap 只取子集；`*.promisor`/alternates/commit-graph 不参与。
5. **大仓库内存**：一个 pack 全量读入内存（≤512 MiB）；所有对象解压后在内存里保存
   （单对象 ≤64 MiB、总解码 ≤1 GiB）；没有流式/增量导入。超过上限的仓库直接报错，**需实测确认**
   可处理仓库规模。
6. **无 SHA-1 碰撞防护**：git 侧同一 SHA-1 不同内容（理论碰撞或损坏）只能靠本轮的 CRC32/SHA-1
   校验和与多 pack 一致性检查发现；没有 git 的碰撞检测仓库逻辑。
7. **tag 只做直接映射**：annotated tag 指向 tag 对象时按 `object` 行映射；不递归剥离
   tag→tag→commit 的链（refs 里写的是直接对象）。`^` 剥离行在 packed-refs 中被忽略。
8. **不导入 reflog/config/remote refs**：`.git/logs/*`、`.git/config`、`refs/remotes/*` 不读；
   导入后的 `.code` 没有对应 reflog，`gc` 的可达性从 refs/HEAD 重新开始。
9. **不自动 checkout**：工作树/索引保持原样；需要用户 `vcs checkout imported/<branch>`。
10. **既有 `.code/HEAD` 与 `refs/heads/*` 不覆盖**：与本轮导入的分支同名但值不同时，兼容 ref
    只 warn 保留；无法通过 import 强制替换已有分支（需要用户先处理）。
11. **失败原子性边界**：pack/idx/refs 的解析与结构校验都在写前完成；但“翻译写对象”阶段中途
    失败（磁盘满/权限）可能留下部分 loose 对象，map/refs 不会写。对象内容寻址，重跑可补齐。
12. **重复导入的信任边界**：`import.map` 命中且 loose 文件存在即信任（不重读/不重算哈希）；
    若用户手工破坏 loose 文件，导入不会发现（`verify` 才能发现）。
13. **import.map 整体重写**：每次导入把完整 map 原子重写；超大仓库的 map 为 O(N) 文本，
    没有分片/增量追加。
14. **平台边界**：Windows 分支实测、Linux 分支只编译（沿用既有）；长路径未用 `\\?\`、非 ACP
    字符、UNC 路径可能失败；`.git` 是符号链接/链接工作树的场景明确拒绝。
15. **错误文本不冻结**：`invalid git pack: <detail>` 的 `<detail>` 是新增文本（附录 B 列出类别），
    不属于 P106–P125 的冻结行。
16. **工作区卫生**：文档轮观测到 `src\code\code_vcs.h~RF1d215516.TMP`（编辑器临时文件）与
    并发未提交改动；提交前需逐路径审查（禁 `git add -A`），临时文件应删除。
17. **文档索引未同步**：`doc/code-database/README.md` 的“文档 01–N”与本文件索引由 Lead 收口时
    统一回填（本文写域外）。

---

## 6. P127 建议

1. **`.code` 侧 packed-refs**：实现 `.code/packed-refs` 读写（`refs/heads`/`tags` 折叠），refs 解析
   先 loose 后 packed；导入大量 ref 时避免海量小文件，`repack`/`gc` 重建后把 refs 收敛进 packed-refs。
2. **remote packed 支持**：`fetch`/`push`/`clone` 的对象枚举识别 `.code` 的 `objects.pack`
   （v1/v2/v3），直接搬容器或解帧到对方 loose；packed 远端免 `unpack`（与 P122 refspec/tags 组合）。
   git 远端则应支持 `git-upload-pack` 式协商或至少本地 `.git` pack 直读。
3. **反向导出到 git**：把 `.code` 历史重新打包成 git pack（SHA-1 或 SHA-256 仓库），
   映射 `import.map` 反向使用；这是 P126 的镜像问题，需要 delta 写侧与 git ref 更新协议。
4. **reflog expire + 宽限**：`vcs reflog expire --expire=<date>`、`gc --expire`/`gc.pruneExpire`、
   packed 不可达对象的年龄宽限；导入后的历史没有 reflog，需要先补 reflog 再 expire（否则
   `repack` 的 dropped 上限就是 refs 可见面）。
5. **更完整的 git 读侧**：multi-pack-index/bitmap/alternates、loose `.git` 对象、`refs/remotes/*`
   与 reflog、commit-graph、`replace` refs、tag 链剥离、SHA-1 碰撞防护仓库校验。
6. **内存/流式**：pack 流式解码 + 对象 LRU（现在全量内存），支持超过 1 GiB 解码量的大仓库；
   导入统计输出（对象/字节/耗时/内存峰值）供审计。
7. **选择性与增量导入**：`--refs=<pattern>`/`--since` 只导入指定引用或时间窗；按 `import.map`
   只翻译缺失对象（已具备 map 基础，可省去重复 pack 解析）。
8. **测试固化**：把 idx/pack 损坏矩阵、delta 链/环、跨 pack REF_DELTA、tree/commit/tag 翻译、
   重复导入幂等写成 `CODE_VCS_GITPACK_TEST` guarded main 或 `ai/code-package/validation/` 脚本；
   `vcs_oracle.ps1` 增加「git 仓库 → import-git → 对拍」段（无 git 则 skipped）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P126**（git pack 只读导入翻译层：idx v2 + pack varint + P124 inflate 复用 + OFS/REF delta + tree/commit/tag 引用翻译 + `import.map` + `refs/imported/*` / `imported/HEAD`；不写 `.git`、不做反向导出） |
| 新增（实现，写域外） | [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)（94 行）、[code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp)（2,504 行） |
| 修改（实现，写域外） | `code_vcs_pack.h/cpp`（新增公开 `inflate_zlib`，+34 行）、`code_vcs.h/cpp`（include/成员/分派/help/委托，+26 行）；[build.ps1](../../ai/code-package/validation/build.ps1) 源列表 38 → 39 |
| 新增（文档，写域） | `doc/code-database/123-p126-gitpack-import.md`（本文） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P126 git pack import`（条目 35 不变） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker50 实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `<!-- LEAD: doc_links=ok files=… links=… -->` |
| build（官方） | `<!-- LEAD: build/build_gen 0 error 0 warning，39 源 -->` |
| smoke | `<!-- LEAD: pass=587（584+3）fail=0 -->` |
| help | `<!-- LEAD: vcs help 67 行（66+1） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| vcs_oracle / git 2.45.2 | `<!-- LEAD: 对象集合/refs/payload 对拍通过 -->` |
| 规模（文档轮实测） | vcs 26 文件 / **17,685 行**（P124 24 文件 / 15,027 行，+2,658）；`gitpack.cpp/h` 2,598；help printf 67 |
| 文档轮端到端实测 | 7 对象/4 refs 导入；commit tree/parent 映射 + author/committer/message 保真；2/2 blob 字节一致；4/4 refs 映射；dry-run 不落盘；既有 HEAD/master 不覆盖；坏 pack 写前拒绝；`checkout imported/master` + `log` 2 commits（§3/§4.4） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；git 2.45.2.windows.1（对拍由 Lead 回填）；Zig clang（build 工具链） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p126`（Lead 决定是否推送） |

---

## 附录 A：git idx v2 / pack 字节布局速查（校验清单）

```text
<git-dir>/objects/pack/<name>.idx（v2，全大端）
  0       "FF 74 4F 63"                    4B magic
  4       u32 version = 2                   4B
  8       u32 fanout[256]                   1,024B（累计计数，按 oid 首字节）
  1032    N × 20B SHA-1                     oid 表，严格升序
  1032+20N  N × u32 CRC32                   每个 pack 入口字节的 CRC32
  1032+24N  N × u32 offset32                最高位=1 => 64 位表下标
  1032+28N  L × u64 offset64                仅被高位置位的 32 位项引用
  size-40 20B SHA-1                         必须是 pack 的 trailer
  size-20 20B SHA-1                         SHA-1(idx[0, size-20))
  恒等式  size = 1032 + 28N + 8L + 40

<git-dir>/objects/pack/<name>.pack（全大端）
  0       "PACK"                            4B magic
  4       u32 version                       2（3 同布局容忍）
  8       u32 count                         必须 == idx N
  12      对象#0…                            入口首尾相接
  size-20 20B SHA-1                         SHA-1(pack[0, size-20))

单个对象入口（offset 表定位；数据区到下一个入口/ size-20 为止）
  varint 头：bit7 续位 | bits6-4 type | bits3-0 size 低 4 位；后续 7 位/字节
  type: 1=commit 2=tree 3=blob 4=tag 6=OFS_DELTA 7=REF_DELTA
  OFS_DELTA: 负偏移 varint d；base = 本入口 offset - d（同 pack、更早）
  REF_DELTA: 20B base SHA-1（任意已加载 pack）
  随后 1 个 zlib（RFC1950）流：stored/fixed/dynamic 均可
  size = 解压后长度（delta 对象 = delta 指令流长度）

delta 负载（inflate 后）
  varint base_size；varint result_size
  copy（0x80 置位）：bits0-3 offset 字节、bits4-6 size 字节；size==0 => 0x10000
  insert（0x80 清零，op!=0）：op&0x7f 字节字面量
  结果必须恰好 result_size

对象信封（.code）
  "<type> <decimal payload size>\0<payload>"；oid = SHA-256(envelope)（64 hex）
  tree 条目 = "<mode> <name>\0<32B raw oid>"（翻译后）
  commit = "tree <64 hex>\n" + "parent <64 hex>\n"… + 原样其余字节
  tag    = "object <64 hex>\n" + "type <name>\n" + 原样其余字节

.code 导入元数据
  .code/import.map                   每行 "<40 hex sha1> <64 hex sha256>"，sha1 升序，原子重写
  .code/refs/imported/<branch>      翻译后 commit oid
  .code/refs/imported/tags/<tag>    翻译后 tag/目标 oid
  .code/refs/heads/imported/<branch>兼容 ref（不覆盖）
  .code/imported/HEAD               "ref: refs/imported/<branch>\n" | "<64 hex>\n" | master 兜底
```

## 附录 B：P126 错误文本速查

```text
usage/环境（前缀 vcs_error:）
  usage: import-git [--dry-run] <git-dir>        （缺参/多参）
  unknown option: <opt>
  not a git repository: <path>
  linked git work tree metadata is not supported: <path>
  no git pack found: <pack-dir>
  git pack index without its pack: <idx>
  git packs too large (max 1 GiB)
  invalid git pack: the git pack contains no object

idx v2（均包在 invalid git pack: 里）
  git pack index too large / can not read git pack index / is too small
  invalid git pack index magic / unsupported git pack index version
  git pack index checksum mismatch
  git pack index object count too large
  git pack index size does not match its object count
  git pack index object names are not strictly ascending
  git pack index large offset out of range / is not above 2 GiB
  git pack index fan-out table mismatch
  git pack index does not name the pack

pack
  can not read git pack / git pack too large / git pack is too small
  invalid git pack magic / unsupported git pack version
  git pack object count N does not match the index count M
  git pack checksum mismatch
  git pack object offset out of range
  git pack object area does not start after the header
  git pack object offsets are not strict
  git pack object CRC32 mismatch: <sha1>

对象/流
  truncated object header / truncated object size / object size overflow
  invalid git object type: N
  truncated OFS_DELTA base / invalid OFS_DELTA base offset / OFS_DELTA base offset overflow
  truncated REF_DELTA base
  git object too large: N bytes / truncated git object data
  corrupt zlib stream at object <sha1>: <zlib detail>
  object size mismatch at <sha1>: header N bytes, inflated M bytes
  OFS_DELTA base offset not found at object <sha1>
  REF_DELTA base object not found: <sha1>
  corrupt OFS_DELTA at object <sha1>: <delta detail>
  corrupt REF_DELTA at object <sha1>: <delta detail>
  delta cycle at object <sha1> / delta chain too deep at object <sha1>
  object too large after delta: <sha1> (N bytes)
  decoded git object data too large (max 1 GiB)
  duplicated object <sha1> differs between git packs

delta 指令
  truncated delta header / delta size overflow / delta base size mismatch
  delta result too large: N bytes
  truncated delta copy offset / truncated delta copy size / delta copy out of range
  delta result overrun / truncated delta insert data / invalid delta instruction 0
  delta result size mismatch

结构校验
  corrupt tree object <sha1>: <detail>
  corrupt commit object <sha1>: <detail>
  corrupt tag object <sha1>: <detail>
  tree <sha1> references missing object <sha1>
  commit <sha1> references missing tree/parent <sha1>
  commit <sha1> tree/parent is not a tree/commit object: <sha1>
  tag <sha1> references missing object <sha1>
  tag <sha1> type '<t>' does not match its target object <sha1>
  object dependency cycle at <sha1>
  object not found: <sha1>

refs / map（部分不包 invalid git pack:）
  invalid git ref name / invalid git ref value / invalid git packed-refs line
  invalid git packed-refs object name / git ref file too large / can not read git ref
  git branch <b> points to a missing object / does not point to a commit
  git tag <t> points to a missing object
  detached git HEAD points to a missing object（warn，不失败）
  invalid import map line in: <path> / duplicate import map entry: <sha1>
  import map too large / can not read import map / can not write import map
  can not write ref / can not write imported/HEAD / can not write HEAD
  existing ref kept: <name>（warn，不失败）
```

> 细节文本不逐字冻结；判定以「`invalid git pack:` 前缀 + exit 1 + 写前失败」为准。

## 附录 C：git 2.45.2 对拍脚本骨架

```python
# -*- coding: utf-8 -*-
# 用法：python cross_check.py <code_cli.exe> <git-repo> <imported-repo>
# 前置：git -C <git-repo> gc --aggressive；<imported-repo> 已执行 vcs import-git
import json, os, re, subprocess, sys, zlib

CLI, GIT_REPO, CODE_REPO = sys.argv[1], sys.argv[2], sys.argv[3]

def run(args, cwd=None):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")

def git(*args):
    return run(["git", "-C", GIT_REPO, *args])

# 1) import.map: sha1 -> sha256
sha_map = {}
with open(os.path.join(CODE_REPO, ".code", "import.map"), "r", encoding="utf-8") as f:
    for line in f:
        a, b = line.split()
        sha_map[a] = b

# 2) 可达对象集合 ⊆ 导入集合
reachable = [l.split()[0] for l in git("rev-list", "--objects", "--all").stdout.splitlines() if l]
imported = set(sha_map)
missing = [s for s in reachable if s not in imported]
assert not missing, missing

# 3) blob 字节：git cat-file blob 与 vcs cat-file -p 逐字节一致
for sha1 in reachable:
    typ = git("cat-file", "-t", sha1).stdout.strip()
    if typ != "blob":
        continue
    raw = run(["git", "-C", GIT_REPO, "cat-file", "blob", sha1]).stdout  # 二进制用 capture
    got = run([CLI, "vcs", "cat-file", "-p", sha_map[sha1]]).stdout
    assert raw == got, sha1

# 4) refs：show-ref 的 sha1 经映射后等于 .code 导入 ref
refs = {}
for line in git("show-ref").stdout.splitlines():
    sha1, name = line.split(" ", 1)
    refs[name] = sha1
for name, sha1 in refs.items():
    if name.startswith("refs/heads/"):
        rel = os.path.join(CODE_REPO, ".code", "refs", "imported", name[len("refs/heads/"):])
    elif name.startswith("refs/tags/"):
        rel = os.path.join(CODE_REPO, ".code", "refs", "imported", "tags", name[len("refs/tags/"):])
    else:
        continue
    assert open(rel, "r", encoding="utf-8").read().strip() == sha_map[sha1], name

print("git_cross_check=ok reachable=%d mapped=%d refs=%d" % (len(reachable), len(imported), len(refs)))
```

> 说明：tree/commit 的 payload 因 oid 宽度变化不可能与 git 逐字节相同；对拍方式见 §4.3 #3/#4
> （按 `(mode,name)` 序列与 tree/parent 行映射后比较）。以上脚本只覆盖对象集合、blob 字节与 refs
> 三块，tree/commit 结构对拍由 Lead 的 `vcs_oracle` / smoke 断言补齐。
