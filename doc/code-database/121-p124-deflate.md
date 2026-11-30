# 121 P124：VSPK v3 真实 deflate/inflate（RFC1951 fixed Huffman 编码 + 全路径 inflate 解码）

> **轮次**：P124 = [120 §6 #1](120-p123-repack-compression.md) 的落地：把 P123 的「合法但不压缩」
> VSPK v2 stored-block 帧升级为**每条记录一个真实 zlib 流**——写出端用 **RFC1951 fixed Huffman + 贪心 LZ77**
> 压缩（不可压缩时回落 canonical stored 块），读取端实现 **stored / fixed / dynamic Huffman 全路径 inflate**；
> 容器升到 **VSPK version 3**，记录头 **41B → 49B**（新增 `u64le` 压缩帧长度 C），`objects.pack.idx`（VSPI）
> 布局与索引版本 **完全不变**；`v1`（verbatim）与 `v2`（stored-block）保留**只读兼容**，
> `pack`/`repack`/`gc --pack` 只写 v3 并把旧记录重编码为 v3。不新增命令、不新增 `.cpp`、
> 不改任何 `vcs_*` 输出行格式，smoke **584 不变**（v3 只是同一批行为的存储编码替换）。
> **任务**：P123 结束时 24 个 vcs 文件 **14,180 行**（`code_vcs_pack.cpp/h` **2,119/158**、
> `code_vcs_gc.cpp/h` **509/63**、`code_vcs.cpp` **1,339**、`code_vcs.h` **256**），11 个 worker，
> **30 个业务子命令 + help**、`vcs help` **66 行**，smoke `Check` **584**，build/build_gen 源列表 **38**；
> VSPK **version=2**（每对象一个 zlib stored-block 帧，不压缩，[120](120-p123-repack-compression.md)）。
> **写域**：本文只新增 `doc/code-database/121-p124-deflate.md`；
> [capability.json](../../ai/code-package/validation/capability.json) 只在 `vcs-object-store` 的 note 末尾
> 追加 `; P124 v3 deflate/inflate`（条目数 35 不变）。
> `src/code/code_vcs*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P124 实现轮（deflate-worker）与 Lead 改，
> 本文不越界、只读校准（源码快照 2026-12-01 06:50–06:53；文档轮 07:0x 只读复核）。
> **P124 契约（Lead 给定，deflate-worker 落盘定稿）**：RFC1951 fixed/dynamic Huffman **解码表**；
> deflate **fixed 编码 + LZ77 匹配策略**；VSPK v3 帧布局与 zlib 包装；v1/v2/v3 兼容读取矩阵；
> `verify --pack` 校验项。实现快照与文档轮实测见 §2.1/§4/§7；**最终以实现落盘代码为准**。
> **证据（P123 基线，2026-12-01 06:23 快照，只读实测）**：24 个 vcs 文件 **13,595 行** —
> `code_vcs.cpp` **1,330**、`code_vcs.h` **238**、`code_vcs_odb.cpp/h` 1,312/137、`code_vcs_refs.cpp/h` 658/71、
> `code_vcs_index.cpp/h` 1,115/82、`code_vcs_tree.cpp/h` 747/101、`code_vcs_commit.cpp/h` 497/73、
> `code_vcs_merge.cpp/h` 2,578/163、`code_vcs_remote.cpp/h` 1,392/106、`code_vcs_gc.cpp/h` 496/58、
> `code_vcs_status.cpp/h` 347/76、`code_vcs_diff.cpp/h` 229/52、`code_vcs_pack.cpp/h` 1,613/124；
> P123 落盘后 `code_vcs_pack.cpp/h` **2,119/158**、`code_vcs_gc.cpp/h` **509/63**、
> `code_vcs.cpp/h` **1,339/256**，24 文件合计 **14,180 行**；30 业务分派、`vcs help` 66 行、smoke 584、
> build/build_gen 38 源、capability **35/35/0/0**、VSPK/VSPI version=2/1。
> **输出契约**：P106–P123 的全部 `vcs_*` stdout/stderr、退出码、对象 oid、`v1/v2` 容器字节与
> 除 `objects.pack`/`objects.pack.idx` 外的 `.code/` 既有文件字节 **全部冻结**；P124 只改变
> 「新写出的 `objects.pack` 是 v3 编码」（`vcs_pack=ok ... bytes=B` 的 B 变小）、help 文本 **4 行**
> （v2 → v3，行数仍 66）与错误明细文本；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。

---

## 0. 结论摘要

1. **v3 是真正的压缩**：同一 16 对象临时仓库（14 个 blob：1.79 MB exe、7 个 `.cpp/.h` 源文件、2 篇 7 万字
   文档、1 个 json、1 个 ps1、2 个小文件；外加 tree 与 commit），P123 v2 容器 **2,240,199B** →
   P124 v3 容器 **1,008,839B**（**45.03%**，**2.22×**）；
   payload 合计 2,239,173B，v3 编码后合计 1,008,011B（**45.02%**）。见 §4.4。
2. **记录头 +8B 换可定位的压缩帧**：v3 记录 = `1B type | 32B oid | u64le P | u64le C | C 字节 zlib 流`
   = **49B + C**；C 是压缩帧长度，**不可能由 P 推导**（真实压缩），所以必须显式存。
   v1/v2 记录仍是 41B 头 + 定长/派生长度 payload，**只读**。
3. **写出端只有一条压缩路径**：RFC1951 **fixed Huffman**（BTYPE=01，单个 final block）+
   **贪心 LZ77**（3B hash 链、窗口 32 KiB、匹配 3..258B、链长上限 64），zlib 包装 **`78 9C`**；
   若 fixed 帧**不短于** canonical stored 帧，则整帧回落 stored（`78 01`，与 v2 帧同字节），
   因此**任何对象都不会比 v2 帧更大**（不可压缩对象最多记录头 +8B，见 §2.2）。
4. **读取端是通用 inflate**：BTYPE=00（stored）/01（fixed）/10（dynamic）全部支持；dynamic 表按
   RFC1951 §3.2.7 从码长重建（HLIT/HDIST/HCLEN、16/17/18 重复码、canonical 构表），
   这是 P125 git pack 翻译层能复用同一代码的前提。
5. **v1/v2/v3 兼容矩阵**：读者接受 version ∈ {1,2,3}，写者只写 3；`v1` verbatim / `v2` canonical
   stored 帧 / `v3` 任意合法 zlib 流（stored/fixed/dynamic）。旧容器下一次 `pack`/`repack` 被
   解码并**整体重编码为 v3**（容器仍累积），不存在 v1/v2/v3 记录混排。
6. **VSPI 索引完全不变**：仍 `VSPI` version=1、`12 + 40N`、oid 升序、offset 指记录 type 字节；
   v3 只是让 `offset` 之间的步长变成 `49 + C`，由记录头里的 C 推导。
7. **verify 变强不变宽**：除 P121/P123 的 magic/count/idx 排序/offset/记录/trailer 校验外，
   v3 逐记录用 inflate 校验 zlib 头（CM=8、CINFO≤7、FCHECK、FDICT=0）、deflate 块结构、
   stored LEN/NLEN、Huffman 码合法性、distance ≤ 已解码字节、输出不超 P、帧尾恰好是 adler32、
   帧长恰好 C、解码长度恰为 P；v1/v2 的既有校验逐项保留。
8. **无新命令、无新输出行、help 行数不变**：`pack/unpack/verify/repack/gc --pack` 语法与输出行
   逐字节不变（`bytes` 字段值变小）；`vcs help` 仍 **66 行**，仅 4 行说明文本由 v2 改为 v3
   （[code_vcs.cpp:220-228](../../src/code/code_vcs.cpp)）。smoke **584 不变**（未加断言，
   v3 由既有 vcs 断言间接覆盖，见 §4.2）。
9. **兼容性实测（文档轮隔离构建）**：v1 fixture、P123 写出的 v2 fixture、v3（stored/fixed/dynamic
   三种外部帧）fixture 全部 `verify --pack`/`cat-file -t/-p`/`unpack --prune`/`pack --prune` 升级 v3
   通过；79/79 自测 PASS。见 §4.5。
10. **与 Python zlib / git 交叉验证通过**：16/16 个 v3 帧用 Python `zlib.decompress` 解压逐字节等于
    payload；Python zlib 生成的 dynamic（level 9）/Z_FIXED/stored 帧与**真实 git loose 对象 zlib 流**
    （dynamic）封进 v3 容器后 C++ 读取端全部解压正确；git 2.45.2 的 loose 流 BTYPE 分布
    13 dynamic + 1 fixed（14 个 blob）。见 §4.3。
11. **压缩率位置（相对参考实现）**：C++ v3 帧合计比 Python zlib **Z_FIXED（level 6 匹配器）大 4.48%**
    （贪心 hash 链弱于 zlib 的 lazy match）、比 zlib **level 6 dynamic 大 14.84%**（无 dynamic 编码）、
    比 git `core.looseCompression=6` loose 流大 **14.93%**（git 流还压 envelope 头且用 dynamic）。
    本轮收益来自「有压缩」，剩余 4.5%/14.8% 是两个明确的 P125 优化面。
12. **错误面可控**：8 类 v3 容器损坏（C±1、帧内字节翻转、zlib 头改坏、截断、追加、version=4、P 篡改）
    全部在 **写文件前/不崩溃** 的前提下报 `vcs_error: corrupt pack: ...` exit 1，细节包装为
    `record at <oid>: <detail>`；`cat-file` 读损坏 pack 干净失败。见 §4.5。
13. **本轮不做**（P125+，见 §5/§6）：dynamic Huffman **编码**、lazy/level/strategy 参数、
    delta 对象、多 pack/multi-pack-index、packed-refs、`reflog expire`、remote packed、
    git `.pack`/`.idx` 互读、gzip/RFC1952 包装、流式 pack。
14. **文档轮验证**：P124 隔离构建（38 源，`-Wall -Wextra`）**0 error / 0 warning**；
    P124 自测 **79/79 PASS**；`v3_real.json` 压缩率数据已落临时目录（不进仓库）。

---

## 1. 背景

### 1.1 P123 之后：zlib 外壳有了，压缩没有

P123 把每个对象 payload 包成合法 zlib stored-block 流（`78 01` + stored block + adler32），
容器的可校验性、v1/v2 兼容、repack 重建语义都已完成，但 **数据仍然原样拷贝**：

| 面 | P123 现状 | 证据 |
| --- | --- | --- |
| VSPK 版本 | version=2；payload = 每对象一个 canonical zlib stored 帧 | P123 版 `code_vcs_pack.h`（commit `073ae27c`；P124 起该文件为 v3 注释，[:9-54](../../src/code/code_vcs_pack.h)） |
| 体积 | **不降反升**：每对象 `6 + 5×blocks` 字节（`P ≤ 65535` 时 **+11B**） | [120 §2.2](120-p123-repack-compression.md)；[code_vcs_pack.cpp:130-140](../../src/code/code_vcs_pack.cpp) |
| 读路径 | 只认 `78 01`/BTYPE=00；真实 deflate（BTYPE=01/10）按 `corrupt pack` 拒绝 | [120 §2.8 #6](120-p123-repack-compression.md) |
| 写路径 | 只写 stored 帧；`pack`/`repack`/`gc --pack` 全是"合法但不压缩" | [code_vcs_pack.cpp:142-188](../../src/code/code_vcs_pack.cpp) |
| 收益 | 仅"格式通向真实 deflate/inflate"（P124 的跳板），不是省空间 | [120 §5 #1](120-p123-repack-compression.md) |

**实测口径**：同一 16 对象仓库（§4.4 的 fixture），P123 v2 容器 **2,240,199B** 对 payload 合计
**2,239,173B** —— 容器/payload = **100.05%**，即"存储开销 +1,026B"（16×41B 记录头 + 12B 头 + 32B
trailer + 每对象 11B zlib 外壳）。P124 要消掉的就是这 ~2.2MB 中的一半以上。

### 1.2 git 对照面（P124 只对齐"编码"，不实现格式/协议）

| git 面 | git 语义 | P124 落地 | 差异（§5） |
| --- | --- | --- | --- |
| loose 对象编码 | zlib deflate（默认 dynamic Huffman；`core.looseCompression` 默认 1=best speed） | 每对象一个 zlib 流：写出 fixed Huffman（78 9C）或 stored 回落（78 01） | 写端无 dynamic 编码；读端收 dynamic |
| `git repack -ad` | zlib deflate + delta + pack 索引 | repack 重建 v3 单 pack（真实压缩，无 delta） | 无 delta/多 pack/bitmap |
| pack 结构 | `PACK` + big-endian version + 变长 type/size + OFS/REF delta + CRC32 + fan-out idx + pack trailer SHA | VSPK v3：小端头 + 49B 定长记录 + 每对象独立 zlib 流 + SHA-256 envelope + trailer SHA-256 | 容器不互通（见 §5 #5） |
| `git verify-pack` | 解压 delta 链重算 CRC/SHA | `verify --pack` inflate 校验 + envelope SHA-256 + trailer | 无 CRC32/无 delta 链；v1/v2/v3 都接受 |
| `git gc` | repack + reflog expire + packed-refs | `gc --pack` = 可达清理 + 重建 v3 pack | 无 packed-refs/expire/commit-graph |
| 压缩级别 | `core.compression` / `pack.compression` 可配 | 固定策略（fixed + stored 回落），无参数 | §5 #13 |

### 1.3 为什么 P124 选「fixed Huffman 写 + 全解码读」

1. **写端 fixed 是最小真压缩**：RFC1951 §3.2.6 的 fixed 码表是**常量**（literal 0..143=8bit、
   144..255=9bit、256..279=7bit、280..287=8bit；distance 固定 5bit），写出端只需码表 + LZ77 匹配器，
   不需要构造/传输 dynamic 码长表；本仓库写端约 **380 行**
   （[:285-661](../../src/code/code_vcs_pack.cpp)）就能从 stored 走到真压缩。
2. **写端必须能回落**：fixed 码对已压缩/随机数据会膨胀（literal 平均 8.44bit/byte，≈+5.5%），
   所以 `zlib_encode` 同时算 stored 帧与 deflate 帧并**取小**
   （[code_vcs_pack.cpp:1021-1033](../../src/code/code_vcs_pack.cpp)）；
   实测随机 512B → stored 523B、随机 64KiB → stored 65,552B（帧与 v2 同字节）；
   `P=0` 时 fixed 帧 8B 反而小于 stored 11B，写出端取 fixed（§3.5）。
3. **读端必须会 dynamic**：只要目标包含"读 git/zlib 产出的流"（P125 git pack 翻译层、
   `vcs_oracle.ps1` 对拍、外部工具产物），就必须实现 dynamic 解码。canonical Huffman 构表 +
   逐位解码可同时服务 fixed/dynamic（[code_vcs_pack.cpp:410-471](../../src/code/code_vcs_pack.cpp)），
   增量成本主要是 19 个码长码的处理（约 100 行），收益远大于成本。
4. **P125 的入口就在这里**：`puff.c` 级别的完整 inflate 一旦存在，git pack 翻译层只需补
   `.pack`/`.idx` 解析、delta 链、CRC32；否则 P125 会重复实现同一解码器。

### 1.4 本轮范围与非目标

**范围**：VSPK v3（49B 记录头 + 真实 zlib deflate 帧）、RFC1951 fixed Huffman 编码器、
贪心 LZ77（hash 链 + 32KiB 窗口）、stored 回落、完整 inflate（stored/fixed/dynamic）、
v1/v2 只读兼容与重编码升级、`pack`/`unpack`/`verify`/`repack` 的 v3 读写分支、
`gc --pack` 走 v3、help 文本 4 行更新、capability note、本文档。

**非目标**：dynamic Huffman **编码**、lazy match/level/strategy、delta 对象/链、
多 pack/multi-pack-index/bitmap、packed-refs、reflog expire/年龄宽限、`gc --auto`/`count-objects`、
pack-aware remote transport、git `.pack`/`.idx` 读写、网络协议/认证、gzip/RFC1952 包装、
VSPI fan-out/CRC、流式 pack。

---

## 2. 设计

### 2.1 文件布局与类图（P124 实现面；行数以落盘为准）

**不新增文件、不新增 worker、不新增 `.cpp`**；P124 扩 pack worker 的编码/解码内核，并改
gc/命令层的注释与 help 文本：

| 组件 | P123 基线 | P124 快照（2026-12-01 06:53 只读核对） |
| --- | --- | --- |
| `Ccode_vcs_pack`（[code_vcs_pack.h](../../src/code/code_vcs_pack.h)） | `pack/unpack/verify/repack` + v2 格式，158 行 | **168 行**（+10）：v3 格式注释、`VERSION=3`、`VERSION_STORED=2`、`RECORD_HEADER_V3=49`、`ZLIB_FLG_DEFLATE=0x9C`、DEFLATE 窗口/匹配常量；`Not implemented` 段更新 |
| `Ccode_vcs_pack` 实现（[code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp)） | 2,119 行 | **2,950 行**（+831）：bit reader/writer、canonical Huffman 构表/解码、RFC1951 码表、LZ77 hash 链、fixed 编码器、stored/fixed/dynamic 三条 inflate、zlib 包装校验、v3 记录读写与 verify |
| `Ccode_vcs_gc`（[code_vcs_gc.cpp](../../src/code/code_vcs_gc.cpp)/[.h](../../src/code/code_vcs_gc.h)） | 509/63 行 | **510/63**（+1 行注释；`--pack` 语义不变，重建记录由 pack worker 写成 v3） |
| `Ccode_vcs`（[code_vcs.cpp](../../src/code/code_vcs.cpp)） | 1,339 行；help 66 行 | **1,339 行**（文本改动）：help **4 行**改 v3（[:220-228](../../src/code/code_vcs.cpp)）、pack 委托注释更新（[:1300-1305](../../src/code/code_vcs.cpp)）；分派/输出行零变化 |
| `Ccode_vcs` 头注释（[code_vcs.h](../../src/code/code_vcs.h)） | 256 行 | **261 行**（+5）：P124 注释段（[:169-182](../../src/code/code_vcs.h)） |
| build/build_gen | 38 源 | **38 不变**（无新 `.cpp`） |
| 其余 18 个 vcs 文件 | 9,736 行 | **零改动** |

```text
Ccode_vcs（命令层：run/help/30 个业务子命令/merge 引擎；P124 只改 help 文本）
  ├─ Ccode_vcs_odb    odb      对象字节/oid/文件助手（读取：loose 优先 + pack 回退，P124 零改动）
  ├─ Ccode_vcs_refs   refs     ref 路径/lock+rename/reflog
  ├─ Ccode_vcs_remote remote   fetch/push/clone（P124 零改动）
  ├─ Ccode_vcs_gc     gc       可达遍历 + loose prune（P124：--pack 重建仍走 repack 内核）
  ├─ Ccode_vcs_pack   pack     VSPK v3：pack/unpack/verify/repack + RFC1950/1951 codec（P124 核心）
  └─ …（index/tree/commit/merge/status/diff）
```

**数据流（写）**：

```text
vcs pack / repack / gc --pack:
  loose 对象 payload（"<type> <size>\0<payload>" 解析后）+ 旧 v1/v2 packed 记录（先 verify 再解码）
      │   逐对象 code_vcs_pack_zlib_encode：
      │     ① 生成 canonical stored 帧（78 01 + stored blocks + adler32）
      │     ② 生成 fixed Huffman 帧（78 9C + 单个 BFINAL/BTYPE=01 块 + adler32）
      │     ③ 取二者较小者作为 C 字节帧
      ▼
  v3 记录 = 1B type + 32B oid + u64le P + u64le C + frame(C)
  按 oid 升序写入临时 pack → 计算并追加 trailer SHA-256
  → 写临时 VSPI（12 + 40N）→ rename pack → rename idx →（pack --prune）删 loose
      ▼
  vcs_pack=ok objects=N bytes=B path=<repo>/.code/objects.pack
```

**数据流（读）**：

```text
objects.pack v3 记录 → 读 49B 头（type/oid/P/C）→ 读 C 字节 frame
  → code_vcs_pack_zlib_inflate(frame, P)：
      zlib 头 78 9C/78 01（CM=8/CINFO≤7/FCHECK/FDICT=0）
      → 逐块：BFINAL/BTYPE（00 stored / 01 fixed / 10 dynamic）→ 解出 payload（≤ P）
      → 字节对齐 → adler32(P) → 帧尾恰好 C 字节、解出长度恰好 P、adler32 一致
  → 重建 envelope "<type> <P>\0<payload>" → SHA-256 与 oid 比对（verify）或返回对象（read_object）
```

### 2.2 VSPK v3 容器格式（逐字段）

**文件**：`<repo>/.code/objects.pack`（固定单文件；**不是** git 的 `objects/pack/pack-<sha>.pack`）。
**字节序**：所有多字节整数**显式 little-endian、逐字节写入**，无对齐/padding。
**version**：v3 新写；v1/v2 只读兼容（§2.6）。**索引**：`objects.pack.idx`（VSPI）布局与
version 字段**完全不变**（仍 version=1，§2.6）。

```text
objects.pack（VSPK version=3）
offset   size          字段
0        4B            magic = 0x56 0x53 0x50 0x4B（"VSPK"）              ← 与 v1/v2 相同
4        u32le         version = 3                                      ← 唯一版本差异
8        u32le         count = N（记录数）
12       变长          记录 #0 … #(N-1)，连续存放，每条 49 + C 字节：
           +0    1B       type：1=blob 2=tree 3=commit 4=tag（其它值 corrupt）
           +1    32B      oid：SHA-256 摘要的原始 32 字节
           +33   u64le    P：**原始 payload 长度**（未压缩长度）
           +41   u64le    C：**压缩帧长度**（frame 字节数；v1/v2 无此字段）
           +49   C 字节   zlib 流（§2.3），inflate 后必须恰好 P 字节
文件尾    32B           trailer = SHA-256(文件前 size-32 的全部字节)      ← 与 v1/v2 相同
```

- **文件大小恒等式**：`size = 12 + Σ(49 + C_i) + 32`（v2 为 `12 + Σ(41 + stored_i) + 32`）。
- **为什么必须存 C**：v2 的帧长是 P 的纯函数（`stored = 6 + P + 5×blocks`），v3 的帧长取决于
  压缩结果，**不可从 P 推导**；没有 C 就无法在记录区里跳到下一条记录（索引只给第一条的 offset）。
  因此 v3 记录头从 41B 变 49B，`+8B/对象` 是压缩带来的定位成本。
- **C 的合理性上界**：读取端先做 `C ≤ 2P + 4096` 的 sanity 检查
  （[code_vcs_pack.cpp:1410-1420](../../src/code/code_vcs_pack.cpp)），再分配帧缓冲：
  stored 帧 `6 + P + 5×blocks` 与 fixed 帧（≤ ~1.125P + 常数）都落在界内；
  越界一律 `compressed payload too large`（corrupt）。
- **记录顺序**：写出按 **oid 原始 32 字节升序**；读取不依赖记录顺序（VSPI 才要求 oid 升序）。
- **去重**：同一 oid 只出现一次；内容寻址下同 oid 同内容；oid **不参与压缩**（仍是 envelope 的 SHA-256）。
- **不可压缩对象**：fixed 帧可能不小于 stored 帧 → 写 stored（`78 01`）。此帧与 v2 帧**逐字节相同**，
  但记录头 +8B，因此这类对象的**记录**比 v2 大 8B（帧不膨胀）；样本 16 对象全可压缩，未触发回落，
  随机数据实测见 §3.5。
- **count 上限**：`CODE_VCS_PACK_MAX_OBJECTS`（1,048,576）沿用；单对象 P ≤ `CODE_VCS_MAX_FILE`（64 MiB）。

### 2.3 zlib 流与 deflate 块布局（逐字段）

**位置**：v3 每条记录 `+49` 起的 payload 区；**每个对象一个独立 zlib 流**（不是整包一个流）。

```text
zlib 流（每对象一个）
+0    2B     zlib 头：
             fixed Huffman 帧：78 9C（CMF=0x78：CM=8、CINFO=7；FLG=0x9C：FLEVEL=2、FDICT=0；
                                        0x789C % 31 == 0）
             stored 回落帧：  78 01（同 P123；FLEVEL=0）
             读出端不限定这两种：CM=8、CINFO≤7、FDICT=0、FCHECK 合法即可（兼容 zlib/git 流）
+2    变长   deflate 块序列（RFC1951 §3.2.3）：
             1bit  BFINAL（最后一块为 1）
             2bit  BTYPE（00=stored，01=fixed Huffman，10=dynamic Huffman；11 非法）
             写出端只产出两种帧：
               (a) fixed：单个 BFINAL=1/BTYPE=01 块，内容为 LZ77 字面量/匹配
                           + 块结束符 256，随后按字节边界补零
               (b) stored：0x00/0x01 块头 + u16le LEN + u16le NLEN(~LEN) + LEN 字节，>65535 分块
末块后  4B    adler32(P) 大端（a=1,b=0；逐字节 a=(a+b)%65521; b=(b+a)%65521）
```

**帧长**：

- fixed 帧：`C = 2 + ceil(bits/8) + 4`，`bits` 由 token 序列决定（不可由 P 推导）。
- stored 帧：`C = 6 + P + 5×blocks`，`blocks = P==0 ? 1 : ceil(P/65535)`（与 v2 完全相同）。
- 读取端**不信任任何长度公式**：必须 inflate 出恰好 P 字节，并让帧尾恰好落在 adler32 之后。

**小帧示例（文档轮用 P124 隔离构建实测，§4.5）**：

```text
payload = "abc"（P=3）→ 写出端选 fixed（11B < stored 14B）：
  78 9C                  zlib 头（fixed Huffman / FLEVEL=2）
  4B 4C 4A 06 00         BFINAL=1 BTYPE=01；tokens = lit 'a'、lit 'b'、lit 'c'、EOB(256)
  02 4D 01 27            adler32("abc") = 0x024D0127（大端）
  → 记录 = 49 + 11 = 60B（P123 v2 为 41 + 14 = 55B，小对象 v3 记录多 5B）

payload = "abcabcabcabc"（P=12）→ fixed（12B）：
  78 9C                  zlib 头
  4B 4C 4A 86 23 00      BFINAL=1 BTYPE=01；tokens = lit 'a'、lit 'b'、lit 'c'、
                         match len=9 dist=3、EOB(256)
  1D E0 04 99            adler32("abcabcabcabc") = 0x1DE00499
  → 记录 = 49 + 12 = 61B（v2 为 41 + 23 = 64B）

payload = 512B 随机字节 → 写出端选 stored（523B < fixed ~546B）：
  78 01 | 01 | 00 02 | FD FF | <512 字节> | <adler32 4B>
  → 帧 = 6 + 512 + 5 = 523B；记录 = 49 + 523 = 572B（v2 记录 41 + 523 = 564B，仅头 +8B）
```

### 2.4 deflate 编码器：RFC1951 fixed Huffman + LZ77 匹配

**代码**：[code_vcs_pack.cpp:544-661](../../src/code/code_vcs_pack.cpp)（fixed 编码）、
[:1021-1033](../../src/code/code_vcs_pack.cpp)（stored 回落选择）、
[:302-331](../../src/code/code_vcs_pack.cpp)（RFC 长度/距离基表、码长顺序表）、
[:473-534](../../src/code/code_vcs_pack.cpp)（fixed 码表）。

**fixed 码表（RFC1951 §3.2.6）**：

| 符号 | 码长 | 规范码值 | 写出（bit 反序后 LSB-first） |
| --- | --- | --- | --- |
| literal 0..143 | 8 | `0x30 + sym` | `bit_reverse(code, 8)` |
| literal 144..255 | 9 | `0x190 + (sym-144)` | `bit_reverse(code, 9)` |
| 长度码 256..279 | 7 | `sym-256` | `bit_reverse(code, 7)` |
| 长度码 280..287 | 8 | `0xC0 + (sym-280)` | `bit_reverse(code, 8)` |
| distance 0..31 | 5 | `sym` | `bit_reverse(sym, 5)` |

长度码 257..285 → `(base, extra_bits)` 用 RFC 表（[:311-318](../../src/code/code_vcs_pack.cpp)），
distance 0..29 → 同样（[:319-327](../../src/code/code_vcs_pack.cpp)）。写出器用
`code_vcs_pack_fixed_codes`（[:503-534](../../src/code/code_vcs_pack.cpp)）一次性反序生成
literal/distance 两张码表，`code_vcs_pack_bits_put`（[:387-398](../../src/code/code_vcs_pack.cpp)）
按 LSB-first 写位。

**LZ77 匹配策略（贪心）**：

1. **hash**：3 字节前缀 `(b0*31 + b1)*31 + b2` 取低 15 位（[:536-541](../../src/code/code_vcs_pack.cpp)），
   `head[32768]` 记录最近位置，`prev[32768]` 是位置环上的前驱链（`prev[pos & 32767]`）。
2. **窗口**：`distance ≤ 32768`（`CODE_VCS_PACK_DEFLATE_WINDOW`）；匹配长度 `3..258`
   （MIN/MAX_MATCH）；**无 lazy matching**、无 good/nice 阈值。
3. **贪心**：每位置取链上最长匹配（链长上限 **64**，[:589](../../src/code/code_vcs_pack.cpp)），
   `len ≥ 3` 才发匹配；否则发字面量。命中后把 `pos+1..pos+len-1` 逐位置插入 hash 链
   （保证后续位置可被匹配，避免跳过窗口）。
4. **距离**：发出匹配时 `best_dist = pos - candidate`（编码器天然保证 ≤ 32KiB 且 ≥1）；
   匹配可重叠（distance < length，RFC 允许，解码端逐字节复制）。
5. **块结构**：整个 payload 编成**一个** BFINAL=1、BTYPE=01 的块，块结束写 EOB(256)，
   然后 `bits_flush` 到字节边界，追加 adler32（大端）。
6. **stored 回落**：`zlib_encode` 同时生成 canonical stored 帧与 fixed 帧，取更短者：
   `deflated.size() < stored.size() ? deflated : stored`（[:1021-1033](../../src/code/code_vcs_pack.cpp)）。
   因此 **frame 尺寸 ≤ v2 帧尺寸**，压缩永不倒贴（除记录头 +8B）。
7. **复杂度**：时间 `O(n × 64 × 最长匹配)` 最坏，实测 16 对象（2.24MB payload）编码在秒级；
   内存每对象 `head+prev` 256KB + payload + stored/fixed 两份帧缓冲。

### 2.5 inflate 解码器：stored / fixed / dynamic 三条路径

**代码**：[code_vcs_pack.cpp:663-702](../../src/code/code_vcs_pack.cpp)（stored）、
[:704-781](../../src/code/code_vcs_pack.cpp)（literal/length/distance 主循环）、
[:783-799](../../src/code/code_vcs_pack.cpp)（fixed）、
[:801-902](../../src/code/code_vcs_pack.cpp)（dynamic）、
[:904-1019](../../src/code/code_vcs_pack.cpp)（zlib 包装/收尾）、
[:333-471](../../src/code/code_vcs_pack.cpp)（canonical Huffman 构表/解码）。

**通用结构**：

- `bit_reader`（[:342-385](../../src/code/code_vcs_pack.cpp)）：LSB-first 从帧体逐字节取位，
  越界置 `error`；`bit_align` 丢弃当前字节剩余位（stored 块头与 adler32 都按字节对齐）。
- `huffman`（[:336-340](../../src/code/code_vcs_pack.cpp)）：`count[16]` + `symbol[288]` canonical 表；
  `huff_build`（[:412-446](../../src/code/code_vcs_pack.cpp)）按码长统计 → 拒绝 over-subscribed（左数<0）
  → 拒绝 incomplete（唯一例外：单码 1bit，用于 distance 表）；`huff_decode`
  （[:449-471](../../src/code/code_vcs_pack.cpp)）逐位 canonical 走表（puff.c 风格）。
- **输出上限**：`inflate` 全程以记录头声明的 P 为 `out_limit`：literal/匹配/ stored 数据
  任一越界 → `deflate output too large`（**zlib bomb 防护**：不管流多"压缩"，解出字节数不可能超 P）。

**三条路径**：

| BTYPE | 处理 | 关键校验 |
| --- | --- | --- |
| 00 stored | `bit_align` → 读 u16le LEN/NLEN → 复制 LEN 字节 | `NLEN == ~LEN`；`LEN ≤ 帧剩余字节`；`LEN ≤ P - 已解出` |
| 01 fixed | 用 RFC 固定码长构 literal/distance 表 → 主循环 | 码合法；长度码 ≤285；distance 码 ≤29；`distance ≤ 已解出字节`；输出 ≤ P |
| 10 dynamic | 读 HLIT(5)+257、HDIST(5)+1、HCLEN(4)+4；按 `16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15` 顺序读 3bit 码长；用码长码解码 `HLIT+HDIST` 个码长（0..15，16=重复前值 3-6、17=重复 0 3-10、18=重复 0 11-138）；`lit` 必须含 256；构表后主循环 | `HLIT ≤ 286`、`HDIST ≤ 30`；重复不越界、`lit[256] ≠ 0`；over-subscribed/incomplete 拒绝；其余同 fixed |

**收尾（[:904-1019](../../src/code/code_vcs_pack.cpp)）**：

1. zlib 头：`CM=8`（否则 `invalid zlib compression method`）、`CINFO≤7`（`invalid zlib window size`）、
   `(CMF<<8|FLG) % 31 == 0`（`invalid zlib header check`）、`FDICT=0`（`invalid zlib preset dictionary`）；
2. 逐块直到 BFINAL=1（BTYPE=11 → `invalid deflate block type`）；
3. `bit_align` → 读 4B 大端 adler32；
4. **帧尾恰好结束**：`reader.pos == reader.size`（否则 `zlib stream size mismatch`）；
5. **解码长度恰好 P**（`zlib payload length mismatch`）；
6. **adler32 一致**（`zlib adler32 mismatch`）。

### 2.6 v1/v2/v3 兼容读取矩阵与写侧升级

1. **读 pack 头**：`version ∈ {1,2,3}`（[code_vcs_pack.cpp:1171-1195](../../src/code/code_vcs_pack.cpp)），
   其它值 `unsupported pack version: <n>` → `corrupt pack: ...` exit 1。
2. **记录头长度按 version**：`record_header_size`（[:1399-1408](../../src/code/code_vcs_pack.cpp)）：
   v3=49、v1/v2=41；混排不允许（version 全局决定记录布局）。
3. **记录读取分支**（[:1427-1550](../../src/code/code_vcs_pack.cpp)）：

   | version | 记录 | payload 解码 | 长度来源 |
   | --- | --- | --- | --- |
   | 1 | 41B 头 + P 字节 verbatim | 原样 | P |
   | 2 | 41B 头 + canonical stored 帧 | `zlib_stored_decode`（canonical 分块/LEN/NLEN/帧长/adler） | `stored(P)` 公式 |
   | 3 | 49B 头 + C 字节帧 | `zlib_inflate`（stored/fixed/dynamic + zlib 包装全校验） | 记录头 C |

4. **索引**：VSPI **只接受 version=1**（v1/v2/v3 pack 共用）；`offset` 仍指记录 type 字节绝对偏移；
   `12 + 40×N`、oid 升序、offset 落在 `[12, size-32]` 全部沿用。
5. **写侧只写 v3**：
   - `pack`：枚举 loose + 既有合法 pack（先完整 verify）→ 旧记录**解码**→ 与新 loose 一起
     逐对象**重编码 v3** → 写新容器（累积语义不变；旧 v1/v2 记录全部升级）；
   - `repack`/`gc --pack`：可达集合 → 重建 v3 容器；
   - 不写「v1/v2 记录 + v3 记录」混排容器（version 字段全局决定记录布局）。
   - 注意：packed-only 旧容器用 `vcs pack` 升级会先报 `no objects to pack`
     （P121 起的"至少一个 loose"守卫，[:2433-2437](../../src/code/code_vcs_pack.cpp)）；
     升级这类仓库应 `unpack` 后再 `pack`，或直接 `repack`/`gc --pack`（§5 #8）。
6. **loose 对象**：完全不受影响（仍是 raw `"<type> <size>\0<payload>"`）；压缩只发生在容器内，
   oid 仍是对 envelope 字节的 SHA-256，**压缩不参与 oid 计算**。

### 2.7 `pack` / `unpack` / `verify` / `repack` / `gc --pack` 与 odb 读取路径

1. **`vcs pack [--prune]`**：语法/输出行不变 `vcs_pack=ok objects=N bytes=B path=...`；
   - 枚举全部 loose（P121 规则）+ 既有合法 pack（v1/v2/v3，先完整 verify）；
   - 既有记录解码后按 v3 重编码（升级）；新 loose 按 oid 升序追加；
   - `bytes` 因真实压缩**显著变小**（同一 16 对象样本 2,240,199 → 1,008,839，§3.1）；
   - `--prune` 仍删除全部被枚举 loose 副本与空 fan 目录；**不做可达筛选**（pack 不是 gc）。
   - 写出器（[:1846-1965](../../src/code/code_vcs_pack.cpp)）：49B 记录（C 字段在 +41）、
     逐对象 `zlib_encode` → 编码后算 trailer SHA-256 追加 → idx `12+40N`。
2. **`vcs unpack [--prune]`**：输出行不变 `vcs_unpack=ok objects=N`；逐条记录按 version 解码
   （v1 verbatim / v2 stored / v3 inflate）→ 重建 envelope → 写 loose（相同字节跳过/不同替换）；
   `--prune` 在全部写回后删 pack+idx。
3. **`vcs verify --pack`**：输出行不变 `vcs_verify=ok objects=N source=pack`；接受 version 1/2/3，
   v3 逐记录 inflate（§2.8）。
4. **`vcs repack [--dry-run]`**：语义/输出行不变（`vcs_repack=ok objects=N dropped=M bytes=B[ dry_run=1]`）；
   新容器是 v3，`bytes` 因压缩变小；旧 packed 不可达记录被真正移除（P123 语义保留）。
5. **`vcs gc --pack`**：语义/输出行不变（`vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]`）；
   重建记录是 v3（`Ccode_vcs_gc` 只改注释，[:19-23](../../src/code/code_vcs_gc.cpp)）。
6. **odb 读取回退**：`code_vcs_pack_read_object`/`has_object` 接口与顺序不变
   （loose 优先、pack 回退）；`read_record` 内部按 version 分支，
   因此 `cat-file`/`log`/`checkout`/`status`/`diff`/`rev-parse`/`gc` 在 v3 pack 上**零改动**。

### 2.8 `vcs verify --pack` 校验项

输出行不变 `vcs_verify=ok objects=N source=pack`；接受 version 1/2/3（[:2041-2180](../../src/code/code_vcs_pack.cpp)）：

| # | 校验项 | v1 | v2 | v3 | 失败细节（`corrupt pack: <detail>`） |
| --- | --- | --- | --- | --- | --- |
| 1 | pack/idx 成对存在；VSPK/VSPI magic；version ∈ {1,2,3}；count ≤ 1,048,576 | ✓ | ✓ | ✓ | `pack too small` / `invalid pack magic` / `unsupported pack version` / `pack object count too large` |
| 2 | count ≤ 1,048,576；idx 文件大小恰 `12+40N`；oid 严格升序无重复 | ✓ | ✓ | ✓ | `index size mismatch` / `index not sorted at: <oid>` |
| 3 | idx count == pack count；offset 落在 `[12, size-32]` | ✓ | ✓ | ✓ | `index object count mismatch` / `record offset out of range` |
| 4 | offset 升序后布局连续：记录头按 version（41/41/49），步长 v1 `41+P`、v2 `41+stored(P)`、v3 `49+C`；末条结束 == `size-32` | ✓ | ✓ | ✓ | `record offset mismatch at:` / `record area size mismatch` |
| 5 | 记录 type ∈ 1..4；记录 oid == idx oid；`P ≤ 64 MiB` | ✓ | ✓ | ✓ | `object type invalid` / `object oid mismatch` / `object payload too large` |
| 6 | v3 的 C sanity 上界 `C ≤ 2P+4096` | — | — | ✓ | `compressed payload too large` |
| 7 | v2 帧：头字节 `78 01`；canonical 分块（块数/末块 LEN=余数/前块 65535）；LEN/NLEN 互补；`ΣLEN == P`；帧长 == `stored(P)` | — | ✓ | — | `invalid zlib header` / `invalid zlib stored block header` / `invalid zlib stored block length` / `truncated zlib stored block data` / `zlib stored frame size mismatch` |
| 8 | v2 帧尾 adler32 == `adler32(payload)`（大端） | — | ✓ | — | `invalid zlib adler32 trailer` / `zlib adler32 mismatch` / `zlib payload length mismatch` |
| 9 | v3 zlib 头（CM/CINFO/FCHECK/FDICT）；deflate 块（BTYPE 00/01/10；stored LEN/NLEN/边界；Huffman 码合法；distance ≤ 已解出；输出 ≤ P）；恰好一帧、adler32 收尾、解码长度 == P | — | — | ✓ | `invalid zlib header check` / `invalid deflate block type` / `invalid deflate huffman code` / `deflate distance too far back` / `deflate output too large` / `zlib stream size mismatch` / `zlib adler32 mismatch` / `zlib payload length mismatch` 等（细节文本不逐字冻结） |
| 10 | 重建 envelope `"<type> <P>\0<payload>"` 的 SHA-256 == 记录 oid | ✓ | ✓ | ✓ | `object checksum mismatch` |
| 11 | 文件尾 trailer == SHA-256(文件前 `size-32` 字节) | ✓ | ✓ | ✓ | `trailer checksum mismatch` |

- **v3 的"帧长精确"**：读取端必须 inflate 完并确认 `reader.pos == C`，因此记录区可连续 walk；
  截断/多字节/尾部多余都按布局或流错报坏（不会静默接受）。
- **v2 canonical 校验冻结**：v2 只读，仍按 P123 的 canonical stored 规则校验；**不能**用 v3 的宽松
   inflate 规则去读 v2 记录。
- 所有错误统一 `vcs_error: corrupt pack: <detail>` exit 1；v3 记录内部错误包装为
  `record at <oid>: <detail>`（[:2114-2119](../../src/code/code_vcs_pack.cpp)）。

### 2.9 输出契约（旧行 / help / 错误 / 退出码）

| 命令 | P123 行 | P124 行 | 说明 |
| --- | --- | --- | --- |
| `pack [--prune]` | `vcs_pack=ok objects=N bytes=B path=<path>` | **格式逐字节不变** | `bytes` 变小（v3 压缩）；旧 v1/v2 容器被升级 |
| `unpack [--prune]` | `vcs_unpack=ok objects=N` | **逐字节不变** | 读 v1/v2/v3 |
| `verify [--pack]` | `vcs_verify=ok objects=N source=pack` | **逐字节不变** | 接受 v1/v2/v3 |
| `repack` | `vcs_repack=ok objects=N dropped=M bytes=B` | **逐字节不变** | 新容器 v3，`bytes` 变小 |
| `repack --dry-run` | `vcs_repack=ok objects=N dropped=M dry_run=1` | **逐字节不变** | 不写任何文件；无 `bytes` |
| `gc` / `gc --dry-run` | `vcs_gc=ok reachable=N pruned=P[ dry_run=1]` | **逐字节不变** | 语义不变 |
| `gc --pack` / `--dry-run` | `vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]` | **逐字节不变** | 重建记录改 v3；`vcs_repack` 行仍被重定向吞掉 |
| `vcs help` | 66 行 | **66 行（4 行文本更新）** | `(v2)`→`(v3)` 与 `inflate` 字样（[:220-228](../../src/code/code_vcs.cpp)） |

- **错误面**：P106–P123 的错误文本全部保留；P124 只**追加**新的 v3 流错误明细（前缀不变：
  `vcs_error: corrupt pack: ...`）。无新增命令、无新增成功输出行。
- **退出码**：全部 0/1，无"结果值当状态码"（AGENTS §2.6）。
- **冻结范围**：P106–P123 的 30 个命令 stdout/stderr、退出码、对象 oid、`v1/v2` 容器字节；
  P124 允许变化：`pack`/`repack`/`gc --pack` 写出的容器字节（v2→v3）、`bytes` 字段、
  help 文本 4 行、`corrupt pack` 的细节文本。

### 2.10 分派、常量与行数预算

| 面 | P123 | P124 |
| --- | --- | --- |
| `run()` 业务分派 | 30（[code_vcs.cpp:121-150](../../src/code/code_vcs.cpp)） | **30 不变**（无新命令） |
| 动作表 | `vcs` = `BIT20`、`CODE_ACTION_COUNT`=21 | **零改动** |
| worker 值成员 | 11 | **11**（pack worker 无新增成员） |
| build 源列表 | 38 | **38**（无新 `.cpp`） |
| `vcs help` | 66 行 | **66 行**（4 行文本改 v3） |
| 新增/变更常量（[code_vcs_pack.h:55-79](../../src/code/code_vcs_pack.h)） | — | `VERSION=3`、`VERSION_STORED=2`、`VERSION_LEGACY=1`、`RECORD_HEADER_V3=49`、`ZLIB_FLG=0x01`（stored）、`ZLIB_FLG_DEFLATE=0x9C`（fixed）、`DEFLATE_WINDOW=32768`、`DEFLATE_MIN_MATCH=3`、`DEFLATE_MAX_MATCH=258`；`INDEX_VERSION=1` 不变 |
| smoke `Check` | 584 | **584 不变**（未加断言，§4.2） |
| 24 个 vcs 文件 | 14,180 行 | **15,027 行（+847）** |

**文件行数快照（2026-12-01 06:53 只读 + 文档轮复核）**：

| 文件 | P123 | P124 | 变化 |
| --- | --- | --- | --- |
| `code_vcs_pack.cpp` | 2,119 | **2,950** | +831 |
| `code_vcs_pack.h` | 158 | **168** | +10 |
| `code_vcs_gc.cpp` | 509 | **510** | +1（注释） |
| `code_vcs_gc.h` | 63 | **63** | 文本 |
| `code_vcs.cpp` | 1,339 | **1,339** | 文本（help 4 行 + 注释） |
| `code_vcs.h` | 256 | **261** | +5（P124 注释段） |
| 其余 18 文件 | 9,736 | **9,736** | 0 |
| **合计** | **14,180** | **15,027** | **+847** |

> 行数不是契约：`run()` 分派 30 / `vcs help` 66 行 / `vcs_*` 输出行 / `v1/v2/v3` 字节布局才是契约；
> 行数快照用于估算与复核。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；输出行是**实现契约**（`<...>` 为字段占位），
> `bytes` 的实测值来自文档轮隔离构建（§4.5，**不是**共享 `code_cli.exe`）。
> `<!-- LEAD: 以下 vcs_* 行为实现契约；官方 smoke 实测样例由 Lead 回填 -->`

### 3.1 v3 `pack --prune`：同一内容容器显著变小

```bash
$ vcs init .
$ vcs add ...
$ vcs commit -m first
$ vcs pack --prune
vcs_pack=ok objects=16 bytes=<B_v3> path=E:\tmp\r1\.code\objects.pack
$ vcs verify --pack
vcs_verify=ok objects=16 source=pack
```

- 同一 16 对象样本（14 blob + tree + commit；payload 2,239,173B）：
  P123 v2 `bytes=2240199` → P124 v3 `bytes=1008839`（**45.03%**，**2.22×**）。
- 记录恒等式：`12 + 16×49 + 1,008,011 + 32 = 1,008,839`。
- 容器里全部是 v3 记录（旧 v1/v2 容器被整体重编码，不混排）。

### 3.2 读路径：loose 已删，走 pack 回退 + inflate

```bash
$ vcs cat-file -t <HEAD>
vcs_type=commit
$ vcs cat-file -p <HEAD>
tree <tree-oid>
author ...
committer ...
                                     # payload 输出到 stdout；vcs_cat=ok ... 走 stderr
$ vcs log
vcs_log sha=<commit> ... subject=...
vcs_log=ok commits=1
$ vcs status --short
                                     # 干净工作区无输出
```

### 3.3 `repack` / `gc --pack`：重建仍是 v3，输出行不变

```bash
$ vcs repack
vcs_repack=ok objects=16 dropped=0 bytes=<B_v3'>
$ vcs verify --pack
vcs_verify=ok objects=16 source=pack
$ vcs gc --pack
vcs_gc=ok reachable=16 pruned=0 packed=0
$ vcs pack
vcs_error: no objects to pack      # loose 已被 pack --prune 清空（P121 守卫不变）exit 1
```

### 3.4 旧容器读取与升级（v1/v2 → v3）

```bash
# 仓库里是 P123 写出的 v2 容器（objects.pack version=2）
$ vcs verify --pack
vcs_verify=ok objects=16 source=pack      # v2 只读兼容
$ vcs cat-file -t <oid>
vcs_type=blob                             # v2 stored 帧解码
$ vcs unpack --prune
vcs_unpack=ok objects=16
$ vcs pack --prune
vcs_pack=ok objects=16 bytes=<B_v3>       # 升级：v2 → v3（体积变小）
$ vcs verify --pack
vcs_verify=ok objects=16 source=pack
```

- packed-only 的 v2/v1 仓库：`vcs pack` 会报 `no objects to pack`（没有 loose 可枚举），
  应先用 `unpack` 再 `pack`，或直接 `repack`/`gc --pack` 重建 v3（§5 #8）。
- v1 fixture 同理：`verify --pack`/`cat-file`/`unpack` 全通，`pack --prune` 后容器 version=3。

### 3.5 stored 回落：不可压缩/极小对象不膨胀

```bash
# 仓库 D：abc.txt(3B) repeat.txt(12B) random512.bin(512B 随机) random64k.bin(65536B 随机)
$ vcs pack --prune
vcs_pack=ok objects=6 bytes=<B> path=...
```

| 对象 | P | 帧类型 | C | 说明 |
| --- | --- | --- | --- | --- |
| `abc.txt` | 3 | fixed（`78 9C`） | 11 | 小对象 fixed 仍比 stored（14B）小 |
| `repeat.txt` | 12 | fixed（`78 9C`） | 12 | 匹配 `len=9 dist=3` |
| `empty.bin` | 0 | fixed（`78 9C`） | **8** | `78 9C 03 00 00 00 00 01`（空块 EOB + adler32=1），比 stored 11B 更小 |
| `random512.bin` | 512 | **stored 回落**（`78 01`） | 523 | `78 01｜01｜00 02｜FF FD｜512B｜adler32`（`6+512+5`；与 v2 帧同字节） |
| `random64k.bin` | 65,536 | **stored 回落**（`78 01`） | 65,552 | 两块：`6+65536+5×2` |

- 结论：压缩收益在可压缩数据上；不可压缩数据帧不涨、记录头 +8B 是唯一成本；
  `P=0` 这类极小 payload 走 fixed 反而更小（v3 记录 57B vs v2 记录 52B：头 +8B、帧 −3B）。

### 3.6 错误场景（v3 帧损坏矩阵，文档轮实测）

```text
# 以下每个场景各跑一次 `vcs verify --pack`（互斥的独立副本）
$ vcs verify --pack
vcs_error: corrupt pack: record area size mismatch          # 追加 1 字节（trailer/布局错）
vcs_error: corrupt pack: record at <oid>: truncated zlib adler32      # C 改小 1
vcs_error: corrupt pack: record at <oid>: zlib stream size mismatch   # C 改大 1
vcs_error: corrupt pack: record at <oid>: zlib adler32 mismatch       # 帧内字节翻转
vcs_error: corrupt pack: record at <oid>: compressed payload too large # P 篡改 → C 越界
vcs_error: corrupt pack: record at <oid>: invalid zlib header check   # zlib 头 78 9C→78 00
vcs_error: corrupt pack: unsupported pack version: 4        # version 篡改
vcs_error: corrupt pack: object payload out of range        # 截断文件 1 字节
```

- 全部 exit 1、`corrupt pack` 前缀、无崩溃；`cat-file` 读损坏 pack 干净失败（不输出半截对象）。

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

```text
<!-- LEAD: build.ps1 / build_gen.ps1 0 error / 0 warning，38 源（P124 无新 .cpp） -->
<!-- LEAD: smoke.ps1 pass=584 fail=0（P123 的 584 条逐字节不变；P124 未加断言，§4.2） -->
<!-- LEAD: 旧/新 exe 差分：pack 行 bytes 变小、其余 vcs_* 行/oid/退出码差异=0；
      help 步 66 行不变、4 行文本 v2→v3（§2.9） -->
<!-- LEAD: action_diff 20/20/20 不变（不动动作表）；vcs_oracle.ps1 结果不变（无 git 则 skipped） -->
<!-- LEAD: POSIX 分支（-DWINDOWS_OS=0 -DLINUX_OS=1）单文件编译通过 -->
<!-- LEAD: capability 35/35/0/0；doc_links broken=0 -->
```

### 4.2 smoke：584 不变的口径

P124 **没有新增 smoke 断言**（`smoke.ps1` 未改，`Check` 计数仍 584）。理由：

1. **不新增命令/输出行**：`pack/unpack/verify/repack/gc` 的断言全部是行格式/字段正则，
   v3 只改变 `bytes` 数值与容器字节，`objects=3`、`vcs_verify=ok`、`vcs_repack=ok ... dropped=`,
   `vcs_gc=ok ...` 全部保持不变。
2. **既有 vcs 断言恰好覆盖 v3 关键路径**：`vcs pack` → `cat-file`（pack 回退 + inflate）→
   `verify --pack`（v3 帧校验）→ `unpack` → 追加 `'x'` 后 `verify` 报 `corrupt pack`；
   `gc --pack` 重建后 `cat-file`；`repack`/`repack --dry-run`/`repack drops unreachable`
   （[smoke.ps1:1607-1690](../../ai/code-package/validation/smoke.ps1)）。
3. **v1/v2 兼容没有 smoke 覆盖**（无历史 exe 可用）：由文档轮 fixture 自测覆盖（§4.5），
   并把 v2 只读兼容写进 §2.6；未来如需固化可加 fixture 脚本（§6 #8）。

```text
<!-- LEAD: 上述为设计口径；官方 smoke.ps1 集成后 `code-cli: pass=584 fail=0` -->
```

### 4.3 与 Python zlib / git 的交叉验证方法（文档轮已执行）

**目标**：证明 `①写出端是合法 zlib/deflate 流 ②读取端能吃外部 zlib/git 流 ③压缩率对比有可靠参考`。

1. **写出端 → Python zlib 解压**（最严格的正向验证）：
   ```python
   # 解析 v3 记录：49B 头（type/oid/P/C）+ C 字节 frame
   payload = zlib.decompress(frame)          # 每个对象都做
   assert len(payload) == P
   assert hashlib.sha256(b"<type> %d\0" % P + payload).hexdigest() == oid
   ```
   结果：**16/16** v3 帧 `zlib.decompress` 成功且逐字节等于 payload、oid 重算一致。
2. **读取端 ← Python zlib 产物**（反向验证，覆盖 dynamic/fixed/stored 三种外部帧）：
   用 Python 生成三类 zlib 流并**手工拼成 v3 容器**（同样的 49B 记录头 + VSPI + trailer），
   交给 P124 读取端：
   - `zlib.compress(payload, 9)` → 14 dynamic + 2 fixed 的 BTYPE 分布；
   - `compressobj(..., Z_FIXED)` → 16 个 fixed 块；
   - canonical stored 帧 → 16 个 stored 块；
   三者均 `vcs verify --pack` ok、`vcs cat-file -p` 逐字节等于 payload、`unpack --prune` 后
   loose 对象 SHA-256 正确。
3. **读取端 ← 真实 git loose 流**（最接近 P125 的场景）：
   ```bash
   git init --object-format=sha256 $TMP/g
   git -C $TMP/g -c core.looseCompression=6 hash-object -w <file>
   # .git/objects/<oid[0:2]>/<oid[2:]> 就是 zlib 流；zlib.decompress == "blob <n>\0<content>"
   ```
   把该 git zlib 流当作 v3 帧、把 git 解压出的 envelope 当作 payload 拼成 v3 容器：
   `verify --pack` ok、`cat-file -p` 输出与 envelope 逐字节一致（70429B）。
   git 2.45.2 的 14 个 blob loose 流 BTYPE 分布 **13 dynamic + 1 fixed**，
   证明"读端必须支持 dynamic"不是过度设计。
4. **压缩率参考**：同一 payload 分别用 Python `zlib.compress(level=1/6/9)`、
   `Z_FIXED`（level 6 匹配器 + fixed 码）与 git `core.looseCompression=6` 压 envelope，
   与 C++ v3 帧对比（§4.4）。
   - **注意 git 默认级别**：git 文档中 `core.looseCompression` 缺省为 1（best speed）；
     实测本机 Git for Windows 2.45.2 对 115,791B 的 `smoke.ps1` 默认 loose 输出 21,908B
     （= zlib level 1 同尺寸），显式 `-c core.looseCompression=6` 后 17,188B
     （= Python zlib level 6 同尺寸）。对拍时**显式固定 6 级**，否则会把 git 默认级别误当参考。
   - Python 3.12.4 / zlib 1.3.1；git 2.45.2.windows.1。
5. **损坏矩阵**：对真实 v3 容器做 8 类字节篡改（§3.6），读取端全部报 `corrupt pack` exit 1，
   无崩溃、无半截 payload。

### 4.4 压缩率实测表（同一 16 对象；文档轮隔离构建 + Python git 对拍）

**样本**：临时仓库 14 个 blob（7 个 `.cpp/.h` 共 180,906B、2 篇 `.md` 共 139,448B、
1 个 `.json` 10,355B、1 个 `.ps1` 115,791B、1 个 1.79MB `.exe`、2 个 ≤195B 小文件）
+ 1 tree（778B）+ 1 commit（183B）；payload 合计 **2,239,173B**。
v2 容器由 P123 exe 写出，v3 由 P124 隔离构建对**同一 oid 集合**重写（升级路径），排除内容差异。

**按对象类别（字节；`v3/P`=对原始 payload；git 列仅 blob、含 envelope 头）**：

| 对象类别 | 个数 | P | v2 帧 | **v3 帧** | v3/P | v3/v2 | zlib -1 | zlib -6 | zlib -9 | zlib Z_FIXED | git loose(6) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 源文件 `.cpp/.h` | 7 | 180,906 | 180,983 | **52,378** | 28.95% | 28.94% | 53,541 | 44,130 | 43,945 | 50,627 | 44,204 |
| 文档 `.md` | 2 | 139,448 | 139,480 | **58,330** | 41.83% | 41.82% | 58,305 | 49,973 | 49,854 | 56,512 | 50,000 |
| 配置 `.json` | 1 | 10,355 | 10,366 | **3,709** | 35.82% | 35.78% | 3,332 | 3,049 | 3,041 | 3,621 | 3,059 |
| 脚本 `.ps1` | 1 | 115,791 | 115,807 | **19,709** | 17.02% | 17.02% | 21,895 | 17,175 | 17,038 | 19,164 | 17,188 |
| 二进制 `.exe` | 1 | 1,791,488 | 1,791,634 | **872,858** | 48.72% | 48.72% | 833,040 | 762,408 | 759,366 | 833,866 | 762,416 |
| tree | 1 | 778 | 789 | **664** | 85.35% | 84.16% | 668 | 664 | 664 | 664 | — |
| commit | 1 | 183 | 194 | **136** | 74.32% | 70.10% | 124 | 123 | 123 | 136 | — |
| 小 blob（2 个） | 2 | 224 | 246 | **227** | 101.34% | 92.28% | 207 | 207 | 207 | 227 | 223 |
| **合计（16 对象）** | **16** | **2,239,173** | **2,239,499** | **1,008,011** | **45.02%** | **45.01%** | **971,112** | **877,729** | **874,238** | **964,817** | 877,090（14 blob） |

**容器整体**：

| 指标 | P123 v2 | P124 v3 | v3/v2 | 说明 |
| --- | --- | --- | --- | --- |
| `objects.pack` 字节 | 2,240,199 | **1,008,839** | **45.03%** | `12 + Σ(49+C) + 32`；**2.22× 压缩** |
| 记录头开销 | 16×41 = 656B | 16×49 = 784B | +128B | 换 C 字段（可定位压缩帧） |
| 帧字节合计 | 2,239,499 | 1,008,011 | 45.02% | 帧本身 |
| 容器/payload | 100.05% | **45.05%** | — | v3 存储比原始对象小一半以上 |

**与参考实现的差距（同一 payload 合计）**：

| 参考 | 字节 | C++ v3 / 参考 | 差距来源 |
| --- | --- | --- | --- |
| Python zlib **-1**（dynamic，快匹配器） | 971,112 | **+3.80%** | 固定码 + 贪心匹配器 |
| Python zlib **-6**（dynamic，默认） | 877,729 | **+14.84%** | 无 dynamic Huffman 编码 |
| Python zlib **-9** | 874,238 | +15.30% | 同上 |
| Python zlib **Z_FIXED**（level 6 匹配器 + fixed 码） | 964,817 | **+4.48%** | 贪心/链长 64 弱于 zlib lazy match |
| git `core.looseCompression=6` loose（14 blob，含 envelope） | 877,090 | **+14.93%** | git 用 dynamic Huffman + 压 envelope |

**代表性对象**（v2 帧 → v3 帧）：`code_vcs_pack.cpp` 61,722 → **13,452**（21.8%，4.6×）、
`smoke.ps1` 115,807 → **19,709**（17.0%，5.9×）、`120-p123-...md` 70,434 → **30,116**
（42.8%，2.3×）、`code_cli.exe` 1,791,634 → **872,858**（48.7%，2.05×）、
tree 789 → **664**、commit 194 → **136**。

> 口径说明：v3 帧 = 每对象 zlib 流（不含 49B 记录头）；v2 帧 = stored 帧（不含 41B 记录头）；
> `zlib -x` 列的 payload 与 C++ 完全相同（blob 即文件内容；tree/commit 为其原生字节）。
> 以上由文档轮 `measure_v3.py` 在隔离构建上生成，原始数据存 `%TEMP%\p124doc\v3_real.json`（不进仓库）。

### 4.5 兼容性 / 自测实测（文档轮隔离构建，2026-12-01）

**构建**：用 [build.ps1](../../ai/code-package/validation/build.ps1) 的同一源列表/参数（38 TU，
`-std=c++11 -O1 -Wall -Wextra -Wno-unused-parameter`，Zig clang 0.17.1）编译到 `%TEMP%`（**不覆盖**共享
`code_cli.exe`）：**exit=0，warnings=0，errors=0**。

**自测：79/79 PASS**（`%TEMP%\p124doc\test_cli.py`，隔离 exe、隔离临时仓库；覆盖项）：

| 组 | 覆盖 | 结果 |
| --- | --- | --- |
| v3 读路径 | `verify --pack`；16 对象 `cat-file -t`；blob/tree/commit `cat-file -p` 逐字节；`log`（pack 回退） | PASS |
| v3 重建 | `repack`（v3→v3）、`verify`、`gc --pack`、`verify`、`pack`（无 loose → `no objects to pack` exit 1） | PASS |
| 外部帧兼容 | v3 容器装 Python zlib **dynamic**（level 9）/ **Z_FIXED** / **stored** 帧：verify/cat-file/unpack/pack 升级 | PASS |
| 真实 git 流 | 真实 git loose zlib 流（dynamic）作为 v3 帧：verify ok、`cat-file -p` 与 envelope 逐字节一致（70,429B） | PASS |
| 旧容器兼容 | **v1** fixture（按 v1 布局手工构造）、**v2**（P123 写出的容器）：verify/cat-file/unpack/`pack --prune` 升级 v3（包 version=3） | PASS |
| 损坏矩阵 | C+1、C−1、帧字节翻转、zlib 头改坏、截断、追加、version=4、P 篡改：全部 `corrupt pack` exit 1；`cat-file` 干净失败 | PASS |

**真实 v3 容器解析**：16/16 记录 `49+C` 布局连续、envelope SHA-256 与 oid 一致、
trailer SHA-256 一致；帧头全部 `78 9C`（本样本无 stored 回落）。

```text
<!-- LEAD: 以上为文档轮隔离构建证据；官方 build/build_gen/smoke 由 Lead 在集成后回填（§4.1） -->
```

### 4.6 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**38 源**）；
2. `smoke.ps1` 官方结果（**pass=584 fail=0**，未加断言）；
3. `vcs help` 落盘行数（应 **66**）与 4 行 v3 文本；
4. 旧/新 exe 差分（除 `bytes`/容器字节/help 文本外差异=0）；
5. `action_diff`、`vcs_oracle`、POSIX 分支编译结果；
6. deflate-worker 实现轮自测记录（其隔离编译/帧损坏矩阵/多块 payload/v1/v2 fixture）；
7. capability_check.py 与 doc_links_check.py 最终输出；
8. deflate-worker 最终快照与 §2.1/§7 数字一致性（若落盘后继续改，以最终代码回填）；
9. commit message（一行英文 ≤72 字符）与 tag `code-package-p124`（是否推送由 Lead 定）。

---

## 5. 限制（如实）

1. **写端没有 dynamic Huffman**：只写 fixed 码表（+stored 回落）；同一 payload 合计比 zlib level 6
   大 **14.84%**（§4.4）。dynamic 树构造/码长优化、lazy match、`--level/--strategy` 都是 P125 的
   可选优化面（§6 #5）。
2. **LZ77 是"整块内存 + 贪心 hash 链"，不是 zlib 完整滑动窗口实现**：每对象一次性在内存里
   匹配（`head/prev` 各 32K 项、链长上限 64、`len ≥ 3` 才发匹配、**无 lazy match**、
   无 good/nice 阈值、无块切分、无 level 预设）；窗口距离语义仍是 RFC1951 的 32 KiB，
   但没有流式窗口滚动/分段输入/`windowBits` 变体。代价：比 zlib Z_FIXED 大 **4.48%**；
   最坏时间 `O(n × 64 × 258)`，大对象（接近 64MiB）的编码耗时**需实测确认**。
3. **单块 fixed 帧**：每个 payload 编成一个 BFINAL 块（stored 回落时才多块，每块 ≤65535B）。
   deflate 允许任意长压缩块，但"一个大块"对逐块流式解码/增量落盘不友好（P125 可做块切分）。
4. **无 delta**：每个对象存全量 payload；同一文件多版本历史仍线性增长（沿用 P121–P123）。
5. **与 git pack 不互通**：v3 的 **zlib 流本身**可被 git/Python zlib 解开（§4.3），但容器层面
   `VSPK`/`VSPI`、小端头、49B 定长记录、单文件命名、SHA-256 oid、无 fan-out/CRC32/delta
   ——git 不能打开 `.code`，本引擎也读不了 git `.pack`/`.idx`；互通要 P125 的翻译层（§6 #1）。
   `ai/kb` 里"stored-zlib 可被 git 读"的结论针对 **loose 对象文件**，不能外推到 VSPK 容器。
6. **C 的 sanity 上界**：读取端要求 `C ≤ 2P + 4096`（[:1413-1420](../../src/code/code_vcs_pack.cpp)）。
   正常编码器（本引擎/zlib/git）产物都远低于该界；但**手工构造的合法 deflate 流**若用大量
   空块/填充把 C 撑到界外，会被判 `corrupt pack`（防分配攻击的取舍）。
7. **解码端距离上界是"已解出字节数"，不是严格 32 KiB**：`distance ≤ out.size()` 即接受
   （[:764-768](../../src/code/code_vcs_pack.cpp)）；RFC 合规流不会超过 32768，本引擎写端也不会，
   因此正确性不受影响；但"恶意/非标准流用大于窗口的距离"不会被拒（严格化只需加
   `distance > CODE_VCS_PACK_DEFLATE_WINDOW` 判断，P125 可补）。
8. **packed-only 旧容器不能直接 `vcs pack` 升级**：`pack` 枚举 loose 后若为空先报
   `no objects to pack`（P121 守卫，[:2433-2437](../../src/code/code_vcs_pack.cpp)），
   不会走到"解码旧容器"分支；升级 packed-only 的 v1/v2 仓库请用 `repack`/`gc --pack`，
   或 `unpack` 后再 `pack`（§3.4）。
9. **v2 的 canonical stored 校验冻结**：v2 只读，仍要求 canonical 分块/LEN 规则；
   不要用 v3 的宽松 inflate 规则读 v2 记录（两个版本的校验函数分离）。
10. **全量内存/全量 I/O**：`pack`/`repack` 先把所有对象 payload 读进内存，再对每个对象同时生成
    stored 帧 + fixed 帧两份缓冲后取小；峰值约 `Σ payload + 2×单对象帧 + 索引`。
    单对象 ≤64MiB、对象数 ≤1,048,576 的既有上限不变；**需实测确认**具体峰值倍数与最大可处理仓库。
11. **两次 rename 窗口不回滚**（沿用 P121）：pack 已 rename、idx rename 失败时命令报错但不恢复
    旧 pack，留下 pack/idx 不成对（下一次报 `corrupt pack`）。
12. **无并发锁**（沿用 P121）：无 `gc.lock`/pack lock；并发写对象/ref 时行为未定义
    （以 walk/枚举时的快照为准，不丢数据但可能漏对象）。
13. **无压缩级别/策略开关**：写端固定"fixed + stored 回落"，没有 `--level`/`--strategy`/
    `pack.compression` 配置项/环境变量；想换 dynamic 只能改代码（P125）。
14. **无 gzip/RFC1952 包装**：payload 一律 zlib/RFC1950 流；verify 只接受 CM=8（deflate）。
15. **无 CRC32/无 per-object 压缩校验之外的完整性**：完整性靠 envelope SHA-256 + pack trailer
    SHA-256 + adler32（流内），没有 git 的 per-object CRC32。
16. **zlib bomb 防护是"输出不超 P"**：`out_limit = P`（P ≤64MiB）保证内存有界；
    但恶意流仍可让解码器消耗与"输入/输出字节数"同阶的 CPU，极端场景**需实测**评估。
17. **误差文本细节不冻结**：`corrupt pack: record at <oid>: <detail>` 的 `<detail>` 是新增文本
    （§2.8 列出主要类别），不属于 P106–P123 的冻结行。
18. **帮助/文档同步边界**：`vcs help` 的 4 行已改 v3；AGENTS §5（smoke 计数）、README、文档索引
    01–121 由 Lead 集成时统一回填（本文写域外）。
19. **平台限制沿用**：Windows 分支实测、Linux 分支只编译未运行；长路径（未用 `\\?\`）、
    非 ACP 字符、UNC 路径在部分操作可能失败；单对象 64MiB、路径 4096、递归深度 128 上限不变。
20. **本轮未做（P125+）**：多 pack/multi-pack-index、packed-refs、reflog expire、
    remote packed transport、delta、fsck、`count-objects`、`gc --auto`、commit-graph/bitmap。

---

## 6. P125 建议

1. **git pack 只读翻译层（最高优先级）**：解析 git `.pack`/`.idx` v2（stored 先行再 inflate；
   OFS/REF delta 链 + 深度上限；CRC32、256 fan-out、SHA-1/256 双宽度），把 git 对象映射到内部
   `read_object` 接口（只读不写）；**复用 P124 的 inflate** 解对象 payload，补 delta 应用；
   扩展 `vcs_oracle.ps1` 对拍。这是 `.code` 与 `.git` 互读的唯一入口（[120 §6 #2](120-p123-repack-compression.md)）。
2. **packed-refs**：`.code/packed-refs` 读写（`refs/heads`/`tags` 折叠），refs 解析先 loose 后 packed；
   `repack`/`gc` 在重建对象库后把 refs 收敛进 packed-refs；与 fetch/push 的 ref 更新保持一致。
3. **reflog expire + 宽限**：`vcs reflog expire --expire=<date>`、`gc --expire=<date>`/
   `gc.pruneExpire`、packed 不可达对象的年龄宽限；没有 expire 时 repack 的 dropped 上限就是
   reflog 长度（[120 §5 #15](120-p123-repack-compression.md)）。
4. **remote packed 支持**：`fetch`/`push`/`clone` 的对象枚举识别 `objects.pack`（v1/v2/v3），
   直接搬 v3 容器或解帧到对方 loose；packed 远端免 `unpack`；与 P122 refspec/tags 组合。
5. **dynamic Huffman 编码 + lazy match/level**：给写端补 dynamic 码长表构造（或嵌 miniz/puff 的
   对偶实现），预计再省 **10–15%**（§4.4 的 zlib -6 差距）；同时把链长/lazy/块切分做成
   `--level`/`--strategy` 或 `pack.compression` 配置。
6. **delta 对象**：先做 `REF_DELTA`/`OFS_DELTA` 只读侧（配合 #1），再做写侧 base 链与
   窗口/深度启发式；这是 git pack 压缩率的下一个大来源（远超 dynamic Huffman）。
7. **容器与命令面增强**：多 pack + `multi-pack-index`、`vcs count-objects -v`
   （loose/pack 数量与字节、dropped 累计）、`vcs fsck`（引用缺失/对象损坏）、`gc --auto` 阈值、
   `repack --quiet`/`--window`、VSPI fan-out/CRC、pack 流式写入（§5 #10）。
8. **测试固化**：把 v1/v2 fixture、v3 帧损坏矩阵（C±1/zlib 头/adler/截断/追加/version/P）、
   dynamic/fixed/stored 外部帧、真实 git loose 流、repack 幂等写成
   `CODE_VCS_PACK_TEST` guarded main 或 `ai/code-package/validation/` 脚本；
   `vcs_oracle.ps1` 加 `.code` 容器一致性检查（无 git 则 skipped）。
9. **严格化与审计**：距离上界补 32KiB 检查（§5 #7）；C 上界与实际编码器上界对齐；
   inflate 的 CPU bomb 压测；`.code/config` 的 `pack.*` 开关（只保留可控项）。
10. **对外文档**：把 v3 布局/verify 校验项补充到 `ai/kb/29-git-internals-kb.md` 的存储编码章节，
    并在 `ai/kb/25-code-database-kb.md` 的 vcs 能力表里标 P124 状态。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P124**（VSPK **v3** 真实 deflate/inflate：fixed Huffman 编码 + 贪心 LZ77 + stored 回落；stored/fixed/dynamic 全解码；49B 记录头 + C；v1/v2 只读兼容与重编码升级；**不实现 dynamic 编码、delta、git pack 互读、packed-refs、reflog expire、remote packed**） |
| 新增（文档） | `doc/code-database/121-p124-deflate.md`（本文，doc-worker48，task-119） |
| 新增（实现，写域外） | 无新文件（改 `code_vcs_pack.{h,cpp}`、`code_vcs_gc.{h,cpp}`（注释）、`code_vcs.{h,cpp}`（注释/help）；build 源 38 不变） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P124 v3 deflate/inflate`（条目 35 不变） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker48 实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=127 links=1893`（doc-worker48 实测，2026-12-01；Lead 集成后复查） |
| build（官方） | `<!-- LEAD: build/build_gen 0 error 0 warning，38 源 -->` |
| build（文档轮隔离） | **38 TU，exit=0，warnings=0，errors=0**（Zig clang 0.17.1，`-Wall -Wextra`，输出 `%TEMP%`，未覆盖共享 exe） |
| smoke | **584 不变**（未加断言；`<!-- LEAD: pass=584 fail=0 -->`） |
| 旧/新差分 | `<!-- LEAD: pack 行 bytes 变小；其余 vcs_* 行/oid/退出码差异=0；help 66 行、4 行文本 v2→v3 -->` |
| action_diff | `<!-- LEAD: 20/20/20 不变（不动动作表） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok（无 git 则 skipped） -->` |
| 压缩率（文档轮） | v2 容器 **2,240,199B** → v3 **1,008,839B**（**45.03%**，**2.22×**）；帧合计 **1,008,011B / 2,239,173B = 45.02%**；C++ vs zlib Z_FIXED **+4.48%**、vs zlib -6 **+14.84%**、vs git level-6 loose **+14.93%**（§4.4） |
| 文档轮自测 | **79/79 PASS**（隔离 exe：v3 读/repack/gc、v1/v2/v3 兼容、dynamic/fixed/stored 外部帧、真实 git loose 流、8 类损坏矩阵）；16/16 v3 帧 Python `zlib.decompress` 逐字节一致 |
| 实现快照 | `code_vcs_pack.cpp/h` **2,950/168**、`code_vcs_gc.cpp/h` **510/63**、`code_vcs.cpp/h` **1,339/261**；24 文件合计 **15,027 行**（P123 14,180，+847）；help **66 行**、业务分派 **30**（deflate-worker 落盘 2026-12-01 06:50–06:53，07:0x 只读复核；Lead 集成后以最终代码为准） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；Python 3.12.4 / zlib 1.3.1；git 2.45.2.windows.1；Zig clang 0.17.1 |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p124`（Lead 决定是否推送） |

---

## 附录 A：VSPK v1/v2/v3 字节布局速查（校验清单）

```text
objects.pack（v1，P121；P124 只读兼容）
  0       "VSPK"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B
  12      记录#0: 1B type | 32B oid | u64le P | P payload（verbatim）   (41+P)
  ...     记录#1..#N-1 首尾相接
  size-32 32B SHA-256(字节[0, size-32))    trailer
  恒等式  size == 12 + Σ(41+P_i) + 32

objects.pack（v2，P123；P124 只读兼容）
  0       "VSPK"                           4B magic
  4       u32le version=2                  4B
  12      记录#0: 1B type | 32B oid | u64le P | stored(P) 字节 stored 帧   (41+stored)
  ...
  恒等式  size == 12 + Σ(41+stored_i) + 32
  stored(P) = 6 + P + 5×blocks(P)，blocks(P)= P==0 ? 1 : ceil(P/65535)
  帧： 78 01 | (0x00/0x01 | LEN u16le | NLEN u16le | LEN bytes)… | adler32 4B 大端

objects.pack（v3，P124 写出）
  0       "VSPK"                           4B magic
  4       u32le version=3                  4B
  8       u32le count=N                    4B
  12      记录#0: 1B type | 32B oid | u64le P | u64le C | C 字节 zlib 流   (49+C)
  ...
  size-32 32B SHA-256(字节[0, size-32))    trailer
  恒等式  size == 12 + Σ(49+C_i) + 32
  C 合法上界： C ≤ 2P + 4096（读取端 sanity）

zlib 流（每对象一个；v3 帧）
  fixed（写出主路径）: 78 9C | 1bit BFINAL=1 | 2bit BTYPE=01 | fixed Huffman tokens | EOB | 补零 | adler32 4B 大端
  stored（写出回落）:  78 01 | (0x00/0x01 | LEN u16le | NLEN u16le | LEN bytes)… | adler32 4B 大端
  读取端接受任意合法 zlib：CM=8、CINFO≤7、FDICT=0、FCHECK 合法；BTYPE 00/01/10

objects.pack.idx（VSPI；v1/v2/v3 共用，version 仍 1）
  0       "VSPI"                           4B magic
  4       u32le version=1                  4B
  8       u32le count=N                    4B（== pack count）
  12      N × (32B oid | u64le offset)     40B/条，oid 原始 32 字节严格升序
  size    12 + 40*N                         无 trailer
  offset  = 记录 type 字节在 objects.pack 内的绝对偏移（v3 记录步长 = 49 + C）

校验顺序（verify --pack，P124）
  1. pack/idx 成对存在；magic；version ∈ {1,2,3}；count 上限
  2. idx 大小 == 12+40N；oid 严格升序；idx count == pack count；offset 范围
  3. offset 升序后记录布局连续（步长 v1 41+P / v2 41+stored(P) / v3 49+C）；末条结束 == size-32
  4. 逐记录 type∈1..4、oid 与 idx 一致、P ≤ 64 MiB
  5. v1: 重建 envelope，SHA-256 == oid
     v2: canonical stored 帧（78 01/块结构/LEN/NLEN/帧长/adler）→ envelope SHA-256 == oid
     v3: C ≤ 2P+4096 → inflate（头/块/BTYPE/码/距离/输出 ≤P/adler/帧长恰好 C/长度恰好 P）
         → envelope SHA-256 == oid
  6. pack 尾 trailer == SHA-256(pack[0, size-32))
```

## 附录 B：deflate/inflate 实现与错误文本速查

```text
写出（Ccode_vcs_pack 内部）
  fixed_lengths/fixed_codes  → RFC1951 3.2.6 码表（bit_reverse 后 LSB-first）
  lz_hash((b0*31+b1)*31+b2)  → head[32768]/prev[32768]，链长 ≤64，贪心
  deflate_encode             → 78 9C + BFINAL/BTYPE=01 + tokens + EOB + 补零 + adler32
  stored_encode              → 78 01 + canonical stored blocks + adler32（P123 保留）
  zlib_encode                → 二者取小（不可压缩对象回落到 stored）

读取（inflate）
  zlib 头校验：CM=8 / CINFO≤7 / (CMF<<8|FLG)%31==0 / FDICT=0
  块循环：BFINAL/BTYPE → 00 stored（LEN/NLEN/边界）/ 01 fixed / 10 dynamic（HLIT/HDIST/HCLEN
          + 码长码 16/17/18 + canonical 构表）/ 11 非法
  主循环：literal / 长度码 257..285 + 额外位 / distance 0..29 + 额外位 / 256 结束
          输出 ≤ P；distance ≥ 1 且 ≤ 已解出字节
  收尾：字节对齐 → 4B 大端 adler32 → 帧恰好结束（pos == size）→ 长度 == P → adler 一致

错误文本（v3；前缀 `vcs_error: corrupt pack:`，记录内包装 `record at <oid>: `）
  容器：unsupported pack version: N / compressed payload too large / object payload out of range /
        record offset out of range / object payload too large / object type invalid / object oid mismatch /
        record offset mismatch at: <oid> / record area size mismatch / object checksum mismatch /
        trailer checksum mismatch / index missing / index object count mismatch / index not sorted at: <oid>
  流：  invalid zlib compression method / invalid zlib window size / invalid zlib header check /
        invalid zlib preset dictionary / truncated deflate stream / invalid deflate block type /
        truncated deflate stored block / invalid deflate stored block length /
        truncated deflate stored block data / deflate output too large / invalid deflate huffman code /
        invalid deflate length code / invalid deflate distance code / deflate distance too far back /
        invalid deflate block header / invalid deflate code length code / invalid deflate code lengths /
        invalid deflate literal code / invalid deflate distance code / truncated zlib adler32 /
        zlib stream size mismatch / zlib payload length mismatch / zlib adler32 mismatch
        （细节文本不逐字冻结，见 §2.8）
```

## 附录 C：Python zlib / git 对拍脚本骨架

```python
# 1) 写出端校验：每个 v3 帧都能被标准 zlib 解开
data = open("objects.pack", "rb").read()
assert data[:4] == b"VSPK" and int.from_bytes(data[4:8], "little") == 3
pos = 12
for _ in range(int.from_bytes(data[8:12], "little")):
    oid = data[pos+1:pos+33]; P = int.from_bytes(data[pos+33:pos+41], "little")
    C = int.from_bytes(data[pos+41:pos+49], "little")
    payload = zlib.decompress(data[pos+49:pos+49+C])
    assert len(payload) == P
    # oid == sha256("<type> <P>\0" + payload)；type 由 data[pos] 映射
    pos += 49 + C
assert pos == len(data) - 32
assert hashlib.sha256(data[:-32]).digest() == data[-32:]

# 2) 读取端校验：把 Python zlib 产出的帧手工封成 v3 容器，跑
#    code_cli.exe vcs verify --pack / cat-file -p / unpack --prune
frame = zlib.compress(payload, 9)                  # dynamic Huffman
# frame = zlib.compress(payload, 6)                # dynamic（默认）
# co = zlib.compressobj(9, zlib.DEFLATED, 15, 8, zlib.Z_FIXED); frame = co.compress(payload)+co.flush()
# frame = stored_frame(payload)                    # 78 01 + canonical stored blocks
# 记录 = type | oid(32) | u64le(P) | u64le(len(frame)) | frame；文件尾 = sha256(前面全部)

# 3) git 参考：git loose 对象就是 zlib 流（默认 looseCompression=1，对拍显式 6）
#    git -C tmp -c core.looseCompression=6 hash-object -w file
#    stream = open(".git/objects/xx/yyyy", "rb").read()
#    assert zlib.decompress(stream) == b"blob %d\0" % len(content) + content
#    BTYPE = (stream[2] >> 1) & 3     # 2=dynamic（git 的常态）
```
