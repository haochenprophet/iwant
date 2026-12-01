# 128 P131：branch/tag 删除（`vcs branch -d/-D`、`vcs tag -d`，delete_ref 原子重写 packed-refs）

> **轮次**：P131 = P130（[127-p130-remote-packed-refs.md](127-p130-remote-packed-refs.md)）之后的续轮。
> P130 把 `.code` 自己的 refs **读侧**统一成「loose 优先 + `<repo>/.code/packed-refs` 回退」的
> 共享读取器（`code_vcs_read_repo_ref`/`code_vcs_list_repo_refs`），本地层与远端层只有一条合并读实现；
> P129 已经给 packed-refs 建了**整份写侧**（`pack_refs`）和 `^peeled` 行。但 refs 层与命令层
> **都没有 ref 删除**：`vcs branch`/`vcs tag` 只能**创建/列表**，packed 里的 ref 只能被新值覆盖、
> 永远删不掉（[code_vcs.h:245-256](../../src/code/code_vcs.h) 把 `branch delete/rename`、`tag delete`
> 列在 Not implemented；[refs.h:66](../../src/code/code_vcs_refs.h) 写死
> `missing behavior: ref delete/rename and remote refs are not here`）。
> **任务**：实现 `vcs branch -d/-D <name>` 与 `vcs tag -d <name>`，并在 refs 层新增
> `Ccode_vcs_refs::delete_ref`：**loose 文件与 packed-refs 行（含 annotated tag 的 `^peeled` 行）
> 双删**、packed-refs 严格校验后**原子整份重写**、loose/空目录/reflog 清理、当前分支与
> 「未合并」安全检查、`-D` 强删语义与完整错误面。
> **输出契约**：P0–P130 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid 与 `help` 既有行**全部不变**；
> 本轮只做**加法**（2 个新帮助行 + 2 类新成功行 + 拒绝/错误行）；动作表/枚举不变、build **39 源不变**、
> capability **35 条不变**、smoke **601 + 4 = 605**（4 条断言由 Lead 在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 落盘，见 §4.2）。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json) 只在
> `vcs-object-store` 的 note 末尾追加 `; P131 branch/tag delete`（条目数 **35 不变**）。
> `src/code/code_vcs_refs.*`、`src/code/code_vcs.*`、smoke/build 由 P131 实现轮与 Lead 持有，本文只读校准；
> **不执行任何 git 写操作**。
> **口径**：本文是**设计/契约文档**（P131 实现落盘前的合同 + 落盘核对）。§1/§2 的行号基于
> 2026-12-01 P130 末基线（`code_vcs_refs.h` **105** 行、`code_vcs_refs.cpp` **1,050** 行、
> `code_vcs.h` **329** 行、`code_vcs.cpp` **1,401** 行；`vcs help` **72** 行、smoke **601** 断言、
> build **39 源**、capability **35/35/0/0**），落盘后行号会移动、**以最终代码为准**；
> 实现轮实测、官方 build/build_gen/smoke、git 对拍全部用 `<!-- LEAD: ... -->` 标出（§4/§7），由 Lead 回填。

---

## 0. 结论摘要

1. **缺口只有一个，但两面都要补**：P130 后 refs 的**读**完全合并（loose 覆盖 packed），
   **写**只有三条路径——`create_ref_locked`（新建 loose）、`update_ref_atomic`（改 loose + reflog）、
   `pack_refs`（整份折叠 loose→packed）。**没有第四条「删除」路径**，于是：
   ① `vcs branch`/`vcs tag` 遇到 `-d` 直接当未知选项报错（本文档轮实测：`vcs_error: unknown option: -d`，exit 1，§1.2）；
   ② 折叠进 packed 的 ref 无法删除，只能在同位置写新值（[code_vcs.h:255-256](../../src/code/code_vcs.h) 原话
   `a packed ref is only ever replaced by a new value`）；
   ③ fetch `--prune` 只能删 loose tracking ref，packed-only 的陈旧 tracking ref 永远可见
   （[127 §5 #3](127-p130-remote-packed-refs.md)）。
2. **双删是核心正确性条件**：读取按 P129 语义「loose 文件优先，缺失才回退 packed」
   （[refs.cpp:330-377](../../src/code/code_vcs_refs.cpp)）。**只删 loose 不删 packed，被删的 ref 会立刻
   从 packed 复活（旧 oid）**——这正是「双删」不可拆的原因；反过来先重写 packed 再删 loose，
   任意一步失败/掉电都只会留下「ref 仍在（loose 旧值或 packed 旧值）」，**不会复活一个已被认为删掉的
   不同值**（§2.2 执行顺序）。
3. **refs 层新增 `delete_ref`**：`int Ccode_vcs_refs::delete_ref(const std::string &ref_name, bool &found);`
   （[code_vcs_refs.h](../../src/code/code_vcs_refs.h) 类接口）。`found=false` = 两处都没有（不是错误，
   由命令层报 `not found`）；`found=true` = 已从 loose ∪ packed 中删除。它按序做：
   **严格校验 packed（fail-closed）→ 过滤目标 ref 行与其 `^peeled` 行 → 原子整份重写 packed → 删 loose
   文件 → 清理空 ref 目录 → 删该 ref 的 reflog 文件 → 清理空 logs 目录**。
4. **packed-refs 重写是「行级过滤 + 整份原子替换」**：`<oid> <ref>` 目标行与其**紧跟的**
   `^<peeled>` 行一起删；`#` header、其它 ref 行、其它 peel 行、原始行尾**逐字节保留**；
   只有真正删到行才重写（ref 只在 loose 时**不碰** packed 文件）；写侧复用 P129 的
   `code_vcs_refs_write_packed`（同目录独占临时文件 + flush/fsync + rename，失败清理临时文件）。
   **peel 行必须随 ref 行一起删**：孤儿 `^` 行在文件首行会让 packed 解析 fail-closed
   （`invalid packed-refs peel line`），在其它 ref 行之后则被静默丢弃/错误归属——两种都不允许。
5. **`branch -d`/`-D` 语义**：`-d` 安全删除——**拒绝当前分支**、**拒绝 tip 不是 HEAD 祖先的分支**
   （未合并）；`-D` 强制删除——跳过未合并检查，但**仍拒绝当前分支**（与 git 一致：`git branch -D`
   也删不掉 checked-out 分支）。判定用既有 `Ccode_vcs_commit::collect_ancestors`
   （全部父、BFS、含自身，[code_vcs_commit.h:60-61](../../src/code/code_vcs_commit.h)）：
   `merged = (tip == HEAD) || HEAD 的祖先集合包含 tip`；HEAD unborn（无提交）时 `-d` 按未合并拒绝。
   detached HEAD 没有「当前分支」，因此不触发当前分支保护。
6. **`tag -d` 语义**：删除轻量或 annotated tag，**无合并/当前分支检查**；annotated tag 的 ref 走
   packed 时 `^peeled` 行由第 4 条的过滤规则一起删；tag 对象本身留在对象库（删除 ref 不 gc 对象，
   与 git 相同，§5）。
7. **输出（新行）**：成功 `vcs_branch_delete=ok name=<b>` / `vcs_tag_delete=ok name=<t>`（stdout，exit 0）；
   当前分支拒绝 `vcs_error: can not delete the checked out branch`（无 name 后缀，`-d`/`-D` 相同）；
   `-d` 未合并 `vcs_error: branch not fully merged: <name>` + 提示行
   `vcs_warn: use -D to force delete: <name>`；不存在 `vcs_error: branch not found: <name>` /
   `vcs_error: tag not found: <tag>`；非法名/非仓库/未知选项沿用 P0–P130 既有文本。
8. **help 只加 2 行（72 → 74）**：`branch -d|-D <name>` 与 `tag -d <name>` 各一行（§2.4/§2.5）；
   `vcs branch`/`vcs tag` 的**列表/创建行为与输出逐字节不变**，其余全部子命令零改动。
9. **冻结面**：无新子命令（仍是 `vcs` 一个 action，`CODE_ACTION_COUNT` 不变）、无新 `.cpp`
   （build 39 源）、无新动作表/枚举、capability 35 条只改 note；smoke 只**新增** 4 条断言
   （601 → 605），既有 601 条断言的期望值不修改。
10. **规模（设计目标，落盘观测以 Lead 为准）**：`code_vcs_refs.h` 105 → **约 110**（`delete_ref` 声明 +
    契约注释）、`code_vcs_refs.cpp` 1,050 → **约 1,180**（行级过滤 + 重写 + 删除顺序 + 目录/reflog 清理）、
    `code_vcs.cpp` 1,401 → **约 1,520**（branch/tag 删除解析、检查、输出、help 2 行）、
    `code_vcs.h` 只改 Not implemented 注释；`vcs help` **72 → 74**；build **39 源**；capability **35**。
11. **限制（先写在前面）**：`-D` 仍拒绝当前分支；无 `branch -m`/`--set-upstream`/`--track`、无
    `tag -f` 覆盖；无远端 ref 删除同步（`push --delete`）且 fetch `--prune` **尚未接入** `delete_ref`
    （packed-only tracking ref 仍删不掉）；**不写 reflog 删除记录**（不追加 `Deleted branch`/`Branch: deleted`
    行，HEAD reflog 不动）；无 CAS/跨进程锁（读旧值→删 之间仍有窗口）；对象不回收（要 `vcs gc`）；
    不做 `--dry-run`、不一次删多个 ref。

---

## 1. 背景

### 1.1 P129/P130 落盘后的 refs 层：读已统一，写只有创建/更新/折叠

P129 给 `.code` 建了与 git 同形的 refs 存储（loose 文件 + `<repo>/.code/packed-refs`），
P130 把合并读提升为 refs 层共享读取器并让远端协议复用。2026-12-01 P130 末基线的职责边界：

| 能力 | 现有实现 | 位置 |
| --- | --- | --- |
| 单 ref 合并读（loose 优先 → packed 回退） | `code_vcs_read_repo_ref(repo_root, ref_name, sha, found)` | [refs.h:28-44](../../src/code/code_vcs_refs.h)、[refs.cpp:330-377](../../src/code/code_vcs_refs.cpp) |
| 前缀枚举（loose ∪ packed，loose 覆盖） | `code_vcs_list_repo_refs(repo_root, prefix, refs)` | [refs.h:28-44](../../src/code/code_vcs_refs.h)、[refs.cpp:382-408](../../src/code/code_vcs_refs.cpp) |
| packed 解析（唯一一份：header/peel/坏行 fail-closed） | `code_vcs_refs_read_packed_file` | [refs.cpp:187-265](../../src/code/code_vcs_refs.cpp) |
| 新建 loose ref（lock + rename） | `Ccode_vcs_refs::create_ref_locked` | [refs.cpp:768-791](../../src/code/code_vcs_refs.cpp) |
| 改 ref（lock + reflog + rename） | `Ccode_vcs_refs::update_ref_atomic` | [refs.cpp:675-751](../../src/code/code_vcs_refs.cpp) |
| packed 整份写（header + 排序 + `^peeled` + 空目录清理） | `Ccode_vcs_refs::pack_refs` → `code_vcs_refs_write_packed` | [refs.cpp:864-935](../../src/code/code_vcs_refs.cpp)、[refs.cpp:98-133](../../src/code/code_vcs_refs.cpp) |
| 删 loose + reflog（仅 fetch `--prune` 的本地 tracking ref） | remote.cpp 内 `code_vcs_remote_delete_ref` | [code_vcs_remote.cpp:636-661](../../src/code/code_vcs_remote.cpp) |
| **删 ref（loose + packed 双删）** | **不存在**（本轮新增 `delete_ref`） | 本轮 |
| ref 改名/`branch -m` | 不存在 | 本轮不做 |

也就是说：**ref 的写路径没有删除**。把 ref 折叠进 packed-refs 之后，refs 层与命令层都没有
「从 packed 文件里去掉一行」的操作；下一次 `pack-refs` 只会**重写出现有 loose + packed 的并集**，
同样不会删掉已经消失的 loose ref 对应的 packed 旧行（[126 §5 #4](126-p129-pack-refs.md) 记录过这一点）。

### 1.2 现状实测：`vcs branch -d` / `vcs tag -d` 直接报未知选项

当前命令层把任何 `-` 开头的参数一律当未知选项（branch：[code_vcs.cpp:673-689](../../src/code/code_vcs.cpp)；
tag：[code_vcs.cpp:743-769](../../src/code/code_vcs.cpp)），因此删除语法根本不存在：

```text
> code_cli.exe vcs branch -d dev
vcs_error: unknown option: -d                      exit 1

> code_cli.exe vcs tag -d v1
vcs_error: unknown option: -d                      exit 1

> code_cli.exe vcs branch --help
vcs_error: unknown option: --help                  exit 1
```

（2026-12-01 本文档轮实测，P130 末 `ai/code-package/validation/code_cli.exe`；临时 `%TEMP%` 仓库，
未执行 git。）`vcs branch` 空参是列表（[code_vcs.cpp:695-712](../../src/code/code_vcs.cpp)），
带一个 name 是创建（[:714-728](../../src/code/code_vcs.cpp)）；`vcs tag` 非空名是创建轻量/annotated tag
（[:803-849](../../src/code/code_vcs.cpp)）。**没有任何删除入口**。

### 1.3 为什么必须现在补（P130 的遗留）

1. **packed ref 永远删不掉**（[code_vcs.h:255-256](../../src/code/code_vcs.h)）：`pack-refs --prune`
   之后 loose 文件被删、只剩 packed 行；`branch`/`tag` 的删除入口不存在，packed 行也就永远留着。
2. **fetch `--prune` 的旧缺口无法闭环**：它走 `code_vcs_remote_delete_ref`
   （[code_vcs_remote.cpp:636-661](../../src/code/code_vcs_remote.cpp)），只删 loose 文件与 reflog；
   本地 packed-only 的 tracking ref 删不掉（[127 §5 #3](127-p130-remote-packed-refs.md) 明确记录）。
   本轮新增的 `delete_ref` 是未来把该路径切过去的正解（P131 不接，见 §5）。
3. **P130 路线图已点名**：[127 §6 #6](127-p130-remote-packed-refs.md) 写的就是
   `branch -d/-m、tag -d、fetch --prune 的 packed 行删除（需要 packed 文件的行级删除或整份重写）`；
   本轮兑现其中的 `branch -d/-D`、`tag -d` 与「整份重写」部分。
4. **安全语义不能省**：直接 `rm` ref 文件会绕过当前分支保护与「未合并」检查，把用户只存在于该分支的
   提交变成不可达（虽然对象还在，`vcs gc` 之前不会丢，但引用不可见）；因此本轮按 git 的
   `-d`/`-D` 分工实现安全检查，而不是只加一个「无条件删」。

### 1.4 git 语义参照（本轮的对照基准，git 2.45.2）

| git 命令 | 语义 | 本项目对应 |
| --- | --- | --- |
| `git branch -d <b>` | 删除已合并分支；拒绝当前分支；拒绝「not fully merged」；删 loose 与 packed 行；删分支 reflog | `vcs branch -d <b>`：`vcs_error: branch not fully merged` + exit 1，`vcs_warn: use -D to force delete` |
| `git branch -D <b>` | 强制删除；仍拒绝当前分支 | `vcs branch -D <b>`：跳过未合并检查，仍拒绝当前分支 |
| `git tag -d <t>` | 删除轻量/annotated tag；packed 中 `^peeled` 行一起删；不检查合并 | `vcs tag -d <t>`：无合并/当前分支检查 |
| `git update-ref -d <ref>` | plumbing：删 ref（loose + packed），不发 reflog 记录 | 本引擎 `delete_ref` 的语义（不区分分支/tag） |
| `git push --delete` | 删除**远端** ref | **本轮不做**（无远端删除同步，§5） |

与 git 的差异（如实）：git 删除当前分支的报错含路径/工作区信息（`Cannot delete branch '<b>' checked out at '<p>'`），
本引擎统一为无 name 后缀的 `can not delete the checked out branch`；git 会打印
`Deleted branch <b> (was <oid>)`，本引擎只打印 `vcs_branch_delete=ok name=<b>`（不输出旧 oid）；
git 对 `-d` 未合并会给出多行 hint，本引擎压缩为一行 `vcs_warn` 提示。

### 1.5 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **新增命令语义** | `vcs branch -d <name>`（安全删除）、`vcs branch -D <name>`（强制删除）、`vcs tag -d <name>`；各只接受 **1 个** name |
| **新增 refs API** | `Ccode_vcs_refs::delete_ref(ref_name, bool &found)`：loose + packed 双删、packed 原子整份重写（`^peeled` 行随 ref 行删）、空目录清理、reflog 文件删除 |
| **新增输出** | `vcs_branch_delete=ok name=<b>`、`vcs_tag_delete=ok name=<t>`；拒绝/错误行见 §2.6；help 新增 2 行 |
| **不变** | `vcs branch`/`vcs tag` 列表/创建输出、其它全部子命令、退出码、对象 oid、VSPK/VSPI 字节、动作表/枚举、`CODE_ACTION_COUNT`、build 39 源 |
| **不做** | `branch -m`/改名、`--set-upstream`/`--track`/`--unset-upstream`、`tag -f` 覆盖、一次删多个 name、`--dry-run`、`push --delete`/远端 ref 删除同步、把 `delete_ref` 接入 fetch `--prune`（P132）、reflog 删除记录、CAS/跨进程锁、删除后对象回收 |

---

## 2. 设计

### 2.1 改动面（P130 末基线 → P131 设计目标）

| 文件 | P130 末（本文实测） | P131 目标 | 角色 |
| --- | --- | --- | --- |
| [code_vcs_refs.h](../../src/code/code_vcs_refs.h) | **105** | **约 110**（+ `delete_ref` 声明与契约注释；`missing behavior` 更正） | refs 层删除接口 |
| [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) | **1,050** | **约 1,180**（packed 行级过滤 + 原子重写 + loose/reflog/空目录清理） | 删除主体（**不新增文件**） |
| [code_vcs.h](../../src/code/code_vcs.h) | **329** | Not implemented 注释更正（删掉 `branch delete`、`tag delete` 两条；公开 API 不变） | 契约注释 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,401** | **约 1,520**（`cmd_branch`/`cmd_tag` 的删除解析、当前分支/未合并检查、输出；help +2 行） | 命令层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **601 断言**（1,811 行） | **605**（+4，§4.2；由 Lead 落盘） | 门禁断言（实现轮/Lead 写域） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源**（73 行） | **39 源不变**（不新增 `.cpp`） | 编译门禁 |
| [capability.json](../../ai/code-package/validation/capability.json) | **35 条** | **35 条**（`vcs-object-store` note 追加 `; P131 branch/tag delete`） | 能力矩阵（本文写域） |

> 行数为 2026-12-01 本文档轮的 `([System.IO.File]::ReadAllLines(...)).Length` 实测；
> P131 落盘后的真实行数、help 行数与门禁输出以 Lead 回填为准（`<!-- LEAD: ... -->`）。

### 2.2 refs 层：`delete_ref` 的职责与执行顺序

新增（[code_vcs_refs.h](../../src/code/code_vcs_refs.h) 类 `Ccode_vcs_refs`，与
`read_ref_value`/`ref_exists`/`create_ref_locked` 并列）：

```cpp
//P131: delete one full ref name from the loose tree AND the packed file (both stores
//must lose it: a loose-only delete would let the stale packed value reappear through
//the P129 loose-first read). packed-refs is validated strictly first (a malformed
//store is an error, never silently rewritten), the target "<oid> <ref>" line and the
//"^<peeled>" line that follows it are filtered out, and the remaining bytes (header,
//comments, other refs and peel lines) are kept verbatim; the file is rewritten only
//when a line was actually removed, through the P129 same-directory temp + fsync +
//atomic rename writer. Then the loose ref file is removed (the packed rewrite comes
//first so a crash can only leave the ref present, never resurrect a stale value) and
//the empty ref/reflog directories are cleaned. The ref reflog is deleted; no deletion
//entry is appended anywhere (see limits). found=false = the ref was in neither store
//(not an error; the command layer reports "not found").
int delete_ref(const std::string &ref_name, bool &found);
```

实现步骤（与 [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) 现有 helper 的复用关系）：

| 步 | 动作 | 复用/实现 |
| --- | --- | --- |
| 1 | `code_vcs_is_valid_ref_name(ref_name)`；非法名 → `vcs_error: invalid ref name: <name>` + 1（共享读取器同款文本） | [refs.cpp:37-54](../../src/code/code_vcs_refs.cpp) |
| 2 | `repo_dir` 为空（未接线）→ 不猜测路径，报错/返回找不到 | 类现有契约 |
| 3 | **读 packed 原始文本并严格校验**：缺失 = 无 packed 行（不报错）；不可读/超 64 MiB/坏行/坏 peel/坏名/重复 → 既有 packed 错误文本 + 1，**在任何写动作之前 fail-closed** | 沿用 [refs.cpp:187-265](../../src/code/code_vcs_refs.cpp) 的解析规则（P129 唯一一份） |
| 4 | **行级过滤**：删除目标 `<64hex> <ref>` 行；若下一行是 `^<64hex>` 则一并删除；`#` header/注释/其它 ref 行/其它 peel 行/行尾逐字节保留；记录是否删到行 | 新增（本轮核心） |
| 5 | 若删到行：`code_vcs_refs_write_packed(<repo_dir>/packed-refs, text)`（同目录独占临时文件 + flush/fsync + rename；失败清理临时文件）→ 失败 `vcs_error: ... packed-refs ...` + 1 | [refs.cpp:98-133](../../src/code/code_vcs_refs.cpp) |
| 6 | 删除 loose 文件 `<repo_dir>/refs/.../<name>`（存在才删）；失败 `vcs_error: can not remove ref: <path>` + 1 | 新增（同 P122 文本，[remote.cpp:642-648](../../src/code/code_vcs_remote.cpp)） |
| 7 | 清理 loose 的空父目录，但**保留 `refs/<category>` 目录本身**（`refs/heads`、`refs/tags`、`refs/remotes`） | [refs.cpp:72-96](../../src/code/code_vcs_refs.cpp) 的 `code_vcs_refs_remove_dir`/`remove_empty_parents` |
| 8 | 删除该 ref 自己的 reflog 文件 `<repo_dir>/logs/<ref_name>`（存在才删）；失败 `can not remove ref log: <path>` + 1 | 同 P122 清理文本（[remote.cpp:651-658](../../src/code/code_vcs_remote.cpp)） |
| 9 | 清理 `logs/refs/<category>` 以下的空目录（`logs/HEAD` 不动） | 复用步骤 7 的 helper |
| 10 | `found = (loose 存在) || (packed 删到行)`；两处都没有 → `found=false`、return 0（**不是错误**） | 命令层报 `branch/tag not found` |

**执行顺序的理由（重要）**：

1. **先 packed 后 loose**：读取顺序是 loose 优先（[refs.cpp:330-377](../../src/code/code_vcs_refs.cpp)）。
   如果先删 loose、后写 packed，中间任何失败/掉电都会让被删 ref **从 packed 复活**（读到旧值）；
   反过来先重写 packed、后删 loose，中间状态最多是「loose 仍在 → 读到的还是同一个旧值」，
   即**删除动作未完成但状态一致**，重试即可收敛。这个顺序保证「不存在一个时刻读到的值既不是删除前
   的值、也不是删除后的缺失」。
2. **packed 先严格校验**：坏 packed 文件是硬错误（P129/P130 的 fail-closed 口径）；删除时更不能用
   「跳过坏行」的策略把它静默重写——那会把别人的 ref 行一起丢掉。
3. **只在删到行时才重写**：ref 只存在于 loose 时，packed 文件不会被打开重写，避免无谓的临时文件/
   并发窗口；这意味着「删一个 loose-only ref」不会改变 packed-refs 的字节。
4. **reflog 后删**：reflog 只是历史记录，它不影响 ref 的存在性判定；即使 reflog 删除失败，ref 已经
   不可见，命令报错（exit 1）后可用 `vcs reflog` 看到残留历史——与 git 一样，reflog 不参与 ref 解析
   （`resolve_rev`/`read_head` 不读 reflog）。

### 2.3 packed-refs 行级过滤与 `^peeled` 行处理

P129 的 packed 格式（[refs.cpp:864-935](../../src/code/code_vcs_refs.cpp)）：

```text
# pack-refs with: peeled fully-peeled sorted
<64hex master-oid> refs/heads/master
<64hex dev-oid> refs/heads/dev
<64hex tag-object-oid> refs/tags/v2
^<64hex commit-oid>
<64hex tag-object-oid> refs/tags/v1
```

删除 `refs/tags/v2` 后，**目标行 + 它后面的 `^` 行一起消失**，其它字节保持：

```text
# pack-refs with: peeled fully-peeled sorted
<64hex master-oid> refs/heads/master
<64hex dev-oid> refs/heads/dev
<64hex tag-object-oid> refs/tags/v1
```

规则：

| 情形 | 处理 |
| --- | --- |
| packed 缺失 | 不重写；`found` 只由 loose 决定 |
| ref 行不在 packed（只在 loose） | 不重写 packed（`found` 由 loose 决定） |
| ref 行在 packed，紧跟 `^` 行（annotated tag） | 两行一起删 |
| ref 行在 packed，后面不是 `^` 行（轻量 tag / 分支） | 只删 ref 行 |
| `^` 行出现在**文件首行**（首行即 peel，前面的 ref 行已被别的手段删掉） | 严格校验阶段就 fail-closed（`invalid packed-refs peel line`），不会进入重写 |
| 其它 ref 的 `^` 行、`#` header、注释行、空行 | 逐字节保留 |
| 删到行后文件只剩 header | 仍原子重写为 header-only 文件（不删除 packed-refs 文件本身，避免「文件消失」改变 `read_packed_refs` 的缺失语义） |
| 目标行是最后一行且无结尾换行 | 过滤后保留其它行的原始行尾；不重排、不重新 peel、不重新排序（删除不破坏 P129 的字节序不变式） |

**为什么孤儿 `^` 行必须删**：P129 的解析器对 `^` 行只做「前一行是 ref 行、内容是 64 hex」的校验
（[refs.cpp:226-234](../../src/code/code_vcs_refs.cpp)）。若删掉 ref 行却留下 peel 行：
① 它前面没有 ref 行（例如原来第一条 ref 的目标）时，解析直接 fail-closed；
② 否则会被归属到**前一个 ref** 上并静默丢弃——两种都让 packed 文件的语义与字节出错。
因此「ref 行与其紧随的 `^` 行」在实现里是一个不可拆的删除单元。

重写复用 P129 的原子写（[refs.cpp:98-133](../../src/code/code_vcs_refs.cpp)）：
同目录 `packed-refs.` 前缀独占临时文件 → 写全量 → `fflush`/`sync` → `fclose` → `rename` 覆盖；
任一步失败都删除临时文件并返回 1，读者只会看到旧文件或完整新文件。

### 2.4 命令层：`vcs branch -d|-D <name>`

**语法**：

```text
vcs branch                      列出 refs/heads（当前分支带 " *" 后缀）——既有行为不变
vcs branch <name> [<rev>]       创建 refs/heads/<name> @ <rev>（默认 HEAD）——既有行为不变
vcs branch -d <name>            安全删除：拒绝当前分支；拒绝 tip 不是 HEAD 祖先的分支
vcs branch -D <name>            强制删除：拒绝当前分支；不做合并检查
```

**解析规则**（[cmd_branch](../../src/code/code_vcs.cpp) 现有解析循环改造）：

| 输入 | 结果 |
| --- | --- |
| `-d <name>` | 删除模式：安全 |
| `-D <name>` | 删除模式：强制 |
| `-d` / `-D` 无 name | `vcs_error: usage: branch -d|-D <name>`，exit 1 |
| `-d <name> <rev>` / `-d <a> <b>` | 同一 usage 错误，exit 1（删除不接受 rev） |
| `-d -D <name>` / `-D -d <name>` / `-d -d <name>` | 同一 usage 错误，exit 1（模式互斥/重复） |
| `-d` 与列表/创建混用（如 `branch -d` 后仍给 rev） | usage 错误，exit 1 |
| 其它 `-x`（如 `-m`、`-f`、`--help`） | `vcs_error: unknown option: <x>`，exit 1（既有文本） |
| 无 `-` 且 1–2 个非选项参数 | 走既有创建/列表分支，逐字节不变 |

**判定流程**（在 `find_repo()` 成功后）：

1. `read_head(head_ref, head_sha)`（[refs.cpp:499-534](../../src/code/code_vcs_refs.cpp)）：
   `ret < 0` → 错误退出；`ret == 0 && sha 为空` = unborn（无提交）；`ret == 1` = detached。
2. 校验短名：`code_vcs_is_valid_short_ref_name("refs/heads/", name)` 失败 →
   `vcs_error: invalid branch name: <name>`，exit 1（既有文本）。
3. `read_ref_value("refs/heads/<name>", tip_sha, found)`（loose ∪ packed）：`found == false` →
   `vcs_error: branch not found: <name>`，exit 1。
4. **当前分支检查（`-d`/`-D` 都做）**：`head_ref == "refs/heads/<name>"` →
   `vcs_error: can not delete the checked out branch`，exit 1。detached HEAD 时 `head_ref` 为空，
   不触发该保护。
5. **未合并检查（仅 `-d`）**：
   - unborn HEAD（无提交）→ 未合并，拒绝；
   - `tip_sha == head_sha` → 已合并；
   - 否则 `commit.collect_ancestors(head_sha, ancestors)`
     （[code_vcs_commit.cpp:123-165](../../src/code/code_vcs_commit.cpp)，全部父、BFS、含自身）；
     `ancestors` 含 `tip_sha` → 已合并，否则未合并；
   - 未合并 → 先 `vcs_error: branch not fully merged: <name>`，再
     `vcs_warn: use -D to force delete: <name>`，exit 1。
6. `delete_ref("refs/heads/<name>", found)`：`found == false`（并发窗口里被别人删掉）→
   `vcs_error: branch not found: <name>`，exit 1；成功 → `vcs_branch_delete=ok name=<name>`，exit 0。

**为什么把合并检查放命令层而不是 refs 层**：`delete_ref` 是通用 ref 操作（tag、未来
`update-ref -d`、fetch prune 都要用），不知道「分支/HEAD/合并」这些**命令语义**；
把检查留在 `cmd_branch` 与 `cmd_tag`，refs 层只保证「双删 + 原子 + fail-closed」，两层职责与
P115/P116 拆分后的 worker 结构一致。

### 2.5 命令层：`vcs tag -d <name>`

**语法**：

```text
vcs tag                              列出 refs/tags（annotated tag 显示 peel 后的 commit）——既有行为不变
vcs tag <name> [<rev>] [-m <msg>]    创建轻量/annotated tag——既有行为不变
vcs tag -d <name>                    删除轻量或 annotated tag
```

**解析规则**：

| 输入 | 结果 |
| --- | --- |
| `-d <name>` | 删除模式 |
| `-d` 无 name | `vcs_error: usage: tag -d <name>`，exit 1 |
| `-d <name> <rev>` / `-d <a> <b>` | 同一 usage 错误，exit 1 |
| `-d <name> -m <msg>` / `-d -m <msg> <name>` | 同一 usage 错误，exit 1（`-m` 只属于创建） |
| `-D <name>` | `vcs_error: unknown option: -D`，exit 1（tag 没有强制删） |
| 其它 `-x` | `vcs_error: unknown option: <x>`，exit 1（既有文本） |
| 无 `-` 且 1–2 个非选项参数 + 可选 `-m` | 走既有创建/列表分支，逐字节不变 |

**流程**：`find_repo()` → 短名校验（`vcs_error: invalid tag name: <name>`）→
`read_ref_value("refs/tags/<name>", ref_sha, found)`，`found == false` →
`vcs_error: tag not found: <name>`，exit 1 → `delete_ref(...)`，成功 →
`vcs_tag_delete=ok name=<name>`，exit 0。

**tag 删除没有合并/当前分支检查**：与 git 一致；annotated tag 的 tag 对象（`type=tag`）**留在对象库**，
只删 ref。`^peeled` 行由 §2.3 的 packed 过滤规则处理；若该 annotated tag 还没有 `pack-refs`（只在 loose），
loose 文件删掉即可，packed 文件不动。

### 2.6 输出与错误面

**成功（stdout，exit 0）**：

| 场景 | 输出行 |
| --- | --- |
| `branch -d` 成功 | `vcs_branch_delete=ok name=<b>` |
| `branch -D` 成功 | `vcs_branch_delete=ok name=<b>` |
| `tag -d` 成功 | `vcs_tag_delete=ok name=<t>` |

**拒绝/错误（stderr，`vcs_error:`/`vcs_warn:` 前缀，exit 1）**：

| 场景 | 输出 | 备注 |
| --- | --- | --- |
| 删当前分支（`-d`/`-D`） | `vcs_error: can not delete the checked out branch` | 无 name 后缀，避免暴露内部 ref 名 |
| `-d` 未合并 | `vcs_error: branch not fully merged: <name>` + `vcs_warn: use -D to force delete: <name>` | 两行；提示沿用 `vcs_warn` 前缀 |
| branch 不存在 | `vcs_error: branch not found: <name>` | 包括「读存在→删除时已消失」的并发窗口 |
| tag 不存在 | `vcs_error: tag not found: <name>` | 同上 |
| 非法 branch/tag 名 | `vcs_error: invalid branch name: <name>` / `vcs_error: invalid tag name: <name>` | 既有文本（创建路径同款） |
| 非仓库 | `vcs_error: not a repository (no .code directory from <cwd>)` | 既有文本 |
| 删除语法错误 | `vcs_error: usage: branch -d|-D <name>` / `vcs_error: usage: tag -d <name>` | 新文本 |
| 未知选项 | `vcs_error: unknown option: <x>` | 既有文本 |
| packed-refs 坏（不可读/超限/坏行/坏 peel/坏名/重复） | `vcs_error: can not read packed-refs: <path>` / `invalid packed-refs line: <path>` / `invalid packed-refs object name: <path>` / `invalid packed-refs ref name: <name>` / `invalid packed-refs peel line: <path>` / `packed refs too large (max 64 MiB): <path>` | P129 既有文本；**fail-closed：不删任何东西** |
| packed 重写失败 | `vcs_error: can not create a temporary packed-refs file under: <dir>` / `can not write the temporary packed-refs file: <path>` / `can not rename the temporary packed-refs file to: <path>` | P129 writer 既有文本 |
| loose/reflog 删除失败 | `vcs_error: can not remove ref: <path>` / `can not remove ref log: <path>` | 沿用 P122 清理文本 |
| ref 名非法（refs 层） | `vcs_error: invalid ref name: <ref_name>` | 共享读取器既有文本（命令层先做短名校验，正常不触发） |

**判定口径**（与 P129/P130 一致）：`not found` 是**命令层**语义错误（exit 1），`delete_ref` 层把
「两处都没有」当 `found=false` 的正常返回；坏存储/IO 失败是 `vcs_error` + exit 1；
所有**降级/跳过**的 `vcs_warn` 面（P129 prune/peel）本轮不新增。

### 2.7 关键不变式（正确性/安全）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | **双删**：loose 与 packed 两处都必须失去该 ref；`delete_ref` 是唯一实现 | 只删 loose → 读取回退 packed，被删 ref 复活旧值（P129 loose-first） |
| **I2** | **peel 行随 ref 行删**：`^<peeled>` 是 ref 行的附属行 | 孤儿 peel 行 → packed 解析 fail-closed 或 peel 错误归属 |
| **I3** | **坏 packed fail-closed**：删除前严格校验，坏文件不重写 | 静默丢掉别的 ref 行/把坏文件「修」成更坏 |
| **I4** | **先 packed 后 loose**：中间失败只允许「ref 仍存在」，不允许「复活旧值」 | 删一半后读到与删除前后都不同的值 |
| **I5** | **原子整份替换**：临时文件 + fsync + rename；失败清理临时文件 | 读者看到半份 packed 文件（ref 丢失/解析错误） |
| **I6** | **当前分支保护**：`-d`/`-D` 都拒绝 HEAD 指向的分支 | 把工作区所在分支删掉，后续 commit 写回已删 ref |
| **I7** | **`-d` 只删已合并**：tip 必须是 HEAD 或 HEAD 祖先；unborn HEAD 按未合并拒绝 | 用安全删除丢掉未合并提交的引用 |
| **I8** | **输出冻结**：branch/tag 列表/创建、其它全部命令的 stdout/stderr/exit code 不变 | 破坏 P0–P130 冻结的 601 条 smoke 断言 |
| **I9** | **删除不 gc 对象**：只删 ref，不删 commit/tree/blob/tag 对象 | 与 git 语义不符、可能误删可恢复数据；对象回收交给 `vcs gc` |
| **I10** | **职责分层**：合并/当前分支检查在命令层，`delete_ref` 只做 ref 存储操作 | refs 层耦合命令语义，未来 fetch prune/update-ref 无法复用 |

---

## 3. 使用示例

> **口径说明**：P131 实现仍在落盘中；以下命令按 §2 契约编写，成功/拒绝输出由实现轮提供样例后由 Lead
> 校正（`<!-- LEAD: ... -->`）。夹具在 `%TEMP%` 的临时 `.code` 仓库，**不触碰工作区、不执行 git**。

### 3.0 夹具：一个带分支/轻量 tag/annotated tag 的仓库

```powershell
mkdir E:\work\p131-a; cd E:\work\p131-a
code_cli.exe vcs init .
"one" > a.txt; code_cli.exe vcs add a.txt; code_cli.exe vcs commit -m "first"
code_cli.exe vcs branch dev
code_cli.exe vcs tag v1                    # 轻量 tag
code_cli.exe vcs tag v2 -m "release"       # annotated tag（pack-refs 后带 ^peeled 行）
code_cli.exe vcs branch
# 预期：vcs_branch_line master <64hex> *、vcs_branch_line dev <64hex>、vcs_branch=ok branches=2
code_cli.exe vcs tag
# 预期：vcs_tag_line v1 <64hex>、vcs_tag_line v2 <64hex>（peel 后的 commit）、vcs_tag=ok tags=2
```

### 3.1 `branch -d`：删已合并分支（成功）

```powershell
code_cli.exe vcs branch -d dev
# 预期：vcs_branch_delete=ok name=dev                     exit 0
code_cli.exe vcs branch
# 预期：只剩 master；vcs_branch=ok branches=1
# .code\refs\heads\dev 已删除；若 dev 曾折叠进 packed-refs，其 refs/heads/dev 行也已消失
code_cli.exe vcs rev-parse dev
# 预期：vcs_error: unknown revision: dev                 exit 1（读路径不再找到 dev）
```

### 3.2 `branch -d/-D`：拒绝删当前分支

```powershell
code_cli.exe vcs branch -d master
# 预期：vcs_error: can not delete the checked out branch   exit 1
code_cli.exe vcs branch -D master
# 预期：vcs_error: can not delete the checked out branch   exit 1（-D 也不允许）
code_cli.exe vcs branch
# 预期：master 仍在（带 " *"）
```

### 3.3 `branch -d` 拒绝未合并 + `-D` 强删

```powershell
code_cli.exe vcs branch feature
code_cli.exe vcs checkout feature
"f" > f.txt; code_cli.exe vcs add f.txt; code_cli.exe vcs commit -m "feature work"
code_cli.exe vcs checkout master
code_cli.exe vcs branch -d feature
# 预期（两行）：
#   vcs_error: branch not fully merged: feature            exit 1
#   vcs_warn: use -D to force delete: feature
code_cli.exe vcs branch -D feature
# 预期：vcs_branch_delete=ok name=feature                  exit 0（跳过合并检查）
code_cli.exe vcs branch
# 预期：vcs_branch=ok branches=1（只剩 master）
```

### 3.4 `tag -d`：轻量/annotated tag 与 packed `^peeled` 行

```powershell
code_cli.exe vcs pack-refs --prune
# 预期：vcs_pack_refs=ok refs=3 pruned=3（master/dev/v1/v2 折叠；具体数字按夹具）
Get-Content .code\packed-refs
# 预期（annotated tag v2 后面有 peel 行）：
#   # pack-refs with: peeled fully-peeled sorted
#   <oid> refs/heads/dev
#   <oid> refs/heads/master
#   <oid> refs/tags/v1
#   <oid> refs/tags/v2
#   ^<commit oid>
code_cli.exe vcs tag -d v2
# 预期：vcs_tag_delete=ok name=v2                         exit 0
Get-Content .code\packed-refs
# 预期：refs/tags/v2 行与其 ^<commit oid> 行一起消失；header 和其它行逐字节保留
code_cli.exe vcs tag
# 预期：只剩 v1；vcs_tag=ok tags=1
code_cli.exe vcs tag -d v1
# 预期：vcs_tag_delete=ok name=v1                         exit 0
```

### 3.5 错误场景

```powershell
code_cli.exe vcs branch -d nosuch
# 预期：vcs_error: branch not found: nosuch                exit 1
code_cli.exe vcs tag -d nosuch
# 预期：vcs_error: tag not found: nosuch                   exit 1
code_cli.exe vcs branch -d
# 预期：vcs_error: usage: branch -d|-D <name>              exit 1
code_cli.exe vcs tag -d
# 预期：vcs_error: usage: tag -d <name>                    exit 1
code_cli.exe vcs branch -d dev master
# 预期：vcs_error: usage: branch -d|-D <name>              exit 1
code_cli.exe vcs tag -D v1
# 预期：vcs_error: unknown option: -D                      exit 1
code_cli.exe vcs branch -d "bad..name"
# 预期：vcs_error: invalid branch name: bad..name          exit 1

# packed 文件损坏：删除必须 fail-closed，不静默重写
Add-Content .code\packed-refs "garbage-line"
code_cli.exe vcs tag -d v2
# 预期：vcs_error: invalid packed-refs line: <repo>\.code\packed-refs   exit 1
# 且 packed-refs 字节不变（坏的这行保留，等待用户用 vcs pack-refs 重建）
```

### 3.6 删除后的读取一致性

```powershell
# 删除只影响 ref 可见性，不影响对象与工作区
code_cli.exe vcs rev-parse master
# 预期：vcs_rev=<master oid>（master 未删）
code_cli.exe vcs log
# 预期：vcs_log=ok commits=N（HEAD 分支未删）
code_cli.exe vcs gc --dry-run
# 预期：被删分支独占的 commit 变为不可达，出现在 dry-run 报告中（是否真正回收由 vcs gc 决定）
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | `<!-- LEAD: build 0/0 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=605 fail=0**（601 + 4 条 P131 断言，§4.2） | `<!-- LEAD: smoke 601+4=605 -->` |
| `vcs help` | **74 行**（72 + 2 行 branch/tag 删除说明） | `<!-- LEAD: help 74 -->` |
| action_diff | 动作表/枚举不变（`vcs`=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note，条目数不变） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=133 links=2661`（本文档轮实测，2026-12-01，见 §4.5） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | `<!-- LEAD: POSIX 0 error -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式/对象 oid 无回归（P131 不碰对象库与索引） | `<!-- LEAD: vcs_oracle=ok 或 skipped -->` |
| 自测（删除矩阵） | §4.3 的场景全部符合预期 | `<!-- LEAD: 自测 PASS=N/N，见 §4.3 -->` |
| git 对拍 | §4.4 的 refs/packed-refs 对拍一致 | `<!-- LEAD: git 对拍 PASS/差异 -->` |

### 4.2 4 条新增 smoke 断言（设计草案，由 Lead 落盘到 smoke.ps1）

建议放在 P129/P130 的 packed-refs/packed-remote 断言（[smoke.ps1:1749-1806](../../ai/code-package/validation/smoke.ps1)）
之后，使用独立临时仓库夹具：

1. **`vcs branch delete`**：master 上提交 → `branch dev`；`vcs branch -d dev` 退出 **0** 且匹配
   `vcs_branch_delete=ok name=dev`，`.code\refs\heads\dev` **不存在**，`vcs branch` 列表不再有 dev。
2. **`vcs branch delete checked out`**：`vcs branch -d master`（或 `-D master`）退出 **1** 且匹配
   `can not delete the checked out branch`，master 仍在。
3. **`vcs branch delete unmerged`**：feature 分支上提交后回 master；`-d feature` 退出 **1** 且匹配
   `branch not fully merged: feature`；随后 `-D feature` 退出 **0** 且列表不再有 feature（安全/强制双语义）。
4. **`vcs tag delete packed`**：建 annotated tag v2 → `vcs pack-refs --prune` → `vcs tag -d v2` 退出 **0**
   且匹配 `vcs_tag_delete=ok name=v2`，`.code\packed-refs` 中**无** `refs/tags/v2` 且**无**其 `^` peel 行，
   `vcs tag` 不再列出 v2。

`<!-- LEAD: 4 条断言的最终标签/文本以 smoke.ps1 落盘为准（601+4=605）；若本轮不新增断言，则 smoke 维持 601，请回填实际数 -->`

### 4.3 自测矩阵（可复现，PowerShell）

| 编号 | 场景 | 期望 |
| --- | --- | --- |
| **D1** | `branch -d` 删已合并的 loose-only 分支 | exit 0，`vcs_branch_delete=ok name=dev`，loose 文件消失，列表-1 |
| **D2** | `branch -d` 删 packed-only 分支（先 `pack-refs --prune`） | exit 0，packed-refs 无该行，loose 本就不存在，`rev-parse dev` 失败 |
| **D3** | `branch -d` 删「loose + packed 同名」分支 | exit 0，**两处都消失**（读取不再回退复活） |
| **D4** | `branch -d` 当前分支 | exit 1，`can not delete the checked out branch`，master 保留 |
| **D5** | `branch -D` 当前分支 | 同 D4（-D 也不放行） |
| **D6** | `branch -d` 未合并分支 | exit 1，`branch not fully merged` + `use -D to force delete`，分支保留 |
| **D7** | `branch -D` 未合并分支 | exit 0，分支删除 |
| **D8** | detached HEAD 下删一个指向当前 oid 的分支 | exit 0（没有「当前分支」），HEAD 仍 detached |
| **D9** | unborn HEAD（init 后未 commit，手工写 refs/heads/x）下 `branch -d x` | exit 1，未合并拒绝；`-D x` exit 0 |
| **D10** | `tag -d` 轻量 tag（loose + packed 两种形态） | exit 0，`vcs_tag_delete=ok name=...`，列表-1 |
| **D11** | `tag -d` annotated tag（packed 带 `^peeled`） | exit 0，ref 行 + peel 行都消失，header/其它行字节不变 |
| **D12** | `tag -d` 不存在的 tag | exit 1，`tag not found` |
| **D13** | `branch -d` 不存在 / 非法名 / usage | exit 1，对应错误文本 |
| **D14** | packed-refs 坏行下 `tag -d`/`branch -d` | exit 1，packed 错误文本，**文件字节不变**（fail-closed） |
| **D15** | 删除后 `vcs branch`/`vcs tag`/`rev-parse`/`log`/`status` | 列表与读取一致；未删 ref 输出逐字节不变 |

### 4.4 git 对拍（refs/packed-refs 布局与删除语义）

P107 的 [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 只对拍**对象 oid**，不覆盖 refs；
P131 的删除是 refs 布局变化，因此单独做一次「导出 → 真 git 删 → 行集对拍」（本步骤由 Lead 执行，非本文档轮）：

1. ours：建仓库 → commit → `branch dev`、轻量 `tag v1`、annotated `tag v2` → `vcs pack-refs --prune`；
2. `vcs export-git out.git --packed-refs --worktree`，得到与 ours 同对象的真实 git 仓库（sha1 翻译层，P127）；
3. 在 `out.git` 里用真 git 执行 `git branch -d dev`（已合并）、`git tag -d v2`；ours 侧执行
   `vcs branch -d dev` / `vcs tag -d v2`；
4. 对拍（每条一行，失败即报）：
   - 两边的**剩余 ref 名集合**一致（ours 用 `vcs branch`/`vcs tag` 列表；git 用 `git for-each-ref`）；
   - 两边的 `.code/packed-refs` 与 `.git/packed-refs` **ref 行 + `^peeled` 行集合**一致
     （header 文本允许不同实现写法，但 refname→oid 与 peel 存在性必须一致）；
   - 被删 annotated tag 的 `^peeled` 行两边都不存在；
   - 删除后 `git fsck --no-dangling` 不因「缺 ref」报错（对象仍在）；
5. 记录：`<!-- LEAD: git 对拍 refs=N packed_lines=M peel=ok 或差异明细 -->`。

> 环境：本机 `git version 2.45.2.windows.1`（`C:\Program Files\Git\cmd\git.exe` 与 PATH 均可）；
> 对拍只在 `%TEMP%` 临时仓库进行，**不对 iwant 仓库执行任何 git 写操作**。

### 4.5 文档轮证据（2026-12-01，P130 末基线）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 基线行数 | `code_vcs_refs.h` **105**、`code_vcs_refs.cpp` **1,050**、`code_vcs.h` **329**、`code_vcs.cpp` **1,401**、`smoke.ps1` **1,811** 行 | 逐文件 `ReadAllLines().Length` 实测 |
| smoke 断言 | **601** 条 `Check '...'`（602 个 `Check` 含 1 个 `function Check` 定义） | 静态计数 |
| build 源 | **39 源**（[build.ps1:18-58](../../ai/code-package/validation/build.ps1) 的 sources 数组） | 静态计数 |
| `vcs help` | **72 行**（P131 目标 74） | P130 末 `code_cli.exe vcs help` 计数 |
| 当前 `-d` 行为 | `vcs branch -d dev` / `vcs tag -d v1` → `vcs_error: unknown option: -d`，exit 1；`--help` 同样未知 | 本文档轮 `%TEMP%` 实测 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文追加 note 后复跑） | §4.1 |
| doc_links | `doc_links=ok files=133 links=2661`（本文写出后实测） | 文档轮 |
| 实现/自测证据 | `<!-- LEAD: smoke 605 + 自测 D1–D15 + git 对拍输出 -->` | — |

### 4.6 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. 官方 `smoke.ps1` 复跑确认 **pass=605 fail=0**（若 4 条断言未落盘则回填实际数）；
3. `vcs help` 行数确认 **74**（72 + 2）；
4. `action_diff`（动作表/枚举不变）与 POSIX 分支编译结果；
5. 自测 D1–D15 的实测输出（尤其 D3 双删、D4/D5 当前分支、D8/D9 detached/unborn、D14 fail-closed）；
6. §4.4 git 对拍的 ref 行/peel 行一致性结论；
7. 实现文件最终行数与 §2.1/§7 设计目标的偏差（refs.h/refs.cpp/code_vcs.h/code_vcs.cpp）；
8. `capability_check.py` / `doc_links_check.py` 最终输出；
9. commit message（一行英文 ≤72 字符）与 tag（`code-package-p131`，是否推送由 Lead 定）；
10. `doc/code-database/README.md` 的文档索引（01–127 → 01–128，P131 行）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **`-D` 仍拒绝当前分支**：与 git 一致（安全语义，不是能力缺口）；要换分支先 `vcs checkout <other>`。
2. **无 `branch -m`（改名）**：改名=删旧建新，但没有「先建后删」的原子命令；需要手工
   `branch new old` + `branch -d old`（两步非原子，且新分支指向旧 oid 时 `-d old` 的合并检查会因
   HEAD 未移动而拒绝——需 `-D`）。P132 建议补。
3. **无 `--set-upstream` / `--track` / `--unset-upstream` / `branch -u`**：本引擎没有 branch upstream 配置，
   `-d` 的合并检查**只看 HEAD**（git 在有 upstream 时会用 upstream 判定，本引擎无此分支）。
4. **无远端 ref 删除同步**：没有 `push <remote> --delete <branch>` / `push <remote> :<branch>`；
   P131 的 `delete_ref` 只作用于**本地** `.code`。远端 ref 仍只能被新值覆盖（P130 写侧语义）。
5. **fetch `--prune` 尚未接入 `delete_ref`**：它仍走 P122 的 `code_vcs_remote_delete_ref`
   （只删 loose + reflog，[code_vcs_remote.cpp:636-661](../../src/code/code_vcs_remote.cpp)）。
   因此**本地 packed-only 的 tracking ref 仍然删不掉**——P130 §5 #3 的缺口在本轮只是「有了正解」，
   没有闭环；接入是 P132 的建议（§6）。
6. **不写 reflog 删除记录**：删除不追加 `<old> <zero> ...` 行，也没有 git 的
   `Deleted branch <b> (was <oid>)` / `Branch: deleted ...` 记录；`vcs reflog` 看不到删除事件。
   被删 branch 自己的 reflog 文件会被删除（与 git 删分支一致），HEAD reflog **不动**。
7. **无 CAS / 无跨进程锁**：`delete_ref` 是「读两处 → 重写 packed → 删 loose」三步，没有 ref lock 跨整个
   删除过程。并发写者可能在读后写回同名 ref：最终结果取决于时序（最坏情况：删除成功但并发创建被吞，
   或删除失败但 ref 已变）。单进程 CLI/测试环境下可接受；多进程并发需要 P132 的 CAS/锁（§6）。
8. **删除不回收对象**：只删 ref，不 gc；被删分支/tag 独占的 commit/tree/blob/tag 对象仍在
   `.code/objects`（可用 `vcs gc` 回收，且对象在 gc 前可恢复）。与 git「删 ref 不删对象」一致。
9. **不检查 annotated tag 的 tag 对象是否存在**：`tag -d` 只删 ref（loose/packed 行），即使 tag 对象
   已丢失也能删；不打印旧 oid（git 会打印 `was <oid>`）。
10. **不做 `--dry-run` / 不支持一次删多个 name / 无 `-f`**：每命令只删 1 个 ref；批量删除用循环。
11. **packed-refs 重写不做「重新 peel/重新排序」**：只删除目标行与紧随 peel 行，其它行逐字节保留。
    这依赖 P129 `pack_refs` 已写入的 `sorted` 顺序与 header；若用户手工造了乱序 packed 文件，
    删除后仍保持乱序（不主动修正）。
12. **packed-refs 文件本身不删除**：删到只剩 header 时保留 header-only 文件，不改变
    「文件缺失 = 空 packed 存储」的既有缺失语义（[refs.cpp:196](../../src/code/code_vcs_refs.cpp)）。
13. **删除当前分支的报错不含 name/路径**：`can not delete the checked out branch` 不输出分支名与工作区路径
    （与 git 的文本不同），脚本若需知道是哪个分支应自行结合 `vcs branch` 的 ` *` 标记。
14. **Windows 文件占用等平台失败**：loose/reflog 的 `remove()` 在文件被占用/只读时会失败，
    命令按 §2.6 报 `can not remove ref`/`can not remove ref log` + exit 1；此时 packed 已先重写，
    ref 仍可通过 loose 读到（删除未完成、状态一致，重试收敛）。

---

## 6. P132 建议

1. **round-trip 固化**（127 §6 #1 的延续）：把 P127/P128 的「`.code` → `export-git` → 真实 git 2.45.2 →
   `pack-refs`/ref 删除 → 行集对拍」做成可复跑脚本（扩展 [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1)
   或新增 `vcs_refs_oracle.ps1`），覆盖：loose/packed 混合、annotated tag peel 行、删当前分支/未合并拒绝、
   删后 `git for-each-ref` 与 `vcs branch`/`vcs tag` 一致。
2. **远端 packed 对象**：让 fetch/push/clone 能直接读远端 VSPK `objects.pack`（本地先 unpack 或流式译码），
   消除「packed 远端需先 unpack」的边界；与 P130 的远端 packed-refs 读、P131 的本地 packed-refs 删除
   合起来才是完整的 packed 仓库支持（127 §6 #5 的同一件事）。
3. **ref 删除同步 / force-with-lease**：① `push --delete` 与 `fetch --prune` 接入 `delete_ref`
   （尤其 packed-only tracking ref 的删除）；② 给删除/推送加 CAS（ref lock 内重读旧值再比较），
   实现 `--force-with-lease`；③ 远端 ref 的删除需要传输层语义（本地路径协议可直接用 `delete_ref`）。
4. **`branch -m` 改名 + `tag -f` 覆盖**：改名=原子「create new + delete old」（或 refs 层 rename），
   覆盖=「校验旧值 → 写新值」；两者都要纳入 reflog 记录（本轮删除无记录）。
5. **reflog 删除记录**：为删除追加 `<old> <zero>` 行（git 的 `core.logAllRefUpdates` 语义）并在
   `vcs reflog` 中显示；同时支持 `reflog expire`（127 §6 #8），让删除/改名可追溯。
6. **packed-refs 写侧统一**：P129 `pack_refs` 与 P131 `delete_ref` 各写一次 packed 文件，建议抽出
   「packed-refs 读-改-写事务」helper（解析 → 变更 → 校验 → 原子写），未来 `update-ref -d`/prune/rename
   都复用它，避免两份写路径漂移。
7. **`--dry-run` 与批量**：`branch -d --dry-run`、`tag -d --dry-run` 只报告将删什么；支持 `--multiple`
   或从 stdin 读 name；对 CI 友好。
8. **`branch -d` 的 upstream 语义**：等 branch config/upstream 落地后，把合并检查扩展为
   「merged into HEAD or its upstream」（git 语义）；当前只看 HEAD 是如实简化。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P131**（refs 删除：`vcs branch -d/-D <name>`、`vcs tag -d <name>`；`Ccode_vcs_refs::delete_ref` 双删 loose+packed、`^peeled` 行随删、packed-refs 严格校验后原子整份重写、loose/reflog/空目录清理、当前分支与未合并检查；help +2 行；无新子命令/动作表/`.cpp`） |
| 实现提交 | `<!-- LEAD: 一行英文 ≤72 字符 + commit hash -->` |
| 修改（实现，写域外） | [code_vcs_refs.h](../../src/code/code_vcs_refs.h)（105 → 约 110：`delete_ref` 声明/契约）；[code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp)（1,050 → 约 1,180：行级过滤 + 原子重写 + 删除顺序 + 清理）；[code_vcs.h](../../src/code/code_vcs.h)（Not implemented 注释更正）；[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,401 → 约 1,520：branch/tag 删除解析、检查、输出、help 2 行）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（601 → 605，+4 断言，Lead 落盘）。`build.ps1`、动作表/枚举、`code_vcs_*.cpp` 其余文件不变（落盘后以 Lead 回填为准） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P131 branch/tag delete`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/128-p131-ref-delete.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=133 links=2661`（本文写出后实测，2026-12-01） |
| build | `<!-- LEAD: build 39 源 0 error / 0 warning；build_gen ok -->` |
| smoke | `<!-- LEAD: pass=605 fail=0（601+4） -->` |
| help | `<!-- LEAD: 74 行（72+2） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| git 对拍 | `<!-- LEAD: §4.4 refs/packed-refs 对拍结论（ref 行集合 + peel 行） -->` |
| 实测（自测矩阵） | `<!-- LEAD: D1–D15 PASS 数 + 输出摘要 -->` |
| 规模基线（P130 末） | `code_vcs_refs.h` 105、`code_vcs_refs.cpp` 1,050、`code_vcs.h` 329、`code_vcs.cpp` 1,401；help 72；smoke 601；build 39 源；capability 35/35/0/0 |
| 规模（P131 设计目标） | refs.h 约 110、refs.cpp 约 1,180、code_vcs.cpp 约 1,520；help 74；smoke 605；build 39 源；`<!-- LEAD: 最终行数 -->` |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；P130 末 `code_cli.exe`；git 2.45.2.windows.1（仅对拍用，未对 iwant 仓库执行 git 写操作）；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p131`（Lead 决定是否推送） |

---

## 附录 A：P131 删除契约速查

```text
命令（只作用于本地 .code；每命令 1 个 name）
  vcs branch -d <name>   安全删除：拒绝当前分支 / 拒绝 tip 不是 HEAD 祖先的分支
  vcs branch -D <name>   强制删除：拒绝当前分支，不做合并检查
  vcs tag -d <name>      删除轻量或 annotated tag（无合并/当前分支检查）
  vcs branch/tag 其它用法（列表/创建）逐字节不变

refs 层（code_vcs_refs.h）
  Ccode_vcs_refs::delete_ref(ref_name, bool &found)
    1 校验 ref 名（invalid ref name）
    2 读 packed 并严格校验（坏存储 fail-closed，不写任何东西）
    3 过滤目标 "<oid> <ref>" 行 + 紧随的 "^<peeled>" 行；其余字节逐字节保留
    4 删到行才用 P129 原子 writer 重写 packed-refs（临时文件 + fsync + rename）
    5 删 loose 文件（存在才删）→ 清理空父目录（保留 refs/<category>）
    6 删该 ref 的 reflog（logs/<ref_name>）→ 清理空 logs 目录（logs/HEAD 不动）
    7 found = loose 存在过 || packed 删到行；两处都没有 = found=false（不是错误）
  顺序：packed 先、loose 后；中间失败只允许「ref 仍存在」，绝不复活旧值

输出
  成功 stdout exit0：vcs_branch_delete=ok name=<b> / vcs_tag_delete=ok name=<t>
  当前分支     ：vcs_error: can not delete the checked out branch            exit1
  -d 未合并    ：vcs_error: branch not fully merged: <b>                      exit1
                 vcs_warn: use -D to force delete: <b>
  不存在       ：vcs_error: branch not found: <b> / tag not found: <t>        exit1
  语法         ：vcs_error: usage: branch -d|-D <name> / tag -d <name>        exit1
  坏 packed    ：P129 既有 packed 错误文本（fail-closed，不删任何东西）       exit1

help（+2 行，72 → 74）
  branch -d|-D <name>     delete a branch (-d refuses a tip not merged into HEAD; -D forces)
  tag -d <name>           delete a lightweight or annotated tag
```

## 附录 B：P131 错误面速查（细节不逐字冻结）

```text
删除命令层（新增）
  can not delete the checked out branch
  branch not fully merged: <name>
  use -D to force delete: <name>                      （vcs_warn 前缀）
  branch not found: <name>
  tag not found: <name>
  usage: branch -d|-D <name>
  usage: tag -d <name>

refs 层 / packed（P129 文本，删除路径首次可见）
  invalid ref name: <ref_name>
  can not read packed-refs: <path>
  invalid packed-refs line: <path>
  invalid packed-refs object name: <path>
  invalid packed-refs ref name: <name>
  invalid packed-refs peel line: <path>
  packed refs too large (max 64 MiB): <path>
  can not create a temporary packed-refs file under: <dir>
  can not write the temporary packed-refs file: <path>
  can not rename the temporary packed-refs file to: <path>
  can not remove ref: <path>
  can not remove ref log: <path>

既有（不变）
  invalid branch name: <name> / invalid tag name: <name>
  not a repository (no .code directory from <cwd>)
  unknown option: <x>
  unknown revision: <name>（删除后用 rev-parse 访问已删 ref）

兼容性
  判定口径：not found 是命令层错误（exit1）；delete_ref 的 found=false 不是错误；
  坏存储/IO 失败 = vcs_error + exit1；P0–P130 冻结输出与 601 条既有 smoke 断言不变
```

## 附录 C：P130 → P131 的接口对照

| 能力 | P130 末实现 | P131 实现 |
| --- | --- | --- |
| 单 ref 读（loose→packed） | `code_vcs_read_repo_ref` / 类 `read_ref_value` | 不变（删除前用它取 tip 做检查） |
| 枚举 | `code_vcs_list_repo_refs` / 类 `list_refs` | 不变（列表输出逐字节不变） |
| 新建 loose ref | `create_ref_locked` | 不变 |
| 改 ref + reflog | `update_ref_atomic` | 不变 |
| packed 整份写 | `pack_refs` → `code_vcs_refs_write_packed` | **复用 writer**；新增行级过滤后整份重写 |
| 删 loose + reflog | remote.cpp `code_vcs_remote_delete_ref`（fetch prune 专用） | **新增 refs 层 `delete_ref`（loose + packed + reflog）**；remote helper 本轮不改 |
| 分支/标签创建 | `cmd_branch` / `cmd_tag` | 不变（解析循环前插删除模式，原有路径输出不变） |
| 分支/标签删除 | **不存在** | `cmd_branch` 的 `-d/-D`、`cmd_tag` 的 `-d` |

## 附录 D：P131 交付口径（实现轮落盘后由 Lead 校正）

> 说明：本文是 P131 的**设计/契约文档**，实现由 P131 实现轮落盘、Lead 集成；本附录记录
> 「设计契约 → 最终实现」的差异，作为 §2 各段的注脚。实现轮落盘后请按最终代码校正本文并回填
> §4/§7 的 `<!-- LEAD: ... -->`。

- **实现轮已确认的契约（2026-12-01 实现轮口述，落盘后复核）**：
  1. CLI 与输出行：`vcs_branch_delete=ok name=<b>` / `vcs_tag_delete=ok name=<t>`；
     拒绝文本 `can not delete the checked out branch`（无 name）、
     `branch not fully merged: <name>` + `vcs_warn: use -D to force delete: <name>`；
     不存在 `branch not found` / `tag not found`；usage 文本见 §4.2 附录 A；
  2. refs 层签名 `int Ccode_vcs_refs::delete_ref(const std::string &ref_name, bool &found);`；
  3. packed 重写：严格校验 → 过滤目标行与紧随 `^peeled` 行 → 逐字节保留其它行 → 只在删到行时
     用 P129 writer 原子重写；顺序 packed 先、loose 后；
  4. loose 删除后清理空父目录（保留 `refs/<category>`）；reflog 文件删除并清理空 logs 目录；
     不写 HEAD reflog 删除记录；
  5. `-d` 合并检查：tip == HEAD 或 tip ∈ HEAD 全部祖先（`collect_ancestors`）；unborn HEAD 拒绝；
     `-D` 跳过合并检查但仍拒绝当前分支；detached HEAD 不触发当前分支保护。
- **待校正清单**：
  1. packed-refs 只剩 header 时的处理（本文写「保留 header-only 文件」，以实现为准）；
  2. loose/reflog 删除失败的具体错误文本（本文沿用 P122 的 `can not remove ref`/`can not remove ref log`）；
  3. 实现文件最终行数与本文 §2.1/§7 设计目标的偏差；
  4. smoke 四条断言的最终标签/文本与总条数（601+4=605）；
  5. 自测 D1–D15 的实测输出（尤其 D3 双删、D14 坏 packed fail-closed）；
  6. §4.4 git 对拍的最终结论；
  7. `code_vcs.h` 的 Not implemented 注释是否已删掉 `branch delete`/`tag delete` 两条。
- **实现轮自测证据**：`<!-- LEAD: 自测脚本实际路径 + PASS 数 + git 对拍结论 -->`。
