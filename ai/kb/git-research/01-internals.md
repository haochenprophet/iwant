# 01 Git 内部格式：对象 / 索引 / 引用 / 打包（官方文档研究）

> 任务：`task-91`（后台研究 1：git 官方文档与对象/索引/引用格式）。
> 定位：为 C++ 侧实现 Git 对象库（读写 loose object / index / refs / pack）提供**可直接照抄的字节格式与算法**。
> 范围：只讲 git 自身磁盘格式；**不**涉及 iwant 代码，**不**涉及传输协议（protocol v0/v2）细节。
> 版本基线：`git.git` master（2026-12 抓取）+ Pro Git 2nd edition（`progit2` main）。
> 证据等级标注：
> - `[规范]` = git-scm 官方 man/format 文档（`gitformat-*`、`git-*.html`）；
> - `[书]` = Pro Git 第 10 章 Git Internals 原文；
> - `[源码]` = git.git master 源码（用于文档未写死的字节细节）；
> - `[需实测确认]` = 文档未覆盖或存在多版本差异，需在本机 git 上验证（见 §7）。
>
> 引用编号 `[R1]…[R22]` 见 §8；文中"官方 docs"默认指 git-scm.com/docs。

---

## 0. 一页速览（给实现者的 12 条硬结论）

| # | 结论 | 证据 |
| --- | --- | --- |
| 1 | 对象 ID = `H("<type> <size>\0" + payload)`，`size` 是 payload 字节数的**十进制 ASCII**，`H` 为仓库哈希（SHA-1 或 SHA-256） | [R2] §Object Storage、[R21] |
| 2 | loose 对象文件内容 = `zlib_deflate(头部+payload)`（RFC1950 zlib 流，不是 raw deflate）；**文件名即 ID**，无额外元数据 | [R2]、[R4] |
| 3 | 路径分片：`objects/<ID 前 2 个 hex>/<剩余 hex>`；SHA-1 为 38 字符文件名，SHA-256 为 62 字符 | [R2]、[R20] |
| 4 | tree 条目字节 = `<mode 八进制 ASCII> SP <name> NUL <raw_oid>`；**目录 mode 写作 `40000`（无前导 0）** | [R24]（`write_tree`）、§2.2 |
| 5 | tree 条目排序不是纯 memcmp：**目录名虚拟以 `/` 参与比较**（`base_name_compare`），所以 `foo.txt` 排在目录 `foo/` 之前 | [R23]、§2.2 |
| 6 | commit/tag 是纯文本：`key SP value LF` 头部若干行 + 空行 + message；多行头部（gpgsig/mergetag）后续行以 **SP 前缀**续行 | [R10]、§2.3 §2.4 |
| 7 | index 文件 = `DIRC` + u32 版本(2/3/4) + u32 条目数 + 排序条目 + 扩展 + 尾部 hash | [R6] |
| 8 | index 条目排序 = **路径字节 memcmp**（无目录虚拟 `/`、无大小写折叠），同名按 stage；这与 tree 排序规则**不同** | [R6]、§4 |
| 9 | index v2 条目固定头 62 字节（SHA-1），路径 NUL 结尾并把"整个条目长度"补齐到 8 的倍数；v3 多 2 字节扩展 flags；v4 路径前缀压缩且**无填充** | [R6]、§4.2 §4.4 |
| 10 | refs：loose 文件 = `hex + LF`；`HEAD` 为符号引用 `ref: refs/heads/<name>\n`；`packed-refs` 覆盖未 loose 的 ref；**loose 优先** | [R3]、[R17]、[R20]、§5 |
| 11 | reflog 行 = `<old-hex> SP <new-hex> SP <committer ident>[TAB <message>]LF`，存 `logs/<ref>`（HEAD 存 `logs/HEAD`） | [R16]、§5.4 |
| 12 | pack 对象头 varint：首字节 `1+3+4` 位（MSB 续位/3 位类型/4 位 size 低段），后续每字节 7 位向高位拼接；`.idx v2` = magic + fanout[256] + 排序 oid + CRC32 表 + 32 位偏移表(MSB→64 位大偏移表) + 双 checksum | [R7]、§6 |

实现优先级建议（C++ 层）：

1. **P0 读**：loose object 解压/解析四类对象、HEAD + loose ref 解析、index v2 读。
2. **P1 写**：loose object 写（临时文件+rename）、index v2 写、ref 原子更新 + reflog。
3. **P2**：`.idx v2` 查找 + pack 读（含 OFS/REF delta 链）、`packed-refs`。
4. **P3**：index v4、commit-graph、SHA-256 兼容仓（`extensions.objectFormat`）。

---

## 1. 对象模型与对象 ID

### 1.1 通用对象头部（所有对象一致）

```
object := header payload
header := <type-ascii> SP <size-ascii-decimal> NUL
payload := <size 字节的原始内容>
```

- `<type-ascii>` ∈ `blob` | `tree` | `commit` | `tag`（小写、无空格）。
- `<size-ascii-decimal>` = payload 的字节数，**纯十进制 ASCII、无前导零、无符号**；不含头部自身长度。
- 对象 ID = `H(header || payload)`（对**未压缩**字节哈希）。
- 该头部只存在于"计算 ID"和"loose 对象解压后"的场景；**pack 内不存该头部**，由 pack 条目的 type/size 重建（见 §6.1）。`[规范]`[R7] §Object encoding 原话：packed objects 不带 type/size/NUL 前缀，但计算 ID 时"reconstructing it from the type and length as needed"。

### 1.2 计算对象 ID（可直接照抄）

```text
fn object_id(type, payload) -> Oid:
    header = type + " " + decimal(payload.size()) + "\0"
    raw    = header + payload
    return H(raw)          // H = SHA-1 或 SHA-256，按仓库 objectFormat
```

C++ 注意：

- `size` 必须用 `uint64`/`size_t` 计算并十进制打印；不要用 32 位 int（大 blob > 2 GiB）。
- 计算 ID 时**不要**把 zlib 压缩字节纳入；压缩只是一层存储编码。
- 头部里的 NUL 是 1 个 0x00 字节，**不是**字符串结尾的可选物。

### 1.3 loose 对象存储、路径分片、zlib

```
文件内容 := zlib_compress( header || payload )     // RFC1950：zlib 2 字节头 + deflate + adler32
文件路径 := $GIT_OBJECT_DIRECTORY/<ID.hex[0:2]>/<ID.hex[2:]>
```

- `[书]`[R2] 用 Ruby 逐步演示：`header = "blob #{content.bytesize}\0"`，`store = header+content`，`sha1 = SHA1(store)`，`Zlib::Deflate.deflate(store)`，路径 `objects/` + `sha1[0,2]` + `/` + `sha1[2,38]`。
- `[规范]`[R20]：`objects/[0-9a-f][0-9a-f]` —— "splayed over 256 subdirectories using the first two characters of the sha1 object name"。SHA-1 时文件名 38 个 hex 字符；SHA-256 时 62 个（由 ID 长度决定）。
- zlib 的选型是**zlib 容器格式**（RFC1950），不是 gzip（无 gzip 头），也不是裸 deflate（换实现时若用 raw deflate 会与 git 不兼容）。

### 1.4 对 C++ 实现的约束 / 算法

**写 loose 对象**：

```text
1. raw = header+payload; id = H(raw)
2. path = objdir + "/" + id.hex[0:2] + "/" + id.hex[2:]
3. if (path 已存在) return id;            // 内容寻址：同内容必同文件，无需覆盖
4. 同目录建临时文件（O_CREAT|O_EXCL, 名字带 pid/计数器）;
   zlib deflate 写入（chunk 4~64 KiB，勿一次性缓冲大 blob）;
   fflush + fsync + fclose（任一失败都删除临时文件并报错）;
5. rename(tmp, path)（同目录 rename 原子）;
6. mkdir(objdir + "/" + id.hex[0:2]) 需先做、且 EEXIST 视为成功。
```

**读 loose 对象**：

```text
1. 读文件（可流式），zlib inflate 到缓冲区（或流式回调）;
2. 找第一个 0x00：之前是 header，之后是 payload;
3. header 按第一个 SP 切成 type / size-string；type 必须命中四种之一;
4. strtoull(size-string) 校验：无符号、无前导 0、payload.size == 声明值;
5. 可选校验 H(header||payload).hex == 路径推出的 ID;
6. inflate 必须恰好以 Z_STREAM_END 结束（后面不应还有字节）。
```

**错误处理约束**：

- 声明 size 与实际解压量不一致 → 报错，不得截断/补齐。
- 为防 zlib 炸弹：inflate 输出达到声明 size 后仍继续输出 → 立刻报错。
- 路径只允许严格小写 hex；不要接受大写或 `./`（避免目录穿越）。

---

## 2. 四类对象的确切字节格式

### 2.1 blob

```
payload := 任意字节串（可为空）
```

- 无内部结构；文件名/权限/路径**不在** blob 里（由 tree 记录）。`[书]`[R2]
- 空 blob 的 payload 长度 0，头部为 `"blob 0\0"`。
- 常见测试向量（`echo -n` 无换行，`[书]`[R2] 实测值）：
  - `""` → `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391`（SHA-1，众所周知的空 blob）
  - `"what is up, doc?"` → `bd9dbf5aae1a3862dd1526723246b20206e5fc37`
  - `"test content\n"`（echo 带换行）→ `d670460b4b4aece5915caf5c68d12f560a9fe3e4`

### 2.2 tree：条目字节 + 排序规则

tree 的 payload = 0..N 个条目直接拼接（**条目之间无分隔符、末尾无换行**）：

```text
entry   := mode SP name NUL oid
mode    := 八进制 ASCII，无前导 0（规范写法：40000 / 100644 / 100755 / 120000 / 160000）
name    := 单个路径分量，不含 0x00、不含 '/'
oid     := raw 字节（SHA-1 = 20 字节；SHA-256 = 32 字节），不是 hex
```

`[源码]`[R24] `builtin/mktree.c::write_tree()` 是权威写法，直接给出字节拼接：

```c
strbuf_addf(&buf, "%o %s%c", ent->mode, ent->name, '\0');   // "%o" = 无前导零八进制
strbuf_add(&buf, ent->oid.hash, repo->hash_algo->rawsz);    // raw oid，长度随哈希
```

合法 mode（`[书]`[R2] 只列了前三个，其余见 `[源码]`/`[规范]` 模式语义）：

| mode(八进制) | 类型 | 说明 |
| --- | --- | --- |
| `40000` | tree | 子目录（注意：树对象里写 5 位，index 里是 32 位二进制） |
| `100644` | blob | 普通文件 |
| `100755` | blob | 可执行文件 |
| `120000` | blob | 符号链接（payload 是链接目标路径文本） |
| `160000` | commit | gitlink / submodule（指向某个 commit） |

**tree 条目排序规则（与 index 不同，务必分开实现）**

排序函数就是 `[源码]`[R23] `tree.c::base_name_compare()`：

```c
int base_name_compare(name1, len1, mode1, name2, len2, mode2) {
    len = min(len1, len2);
    cmp = memcmp(name1, name2, len);
    if (cmp) return cmp;
    c1 = name1[len]; c2 = name2[len];              // 至少一方已到名字末尾
    if (!c1 && S_ISDIR(mode1)) c1 = '/';           // 目录名虚拟补 '/'
    if (!c2 && S_ISDIR(mode2)) c2 = '/';
    return (c1 < c2) ? -1 : (c1 > c2) ? 1 : 0;
}
```

要点：

1. 先按公共前缀 **memcmp（unsigned char 语义）**，无 locale、无大小写折叠。
2. 前缀相同时，短名的"下一个字符"取 **虚拟终止符**：目录取 `'/'`(0x2f)，非目录取 `'\0'`(0x00)。
3. 推论（可直接当单测用例）：
   - `foo`(blob) vs `foo.txt`(blob)：`'\0' < '.'` → `foo` 在前；
   - `foo`(tree) vs `foo.txt`(blob)：`'.' < '/'` → `foo.txt` 在前，目录 `foo` 在后；
   - 大小写按 ASCII 字节序：`Z`(0x5a) < `a`(0x61)。
4. 同一 tree 内不允许出现重名条目；目录与同名文件冲突的 tree 属"损坏对象"（`[R23]` 的 `df_name_compare` 专为 diff 场景把二者视为相等）。
5. 该规则在 Pro Git 中未展开；官方 docs 只在 `[R21]` 反面提到"tree objects whose paths are not sorted correctly"属于损坏对象，说明排序是强约束。**（精确比较函数以 [R23] 源码为准，建议 §7 实测确认一次。）**

tree 的示例（`[书]`[R2] 里 `cat-file -p` 的渲染，不是原始字节）：

```text
100644 blob a906cb2a4a904a152e80877d4088654daad0c859      README
100644 blob 8f94139338f9404f26296befa88755fc2598c289      Rakefile
040000 tree 99f1a6d12cb4b6f19c8655fca46c3ecf317074e0      lib
```

注意 `cat-file -p` 会**补成 6 位** `040000`、并缩进对齐；**原始 tree 字节里是 `40000`**（`%o` 无前导零）。这是实现时最常见的坑。

### 2.3 commit

payload 是纯文本（`[规范]`[R10] 的签名示例给出了完整对象内容）：

```text
tree <hex-oid> LF
parent <hex-oid> LF          （0..N 行；0 个 = 根提交；第 1 个 = 主线父）
author <ident> LF
committer <ident> LF
[encoding <charset> LF]      （可选，仅当非 UTF-8 提交信息时写入）
[gpgsig <armor 首行> LF]     （可选；后续行统一以 SP 前缀续行，见 [R10]）
[mergetag <...> LF]          （可选；合并已签名 tag 时整块嵌入，多行 SP 续行）
LF                            （头部结束的空白行，必须存在）
<commit message 原始字节>     （可含任意字节；通常以 LF 结尾）
```

`ident` 标准格式（"standard Git committer ident format"，`[R16]`）：

```text
<name> SP '<' <email> '>' SP <unix-epoch-seconds> SP <±HHMM>
例：C O Mitter <committer@example.com> 1465981006 +0000
```

要点：

- 时间戳是**秒级 Unix 时间，可有负值历史**；时区是 `+0800` 形式（不是 `+08:00`）。author/committer 时间可不同。
- 头部键名顺序：git 写入顺序为 `tree`、若干 `parent`、`author`、`committer`，之后是可选/扩展头（`encoding`、`gpgsig`、`mergetag` 等）。**解析时建议按 "key SP value" 逐行解析，不依赖顺序**（fsck 才严格校验）。
- 多行头部规则（`[规范]`[R10]）：第二行起每行以 **一个 SP** 开头表示续行；连"原本的空行"也表现为一行只有 SP。构造 gpgsig 时必须逐行加 SP，否则对象损坏。
- commit message 与签名的边界：`gpgsig` 之后才是 `LF` + message；无签名时 `committer`/`encoding` 行后直接 `LF`。
- 空 message 合法（只有一个 `LF` 分隔行，其后为空）。

### 2.4 tag

```text
object <hex-oid> LF
type <commit|tree|blob|tag> LF
tag <tag-name> LF
tagger <ident> LF           （个别极老 tag 可能缺，解析时应容错；离线 fsck 可能告警）
LF
<tag message 原始字节>
[-----BEGIN PGP SIGNATURE----- ... -----END PGP SIGNATURE-----]   （注解 tag 的签名直接内嵌在 message 之后）
```

`[规范]`[R10] Tag signatures 节给出完整示例：`object/type/tag/tagger` + 空行 + message + 签名块；payload 是"未签名 tag 对象"，签名**追加**在对象末尾（不是头部字段）。

- `type` 是被打标签对象的类型，常见 `commit`，也可以是 `tree`/`blob`/`tag`（`[书]`[R3] 提到 Linux 内核仓库有指向 tree 的 tag、git 仓库有指向 blob 的公钥 tag）。
- lightweight tag 不是对象，只是 `refs/tags/<name>` 文件（见 §5）。

### 2.5 签名嵌入对比（实现解析时必须识别）

| 对象 | 签名位置 | 签名的 payload | 证据 |
| --- | --- | --- | --- |
| commit | 头部字段 `gpgsig`（多行 SP 续行） | 去掉 `gpgsig` 字段后的 commit 对象字节 | [R10] |
| tag | message 之后的 in-body armor 块 | 去掉 in-body 签名后的 tag 对象字节（含尾部 LF 处理，见下） | [R10] |
| mergetag | commit 头部字段 `mergetag`，含整个 tag 对象 | 该 tag 的 payload | [R10] |

**[需实测确认]**：tag 签名 payload 的"末尾 LF 处理"细节（签名块前是否保留一个 LF、tag payload 是否以 LF 结束）在 [R10] 只有示例没有形式化描述；`git verify-tag` 行为需实测。commit 的 signed payload 同样建议用 `git cat-file commit` 去掉 `gpgsig` 后重算验证。

### 2.6 对 C++ 实现的约束 / 算法

**解析 tree（可照抄）**：

```text
parse_tree(payload):
  pos = 0; entries = []
  while pos < payload.size:
    sp = find_byte(payload, pos, ' ')        // mode 与 name 之间
    nul = find_byte(payload, sp+1, 0)        // name 结束
    mode = parse_octal(payload[pos..sp))     // 无前导 0；拒绝 8/9 字符
    name = payload[sp+1..nul)                // 不得含 '/'
    oid  = payload[nul+1 .. nul+1+rawsz)
    if (oid 越界) error
    pos = nul + 1 + rawsz
  // 校验：mode ∈ 上表；name 非空；名字互不相同；
  // 若要求严格：校验 entries 满足 base_name_compare 单调递增
```

**写 tree（可照抄）**：

```text
1. 收集 (mode, name, raw_oid)
2. 用 base_name_compare 排序（不要用 std::sort 默认 string 比较！）
3. payload = concat( to_octal_no_leading_zero(mode) + " " + name + "\0" + raw_oid )
4. 以 type="tree" 写 loose object（§1.4），得到 tree oid
```

**解析 commit/tag（可照抄）**：

```text
parse_header(payload):
  pos = 0; headers = []
  while true:
    eol = find_byte(payload, pos, '\n'); if (eol < 0) error("unterminated header")
    line = payload[pos..eol)
    if (line.empty) { pos = eol+1; break }          // 空行 = 头结束
    if (line[0] == ' ') {                            // 续行，追加到上一个 header value
       headers.back().value += "\n" + line[1..]
    } else {
       sp = line.find(' '); if (sp < 0) error
       headers.push({key: line[0..sp), value: line[sp+1..]})
    }
    pos = eol+1
  msg = payload[pos..)
```

- 续行重组时**去掉**每行开头的 1 个 SP；原始字节 = `key + " " + value(多行以 "\n"+行内 SP 重建)`，写回时须能逐字节复原（签名验证依赖字节级复原）。
- `tree`/`parent` 的 value 必须恰好 `hexsz` 个 hex；`author`/`committer`/`tagger` 按 §2.3 ident 解析（注意 name 可含 `<`，应从**最后一个** `<` 前取 name、从最后一个 `>` 后取时间与时区，或以 `>` 后两个 token 反向解析——**[需实测确认]** git 的精确解析边界）。
- 绝不把 commit message 当 C 字符串（可能含 NUL/任意字节，虽然规范实践禁止 NUL；解析应长度驱动）。

---

## 3. SHA-1 与 SHA-256（hash-format 差异）

### 3.1 相同点

- 对象**逻辑格式完全不变**：同样 `<type> <size>\0<payload>`、同样的 tree/commit/tag 文本结构、同样 zlib、同样 pack 布局。
- 只是 `rawsz` 从 20 变 32、hex 长度从 40 变 64；所有"对象 ID"字段、checksum、fanout 表项仍为对应长度的原始 hash 字节。`[规范]`[R6][R7] 首段均明确："In a repository using the traditional SHA-1 ... Similarly, in SHA-256 repositories, these values are computed using SHA-256."

### 3.2 不同点（关键：内容也会变）

`[规范]`[R21] 的表述是分水岭：

> The SHA-256 content of an object is the same as its SHA-1 content, except that objects referenced by the object are named using their SHA-256 names instead of SHA-1 names. Because a blob object does not refer to any other object, its SHA-1 content and SHA-256 content are the same.

即：

| 对象 | SHA-1 内容 == SHA-256 内容？ |
| --- | --- |
| blob | 是（payload 相同） |
| tree | 否（每个条目的 raw_oid 变成 32 字节） |
| commit | 否（tree/parent/mergetag 里嵌的 oid 都是 32 字节） |
| tag | 否（object 字段 oid 变成 32 字节） |

所以**同一逻辑快照在两种仓库里 tree/commit/tag 的 ID 必然不同**，不能跨格式复用；只有 blob 可复算。

### 3.3 仓库标识与扩展

```ini
[core]
    repositoryFormatVersion = 1
[extensions]
    objectFormat = sha256
    compatObjectFormat = sha1      # 可选：双格式兼容仓
```

`[规范]`[R21][R22]：format v1 + `extensions.*`；不认识扩展的旧 git 必须拒绝操作（`repository-version` 文档要求"operation MUST NOT proceed"）。这是 C++ 实现读仓库时**第一步**要做的检查。

### 3.4 双格式兼容（只有 compatObjectFormat 仓需要）

- `.idx` 升级为 **v3**：签名/版本后带"格式数量=2"，每种格式各自有"缩短名表 + 全长名表(pack order) + 名序→pack 序映射 + 偏移表"，只有主格式的表包含 CRC32 表；尾部为 pack 的主哈希 checksum + idx 主哈希 checksum。`[规范]`[R21] §Pack index 有完整字段序列。
- `$GIT_OBJECT_DIR/loose-object-idx`：文本文件，每行 `"<sha256-hex> SP <sha1-hex> LF"`，**不排序**；用 `loose-object-idx.lock`（`O_CREAT|O_EXCL`）串行化，追加写。
- 转换/翻译表算法：先按 SHA-1（或 SHA-256）在 idx 里二分 → 用"名序→pack 序"映射找到同一对象 → 读另一格式的全长名表。`[R21]` §Translation table。
- 签名：commit 增加 `gpgsig-sha256`，tag 增加 `gpgsig`/`gpgsig-sha256` 头部字段。`[R21]`

### 3.5 对 C++ 实现的约束

1. **禁止硬编码 20/40**。设计 `struct ObjectId { unsigned char raw[32]; uint8_t algo; }` + `rawsz()/hexsz()`，所有解析长度从仓库配置推导（git 自身也是用 `repo->hash_algo->rawsz` 取代字面 20，`[源码]`[R24]）。
2. 仓库格式探测：读 `.git/config` 的 `core.repositoryFormatVersion` 与 `extensions.objectFormat/refStorage`；v1 + 未知扩展 → 明确报"不支持"而非猜。
3. 双格式仓的 `.idx v3`、`loose-object-idx` 属 P3；先只支持单格式（SHA-1 默认 / SHA-256 单格式）。
4. 写对象时的"引用字段长度"必须用 rawsz；从 SHA-1 仓复制的对象 ID 不能直接塞进 SHA-256 tree。
5. `[需实测确认]`：SHA-256 空 blob 的 ID 值、SHA-256 仓里 `packed-refs`/reflog 使用 64 hex（推断，需实测）、以及 SHA-256 仓默认写 `.idx v2` 还是 `v3`（transition 文档面向 compat 仓描述 v3；单格式 SHA-256 仓的实际 idx 版本需实测）。

---

## 4. index（staging area，`$GIT_DIR/index`）

### 4.1 总体布局（v2 为主，v3/v4 差异另注）

```text
index := header entries extensions trailer
header := "DIRC" u32be version(2|3|4) u32be entry_count        // 12 字节
entries := entry * entry_count                                 // 见 4.2，已排序
extensions := (4-byte signature u32be size data)*             // 可 0 个
trailer := H(前面所有字节)                                      // SHA-1=20B / SHA-256=32B
```

`[规范]`[R6]：所有多字节整数网络序（big-endian）；trailer 是"Hash checksum over the content of the index file before this checksum"。

### 4.2 条目（v2 标准布局）

固定头字段（顺序即字节序，全部 u32be，oid 为 raw 字节）：

| # | 字段 | 字节 | 说明 |
| --- | --- | --- | --- |
| 1 | ctime seconds | 4 | stat 的 ctime |
| 2 | ctime nanoseconds | 4 | |
| 3 | mtime seconds | 4 | |
| 4 | mtime nanoseconds | 4 | |
| 5 | dev | 4 | stat |
| 6 | ino | 4 | stat |
| 7 | mode | 4 | 见下（**二进制位域**，不是 ASCII） |
| 8 | uid | 4 | stat |
| 9 | gid | 4 | stat |
| 10 | file size | 4 | stat 的 on-disk size，截断到 32 位 |
| 11 | object id | H | raw oid（SHA-1 20 / SHA-256 32） |
| 12 | flags | 2 | 见 4.3 |

→ SHA-1 时固定头 **62 字节**（10×4 + 20 + 2），SHA-256 时 **74 字节**（10×4 + 32 + 2）。

之后是：

- v2/v3：`path`（相对仓库根的路径，`/` 分隔，无前导 `/`，禁止 `.`/`..`/`.git` 分量与结尾 `/`）+ NUL 结尾 + **填充 1..8 个 NUL，使整个条目长度是 8 的倍数**（NUL 结尾那 1 字节包含在填充里）。`[规范]`[R6]
- v4：无填充；路径 = 变宽整数 N + NUL 结尾的后缀 S；`path = prev_path[0 .. len(prev_path)-N] + S`（首个条目的 prev 为空串）。`[规范]`[R6]

mode 位域（`[规范]`[R6] 原文）：

```text
bit 31..16 : must be zero (16-bit unused)
bit 15..12 : 4-bit object type: 1000(bin)=regular file, 1010=symlink, 1110=gitlink
bit 11..9  : must be zero (3-bit unused)
bit 8..0   : 9-bit unix permission: 0755 / 0644（symlink、gitlink 为 0）
例：普通文件 0644 → 0b1000_000_110_100100 = 0x81A4
    普通文件 0755 → 0x81ED；符号链接 → 0xA000；gitlink → 0xE000
```

排序（`[规范]`[R6]）：

> Index entries are sorted in ascending order on the name field, interpreted as a string of unsigned bytes (i.e. memcmp() order, no localization, no special casing of directory separator '/'). Entries with the same name are sorted by their stage field.

**与 tree 排序的区别（高频坑）**：index 用**原始路径全串 memcmp**（`'/'` 是普通 0x2f），没有"目录虚拟补 `/`"规则；多个 stage 时同 path 连续、按 stage 升序。C++ 里必须准备两个比较器：

```cpp
bool index_less(path1, stage1, path2, stage2) {   // memcmp 整串；相等再比 stage
    int c = memcmp(path1.data(), path2.data(), std::min(path1.size(), path2.size()));
    if (c) return c < 0;
    if (path1.size() != path2.size()) return path1.size() < path2.size();
    return stage1 < stage2;
}
bool tree_less(name1, mode1, name2, mode2) { /* base_name_compare，见 §2.2 */ }
```

### 4.3 flags 与扩展 flags

v2 起的 16-bit `flags`（高位在前，`[规范]`[R6]）：

| 位 | 名称 | 说明 |
| --- | --- | --- |
| 15 | assume-valid | `git update-index --assume-unchanged` |
| 14 | extended | 1 = 后面多一个 16-bit 扩展 flags 字段；**v2 必须为 0** |
| 13..12 | stage | 0/1/2/3（合并冲突 stage 1..3） |
| 11..0 | name length | < 0xFFF 时精确；`0xFFF` 表示"名字长度 ≥ 0xFFF，需扫描到 NUL" |

v3+ 扩展 flags（仅当 extended=1 时存在，16-bit 高位在前）：

| 位 | 名称 |
| --- | --- |
| 15 | reserved |
| 14 | skip-worktree（sparse-checkout） |
| 13 | intent-to-add（`git add -N`） |
| 12..0 | must be zero |

### 4.4 v4 路径前缀压缩与变宽整数

- N 的编码**与 pack 的 OFS_DELTA offset 编码相同**（`[规范]`[R6] 明示 "the same encoding as the offset is encoded for OFS_DELTA pack entries"，`[规范]`[R7] §Offset encoding）：

```text
decode (n 字节，每字节 7 位，最高位=续位):
  value = Σ (byte_i & 0x7f) << (7*i)  +  Σ_{j=1..n-1} 2^(7*j)
等价迭代（git 实现写法）：
  c = *p++; value = c & 0x7f;
  while (c & 0x80) { value += 1; c = *p++; value = (value << 7) + (c & 0x7f); }
```

- 语义：N = 要从"前一个路径"尾部**删掉**的字节数；S = 追加的 NUL 结尾后缀。首个条目视前一路径为空串。
- v4 条目无 8 字节对齐填充，是省空间/提速的关键；`[规范]`[R6] 的 `git-update-index --index-version 4` 可生成，便于实测（`[R13]` 称 v4 在大仓可省 30%~50% 体积）。

### 4.5 扩展（extensions）

`[规范]`[R6] 的通用规则：`4-byte signature + u32be size + data`；**首字节 'A'..'Z' = 可选，可不认识就跳过；小写 = 必须理解，否则必须拒绝该 index**。

| signature | 必需？ | 用途/要点 |
| --- | --- | --- |
| `TREE` | 可选 | cache-tree：加速 `write-tree`；每个节点 = NUL 结尾路径分量 + 十进制 entry_count(可 -1=invalid) + SP + 十进制子树数 + LF + [tree oid]；前序/深度优先 |
| `REUC` | 可选 | resolve-undo：NUL 结尾 path + 3 个八进制 mode（缺失=0）+ 至多 3 个 oid |
| `link` | **必需** | split index：共享 index 的 hash + ewah 删除位图 + ewah 替换位图 + 被替换/新增条目 |
| `UNTR` | 可选 | untracked cache |
| `FSMN` | 可选 | fsmonitor cache（version 1/2） |
| `EOIE` | 可选 | End of Index Entry：u32 条目区结束偏移 + 对"(sig,size)"序列的 hash；**必须最后写**，便于跳过全部条目直接定位扩展 |
| `IEOT` | 可选 | Index Entry Offset Table：u32 version=1 + (u32 offset, u32 count)*，供多线程解析 |
| `sdir` | **必需** | sparse index：cone 模式下的目录条目（mode `040000`、带 skip-worktree、路径以 `/` 结尾） |

### 4.6 对 C++ 实现的约束 / 算法

**读 index**：

```text
1. 读全文件（或 mmap）; size >= 12 + hashsz 否则报错
2. sig=="DIRC"、version∈{2,3,4}、count
3. pos=12; prev_path=""
   for i in 0..count:
     if v4: N=decode_varint(); S=read_nul_string(); path=prev_path[0:len-N]+S
     else: 读固定头 62/74 字节; 读 NUL 结尾 path; pad 到条目长为 8 的倍数
     校验 flags.name_len（!=0xFFF 时须等于 path.size()）
     if flags.extended: 读 2 字节扩展 flags（v2 出现即报损坏）
     prev_path = path
4. 从 pos 到 size-hashsz 解析扩展：sig+size 边界检查；小写未识别→拒绝
   （EOIE 若存在可用于校验"条目区结束偏移"）
5. 校验 trailer：H(file[0..size-hashsz)) == 末尾 hashsz 字节
```

**写 index（v2 最小实现）**：

```text
1. 条目按 index_less 排序（memcmp 全路径，同名按 stage）
2. 逐条写：固定头（mode 用位域编码；stat 字段可填 0 但会触发后续 refresh 语义问题）+
   path + NUL + 填充 NUL 到 8 字节倍数
3. 写扩展（可只写 TREE，或都不写；EOIE 若写则放最后）
4. 写 trailer H(前面所有字节)
5. 原子替换：$GIT_DIR/index.lock（O_CREAT|O_EXCL）→ 写 → fsync → rename 为 index
```

**其它约束**：

- `[需实测确认]`：stat 字段全 0 时 git 的容忍度（大概率会被判定为"racy/unmerged"而要求 refresh；写 index 的实用做法是照抄原条目的 stat 或调用 refresh 语义）——建议实测 `git status` 结果。
- split index / sparse index / untracked cache / fsmonitor 在 P3 再支持；**不认识小写扩展就应报错**，不要静默忽略。
- 读 v4 时注意条目**无对齐**，任何"按 8 对齐扫描"的假设都会解析失败。

---

## 5. refs、HEAD 符号引用、reflog

### 5.1 loose ref

```
路径 := $GIT_DIR/<refname>        // 如 .git/refs/heads/master
内容 := <hex-oid> LF              // 40 或 64 个 hex 字符 + 换行
```

- `[书]`[R3] 用 `echo <sha1> > .git/refs/heads/master` 演示；实际应通过 `git update-ref` 更新（原子 + 校验 old 值）。
- refname 命名空间：`refs/heads/`（分支 tip=commit）、`refs/tags/`（任意对象；注解 tag 指向 tag 对象，轻量 tag 直接指向 commit）、`refs/remotes/`（远端跟踪，只读语义）、`refs/replace/`、`refs/notes/` 等。`[规范]`[R20]
- `[需实测确认]`：loose ref 文件尾部是否允许额外空白/垃圾（git 读取时的宽容度）。实现上建议严格：`hexsz` 个 hex + 可选单个 LF。

### 5.2 packed-refs

`[规范]`[R20]：`packed-refs` 记录与 `refs/` 相同的信息，"more efficient way"；`[规范]`[R18]：把 heads/tags 打包进单文件，**缺失于 `refs/` 目录的 ref 才去 packed-refs 查**；后续更新总会写回 loose 文件。

文件格式（`[源码旁证]`旧版 refs.c 的注释 + 现代 packed-refs 实现约定，**行序/头部 trait 需实测确认**）：

```text
# pack-refs with: peeled fully-peeled sorted LF     // 头部注释行；trait 声明该文件的能力
<hex-oid> SP <refname> LF                           // 按 refname 排序（声明 sorted 时）
^<hex-peeled-oid> LF                                // 紧跟上一行：注解 tag 解引用后的 oid（peeled）
```

- `peeled` / `fully-peeled`：表示"能 peel 的都 peel 了"；`sorted` 表示可按 refname 二分查找。`[需实测确认]`：现代 git 写出的 trait 组合（一般三者都有）。
- 符号 ref **不会**被 pack（`[规范]`[R18] 的 `--all` 说明）。
- 解析顺序（重要）：**loose 优先于 packed**；即先看 `.git/<refname>` 文件，存在则以它为准，否则查 `packed-refs`。`[规范]`[R18]
- `[需实测确认]`：packed-refs 中 `^` 行与上一行严格配对、且 peel 只对 tag 出现——实现时按"以 ^ 开头的行归属上一 ref"处理，遇到异常即报错。

### 5.3 HEAD、符号引用与解析顺序

- `[书]`[R3]：正常状态 `.git/HEAD` 内容 `ref: refs/heads/master`；detached HEAD 时内容是裸 `<sha1>`。
- `[规范]`[R17]：符号引用是普通文件，内容**以 `ref: refs/` 开头**；`HEAD` 即 `ref: refs/heads/<branch>`；`git symbolic-ref HEAD refs/heads/test` 可改；不允许指向 `refs/` 之外。
- `[规范]`[R20]：HEAD 是 symref，"a valid Git repository *must* have the HEAD file"；legacy 仓库里 HEAD 可能是**真符号链接**（实现应至少能识别并给出明确错误，或按 POSIX 跟随）。
- 解析算法：

```text
resolve(name):                        // name 例如 "HEAD" 或 "refs/heads/master"
  depth = 0
  loop:
    path = gitdir + "/" + name
    if 文件存在:
      content = read_all(path)
      if content 以 "ref: " 开头: name = trim(content[5..]); depth++; continue   // 跟随 symref
      return parse_hex_oid(content)                                                // 已是 oid
    // loose 不存在 → 查 packed-refs
    if packed 命中: return packed_oid
    return NotFound
```

- `[需实测确认]`：symref 链最大深度（git 有上限，防止循环；实现应硬编码一个上限如 5~10 并报错）。`HEAD` 指向的 branch 可能尚不存在（`[规范]`[R20] 说合法），此时 commit 应写"未出生分支"。
- 写 HEAD 时应写符号引用而非 oid（除非 detached）；更新当前分支提交时，**目标是 HEAD 解引用后的 branch ref**（`git update-ref HEAD <new>` 默认 deref）。

### 5.4 reflog

`[规范]`[R16] §LOGGING UPDATES 给出格式：

```text
logs/HEAD                       // HEAD 的变更记录（所有分支切换/提交）
logs/refs/heads/<name>          // 每个 ref 自己的变更记录
logs/refs/tags/<name>           // 标签变更（一般只创建一次）

每行 := <old-hex> SP <new-hex> SP <committer-ident> [TAB <message>] LF
```

- 写入条件：`core.logAllRefUpdates` 为 true 且 ref 是 HEAD 或位于 `refs/heads/`、`refs/remotes/`、`refs/notes/` 下，**或** `$GIT_DIR/logs/<ref>` 已存在；`update-ref --create-reflog` 可强制创建。`[规范]`[R16]
- message 来自 `-m <reason>`；无 message 时没有 TAB 段。message 由调用方提供（如 `commit: ...`、`rebase (start): ...`）。
- `[需实测确认]`：message 内含 `\n`/`\t` 时 git 的折叠规则（reflog 行必须单行；git 会清理/折叠控制字符）。实现前务必实测 `git update-ref -m "a\nb"` 后 `cat .git/logs/HEAD`。
- `[需实测确认]`：更新分支（经 HEAD）时是否**同时**写 `logs/HEAD` 与 `logs/refs/heads/x`（经验上两者都写，但需实测确认）。
- `[规范]`[R20]：`logs/` 目录被 `$GIT_COMMON_DIR` 共享（除 `logs/HEAD` 例外），多 worktree 场景要注意。

### 5.5 原子更新协议（写 ref 的硬要求）

`[规范]`[R16] 要求 CAS：三参数形式只有在当前值 == `old-oid` 时才更新；全 0 的 `old` 表示"必须不存在"；多个 ref 事务时"either all or nothing（对文件后端是逐个加锁，读侧可能看到子集）"。

`[源码旁证/实现约定]`（文件后端的标准做法，**锁文件名为 `<ref>.lock`，需实测确认**）：

```text
1. lock = path(ref) + ".lock"; fd = open(lock, O_CREAT|O_EXCL|O_WRONLY)  // 失败 = 有并发更新
2. 读当前值（deref 或 --no-deref）并校验 old-oid
3. 写新内容（oid+LF 或 "ref: target"+LF）→ fflush → fsync → close
4. rename(lock, path)  // 原子发布
5. 追加 reflog（old, new, ident, [msg]）——应在 rename 前后顺序按 git 实现，保证失败可回滚
6. 任何失败：unlink(lock)
```

C++ 约束：Windows 上 `rename` 覆盖已存在文件的行为不同（要 `MoveFileEx(MOVEFILE_REPLACE_EXISTING)` 或先删）；锁文件必须用 `O_CREAT|O_EXCL`/`CREATE_NEW` 语义，否则并发下会丢更新。

### 5.6 对 C++ 实现的约束 / 算法

1. ref 解析 = "symref 解引用 + loose 文件 + packed-refs 回退"三段式；缓存时注意目录 `.git/refs` 的 mtime/文件变更（热更新场景）。
2. 所有 ref 写走 §5.5 的锁文件 + rename；**绝不直接 fopen("w") 覆盖**。
3. reflog 是 append-only 文本；追加要 `O_APPEND`（POSIX）或 `_O_APPEND`（Windows）打开，避免覆盖并发写。
4. `HEAD` 读失败或格式非法应报错而不是猜默认分支。
5. SHA-256 仓中 hex 长度为 64（推断；`[需实测确认]`）。
6. `[需实测确认]`：`extensions.refStorage = reftable` 的新仓库（reftable 后端）**不**使用本节的 files 布局；检测到即应拒绝或实现 reftable（`[R22]` 提到 extensions 未知必须拒；reftable 见 git `Documentation/technical/reftable.adoc`，本文未研读）。

---

## 6. packfile 与 `.idx v2`（附 commit-graph 简述）

### 6.1 `pack-*.pack` 布局

```text
header  := "PACK" u32be version u32be object_count      // version 2 或 3（git 只生成 2）
entries := packed_object * object_count
trailer := pack_checksum = H(header+所有 entries)       // SHA-1 20B / SHA-256 32B
```

每个 packed object（`[规范]`[R7]）：

```text
obj := header_varint compressed_data
header_varint := 首字节: bit7=有后续, bit4..6=type, bit0..3=size 低 4 位
                 后续每字节: bit7=有后续, bit0..6=size 更高 7 位
                 size = (b0&0x0f) | (b1&0x7f)<<4 | (b2&0x7f)<<11 | ...
type := 1=commit, 2=tree, 3=blob, 4=tag, 6=OFS_DELTA, 7=REF_DELTA   （0 非法, 5 保留）
```

- size 的含义：**非 delta 对象 = 未压缩原始对象 payload 的长度**；**delta 对象 = 未压缩 delta 数据的长度**（基对象名/偏移不计入）。`[规范]`[R7]
- 之后是 zlib 压缩数据；CRC32（idx 用）覆盖"整个 packed object"，即头部+基对象引用+压缩数据。`[规范]`[R7] §Checksums
- 读取时按流式 inflate，用 size 界定解压输出；遇到 `Z_STREAM_END` 后 pack 内下一条目从此字节继续。

### 6.2 delta 表示与指令（P2 才需要，但先记下）

```text
OFS_DELTA: header_varint 后是"负相对偏移" varint（偏置编码，见 §4.4 解码算法），
           实际基对象偏移 = 本条目起始偏移 - 解码值
REF_DELTA: header_varint 后是 raw base oid（20/32 字节），基对象可在 pack 外（thin pack）
```

- 栈上任何 delta 前必须先还原基对象（基对象自身可能又是 delta → 递归/迭代到链底）。
- delta 数据本身也是 zlib 压缩的；解压后内容 = `base_size_varint + result_size_varint + instructions`。
- 指令（`[规范]`[R7] §Deltified representation）：

```text
copy:  bit7=1; bit0..3 表示后续 offset 第 1..4 字节是否存在; bit4..6 表示 size 第 1..3 字节是否存在
       offset/size 均为小端; size==0 视为 0x10000
insert: bit7=0; 低 7 位 = n（必须非 0），随后 n 字节原样追加
00000000: 保留（视为非法）
```

### 6.3 `.idx v2` 布局

```text
magic    := 0xFF 't' 'O' 'c'  (\377tOc)     // 注意不是 v1 的 fanout
version  := u32be 2
fanout   := u32be[256]                       // fanout[i] = 首字节 <= i 的对象总数（累计）；fanout[255]=N
oids     := raw_oid[N]                       // 按 oid 升序
crc32    := u32be[N]                         // 每个 packed object 的 zlib CRC32（按 oid 排序行序）
offsets  := u32be[N]                         // 偏移表：通常 31 位偏移；MSB=1 时低 31 位是 big-offset 表下标
bigofs   := u64be[M]                         // 2 GiB 以上才非空（M = 大偏移对象数）
trailer  := pack_checksum(H) + idx_checksum(H)
```

- `[规范]`[R7] §Version 2：magic、version=2、fanout、sorted names、CRC32 表、4-byte offset 表、8-byte offset 表、与 v1 相同的 trailer（pack checksum + idx checksum）。
- `[规范]`[R7] 大偏移规则："large offsets are encoded as an index into the next table with the msbit set"。
- `[需实测确认]`：CRC32 表与 offset 表**按 oid 排序行序**索引（不是 pack 顺序）——这是从 git 写 idx 的实现约定推断的；实现前用自建 pack 对比 `git verify-pack -v` 验证。
- v1（老仓库兜底）：fanout 256 项之后是 N 个 24 字节条目（u32 offset + raw oid），无 CRC；trailer 同 v2。

### 6.4 查找算法（可照抄）

```text
lookup(oid):
  b = oid.raw[0]
  lo = (b == 0) ? 0 : fanout[b-1]
  hi = fanout[b]
  // 在 oids[lo..hi) 二分（memcmp raw_oid）
  if 找到行 n:
     off = offsets[n]
     if (off & 0x80000000): off = bigofs[off & 0x7fffffff]
     return (pack_offset = off, row = n)
```

- 读对象：seek 到 pack_offset，解析 header_varint → type/size；非 delta 就 inflate；delta 则递归解析基对象（REF_DELTA 用 oid→lookup 再递归；OFS_DELTA 用偏移递归）。
- C++ 约束：delta 链要设**深度上限**（git pack-objects 默认 `--depth=50`，读取端也不能无限递归）并做循环检测；inflate 输出缓冲按 result_size 预分配并校验上限（防内存爆炸）。

### 6.5 commit-graph（可选优化，非必需）

`[规范]`[R8][R9]：`$GIT_DIR/objects/info/commit-graph`（或 `commit-graphs/*`），chunk 化文件：

```text
header  := "CGPH" u8 version=1 u8 hash_version(1=sha1,2=sha256) u8 chunk_count(C) u8 base_count(B)
chunks  := (C+1) 行 × 12 字节: 4B id + 8B offset（最后一行 id=0，提供结束偏移）
           必需 chunk: OIDF(256×4 fanout)、OIDL(N×H oid)、CDAT(N×(H+16))
           可选: GDAT/GDA2、GDO2、EDGE、BIDX、BDAT、BASE
trailer := H(前面所有字节)
```

- CDAT 每提交：root tree oid(H) + 两个 parent 位置(u32×2，0x70000000=无父) + 生成号/提交时间打包。
- 用途：加速 rev-list / merge-base 等；**读对象本身不依赖它**。P3 再考虑。

### 6.6 对 C++ 实现的约束 / 算法

1. P0 不碰 pack：先 loose object 打通"能读任意对象"，再上 `.idx`。
2. `.idx` 读取时**必须**校验 magic/version；对 fanout 单调性做防御（损坏 idx 的边界）。
3. 二分比较用 raw oid memcmp（与 index 的 path 比较器不同，天然无字符串问题）。
4. pack 偏移用 `uint64`/`size_t`，Windows 上注意 `long` 只有 32 位（用 `_fseeki64`）。
5. CRC32 用 zlib 的 `crc32()`（与 git 一致）——不要用别的 CRC32 变体（多项式/初值/反射一致）。
6. `[需实测确认]`：`packed_git` 的 `.idx` 与 `.pack` 文件名配套关系（`pack-<hash>.{pack,idx}`，hash 是 pack 内容哈希）；以及 `pack-*.rev`/`.mtimes`/`multi-pack-index` 均可忽略（缺失不影响读）。

---

## 7. 需实测确认清单（写代码前逐项验证）

| # | 待确认项 | 风险 | 验证方法 |
| --- | --- | --- | --- |
| M1 | tree 条目的精确字节（mode 无前导 0、NUL、raw oid）与排序 | tree 写错则整个仓库校验失败 | `git cat-file tree <oid> \| Format-Hex`（PowerShell）或 Python `zlib` 解压 loose 后 `xxd` |
| M2 | tree 排序的 base_name_compare 边界（dir vs `foo.txt`、大小写） | 生成的 tree 非规范，fsck 报错 | 构造 commit 后 `git fsck --strict`；对比 `git mktree` 输出 oid |
| M3 | commit/tag 多行头部（gpgsig/mergetag）逐字节复原规则 | 签名验证失败 | `git cat-file commit <signed>` 与自写序列化对比 |
| M4 | tag 签名 payload 的尾部 LF 处理 | 签名无法验证 | `git verify-tag` + 手工去掉签名后哈希对比 |
| M5 | index stat 字段全 0 时 git 的容忍度 | `git status` 异常/慢 | 写 index 后跑 `git status`、`git diff` |
| M6 | index v4 varint 是否为偏置编码 | v4 读错位 | `git update-index --index-version 4` 后 hexdump |
| M7 | index 扩展是否强制小写必须理解、EOIE 位置 | 损坏或误拒 | 用 `git update-index --split-index` 等生成后检查 |
| M8 | packed-refs 头部 trait 组合与 `^` peel 行配对规则 | ref 解析错误 | `git pack-refs --all` 后 `cat .git/packed-refs` |
| M9 | loose ref 的尾部容忍（多余空白/换行） | 解析健壮性 | 手工改 ref 文件再 `git rev-parse` |
| M10 | symref 链最大深度 | 无限循环 | 构造循环 symref 观察 git 报错 |
| M11 | reflog message 的换行/控制字符折叠规则 | 写坏 reflog | `git update-ref -m "a\nb" ...` 后查看 logs |
| M12 | 更新分支时是否同时写 logs/HEAD 与 logs/refs/heads/x | reflog 缺行 | `git commit` 后 `cat .git/logs/HEAD .git/logs/refs/heads/master` |
| M13 | `.idx v2` 中 CRC/offset 表行序 = oid 排序序 | 读 pack 偏移错 | 自建小 pack，`git verify-pack -v` 对比 |
| M14 | delta 链默认深度上限与循环检测 | 深链内存/栈 | 构造深 delta 或直接读 git 源码常量 |
| M15 | SHA-256 仓：loose 文件名 62 hex、refs 64 hex、idx 版本 | 兼容仓读不了 | `git init --object-format=sha256` 后复跑 M1/M8 |
| M16 | `extensions.refStorage=reftable` 仓库是否使用不同磁盘布局 | 无法读 refs | `git init --ref-format=reftable` 观察 `.git/` |
| M17 | ref 锁文件名是否严格 `<ref>.lock` | 并发丢更新 | 并发 `git update-ref` 时观察 `.git/*.lock` |

---

## 8. 引用 URL 列表

### A. 已逐篇研读（本文结论的直接依据）

| # | 主题 | URL |
| --- | --- | --- |
| R1 | Pro Git 第 10 章入口（Plumbing and Porcelain） | https://git-scm.com/book/en/v2/Git-Internals-Plumbing-and-Porcelain |
| R2 | Pro Git 10.2 Git Objects（blob/tree/commit 构造、头部、zlib、路径分片） | https://git-scm.com/book/en/v2/Git-Internals-Git-Objects |
| R3 | Pro Git 10.3 Git References（refs/HEAD/tags/remotes） | https://git-scm.com/book/en/v2/Git-Internals-Git-References |
| R4 | Pro Git 10.4 Packfiles（gc、delta、verify-pack） | https://git-scm.com/book/en/v2/Git-Internals-Packfiles |
| R6 | gitformat-index(5)：index 格式完整规范 | https://git-scm.com/docs/gitformat-index |
| R7 | gitformat-pack(5)：pack/.idx/rev/mtimes/MIDX/CRC/delta 指令 | https://git-scm.com/docs/gitformat-pack |
| R8 | gitformat-commit-graph(5) | https://git-scm.com/docs/gitformat-commit-graph |
| R9 | gitformat-chunk(5)：chunk 化文件通用布局 | https://git-scm.com/docs/gitformat-chunk |
| R10 | gitformat-signature(5)：commit/tag/mergetag 签名嵌入与多行头部 | https://git-scm.com/docs/gitformat-signature |
| R11 | git-hash-object(1)：`-t/-w/--stdin/--literally` | https://git-scm.com/docs/git-hash-object |
| R12 | git-cat-file(1)：`-t/-s/-p/--batch` 输出格式 | https://git-scm.com/docs/git-cat-file |
| R13 | git-update-index(1)：`--cacheinfo/--index-info/--index-version` | https://git-scm.com/docs/git-update-index |
| R14 | git-write-tree(1) | https://git-scm.com/docs/git-write-tree |
| R15 | git-commit-tree(1)：tree+parents+author/committer | https://git-scm.com/docs/git-commit-tree |
| R16 | git-update-ref(1)：CAS 语义、reflog 行格式、日志写入条件 | https://git-scm.com/docs/git-update-ref |
| R17 | git-symbolic-ref(1)：符号引用是 `ref: refs/` 开头的普通文件 | https://git-scm.com/docs/git-symbolic-ref |
| R18 | git-pack-refs(1)：packed-refs 的定位与取舍 | https://git-scm.com/docs/git-pack-refs |
| R19 | git-mktree(1)：输入即 ls-tree 文本、排序会被规范化 | https://git-scm.com/docs/git-mktree |
| R20 | gitrepository-layout(5)：objects 分片、refs、HEAD、logs、packed-refs 位置 | https://git-scm.com/docs/gitrepository-layout |
| R21 | hash-function-transition（SHA-1→SHA-256 设计：内容差异、idx v3、loose-object-idx、翻译表、gpgsig-sha256） | https://raw.githubusercontent.com/git/git/master/Documentation/technical/hash-function-transition.adoc |
| R22 | repository-version（v0/v1 与 extensions 的强制规则） | https://raw.githubusercontent.com/git/git/master/Documentation/technical/repository-version.adoc |
| R23 | git 源码 `tree.c`：`base_name_compare`/`df_name_compare`（tree 排序权威实现） | https://raw.githubusercontent.com/git/git/master/tree.c |
| R24 | git 源码 `builtin/mktree.c`：`write_tree()` 的 `"%o %s%c"` 字节拼接权威写法 | https://raw.githubusercontent.com/git/git/master/builtin/mktree.c |

> 注：R2/R3/R4 另有 Pro Git 源码版（渲染页含导航噪音，结论以上述源码章节交叉核对）：
> https://raw.githubusercontent.com/progit/progit2/main/book/10-git-internals/sections/objects.asc
> https://raw.githubusercontent.com/progit/progit2/main/book/10-git-internals/sections/refs.asc
> https://raw.githubusercontent.com/progit/progit2/main/book/10-git-internals/sections/packfiles.asc

### B. 旁证/延伸（未逐行核验，不作为强结论）

| 主题 | URL |
| --- | --- |
| git 邮件列表：tree 对象条目精确字节（mode/SP/name/NUL/raw sha） | http://public-inbox.org/git/87bo73b9bb.fsf@linux.k42r.v.cablecom.net/ |
| 旧版 refs.c 中 packed-refs 头部 trait 注释（`# pack-refs with: peeled fully-peeled ...`） | https://kernel.googlesource.com/pub/scm/linux/kernel/git/mst/git/+/2f0364bba8df720c078be96d42bdd1f4bd4009e1/refs.c |
| 现代 packed-refs 解析实现位置（本文未逐行核验） | https://github.com/git/git/blob/master/refs/packed-backend.c |
| reftable 后端（本文未研读，`extensions.refStorage=reftable` 时需另行研究） | https://github.com/git/git/blob/master/Documentation/technical/reftable.adoc |
| R5（范围外，未研读） | Pro Git 10.6 Transfer Protocols（传输协议，本文不涉及） | https://git-scm.com/book/en/v2/Git-Internals-Transfer-Protocols |

---

## 9. 与 iwant C++ 实现的接口建议（供 Lead 决策）

1. **对象层**：`CgitObject { ObjectType type; size_t size; vector<uint8_t> payload; Oid id; }`；`read_object(Oid)` 先试 loose，再试 pack（P2）；`write_object(type, bytes)` 只写 loose。
2. **哈希抽象**：`CHashAlgo`（sha1/sha256）——`raw_size()/hex_size()/hash(bytes)/to_hex/from_hex`；**所有格式解析器只依赖它**，不出现裸 20/40。
3. **路径拼接**：`objdir + "/" + hex.substr(0,2) + "/" + hex.substr(2)`；拒绝非法 hex（非 `[0-9a-f]`）。
4. **tree 写**：直接用 `"%o %s%c"` 语义 + `base_name_compare` 排序；**不要用 std::map/std::sort 的默认字符串序**。
5. **index**：内存结构 `{path, stat, mode, oid, flags, stage}`；读支持 v2，写先只写 v2；扩展全跳过但小写未知要报错；写前排序用 memcmp 比较器。
6. **refs**：`resolve_ref()`（symref→loose→packed）+ `update_ref()`（lockfile→CAS→write→rename→reflog）；HEAD 读写单独封装。
7. **验证入口**：每个模块配一组"与 git 对拍"的测试向量（§2.1 的 blob ID、自建 tree/commit 后 `git fsck --strict`、`git verify-pack -v`、`git ls-files --stage`）。

---

## 10. 一句话总结

Git 的磁盘格式只有三件事：**内容寻址（`type size\0payload` 的哈希）**、**两套排序规则（tree 目录虚拟 `/` vs index 纯 memcmp）**、**三种存储层（loose zlib / index / pack+idx）**；四类对象的文本/二进制布局在 SHA-1 与 SHA-256 仓之间只差"引用字段的长度与内容"，其余骨架不变。
