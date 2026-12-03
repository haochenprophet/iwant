# 29 Git 内部实现知识库 —— `Ccode_vcs` 可执行规格

> **角色**：把四份 git 研究（[01-internals.md](git-research/01-internals.md)、[02-source.md](git-research/02-source.md)、
> [03-commands.md](git-research/03-commands.md)、[04-minimal-impl.md](git-research/04-minimal-impl.md)）与
> [103-p106-git-vcs-map.md](../../doc/code-database/103-p106-git-vcs-map.md)、`src/code/code_vcs.{h,cpp}`（R1，1221 行）
> 提炼成**实现轮可直接照抄**的知识库；不复述原文，只保留字节布局、链路、决策、验收。
>
> **读者**：R2+ 实现者（索引/对象）、Lead（排期/对拍）、测试作者（oracle 脚本）。
>
> **证据等级**：`[规范]`=git 官方 format/man 文档；`[源码]`=git.git 源码；`[实测]`=本机
> `git 2.45.2.windows.1`（04 §5）；`[推导]`=从 R1 源码/文档推得，未单独实测；`[需实测]`=实现前必须验证（§6）。
>
> **版本口径**：git 格式文档为 master（文档内标 2.56.GIT 快照），本机 oracle 为 2.45.2；
> 03 是 **52 条语义矩阵**（porcelain 37 + plumbing 15），103 校正轮（§9.2）已与之对齐为
> **52 条一一映射**（旧稿 76 条仅保留在 103 §2.6 作扩展观察项）；两套的 P0 都是同 8 条命令，
> 03 给出 **129 条 P0 断言**（`P0.<命令序>.<序号>`，计数：init 12 / hash-object 14 / cat-file 14 /
> rev-parse 17 / status 18 / add 15 / commit 20 / log 19）。
>
> **与 103 校正轮的一致性**：103 §4.2 已废弃文本 tree、改为 git 二进制格式（§9.3.1/§9.3.3），
> 本文与之一致；唯一实现建议是 **AST 快照默认走 sidecar、不写 commit 头**——103 允许显式
> `--ast`，但该行参与 oid、会破坏 git 对拍（见 §3.8/§4.2）。
>
> **只新增**：本文仅新增本文件；不改其他文件，不执行 git 操作。

---

## 0. 一页速览：15 条必须遵守的语义硬结论

| # | 硬结论（不满足就别宣称兼容 git 语义） | 证据 | 落地 |
| --- | --- | --- | --- |
| 1 | **对象 ID = H(`<type> SP <size> NUL <payload>`)**，`type` 小写四选一，`size` 是 payload 字节数的**无前导零十进制 ASCII**，NUL 是 1 个 0x00 字节；哈希对象是**未压缩**字节；空 blob 头是 `"blob 0\0"` | 01 §1.1[规范]；04 §4.7[实测] | `build_envelope()` 先拼头再哈希，见 §1.1 |
| 2 | loose 对象文件 = **RFC1950 zlib 流**（不是 gzip、不是裸 deflate）压缩 `header + payload`；路径 `objects/<oid[0:2]>/<oid[2:]>`，文件名即 oid；SHA-1 时 38 hex、SHA-256 时 62 hex | 01 §1.3[规范][实测]；04 §5 #4/#16 | `.code` 用 raw 存储，`--git-layout` 用 stored-zlib，见 §4.4 |
| 3 | tree 条目字节 = `<八进制 mode 无前导 0> SP <单层文件名> NUL <raw_oid>`；目录 mode 写 **`40000`（5 字符）**，`cat-file -p` 才补成 `040000`；条目间无分隔符、末尾无换行 | 01 §2.2[源码]；04 §5 #12[实测] | `Ccode_vcs_tree::serialize()`，见 §1.3 |
| 4 | tree 排序 = `base_name_compare`：前缀 memcmp 后，短名的下一字符按"目录虚拟补 `/`、文件补 `\0`"比较；`foo.txt`(文件) 排在目录 `foo/` 之前。**不能**用 `std::sort` 默认 `std::string` 比较 | 01 §2.2[源码][需实测]；04 §5 #13[实测] | 独立 `vcs_tree_less()`，见 §1.10 |
| 5 | index 条目排序 = **整条路径字节 memcmp（无 `/` 虚拟规则、无大小写折叠）**，同名再按 stage 升序；与 tree 排序是**两套**比较器 | 01 §4.2[规范]；04 §3.5 | 独立 `vcs_index_less()`，见 §1.10 |
| 6 | commit payload = `tree` 1 行、`parent` 0..N 行、`author`、`committer`、可选 `encoding`/`gpgsig`/`mergetag`，**一个空行**，然后 message；多行头部从第 2 行起每行以 1 个 SP 续行；ident = `name SP <email> SP 秒级时间戳 SP ±HHMM` | 01 §2.3[规范]；02 §9.1 #4[源码] | `build_commit()`/`parse_commit()`，见 §1.4 |
| 7 | tag payload = `object`/`type`/`tag`/`tagger` 四行 + 空行 + message；PGP 签名是**追加在 message 之后**的 in-body armor，不是头部字段（与 commit 的 `gpgsig` 不同） | 01 §2.4–2.5[规范] | `build_tag()`，见 §1.5 |
| 8 | index 文件 = `DIRC` + u32be version + u32be count + 已排序条目 + 可选扩展 + 尾部 hash；v2 固定部分 SHA-1 **62 字节**/SHA-256 **74 字节**，路径 NUL 结尾并把**条目总长**补齐到 8 字节倍数；flags 含 stage 位（v2 extended 位必须 0） | 01 §4[规范]；04 §3.5[实测] | `index_save_v2()`，见 §1.6 |
| 9 | refs：loose 文件内容 = `<hex oid> LF`；`HEAD` = 符号引用 `ref: refs/heads/<name>\n`；`packed-refs` 只作 loose 缺失时回退；**loose 优先**；symref 解引用要设深度上限（5–10） | 01 §5[规范]；04 §3.6 | `refs_resolve()/refs_update()`，见 §1.7 |
| 10 | 写 ref 必须 **CAS + 锁文件 + rename**：`.lock` 以 `O_CREAT/O_EXCL` 独占创建 → 校验 old oid → 写新值 → fsync → 追加 reflog → rename 发布；**对象先写、ref 最后更新**（崩溃最坏留不可达对象，不会 ref 指向不存在对象） | 01 §5.5[规范]；04 §3.6[实测] | 原子写，见 §4.6 |
| 11 | reflog 行 = `<old-hex> SP <new-hex> SP <committer-ident> [TAB <message>] LF`；存 `logs/HEAD` 与 `logs/refs/heads/<name>`；append-only，用于 `log -g` 与恢复 | 01 §5.4[规范] | `reflog_append()`，见 §1.8 |
| 12 | 三区模型是全部 porcelain 的骨架：**工作区 / index（暂存）/ HEAD 指向的 tree（版本）**。`add`=工作区→index；`commit`=index→tree→commit→ref；`status`=三区两两比较；`reset --soft/--mixed/--hard` 分别只动 HEAD / HEAD+index / HEAD+index+工作区；`checkout/merge` 额外写工作区 | 02 D1/D3/D10/D11；03 §1.4；103 §3.8 | `cmd_*` 各司其职，见 §2 |
| 13 | 退出码模型（git 源码级）：`0`=成功（含"无事可做"，如 re-init、status 有变更、log 空结果）；`1`=预期负结果/普通失败（`cat-file -e` 缺失、`commit` 无内容、diff 有差异且给 `--exit-code`）；`128`=fatal（非仓库、未知修订、对象缺失）；`129`=usage（未知选项/参数错）；git **没有**全局错误码枚举，`>128` 的其余值是信号 | 03 §1.2[源码][实测]；04 §4.5 | 内部 `-1/0/1` → CLI 映射，见 §4.8 |
| 14 | SHA-256 与 SHA-1 的**对象逻辑格式不变**，只是 `rawsz` 20→32、hex 40→64；但 tree/commit/tag 因内嵌 oid 变长而**内容与 ID 都变**，只有 blob 内容相同；读仓库第一步必须读 `core.repositoryformatversion` + `extensions.objectFormat`，未知扩展要拒绝而不是猜 | 01 §3[规范]；04 §3.3[实测] | `VCS_OID_LEN/VCS_OID_HEX` 常量，见 §4.3 |
| 15 | P0 闭环**不需要 pack**：只 loose 对象即可支持 `init/hash-object/add/commit/log/status/cat-file/rev-parse`；读 packed 仓库（clone 下来的默认形态）才需要 `.idx v2` + delta，属 P2。遇到 packed-only 对象要报"可能是 packed，先 `git unpack-objects`"，不要静默失败 | 01 §6；04 §3.4；103 §5 | `read_object()` 先 loose，见 §4.4/§3.5 |

**三条不可违背的不变量**（写代码前抄到注释里）：

1. **对象先落盘，ref 后更新**；任何失败只留下不可达对象，不允许出现"ref 指向不存在对象"。
2. **payload 字节决定 OID**：先定字节格式（§1），再谈存储/压缩/布局；压缩层与布局不许污染哈希输入。
3. **空 tree/空 blob 的 OID 用当前哈希算法现算**，不写死 `4b825dc6…`/`e69de29b…`（不同哈希长度不同；03 P1 的空树常量只在 SHA-1 下成立）。

---

## 1. 数据结构与字节布局（可直接翻译为 C++）

### 1.1 Oid 与对象信封

```cpp
// 宽度由仓库哈希算法决定，禁止裸写 20/40。
enum VcsHashAlgo { VCS_HASH_SHA1 = 1, VCS_HASH_SHA256 = 2 };
struct VcsOid
{
    unsigned char raw[32];      // 只用前 rawsz 字节
    unsigned char algo;         // VCS_HASH_*
    size_t rawsz() const;       // 20 / 32
    size_t hexsz() const;       // 40 / 64
    bool from_hex(const std::string &hex);   // 严格小写；长度必须 == hexsz()
    std::string to_hex() const;
};

// 对象信封（哈希输入）：
//   type + " " + decimal(payload.size()) + "\0" + payload
// 约束：type ∈ {blob,tree,commit,tag}；size 无前导零、无符号；payload 任意字节。
int vcs_envelope(const std::string &type,
                 const std::vector<unsigned char> &payload,
                 std::vector<unsigned char> &raw);   // raw = header + payload
int vcs_object_id(const std::string &type,
                  const std::vector<unsigned char> &payload,
                  VcsOid &oid);                      // H(raw)
```

- 哈希输入**不含** zlib 压缩结果；压缩只是 loose 存储编码。
- `size` 用 `uint64`/`size_t` 格式化（`snprintf("%llu")`），大对象不得截断到 32 位。
- 解析信封：定位第一个 0x00（**限前 64 字节**，R1 `CODE_VCS_MAX_HEADER` 即此值），
  按第一个 SP 切 type/size；`strtoull` + `endptr` 校验；`payload_size == file_size - header_len`，
  不一致即损坏（R1 `code_vcs_parse_header`，`src/code/code_vcs.cpp:396-424`）。
- 读 loose 时可选校验：`H(raw) == 路径中的 oid`，防错位/篡改。

### 1.2 blob

```text
payload := 任意字节串（可为空，仓库内不做换行转换）
```

- blob 不含文件名/权限/路径（这些在 tree）；空 blob payload 长度 0。
- 固定向量（04 §4.7[实测]，可直接当单测常量）：

| 内容 | SHA-1 | SHA-256 |
| --- | --- | --- |
| `""` | `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391` | `473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813` |
| `"hello\n"` | `ce013625030ba8dba906f756967f9e9ca394464a` | `2cf8d83d9ee29543b34a87727421fdecb7e3f3a183d337639025de576db9ebb4` |
| `"what is up, doc?"` | `bd9dbf5aae1a3862dd1526723246b20206e5fc37` | —（需实测） |

### 1.3 tree（字节格式 + 排序）

```text
payload := entry*
entry   := mode SP name NUL raw_oid          // 无长度前缀、无分隔符、无末尾换行
mode    := 八进制 ASCII，无前导 0：40000(tree) / 100644 / 100755 / 120000(symlink) / 160000(gitlink)
name    := 单层路径分量，非空，不含 0x00、不含 '/'
raw_oid := rawsz 字节（SHA-1 20 / SHA-256 32），不是 hex
```

| 关注点 | 正确做法 | 常见错误 |
| --- | --- | --- |
| 目录 mode | 原始字节写 `40000` | 写 `040000`（多 1 字节 → 整棵树上 ID 全错） |
| 条目排序 | `base_name_compare`（目录虚拟 `/`） | `std::string` 默认升序（`foo/` 与 `foo.txt` 次序反） |
| oid 字段 | 原始 hash 字节 | 写 40/64 个 hex 字符 |
| 名字 | 单层、不含 `/` | 写递归全路径 |

```cpp
// 排序比较器（照抄 01 §2.2 的 base_name_compare 语义）
bool vcs_tree_less(const std::string &n1, uint32_t mode1,
                   const std::string &n2, uint32_t mode2)
{
    size_t n = std::min(n1.size(), n2.size());
    int c = memcmp(n1.data(), n2.data(), n);   // unsigned char 语义
    if (c != 0) return c < 0;
    unsigned char c1 = (n1.size() > n) ? (unsigned char)n1[n] : 0;
    unsigned char c2 = (n2.size() > n) ? (unsigned char)n2[n] : 0;
    if (c1 == 0 && S_ISDIR(mode1)) c1 = '/';   // 目录名虚拟补 '/'
    if (c2 == 0 && S_ISDIR(mode2)) c2 = '/';
    return c1 < c2;
}
```

**解析伪代码**（长度驱动，绝不假设 NUL 结尾字符串）：

```text
parse_tree(payload):
  pos = 0; entries = []
  while pos < payload.size:
    sp  = find_byte(payload, pos, ' ')            // 缺失 → 损坏
    nul = find_byte(payload, sp+1, 0)             // 缺失 → 损坏
    mode = parse_octal_no_leading_zero(payload[pos..sp))
    name = payload[sp+1..nul)                     // 校验非空、无 '/'
    oid  = payload[nul+1 .. nul+1+rawsz)          // 越界 → 损坏
    pos  = nul + 1 + rawsz
    entries.push({mode, name, oid})
  // 严格模式：校验 entries 按 vcs_tree_less 单调递增、mode ∈ 上表、名字互不相同
```

**写 tree**：收集 `(mode,name,oid)` → 按 `vcs_tree_less` 排序 → 逐条拼接
`%o SP name NUL raw_oid` → 以 `type="tree"` 走对象写入 → 得到 tree oid。
同一内容重复写必须得到同一 oid（内容寻址，已存在直接返回）。

### 1.4 commit

```text
payload := tree_line parent_line* author_line committer_line
           optional_header* "\n" message
// 即：所有头部行各自以 LF 结束，最后再补一个 LF（空行）分隔 message
header  := tree <hex-oid> LF
           parent <hex-oid> LF            // 0..N 行；0 个=root；顺序参与哈希，第 1 个=主线父
           author <ident> LF
           committer <ident> LF
           [encoding <charset> LF]        // 仅非 UTF-8 消息时
           [gpgsig <armor 首行> LF        // 后续行以一个 SP 前缀续行
            ...]
           [mergetag <...> LF ...]        // 多行头部同理
ident   := <name> SP '<' <email> '>' SP <unix-seconds> SP <±HHMM>
```

```text
build_commit(tree, parents[], author, committer, message):
  s  = "tree " + tree.hex + "\n"
  for p in parents: s += "parent " + p.hex + "\n"
  s += "author "    + ident(author)    + "\n"
  s += "committer " + ident(committer) + "\n"
  s += "\n" + message          // message 原样字节；空消息则只有一个 "\n"
  return object_id("commit", s)
```

- 时间戳是**秒级 Unix 时间**（可为历史负值），时区 `+0800` 形式（不是 `+08:00`）；
  author/committer 可不同。
- **解析不依赖键顺序**：逐行 `key SP value`；行首 SP = 上一 header 的续行（重组时去掉 1 个 SP，
  写回必须逐字节复原，签名验证依赖这一点）；遇到空行结束头部，其后全是 message。
- `author`/`committer` 的 name 可含 `<`/`>`：从**最后一个** `<` 前取 name、从最后一个 `>` 后取
  邮箱与时间；精确边界 `[需实测]`（01 §2.3）。
- message 绝不按 C 字符串处理（长度驱动；不得假设结尾 LF）。

### 1.5 tag（注解 tag）

```text
payload := object <hex-oid> LF
           type <commit|tree|blob|tag> LF
           tag <tag-name> LF
           tagger <ident> LF
           LF
           <message 原始字节>
           [-----BEGIN PGP SIGNATURE----- ... -----END PGP SIGNATURE-----]
```

- 签名追加在 message 末尾（in-body），不是头部字段；轻量 tag **不是对象**，只是
  `refs/tags/<name>` 文件。
- `tagger` 极老对象可能缺失：解析容错，但写新对象必须写。
- tag 签名 payload 的"末尾 LF 处理"未形式化（01 §2.5 `[需实测]`）；R4 只做格式校验，
  GPG 验证占位，不做密码学承诺。

### 1.6 index v2（最小可接受布局）

```text
index := "DIRC" u32be version(2) u32be entry_count
         entry[entry_count]            // 已排序
         extension*                    // 可 0 个
         trailer                       // H(前面全部字节)：SHA-1 20B / SHA-256 32B
```

| # | v2 条目字段 | 字节 | 最小实现取值 |
| --- | --- | --- | --- |
| 1–4 | ctime sec / nsec、mtime sec / nsec | 4×4 | 全 0（04 §3.5 实测 git 接受） |
| 5–8 | dev、ino、uid、gid | 4×4 | 全 0 |
| 9 | mode | 4 | **必须合法**：`100644`=0x81A4、`100755`=0x81ED、`120000`=0xA000、`160000`=0xE000 |
| 10 | file size（on-disk，截断 u32） | 4 | 可 0 |
| 11 | oid | rawsz | 20/32 字节 |
| 12 | flags（u16） | 2 | bit15 assume-valid；bit14 extended（v2 必须 0）；bit13–12 stage；bit11–0 name_len（≥0xFFF 写 0xFFF） |
| 13 | path + NUL + 填充 | 变长 | 条目总长 `round_up(fixed + path_len + 1, 8)`，NUL 计入填充 |

- `fixed` = SHA-1 62 / SHA-256 74（10×4 + rawsz + 2）。
- **mode 写 0 会让 git `status` 直接 BUG**（`unsupported ce_mode: 0`，exit 3），这是实测反例；
  stat 全零则是可接受的简化（04 §3.5）。
- 扩展段：`4 字节签名 + u32be size + data`；**首字节 `A-Z` 可跳过，小写必须理解否则拒绝**。
  R2 全不写扩展（git 会当作无 cache-tree 重算）。
- 读 index 必须：校验 `DIRC`/version ∈ {2,3,4}/count；逐条读固定头、path、padding；
  `flags.name_len != 0xFFF` 时必须等于 path 长度；`flags.extended=1` 在 v2 即损坏；
  最后校验 trailer hash；任何越界都报损坏而不是 `memcpy` 越界。
- 写 index 必须：先按 `vcs_index_less` 排序 → 逐条写 → 写 trailer → `.code/index.lock`
  （或 `.git/index.lock`）独占创建 → fsync → rename。**不要**原地覆盖 index。

### 1.7 refs、HEAD、packed-refs

```text
<repo>/.code/HEAD                  "ref: refs/heads/master\n"   （符号引用）
<repo>/.code/refs/heads/<name>     "<hex-oid>\n"
<repo>/.code/refs/tags/<name>      "<hex-oid>\n"（轻量 tag）
<repo>/.code/packed-refs           （推迟；仅 loose 缺失时回退；loose 优先）
```

packed-refs 行格式（推迟支持）：

```text
# pack-refs with: peeled fully-peeled sorted
<hex-oid> SP <refname> LF
^<peeled-hex-oid> LF          // 紧跟上一行，注解 tag 解引用结果
```

解析顺序（必须按此顺序，否则会读到旧值）：

```text
resolve(name):                       // "HEAD" 或 "refs/heads/master"
  depth = 0
  loop:
    f = gitdir + "/" + name
    if exists(f):
      s = trim(read(f))
      if s starts with "ref: ":
         name = trim(s[5:]); if (++depth > 10) error "symref loop"
         continue
      if is_hex_oid(s): return oid(s)
      error "corrupt ref"
    if packed_refs hit(name): return packed_oid
    return NotFound
```

约束：

- refname 白名单：`refs/heads/`、`refs/tags/`、`refs/remotes/`（只读）、`refs/notes/`（P3）、
  `refs/replace/`（P3）；拒绝 `..`、`~`、`^`、`:`、`?`、`*`、`[`、`\`、控制字符、
  空段、结尾 `/`、结尾 `.lock`、以 `.` 开头的段（04 §3.6 子集，对齐 libgit2 语义）。
- `HEAD` 可能指向尚不存在的分支（unborn，合法）；此时 `commit` 创建 root commit，
  `rev-parse HEAD` 必须失败而不是猜 oid（03 P0.4.15）。
- 检测到 `extensions.refStorage = reftable` 的仓库：**明确拒绝**（git 要求不认识扩展不得继续），
  不要按 files 布局硬读。
- 更新当前分支时，目标是 HEAD 解引用后的 branch ref（`update-ref HEAD <new>` 默认 deref）；
  detached HEAD 只写 `HEAD` 本身。

### 1.8 reflog

```text
logs/HEAD                        HEAD 的变更记录（提交/切分支）
logs/refs/heads/<name>           分支 ref 自己的变更记录
每行 := <old-hex> SP <new-hex> SP <committer-ident> [TAB <message>] LF
```

- append-only；追加用 `O_APPEND`/`ab`，不要"读-改-写"。
- 写入条件（git）：`core.logAllRefUpdates=true` 且 ref 是 HEAD 或位于 heads/remotes/notes 下，
  或 `$GIT_DIR/logs/<ref>` 已存在。
- R1 可先不写 reflog；R2 起 ref 更新同轮补上。如果引入 `--git-layout`，reflog 路径/格式必须与
  git 一致，否则 git 会读到坏日志。
- message 含 `\n`/`\t` 时的折叠规则 `[需实测]`（01 M11）；写前自行把控制字符替换为空格更稳。

### 1.9 存储编码：raw vs stored-zlib

| 布局 | 对象文件内容 | git 能否读 | 读 git 生成对象 | 用途 |
| --- | --- | --- | --- | --- |
| `.code`（默认） | 信封 `header + payload` 原样 | 否 | 不要求 | R1 现状，调试最省 |
| `.git` + `--git-layout` | zlib 流（stored block） | **是**（04 §5 #15[实测]） | 只支持 stored；dynamic 需 inflate | 与系统 git 互读/对拍 |

**stored-zlib 写出算法**（约 40–60 行，04 §3.2 已实测可行）：

```text
write_stored_zlib(payload):
  out = {0x78, 0x01}                       // CFM=8, FLEVEL=0；0x7801 % 31 == 0
  pos = 0
  do:
    n     = min(65535, payload.size - pos)
    final = (pos + n == payload.size)
    out.push(final ? 0x01 : 0x00)          // BFINAL/BTYPE=00 字节对齐
    out.push(n & 0xff, n >> 8)             // LEN little-endian
    nl = (~n) & 0xffff
    out.push(nl & 0xff, nl >> 8)           // NLEN little-endian
    out.append(payload[pos .. pos+n))
    pos += n
  while (pos < payload.size)
  out.append(adler32(payload) big-endian)  // a=1,b=0; a+=b; b+=a mod 65521; (b<<16)|a
```

- 读取自己的 stored 对象：校验 zlib 头合法（CM=8、`(CMF*256+FLG) % 31 == 0`，不限于 `78 01`）、
  `BTYPE==00`、LEN/NLEN 互补、adler32，且流恰好结束；`BTYPE==01/10`（fixed/dynamic）→ 明确报
  `vcs_error: compressed object unsupported (need inflate)`，提示可先 `git cat-file` / 后续嵌 `puff.c`。
- 写 git 兼容对象前先算 oid（对**未压缩**信封），压缩只发生在落盘前。

### 1.10 两套排序比较器（必须分开实现、分开单测）

```cpp
// index：整串路径 memcmp；相等再比 stage（0 普通，1/2/3 冲突）
bool vcs_index_less(const std::string &p1, int stage1,
                    const std::string &p2, int stage2)
{
    int c = memcmp(p1.data(), p2.data(), std::min(p1.size(), p2.size()));
    if (c != 0) return c < 0;
    if (p1.size() != p2.size()) return p1.size() < p2.size();
    return stage1 < stage2;
}
// tree：base_name_compare（见 §1.3）
bool vcs_tree_less(const std::string &n1, uint32_t m1,
                   const std::string &n2, uint32_t m2);
```

单测用例（直接照抄 01 §2.2 的推论）：

| 输入 | tree 顺序 | index 顺序 |
| --- | --- | --- |
| `foo`(blob) vs `foo.txt`(blob) | `foo` 前（`\0` < `.`） | `foo` 前 |
| `foo`(tree) vs `foo.txt`(blob) | `foo.txt` 前（`.` < `/`） | `foo` 前（前缀短者先） |
| `Z` vs `a` | `Z` 前（ASCII 0x5a < 0x61） | 同 |
| 同 path stage 1/2/3 | 不适用 | stage 升序、连续 |

### 1.11 最小 C++ 类型草图（放在 `code_vcs.h` 内部或后续拆文件）

```cpp
struct VcsObject
{
    VcsOid id;
    unsigned char type;                    // 1=commit 2=tree 3=blob 4=tag
    std::vector<unsigned char> payload;    // 不含信封
};

struct VcsIndexEntry
{
    std::string path;                      // 仓库相对，'/' 分隔，无前导 '/'
    uint32_t mode;                         // 0x81A4 / 0x81ED / 0xA000 / 0xE000
    VcsOid oid;
    uint16_t flags;                        // stage/name_len/assume-valid
    uint32_t mtime_sec;                    // 可 0
};

struct VcsIndex
{
    std::vector<VcsIndexEntry> entries;    // 已按 vcs_index_less 排序
    // reader/writer 都只通过 index_load/index_save 访问，不暴露字节布局
};
```

---

## 2. 数据流：12 条子命令链路（引 02 的 D 编号）

> 说明：02 §8 给出 15 条关键数据流，其中 **D1/D3/D4/D5/D6/D7 为 P0 主干**，D8–D15 为后续轮次。
> 02 未给 `init/status/diff/branch/tag/remote` 单独 D 编号；这些命令由 D1/D3/D8/D9/D10/D13
> 组合而成，表中标"复合"并注明依据。每条链路统一记忆：**入口 → 语义处理 → 落盘产物**。

| 子命令 | 链路（git 源码 → 落盘） | 02 D | 我们落点（103 §5 轮次） | 产物/验收 |
| --- | --- | --- | --- | --- |
| `init` | 建 `.git/{objects,refs/heads,refs/tags}` + `HEAD` + `config`；**git 不建 index**（我们 R1 建空 index，属偏离，见 §3.7 #3） | 02 无 D（03 §3.1） | R1 已有 `cmd_init`（`code_vcs.cpp:582-632`） | 全 0 exit；`rev-parse --abbrev-ref HEAD`=master；P0.1.4/P0.1.8 |
| `add` | `add_files_to_cache → run_diff_files → update_callback → add_to_index → index_fd/index_mem → odb_write_object(blob) → add_index_entry → write_locked_index` | **D1（主干）** | R2 `cmd_add` + index 写；复用 `hash_file_blob` | blob 进对象库 + index 更新；P0.6.1/P0.6.2 |
| `commit` | `prepare_index → refresh_index + cache_tree_update（写 tree）→ write_locked_index → prepare_to_commit → commit_tree_extended → write_commit_tree → odb_write_object(commit) → update_head_with_reflog → ref_transaction（HEAD.lock + reflog + rename）` | **D3（主干）** | R2 `cmd_commit`；tree 构造走 D4 语义 | tree(s)+commit+`refs/heads/x`+`logs/HEAD`；P0.7.1/P0.7.13 |
| `log` | `setup_revisions → prepare_revision_walk（uninteresting 传播/limit/topo 排序）→ get_revision 循环 → show_log` | **D13** | R2 `cmd_log`：父链 DFS + 日期/拓扑排序 | stdout，无对象写入；P0.8.1/P0.8.4 |
| `status` | 复合：HEAD tree ↔ index（`diff-index`/`refresh_index`）+ index ↔ 工作区（`run_diff_files`）+ 未跟踪扫描（`dir.c`）；输出 XY | 复合 D1+D3（03 §3.5） | R1 已有 index↔工作区（`cmd_status`，`code_vcs.cpp:1174-1206`）；R2 写 index（staged）；R3 补三态/删除 | `A/M/D/??`；有变更仍 exit 0；P0.5.10–P0.5.13 |
| `diff` | `diff_{files,index,tree} → diffcore 十阶段（break/rename/queue）→ 输出；--exit-code 有差异=1` | 02 §7.3（无 D 号） | R3 文本 diff 复用 `Cfile::different`；AST diff 用 `Ccode_tree` JSON | stdout；`--exit-code` 有差异=1；P1 |
| `branch` | 创建/移动 = 更新 `refs/heads/<name>`；列表 = 遍历 refs + 当前分支标记；删除 = 删 ref + reflog | **D8**（+D9 读 HEAD） | R4 `cmd_branch`；`refs_update` 语义 | `refs/heads/*`；P1 |
| `tag` | 轻量 tag = 直接写 `refs/tags/<name>`；注解 tag = 先 `odb_write_object(tag)` 再写 ref | **D5**（对象原语）+**D8**（ref） | R4 `cmd_tag/mktag`；GPG 只做格式校验 | `refs/tags/*` + tag 对象；P1 |
| `checkout` | `switch_branches → merge_working_tree → reset_tree/unpack_trees → cache_tree_update → write_locked_index → refs_update_ref/symref(HEAD)`；文件写入 `checkout_entry → write_entry` | **D10（主干）** | R4 `cmd_checkout/read-tree` | 工作区 + index + HEAD；P1 |
| `merge` | `try_merge_strategy → unpack_trees（清脏树）→ merge_ort_recursive（collect/renames/process_entries）→ merge_switch_to_result（写 index/工作区）→ commit_tree + update ref` | **D12** | R5 `cmd_merge`：三方逐路径 + `ll_merge` + stage 1/2/3 | 冲突时 index stage>0、工作区冲突标记、exit 1；P2 |
| `reset` | `reset_index → unpack_trees（HARD/MIXED 更新 index；MIXED 不碰工作区）→ prime_cache_tree → write_locked_index；非 soft 时 reset_refs（ORIG_HEAD/HEAD）；SOFT 只移 HEAD` | **D11** | R4 `cmd_reset` | 三档矩阵：soft 只 HEAD、mixed 清 index、hard 清工作区；P1 |
| `remote`/`push`/`pull`/`fetch`/`clone` | 02 明确推迟（§9.2）：本地路径协议 = 读远端 refs → 可达性游走 → 复制 loose 对象 → 更新本地 `refs/remotes/*` + `FETCH_HEAD`；push 先判 fast-forward 再写远端 ref（"对象先、ref 后"同 D3） | 02 无 D（§9.2）[推导] | R6；不做网络协议，只做同机目录 | 两仓 objects/refs 一致；P3 |

### 2.1 三区（工作区 / index / HEAD tree）变化矩阵

| 操作 | 工作区 | index | HEAD/ref | 退出码语义 |
| --- | --- | --- | --- | --- |
| `add <path>` | 不变 | 写 blob oid + mode（stage 0） | 不变 | 0；pathspec 不匹配=128（03 §2.1） |
| `commit` | 不变 | 不变（可 refresh stat） | tree 来自 index，commit 后 branch 前移 | 0；无变化/空消息=1；未解冲突拒绝 |
| `status` | 只读 | 只读 | 只读 | 0（有变更也是 0） |
| `diff` | 只读 | 只读 | 只读 | 无 `--exit-code` 恒 0；有差异且指定时 1 |
| `reset --soft` | 不变 | 不变 | HEAD 移到目标 commit | 0/1 |
| `reset --mixed` | 不变 | 重置为目标 tree | HEAD 移 | 0/1 |
| `reset --hard` | 覆盖为目标 tree | 重置 | HEAD 移 | 0/1；脏文件丢失（风险提示） |
| `checkout <rev>` | 覆盖 | 重置 | 切 HEAD（branch）或 detached | 0/1；未跟踪挡路拒绝 |
| `merge <rev>` | 冲突时写 `<<<<<<<` | 冲突 stage 1/2/3 | 无冲突才前移 | 0 成功 / 1 冲突 |
| `stash`（P2） | 清理后恢复 | `refs/stash` 提交保存 | 不变 | 0/1 |

### 2.2 每条链路的实现纪律

1. **先写对象，再写 index/tree，最后动 ref**（D3 的真实顺序；04 §3.6 明确"对象先于 ref"）。
2. 任何"读-改-写"文件（index、ref、HEAD）都必须走锁文件；不允许 `fopen(path,"wb")` 直接覆盖。
3. `status` 不写任何文件（R1 现状 OK；若实现 refresh stat 缓存，只允许在显式 `refresh` 时写）。
4. 所有子命令的错误信息统一 `vcs_error: ...` 到 stderr；stdout 只放机器可读结果（`vcs_*=`）。
5. 二进制内容（`cat-file -p` 的 payload）只走 `fwrite` + Windows `_setmode(_O_BINARY)`；
   R1 已在 `code_vcs.cpp:956-977` 处理。

---

## 3. 与 iwant code 包的映射（依据 103）

### 3.1 现状快照（R1，`src/code/code_vcs.{h,cpp}`）

| 项 | 现状 | 证据 |
| --- | --- | --- |
| 类 | `Ccode_vcs : public Object`，字段 `cwd/repo_root/repo_dir`，6 个子命令 `init/hash-object/cat-file/rev-parse/status/help` | `code_vcs.h:24-60`；`code_vcs.cpp:501-535` |
| 布局 | `<repo>/.code/{objects,refs/heads,HEAD,index}` | `code_vcs.h:11-16`；`code_vcs.cpp:582-632` |
| 对象 | 仅 blob；明文信封 `<type> <size>\0payload`；SHA-256 64 hex；`objects/<2>/<62>` | `code_vcs.h:17-22`；`code_vcs.cpp:684-699/771-823` |
| 哈希 | `CfileHash::sha256_hex`，**每次先写临时文件到 %TEMP% 再对文件哈希** | `code_vcs.cpp:701-757`；`src/file/fileHash.h:16` |
| index | 文本行 `<sha256> <path>`，只读；无 mode/stage/stat；无锁 | `code_vcs.cpp:1056-1101` |
| refs | 只读解析；无写、无锁、无 reflog、无 packed-refs；HEAD 符号引用只读 | `code_vcs.cpp:981-1028`；`code_vcs.h:21` |
| 状态 | 只做 index×工作区（`??`/`M`）；无 HEAD tree、无删除、无 staged | `code_vcs.cpp:1103-1206` |
| 接线 | R1 接线已落工作区（`vcs = BIT20`、`actions.kdb` 20 行、smoke 新增 VCS 断言；构建/断言数以 Lead 回填为准） | 103 §0/§6.2（校正轮状态） |
| 边界 | 单文件 64 MiB（**目录 add 跳过并警告 `file too large, skipped`，显式 `add <file>` 仍报错**）、路径 4096、深度 128、对象头 64 字节、ref 4096、不跟随链接 | `code_vcs_tree.cpp:495-501/568-581`、`code_vcs_repo.cpp:358-367` |
| 代码量 | 1221 行；测试 main 仅 `WHERE_I`，无断言 | `code_vcs.cpp:1208-1221` |

### 3.2 `Ccode_vcs` 的定位与动作接线

**定位**：`Ccode_vcs` 是 **VCS 引擎 worker**，不是命令对象。它：
- 不实现 `deal_cmd`、不注册 action、不进 `<pkg>_action.i` 的行；唯一命令对象仍是 `Ccode`（AGENTS §2.3）。
- 由 `Ccode::vcs_cmd()` 调用 `Ccode_vcs::run(args)`；`run()` 只做子命令路由与输出，返回 `0/1`（内部错误 `-1`），
  同时写 `main_return_value`（R1 已如此，`code_vcs.cpp:533`）。
- 已按 103 §4.5 接线（校正轮已落工作区，见 103 §0/§6.2）：`CodeAtcion::vcs = BIT20`；`code_action.i` 加一行 + HELP 宏；
  `code.h` 加 `#include "code_vcs.h"`、`std::vector<std::string> vcs_args`、`int vcs_cmd();`；
  `code.cpp` 白名单加 `"vcs"`、参数路由把 `argv[2..]` 拷入 `vcs_args`、`do_action` 加分支、
  `--help` 特殊处理。动作行 19→20、`CODE_ACTION_COUNT` 20→21、`all_h_include.h` **不用改**。
  实现轮只需构建/回归验证；`src/code/{code_action.h,code_action.i,code.h,code.cpp}` 不在本文写范围。
- 验收口径：**当前 code 包基线 smoke=505 fail=0**（AGENTS §5，2026-12-01 更新；103 §6 的 498→499 是 R1
  接线前旧口径，已越过）；capability 34→35 与 pass 数以 103 §7 回填为准；新增断言只增不减。
  这些是**实现轮**动作，本文不执行。

### 3.3 64 个 `Ccode_*` 空壳类：如何复用

事实（103 §2.1/§2.5，校正轮 52 条口径）：`src/code` 有 **64 个空壳类**（`Ccode_init/Ccode_add/Ccode_commit/Ccode_diff/...`），
每个只有 `my_init` 设 `name/alias`；另有 `Ccode_action`（动作类）与 `Ccode_tree`（AST worker，**不是空壳**），
P106 R1 后 `Ccode_*` 头共 67 个；52 命令匹配统计：**壳 19、部分 5、完全缺失 28**
（旧稿 76 条口径的 34/6/36 已作废，差异见 103 §9.2.2；其移出的 30 条在 §2.6 仅作观察项）。

**复用策略（三级，按轮次解锁）**：

| 级别 | 壳类角色 | 做法 | 约束 |
| --- | --- | --- | --- |
| L0（R1–R2，现状） | **词汇表/语义单元** | 保持只有 `my_init`；不新增方法；`Ccode_vcs::run()` 自己实现命令 | 不给 64 个壳各加 action（动作表只加 `vcs` 一条）；不删壳 |
| L1（R2 起） | **子命令语义 worker** | 每个子命令成熟后，把语义抽到对应壳类：如 `Ccode_add::stage(...)`、`Ccode_commit::make_commit(...)`；壳类仍是 worker（无 action、无 `deal_cmd`） | 语义方法返回值 `-1/0/1`；不打印 CLI 行（输出归 `Ccode_vcs`）；文件仍以 `code_<verb>.cpp` 为准 |
| L2（R2 起） | **命令面 worker + 引擎 worker 分层** | 壳类承接"一个子命令的完整语义"；引擎能力按 103 §9.4.4 拆到 9 个 `Ccode_vcs*` worker（§3.5），`Ccode_vcs` 只做编排 | 一个子命令只归一个壳；禁止 `Ccode_vcs` 与壳同时实现同一语义 |

**推荐的壳↔子命令↔引擎映射**（只列与 git 对应的壳；未列出的壳保持 L0）：

| 子命令族 | 壳类（现有） | 语义层职责（L1 起） | 引擎 helper |
| --- | --- | --- | --- |
| init | `Ccode_init` | 仓库骨架/幂等/默认分支/布局选择 | `Ccode_vcsRepo` |
| add / update-index / ls-files | `Ccode_add`、`Ccode_file` | 工作区→index，pathspec、mode、stage | `Ccode_vcsIndex` |
| commit / commit-tree | `Ccode_commit` | index→tree→commit→HEAD 前移 | `Ccode_vcsTree/Commit/Refs` |
| hash-object | `Ccode_checksum` | 信封/哈希/`-w` 落库 | `Ccode_vcsOdb` |
| cat-file / cat-file tree | `Ccode_file` | 读对象、类型/尺寸/渲染 | `Ccode_vcsOdb/Tree/Commit` |
| log / rev-list / show | 无对应壳（`Ccode_tree` 是 AST，禁用） | 父链遍历/排序/格式化 | `Ccode_vcsWalk`（R3 新增） |
| diff / diff-files / diff-index / diff-tree | `Ccode_diff` | 三源 diff、unified 输出 | `Ccode_vcsDiff`（R3 新增） |
| branch / show-ref / for-each-ref | 无对应壳（helper/新建 `Ccode_branch` 可选） | refs 增删列、当前分支标记 | `Ccode_vcsRefs` |
| switch / symbolic-ref | `Ccode_select` | 改 HEAD 符号引用、detached 判定 | `Ccode_vcsRefs` |
| tag / mktag / verify-tag | `Ccode_tag` | `refs/tags/*` + tag 对象 | `Ccode_vcsOdb/Refs` |
| rm / mv / clean | `Ccode_remove`、`Ccode_move`、`Ccode_delete` | index+工作区联动、dry-run | `Ccode_vcsIndex` |
| merge / merge-base / merge-file / merge-tree | `Ccode_merge` | 三方合并、冲突 stage | `Ccode_vcsMerge`（R5 新增） |
| push / pull / fetch / clone / fork | `Ccode_push/pull/fetch/clone/fork` | 本地路径远端、可达性复制 | `Ccode_vcsOdb/Refs/Walk` |
| config | `Ccode_setting` | `.code/config` 键值、`user.name/user.email` | `Ccode_vcsRepo/Util` |
| remote / ls-remote | 无对应壳（helper/新建可选） | 本地路径 remote 段、refs 列表 | `Ccode_vcsRepo/Refs` |
| grep | `Ccode_find` | 文本 grep + 词法过滤 | 复用 `CfileText::grep` |
| apply / am / format-patch | `Ccode_patch` | 补丁文本 ↔ 提交 | `Ccode_vcsDiff` |
| fast-import | `Ccode_import` | 批量对象导入 | `Ccode_vcsOdb` |
| replace / var / stripspace | `Ccode_replace/value/comment` | P3 长尾 | 按需 |

三条硬规则：

1. **`Ccode_tree` 永远不是 git tree**：它是 AST worker（`code_tree.h`）。git 目录树只能叫
   `vcs tree`/`Ccode_vcs_tree`，输出前缀用 `vcs_tree=` 区分（103 §2.4/§4.9 已声明）。
2. **一个子命令一个语义归属**：`Ccode_vcs::run()` 只路由 + 打印；语义方法挂在壳 worker 或引擎
   helper 上，避免 R1 的 1221 行继续膨胀成 5000 行。
3. **抽象升级不改 ABI**：壳类从 L0 升级到 L1 只加方法、不改构造函数/析构/`name/alias`；
   `all_h_include.h` 与构建脚本无需改动（新 `.cpp` 只在拆文件时加入 build 源列表）。

### 3.4 worker 拆分路线（与 103 §5/§9.4.4 对齐）

> 103 校正轮把原 R1–R20 收敛为 **R1–R8**；触发点：`code_vcs.cpp` 1221 行（>800 阈值）且 6 个
> `cmd_*`，**R2 必须拆**。拆分只改内部结构，不改变 `vcs_*` 输出与任何断言（103 §9.4.4）。

| 轮 | 103 子任务（§5/§9.5） | 拆分/升级动作 |
| --- | --- | --- |
| R1 = P106 | 引擎 + action 接入（已完成工作区） | `Ccode_vcs` 单类 + 6 子命令；`vcs = BIT20` 接线 |
| R2 = P107 | tree/commit + `add`/`commit`/`log` + refs 原子写 + index v2 计划 + stored-zlib 可选 | 按 103 §9.4.4 拆 **9 个引擎 worker**（见表下）；`Ccode_add/commit` 升级 L1；`Ccode_vcs` 只留 CLI 分发 + help |
| R3 | diff + status 三态 + `rev-list` | status worker 补 XY/删除；`Ccode_diff` 升级 L1；diff 可作 `Ccode_vcsDiff`（R3 新增） |
| R4 | branch/tag/checkout/show（+switch/reset/restore/refs P1） | `Ccode_select/tag` 升级 L1；checkout 复用 index/tree/refs |
| R5 | merge + rm/mv/clean | `Ccode_merge/remove/move/delete` 升级 L1；merge 可作 `Ccode_vcsMerge`（R5 新增） |
| R6 | remote/push/pull/clone/fetch + config | `Ccode_push/pull/fetch/clone/setting` 升级 L1；config 放 Repo/Util |
| R7 | blame/grep/reflog/gc/archive | `Ccode_find` 升级 L1；reflog/gc 复用 Refs/Odb |
| R8 | 长尾 stash/apply/am/format-patch/describe/cherry-pick/rebase/bisect/worktree | `Ccode_patch` 等按需升级；不做项 help 标 `not implemented` |

**R2 的 9 个 worker**（103 §9.4.4，全部派生 `Object`、各自 `.h/.cpp`、不实现 `deal_cmd`、
动作表仍只在 `Ccode`）：

| worker | 职责 |
| --- | --- |
| `Ccode_vcsRepo` | 仓库发现/init/路径/layout/config |
| `Ccode_vcsOdb` | 对象读写、哈希、raw/stored-zlib 外壳、分片路径、tmp+rename |
| `Ccode_vcsRefs` | refs/HEAD/symref/CAS/reflog |
| `Ccode_vcsIndex` | index L1/L2 codec + lock |
| `Ccode_vcsTree` | tree 序列化/`base_name_compare`/解析 |
| `Ccode_vcsCommit` | commit 构建/解析/ident/父子链 |
| `Ccode_vcsStatus` | 工作区遍历/XY 三态 |
| `Ccode_vcsRev` | 名称→oid、短前缀、`^`/`~`（R3/R4） |
| `Ccode_vcsUtil` | hex/十六进制、原子写、路径与 refname 校验 |

**拆文件阈值**：`code_vcs.cpp` 超 800 行（已超）→ R2 必须拆；之后单文件再超 800 行或单函数
超 200 行时继续拆。`Object` 只挂在 `Ccode`（命令对象）与各 worker 上；引擎 worker 不碰
action/`deal_cmd`。

### 3.5 引擎 worker / helper 接口（103 §9.4.4 的落地版）

| worker | 最小接口 | 复用/依据 |
| --- | --- | --- |
| `Ccode_vcsRepo` | `find_repo(layout)/init_repo(dir,layout,format)/join/normalize/read_config` | 02 §9.3；R1 `find_repo/cmd_init` 抽出 |
| `Ccode_vcsOdb` | `write_object(type,payload,oid)/read_object(oid,obj)/has_object/object_path`；raw 或 stored-zlib | 02 §9.3；R1 `build_blob/store_object/read_object` 抽出；04 §3.2 |
| `Ccode_vcsRefs` | `read_ref/resolve/update(old,new)/update_symref/reflog_append`；lock+CAS+rename | 04 §3.6；103 §9.3.4 |
| `Ccode_vcsIndex` | `load/save_v2/save_l1/add/remove/find/write_locked` | 04 §3.5；103 §9.3.2 |
| `Ccode_vcsTree` | `write_tree(index,oid)/parse_tree/iter/tree_less` | 01 §2.2；103 §9.3.1 |
| `Ccode_vcsCommit` | `build_commit/parse_commit/parse_tag/ident_parse` | 01 §2.3–2.5；103 §9.3.3 |
| `Ccode_vcsStatus` | `walk(worktree,index,HEAD_tree)/XY` | 02 D1/D3；103 §9.3.2 |
| `Ccode_vcsRev` | `resolve(name)/short_prefix/peel` | 02 D7；103 §9.4.3 |
| `Ccode_vcsUtil` | `hex_encode/decode`、`atomic_write`、`valid_refname/valid_path` | AGENTS §6；103 §4.8 |
| `Ccode_vcsWalk`（R3 新增） | `log(start,limit)/rev_list/sort` | 02 D13 |
| `Ccode_vcsDiff`（R3 新增） | `diff_tree/diff_index/diff_files`；unified | 02 §7.3 |
| `Ccode_vcsMerge`（R5 新增） | `merge_base/merge3`；冲突 stage | 02 D12 |

> 103 的 9 个 worker 不含 walk/diff/merge；这三个在 R3/R5 按阈值再拆，R2 前不创建空类。
> 命令语义仍归 64 壳（L1 升级），引擎格式/存储归上表 worker，二者不重复实现同一语义。

### 3.6 现有设施复用清单（已核实存在）

| 场景 | 复用点 | 接法与约束 |
| --- | --- | --- |
| 哈希 | `CfileHash::sha256_hex`（`src/file/fileHash.h:16`、`fileHash.cpp:153-179`） | R1 经临时文件；R2 起改用内存 `Csha`（`src/math/sha.h:86-89` 有 `sha256_update`），先做 04 §6.5 的 `Object` 副作用小实验 |
| 原子写 | `Cfile::f_write_atomic`（`src/file/file.cpp:663`） | 对象/ref/index 都可复用；Windows 覆盖语义见 §4.7 |
| 工作区遍历 | `CfileDir`、`CfilePath`（`fileDir.h:14-18`、`filePath.h:14-20`） | 遍历跳过 symlink/reparse point；`.code`/`.git` 从状态扫描中排除 |
| 文本 diff | `Cfile::different` | `vcs diff` 的文本层；AST 层见下 |
| AST 快照 | `Ccode_tree`（`code_tree.h:39-69`）+ `build_file/to_json` | **默认不写入 commit 头**（写入则 oid 偏离 git）；写 `.code/meta/ast/<commit>.json` 或对象库 sidecar blob，`vcs analyze` 读取；显式 `--ast` 时才按 103 §4.2 写头，并在输出标注 `oid_oracle=off` |
| 语义 diff/优化 | `CcodeParser`、`CcodeOptimize` | `vcs diff --semantic` 才用；默认文本 diff 不依赖 |
| 文件枚举 | `CcodeScan`（`code_scan.h:12-44`） | `vcs grep` 的候选集，可替代手写遍历 |
| 数据落库 | `CcodeStore`（`code_store.h:12-28`） | P2 `vcs export-db`；不改变对象格式 |
| 提交门禁 | `CcodeSemantic`（action `check`） | `vcs commit --check` 可选；默认关闭 |

### 3.7 R1 现状的风险/缺陷（实现轮先修这些）

| # | 问题 | 证据 | 影响/修复 |
| --- | --- | --- | --- |
| 1 | 每次哈希写 `%TEMP%` 临时文件 | `code_vcs.cpp:701-757` | 慢、依赖 TEMP 可写；R2 改内存哈希 |
| 2 | 文本 index 无 mode/stage/stat，且 `status` 只遍历**存在的文件** | `code_vcs.cpp:1056-1101/1103-1172` | **删除的已跟踪文件不会显示**；无法表达可执行位/冲突；R2 写 L2 v2，R3 status 三态时补删除检测 |
| 3 | `init` 创建空 `index` 文件 | `code_vcs.cpp:619-627` | 与 git P0.1.8（init 后无 index）不同；属自定义布局可接受，但要在 help/文档声明 |
| 4 | `resolve_rev` 只认 HEAD/`refs/heads/`/64hex | `code_vcs.cpp:981-1028` | 无 tag、短 oid、`^`/`~`；R3 补短前缀、R4 补 tag/`^~`；错误信息已明确 |
| 5 | refs 只读、无锁/reflog；`HEAD` 写未实现 | `code_vcs.h:21`、`code_vcs.cpp:981-1028` | **R2 必须同轮做 refs 原子写**（103 §9.3.4），否则 `commit` 不安全 |
| 6 | `find_repo` 只找 `.code` | `code_vcs.cpp:551-573` | 双布局需要按 `layout` 找 `.git`；见 §4.2 |
| 7 | `status` 逐文件全量哈希 | `code_vcs.cpp:1152` | O(工作区字节数)；R3 可加 mtime/size 快路径（但注意同秒修改误判） |
| 8 | 测试 main 仅 `WHERE_I` | `code_vcs.cpp:1208-1221` | 需按 `CODE_VCS_TEST` 加断言（AGENTS §2.8）；oracle 单独脚本 |
| 9 | 单写者假设、无锁顺序 | 02 §9.6 | 两个 `add/commit` 并发会互相覆盖；R2 只做"锁存在即失败"，文档声明单写者 |
| 10 | 大对象一次性读入内存 | `code_vcs.cpp:634-670` | 64 MiB 上限下可接受；`cat-file -p` 大对象需实测（§6） |

> 103 §9.4.2 另列 **3 处必改**：① 对象写入支持 stored-zlib 可选（R2）；② index 计划 v2（R2 起）；
> ③ refs 原子写（R2）。这三项已并入 §4.4/§4.5/§4.6，不在本节重复。

### 3.8 与 103 校正轮（§9，2026-12-01）的对照

| 项 | 103 校正轮 | 本文 | 结论 |
| --- | --- | --- | --- |
| tree 字节 | §4.2/§9.3.1 已废弃文本、改 git 二进制 + `base_name_compare` | §1.3 同 | 一致（无差异） |
| commit 字段 | §4.2/§9.3.3 每父一行；`ast` 默认不写、`--ast` 显式写且 oid 偏离 git | §1.4/§3.6 同；并建议默认 sidecar | 默认行为一致；本文更推荐 sidecar，避免 oracle 失效 |
| index | §9.3.2 L1 文本仅 `--debug-index`，R2 计划 L2 v2 | §4.5 先 L1（调试）后 v2，`.git` 布局强制 v2 | 实现顺序一致，目标一致 |
| refs | §9.3.4 **R2 必须** lock+CAS+rename | §4.6 同 | 一致 |
| zlib | §9.3.7 默认 raw，`object_storage=stored-zlib` 可选 | §4.4 同（`--git-layout` 下默认 stored） | 一致 |
| SHA | §9.3.8 SHA-256 起步 + SHA-1 回退 | §4.3 同 | 一致 |
| 布局 | §4.9 默认 `.code` raw/SHA-256；兼容模式需 `.git` 布局 + stored + v2 + SHA-1/`--object-format=sha256` | §4.2 双布局，`init --git-layout` 开启兼容模式 | 一致（本文把"模式"落成开关） |
| 命令面/排程 | §9.2 52 条；§5/§9.5 R1–R8 | §3.3/§3.4 对齐；§2 只展开 12 条 P0 链路 | 一致 |
| 退出码 | §4.7 对外只承诺 0/1 | §4.8 默认 0/1，另给 `--git-exit-codes` 可选映射 | 默认一致，可选增强 |
| 原型复核 | §9.4 保留 `Ccode_vcs` + 3 处必改 + R2 拆 9 worker | §3.4/§3.5/§3.7 同 | 一致 |

> 结论：**本文与 103 校正轮无实质冲突**；若 103 后续再变，以 103 §9 与本文 §4 的字节格式为准，
> 二者不一致时先查 git 官方格式文档（§7）再定。

---

## 4. 实现决策（本机 git 2.45.2 可验证）

### 4.1 决策总表

| 编号 | 决策 | 选择 | 理由/收益 | 代价/回退 |
| --- | --- | --- | --- | --- |
| D-01 | 仓库布局 | **默认 `.code`（raw+SHA-256）；`init --git-layout` 开启 `.git` 兼容布局**（stored-zlib + v2 index + SHA-1/`--object-format=sha256`）；一个仓库只允许一种布局 | 默认保留 R1 零依赖/可调试；兼容模式满足"用系统 git 检查"和完整 oracle；103 §9.3.7/§9.3.8 同 | 两条存储编码/索引编码；用 config 的 `object_storage/object_format` 记录，禁止混用 |
| D-02 | payload 格式 | **两种布局都用 git 原生字节格式**（blob/tree/commit/tag）；文本 tree 一律否决；`ast` 头默认不写（显式 `--ast` 时该 commit 标 `oid_oracle=off`） | 同一 payload → 同一 OID，才能用 `git hash-object -t <type> --stdin` 对拍 | 失去"tree 文本可读"；用 `cat-file -p` 渲染；AST 走 sidecar |
| D-03 | 哈希 | **SHA-256 起步**；`--object-format=sha1` 回退（需要新增 SHA-1 实现）；宽度常量全链路 | 复用 `Csha`/`CfileHash`；安全；git 2.45 支持 sha256 仓 | SHA-1 约 120 行实现 + 双向测试；git 用 SHA-1DC，恶意碰撞检测不承诺 |
| D-04 | 对象压缩 | `object_storage=raw` 默认；`object_storage=stored-zlib` 时套 zlib stored 外壳（约 40–60 行）；读 git 对象先只支持 stored | 默认最简；stored 写出已实测可被 git 读；103 §9.3.7 同 | 读 git 默认（dynamic deflate）对象需 inflate；失败要明确提示 |
| D-05 | index | **先 L1 文本（`--debug-index`）→ R2 目标 v2 二进制**（stat 全零、mode 合法、无扩展）；`.git` 布局必须 v2 | L1 易调试；v2 已被实测 git 接受；103 §9.3.2 同 | v2 每次 status 全量哈希；后续轮再优化 stat |
| D-06 | refs | **R2 必须** lockfile + CAS + rename + reflog；`HEAD` 符号引用；`packed-refs` 推迟 | 崩溃/并发安全；与 git 语义一致；103 §9.3.4 同 | Windows rename 需 `MoveFileExW`；锁残留处理策略 |
| D-07 | 写入顺序 | 对象 → tree → commit → **最后 ref**；临时文件同目录、失败清理 | 最坏留不可达对象，不出现悬空 ref | 不可达对象清理放在 R7/R8（`vcs prune`） |
| D-08 | reflog | R2 起与 ref 写同轮实现；格式严格按 §1.8 | `log -g`/恢复/GC 需要 | message 折叠规则待实测；先做 sanitize |
| D-09 | Windows | `CREATE_NEW`/`wbx` 独占、`_commit`、`MoveFileExW(REPLACE_EXISTING)`、`_setmode(_O_BINARY)`、路径 `/` 归一化 | AGENTS §6 已有同类约定 | 只读目标/AV 占用/长路径需专门用例 |
| D-10 | 退出码 | 内部 `-1/0/1`；CLI 默认 **0/1**；`--git-exit-codes`（或 `VCS_GIT_EXIT=1`）映射 0/1/128/129 | 保持 iwant 三态契约；需要 shell 兼容时显式开启 | 默认不模仿 git 的 128，测试脚本不要混用 |
| D-11 | 输出 | stdout 只放 `vcs_*=`/`vcs_*_line`，stderr 放 `vcs_error:`/`vcs_warn:`；`cat-file -p` payload 原字节 | 可脚本化、可断言；与 R1 一致 | 不提供 git 文本；需要时加 `--porcelain=git` |
| D-12 | 接线 | action `vcs = BIT20`；动作行 19→20、`CODE_ACTION_COUNT` 21；`all_h_include.h` 不改 | 103 §4.5 已给完整配方；接线已落工作区 | 当前基线 smoke=505 fail=0（AGENTS §5）；新增只增不减 |
| D-13 | 安全边界 | 64 MiB/对象、路径 ≤4096、深度 ≤128、refname 白名单、拒绝 `..`/绝对路径/控制字符、不跟随链接 | AGENTS §6；103 §4.8 | 大文件/恶意仓库被拒；R8 前不承诺流式 |
| D-14 | 明确推迟 | pack/idx/delta、网络传输、hooks、gitattributes/ignore、submodule、worktree、GPG、rebase/cherry-pick/bisect 的 P0 化 | 保证最小闭环；避免"假装实现"；103 §9.3.9 用"推迟"而非"不做" | 写进 `vcs help` 的 not implemented 列表 |

### 4.2 双布局：`.code`（默认）与 `.git`（`--git-layout`）

```text
# 默认布局（R1 兼容，raw 存储）
<repo>/.code/
  HEAD                          "ref: refs/heads/master\n"
  config                        format=code-vcs/1；object_format=sha256；object_storage=raw；layout=code
  index                         文本 L1（R2 起）
  refs/heads/<name>             一行 hex + LF
  refs/tags/<name>              一行 hex + LF（轻量 tag）
  objects/<oid[0:2]>/<oid[2:]>  信封 raw（header + payload；见 §1.9 表）
  logs/HEAD, logs/refs/...      reflog（R2 起）

# git 兼容布局（init --git-layout）
<repo>/.git/
  HEAD / config / hooks/ / info/ / refs/{heads,tags}/ / objects/<2>/<rest>
  index                         v2 二进制（DIRC）
  logs/...
  # config: [core] repositoryformatversion=1；[extensions] objectFormat=sha256（sha1 时 v0，不写扩展）
```

**发现与选择算法**（`find_repo` 扩展）：

```text
find_repo():
  for dir = cwd; ; dir = parent(dir):
    if exists(dir/.code) return {root: dir, repo: dir/.code, layout: "code"}
    if exists(dir/.git)  return {root: dir, repo: dir/.git,  layout: "git"}
    if parent == dir: return NotFound
  # 两布局同时存在 → 报 vcs_error: ambiguous repository layout，要求显式 --layout 或删除一个
```

- `init [dir] [--git-layout] [--object-format=sha256|sha1]`：幂等；已存在同布局仓库时只补缺失骨架，
  不改已有 `HEAD`/`config`；输出 `vcs_init=ok repo=<abs> layout=<code|git> format=<sha256|sha1>`
  （`repo=` 紧跟 `ok`，保持 103 §6.3 的 `vcs_init=ok repo=` 断言可匹配）。
  默认分支 **master**（git 2.45 行为；`init.defaultBranch` 配置后续轮再支持）。
  R1 的 `init` 还不写 `config`（缺省按 `layout=code`/`sha256`/`raw` 处理）；R2 起首次 `init`/`find_repo`
  必须能读它（103 计划完整 config 在 R6，但**格式三键 `object_format/object_storage/layout` 允许提前写**），
  旧仓库缺 `config` 时按缺省值并给 `vcs_warn: config missing, assuming code/sha256`。
- **兼容模式**（103 §4.9/§9.3.7/§9.3.8）由 config 两个键打开：
  `object_storage=raw|stored-zlib`（默认 raw）、`object_format=sha256|sha1`（默认 sha256）；
  再加 `.git` 布局 + index v2，才构成"git 可读"的完整组合。默认 `.code` 不承诺 `.git` 互通。
- `--git-layout` **只在 `init` 有意义**（布局持久化到 config）；其余子命令按检测到的布局工作，
  测试/脚本可用 `--repo <path>` 指定仓库根；`VCS_LAYOUT` 环境变量仅测试用（不得写进仓库）。
- `.code/config` 的自标识按 103 §4.1：写 `format=code-vcs/1` + 哈希/存储/布局键；读到不认识的
  `format` 值必须拒绝（与 git 的 repository-version 规则同精神）。
- `--object-format=sha1` 两种布局都允许（103 §4.1/§9.3.8），但只有 **`.git` + stored-zlib + index v2**
  才构成完整 git 互读；`.code` + sha1 主要用于对象身份对拍，不承诺 `.git` 可读。
- `.git` 布局的 `config` 必须让 git 接受：SHA-256 时 `core.repositoryformatversion=1` +
  `extensions.objectFormat=sha256`；SHA-1 时 v0。`--git-layout` 且在 SHA-256 下创建的仓库，
  系统 git 可用 `git -C <repo> status` 直接读（git ≥2.29；本机 2.45 满足）。
- **不混用**：`.code` 仓库不写 `.git` 数据，反之亦然；`.code`/`.git` 目录都从工作区扫描中排除。
- 兼容矩阵（同 04 §3.8，括号内是 R 轮次）：

| 布局 | 存储 | 哈希 | git 能直接打开 | 可用 oracle | 建议 |
| --- | --- | --- | --- | --- | --- |
| `.code` | raw | SHA-256 | 否 | 对象身份：`git init --object-format=sha256` + `hash-object -t <type> --stdin` | **默认，R1–R8 主线** |
| `.git` | raw | SHA-256 | 否（`incorrect header check`，04 实测） | 同上 + 可读 tree/commit 文本 | 不推荐（半兼容） |
| `.git` | stored-zlib | SHA-256 | 是（需正确 config；需实测） | 完整 oracle | 兼容模式（R2 起） |
| `.git` | stored-zlib | SHA-1 | 是（v0 config） | 完整 oracle（git 全部命令） | 仅在必须默认 git 互读时；需 SHA-1 |

### 4.3 SHA-256 起步 + SHA-1 回退

```cpp
// 单点抽象，所有格式解析器只依赖它；禁止裸 20/40。
// 可由 Ccode_vcsOdb 内部提供；独立实现时命名 Ccode_vcsHash（与 103 §9.4.4 worker 命名一致）。
class Ccode_vcsHash
{
public:
    int algo;                                  // VCS_HASH_SHA1 / VCS_HASH_SHA256
    size_t rawsz() const { return this->algo == VCS_HASH_SHA1 ? 20 : 32; }
    size_t hexsz() const { return this->rawsz() * 2; }
    int hash(const unsigned char *data, size_t len, VcsOid &out) const;
    int hash_fd(FILE *fp, size_t len, VcsOid &out) const;   // 大对象流式
    bool from_hex(const std::string &hex, VcsOid &out) const;
    std::string to_hex(const VcsOid &oid) const;
};
```

- 默认 SHA-256：`Csha`（`src/math/sha.h:86-89` 的 `sha256_update`）或 `CfileHash::sha256_hex`；
  R2 起去掉"写临时文件再哈希"，改内存/流式。
- SHA-1 回退：新增约 120 行实现（RFC 3174；FIPS 180-4 向量 + `git hash-object` 对拍）。
  先不做 SHA-1DC 防碰撞变体，文档明确"不承诺恶意碰撞检测"。
- **所有受影响位置**（漏一处就坏）：tree 条目 raw oid 长度、commit 的 `tree/parent` hex、
  tag 的 `object` hex、index 尾部校验、index 条目 oid、refs 文件、reflog 行、对象分片路径、
  `cat-file` 输出、`rev-parse` 输出、short oid（R3）。
- 仓库格式探测**先于**一切读写：读 `.code/config` 或 `.git/config` 的
  `repositoryformatversion` + `extensions.objectformat`（+`extensions.refstorage`）；
  不认识的扩展/哈希/refStorage → 明确 `vcs_error: unsupported repository format`，不猜。
- oracle 用法：**sha256 仓库对 sha256 对象**，sha1 仓库对 sha1 对象；不要拿默认 git（sha1）
  去对比我们的 sha256 oid（04 §6 已列为"不可比较"）。

### 4.4 zlib stored-block 兼容方案

三条路线（04 §3.2）：

| 路线 | 写出 | 读入 | git 可读 | 代码量 | 采用 |
| --- | --- | --- | --- | --- | --- |
| A raw | 信封原样 | 原样 | 否 | 0 | `.code` 默认 |
| B stored-zlib | `78 01` + stored block + adler32 | 只解 stored | **是**（04 §5 #15 实测） | 40–60 行 | `.git` 布局 |
| C 完整 deflate/inflate | 系统 zlib/miniz | 全部 | 是 | 第三方或 ~500 行 | 后续轮再评估（读 git 默认对象需要） |

实现要点：

1. zlib 头固定 `{0x78,0x01}`（`0x7801 % 31 == 0`）；**不是 gzip（1f 8b），不是 raw deflate**。
2. stored block 单块 ≤ 65535；超过分块；最后一块 `BFINAL=1`，其余 `BFINAL=0`；
   每块头是 1 字节（字节对齐后 `0x01`/`0x00`）+ LEN/NLEN 小端 + 原始字节。
3. `adler32` 覆盖**原始 payload**（不含头），4 字节**大端**。
4. 读 git 对象：先解析 zlib 头；`BTYPE==00` 才解；`BTYPE==01/10` 报
   `vcs_error: compressed object unsupported`，并在 help 中提示可用 `git cat-file`/后续轮嵌 `puff.c`。
5. 防 zlib bomb：stored 的 LEN 有上限；未来 inflate 前校验声明 size ≤ 64 MiB 且输出不超声明。
6. **需实测确认**：stored-zlib + SHA-256 组合（04 只在 SHA-1 仓验证过；§6 R1）。

### 4.5 index：先文本（L1），后 v2

**L1 文本（迁移期 + `--debug-index`，103 §9.3.2）**：

```text
每行：<hex-oid> SP <path> LF        // path 仓库相对、'/' 分隔；按 memcmp 排序
```

- 保留 R1 的读写逻辑（`code_vcs.cpp:1056-1101`），作为 v2 上线前的过渡与调试视图；
  `--debug-index` 强制用 L1 打印/导入（便于人工核对与迁移）。
- R2 实现顺序：先用 L1 把 `add`（hash 文件→写 blob→更新/插入 path 行→排序→`.lock`+rename）
  跑通，**同轮**加 L2 codec；`index_format=text|v2`（默认 v2，`.git` 布局强制 v2）。
- 限制：无 mode/stage/stat；不能表达可执行位、symlink、冲突；写进 help。
- 删除检测在 R3 status 三态时补（遍历 **index ∪ 工作区**，index 有而工作区无 → ` D`）。

**L2 v2（R2 目标；`.git` 布局强制；`.code` 默认）**：

```text
save_v2(entries, hash):
  sort(entries, vcs_index_less)
  out = "DIRC" + be32(2) + be32(count)
  for e in entries:
    fixed = be32(0)×4 (ctime/mtime sec/nsec)
          + be32(0) + be32(0)          // dev, ino
          + be32(e.mode) + be32(0) + be32(0)   // mode, uid, gid
          + be32(e.size)               // 可为 0
          + e.oid.raw[0..rawsz]
          + be16(e.flags)              // stage<<12 | min(name_len,0xFFF) | assume-valid<<15
    body = fixed + e.path + '\0'
    pad  = (8 - body.size % 8) % 8
    out += body + '\0'*pad
  out += hash(out)                     // SHA-1 20 / SHA-256 32
  write_locked(index)                  // .lock + fsync + rename
```

- 条目总长 `round_up(fixed_len + path_len + 1, 8)`；v2 无扩展；`flags.extended` 必须 0。
- mode 来自工作区判定：普通文件 `100644`；Windows 上不识别执行位则恒 `100644`；
  symlink/junction 跳过；目录不进 index；冲突 stage 1/2/3 只在 merge 时出现。
- 读 v2 也实现（oracle：读 git 写的 index，用 `git ls-files --stage` 对比解析结果）；
  **不要**比较 stat 字节。
- stat 全零实测可被 `git ls-files/write-tree/status/fsck` 接受，但每次 status 都会全量重哈希；
  mode=0 会触发 git BUG（04 §3.5 实测），所以 mode 必须合法。
- 升级命令（R2 起）：`vcs index --upgrade` 把 L1 转 v2；回退可保留 `index.text`；
  `--debug-index` 只读 L1，不写回。

### 4.6 refs 原子写（lock + rename + CAS）

```text
update_ref(ref, new_oid, old_oid, msg):
  # 1) 对象必须已落盘（调用方保证，见 D-07）
  # 2) 锁：同目录 <ref>.lock 以 O_CREAT|O_EXCL 创建；EEXIST → "vcs_error: ref locked: <ref>"
  # 3) CAS：读当前值（symref 先 deref）
  #    - old 给定且非全 0：当前值必须 == old，否则失败
  #    - old 全 0：要求当前不存在（创建）
  #    - old 省略：允许创建或覆盖（内部命令默认，等价 git update-ref 无 old 参数）
  # 4) 写新内容到 lock：ref 写 "<hex>\n"；symref 写 "ref: <target>\n"
  # 5) fflush → fsync/_commit → close（任一失败删除 lock）
  # 6) 追加 reflog（logs/<ref>，O_APPEND）
  # 7) rename(lock, ref)             # POSIX 原子；Windows MoveFileExW(REPLACE_EXISTING)
  # 8) 失败路径统一 unlink(lock)
```

- **reflog 先于 rename**（git files-backend 的源码顺序；01 §5.5 把它标为需实测，R2 先用
  `git commit` 后对比 `logs/HEAD` 行确认；崩溃窗口会留"日志有、ref 旧"，可接受）；
  若要求更严可改"rename 后写日志"，但要写进决策并实测 git 容忍度。
- HEAD 更新：先 `resolve(HEAD)` 得到目标 branch，再 update 该 branch；切换分支才改 `HEAD`
  的 symref；detached HEAD 才直接把 oid 写进 HEAD（R1 可拒绝 detached 写）。
- 锁文件名为 `<ref>.lock`、`HEAD` 的锁为 `HEAD.lock`（git 实现约定，01 §5.5 标需实测）；
  R2 实现前用 `git update-ref` 并发/中断场景核对一次，再定常量。
- 多 ref 事务（R4 起）：按 refname 排序逐个加锁，全部成功再 rename；R2 单 ref 足够。
- 锁重试：最多 100 次、有上限的退避；**不自动删除**他人的 `.lock`（可能是活进程），
  提供 `vcs ref --unlock` 的人工恢复（后续轮）。
- 目录 fsync：POSIX 上 rename 持久化需要目录 fsync；Windows 无等价简单操作，
  标注 `[需实测]`，崩溃一致性只承诺"不产生半截文件"。

### 4.7 Windows 注意点（逐条可检查）

| # | 问题 | 做法 |
| --- | --- | --- |
| 1 | 独占创建临时文件 | `fopen(path,"wbx")` 或 `CreateFileW(..., CREATE_NEW, ...)`；命名含 pid+计数器；重试 ≤100 |
| 2 | 持久化 | `fflush` → `_commit(_fileno(fp))` → `fclose`，每步检查返回值；失败删临时文件 |
| 3 | rename 覆盖 | MSVC `rename()` 不覆盖已存在目标；用 `MoveFileExW(a,b,MOVEFILE_REPLACE_EXISTING)`；目标只读/被占用 → 重试后报错 |
| 4 | 二进制 stdout | `cat-file -p` 前 `_setmode(_fileno(stdout), _O_BINARY)`（R1 `code_vcs.cpp:956-977` 已做） |
| 5 | 路径 | 内部统一 `/`；写盘时按平台转换；拒绝绝对路径/`..`/盘符/UNC 逃逸；>260 字符用 `\\?\` 前缀（AGENTS §8 已知限制） |
| 6 | 大小写 | NTFS 不区分大小写：`A.txt`/`a.txt` 不能共存；index 去重/排序按字节（保留 `core.ignorecase` 检测，行为待实测） |
| 7 | 链接 | 扫描时跳过 `FILE_ATTRIBUTE_REPARSE_POINT`/symlink（R1 已做，`code_vcs.cpp:442/463`） |
| 8 | 换行 | 我们按字节哈希，不做 CRLF 转换；oracle 调用必须 `-c core.autocrlf=false`，否则 git 侧转换导致 oid 不同 |
| 9 | 时间/时区 | commit 时间戳用 UTC 秒数 + 本地 `±HHMM`；测试固定 `GIT_AUTHOR_DATE=GIT_COMMITTER_DATE=@1700000000 +0800` |
| 10 | 跨卷 | 临时文件必须与目标同目录（同卷），否则 rename 失败；不要在 `%TEMP%` 建对象临时文件（R1 的哈希临时文件是另一问题） |
| 11 | 杀毒/索引器 | 文件刚写完可能被占用；rename/删除失败重试（1–3 次、短退避），最终报 `vcs_error` |
| 12 | 无 `system()/popen()` | 一律自己实现；跑 oracle 只在测试脚本里调 `git.exe`（AGENTS §6） |

### 4.8 退出码映射（0/1 与 git 0/128 的对齐表）

| 场景 | git 实测/文档 | 内部返回 | 默认 CLI | `--git-exit-codes` |
| --- | --- | --- | --- | --- |
| 成功（含 init 重入、status 有变更、log 空结果但仍成功） | 0 | 0 | 0 | 0 |
| `cat-file -e` 对象不存在 | 1 | 1（预期负结果） | 1（存在性测试例外） | 1 |
| `diff` 有差异（仅显式 `--exit-code` 要求 1） | 1 | 1（负结果） | 0（负结果默认 0） | 1 |
| `grep` 无匹配 | 1 | 1（负结果） | 0（默认）；`-q`/`--exit-code` 时 1 | 1 |
| `commit` 无内容、空消息、未解冲突 | 1 | 1 | 1 | 1 |
| `merge` 冲突 | 1 | 1 | 1 | 1 |
| 非仓库、未知修订、对象缺失、索引/对象损坏 | 128 | -1（fatal） | 1 | 128 |
| 未知选项/参数个数错/未知子命令 | 129 | -1（usage） | 1 | 129 |
| I/O 失败（权限、磁盘满、锁被占） | 128（多为 die） | -1 | 1 | 128（锁可细分） |
| 被信号终止 | 128+signum（POSIX） | — | — | —（Windows 强杀显示 exit 1，不可用于推断） |

- 默认 CLI 保持 103 §4.7/§9.3.6 契约：`0` 成功（**负结果默认也 0**），`1` 失败或显式请求的负结果，
  `<0` 参数/IO（harness 映射非零）。负结果策略：`diff`/`grep` 默认 0，只有 `--exit-code`/`-q` 才 1；
  `cat-file -e` 例外（语义就是存在性测试，缺失直接 1）。
- **不要**在默认模式下模仿 git 的 128；测试断言分两套：`--git-exit-codes` 才逐值对拍。
- 错误分类只在内部区分（`VcsErrorKind { Usage, Fatal, Negative, Io }`），CLI 映射集中在一处，
  禁止各命令各自 `return 128`。

### 4.9 输出契约（与 git 文本解耦）

```text
成功摘要   vcs_<cmd>=ok <k=v>...          stdout
明细行     vcs_<noun>_line <code> <path>  stdout
错误       vcs_error: <msg>               stderr，退出非 0
警告       vcs_warn: <msg>                stderr
payload    cat-file -p 的原字节            stdout（Windows 二进制模式）
```

- `cat-file -t/-s` 分别输出 `vcs_type=<type>`/`vcs_size=<n>`；`cat-file -p` 的元信息走 stderr
  （R1 已如此，`code_vcs.cpp:953/977`），便于 `git cat-file` 风格的原始字节对拍。R1 仅实现 `-t/-p`，
  `-s` 在 R2 补；对拍时尺寸用 `git cat-file -s` 交叉。
- `rev-parse` 输出 `vcs_rev=<hex>`；`hash-object` 输出 `vcs_hash=ok sha256=<hex> stored=0|1`。
- 与 git 的差异是**有意**的（T6）：需要 git 文本时另加 `--porcelain=git`（后续轮），
  不要在默认输出里混入 git 的提示语/颜色/缩写规则。

### 4.10 安全边界与路径/格式校验

| 对象 | 校验 |
| --- | --- |
| 对象头 | type 四选一；size 十进制、无前导零、≤64 MiB；payload 长度等于声明；header ≤64 字节 |
| oid | 严格小写 hex，长度 = rawsz×2；路径拼接拒绝 `..`/绝对路径/反斜杠 |
| tree | mode ∈ {40000,100644,100755,120000,160000}；name 非空、无 `/`/`\0`、非 `.`/`..`；排序校验（严格模式） |
| commit/tag | tree/parent/object 的 hex 长度正确；ident 行可解析；message 长度驱动（可含 0x00 仅限恶意输入，拒绝为佳） |
| index | 版本/计数/条目边界/padding/name_len/trailer 全校验；path 拒绝绝对/`..`/超长；小写未知扩展拒绝 |
| ref | 白名单命名空间；拒绝 `..`、`~`、`^`、`:`、`?`、`*`、`[`、`\`、控制字符、空段、`.lock` 结尾、`.` 开头段 |
| 工作区 | 不跟随 symlink/junction/reparse；深度 ≤128；路径 ≤4096；单文件 ≤64 MiB（目录 add 跳过超限文件，显式 add 报错）；跳过 `.code`/`.git` |
| 内存 | 读对象前先查尺寸上限；不整读未知大小文件；所有计数用 `uint64` 防溢出 |

### 4.11 CLI 接线与门禁（实现轮执行）

| 动作 | 文件/值 | 验收 |
| --- | --- | --- |
| 枚举 | `CodeAtcion::vcs = BIT20` | `action_diff` enum=20 |
| 动作表 | `code_action.i` 加 `CODE_VCS_HELP` + 表行（锚点前） | 表行 20、`CODE_ACTION_COUNT`=21 |
| 路由 | `code.h/.cpp`：`vcs_args`、白名单 `"vcs"`、`vcs_cmd()`、`do_action` 分支、`--help` | `vcs init` 可跑 |
| 构建 | `build.ps1`/`build_gen.ps1` 源列表加 `code_vcs.cpp` | build 0 error/0 warning |
| 断言 | `smoke.ps1`：R1 接线已加 VCS 断言并改 actiongen 19→20 | 当前基线 **pass=505 fail=0**（AGENTS §5）；新增只增不减 |
| 数据 | `actions.kdb` 加 `vcs BIT20`；`capability.json` 加 `vcs-object-store` | 34→35；`actiongen_actions=20` |
| 文档 | 103/README/DEVELOPER-GUIDE/52-cli-cheatsheet 同步（实现轮） | `doc_links_check` ok |

---

## 5. 测试与 oracle（本机 git 2.45.2 对拍）

### 5.1 原则与隔离

1. 每个用例一个**独立临时目录 + 独立仓库**；不读用户全局/系统 git 配置。
2. 固定身份、时间、换行、路径分隔符；输出不含绝对临时路径（或用正则替换）。
3. 字节级断言优先；命令文本只断言关键行/前缀，fatal 文本不做全文断言（03 §1.3）。
4. 退出码是契约：默认测我们的 0/1；对拍 git 时另开 `--git-exit-codes`。
5. oracle 可选但**不允许静默跳过**：检测不到 git 时输出 `oracle=skipped reason=git not found`
   并计入报告；有 git 时任一 mismatch 即失败。
6. 幂等性必须测（04 §4.4 的 8 条：init/hash-object/add/commit/status/rev-parse/ref/cat-file）。

**PowerShell 隔离脚本骨架**（照抄 04 §4.3 的实测坑）：

```powershell
$root = Join-Path $env:TEMP ('vcs-test-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root | Out-Null
$env:GIT_CONFIG_GLOBAL = Join-Path $root 'gitconfig'      # 空文件即可
$env:GIT_CONFIG_SYSTEM = Join-Path $root 'gitsystemconfig'
$env:LC_ALL = 'C'; $env:LANG = 'C'
git config --file $env:GIT_CONFIG_GLOBAL user.name 'Oracle'
git config --file $env:GIT_CONFIG_GLOBAL user.email 'oracle@example.com'
$env:GIT_AUTHOR_DATE   = '@1700000000 +0800'
$env:GIT_COMMITTER_DATE = '@1700000000 +0800'
# 每个 git 调用都加：
#   -c core.autocrlf=false -c core.filemode=false -c init.defaultBranch=main --no-pager
try {
    # 用例：绝对路径；二进制输入输出必须 cmd /c 重定向
    # cmd /c "git cat-file tree $oid > tree.bin"
} finally {
    Set-Location $env:TEMP        # 先离开，否则 Windows 偶发"目录正在使用"
    Remove-Item -Recurse -Force $root
}
```

- **PowerShell 5.1 的 cwd 陷阱**：`Set-Location` 不改变 .NET 进程 cwd；`[IO.File]::ReadAllBytes('.git/...')`
  仍按进程 cwd 解析 → 测试脚本一律用**绝对路径**。
- 二进制重定向（`git cat-file -p > out.bin`、`git hash-object -t tree --stdin < in.bin`）
  在 PowerShell 里当文本管道 → 用 `cmd /c "... > ..."`。
- 清理前先离开被删目录。

### 5.2 oracle 对拍矩阵（13 项）

| # | 对比项 | git 侧（隔离环境） | 我们侧 | 判定 |
| --- | --- | --- | --- | --- |
| O1 | blob oid | `git hash-object --stdin` | `vcs hash-object` 的 `sha256=` | 完全相等；同输入多跑两次同值 |
| O2 | blob 内容 | `git cat-file -p <oid>`（`cmd /c` 重定向） | `vcs cat-file -p` | 逐字节 |
| O3 | tree 原始字节 | `cmd /c "git cat-file tree <oid> > t.bin"` | tree payload | 逐字节（含 `40000`） |
| O4 | tree oid | `git add -A && git write-tree`（同文件集/同 mode） | `vcs write-tree` | 相等；sha256 仓直接比 64 hex |
| O5 | tree 序列化 | sha256 仓 `git hash-object -t tree --stdin < tree.bin` | 我们的 tree 字节 | 相等（不依赖共享存储） |
| O6 | commit oid | 固定 env 后 `git commit -m` 或 `git commit-tree` | `vcs commit` | 完全相等（tree/parent/身份/时间/消息含结尾 LF 全同） |
| O7 | commit 序列化 | sha256 仓 `git hash-object -t commit --stdin < c.bin` | 我们的 commit 字节 | 相等 |
| O8 | 对象读取 | `git cat-file -t/-s` | `vcs cat-file -t/-s` | 类型/尺寸相等 |
| O9 | rev-parse | `git rev-parse HEAD` / `HEAD^{tree}` | `vcs rev-parse` | 值相等；退出码按 §4.8 区分 |
| O10 | status 语义 | `git status --porcelain`（简单用例） | `vcs status --porcelain`（后续） | 映射后的 XY 集合相等；不逐字比长格式 |
| O11 | index v2 | git 写的 index → 我们解析；我们写的 index → `git ls-files --stage`/`git status`/`git write-tree` | index codec | mode/oid/path/stage 相等；不比 stat 字节 |
| O12 | stored-zlib | 我们写 `.git` 对象 → `git cat-file -t/-p`；git 写对象 → 我们读（仅 stored） | 对象存储 | 内容逐字节；dynamic 流明确报不支持 |
| O13 | packed 仓库 | 若 fixture 被 pack：先 `mv .pack` 出目录再 `git unpack-objects`（不能 copy） | `vcs` 直接读 | 解包后等价；否则报 packed 提示 |

**不可比较**（写进报告，避免误判）：`.code` 自定义布局、raw vs zlib 的原始文件字节、
默认 SHA-1 仓库 vs 我们的 SHA-256 oid、packed 仓库、index 的原始 stat 字节、
git 的 fatal 文本/颜色/缩写/提示语、`status` 长格式。sha256+stored 组合标 `[需实测]`。

### 5.3 固定测试向量（常量写进单测；04 §4.7 已实测）

| 对象 | 内容/构造 | SHA-1 | SHA-256 |
| --- | --- | --- | --- |
| 空 blob | `"blob 0\0"` | `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391` | `473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813` |
| `a.txt` blob | `"blob 6\0hello\n"` | `ce013625030ba8dba906f756967f9e9ca394464a` | `2cf8d83d9ee29543b34a87727421fdecb7e3f3a183d337639025de576db9ebb4` |
| tree（1 项） | `"100644 a.txt\0"` + 32B blob oid（45 字节） | `44c5e920f510378cf71e08a6c8cedd060370b522`（本地计算，非 git 可验） | `371aac45c3ba401d13c2ce98c9537b4e53c6049b950bf8a33cbc400712d9f4fa`（`git write-tree` 一致） |
| commit（首提交） | `tree <sha256>\nauthor Oracle <oracle@example.com> 1700000000 +0800\ncommitter 同\n\nfirst commit\n`（191 字节） | `4ea7799cb6b120ad85b5492e84732a8c892fba96`（本地计算） | `5e9b71010400c1dbb30a0e1045531046dbcd261278a0cb6fcc3e2e618d685a87`（`git rev-parse HEAD` 一致） |

- SHA-1 的 tree/commit 列**不能**用 `git hash-object -t tree/commit --stdin` 复核：这两段内容内嵌
  32 字节 SHA-256 oid，SHA-1 仓库会做结构校验并拒绝（04 §4.7 注，实测
  `too-short tree object` / `badTreeSha1`）。要验 SHA-1，就用 SHA-1 宽度的 oid 重新序列化，
  或在 SHA-1 仓库里用真实文件跑 O3/O4/O6。
- 固定 commit 的 `191 字节`是 04 实测值；`committer 同` 指
  `committer Oracle <oracle@example.com> 1700000000 +0800\n`；改身份/邮箱/时间/消息任一字节，oid 全变。
- 空树 oid 用算法现算（SHA-256 空树 != SHA-1 空树），不要硬编码 03 的 `4b825dc6…`。

### 5.4 可测断言清单（引用 03 的 P0 ID）

> 03 §3 共 **129 条** P0 断言。实现轮按"先跑通下表约 45 条代表项，再补全 8 命令全量"推进；
> 每条测试名建议直接用 P0 ID（如 `P0.7.1`），失败时能直接回溯文档。
> stdout 文本按 §4.9 映射为 `vcs_*` 断言（如 P0.1.1 的 `Initialized ...` 对应 `vcs_init=ok`），
> 不逐字照抄 git 的提示语；`--git-exit-codes` 只用于退出码对拍。

| 命令 | P0 断言总数 | 本轮必测代表项（P0 ID → 断言要点） |
| --- | --- | --- |
| `init` | 12 | P0.1.1（绝对路径+`/.git/` 输出）/P0.1.4（`-b main` 写 HEAD）/P0.1.5（默认 master）/P0.1.8（骨架存在、无 index——**我们 init 建 index，属自定义偏离，需单列断言**）/P0.1.9（sha256 仓）/P0.1.12（幂等） |
| `hash-object` | 14 | P0.2.1（hello→`ce0136…`）/P0.2.2（空 blob）/P0.2.4（`-w` 后 cat-file 类型/尺寸）/P0.2.5（非仓库不带 `-w` 合法）/P0.2.10（缺文件失败）/P0.2.12（sha256 值） |
| `cat-file` | 14 | P0.3.1（HEAD→commit）/P0.3.4（`-p` 精确 payload）/P0.3.6–3.7（`-e` 存在 0、缺失 1）/P0.3.8（缺失对象 fatal）/P0.3.12（tree 渲染） |
| `rev-parse` | 17 | P0.4.1（HEAD 40/64 hex）/P0.4.4（`--verify -q` 无效=1）/P0.4.6（`--abbrev-ref`）/P0.4.15（unborn HEAD 失败）/P0.4.16（`^{tree}`；R3/R4 后） |
| `status` | 18 | P0.5.1（干净）/P0.5.2（有变更仍 0）/P0.5.3（非仓库失败）/P0.5.8（detached）/P0.5.10（`A `）/P0.5.11（` M`）/P0.5.12（`D `/` D`）/P0.5.13（`??`） |
| `add` | 15 | P0.6.1（新增后 `A `）/P0.6.2（`ls-files --stage` 有 mode/oid/stage）/P0.6.3（`-n` 只打印不落 index）/P0.6.5（pathspec 不匹配失败）/P0.6.7（`-A` 暂存删除） |
| `commit` | 20 | P0.7.1（root 提交摘要 3 行）/P0.7.6（干净仓库 exit 1）/P0.7.8（空消息 exit 1）/P0.7.13（`cat-file -p HEAD` 字段序）/P0.7.14（HEAD 前移）/P0.7.19（非仓库失败） |
| `log` | 19 | P0.8.1（`commit <oid>`/`Author:`/`Date:` 缩进）/P0.8.4（`--format=%H` 新→旧）/P0.8.8（空仓库 exit 128→我们 1/128 模式）/P0.8.9（歧义修订失败） |

**另加 VCS 自有断言**（103 §6.3，smoke 直接用）：

| 断言名 | 检查 | 期望片段 |
| --- | --- | --- |
| `vcs init ok` | `vcs init <tmp>` exit 0 | `vcs_init=ok repo=`（layout/format 字段追加在 `repo=` 之后） |
| `vcs hash deterministic` | 同文件两次 `hash-object` | 两个 `sha256=` 相同、64 hex |
| `vcs hash stored` | `hash-object -w` | `stored=1` 且 `.code/objects/xx/yyyy` 存在 |
| `vcs cat-file type` | `cat-file -t <sha>` | `vcs_type=blob` |
| `vcs cat-file payload` | `cat-file -p` 与源文件逐字节一致 | 无 `vcs_error`；stderr 含 `vcs_cat=ok` |
| `vcs rev-parse unborn` | HEAD 无提交时 `rev-parse HEAD` | exit 1 + `vcs_error: unknown revision` |
| `vcs status untracked` | 空 index 的工作区 | `vcs_status=ok untracked=` ≥1、`vcs_status_line ?? <path>` |
| `vcs unknown subcommand` | `vcs nope` | exit 1 + `vcs_error: unknown subcommand` |

**P0 全覆盖判据**：8 命令 × 129 条逐条映射到测试函数/脚本；不能覆盖的（依赖 pack/网络/GPG/
hooks/rebase 的少数边界）在测试清单标 `deferred:<reason>`，不许静默漏。

### 5.5 负例与健壮性用例（04 §4.8 的落地清单）

1. 信封：缺 type/缺空格/size 非数字/size 与 payload 不符/payload 截断/type 未知 → `-1`，不崩溃。
2. 对象文件：空文件、截断、>64 MiB、header >64 字节 → 明确报错。
3. tree：名字含 `/`/`\0`/`..`、mode 非法、排序错误、oid 长度错 → 拒绝。
4. index：空/截断/count 不符/最后条目无 NUL/checksum 不符/path 含 `..`/绝对/超长 → 拒绝。
5. refs：非法 refname、目录穿越、`.lock` 结尾、并发写同一 ref（第二个报 locked）、symref 循环。
6. 工作区：空文件、二进制、CRLF、UTF-8 名、深目录（>128 拒绝）、symlink/junction（跳过）、只读文件。
7. 环境：仓库不可写、磁盘满、临时文件残留清理、锁文件已存在。
8. 恶意对象：stored zlib LEN/NLEN 不符、adler32 错、解压输出超声明 size（未来 inflate 的 bomb 防护）。

### 5.6 门禁（每轮全绿才算完成）

| 门禁 | 命令 | 通过标准 |
| --- | --- | --- |
| 编译 | `powershell -File ai/code-package/validation/build.ps1` | 0 error / 0 warning |
| 生成表 | `powershell -File ai/code-package/validation/build_gen.ps1` | ok（动作表 20 条 static_assert 全过） |
| 行为 | `powershell -File ai/code-package/validation/smoke.ps1` | **pass=505 fail=0**（AGENTS §5 当前基线；103 §6 的 498→499 是 R1 旧口径）；只增不减 |
| 静态 | `action_diff.py`/`doc_links_check.py`/`capability_check.py`/`help_text_check.py` | actions=20；links ok；capability 35；help ok |
| 工具总门 | `python ai/code-package/tools/tools_check.py` | ok、failed=0 |
| VCS 单测 | `CODE_VCS_TEST=1` 独立编译 + 运行 | 断言全过，exit 0 |
| oracle | 检测 `git --version` 后跑 §5.2 矩阵 | mismatch=0；无 git 时记 skipped（不算失败，但不能宣称 oracle 已验证） |
| 确定性 | 同一 smoke 连跑 3 次 | 输出逐字节一致 |

---

## 6. 风险与「需实测确认」Top 10

> 排序原则：先做**会让对象/OID/引用语义出错**的，再做体验/性能。每项给出验证方法；
> 在实现轮的报告里必须写"实测结果"或"未实测原因"。其余待测项见 01 §7（M1–M17）、
> 04 §6（10 条）、03 §4。

| # | 风险/待确认 | 为什么危险 | 验证方法（本机） | 兜底方案 |
| --- | --- | --- | --- | --- |
| 1 | **stored-zlib + SHA-256 组合未验证** | 04 只在 SHA-1 仓验证 stored 可读；SHA-256 仓可能因 config/索引/校验不同而读不了 | `git init --object-format=sha256`；按 §1.9 写一个 stored blob；`git cat-file -t/-p`；再 `git fsck` | 若不可读：`.git` 布局回退为"仅 SHA-1 互读"，SHA-256 继续用 `.code`/raw；或先实现完整 inflate 后再切换 |
| 2 | **stat 全零 index 的副作用** | 04 §3.5 只实测了 `ls-files/write-tree/status` 可读；git 可能在其它命令里回写 index/刷新 stat，大仓库下 status 每次全量哈希 | 构造 stat 全零 index；连续跑 `git status`、`git diff`、`git commit`、`git fsck`，观察 index 是否被改写/报错/耗时 | 写真实 stat（Windows 上需另测 ctime/mtime/size 语义）；或 `.git` 布局用 L2、默认 `.code` 用 L1，不与 git 混跑 |
| 3 | **Windows rename/替换/占用** | `rename` 不覆盖、只读目标、AV/索引器占用、跨卷失败；ref 更新可能半途失败 | 对下列场景各写用例：目标已存在、目标只读、文件被另一进程打开、目标与临时文件不同卷、进程被杀后残留 `.lock` | POSIX 用 `rename`；Windows 用 `MoveFileExW(REPLACE_EXISTING)` + 短重试；失败保留 `.lock` 并报 `vcs_error`，提供人工解锁说明 |
| 4 | **`commit` 无变化/空消息/冲突的退出码** | 04 未实测 git 2.45 的"无可提交内容"具体码；我们默认 0/1 与 git 1/128 混用会写错断言 | 干净仓库 `git commit -m m`；`git commit -m ""`；手工造 stage>0 后 `git commit`；记录 exit + stderr | 默认 CLI 用 1；`--git-exit-codes` 按实测值映射；测试只断言"失败+关键词" |
| 5 | **非 ASCII/大小写/长路径** | Windows ANSI API vs UTF-8 `std::string`；NTFS 大小写不敏感；>260 字符需 `\\?\`；git 要求路径 UTF-8 NFC | 用中文/emoji 文件名、`A.txt`+`a.txt`、300 字符路径各跑 add/status/checkout（我们）与 git（oracle）；对比 index 中字节 | 文档声明不支持项并报错（AGENTS §8 同款）；R1 保持 UTF-8 字节直通，不做 ACP 转换；长路径按需加前缀 |
| 6 | **64 MiB 上限、内存与流式** | `cat-file -p` 全量读入；大 blob 可能撑爆内存；tree 条目数/目录深度放大 | 生成 64 MiB、64 MiB+1 的对象；测读耗时/峰值内存；`git hash-object` 对流式大文件作对照 | 超限明确报错；`cat-file -p` 改流式（`hash_fd` 已有雏形）；后续轮再评估上限 |
| 7 | **并发写/锁顺序/残留锁** | 两个 `add/commit` 同时跑会互相覆盖 index/ref；git 按 refname 排序加锁，我们尚未实现 | 两进程并发 `add`/`commit`；手工留 `.lock` 再跑；观察是否丢更新/死锁/永久锁死 | R2 起单写者 + 锁失败即报错；多 ref 事务按名排序（R4+）；不自动删活锁，提供 `--unlock` |
| 8 | **reflog / symref / packed-refs 细节** | 行格式、message 折叠、是否同时写 `logs/HEAD` 与 `logs/refs/heads/x`、symref 深度、packed trait/`^` 配对都可能读错 | 03/01 M8–M12：`git update-ref -m "a\nb"` 后看 logs；`git commit` 后看两个日志；`git pack-refs --all` 后看 `packed-refs` 头部/peel 行；构造 symref 环 | reflog 先写单行 sanitize 版本；symref 深度上限 10；packed-refs 推迟（R2 前不支持），检测到只读 loose 缺失时明确报错 |
| 9 | **签名/多行头部的逐字节复原** | `gpgsig`/`mergetag` 的 SP 续行、tag 签名尾部 LF、ident 中 `<>` 边界；差 1 字节签名就验不过、OID 也错 | 对 signed commit/tag 用 `git cat-file commit/tag` 取原始字节；我们的 parser→serializer 往返逐字节 diff；`git verify-commit/tag` 交叉 | R1–R8 **不生成签名**；解析时保留原始字节（`raw` 字段），不做"重组后重签"；签名验证 P3 不做 |
| 10 | **oracle fixture 与 diff/merge 语义偏离** | clone 下来的仓库默认 packed（我们读不了）；rename 检测/merge 无 rename 会让 diff/merge 与 git 不一致 | 若 fixture 被 pack：`mv pack` 后 `git unpack-objects`；对比 `git diff` vs `vcs diff` 在改名/二进制/权限变化上的输出 | 测试 fixture 一律自建 loose 仓库；diff/merge 在 help 写"无 rename 检测"；后续轮再补相似度检测 |

**次级待实测**（不占 Top 10，但实现前应记录）：短 oid 唯一性扫描、`--all` 在空仓库的 log 行为
（03 P0.8.19）、`rev-parse` 把无效参数先打印到 stdout 的怪癖（04 §1.1，不模仿）、
`git status` 在 stat 全零 index 下的回写、目录 fsync 的 Windows 等价物、`core.ignorecase` 行为。

---

## 7. 引用 URL（20 条，均来自四份研究文档）

**对象/引用/包格式（01、02 的直接依据）**

1. Pro Git v2 — Git Internals: Git Objects（blob/tree/commit 构造、头部、zlib、分片）：
   <https://git-scm.com/book/en/v2/Git-Internals-Git-Objects>
2. Pro Git v2 — Git Internals: Git References（refs/HEAD/tags/remotes）：
   <https://git-scm.com/book/en/v2/Git-Internals-Git-References>
3. Pro Git v2 — Git Internals: Packfiles（gc、delta；P2 才用）：
   <https://git-scm.com/book/en/v2/Git-Internals-Packfiles>
4. gitformat-index(5) — index v2/v3/v4 完整布局、排序、扩展：
   <https://git-scm.com/docs/gitformat-index>
5. gitformat-pack(5) — pack/.idx v2、delta 指令、OFS 编码：
   <https://git-scm.com/docs/gitformat-pack>
6. gitformat-signature(5) — commit `gpgsig`/tag in-body 签名、多行头部 SP 续行：
   <https://git-scm.com/docs/gitformat-signature>
7. gitrepository-layout(5) — objects 分片、refs、HEAD、logs、packed-refs 位置：
   <https://git-scm.com/docs/gitrepository-layout>
8. git-update-ref(1) — CAS 三参数语义、reflog 行格式、日志写入条件：
   <https://git-scm.com/docs/git-update-ref>
9. git-symbolic-ref(1) — 符号引用是 `ref: refs/` 开头的普通文件：
   <https://git-scm.com/docs/git-symbolic-ref>

**命令语义与断言（03 §3 的 129 条 P0）**

10. git-init(1) — 骨架、`-b`/`--object-format`/`--ref-format`、重初始化：
    <https://git-scm.com/docs/git-init>
11. git-hash-object(1) — `-t/-w/--stdin/--literally`、oid 一行输出：
    <https://git-scm.com/docs/git-hash-object>
12. git-cat-file(1) — `-t/-s/-e/-p/--batch` 输出协议：
    <https://git-scm.com/docs/git-cat-file>
13. git-rev-parse(1) — `--verify/--short/--abbrev-ref/--show-toplevel` 等模式：
    <https://git-scm.com/docs/git-rev-parse>
14. git-status(1) — `--porcelain[=v1|v2]` 稳定格式、unborn/detached/bare 边界：
    <https://git-scm.com/docs/git-status>
15. git-add(1) — pathspec、`-A/-u/-n/-N/-f/--chmod`、忽略文件：
    <https://git-scm.com/docs/git-add>
16. git-commit(1) — 摘要/`--amend`/`--allow-empty`/`--dry-run`/hook 行为：
    <https://git-scm.com/docs/git-commit>
17. git-log(1) — `--format/--oneline/--graph/-- <path>` 与 unborn/未知修订：
    <https://git-scm.com/docs/git-log>

**哈希/仓库版本/字节级实现依据**

18. `hash-function-transition`（SHA-1→SHA-256：内容差异、`.idx v3`、`loose-object-idx`、
    `gpgsig-sha256`、SHA-1DC）：
    <https://raw.githubusercontent.com/git/git/master/Documentation/technical/hash-function-transition.adoc>
19. `repository-version`（v0/v1 与 extensions 的强制规则：不认识的扩展必须拒绝）：
    <https://raw.githubusercontent.com/git/git/master/Documentation/technical/repository-version.adoc>
20. git 源码 `tree.c`（`base_name_compare`/`df_name_compare`，tree 排序权威实现）：
    <https://raw.githubusercontent.com/git/git/master/tree.c>

> 其余直接引用：`builtin/mktree.c` 的 `write_tree()`（`"%o %s%c"` 字节拼接）、
> `lockfile.h`（`.lock` + `O_CREAT|O_EXCL` + `rename`）、`usage.c`（128/129 来源）、
> RFC 1950/1951（zlib/deflate）、puff.c（最小 inflate）见 01 §8 与 04 §7 的完整清单；
> 本机实测记录见 04 §5，命令边界见 03 §2/§4。

---

**维护说明**：本文只新增 `ai/kb/29-git-internals-kb.md`，未改其他文件，未执行 git 操作。
每轮实现后更新：§3.1 现状快照、§3.7 风险状态、§5 的实测断言数、§6 的待测状态。
本文已与 103 校正轮（§9，2026-12-01）对齐；若 103 后续再变，以 103 §9 与本文 §4 的字节格式
共同为准，冲突时先查 §7 的 git 官方格式文档。`AGENTS.md` §5 的 code 包基线已从 498 涨到 505，
103 §6 的 498→499 是 R1 接线前口径，测试目标以 AGENTS 当前值为准。

