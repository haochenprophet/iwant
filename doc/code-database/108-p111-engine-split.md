# 108 P111：`Ccode_vcs` 引擎拆分（`Ccode_vcs_odb` / `Ccode_vcs_refs`）

> **轮次**：P111 = P110 建议的**引擎拆分**主线（[107-p110-merge.md](107-p110-merge.md) §6 第 1 条；
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §5.2 的 10 个 `CcodeVcs*` worker
> 的第 1/2 个落地）。104 §4.5 原排程里 P111 = R6（remote/fetch/pull/push/clone 7 命令）**顺延**，
> 本轮先补 P108–P110 连续三轮累积的引擎债；排程偏差见 §1.4。
> **任务**：P110 合流后 `code_vcs.cpp` **4,476 行**（单类单文件）；P111 把「对象库」与「引用/原子写」
> 两层抽成独立 worker：`Ccode_vcs_odb`（对象库 + 共享底层工具）与 `Ccode_vcs_refs`（refs/HEAD/
> reflog/lock+rename/rev 解析），`Ccode_vcs` 只留命令层与 index/add/status/checkout/merge 内核。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的
> note 末尾追加 `; P111 Odb/Refs split`（条目数 35 不变）。`src/code/code_vcs*`、
> `build.ps1`/`build_gen.ps1`、`smoke.ps1` 由 P111 实现轮（split-worker）/Lead 改，本文不越界。
> **证据**：只读核对 P110 实现快照（2026-12-01）：`code_vcs.cpp` **4,476 行**、`code_vcs.h`
> **216 行**（本文实测）；P111 拆分的文件名/类名/成员清单已由 split-worker 定稿并开始落地
> （`code_vcs_odb.h` **131 行**、`code_vcs_refs.h` **54 行**，2026-12-01 01:47 实现快照；
> `.cpp` 待落地）。**行号以函数名为准**，实测数字用 `<!-- LEAD: ... -->` 占位。
> **输出契约**：拆分只挪内部结构，**`vcs_*` stdout 行、`vcs_error:`/`vcs_warn:` stderr 行、
> 退出码、`.code/` 文件字节格式全部冻结**；smoke **529** 条断言与 `vcs_oracle.ps1` 必须零回归。

---

## 0. 结论摘要

1. **三层结构**：`Ccode_vcs`（命令层，唯一实现 `run()`/`cmd_*`/stdout 输出）→
   `Ccode_vcs_refs`（引用层）→ `Ccode_vcs_odb`（对象库 + 共享底层工具）。三个类都
   `: public Object`、单类单文件、**worker 不实现 `deal_cmd`、不进动作表**（104 §5.1/§5.2）。
2. **新增 4 个文件**：`src/code/code_vcs_odb.h/.cpp`（类 `Ccode_vcs_odb`）、
   `src/code/code_vcs_refs.h/.cpp`（类 `Ccode_vcs_refs`）；`code_vcs.h/.cpp` 保留。
   不新增 `code_vcs_util.*`（P111 文件范围只允许这两个模块，见 §6.5）。
3. **切分线**：对象层管「**字节 ↔ oid**」——对象信封 `"<type> <size>\0<payload>"`、SHA-256、
   loose 对象扇出存储/去重/原子写、树展开、commit 解析；引用层管「**oid ↔ 名字**」——
   `refs/heads/*`、`refs/tags/*`、HEAD（symbolic/detached）、reflog、`lock+rename` 原子更新、
   rev 名解析、tag 剥离。
4. **方法归属**：`Ccode_vcs_odb` 承接 16 个方法（含新增 `has_object`），`Ccode_vcs_refs`
   承接 14 个方法（含新增 `ref_path`）；`Ccode_vcs` 保留 15 个 `cmd_*` + `run`/`help`/
   `find_repo`、index/add、commit 构造、status/diff/rev-list、checkout 物化、merge 内核。
   逐条清单见 §2.2/§2.3/§2.4。
5. **依赖单向无环**：`Ccode_vcs` → `Ccode_vcs_refs` → `Ccode_vcs_odb`；odb 不依赖 refs，
   refs 持 `Ccode_vcs_odb *odb` 指针（`refs.odb = &odb`，构造函数接线）；三个 worker 都只依赖
   `Object` 与 C++ 标准库（odb 另依赖 `file/fileHash.h` 的 `CfileHash::sha256_hex`）。
6. **共享工具不复制**：跨模块的 static 函数改成 `n_code_vcs` 命名空间 **free function**，
   声明在 `code_vcs_odb.h`、定义在 `code_vcs_odb.cpp`（路径/IO/原子写/hex/文本/ident 解析）；
   只有命令层用的小工具（merge3、emit_diff、tree entry 排序、index 路径校验等）留在
   `code_vcs.cpp`；ref 名合法性校验归 refs。
7. **结构体迁移**：`code_vcs_ident`、`code_vcs_commit` 移入 `code_vcs_odb.h`；
   `code_vcs_tree_entry`/`code_vcs_tree_node` 留在 `code_vcs.h`（index/tree 写入口仍在命令层）。
8. **不再保留转发层**：命令层直接 `this->odb.xxx()` / `this->refs.xxx()`；`Ccode_vcs` 上旧方法
   签名删除。唯一外部调用者是 `Ccode::vcs_cmd()`/`Ccode::vcs_help()`
   （[code.cpp:643](../../src/code/code.cpp)、[code.cpp:650](../../src/code/code.cpp)），只调用
   `run()`/`cmd_help()`，影响面已核对（§2.5）。
9. **build 源列表**：`build.ps1` 与 `build_gen.ps1` 的 `$sources` 各追加 2 行（紧随
   `code_vcs.cpp`），总数 **27 → 29**（其中 code 包源 **18 → 20**）；`src/code/Makefile` 用
   `*.cpp` 通配，**无需改**（§4）。
10. **行为冻结**：拆分前后 stdout/stderr 行、退出码、`main_return_value`、`.code/` 布局与对象
    字节完全一致；smoke 仍 **529**（31 条 vcs 断言全绿）；`vcs_oracle.ps1` 结果不变；
    build/build_gen 仍 0 error / 0 warning（`<!-- LEAD: 实测回填 §5 -->`）。
11. **旧/新差分**：同一批脚本分别驱动「拆分前 exe」与「拆分后 exe」，比较 stdout/stderr/退出码，
    ≥60 步场景 0 差异（`<!-- LEAD: 回填步数与差异数 -->`）。
12. **限制**：只拆 2/10 worker——tree/index/commit/status/walk/rev 六层仍在命令层；
    refs 的 `update_ref_atomic` 仍非真 CAS；`repo_dir/cwd` 三处复制靠手工同步；无 util 模块；
    index v2/冲突标记/remote 族均不做（§6）。P112 建议见 §7。

---

## 1. 背景

### 1.1 P110 之后：一个类、一个文件、七层职责

P106–P110 在 [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp)（**4,476 行**）与
[src/code/code_vcs.h](../../src/code/code_vcs.h)（**216 行**）里依次落了 git 风格的
init/hash-object/cat-file/rev-parse（P106/P107）、status/diff/rev-list（P108）、
branch/tag/checkout（P109）、merge（P110）。全部语义都堆在**同一个类 `Ccode_vcs`** 里，
按拆分前快照（本文只读核对，行号为 P110 快照）可分成七层：

| # | 层 | 拆分前落点（`code_vcs.cpp`） | 约行区间 | 现状问题 |
| --- | --- | --- | --- | --- |
| 1 | 静态底层工具（路径/IO/原子写/hex/文本/ident/ref 名） | `:46-1281` 的 100+ 个 `static` 函数 | 约 1,236 | 与业务混在一个翻译单元，无法按层复用/单测 |
| 2 | 对象库（信封/SHA-256/loose 写读/树展开/commit 解析） | `read_file` `:1456`、`build_object` `:1506`、`hash_blob` `:1539`、`write_object` `:1609`、`store_object` `:1625`、`read_object` `:1679`、`read_object_any` `:1702`、`parse_commit` `:2816`、`flatten_tree` `:3084`、`read_commit_files` `:4032` | 约 440 | 与 CLI 命令混编 |
| 3 | 引用层（refs/HEAD/reflog/lock+rename/rev 解析） | `resolve_rev` `:1865`、`read_head` `:1914`、`append_reflog` `:1962`、`update_ref_atomic` `:2003`、`create_ref_locked` `:2090`、`write_head_atomic` `:2116`、`list_refs` `:2164`、`walk_refs` `:2173`、`peel_tag` `:2230`、`head_tree_files` `:3149`、`resolve_checkout_target` `:3797` | 约 500 | 原子写协议埋在命令类内部 |
| 4 | index / tree 写入口 | `load_index` `:2285`、`save_index` `:2332`、`build_index_tree` `:2628`、`write_tree_node` `:2637`、`write_index_tree` `:2687`、`build_files_tree` `:2589`、`write_files_tree` `:2699` | 约 450 | L1 文本 index，未升级 v2 |
| 5 | 工作区/三区/历史 | `walk_worktree` `:3176`、`status_porcelain` `:3240`、`walk_status` `:3295`、`cmd_diff` `:3406`、`cmd_rev_list` `:3517`、`cmd_log` `:3018` | 约 520 | 未拆 worker |
| 6 | checkout / merge 内核 | `checkout_dirty` `:3852`、`write_worktree_file` `:3895`、`materialize_files` `:3944`、`collect_ancestors` `:4051`、`find_merge_base` `:4098`、`merge_file_content` `:4144`、`merge_files` `:4240` | 约 660 | 未拆 worker |
| 7 | 命令层 | `run` `:1302`、`cmd_help` `:1348`、15 个 `cmd_*`、全部 `printf` 输出 | 约 1,200（贯穿） | 与 1–6 层同文件 |

拆分前 P107 审计已经给出判定：**单文件 > 800 行阈值**，且 [104 §5.2](104-p107-code-folder-audit.md)
已排定 **10 个 worker**（`CcodeVcsRepo/Odb/Refs/Index/Tree/Commit/Status/Rev/Util/Walk`）；
P108–P110 三轮又各加了 300–700 行，拆分从「建议」变成「继续加功能前的硬前置」。
P111 先落 10 个里的第 1/2 个（Odb/Refs），其余 8 个顺延（§7）。

### 1.2 为什么先拆 Odb / Refs

1. **被依赖最多**：15 个命令里 13 个直接用对象库/引用层（只有 `help`/`init` 不读 oid），
   先抽这两层收益最大，后续 tree/index/commit/status worker 可以直接复用。
2. **边界最清晰**：对象层是纯函数式换算（字节→oid、oid→字节）；引用层是「名字→oid」+ 文件
   原子更新协议。两者都不需要工作区/index 语义，抽出来不会把命令层切碎。
3. **行为最容易冻结**：两层都不打印 stdout 结果行（只通过共享 `code_vcs_error`/`code_vcs_warn`
   往 stderr 报错），不改任何 `vcs_*` 输出格式，smoke 31 条 vcs 断言可原样通过。
4. **风险可控**：其余六层（index/tree/commit/status/walk/rev）与工作区、合并策略耦合更深，
   留到 P112+ 再拆，避免一次重构同时改语义。

### 1.3 范围与非目标

| 做（P111） | 不做（P112+，见 §6/§7） |
| --- | --- |
| 新增 `Ccode_vcs_odb`（对象库 + 共享 free functions）与 `Ccode_vcs_refs`（refs/HEAD/reflog/rev） | 拆 `CcodeVcsTree/Index/Commit/Status/Walk/Rev`（104 §5.2 余下 6 个） |
| `Ccode_vcs` 命令层改为 `this->odb.*` / `this->refs.*` 直接委托，删旧方法签名 | 保留旧签名转发兼容层（明确不做） |
| `code_vcs_ident`/`code_vcs_commit` 移入 `code_vcs_odb.h`，树结构体留 `code_vcs.h` | 改 `vcs_*` 输出/退出码/文件格式/对象字节 |
| 跨模块 static → 命名空间 free function，声明/定义在 odb 模块 | 新建 `code_vcs_util.*`（文件范围只允许 Odb/Refs） |
| `build.ps1`/`build_gen.ps1` 源列表各 +2 行；`src/code/Makefile` 通配不变 | 改动作表（20 行/`CODE_ACTION_COUNT`=21 不变）、改 64 个壳类 |
| 旧/新 exe ≥60 步差分 0 差异；smoke 529 零回归；oracle 不变 | index v2、diff3 冲突标记、remote/fetch/pull/push/clone、真 refs CAS |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/105/106/107 等写域外文档（Lead 集成时统一回填） |

### 1.4 排程与命名偏差（如实报告）

1. **排程偏差**：[104 §4.5](104-p107-code-folder-audit.md) 原计划
   `P111 = R6 = remote/fetch/pull/push/clone + fetch-pack/send-pack`（7 命令）；
   P110 文档 §6 把「引擎拆分 Odb/Refs」列为 P111 主线，Lead 采纳后者。
   因此 **remote 族顺延到 P112+**，本轮不新增任何命令——这是排程调整，不是漏做。
2. **命名偏差**：[104 §5.2/§5.6](104-p107-code-folder-audit.md) 的命名决策是
   `CcodeVcs*`（CamelCase，对齐 `CcodeKnowledge`），并注明旧 `Ccode_tree`/`Ccode_vcs`
   的下划线偏差「P114 统一」。P111 实现定稿为 **`Ccode_vcs_odb` / `Ccode_vcs_refs`**
   （与现有 `Ccode_vcs` 同风格、与 snake_case 文件名 `code_vcs_odb.cpp` 对应）。
   本文按**实现快照**记录；与 104 的命名决策**冲突**，按 AGENTS「代码赢」原则如实报告，
   统一改名留给 Lead/用户决策（P114 或专门一轮，成本见 104 §5.2）。
3. **行号偏差**：拆分后 `code_vcs.cpp` 行号整体前移，本文所有行号均为 **P110 拆分前快照**，
   引用时以**函数名**为准；拆分后的新行号由 Lead/实现轮回填。
4. **文档索引**：`README.md`、`DEVELOPER-GUIDE.md`、`39-p37-delivery-archive.md`、
   104 §7 的 smoke/capability/文档索引数字，P111 集成时由 Lead 统一回填（本文写域外）。

---

## 2. 设计

### 2.1 目录与类图（文字描述）

**目录/文件布局**（`src/code/`，P111 后）：

```text
src/code/
  code_vcs.h            命令层头：class Ccode_vcs + 树结构体（entry/node）
  code_vcs.cpp          命令层：run/help/15 个 cmd_*、index/add/commit 构造、status/diff/rev-list、
                        checkout 物化、merge 内核、find_repo；全部 stdout 结果行
  code_vcs_odb.h        对象库头：class Ccode_vcs_odb、code_vcs_ident/code_vcs_commit/
                        code_vcs_text_lines 结构体、共享上限宏、共享 free function 声明（路径/IO/
                        原子写/hex/文本/ident 解析）
  code_vcs_odb.cpp      对象库实现 + 共享 free function 实现 + CODE_VCS_ODB_TEST 守卫 main
  code_vcs_refs.h       引用层头：class Ccode_vcs_refs（持 Ccode_vcs_odb *odb）+ ref 名规则声明
  code_vcs_refs.cpp     引用层实现 + ref 名校验 + CODE_VCS_REFS_TEST 守卫 main
  Makefile              通配 `*.cpp`，新增文件自动纳入，无需改
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs          命令层
 │    ├─ 值成员 Ccode_vcs_odb  odb;          调用 → 对象读写/树展开/commit 解析
 │    └─ 值成员 Ccode_vcs_refs refs;         调用 → HEAD/refs/reflog/rev 解析
 │                                            （命令层也直接调用 odb）
 ├─ Ccode_vcs_odb      对象库 + 共享 free functions（不依赖 refs/命令层）
 └─ Ccode_vcs_refs     引用层
      └─ 数据成员 Ccode_vcs_odb *odb;        构造时 refs.odb = &odb（指向同一 odb 对象）
```

- **组合而非继承**：三个类都直接派生 `Object`（AGENTS §10「一个根、扁平组合」），
  `Ccode_vcs` 用**值成员** `Ccode_vcs_odb odb; Ccode_vcs_refs refs;` 持有两个 worker；
  `Ccode_vcs_refs` 用**指针** `Ccode_vcs_odb *odb` 指向同一个 odb 对象。
- **不实现 `deal_cmd`**：worker 实现的是普通语义方法（返回 `int`：`0` 成功 / 非 0 失败），
  动作分发仍由壳类 `Ccode` 的 `vcs_cmd()` → `Ccode_vcs::run()` 完成（[code.cpp:641](../../src/code/code.cpp)）。
- **命名与别名**：每个 worker 的 `my_init` 设 `name`/`alias`
  （`Ccode_vcs_odb`/`code_vcs_odb`、`Ccode_vcs_refs`/`code_vcs_refs`），沿用 AGENTS §2 构造约定。

**依赖方向（单向，无环）**：

```text
Ccode_vcs（命令层）
   │  持有值成员
   ├──────────────→ Ccode_vcs_refs（引用层）
   │                     │  持有指针
   │                     └──────────→ Ccode_vcs_odb（对象库 + 共享工具）
   │                                        │
   └────────────────────────────────────────┘（命令层也直接调用 odb：对象读写/树展开）
```

- `odb ← refs ← Ccode_vcs`：odb 不知道 refs、refs 不知道命令层；命令层同时调用两者。
- odb 的外部依赖只有 `Object`、C++ 标准库和 `file/fileHash.h`
  （`CfileHash::sha256_hex`，[code_vcs.cpp:1582](../../src/code/code_vcs.cpp)）——SHA-256 实现在
  `file` 包，本轮不搬家。
- 无循环 include：`code_vcs_refs.h` include `code_vcs_odb.h`；`code_vcs.h` include 两个 worker
  头；worker 头不 include `code_vcs.h`。

### 2.2 `Ccode_vcs_odb`：对象库（含共享底层工具）

**职责**（照拆分前 `code_vcs.cpp` 的对象段与 static 工具段原样搬迁，不改语义）：

1. **对象信封与 oid**：`"<type> <size>\0<payload>"`，oid = 对整段字节的 SHA-256（64 位小写 hex）；
   `blob`/`tree`/`commit`/`tag` 四种 type 由调用方给定，odb 只做信封、哈希、类型无关存储。
2. **loose 对象存储**：`<repo>/.code/objects/<sha[0:2]>/<sha[2:]>` 扇出目录；
   同 oid 同字节去重（目标已存在直接返回 0）；「同目录临时文件 + rename」原子写入，
   rename 竞争失败时若目标已存在视为成功（内容寻址语义）。
3. **对象读取**：单文件上限 64 MiB（`CODE_VCS_MAX_FILE`）、信封 header 上限 64 字节
   （`CODE_VCS_MAX_HEADER`）；`read_object_any` 拆 header 返回 type+payload，损坏报
   `vcs_error: corrupt object:`。
4. **树/提交解析**：`flatten_tree` 递归展开 tree 成 `rel path → blob oid` 映射（深度上限
   `CODE_VCS_MAX_DEPTH`=128）；`parse_commit` 解析 commit payload（tree/parents/author/subject），
   供 log/diff/rev-list/merge/resolve 复用；`read_commit_files` = commit→tree→flatten 的便捷封装；
   `read_blob_payload` 取 blob payload。
5. **共享底层工具**（跨模块 free function，不再是 `static`）：路径规范化/拼接/父子/存在性/
   建目录、文件读写/流式写/fsync、`lock+rename` 原子写、hex 编解码、文本 trim/lower/
   first_line/strip_trailing_newlines、`is_sha`/十进制解析、错误与警告输出
   （`vcs_error:`/`vcs_warn:` 走 stderr）、ident 行/时间/时区解析、临时文件与 pid、目录列表。
   这些函数声明在 `code_vcs_odb.h`、定义在 `code_vcs_odb.cpp`，命令层与 refs 共用同一份实现
   （**不复制**）。

**数据成员/生命周期**：`std::string cwd`（进程工作目录，规范化）、`std::string repo_dir`
（`<repo_root>/.code`）；构造/析构 + `my_init`（置 name/alias、清空路径）+ `my_size`。
`repo_dir/cwd` 由命令层在 `find_repo()`/`cmd_init()` 成功后同步（§2.5），worker 自己不发现仓库。

**方法清单**（16 个 public 方法；旧位置为 P110 快照行号）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | `object_path` | `:1397` | oid → 对象文件绝对路径（扇出 2/62）。 | 纯路径计算 |
| 2 | `has_object` | **新增** | 对象是否存在（`file_exists(object_path(oid))` 的薄封装）。 | 替代命令层到处写 `file_exists(this->object_path(...))` |
| 3 | `read_file` | `:1456` | 读整个文件到字节数组，超上限返回 1、IO 失败返回非 0。 | 通用文件读 |
| 4 | `read_text` | `:1494` | `read_file` 的文本版（供 refs/index 读小文本）。 | refs 也用它，故放 odb |
| 5 | `build_object` | `:1506` | type+payload → 信封字节；type 空/超 16 字节、payload > 64 MiB 报错。 | 信封唯一构造点 |
| 6 | `build_blob` | `:1534` | `build_object("blob", ...)`。 | 薄封装 |
| 7 | `hash_blob` | `:1539` | 信封字节 → SHA-256 hex（临时文件 + `CfileHash::sha256_hex`）。 | 依赖 `file` 包 |
| 8 | `hash_file_blob` | `:1597` | 工作区文件 → 信封 → oid（add/status 用）。 | 组合 3/6/7 |
| 9 | `write_object` | `:1609` | type+payload → 信封 → oid → 落盘（`repo_dir` 空报 not a repository）。 | 上层主入口 |
| 10 | `store_object` | `:1625` | oid+信封字节 → 扇出目录 + 临时文件 + rename；已存在去重返回 0。 | 原子写/竞争处理 |
| 11 | `read_object` | `:1679` | oid → 完整信封字节；非法 oid/不存在/超 64 MiB 分别报错。 | 校验 `is_sha` |
| 12 | `read_object_any` | `:1702` | oid → type + payload（拆 header，损坏报 corrupt）。 | 供 cat-file/tag/commit 解析 |
| 13 | `read_blob_payload` | `:3069` | oid → blob payload（要求 type=blob）。 | 原属 history 段 |
| 14 | `parse_commit` | `:2816` | oid + payload → `code_vcs_commit`（tree/parents/author/date/subject）。 | 结构体随之移入 odb.h |
| 15 | `flatten_tree` | `:3084` | tree oid 递归 → `map<rel path, blob oid>`；深度上限/错误传播。 | 树展开 |
| 16 | `read_commit_files` | `:4032` | commit oid → 扁平文件映射（commit→tree→flatten）。 | 原属 merge 段 |

**共享 free function 分组**（声明于 `code_vcs_odb.h`、定义于 `code_vcs_odb.cpp`；均为
`n_code_vcs` 命名空间函数，`code_vcs_` 前缀防冲突；**以头文件声明为准**）：

| 组 | 函数 | 主要调用方 |
| --- | --- | --- |
| 平台/路径 | `code_vcs_is_sep`、`code_vcs_normalize`、`code_vcs_is_abs`、`code_vcs_join`、`code_vcs_native_path`、`code_vcs_parent`、`code_vcs_get_cwd`、`code_vcs_dir_exists`、`code_vcs_file_exists`、`code_vcs_link_exists`、`code_vcs_make_dirs`、`code_vcs_list_dir` | odb/refs/命令层 |
| IO/原子写 | `code_vcs_write_stream`、`code_vcs_write_file`、`code_vcs_sync_stream`、`code_vcs_rename_replace`、`code_vcs_write_file_locked`、`code_vcs_open_temp` | odb（对象写）、refs（HEAD/ref 写）、命令层（index/worktree） |
| 文本/对象行 | `code_vcs_trim`、`code_vcs_lower`、`code_vcs_is_sha`、`code_vcs_parse_count`、`code_vcs_first_line`、`code_vcs_split_lines`、`code_vcs_split_text_lines`、`code_vcs_payload_binary`、结构体 `code_vcs_text_lines` | 全部（diff/merge 行工具也共享） |
| hex | `code_vcs_hex_to_bytes`、`code_vcs_bytes_to_hex` | odb/refs/命令层 |
| 错误/警告 | `code_vcs_error`（stderr `vcs_error: <msg>`）、`code_vcs_warn`（stderr `vcs_warn: <msg>`） | 全部（输出契约的一部分） |
| ident/时间 | `code_vcs_parse_date_text`、`code_vcs_ident_text`、`code_vcs_is_valid_ident_text`、`code_vcs_parse_author_arg` | 命令层读 ident；refs 写 reflog 收 `ident_line` 字符串 |
| ref 名 | `code_vcs_is_valid_ref_name`、`code_vcs_is_valid_short_ref_name`（声明在 `code_vcs_refs.h`、定义在 `code_vcs_refs.cpp`） | refs/命令层 |

> 只在单一翻译单元内用的小工具（如 `code_vcs_sep`、`code_vcs_pid`、`code_vcs_mkdir_one`、
> `code_vcs_parse_u64_dec`、`code_vcs_hex_value`、`code_vcs_stream_size`、
> `code_vcs_parse_header`、`code_vcs_parse_ident_line`、`code_vcs_is_valid_tz`、
> `code_vcs_strip_trailing_newlines` 等）保持所在 `.cpp` 的 `static`，不导出；
> 具体归属以实现快照为准。

**不变量**：对象内容寻址（同 oid 同字节）、无 zlib/packfile（raw loose）、无 `.git` 互通、
单对象 ≤ 64 MiB、树深度 ≤ 128、写入只走「临时文件 + rename」、错误只经
`code_vcs_error`/`code_vcs_warn` 输出。

### 2.3 `Ccode_vcs_refs`：引用层（refs / HEAD / reflog / 原子写）

**职责**：

1. **refs 文件**：`<repo>/.code/refs/heads/<name>`、`refs/tags/<name>`，每文件一行 64 hex oid
   （小写）；名称合法性由 `code_vcs_is_valid_ref_name`/`_short_ref_name` 校验
   （完整 ref 名 + `refs/heads|tags` 下短名的字符/`..`/`.lock` 等规则，沿用原 static 函数）。
2. **HEAD**：symbolic（`ref: refs/heads/<name>\n`）或 detached（裸 oid 一行）；`read_head`
   返回 `0` symbolic（未出生分支 sha 为空）/ `1` detached / `-1` 错误；`write_head_atomic`
   走 `lock+rename`。
3. **reflog**：`logs/HEAD` 与 `logs/refs/heads/<name>`，行格式
   `"<old> <new> <ident>[\t<subject>]"`；未出生分支 old 用 64 个 0；**先 append reflog，后
   rename ref**（写 reflog 失败则删 lock、旧 ref 不动）。
4. **原子更新协议**：`update_ref_atomic`/`create_ref_locked`/`write_head_atomic` 统一
   「同目录 `<path>.lock` 独占创建（`wbx`=O_CREAT|O_EXCL/CREATE_NEW）→ 写 → fflush+fsync/
   `_commit` → rename 覆盖」；lock 残留视为并发错误，**绝不自动删除**别人的 lock。
5. **rev 解析**：`resolve_rev`（`HEAD`/`refs/...`/短名/64 hex → oid）、`resolve_commit`
   （必须 commit；空 rev = HEAD；未出生 → `no commits yet`）、`resolve_checkout_target`
   （checkout 的 branch/commit/detached 判定）、`peel_tag`（annotated tag 链剥离，深度上限 32）。
6. **列举与读取**：`list_refs`/`walk_refs` 递归列 refs（跳过 `.lock`、非法名/损坏 ref 给
   `vcs_warn` 后跳过），`ref_exists`，`head_tree_files`（HEAD commit → `odb.flatten_tree`）。

**数据成员/生命周期**：`std::string repo_dir`、`Ccode_vcs_odb *odb`（构造后由命令层接线；
odb 必须先于 refs 构造，值成员声明顺序保证）。`my_init` 置 name/alias、清 repo_dir、odb 置空。

**方法清单**（14 个 public 方法；旧位置为 P110 快照行号）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | `ref_path` | **新增** | `refs/...` 名字 → `<repo_dir>/<ref_name>` 的路径约定（含合法性检查前的纯路径拼接）。 | 统一路径约定 |
| 2 | `resolve_rev` | `:1865` | rev 名 → oid（HEAD/`refs/...`/分支短名/64 hex/tag 短名回退）。 | 读侧解析 |
| 3 | `resolve_commit` | `:2122` | 必须解析成 commit（空 rev=HEAD；未出生报 `no commits yet`）。 | 用 odb 读/校验 type |
| 4 | `read_head` | `:1914` | 读 HEAD：`0` symbolic/`1` detached/`-1` 错误；symbolic 再读分支 ref（未出生 sha 空）。 | 契约冻结 |
| 5 | `write_head_atomic` | `:2116` | HEAD 文本经 `lock+rename` 原子写。 | 复用共享原子写 |
| 6 | `create_ref_locked` | `:2090` | 创建**不存在**的 ref：校验 + `<ref>.lock` 独占 + rename；已存在/锁残留是硬错误。 | 分支/tag 创建 |
| 7 | `update_ref_atomic` | `:2003` | 更新 HEAD/ref：写 lock → append reflog（HEAD 与分支各一条）→ rename；失败删 lock。 | 提交/合并/checkout |
| 8 | `append_reflog` | `:1962` | 追加 reflog 行（old/new/ident[/subject]），父目录按需创建，写后 sync。 | 只追加不重写 |
| 9 | `ref_exists` | `:2082` | ref 存在性（不跟随 `.lock`）。 | 薄封装 |
| 10 | `list_refs` | `:2164` | 列 `refs/heads` 或 `refs/tags` 下全部 ref（`map<full name, oid>`）。 | branch/tag 列表 |
| 11 | `walk_refs` | `:2173` | 递归目录遍历实现（跳过 `.lock`/非法名/损坏值，深度上限 128）。 | 内部递归 |
| 12 | `peel_tag` | `:2230` | tag 对象链 → 目标 oid（深度上限 32，环/损坏返回非 0）。 | 依赖 odb.read_object_any |
| 13 | `head_tree_files` | `:3149` | HEAD commit 的树展开成文件映射；未出生 → 空映射。 | refs→odb.flatten_tree |
| 14 | `resolve_checkout_target` | `:3797` | checkout 目标解析：HEAD/分支（附着力）/commit oid（detached）/tag 处理。 | P109 语义原样搬 |

**refs 规则与崩溃窗口**（拆分不改变，仅位置变化）：

- **写序**：对象（odb）→ 工作区 → index → reflog → ref/HEAD 的 `lock+rename`；
  `update_ref_atomic` 内部「reflog 先于 rename」，因此 reflog 写失败不会留下新 ref。
- **崩溃窗口 A**：lock 已创建、数据未写完/未 rename → 下次操作报 `ref locked`/`path locked`，
  需人工删 `.lock`；拆分前后一致。
- **崩溃窗口 B**：reflog 已 append、rename 前崩溃 → ref 仍旧值但 reflog 多一行「未来」记录；
  拆分前后一致（P110 §5.13 已记录，P111 不修）。
- **非真 CAS**：`update_ref_atomic` 的 `old_sha` 只用于 reflog，**不校验** ref 当前值；
  「读 HEAD → 计算 → 写 ref」之间并发更新不会报错（P110 §5.12 遗留，P112 收紧）。
- 引用层不做 `refs/tags` 删除/重命名、`packed-refs`、remote refs、fsck（同 P110 限制）。

### 2.4 `Ccode_vcs`：命令层保留范围

**保留的命令面**（唯一 stdout 输出点；动作表/壳类不动）：

| 命令 | 方法（拆分前行号） | 说明 |
| --- | --- | --- |
| 路由 | `run` `:1302`、`my_init` `:1282`、`cmd_help` `:1348` | 15 个子命令 if/else 分发；`main_return_value` 仍由 `run` 设（[code_vcs.cpp:1344](../../src/code/code_vcs.cpp)） |
| 对象命令 | `cmd_init` `:1404`、`cmd_hash_object` `:1723`、`cmd_cat_file` `:1783`、`cmd_rev_parse` `:2259` | 参数解析 + `vcs_*` 输出；语义委托 odb/refs |
| 三区/历史 | `cmd_status` `:3366`、`status_porcelain` `:3240`、`walk_status` `:3295`、`walk_worktree` `:3176`、`cmd_diff` `:3406`、`cmd_rev_list` `:3517`、`cmd_log` `:3018` | 工作区遍历 + 输出；commit 解析用 `odb.parse_commit` |
| 提交链 | `cmd_add` `:2534`（`add_file`/`walk_add`/`add_path`/`rel_from_root`）、`cmd_write_tree` `:2711`（`build_index_tree`/`write_tree_node`/`write_index_tree`/`build_files_tree`/`write_files_tree`）、`cmd_commit` `:2892`（`read_ident`/`build_commit_payload`） | index 仍是 L1 文本，tree/commit 构造留在命令层 |
| 引用命令 | `cmd_branch` `:3605`、`cmd_tag` `:3675` | 命令/输出留在命令层；ref 写委托 `refs.create_ref_locked` 等 |
| 检出 | `cmd_checkout` `:3976`、`checkout_dirty` `:3852`、`write_worktree_file` `:3895`、`materialize_files` `:3944` | 工作区物化 + index 重写；HEAD 切换委托 `refs.write_head_atomic` |
| 合并 | `cmd_merge` `:4290`、`collect_ancestors` `:4051`、`find_merge_base` `:4098`、`merge_file_content` `:4144`、`merge_files` `:4240` | 合并语义留在命令层（本轮不拆 `CcodeVcsMerge`）；行级 merge3 文本工具也留 `code_vcs.cpp` |
| 仓库发现 | `find_repo` `:1373` | 从 cwd 向上找 `.code`（深度上限 128）；成功后同步 worker 的 repo_dir/cwd |

**新增成员与接线**：

- `Ccode_vcs` 新增值成员：`Ccode_vcs_odb odb;`、`Ccode_vcs_refs refs;`（声明顺序 odb 在前）。
- 构造函数：`this->refs.odb = &this->odb;`（refs 需要读对象来剥 tag / 校验 commit）。
- `find_repo()` 成功、`cmd_init()` 建仓成功后：把 `repo_root/repo_dir/cwd` 同步给
  `odb.repo_dir`/`odb.cwd`/`refs.repo_dir`（值成员直接赋值；helper 名称以实现为准）。
- `my_init()` 仍清空命令层三个路径；`run()` 开头重置 `cwd/repo_root/repo_dir` 的现有逻辑不变。
- 命令层内部对旧 helper 的调用点全部改写成 `this->odb.*` / `this->refs.*`；
  其他自留 helper 之间互调不变。

**命令层独占的职责**（worker 不做）：参数解析（usage/`-m`/`--ff-only` 等）、错误消息的
**业务措辞与顺序**、stdout 结果行（`vcs_<cmd>=ok ...` 等）、动作返回值/退出码、
工作区物化与 index 读写、merge 类型判定与冲突整单拒绝、`find_repo` 仓库发现、
`main_return_value` 设置。

### 2.5 委托关系与迁移对照

**逐命令委托表**（拆分后调用链；只列关键路径）：

| 命令 | 命令层步骤 | 委托给 odb | 委托给 refs |
| --- | --- | --- | --- |
| `init [dir]` | 建 `.code` 骨架 + HEAD 初值 + 空 index | 路径/建目录/原子写 free functions | `write_head_atomic`（HEAD 初值） |
| `hash-object [-w] <file>` | 读文件 → 算 oid → 可选存储 → 输出 | `read_file`/`build_blob`/`hash_blob`/`store_object`（或 `write_object`） | — |
| `cat-file -t/-p <oid>` | 解析参数 → 输出 | `read_object_any`/`read_object`、`parse_commit`、`flatten_tree`（tree 打印） | `peel_tag`（tag 剥到 commit 时） |
| `rev-parse <rev>` | 参数/输出 | `has_object`（存在性复核） | `resolve_rev` |
| `status [--porcelain]` | 三区计算与输出 | `hash_file_blob`、`parse_commit`、`flatten_tree`（HEAD 侧） | `read_head`、`head_tree_files` |
| `diff [--cached]` | 行级 diff 生成与输出 | `read_blob_payload`、`hash_file_blob` | `read_head`、`head_tree_files` |
| `rev-list` | 第一父链遍历与输出 | `parse_commit` | `read_head` |
| `add <path>...` | 递归收集/写 index/输出 | `hash_file_blob`/`write_object`（blob 存储） | — |
| `write-tree` | index→嵌套树→输出 | `write_object`（tree 对象） | — |
| `commit -m ...` | ident/消息/父/输出 | `parse_commit`（父校验）、`write_object`（commit） | `read_head`、`update_ref_atomic` |
| `log` | 遍历与打印 | `parse_commit` | `read_head` |
| `branch [name [rev]]` | 列举/创建语义与输出 | `has_object` | `list_refs`/`resolve_commit`/`create_ref_locked`/`read_head` |
| `tag [name [rev]]` | 轻量/annotated 构造与输出 | `write_object`（tag 对象）、`read_object_any` | `list_refs`/`resolve_commit`/`peel_tag`/`create_ref_locked` |
| `checkout <target>` | 目标→树→脏检查→物化→index→HEAD | `flatten_tree`/`read_blob_payload` | `resolve_checkout_target`/`read_head`/`write_head_atomic` |
| `merge <target>` | 类型判定/三方合并/写序/输出 | `parse_commit`/`flatten_tree`/`read_commit_files`/`write_object` | `read_head`/`resolve_commit`/`update_ref_atomic` |

**依赖方向与约束**：

1. **单向依赖**：命令层 → refs → odb（编译期由 include 图保证；odb 头不 include 任何
   vcs 内部头）；odb/refs 不反向引用 `Ccode_vcs`。
2. **无环**：odb 被 refs 与命令层依赖；refs 只被命令层依赖；命令层不被任何 worker 依赖。
   因此可以按「odb → refs → 命令层」顺序独立编译/测试。
3. **不保留转发层**：`Ccode_vcs` 不再声明旧的 odb/refs helper 签名（旧签名删除）；
   外部调用面经 grep 核对只有 `Ccode::vcs_cmd()`/`Ccode::vcs_help()`
   （[code.cpp:643](../../src/code/code.cpp)、[code.cpp:650](../../src/code/code.cpp)），
   只碰 `run()`/`cmd_help()`，不碰被搬走的 helper，故删签名安全。
4. **repo 上下文**：`repo_dir` 在三个对象里各存一份，由命令层在
   `find_repo()`/`cmd_init()`/`run()` 开头同步；worker 方法不自行发现仓库、不改 `cwd`。
5. **错误输出**：worker 只通过共享 `code_vcs_error`/`code_vcs_warn` 往 stderr 报错，
   不新增 stdout 行、不设 `main_return_value`；命令层仍负责把返回值翻译成最终输出与退出码。

### 2.6 头文件、结构体与测试入口

**结构体归属**：

| 结构体 | 拆分前 | 拆分后 | 理由 |
| --- | --- | --- | --- |
| `code_vcs_ident`（name/email/date/tz） | `code_vcs.h:193-199` | `code_vcs_odb.h` | ident 行解析与 commit 构造都在 odb/命令层共用；refs 写 reflog 收 `ident_line` 字符串不需要它 |
| `code_vcs_commit`（oid/tree/parents/author/subject） | `code_vcs.h:202-211` | `code_vcs_odb.h` | `parse_commit` 搬进 odb，结构体随主 |
| `code_vcs_tree_entry`（mode/name/oid） | `code_vcs.h:178-183` | 留 `code_vcs.h` | 只有 index/tree 写入口（命令层）用 |
| `code_vcs_tree_node`（files/dirs） | `code_vcs.h:186-190` | 留 `code_vcs.h` | 只有 `build_index_tree` 等命令层方法用 |
| `code_vcs_text_lines`（lines + newline 标志） | `code_vcs.cpp:800`（文件内 `struct`） | `code_vcs_odb.h` | 行拆分/二进制判定/diff/merge 行工具三层共用，结构体随 `split_text_lines` 共享 |

**共享常量宏**：`CODE_VCS_MAX_FILE`/`_PATH`/`_DEPTH`/`_HEADER`/`_REF`/`_DATE`/
`CODE_VCS_BINARY_SCAN` 从 `code_vcs.cpp` 顶部移入 **`code_vcs_odb.h`**（三层共用的存储上限）；
命令层专用的 `CODE_VCS_DIFF_*`/`CODE_VCS_MERGE_*`/`CODE_VCS_HEAD_DEFAULT`/`CODE_VCS_ZERO_SHA`
等常量仍留 `code_vcs.cpp`（实现快照以最终代码为准）。

**头文件自足**（AGENTS §2 第 9 条）：`code_vcs_odb.h` include `object/object.h`、
`<map>`、`<stdio.h>`（共享 IO 原语用 `FILE *`）、`<string>`、`<vector>`；
`code_vcs_refs.h` include `code_vcs_odb.h` + `<map>`/`<string>`；`code_vcs.h` 仍自带
`<map>/<string>/<vector>` 并 include 两个 worker 头（用啥包含啥，不靠传递包含）。

**测试入口**（AGENTS §2 第 8 条）：两个新 `.cpp` 末尾各有
`#ifndef CODE_VCS_ODB_TEST / #define CODE_VCS_ODB_TEST 0//1 / #endif` 与 `#if CODE_VCS_ODB_TEST`
守卫的 `main`（refs 同理 `CODE_VCS_REFS_TEST`），当前只有入口无断言（与 `CODE_VCS_TEST` 现状一致）。

### 2.7 行为保持策略（拆分验收的核心）

1. **stdout 冻结**：所有 `printf("vcs_...")` 结果行仍只在 `code_vcs.cpp`；拆分不新增/不改/不删
   任何 stdout 行。
2. **stderr 冻结**：`code_vcs_error`/`vcs_error:`、`code_vcs_warn`/`vcs_warn:` 的文本与**出现顺序**
   不变（函数体搬进 odb.cpp，调用点在 refs/命令层不变；错误返回码路径不变）。
3. **退出码冻结**：`run()` 的 `main_return_value` 与各 `cmd_*` 返回 0/1 语义不变。
4. **文件字节冻结**：`.code/objects` 信封、refs/HEAD 文本、reflog 行、index L1 文本的
   字节格式全部不变（对象 oid 因此不变，oracle 才能继续对拍）。
5. **写入原子性冻结**：临时文件命名、`wbx` 独占、fsync、rename 的顺序不变，只是实现从
   `static` 变成共享 free function。
6. **编译冻结**：C++11、`-Wall -Wextra -Wno-unused-parameter`、0 warning；Windows 分支
   （`#if WINDOWS_OS`）与 Linux 分支（`#if LINUX_OS`）同时保持可编译（Linux 只编译不运行）。

---

## 3. 调用链示例（拆分前 / 拆分后）

### 3.1 `vcs hash-object -w a.txt`

```text
拆分前: cmd_hash_object → read_file → build_blob → hash_blob → store_object → printf
拆分后: cmd_hash_object（code_vcs.cpp）
          → odb.read_file / odb.build_blob / odb.hash_blob / odb.store_object
          → printf（命令层）
```

### 3.2 `vcs commit -m "first"`

```text
拆分前: cmd_commit → read_head → read_index/load_index → write_index_tree(write_object)
                 → read_ident → build_commit_payload → write_object("commit")
                 → update_ref_atomic(→append_reflog) → printf
拆分后: cmd_commit（code_vcs.cpp）
          → refs.read_head                         （解析 HEAD/未出生）
          → 命令层 load_index/write_index_tree     （index/tree 语义不动）
          → odb.write_object("tree"/"commit")      （对象落盘）
          → refs.update_ref_atomic → refs.append_reflog
          → printf（命令层）
```

### 3.3 `vcs branch dev`（创建分支）

```text
拆分后: cmd_branch → refs.read_head（当前 HEAD 或 --rev）→ refs.resolve_commit（校验起点）
                 → refs.create_ref_locked("refs/heads/dev", sha)   // <ref>.lock + rename
                 → printf("vcs_branch=ok name=dev sha=...")
```

### 3.4 `vcs checkout master`

```text
拆分后: cmd_checkout → refs.resolve_checkout_target（branch/commit/detached）
                    → refs.read_head（当前 HEAD）
                    → odb.flatten_tree（目标 commit 树 → 文件映射）
                    → 命令层 checkout_dirty / write_worktree_file / materialize_files
                    → refs.write_head_atomic（最后写 HEAD）
                    → printf("vcs_checkout=ok target=... mode=... files=...")
```

### 3.5 `vcs merge feature`

```text
拆分后: cmd_merge → refs.read_head / refs.resolve_commit（目标）
                 → 命令层 collect_ancestors / find_merge_base（用 odb.parse_commit 走父链）
                 → 命令层 merge_files / merge_file_content（行级 merge3 留在命令层）
                 → odb.write_object（合并 tree/commit 或 blob）
                 → 命令层 materialize_files（工作区 + index）
                 → refs.update_ref_atomic（reflog + lock+rename）
                 → printf("vcs_merge=ok type=..." / "vcs_merge=failed conflicts=N")
```

> 以上调用链是**行为等价**迁移：每一步的输入/输出字节与拆分前一致；`printf` 与
> `vcs_error:` 文本不变，smoke 断言无需修改。

---

## 4. build 源列表变化

### 4.1 两份 PowerShell 构建脚本（手工列表）

| 脚本 | 现状（P110） | P111 后 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) `$sources` | 27 个源文件（stub 2 + memory 1 + file 6 + code 18） | **29**（stub 2 + memory 1 + file 6 + code 20） | `code_vcs.cpp` 之后追加 `src\code\code_vcs_odb.cpp`、`src\code\code_vcs_refs.cpp` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) `$sources` | 27 个源文件（同上 + `-DCODE_ACTION_USE_GEN=1`） | **29** | 同上，两行完全一致 |
| `src/code/Makefile` | `source_code = *.cpp ...`（通配） | **不改** | 新 `.cpp` 自动纳入；Makefile 不在 P111 可改文件范围 |

> 注意：两份列表目前**手工重复**（104 §5.2 已建议抽 `sources.ps1`，P111 未做）。
> 只改一处会导致另一份构建缺符号/链接失败——集成验证必须 **build 与 build_gen 各跑一次**。

### 4.2 其他构建/文档面

- **winIwant `.vcxproj`**：`src/code/` 不在 VS 工程源列表里（grep 无 `code_vcs.cpp` 条目），
  本轮无工程文件同步项；若未来纳入，需在 P114 名册同步时统一。
- **`src/all/all_h_include.h`**：本轮不新增/删除壳类，**无需**同步；
  `code_vcs_odb.h`/`code_vcs_refs.h` 是 worker 头，不进全局包含表。
- **动作表**：`code_action.i`/`code_actiongen.cpp`/`actions.kdb`/`CODE_ACTION_COUNT`=21
  **零改动**（`vcs` 仍是一个动作，子命令走 `run()` if/else）。
- **文档索引**：`README.md`/`DEVELOPER-GUIDE.md`/`39-p37-delivery-archive.md` 的文档编号
  01–107 → 01–108 由 Lead 集成回填（本文写域外）。

---

## 5. 验证

### 5.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（29 源） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（29 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | **529** 保持（fail=0，新增 0 断言；拆分前基线已实测 `smoke_old.log` = `pass=529 fail=0`） | `<!-- LEAD: pass=529 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（P111 不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | `vcs_oracle=ok ...` 不变（无 git 则 skipped，不算失败） | `<!-- LEAD: vcs_oracle=... -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=113 links=1015`（本文实测） |
| 旧/新 exe 差分 | ≥60 步场景 stdout/stderr/退出码 0 差异 | `<!-- LEAD: 回填步数/差异数 -->` |
| 既有 smoke vcs 断言 | 31 条全绿（`help vcs usage` 到 `vcs merge clean state`，[smoke.ps1:1258](../../ai/code-package/validation/smoke.ps1) 起） | `<!-- LEAD: 31/31 -->` |
| 独立编译 | MSVC 目标 + `x86_64-linux-musl` 分支均 0 warning | `<!-- LEAD: 实现轮独立编译结果 -->` |
| 行数目标 | `code_vcs.cpp` 4,476 → ≤2,700；odb/refs 见 §5.2 预算 | `<!-- LEAD: 回填最终行数 -->` |

### 5.2 行数预算（拆分前 → 拆分后）

| 文件 | 拆分前（P110 实测） | 拆分后（设计预算 / 已落地快照） | 说明 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | **4,476** | **≤2,700**（目标） | 命令层 + index/add/status/checkout/merge 内核 + 命令层专用 static |
| `code_vcs.h` | **216** | 约 190–210 | 去掉 odb/refs helper 声明与两个结构体，加 2 个值成员 |
| `code_vcs_odb.h` | — | **131**（已落地，2026-12-01 01:47 快照） | 类声明 + `ident`/`commit`/`text_lines` 结构体 + 共享 free function 声明 |
| `code_vcs_odb.cpp` | — | 约 1,300–1,500 | 对象库实现 + 共享工具实现 + 守卫 main |
| `code_vcs_refs.h` | — | **54**（已落地，2026-12-01 01:47 快照） | 类声明（含 `Ccode_vcs_odb *odb`）+ ref 名规则声明 |
| `code_vcs_refs.cpp` | — | 约 550–650 | 引用层实现 + ref 名校验 + 守卫 main |
| **code 包总行数** | 约 20,000（快照） | 约 20,000（±1%） | 拆分不增删语义，只移动代码 + 头文件样板 |

> 头文件行数为**实现快照**（会随实现轮继续变化）；`.cpp` 行数仍为设计预算，
> 实际值以实现快照为准：`<!-- LEAD: 回填最终行数表 -->`

### 5.3 旧/新差分方法（≥60 步）

1. **保留旧 exe**：实现轮已把 P110 门禁通过的 `code_cli.exe`（2026-12-01 01:36:21）复制为
   `ai/code-package/p111/code_cli_old.exe`，并把旧 `smoke.ps1`/`vcs_oracle.ps1` 存档为
   `p111_smoke_old.ps1`/`p111_oracle_old.ps1`；拆分前基线日志 `smoke_old.log` 实测
   `code-cli: pass=529 fail=0`（实现轮快照）。
2. **构建新 exe**：`build.ps1`（+ `build_gen.ps1`）产出新 `code_cli.exe`。
3. **双跑同一脚本**：在 `%TEMP%` 下建独立仓库/工作区（两套相同输入），同一批命令
   分别喂给 `code_cli_old.exe` 与新 `code_cli.exe`，逐条记录 stdout、stderr、退出码。
4. **场景清单**（≥60 步，覆盖拆分迁移面）：
   - smoke vcs 段 31 条断言原样重放；
   - `hash-object`/`cat-file -t/-p` blob/tree/commit/tag 往返，含损坏对象与非法 oid；
   - `rev-parse` HEAD/分支/短名/64 hex/未知 rev/未出生 HEAD；
   - `status [--porcelain]`/`diff [--cached]`/`rev-list [--max-count]` 三态与边界；
   - `branch` 列/建/重名/非法名、`tag` 轻量/annotated/剥离；
   - `checkout` 分支/detached/脏工作区拒绝/未出生；
   - `merge` 快进/up-to-date/三方/冲突/`--ff-only`/`--no-ff`；
   - 错误面：非仓库、缺参数、`vcs_error:` 文本与退出码；`.lock` 残留并发场景
     （写序窗口不要求一致，但错误行一致）。
5. **判据**：stdout 逐字节相同、stderr 逐字节相同、退出码相同；差异数必须为 **0**
   （`<!-- LEAD: 回填实际步数与差异 -->`）。差分脚本可参考 smoke 的写法（PowerShell
   `& exe ...` 捕获 `Out`/`Code`），P112 建议固化成 `vcs_split_diff.ps1`（§7）。

### 5.4 文档轮实测（doc-worker35，2026-12-01）

- 基线只读核对：`code_vcs.cpp` **4,476 行**、`code_vcs.h` **216 行**；`build.ps1`/`build_gen.ps1`
  各 27 个源；`src/code/Makefile` 通配；smoke vcs 段 31 条 `Check`（[:1258](../../ai/code-package/validation/smoke.ps1) 起）。
- 基线 smoke：实现轮快照 `ai/code-package/p111/smoke_old.log` 末行
  `code-cli: pass=529 fail=0`（拆分前 exe `code_cli_old.exe` 实测）。
- `python -c "import json; json.load(open('ai/code-package/validation/capability.json', encoding='utf-8'))"`
  → `json_ok items=35`（note 末尾追加 `; P111 Odb/Refs split`）。
- `python ai/code-package/tools/capability_check.py`
  → `capability=ok total=35 supported=35 partial=0 planned=0`。
- 外部调用面核对：`Ccode_vcs` 只被 [code.cpp:643](../../src/code/code.cpp)/
  [code.cpp:650](../../src/code/code.cpp) 实例化，只调 `run()`/`cmd_help()`。
- 以上为**文档轮实测**；所有实现相关数字（build/smoke/oracle/差分/最终行数）留给
  split-worker/Lead 回填，不冒充实测。

---

## 6. 限制（如实）

1. **只拆了 2/10 worker**：104 §5.2 的 10 个里只落 `Odb`/`Refs`；`Repo/Index/Tree/Commit/
   Status/Rev/Util/Walk` 仍未拆。`code_vcs.cpp` 拆分后仍约 2,600–2,700 行（远超 800 阈值），
   下一轮必须继续拆（§7）。
2. **不保留转发层**：`Ccode_vcs` 上被搬走的 helper 旧签名全部删除。仓库内唯一外部调用者
   `Ccode::vcs_cmd`/`vcs_help` 只用 `run()`/`cmd_help()`，已核对无影响；但任何仓库外/未来代码
   按旧签名调用会编译失败——这是有意的结构变更，不是兼容承诺。
3. **repo 上下文三处复制**：`repo_dir`（+ `cwd`）同时存在命令层、odb、refs 各一份，靠
   `find_repo()`/`cmd_init()` 后手工同步；漏同步会表现为「对象写到了错误目录/找不到仓库」。
   `refs.odb` 是裸指针：`Ccode_vcs` 不可拷贝/赋值（当前也没有拷贝点），但类本身没有
   `= delete` 防护。
4. **worker 仍会打印 stderr**：`code_vcs_error`/`code_vcs_warn` 被搬成共享 free function，
   worker 内部照样输出 `vcs_error:`/`vcs_warn:` 行。「不打印 CLI 行」在本轮的含义是
   **不打印 stdout 结果行**；错误行的文本与顺序仍是冻结契约的一部分。
5. **没有 util 模块**：跨模块 static 变成 free function 后**声明挤进 `code_vcs_odb.h`**，
   使 odb 头承担「对象库 + 通用底层工具」双重角色；P111 文件范围只允许 Odb/Refs 两个模块，
   没有抽 `code_vcs_util.*`。若后续继续膨胀，P112 应独立 util 模块并拆头文件（§7.5）。
6. **只挪代码、不加能力**：P111 不新增任何 `vcs` 子命令、不改 index v2、不写冲突标记、
   不做 remote 族、不修 refs CAS；capability 不新增条目（仍 35 条）。
7. **行数目标不是契约**：`code_vcs.cpp ≤2,700` 是实现目标；实际可能略超，以实测回填为准。
8. **差分覆盖有限**：旧/新差分只证明「≥60 步场景行为一致」，不覆盖并发（同 ref 两个进程）、
   崩溃窗口（lock 残留/rename 前断电）、大文件/超长路径等极端路径；这些与 P110 的限制相同
   （需实测确认）。
9. **refs 仍非真 CAS**：`update_ref_atomic` 的 `old_sha` 只写 reflog，不校验 ref 当前值；
   `.lock` 只防同一 ref 并发写。「读 HEAD → 计算 → 写 ref」窗口的并发丢失更新 P111 不修。
10. **对象/索引格式不变**：仍 raw loose（无 zlib/packfile）、无 `.git` 互通、entry 固定
    `100644`/`40000`（无可执行位/symlink）、index 仍是 L1 文本（无 stat cache/v2）、
    无 stage 1/2/3；单对象 64 MiB、路径 4,096、深度 128 上限不变。
11. **守卫 main 无断言**：`CODE_VCS_ODB_TEST`/`CODE_VCS_REFS_TEST` 只有入口（AGENTS §2 要求），
    SHA-256/字节向量、refs 协议的单测没有落地；oracle 仍只覆盖对象字节。
12. **构建列表手工重复**：`build.ps1` 与 `build_gen.ps1` 的 `$sources` 各改一次才一致；
    漏一处会构建失败/缺符号（需实测确认），104 §5.2 建议的 `sources.ps1` 共享尚未做。
13. **命名偏差未统一**：`Ccode_vcs_odb`/`Ccode_vcs_refs`（snake_case）与 104 §5.2 的
    `CcodeVcs*` 决策冲突；按「代码赢」记录，P114 统一或 Lead 决策（§1.4）。
14. **不落 SQL / 不联动 tree/opt**：P111 不新增 `code_v3_vcs.sql` 表，拆分结果不落库；
    不与 `tree`/`opt` 联动；`.code` 与 `.git` 不互通。
15. **写域外文档未同步**：README/DEVELOPER-GUIDE/39 归档/104 §7/AGENTS 的门禁数字与
    文档索引 01–108 由 Lead 集成时统一回填（本文只写 108 与 capability note）。

---

## 7. P112 建议

1. **index v2 读（stat cache）**：`.code/index` 从 L1 文本升二进制 v2（12 字节 header +
   每 entry 62 字节 + path 填充 + 32 字节 SHA-256 oid），记录 ctime/mtime/dev/ino/mode/uid/gid/
   size；`status`/`checkout`/`merge` 的脏检查不再全量哈希工作区；保留 L1 文本作 debug 读路径；
   `index.lock` 原子写沿用。index worker 拆分与 v2 一起做（`CcodeVcsIndex`，104 §5.2 #4）。
2. **diff3 冲突标记 + stage 1/2/3**：在 P110 行级三方合并基础上输出
   `<<<<<<< ours` / `||||||| base` / `=======` / `>>>>>>> theirs`，冲突条目以 stage 1/2/3
   写进 index v2；`status --porcelain` 扩展 `UU/AA/DU/UD`（只追加语义）；补
   `merge --abort`/`--continue`、`merge-base --all`、多基线递归合并、rename/copy 检测。
3. **tree/commit worker（完成 104 §5.2 的 10 个）**：`Ccode_vcs_tree`（tree 序列化/
   `base_name_compare` 排序/解析）、`Ccode_vcs_commit`（commit/tag 对象构建与解析、ident/时间）、
   `Ccode_vcs_index`、`Ccode_vcs_status`、`Ccode_vcs_walk`、`Ccode_vcs_rev`；把命令层
   继续压到 ≤1,000 行；`CcodeVcsRepo`/`CcodeVcsUtil` 视情况落。
4. **refs CAS 收紧**：`update_ref_atomic` 增加真正的 compare（读-校验-写，或 lock 内重读），
   失败报 `ref changed`/`stale lock`；reflog 与 ref 更新做「先写 lock 文件、rename 后再
   append reflog」或双写可恢复协议，缩小 P110 §5.12/§5.13 的崩溃窗口。
5. **独立 util 模块**（若共享 free function 继续膨胀）：抽 `code_vcs_util.h/.cpp`
   （hex/路径/原子写/错误输出），`code_vcs_odb.h` 回归纯对象库；同步更新
   `build.ps1`/`build_gen.ps1`，并落实 104 §5.2 的 `sources.ps1` 共享列表。
6. **单测与差分固化**：4 个 SHA-256 向量（空 blob/tree/commit/`hello\n`）进
   `CODE_VCS_ODB_TEST`；refs 协议（HEAD symbolic/detached、reflog 行、lock 残留）进
   `CODE_VCS_REFS_TEST`；旧/新差分固化成 `vcs_split_diff.ps1` 并加入 tools_check。
7. **remote 族回到排程**：P111 顺延的 R6（remote/fetch/pull/push/clone + fetch-pack/
   send-pack，本地路径协议、非 ff 拒绝）在引擎稳定后重启；依赖 `Ccode_vcs_odb`/`Ccode_vcs_refs`
   正好是 P111 的产物。
8. **归档同步**：README/DEVELOPER-GUIDE/39 归档/104 §7 的 smoke 529、capability note、
   文档索引 01–108、AGENTS §5 门禁数字，P112 集成时统一回填；命名偏差（§1.4）随 P114 统一。

---

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P111**（引擎拆分：`Ccode_vcs_odb` / `Ccode_vcs_refs`；remote 族顺延 P112+） |
| 新增 | `doc/code-database/108-p111-engine-split.md`（本文，doc-worker35，task-104） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P111 Odb/Refs split`（条目 35 不变，35/0/0） |
| 实现（写域外，P111 快照） | 新增 `src/code/code_vcs_odb.h/.cpp`（16 方法 + 共享 free function）、`src/code/code_vcs_refs.h/.cpp`（14 方法）；`src/code/code_vcs.h/.cpp` 收缩为命令层（`code_vcs.cpp` 4,476 → ≤2,700）；`build.ps1`/`build_gen.ps1` 源列表 27 → 29（split-worker）；`smoke.ps1` 不新增断言（Lead） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker35 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=113 links=1015`（doc-worker35 实测，本文加入后 broken=0） |
| smoke | 仍 **529**（拆分前基线 `smoke_old.log`：`pass=529 fail=0`；拆分后 `<!-- LEAD: pass=529 fail=0 -->`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，29 源 -->` |
| oracle | `<!-- LEAD: vcs_oracle.ps1 结果 -->` |
| 旧/新差分 | `<!-- LEAD: ≥60 步，stdout/stderr/退出码差异=0 -->` |
| 行数终值 | `<!-- LEAD: 回填 code_vcs.cpp / odb / refs 最终行数 -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p111`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability_check/doc_links 由 doc-worker35 实测；实现快照来自 split-worker 并发落地（未提交，行号以函数名为准） |
