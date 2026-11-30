# 02 git 源码结构与数据流（git/git master 快照 v2.56.GIT）

> 后台研究任务 2（task-92）。范围：**只研究 git/git 源码结构、分层职责与关键数据流**，不写产品代码、不改仓库其他文件、不做 git 操作。
> 读者：P106 `Ccode_vcs`（git 风格对象库）+ `code` 包后续轮次的实现者。
> 兄弟文档分工：`01-internals.md`（对象/索引/引用/packfile 的**字节格式**）、`03-commands.md`（命令语义/退出码/边界）、
> `04-minimal-impl.md`（wyag 等最小实现与 C++ 落地）。**本文只讲「源码怎么组织、一次命令如何穿过各层」**，
> 字节级格式与命令矩阵以兄弟文档为准。
>
> 快照基线：`codeload.github.com/git/git` 的 `master` 分支 tar 包，拉取时间 2026-12-01（Asia/Shanghai）；
> `GIT-VERSION-GEN` 显示 `DEF_VER=v2.56.GIT`，`Documentation/RelNotes/2.56.1.adoc` 已存在。
> 本文所有 `file:line` 都是该快照的行号，master 会漂移，引用时以函数名为主、行号为辅。

---

## 0. 结论速览（先看这 10 条）

1. git 是**四层 + 命令层**：对象层（content-addressed ODB）→ 索引层（工作区快照）→ 引用层（命名→OID）→ 工作区/历史层；
   `builtin/*.c` 只做参数解析、编排与输出，真正算法在库文件（`object-file.c` / `read-cache.c` / `refs.c` / `diff.c` / `merge-ort.c` / `revision.c`）。
2. 一切对象都走同一个入口：`H("<type> <size>\0" + payload)`（`object-file.c:459 hash_object_file`），
   OID 只由内容决定；写库时先算 OID 再查重（freshen），最后 tmp+rename 原子落盘（`finalize_object_file_flags:392`）。
3. `git add` 的本质是 **worktree vs index 的 diff**：`add_files_to_cache` 跑 `run_diff_files`，回调里对修改项
   `add_file_to_index → index_fd`（写 blob）→ `add_index_entry`，最后 `write_locked_index` 落 index。
4. `git commit` 不显式调用 write-tree：`prepare_index` 里 `cache_tree_update` 已经**顺手把 tree 对象写进 ODB**，
   commit 直接拿 `index->cache_tree->oid` 组装 commit 对象，再用 ref 事务把 HEAD 移过去。
5. 索引层唯一的硬约束是**锁**：`<index>.lock` + 同目录 rename；index 是 commit 的输入，cache-tree 只是写树的加速缓存。
6. 引用层是 core 与 backend 分离：`refs.c` 管事务语义/校验/命名解析，`refs/files-backend.c`（loose）与
   `refs/packed-backend.c`（packed-refs 全文件重写）各自实现 prepare/finish；`refs/reftable-backend.c` 是可选新后端。
7. 三条 plumbing 足够手工拼提交：`hash-object -w`（写 blob）→ `update-index --cacheinfo`（造 index）→
   `write-tree`（index→tree）→ `commit-tree`（tree→commit）→ `update-ref`（HEAD→commit）。
8. `HEAD` 是**符号引用**（文件内容 `ref: refs/heads/master`），`symbolic-ref` 只改引用目标、`update-ref --no-deref` 改引用本身。
9. 合并只有一个递归后端：`merge-ort.c`（`merge-recursive.c` 在 master 已被移除）；低层行合并抽在 `merge-ll.c`；
   合并结果通过 `merge_switch_to_result` 写回 index/工作区，最后 `builtin/merge.c` 才 `commit_tree`。
10. 历史遍历 = `setup_revisions`（解析）→ `prepare_revision_walk`（uninteresting 传播 + limit/topo 排序）→ `get_revision`（逐个弹出）；
    `log`/`rev-list`/`pack-objects` 共用同一套 `rev_info`。

---

## 1. 调研口径：master 2.56 与「经典 git 源码」的差异（重要）

很多教程/旧笔记里的文件名在 master 上已经不存在，直接按旧路径找会 404。本文按 master 写，并在表中标出旧名，复刻时**以概念为准，不要以文件名为准**。

| 经典名字（≤2.50 常见） | master 2.56 现状 | 证据（快照实测） | 影响 |
| --- | --- | --- | --- |
| `object-store.c` / `object-store.h` / `object-store-ll.h` | **删除**，改为 `odb.c` / `odb.h` + `odb/` 子目录（source.c、source-loose.c、source-files.c、source-packed.c、source-inmemory.c、streaming.c、transaction.c） | `odb.h`、`odb/` 目录；`object-store.*` 不存在 | 对象读写入口从 `read_object_file`/`write_object_file` 变成 `odb_read_object`/`odb_write_object_ext` |
| `cache.h` | **删除/拆分**：`read-cache-ll.h`、`read-cache.h`、`repository.h`、`environment.h` 等 | `cache.h` 不存在；`read-cache-ll.h:166 struct index_state` | 查 `the_index`/index API 看 `read-cache*.h` |
| `merge-recursive.c` | **已移除**；只剩 `merge-ort.c` + 低层 `merge-ll.c` | `merge-recursive.c` 不存在，`merge-ort.c` 5624 行 | 只需读 ort 的三阶段模型 |
| 顶层 `symbolic-ref.c` | 移到 `builtin/symbolic-ref.c`（98 行） | 顶层不存在，`builtin/symbolic-ref.c:46 cmd_symbolic_ref` | 命令实现在 builtin |
| `builtin/restore.c`、`builtin/switch.c` | 删除，**并入 `builtin/checkout.c`** | `builtin/checkout.c:2165 cmd_checkout`、`:2217 cmd_switch`、`:2256 cmd_restore` | checkout/switch/restore 共享 unpack_trees + checkout_entry |
| `builtin/show.c` | 删除，`show` 在 `builtin/log.c` | `builtin/log.c:671 cmd_show` | log/show 共用 rev 遍历 |
| `Documentation/*.txt` | 迁移为 `*.adoc`（含 `gitformat-index.adoc`、`gitformat-loose.adoc`、`gitformat-pack.adoc`、`technical/*.adoc`） | `Documentation/gitformat-index.txt` 请求 404，`.adoc` 存在 | 官方格式文档 URL 要用 `.adoc` / git-scm HTML |

> 未核实：上述更名/移除的**具体版本号**（没有逐条比对 RelNotes，也没有 `git log --follow` 历史）。本文只断言 master 快照事实。

---

## 2. 分层总图

```
        ┌────────────────────────────── 命令层 builtin/*.c ──────────────────────────────┐
        │ add  commit  checkout/switch/restore  reset  branch  tag  stash  merge  log ...   │
        │           （参数解析、路径展开、编排、输出；不实现存储算法）                      │
        └───────┬───────────────┬────────────────┬───────────────┬───────────────┬─────────┘
                │               │                │               │               │
        ┌───────▼───────┐ ┌─────▼──────┐ ┌───────▼───────┐ ┌─────▼─────┐ ┌───────▼──────┐
        │  索引层        │ │  对象层     │ │  引用层        │ │  差异/合并  │ │  历史遍历     │
        │ read-cache.c  │ │ odb/object- │ │ refs.c        │ │ diff.c    │ │ revision.c   │
        │ cache-tree.c  │ │ file.c      │ │ refs/*-back-  │ │ merge-ort │ │ reflog.c     │
        │ index_state   │ │ 4 类对象    │ │ end.c         │ │ merge-ll  │ │ gc/pack      │
        └───────┬───────┘ └─────┬──────┘ └───────┬───────┘ └─────┬─────┘ └───────┬──────┘
                │               │                │               │               │
        ┌───────▼───────────────▼────────────────▼───────────────▼───────────────▼───────┐
        │ 工作区 Worktree            索引 index                对象库 ODB             refs/reflog │
        │ （文件系统）        （.git/index，path→oid+mode+stat）（.git/objects/**）（.git/refs、packed-refs）│
        └──────────────────────────────────────────────────────────────────────────────────┘
```

三个「区」是理解全部命令的钥匙：**工作区 →(add)→ 索引 →(commit: write-tree+commit-tree)→ 对象库+引用**。
每个 porcelain 命令都是这三区之间的搬运/比较，plumbing 命令则是单步搬运。

---

## 3. 对象层：content-addressed object database

### 3.1 职责一句话

把任意字节按 `blob/tree/commit/tag` 加上类型头后算哈希、去重、压缩（loose）或打包（pack）存储，
并提供按 OID 读对象/读类型/枚举对象的能力；`replace`、`alternates`、`commit-graph` 都是这一层的外挂。

### 3.2 关键文件与结构

| 文件 | 关键内容（快照行号） | 备注 |
| --- | --- | --- |
| `object.h` | `struct object`(:160)：`oid`、`type`、`flags`、`parsed`、`used`；`enum object_type`（OBJ_COMMIT/TREE/BLOB/TAG，另有 pack 用的 OFS/REF_DELTA） | 所有对象的公共头 |
| `object.c` | `lookup_object`(:92)、`create_object`(:148)、`parse_object_buffer`(:261)、`parse_object_with_flags`(:322)、`peel_object_ext`(:211)、对象数组/列表工具 | 内存里「OID→object*」哈希池；解析后按类型挂 blob/tree/commit/tag |
| `odb.h` / `odb.c` | `struct object_database`(:47)（`source`、`transaction`、`replace_map`、`commit_graph`、`inmemory_objects`）；`odb_read_object`(:492)、`odb_read_object_info_extended`(:447)、`odb_write_object_ext`(:704)、`odb_has_object`(:559)、`odb_generate_pack`(:772) | 新 ODB 门面：替换/内存对象/事务都在这层 |
| `odb/source.h` | `struct odb_source`(:54) 的 vtable：`read_object_info` / `read_object_stream` / `write_object` / `for_each_object` / `optimize` / `generate_pack`；`enum odb_source_type`(:9)：FILES/LOOSE/PACKED/INMEMORY | 存储后端插槽 |
| `odb/source-loose.c` | `odb_source_loose_read_object_info`(:240)、`write_loose_object`(:782)、`odb_source_loose_write_object`(:846)、`freshen`、`find_abbrev_len`、`fsck` | loose（一对象一文件）后端 |
| `odb/source-files.c` | files 后端 = loose + packed + alternates；`optimize` 触发 repack（include `pack-objects.h`/`repack.h`） | 默认后端；gc 的落点 |
| `odb/source-packed.c` | 只读 packfile 的对象源 | 单 pack 视角 |
| `odb/source-inmemory.c` | 内存对象源（browse-only 应用） | `inmemory_objects` |
| `odb/transaction.c` | `struct odb_transaction`：批量写对象时先暂存、最后统一 flush/fsync | `add`/`commit` 的性能关键 |
| `object-file.c` | `format_object_header`(:102)、`hash_object_file`(:459)、`index_mem`(:540)、`index_fd`(:918)、`index_path`(:964)、`finalize_object_file_flags`(:392)、`read_loose_object`(:1168)、`unpack_loose_header`(:177)、`parse_loose_header`(:271)、`odb_loose_path`(:60) | **loose 文件格式 + 原子落盘 + 工作区文件→对象** 的全套工具 |
| `object-name.c` | `repo_get_oid`(:1538)、`get_oid_with_context`(:1892)、`get_oid_1`(:1083)、`repo_find_unique_abbrev`(:601)、`peel_onion`(:907)（`HEAD^{tree}`、`rev~n`、`rev^2`、`:/regex`、`@{-1}`） | **rev-parse 的核心**：名字→OID 的完整语法 |
| `blob.c`（18 行） | `blob_type`、空 blob | 极简 |
| `tree.c` | `struct tree`（`tree.h:10`）；`lookup_tree`(:167)、`parse_tree_buffer`(:175)、`read_tree_at`(:14)、`base_name_compare`(:99)、`df_name_compare`(:128) | tree 条目解析/遍历/排序比较 |
| `commit.c` | `struct commit`（`commit.h:31`）；`parse_commit_buffer`(:516)、`commit_tree`(:1549)、`commit_tree_extended`(:1720)、`write_commit_tree`(:1677)、`sort_in_topological_order`(:938)、`compare_commits_by_commit_date`(:923)、graft 支持 | commit 解析/构造/排序 |
| `tag.c` | `struct tag`（`tag.h:8`）；`lookup_tag`(:97)、`parse_tag_buffer`(:130)、`deref_tag`(:76)、`gpg_verify_tag`(:47) | annotated tag |

### 3.3 对象写入数据流（唯一正确姿势）

```
index_fd/index_path/index_mem（object-file.c:918/964/540）
  └─ 读文件（≤32KiB 内存读、大文件 mmap；index_core:626）
  └─ convert_to_git（CRLF/eol/textconv 过滤，只对 blob + path；:556）
  └─ fsck 格式检查（INDEX_FORMAT_CHECK；:563）
  └─ hash_object_file（:459）：H( format_object_header(:102) + payload )
  └─ odb_write_object_ext（odb.c:704）
        ├─ 先算主哈希 OID
        ├─ odb_freshen_object 命中就直接返回（对象已存在，只更新 mtime；:720）
        ├─ 兼容哈希（compatObjectFormat）再算一份（:723-740）
        └─ odb_source_write_object（:742）
              └─ source-loose: write_loose_object(:782)
                    ├─ 同目录 mks_tempfile（objdir 内）
                    ├─ 写 "<type> <size>\0payload"（+ zlib deflate）
                    ├─ fsync/批量 fsync（odb_transaction 相关）
                    └─ finalize_object_file_flags(:392)
                          ├─ link(tmp, final) 成功 → unlink(tmp)（可做碰撞检测）
                          ├─ link 失败回退 rename（FAT/Coda）
                          ├─ EEXIST → check_collision(:329) 比对内容，不一致报错
                          └─ adjust_shared_perm（共享库权限）
```

读取方向反过来：`odb_read_object` → `odb_read_object_info_extended` → source 的 `read_object_info`/`read_object_stream`
→ loose 走 `open/decompress → unpack_loose_header(:177) → parse_loose_header(:271)` 校验头与大小；
packed 走 `packfile.c`（`unpack_object_header:944`、delta 链）→ `object.c` 里 `create_object` 缓存进对象池，
再由 `parse_object_buffer` 转成 blob/tree/commit/tag 具体结构。

### 3.4 复刻启示（对象层）

- 最小版本只需要：**类型头 + 哈希 + 按 OID 分片路径 + 存在性/去重 + tmp+rename**；`odb/source.h` 的 vtable 可以压成一个 `Ccode_vcs_odb` 类。
- 工作区文件→对象这段（`index_fd/index_path`）是 `add` 与 `hash-object` 共用的，**必须抽成一个函数**，否则 add 和 hash-object 会写出不同的规范化结果。
- `finalize_object_file` 的 EEXIST 碰撞处理提示：并发写同一 OID 是常态，**先 rename 再报错**是错的；要 link/rename 后校验内容。

---

## 4. 索引层：worktree 快照 + 锁

### 4.1 职责一句话

维护「path → (mode, OID, stat 信息, stage)」的有序表，作为 commit 的输入和 diff/status 的基准；
写入必须走 `.git/index.lock` 加锁 + rename 原子替换。

### 4.2 关键文件与结构

| 文件 | 关键内容（快照行号） | 备注 |
| --- | --- | --- |
| `read-cache-ll.h` | `struct cache_header`(:13)（`DIRC`、version、entries）、`struct cache_entry`(:22)（`ce_stat_data`、`ce_mode`、`ce_flags`、`ce_namelen`、`oid`、`name[]`）、`struct index_state`(:166)（`cache`、`cache_nr`、`cache_tree`、`split_index`、extensions） | 内存/磁盘共用布局；stage 宏 `ce_stage`(:120) |
| `read-cache.c` | `do_read_index`(:2222)、`read_index_from`(:2373)、`write_locked_index`(:3400)、`add_index_entry`(:1454)、`index_name_pos`(:701)、`add_to_index`(:859)、`refresh_index`(:1513)、`add_files_to_cache`(:4104)、`update_callback`（:4065） | 读写/查找/插入/刷新 + add 的 diff 回调 |
| `cache-tree.c` | `cache_tree_update`(:526)、`update_one`（:306，真正写 tree 对象）、`write_index_as_tree`(:810)、`prime_cache_tree`(:914)、`cache_tree_verify`(:1092) | index→tree 的缓存树；**tree 对象实际在此写入** |
| `cache-tree.h` | `struct cache_tree`（`oid`、`entry_count`、`subtree_nr`、`subtree[]`） | 每个目录节点缓存其 tree OID |
| `builtin/update-index.c` | `cmd_update_index`(:915)、`process_path`(:381)、`add_cacheinfo`(:417)、`do_reupdate`(:666)、`refresh_index` 调用(:738)、`write_locked_index`(:1315) | 底层「造 index」命令 |
| `builtin/add.c` | `cmd_add`(:460)、`add_files`(:350)（展开目录/未跟踪）、`add_files_to_cache` 调用(:675)、`write_locked_index`(:691) | porcelain；真正的对象写入在 read-cache.c |

### 4.3 index 格式要点（细节见 01）

- 签名 `DIRC`，版本 2/3/4（`INDEX_FORMAT_LB/UB`，`read-cache-ll.h:19-20`）；v2 条目 = `ctime/mtime/dev/ino/mode/uid/gid/size` + oid + flags + path（NUL 填充到 8 字节对齐）；v3 用 `CE_EXTENDED` 存 32 位 flag；v4 做路径前缀压缩。
- 扩展段：`TREE`（cache-tree）、`REUC`（resolve-undo）、`UNTR`（untracked cache）、`link`（split index）、`FSMN`（fsmonitor）。
- stat 缓存的意义：`refresh_index` 用 `(mtime,size,ino...)` 判断「工作区没变」，只有「racy-git」（index 与文件 mtime 同秒边界）才回退到内容比较——这是 status 快的原因，也是最小复刻最容易做错的地方。

### 4.4 数据流 A：`git add`（最重要的一条）

```
builtin/add.c:460 cmd_add
  ├─ parse_options / parse_pathspec（argv、pathspec、-A/-u/-p…）
  ├─ repo_hold_locked_index(:536)             # 先锁 index
  ├─ odb_transaction_begin_or_die(:667)       # 批量写对象事务（性能）
  ├─ add_files_to_cache(:675)                 # 已跟踪路径：diff 工作区 vs index
  │    └─ read-cache.c:4104 add_files_to_cache
  │         ├─ repo_init_revisions + setup_revisions + diffopt 回调 = update_callback
  │         ├─ run_diff_files(&rev, DIFF_RACY_IS_MODIFIED)   # 工作区 vs index 的 diff
  │         └─ update_callback(:4065) 对每个 diff pair：
  │              ├─ MODIFIED/TYPE_CHANGED → add_file_to_index → add_to_index(:859)
  │              │     └─ lstat + index_fd(:918 读文件/过滤/哈希) → add_index_entry(:1454)
  │              └─ DELETED → remove_file_from_index_with_flags
  ├─ add_files(:350)                          # 新文件：遍历目录、ignore 规则、dir.c
  ├─ odb_transaction_commit_and_finalize_or_die(:688)  # 统一 fsync/rename 对象
  └─ write_locked_index(:691, COMMIT_LOCK|SKIP_IF_UNCHANGED)  # index.lock → rename → .git/index
```

要点：`add` 并不是「把文件内容直接塞进 index」，而是「先 diff 出发生了什么，再对 change 做索引更新」。
这个设计让 `-u`/pathspec/ignore 规则全部复用 diff 与 dir 遍历的既有代码。

### 4.5 数据流 B：`git update-index --cacheinfo`

`cmd_update_index:915` → 解析 `--cacheinfo`（`cacheinfo_callback`）→ `add_cacheinfo:417`：
`verify_path → make_empty_cache_entry → oidcpy/mode/flags → add_index_entry:1454`（不读工作区、不写对象）→
末尾 `write_locked_index:1315`。这是「手工构造 index」的底层命令，也是最小复刻做 `add` 时的第二条测试路径。

### 4.6 复刻启示（索引层）

- 必须保留：**有序表 + 路径比较**（index 按 path 排序，`index_name_pos` 二分；git 的比较键是 `(name, stage)`）、**锁 + rename**、**stage 1/2/3**（冲突）。
- 可简化：stat 缓存、扩展段、split index、sparse index、fsmonitor、cache-tree（每次 commit 全量建树即可；代价是 O(文件数) 而非 O(改动数)）。
- 不可省但可简写：`SKIP_IF_UNCHANGED` 语义（index 未变化就不重写）能避免大量无意义 mtime 变化，建议保留。
- 易错点：路径必须用 `/`、不能以 `/` 结尾、大小写/Unicode、`CE_INTENT_TO_ADD`（`git add -N` 的条目进入 index 但不进 tree，`cache-tree.c:478` 专门跳过）。

---

## 5. 引用层：refs / HEAD / reflog

### 5.1 职责一句话

把「名字」（`HEAD`、`refs/heads/x`、`refs/tags/x`、`refs/remotes/...`、reflog 伪 ref）解析成 OID 或另一个 ref 名（符号引用），
并保证多引用更新/删除是**事务化、带旧值校验（CAS）、原子替换**的。

### 5.2 关键文件与结构

| 文件 | 关键内容（快照行号） | 备注 |
| --- | --- | --- |
| `refs/refs-internal.h` | `struct ref_update`(:88)：`new_oid`/`old_oid`/`new_target`/`old_target`/`flags`/`msg`/`refname[]`；`struct ref_transaction`(:232)；`struct ref_iterator`(:266) + vtable(:382)；`struct ref_store`(:612) + backend vtable | core 与 backend 的契约 |
| `refs.c` | `refs_read_ref`(:485)、`refs_resolve_ref_unsafe`(:2142)、`ref_transaction_update`(:1465)、`ref_transaction_prepare/commit`(:2788)、`refs_update_ref`(:1623)、`refs_delete_ref`(:1074)、`refs_rename_ref`(:3155)、`refs_reflog_expire`(:3052)、`refs_verify_refnames_available`(:2818) | 事务语义、命名规则、`HEAD` 特判（split_head_update） |
| `refs/files-backend.c` | `struct files_ref_store`(:84)、`struct ref_lock`(:77)、`files_read_raw_ref`(:657)、`lock_ref_for_update`(:2708)、`split_head_update`(:2520)、`files_transaction_prepare`(:2970)、`files_transaction_finish`(:3344)、`commit_ref`(:1884)、`log_ref_setup`(:1933)、`log_ref_write_fd`(:2007)、`files_reflog_expire`(:3544) | loose refs + 每 ref 一个 `.lock` |
| `refs/packed-backend.c` | `struct packed_ref_store`(:138)、`packed_read_raw_ref`(:835)、`packed_refs_lock`(:1240)、`write_with_updates`(:1380)、`packed_transaction_prepare`(:1724)、`packed_transaction_finish`(:1779) | `packed-refs` 全文件重写（排序合并） |
| `refs/reftable-backend.c` | reftable 二进制后端（2893 行） | 可选/实验，默认仍是 files（未核实默认切换计划） |
| `builtin/update-ref.c` | `cmd_update_ref`(:810)、`--stdin` 命令表(:673)、`parse_cmd_update`(:304)/`create`(:402)/`delete`(:466)/`verify`(:530)/`option`(:601)/`commit`(:645)、`update_refs_stdin`(:695)、单发路径 `refs_update_ref`(:900) | ref 事务的 CLI 门面 |
| `builtin/symbolic-ref.c` | `cmd_symbolic_ref`(:46) → `refs_resolve_ref_unsafe`(:23) / `refs_update_symref`(:91)；删除用 `refs_delete_ref(REF_NO_DEREF)`(:77) | 只操作符号引用 |
| `reflog.c` + `builtin/reflog.c` | `reflog_expire_config`(:35)、`reflog_expiry_prepare`(:446)、`reflog_delete`(:520)；`cmd_reflog`(:470) 子命令 expire/delete/show/list/exists | reflog 的过期策略与 CLI |

### 5.3 引用更新数据流（事务模型）

```
调用者（commit/update-ref/branch/tag/checkout/reset）
  ├─ refs_update_ref(refs.c:1623)              # 单发便捷 API → 内部建事务
  │    或 ref_store_transaction_begin + ref_transaction_update(:1465) + ref_transaction_commit(:2788)
  ├─ refs.c:2710 ref_transaction_prepare
  │    ├─ 校验 refname（check_refname_format、目录/文件冲突 refs_verify_refnames_available:2818）
  │    ├─ 读旧值（决定 old_oid CAS 是否满足）
  │    ├─ 符号引用展开/HEAD 特判 split_head_update(:2520)（HEAD 与它指向的 ref 要一起更新）
  │    └─ backend->prepare = files_transaction_prepare(:2970)
  │         └─ 对每个 update：lock_ref_for_update(:2708)
  │               ├─ 计算锁文件路径（refs/heads/x.lock / HEAD.lock），按 refname 排序加锁（防死锁）
  │               ├─ 读当前值 → 与 old_oid 比较（REF_HAVE_OLD）
  │               └─ write_ref_to_lockfile(:1670/2079)：把新 OID 写进 .lock 文件
  └─ refs.c:2788 ref_transaction_commit → backend->finish = files_transaction_finish(:3344)
        ├─ 每个 update 先 append reflog（parse_and_write_reflog → log_ref_write_fd:2007）
        │    行格式：`<old-oid> <new-oid> <committer>\t<msg>\n`（:2017）
        ├─ commit_ref(:1884)：rename(.lock → ref 文件)
        ├─ 删除类 update：先删 packed 版本（packed 子事务 commit），再 unlink loose 文件
        └─ try_remove_empty_parents（清理空目录）
```

`packed-refs` 路径不同：`packed_transaction_prepare(:1724)` 先 `packed_refs_lock(:1240)`，
`write_with_updates(:1380)` 用**临时文件重写整份 packed-refs**（旧条目与新 update 归并排序），
`packed_transaction_finish(:1779)` 再 `rename_tempfile` 原子替换。读取时 loose 优先于 packed（`files_read_raw_ref:657` 先找 loose，找不到再查 packed）。
`refs_resolve_ref_unsafe(:2142)` 负责符号引用的递归与 `REF_ISSYMREF`/`broken` 标记；`HEAD` 就是内容为 `ref: refs/heads/<name>\n` 的符号引用。

### 5.4 复刻启示（引用层）

- 必须保留：**文件布局 + 符号 HEAD + 旧值 CAS + lockfile/rename 原子性**。这四点是「git 不丢数据」的根基。
- 可简化：packed-refs、reftable、多 ref 原子事务、refname 目录冲突的完整校验、reflog 过期策略。
  最小版可以只实现「单 ref 更新 + HEAD 对称更新」；但**读路径要能识别 `ref:` 前缀**。
- reflog 行格式极简单（一行一条），建议 R1 就写一个 append-only 的 `.code/logs/HEAD`（可选），后续 log/gc 会用到。
- 易错点：直接写 ref 文件再改内容会撕裂（半写）；必须写 `.lock` 再 rename。`update-ref --no-deref` 与 `symbolic-ref` 的语义差别要分清。

---

## 6. plumbing 命令层：树与提交的构造

### 6.1 五个命令一句话

| 命令 | 源码入口 | 一句话职责 |
| --- | --- | --- |
| `git write-tree` | `builtin/write-tree.c`（72 行小文件；`write_index_as_tree` 在 `cache-tree.c:810`） | 把 index 转成 tree 对象，输出根 tree OID |
| `git commit-tree` | `builtin/commit-tree.c:95 cmd_commit_tree` | 用 tree OID + parent*-m/-F 消息构造 commit 对象，输出 commit OID |
| `git hash-object` | `builtin/hash-object.c:64 cmd_hash_object` | 对文件/stdin 算 OID，`-w` 时写进 ODB |
| `git cat-file` | `builtin/cat-file.c:1182 cmd_cat_file` | 读对象：`-t` 类型 / `-s` 大小 / `-p` 内容 / `-e` 存在 / `-c/-w` 过滤；batch 模式 |
| `git ls-tree` | `builtin/ls-tree.c:341 cmd_ls_tree` | 遍历 tree 对象输出条目（`mode type oid<TAB>name`，`-l` 带 size，`-r` 递归） |
| `git read-tree` | `builtin/read-tree.c:111 cmd_read_tree` | 把 tree 读进 index（1/2/3 棵树，checkout/merge 的底层） |

### 6.2 write-tree 数据流

```
cache-tree.c:810 write_index_as_tree(oid, index_state, index_path, flags, prefix)
  ├─ hold_lock_file_for_update(index.lock)           # 锁只为写回 cache-tree，失败也允许继续算
  ├─ read_index_from(:2373)                          # 读 .git/index
  ├─ was_valid = cache_tree_fully_valid(index)
  ├─ write_index_as_tree_internal(:758)
  │    ├─ WRITE_TREE_IGNORE_CACHE_TREE → cache_tree_free
  │    ├─ !valid → cache_tree_update(:526)
  │    │     ├─ update_one(:306) 递归：拼接 `"%o %.*s\0" + raw oid`（:490）
  │    │     ├─ hash_object_file(OBJ_TREE) 或 dryrun
  │    │     └─ odb_write_object_ext(repo->objects, ..., OBJ_TREE, &it->oid, ...)（:510）
  │    └─ prefix 非空 → cache_tree_find 子树；否则取根 cache_tree->oid
  ├─ !was_valid && 锁可用 → write_locked_index(COMMIT_LOCK)(:836)  # cache-tree 回写 index
  └─ return 0 / WRITE_TREE_UNMERGED_INDEX / WRITE_TREE_UNREADABLE_INDEX / WRITE_TREE_PREFIX_ERROR
```

`builtin/write-tree.c` 只做：解析 `--missing-ok/--prefix/--ignore-cache-tree` → `write_index_as_tree` →
成功 `printf("%s\n", oid)`，失败按错误码 `die`。**tree 对象的字节内容就是 `mode SP name NUL rawoid` 的重复**（无长度前缀），
排序规则由 `cache_tree_update` 调用方（cache 排序）与 `base_name_compare(:99)` 保证：目录名比较时等价于在名字后加 `/`，
所以 `foo/` 排在 `foo.bar` 之后、`foobar` 之前。

### 6.3 commit-tree / commit 数据流（对象构造部分）

```
commit.c:1549 commit_tree → :1720 commit_tree_extended
  ├─ odb_assert_oid_type(tree, OBJ_TREE)               # 确认 tree 存在且类型对
  ├─ 收集 parents（commit_list → object_id[]），顺序即对象里的 parent 行顺序（:1692-1696 注释：父顺序不同 = 不同 commit）
  ├─ write_commit_tree(:1677)：
  │    tree <tree>\n
  │    parent <p1>\n parent <p2>\n ...
  │    author <ident>\n
  │    committer <ident>\n
  │    encoding <enc>\n            # 仅非 UTF-8 时
  │    <extra headers：gpgsig/mergetag/...>\n
  │    \n
  │    <message bytes>            # 不保证 NUL 结尾；msg 内含 NUL 直接报错(:1742)
  ├─ ensure_utf8 / sign_buffer / compatObjectFormat 双哈希（:1759-1837）
  └─ odb_write_object_ext(OBJ_COMMIT)(:1839)         # 返回 commit OID
```

`commit-tree` 命令 = 上面步骤 + 解析 `-p/-m/-F/-S`；`git commit` 的差异只在「tree OID 从 `index->cache_tree->oid` 来、parents 从 HEAD/MERGE_HEAD 来」。
`git commit` 完整链路见 §8 D3。

### 6.4 hash-object / cat-file / ls-tree 要点

- `hash-object`：`-t <type>` 默认 blob；`-w` 才写库（`INDEX_WRITE_OBJECT`）；`--stdin`/`--stdin-paths`；`--path` 影响过滤；`--literally` 跳过 fsck。
  入口 `hash_fd`(:23) → `index_fd(the_repository->index, &oid, fd, &st, type_from_string(type), path, flags)`(:29)。
  没有 `-w` 时仓库可以不存在（`setup_git_directory_gently`），只有哈希算法需要。
- `cat-file`：`-t/-s/-e` 走 `odb_read_object_info_extended`(:165/:179/:190)；`-p` 先读类型，**tree 类型直接复用 ls-tree 逻辑**(:221-224)；
  `-c/-w` 做 textconv/filters；`--batch` 走 `batch_object_write(:528)`，输出 `<oid> <type> <size>\n<内容>\n`（二进制安全要 `--batch -z`/raw）。
- `ls-tree`：`repo_get_oid_with_flags(GET_OID_HASH_ANY)`(:413) → `repo_parse_tree_indirect`(:430) → `read_tree`(:452)
  → `tree.c:14 read_tree_at` 递归解析 tree buffer；回调 `show_tree` 输出条目。`--format` 走通用格式化（慢路径）。

### 6.5 复刻启示（plumbing）

- 这 5 条命令是「对象库自测」的最小集合，R1/R2 的验收应直接对标：`hash-object -w` 两次同内容 → 同 OID 且只存一份；
  `cat-file -t/-p` 往返；`write-tree` 后 `cat-file -p <tree>` 能看到 `100644 blob <oid>\t<name>`；`ls-tree -l` 的长度 = blob payload 长度。
- `commit-tree` 的 **parent 顺序、author/committer 行、空行、消息原样** 是 commit OID 稳定的全部；任何多余空格都会改变 OID。
- `write-tree` 依赖 index 的排序；如果 index 用 `std::map<string, entry>` 实现，天然满足，但要自己实现「目录序」比较（`foo/` 规则）。

---

## 7. 差异层 / 合并层

### 7.1 差异层职责一句话

把任意两个端点（tree/tree、tree/index、index/工作区、blob/blob）「配对」成 `diff_queue`，再经一串可插拔的 `diffcore-*` 变换，最后由 `diff_flush` 输出。

### 7.2 关键文件

| 文件 | 关键内容（快照行号） | 备注 |
| --- | --- | --- |
| `diff.h` | `struct diff_options`(:246)：输出格式/rename 阈值/pickaxe/orderfile/pathspec/回调 | 差异的全部旋钮 |
| `diff.c` | `diff_setup`、`diff_setup_done`(:5209)、`diff_queue`(:6360)、`diff_addremove`(:7674)、`diff_change`(:7682)、`diffcore_std`(:7456)、`diff_flush`(:7159) | 端点比较 + 输出 |
| `diffcore-break.c` | `diffcore_break`(:129) | 把大改拆成「删除+新增」 |
| `diffcore-rename.c` | `diffcore_rename`(:1721)、`estimate_similarity`(:130)、`find_exact_renames`(:345) | 重命名/复制检测（O(n²) 兜底） |
| `diffcore-pickaxe.c` | `diffcore_pickaxe`(:231) | `-S`/`-G` 内容搜索 |
| `diffcore-order.c` | `diffcore_order`(:112) | `--order-file` |
| `diffcore-rotate.c` | `diffcore_rotate`(:11) | `--rotate-to` |
| `diffcore-delta.c` | `diffcore_count_changes`(:169) | 行/块统计 |
| `builtin/diff.c` | `cmd_diff`(:399) | 参数组合 → 选择 diff-files/diff-index/diff-tree/--no-index |

### 7.3 diffcore 管线（`diff.c:7456`）

```
diff_setup/diff_setup_done（选项归一化）
  └─ 端点收集：diff_tree_oid / diff_index / diff_files / --no-index
        └─ diff_queue(:6360)：为每对 (one,two) 建 diff_filepair（status: A/C/D/M/R/T/U）
  └─ diffcore_std(:7456)：
        ① skip_stat_unmatch（stat 相同视为无变化）
        ② diffcore_break（-B）
        ③ diffcore_rename（-M/-C，含 exact/inexact 两阶段）
        ④ diffcore_merge_broken
        ⑤ diffcore_pickaxe（-S/-G）
        ⑥ diffcore_order（--order-file）
        ⑦ diffcore_rotate（--rotate-to）
        ⑧ diff_resolve_rename_copy
        ⑨ diffcore_apply_filter（-I/--diff-filter）
  └─ diff_flush(:7159)（raw/patch/stat/numstat/name-only/check 各输出器）
```

`git diff` 的参数到底走哪条端点函数，权威注释在 `builtin/diff.c:414-443`：
N 棵树 / M 个 blob / `--cached` / `--no-index` 的 8 种组合表。

### 7.4 合并层职责与结构

职责：给定共同祖先 base 与两侧 ours/theirs，逐路径三方合并，产出「合并后的树 + index 冲突状态（stage 1/2/3）+ 工作区冲突文件」。
master 只有 **merge-ort**（`merge-recursive.c` 已移除）。

| 文件 | 关键内容（快照行号） | 备注 |
| --- | --- | --- |
| `merge-ort.h` | `struct merge_result`(:12)（`clean`、`tree`、`path_messages`、`priv`）、`struct merge_options`(:49)（ancestor/branch1/branch2、rename 选项、xdl_opts、recursive_variant、mergeability_only） | 对外契约 |
| `merge-ort.c` | `struct rename_info`(:137)、`struct merge_options_internal`(:319)（strmap：conflicts/merged/renames/deferred）、`struct conflict_info`(:476)；`merge_incore_recursive`(:5449) → `merge_ort_internal`(:5333) → `merge_incore_nonrecursive`(:5423) → `merge_ort_nonrecursive_internal`(:5265)：`collect_merge_info`(:1742) → `detect_and_process_renames`(:3557) → `process_entries`(:4502)；`merge_switch_to_result`(:4931) 写回；`record_conflicted_index_entries`(:4652) | 递归虚拟 base + 路径级三态表 |
| `merge-ll.c` | `ll_merge`(:410)、`ll_xdl_merge`(:104)、`ll_binary_merge`(:59)、`ll_union_merge`(:150) | 单文件低层行合并（唯一真正产生冲突标记的地方） |
| `merge.c` | `try_merge_strategy`(:791)、`merge_ort_recursive`(:835)、`unpack_trees`(:778)、`commit_tree`(:1006/:1033) | `git merge` 编排：清工作区 → ort → 写结果 → 造 merge commit |
| `entry.c` | `checkout_entry_ca`(:482)、`write_entry`(:283) | 把 index 条目「实化」到工作区（写文件/symlink、mode、stat 校验） |
| `unpack-trees.c` / `.h` | `unpack_trees`（定义在 unpack-trees.c，调用点 :403/:548 checkout_entry）、`struct unpack_trees_options`(:57)、`oneway_merge`/`twoway_merge` | 把树转换为 index 变更，并驱动 checkout_entry |

### 7.5 merge 数据流

```
builtin/merge.c:791 try_merge_strategy("ort", ...)
  ├─ unpack_trees(:778)                              # 先把工作区/索引对齐到 HEAD（防止脏树）
  ├─ merge_ort_recursive(:835) → merge_incore_recursive(merge-ort.c:5449)
  │    └─ merge_ort_internal(:5333)：多个 merge base 时递归合成 virtual commit（:5375-5407）
  │         └─ merge_ort_nonrecursive_internal(:5265)
  │              ├─ collect_merge_info(:1742)        # 三棵树递归 diff，建 path→merge info
  │              ├─ detect_and_process_renames(:3557)
  │              ├─ process_entries(:4502)           # 逐路径三态决策（clean/冲突/删除…）
  │              └─ 返回 working_tree_oid → result->tree
  ├─ merge_switch_to_result(:4931)                   # 更新 index：干净项写 stage0，冲突项写 1/2/3
  ├─ checkout_entry（entry.c:482，经 unpack-trees.c:403/548）  # 冲突文件写工作区（带 <<<<<<< 标记）
  └─ commit_tree(:1006) + update ref                  # merge commit（HEAD、reflog 消息 "merge ..."）
```

`git stash apply` 走的是「对 stash 的 tree 做两路/三方合并」：`builtin/stash.c:591 do_apply_stash` →
`merge_incore_nonrecursive(:635)` 或 `merge_ort_nonrecursive(:667)`，再 `unpack_trees`(:969) 写回。

### 7.6 复刻启示（diff/merge）

- 最小复刻只需要：**两棵树递归比较 → 按路径产出 (status, old_oid, new_oid)**，输出 unified diff 或 name-status。
  rename 检测（`diffcore-rename`）可以完全推迟；pickaxe/order/break 更不必。
- merge 最小可用 = 三方逐路径决策表（base/ours/theirs 的 8 种组合，git 的 `process_entries` 本质）+ `ll_merge` 行合并 + 冲突写 index stage 1/2/3 + 冲突标记。
  递归 ancestor 合成（多个 merge base）可以推迟到有 octopus/复杂历史时。
- `code` 包可以叠加自己的价值：commit 时存 AST 快照（`Ccode_tree` JSON），diff 时先做文本 diff，再对命中文件做 **AST/语义 diff**（复用 parser/tree/opt），这是 git 没有的能力。
- 风险：`process_entries` 的路径级决策和 rename 检测是 merge-ort 一半的代码量；**不要假装实现 rename merge**，先在文档写清「不支持 rename，按 delete+add 处理」。

---

## 8. 关键数据流 15 条（含 6 条主干：D1/D3/D4/D5/D6/D7）

> 标记：**主干**=PT106 P0 必须复刻；其余为后续轮次。链头是命令入口，箭头右侧是落盘产物。

**D1（主干）`git add <path>` → index**
`builtin/add.c:675 add_files_to_cache → read-cache.c:4104 run_diff_files(worktree vs index) → update_callback → add_to_index(:859) → index_fd(:918) → index_mem(:540) → odb_write_object(blob) → add_index_entry(:1454) → builtin/add.c:691 write_locked_index(:3400)`
产物：`.git/objects/xx/yyyy`（blob）+ `.git/index`（更新后的 path→oid）。

**D2 `git update-index --cacheinfo <mode>,<oid>,<path>` → index**
`builtin/update-index.c:915 cmd_update_index → add_cacheinfo(:417) → add_index_entry(:1454) → :1315 write_locked_index`
产物：`.git/index`（不写 ODB）。用途：plumbing 拼提交时替代 `add`。

**D3（主干）`git commit -m msg` → 对象库 + refs**
`builtin/commit.c:1836 prepare_index(:351) → refresh_index(:347) + cache_tree_update(:424/464/488/537)（写 tree 对象）→ write_locked_index；:1836 prepare_to_commit（消息/钩子）；:1936 commit_tree_extended(cache_tree->oid, parents) → commit.c:1720 write_commit_tree → :1839 odb_write_object_ext(commit)；:1943 update_head_with_reflog(sequencer.c:1289) → ref_transaction_update("HEAD") + ref_transaction_commit(refs.c:2788) → files_transaction_finish(:3344)（HEAD.lock + reflog append + rename）`
产物：tree 对象（可能多个）+ commit 对象 + `refs/heads/<branch>` 指向新 commit + `.git/logs/HEAD` 一行。

**D4（主干）`git write-tree` → tree 对象**
`builtin/write-tree.c → cache-tree.c:810 write_index_as_tree → read_index_from(:2373) → cache_tree_update(:526) → update_one(:306) → odb_write_object_ext(OBJ_TREE)(:510) → 输出根 tree OID`
产物：`.git/objects/**` 中的 tree 对象链。**不调用 commit，也不改 refs。**

**D5（主干）`git hash-object -w file` → blob**
`builtin/hash-object.c:64 → hash_object(:38)/hash_fd(:23) → index_fd(:918) → index_mem(:540) → hash_object_file(:459) → odb_write_object(:575)；-w 无则只打印 OID 不写库`
产物：blob 对象（`-w` 时）/ stdout OID。

**D6（主干）`git cat-file -t|-p <oid>` → stdout**
`builtin/cat-file.c:1182 → cat_one_file(:133)：-t/-s/-e → odb_read_object_info_extended(:447)/odb_has_object(:559)；-p → odb_read_object_info(:216) + odb_read_object(:492)；tree 类型转调 ls-tree(:221-224)`
产物：无（只读），stdout 文本/字节。

**D7（主干）`git rev-parse <rev>` → stdout OID**
`builtin/rev-parse.c:699 → repo_get_oid(:1538) → object-name.c:1083 get_oid_1（HEAD/短 OID/`^{tree}`/`~n`/`^n`/`@{-1}`/`:/re`）→ refs_resolve_ref_unsafe(:2142) → 逐级 peel`
产物：无（只读）。

**D8 `git update-ref [-m msg] <ref> <new> [<old>]` → refs**
`builtin/update-ref.c:810 → 单发 refs_update_ref(:900) → refs.c:1623；`--stdin` 用命令表(:673)：update/create/delete/verify/symref-*/option/start/prepare/abort/commit → ref_transaction_commit(:2788) → files_transaction_finish(:3344)/packed_transaction_finish(:1779)`
产物：`refs/...` 文件或被重写的 `packed-refs`，外加 reflog 行。

**D9 `git symbolic-ref <name> <ref>` → HEAD**
`builtin/symbolic-ref.c:46 → refs_update_symref(:91)（写 `ref: <ref>` 进 .lock 再 rename）；读用 refs_resolve_ref_unsafe(:23)`
产物：`HEAD`（或任意 symbolic ref 文件）。

**D10 `git checkout/-switch/-restore` → 工作区 + HEAD**
`builtin/checkout.c:2165/2217/2256 → switch_branches(:1210) → merge_working_tree(:873)：reset_tree(:789, oneway_merge) 或 unpack_trees(2 trees, twoway_merge)(:951) → cache_tree_update(:960) → write_locked_index(:962) → refs_update_ref(HEAD, :1054, detached) / refs_update_symref(HEAD, :1067, 切分支)`
产物：工作区文件 + `.git/index` + `HEAD`。`restore` 复用 checkout 的路径处理，核心落盘是 `entry.c:482 checkout_entry_ca → :283 write_entry`。

**D11 `git reset --hard|--mixed|--soft` → index/工作区/HEAD**
`builtin/reset.c:336 cmd_reset → parse_args(:247) → reset_index(:62)：unpack_trees(:117)（HARD/MIXED 更新 index，MIXED 不碰工作区）→ prime_cache_tree(:126) → write_locked_index(:530)；非 soft 时 reset_refs（refs_update_ref ORIG_HEAD/HEAD :313/:320）；SOFT 只移 HEAD`
产物：index / 工作区 / HEAD 三者的组合变化。

**D12（合并）`git merge <branch>`**
`builtin/merge.c:791 try_merge_strategy → :778 unpack_trees（清脏树）→ :835 merge_ort_recursive → merge-ort.c:5449/5423/5265 collect → renames → process_entries → merge_switch_to_result(:4931) 写 index + checkout_entry 写工作区 → commit_tree(:1006) + update ref`
产物：合并 tree/commit、index（冲突 stage 1/2/3）、工作区冲突标记、HEAD。

**D13（历史）`git log` / `git rev-list`**
`builtin/log.c:394 cmd_log_init → :319 setup_revisions(revision.c:3048) → :409 prepare_revision_walk(:4019)（uninteresting 传播、limit_list(:1446)、topo 排序 sort_in_topological_order(commit.c:938)）→ :417 while(get_revision(:4746)); show_log`
产物：无（只读），stdout。`rev-list` 是同一 rev_info 的极简输出器（builtin/rev-list.c:748）。

**D14（维护）`git gc`**
`builtin/gc.c:568 cmd_gc → :565 odb_optimize(odb.h:121 策略) → 后端 repack：odb/source-files.c optimize（include pack-objects.h/repack.h）→ builtin/pack-objects.c:5164 cmd_pack_objects → write_pack_file(:1334) → pack-write.c（write_pack_header:364、.idx/.rev）→ :744 commit_graph_write；另做 packed refs、prune、reflog expire`
产物：`.git/objects/pack/*.pack/.idx`、`packed-refs`、commit-graph。**master 已重构为 odb_optimize；旧版是直接 exec `git repack/pack-objects`（未逐一核实 2.56 子进程细节）。**

**D15 `git stash push` / `git stash apply`**
`builtin/stash.c:2414 cmd_stash → save_stash(:1972) → do_push_stash(:1627) → do_create_stash(:1449) → stash_working_tree(:1398) + commit_tree(:1584) → refs_update_ref(refs/stash)(:1090)`；
`apply → do_apply_stash(:591) → merge_incore_nonrecursive(:635)/merge_ort_nonrecursive(:667) → unpack_trees(:969)`。
产物：`.git/refs/stash` + stash commit（两个/三个 parent）+ 工作区恢复。

---

## 9. 「iwant code 包最小 C++ 复刻」：应保留的核心概念 / 可简化项

> 上下文：`ai/kb/25-code-database-kb.md` 定义 code 包是「代码理解/生成引擎」；P106 路线图（`doc/code-database/103-p106-git-vcs-map.md`）
> 要新增 `Ccode_vcs` worker（对象库 `.code/`、无压缩、SHA-256）并复用现有 `tree/opt/parser` 做语义增强。
> 现状（R1，读 `src/code/code_vcs.h`）：已实现 `init/hash-object/cat-file/rev-parse/status/help` 六个子命令；
> `.code/{objects,refs/heads,HEAD,index}`；对象明文 `<type> <size>\0payload`；SHA-256；index 是扁平文本；**未接 `Ccode` 动作表（19 条）**。

### 9.1 必须保留的核心概念（12 条，每条都有 git 源码依据）

| # | 概念 | git 证据 | 复刻要求 |
| --- | --- | --- | --- |
| 1 | 内容寻址：OID = H(`<type> <size>\0` + payload) | `object-file.c:459`、`gitformat-loose` | 对象头必须带类型与十进制长度；payload 原样参与哈希 |
| 2 | 四类对象的**语义分层**：blob=字节、tree=目录、commit=快照+父链、tag=命名 | `object.h`、`tree.c`、`commit.c`、`tag.c` | 至少 blob 先行；tree/commit 的字节格式要一次定对，否则后续 OID 全变 |
| 3 | tree 条目二进制格式：`<octal mode> SP <name> NUL <raw oid>`，无长度前缀，按名字排序 | `cache-tree.c:490`、`tree.c:14/175` | 自己实现「目录序」比较（目录名等价 name+"/"） |
| 4 | commit 字段顺序：tree、parent*、author、committer、encoding?、extra*、空行、message；父顺序参与哈希 | `commit.c:1677-1718`、:1692-1696 | 时间戳/时区格式固定；message 原样 |
| 5 | refs 是文件；HEAD 是 `ref: <ref>` 符号引用；**lockfile + rename** 原子替换 | `refs/files-backend.c:1884`、`builtin/symbolic-ref.c:91` | 不能直接覆盖写；`.code/HEAD.lock` → rename |
| 6 | 更新带旧值校验（CAS）：old_oid 必须匹配才允许更新 | `refs/refs-internal.h:88`（REF_HAVE_OLD）、`files-backend.c:2708` | `rev-parse`/`update` 都要能指定 old |
| 7 | index = 有序 path→(mode, oid, stage) + 锁；commit 的输入 | `read-cache-ll.h:22/166`、`read-cache.c:2222/3400` | 排序 + stage 字段（冲突）从第一天就留 |
| 8 | 目录分片：`objects/<oid[0:2]>/<oid[2:]>` | `object-file.c:60` | 避免单目录文件过多；与 SHA-256 64 hex 天然兼容 |
| 9 | 命令分两层：plumbing（可脚本化、输出 OID/机器可读）+ porcelain（面向人） | `builtin/*.c` 的命名与输出 | `Ccode_vcs::run()` 子命令先做 plumbing（init/hash-object/cat-file/rev-parse/update-ref/write-tree/commit-tree/ls-tree） |
| 10 | status 三态：index vs 工作区 vs HEAD（`??`/`M`/`A`/`D`） | `read-cache.c update_callback`、`wt-status`（未展开） | R1 的 status 已做 index vs 工作区；补 HEAD 后才是完整三态 |
| 11 | reflog 行：`<old> <new> <committer>\t<msg>`，append-only | `files-backend.c:2007` | 可选但建议 R3 起实现，log --walk-reflogs 与 gc 都用 |
| 12 | 历史 = commit 父链；遍历 = date/topo 排序 + uninteresting 传播 | `revision.c:3048/4019/4746`、`commit.c:938` | log/rev-list 的最小版：父链 DFS + 日期排序即可 |

### 9.2 可简化 / 应明确推迟（写进文档，不假装实现）

| 可简化项 | git 原实现 | 最小复刻的取舍 | 代价/备注 |
| --- | --- | --- | --- |
| zlib 压缩 | loose 对象 deflate | **不压缩**（`Ccode_vcs` R1 已如此） | `.code` 目录更大；与 `.git` 不互通（已声明不做互操作） |
| packfile / .idx / delta / bitmap | `packfile.c`、`pack-write.c`、`pack-objects.c`、`builtin/pack-objects.c` | **不做**；`gc` 只做「无用对象清理」或直接不实现 | 存储与 clone 效率；R14 远程时再议 |
| packed-refs / reftable | `refs/packed-backend.c`、`refs/reftable-backend.c` | 只做 loose refs | ref 数量大时慢，可后续加 |
| cache-tree | `cache-tree.c` | 每次 commit 全量建树（也可加个简单缓存） | O(文件数) 而非 O(改动数)；实现更简单、更不易错 |
| index stat 缓存 / racy-git | `read-cache.c refresh_index` | 最小版可每次全量 hash 文件 | status 慢；mtime 快速路径可作为优化项 |
| split index / sparse / fsmonitor / untracked cache | index 扩展段 | 全部不做 | 与正确性无关 |
| ref 多后端/多 ref 原子事务/目录冲突校验 | `refs.c` 事务 + `refs_verify_refnames_available:2818` | 单 ref 更新 + HEAD 特判即可 | 并发安全仍需 `lockfile`；多 ref 原子性后续补 |
| diffcore 十阶段 | `diffcore_std:7456` | 先做「tree/tree 递归 + 文本行 diff」，rename 检测推迟 | `-M` 类选项不可用 |
| merge-ort 递归 base / rename / directory-rename | `merge-ort.c:5333/3557` | 先做三方逐路径 + 行合并（`merge-ll` 级） | 复杂历史/重命名合并会误判，文档写明 |
| hooks / 签名 / attributes-filters / submodule / worktree / sequencer(rebase/cherry-pick/bisect) | 分散在 sequencer.c、config.c、attr.c 等 | 全部推迟 | 不影响 P0 闭环 |
| alternates / replace / commit-graph / shallow / partial clone | `odb.h`、`commit-graph.c`、`shallow.c` | 全部推迟 | 复刻不需要 |

### 9.3 建议的 C++ 类划分（映射到 `src/code/`）

按 git 层次 1:1 映射到「一个 worker 内部多个小类」，而不是每层一个 Object 类（避免包内类爆炸；`Object` 只挂在命令对象/worker 上）：

| 建议类 | 对应 git | 接口要点 | 现有落点 |
| --- | --- | --- | --- |
| `Ccode_vcs`（已存在） | `builtin/*.c` 编排 | `run(vector<string>&)` 子命令路由；错误行 `vcs_error: ...`；返回 0/1 | `src/code/code_vcs.h:24` |
| `Ccode_vcs_odb` | `odb.c` + `odb/source-loose.c` + `object-file.c` | `write_object(type, buf) -> sha`；`read_object(sha) -> type/buf`；`has_object`；分片路径；tmp+rename；去重 `freshen` | 从 `code_vcs.cpp` 的 `store_object/read_object/hash_blob` 抽出 |
| `Ccode_vcs_index` | `read-cache.c` | `load/save`、`add(path, mode, oid, stage)`、`remove`、`find`、`write_locked`（`.code/index.lock`） | 现在 `load_index` 是扁平文本（map）；补 stage 与锁 |
| `Ccode_vcs_refs` | `refs.c` + `refs/files-backend.c` | `read_ref`、`resolve`（HEAD 符号引用递归）、`update(ref, old, new)`、`update_symref`、可选 reflog append | 现在 `resolve_rev` 只读；补写与锁 |
| `Ccode_vcs_tree` | `cache-tree.c` + `tree.c` | `write_tree(index) -> tree_sha`（递归建 tree）；`parse_tree`；排序比较 | R3 新增 |
| `Ccode_vcs_commit` | `commit.c` | `build_commit(tree, parents, author, msg) -> sha`；`parse_commit`（字段+父链） | R3/R4 新增 |
| `Ccode_vcs_walk` | `revision.c` | `log/rev_list(start, limit)`：父链遍历 + 日期排序 + 去重 | R4/R9 |
| `Ccode_vcs_diff` | `diffcore` 的最小集 | 两树递归 → `(path, status, old_sha, new_sha)`；unified 文本输出 | R5 |
| `Ccode_vcs_merge` | `merge-ort` 的最小集 | 三方逐路径决策 + `ll_merge` + stage 1/2/3 | R8+ |

### 9.4 C++ 落地硬约束（从 git 源码反推）

1. **二进制安全**：对象读写全程 `std::vector<unsigned char>`/`fread/fwrite`，不能用 `std::string`+`printf("%s")` 处理 payload；commit/tag 文本里可以含任意字节。
2. **OID 字符串统一小写 64 hex**（`CfileHash::sha256_hex` 已有；`src/file/fileHash.h`），路径拼 `objects/<2>/<62>`。
3. **所有写操作走「同目录临时文件 → fsync → rename」**：对象、index、ref、HEAD 全部适用（git 的 `finalize_object_file_flags` / `lockfile` 逻辑）。
4. **路径统一 `/`**，仓库内相对路径；拒绝 `..`、绝对路径、超长（4096）、目录结尾 `/`（git `verify_path`，`update-index.c:423` 调用）。
5. **三态返回码**遵守 iwant `AGENTS.md`：`<0` 失败/不动作、`0` 成功、`>0` 结果或失败；不要用 OID/字节数当状态码。
6. **stage 字段**：`0` 普通、`1/2/3` 冲突（base/ours/theirs）；tree 生成时只写 stage 0，冲突 index 不允许 write-tree（git `WRITE_TREE_UNMERGED_INDEX`）。
7. **空树 OID 不要硬编码 sha1/sha256 常量**：用 `hash("<type> <size>\0")` 现算（git 从 `the_hash_algo->empty_tree` 取，`hash.h:325` / `merge-ort.c:5360`）。
8. **大文件**：R1 用 64 MiB 上限（`code_vcs.cpp:23`）是合理的；对象写入如需流式，参考 `object-file.c:index_stream_convert_blob:583` 与 `odb/streaming.c`。
9. **错误信息**：git 的成功/失败分层（stdout 只出机器可读结果，诊断走 stderr）值得照抄；`Ccode_vcs` 现有的 `vcs_*=` 行保持。
10. **不要用 `system()` 调外部 git 做实现**（`AGENTS.md` 第 6 节）：要么自己写，要么不做；测试可用本机 `git.exe` 当 oracle（`04-minimal-impl.md` 详述）。

### 9.5 与 git 的明确偏离（应写进 `code_vcs.h` 注释与 P106 文档）

| 维度 | git | `Ccode_vcs`（目标） | 状态 |
| --- | --- | --- | --- |
| 仓库目录 | `.git/` | `.code/` | R1 已定 |
| OID | SHA-1 默认（SHA-256 可选） | SHA-256（64 hex） | R1 已定 |
| 压缩 | zlib deflate | 明文 | R1 已定 |
| index | DIRC v2 二进制 + stat | 扁平文本 `<sha> <path>` | R1 临时；R2 可升级加 mode/stage |
| refs | loose+packed+reflog+lock | loose 文本；无 packed/reflog（R1） | R6 补写/锁/reflog |
| 对象类型 | blob/tree/commit/tag | R1 仅 blob | R3/R7 补 |
| 命令面 | 100+ | R1 6 子命令 | 按 P106 §5 排程 |
| 语义增强 | 无 | commit 带 AST 快照、diff 走 parser/tree/opt | 后续轮次，属 code 包差异化 |

### 9.6 风险清单（Lead 排期时注意）

- **index 无 stat 缓存** → `status` 必须内容比较或信任 mtime；如果只比 mtime，会误判「同秒修改」。
- **路径大小写/Unicode/长路径**（Windows）→ 与 git 的 `is_ntfs_dotgit` 等防护不同层；最小版统一 `std::string` + `/` 归一化即可，但要在文档写明不支持。
- **并发**：两个进程同时 `add`/`commit` 时，index/HEAD/对象的锁顺序会死锁（git 用「按 refname 排序加锁」`files-backend.c:2708` 规避）；最小版应**同一时刻只允许一个进程写库**或在文档声明单写者。
- **rename 检测缺失** → `git diff` 会把重命名显示成删除+新增；`code` 包的 AST diff 可部分弥补。
- **merge 无 rename** → 合并结果可能重复文件；文档必须写明限制，不能宣称与 git 行为一致。

---

## 10. 覆盖文件清单（本轮实际查阅的 git 源文件，共 70 个）

| 层 | 数量 | 文件 |
| --- | --- | --- |
| 对象层 | 17 | `object.c` `object.h` `object-file.c` `object-file.h` `object-name.c` `odb.c` `odb.h` `odb/source.h` `odb/source-loose.c` `odb/source-files.c` `odb/source-packed.c` `tree.c` `tree.h` `commit.c` `commit.h` `tag.c` `tag.h` |
| 索引层 | 6 | `read-cache.c` `read-cache-ll.h` `cache-tree.c` `builtin/update-index.c` `builtin/add.c` `builtin/commit.c` |
| 引用层 | 7 | `refs.c` `refs.h` `refs/refs-internal.h` `refs/files-backend.c` `refs/packed-backend.c` `builtin/update-ref.c` `builtin/symbolic-ref.c` |
| plumbing 命令 | 6 | `builtin/write-tree.c` `builtin/commit-tree.c` `builtin/hash-object.c` `builtin/cat-file.c` `builtin/ls-tree.c` `builtin/read-tree.c` |
| 差异层 | 9 | `diff.c` `diff.h` `builtin/diff.c` `diffcore-break.c` `diffcore-rename.c` `diffcore-pickaxe.c` `diffcore-order.c` `diffcore-rotate.c` `diffcore-delta.c`（其中 `diff.h` 计入差异层头文件） |
| 合并层 | 7 | `merge-ort.c` `merge-ort.h` `merge-ll.c` `merge.c` `entry.c` `unpack-trees.c` `unpack-trees.h` |
| 历史遍历 | 4 | `revision.c` `revision.h` `builtin/log.c` `builtin/rev-list.c` |
| reflog | 2 | `reflog.c` `builtin/reflog.c` |
| gc/pack | 5 | `builtin/gc.c` `builtin/pack-objects.c` `pack-write.c` `packfile.c` `pack-objects.c` |
| porcelain | 6 | `builtin/checkout.c` `builtin/reset.c` `builtin/branch.c` `branch.c` `builtin/tag.c` `builtin/stash.c` |
| 跨层辅助 | 1 | `sequencer.c`（`update_head_with_reflog`） |

> 说明：计数含头文件（70 = 17+6+7+6+9+7+4+2+5+6+1）；`diff.h`/`revision.h`/`tree.h` 等按所属层归入，`sequencer.c` 单列跨层辅助。另有 2 个 git 官方文档（`gitformat-loose.adoc`、`git-hash-object.adoc`）与 `builtin/write-tree.c` raw 全文经 web 拉取核对。

iwant 侧上下文只读文件：`src/code/code_vcs.h`、`src/code/code_vcs.cpp`（前 120 行）、`src/code/code_action.h`、`ai/kb/25-code-database-kb.md`、`doc/code-database/103-p106-git-vcs-map.md`（前 40 行）；未修改任何文件。

---

## 11. 引用 URL

### 11.1 源码基线（本文所有 file:line 的来源）

- 仓库快照（tar 包，master，2026-12-01 拉取）：<https://codeload.github.com/git/git/tar.gz/refs/heads/master>
- 版本事实：`GIT-VERSION-GEN` → `DEF_VER=v2.56.GIT`；`Documentation/RelNotes/2.56.1.adoc`

### 11.2 源码文件（raw.githubusercontent.com，master；行号见文中）

- 对象层：<https://raw.githubusercontent.com/git/git/master/object.c>、<https://raw.githubusercontent.com/git/git/master/object.h>、<https://raw.githubusercontent.com/git/git/master/object-file.c>、<https://raw.githubusercontent.com/git/git/master/object-file.h>、<https://raw.githubusercontent.com/git/git/master/object-name.c>、<https://raw.githubusercontent.com/git/git/master/odb.c>、<https://raw.githubusercontent.com/git/git/master/odb.h>、<https://raw.githubusercontent.com/git/git/master/odb/source.h>、<https://raw.githubusercontent.com/git/git/master/odb/source-loose.c>、<https://raw.githubusercontent.com/git/git/master/odb/source-files.c>、<https://raw.githubusercontent.com/git/git/master/odb/source-packed.c>、<https://raw.githubusercontent.com/git/git/master/tree.c>、<https://raw.githubusercontent.com/git/git/master/tree.h>、<https://raw.githubusercontent.com/git/git/master/commit.c>、<https://raw.githubusercontent.com/git/git/master/commit.h>、<https://raw.githubusercontent.com/git/git/master/tag.c>、<https://raw.githubusercontent.com/git/git/master/tag.h>
- 索引层：<https://raw.githubusercontent.com/git/git/master/read-cache.c>、<https://raw.githubusercontent.com/git/git/master/read-cache-ll.h>、<https://raw.githubusercontent.com/git/git/master/cache-tree.c>、<https://raw.githubusercontent.com/git/git/master/builtin/update-index.c>、<https://raw.githubusercontent.com/git/git/master/builtin/add.c>、<https://raw.githubusercontent.com/git/git/master/builtin/commit.c>
- 引用层：<https://raw.githubusercontent.com/git/git/master/refs.c>、<https://raw.githubusercontent.com/git/git/master/refs.h>、<https://raw.githubusercontent.com/git/git/master/refs/refs-internal.h>、<https://raw.githubusercontent.com/git/git/master/refs/files-backend.c>、<https://raw.githubusercontent.com/git/git/master/refs/packed-backend.c>、<https://raw.githubusercontent.com/git/git/master/builtin/update-ref.c>、<https://raw.githubusercontent.com/git/git/master/builtin/symbolic-ref.c>
- plumbing：<https://raw.githubusercontent.com/git/git/master/builtin/write-tree.c>、<https://raw.githubusercontent.com/git/git/master/builtin/commit-tree.c>、<https://raw.githubusercontent.com/git/git/master/builtin/hash-object.c>、<https://raw.githubusercontent.com/git/git/master/builtin/cat-file.c>、<https://raw.githubusercontent.com/git/git/master/builtin/ls-tree.c>、<https://raw.githubusercontent.com/git/git/master/builtin/read-tree.c>
- 差异/合并：<https://raw.githubusercontent.com/git/git/master/diff.c>、<https://raw.githubusercontent.com/git/git/master/diff.h>、<https://raw.githubusercontent.com/git/git/master/builtin/diff.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-break.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-rename.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-pickaxe.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-order.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-rotate.c>、<https://raw.githubusercontent.com/git/git/master/diffcore-delta.c>、<https://raw.githubusercontent.com/git/git/master/merge-ort.c>、<https://raw.githubusercontent.com/git/git/master/merge-ort.h>、<https://raw.githubusercontent.com/git/git/master/merge-ll.c>、<https://raw.githubusercontent.com/git/git/master/merge.c>、<https://raw.githubusercontent.com/git/git/master/entry.c>、<https://raw.githubusercontent.com/git/git/master/unpack-trees.c>、<https://raw.githubusercontent.com/git/git/master/unpack-trees.h>
- 历史/reflog/gc/pack：<https://raw.githubusercontent.com/git/git/master/revision.c>、<https://raw.githubusercontent.com/git/git/master/revision.h>、<https://raw.githubusercontent.com/git/git/master/builtin/log.c>、<https://raw.githubusercontent.com/git/git/master/builtin/rev-list.c>、<https://raw.githubusercontent.com/git/git/master/reflog.c>、<https://raw.githubusercontent.com/git/git/master/builtin/reflog.c>、<https://raw.githubusercontent.com/git/git/master/builtin/gc.c>、<https://raw.githubusercontent.com/git/git/master/builtin/pack-objects.c>、<https://raw.githubusercontent.com/git/git/master/pack-write.c>、<https://raw.githubusercontent.com/git/git/master/packfile.c>、<https://raw.githubusercontent.com/git/git/master/pack-objects.c>、<https://raw.githubusercontent.com/git/git/master/sequencer.c>
- porcelain：<https://raw.githubusercontent.com/git/git/master/builtin/checkout.c>、<https://raw.githubusercontent.com/git/git/master/builtin/reset.c>、<https://raw.githubusercontent.com/git/git/master/builtin/branch.c>、<https://raw.githubusercontent.com/git/git/master/branch.c>、<https://raw.githubusercontent.com/git/git/master/builtin/tag.c>、<https://raw.githubusercontent.com/git/git/master/builtin/stash.c>

### 11.3 官方格式/技术文档

- loose 对象格式：<https://git-scm.com/docs/gitformat-loose>、raw：<https://raw.githubusercontent.com/git/git/master/Documentation/gitformat-loose.adoc>
- index 格式（v2/v3/v4、扩展段）：<https://git-scm.com/docs/gitformat-index>、raw：<https://raw.githubusercontent.com/git/git/master/Documentation/gitformat-index.adoc>
- packfile 格式：<https://git-scm.com/docs/gitformat-pack>、raw：<https://raw.githubusercontent.com/git/git/master/Documentation/gitformat-pack.adoc>
- commit-graph 格式：<https://git-scm.com/docs/gitformat-commit-graph>、raw：<https://raw.githubusercontent.com/git/git/master/Documentation/gitformat-commit-graph.adoc>
- reftable 格式：<https://raw.githubusercontent.com/git/git/master/Documentation/technical/reftable.adoc>
- 其他格式文档索引：<https://raw.githubusercontent.com/git/git/master/Documentation/gitformat-signature.adoc>、`Documentation/gitformat-bundle.adoc`、`Documentation/gitformat-chunk.adoc`

### 11.4 命令文档（git-scm.com，供 03 号文档交叉核对）

<https://git-scm.com/docs/git-hash-object>、<https://git-scm.com/docs/git-write-tree>、<https://git-scm.com/docs/git-commit-tree>、<https://git-scm.com/docs/git-update-ref>、<https://git-scm.com/docs/git-symbolic-ref>、<https://git-scm.com/docs/git-update-index>、<https://git-scm.com/docs/git-cat-file>、<https://git-scm.com/docs/git-ls-tree>、<https://git-scm.com/docs/git-read-tree>、<https://git-scm.com/docs/git-checkout>、<https://git-scm.com/docs/git-restore>、<https://git-scm.com/docs/git-reset>、<https://git-scm.com/docs/git-branch>、<https://git-scm.com/docs/git-tag>、<https://git-scm.com/docs/git-stash>、<https://git-scm.com/docs/git-diff>、<https://git-scm.com/docs/git-merge>、<https://git-scm.com/docs/git-gc>、<https://git-scm.com/docs/git-pack-objects>、<https://git-scm.com/docs/git-reflog>、<https://git-scm.com/docs/git-rev-list>、<https://git-scm.com/docs/git-rev-parse>、<https://git-scm.com/docs/git-log>、<https://git-scm.com/docs/git-commit>
- Pro Git 第 10 章（Git Internals，概念对照）：<https://git-scm.com/book/en/v2/Git-Internals-Plumbing-and-Porcelain>

---

## 12. 不确定 / 需实测确认（写清楚，别当事实用）

1. **更名的准确版本号**：`object-store.* → odb.*`、`merge-recursive.c` 移除、`*.txt → *.adoc` 迁移、`restore/switch` 并入 checkout，本文只核实了 master 快照状态，**未核实各变更首次发布的版本**（需要 `git log --follow`/RelNotes 对比）。
2. **reftable 默认后端**：`refs/reftable-backend.c` 存在，但 master 默认仍是 files（`git init` 默认 format）；切换计划未核实。
3. **`git gc` 在 2.56 的执行细节**：`builtin/gc.c:565` 调 `odb_optimize`，后端 `odb/source-files.c` 会触发 repack；但 repack 具体是 fork/exec `git pack-objects` 还是进程内调用，**本轮未读到证据**，需实测/读 `repack.h` 相关实现。
4. **cache-tree 的 `prefix` 语义**：`write_index_as_tree(... prefix)` 取子树 OID 的行为已读代码确认，但 `--prefix` 与稀疏 index 的交互未实测。
5. **merge 冲突时 index 的精确 stage 布局**：`merge_switch_to_result → record_conflicted_index_entries` 写了 stage 1/2/3，但 remove/resolve 细节未逐行读，需用真实冲突仓库实测确认。
6. **`git restore` 的选项覆盖度**：实现已确认在 `builtin/checkout.c:2256`，但哪些选项走 checkout/restore 共享路径、哪些是 restore 特有，未逐项核对（03 号文档负责命令语义）。
7. **racy-git 的精确时间容差**：`refresh_index` 内部判断（`read-cache.c:1513` 起）本轮只读到入口，未读完；需实测或读完全文。
8. **`code` 包 R1 与 git 的等价性**：`Ccode_vcs` 的 status 目前只比较 index vs 工作区（未比 HEAD），且 index 无 mode/stage；本文 §9 的「待补」以 P106 文档排程为准，实际实现状态以代码为准。
