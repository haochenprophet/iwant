# 127 P130：remote packed-refs 统一读取（push/fetch/clone 远端 ref 走 loose→packed 回退）

> **轮次**：P130 = P129（[126-p129-pack-refs.md](126-p129-pack-refs.md)）之后的续轮。
> P129 已把 `.code` **自己**的 refs 读写改成「loose 优先 + `<repo>/.code/packed-refs` 回退」，
> 覆盖了 `resolve_rev`/`read_head`/`ref_exists`/`list_refs`/`resolve_checkout_target`
> 以及 `gc`/`export-git` 等经 refs API 的读站点。
> 但 **remote 传输层（P118/P122）自己保留了若干「直接读远端 ref 文件」的 loose-only 路径**：
> push 的单分支旧值与 `--all`/`--tags` 旧值读取、远端 HEAD 的 unborn 判定。
> 这些路径绕过了 P129 的 refs 合并读，于是**只含 `packed-refs` 的远端**（`vcs pack-refs --prune`
> 折叠后）会被当成「旧值为 none」，non-fast-forward 保护被绕过、远端 HEAD 被误改写。
> **任务**：把 loose+packed 合并读提升为 **refs 层的按路径共享读取器**
> `code_vcs_read_repo_ref`/`code_vcs_list_repo_refs`（loose 优先、`<code>/packed-refs` 兜底、
> `^peeled` 行跳过并校验），让 push 旧值、push `--all`/`--tags`、fetch 的 heads/tags 枚举、
> 远端 HEAD 读取全部走同一实现（126 §6 #5 的建议原文，[126 §6 :829-832](126-p129-pack-refs.md)）；
> `Ccode_vcs_refs` 的读方法同步委托给这两个读取器，**本地层与远端层从此只有一条合并读实现**。
> **错误面与 P0–P129 冻结输出不变**。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json) 只在
> `vcs-object-store` 的 note 末尾追加 `; P130 remote packed refs`（条目数 **35 不变**）。
> `src/code/code_vcs_remote.*`、`src/code/code_vcs_refs.*`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1)、
> [build.ps1](../../ai/code-package/validation/build.ps1) 由 P130 实现轮与 Lead 持有，本文只读校准；
> **不执行任何 git 写操作**。
> **口径**：本文是**设计/契约文档**（P130 实现落盘前的合同 + 落盘核对）。
> §1/§2 的行号基于 2026-12-01 P129 末基线（`code_vcs_remote.cpp` **1,392** 行、`remote.h` **106** 行、
> `code_vcs_refs.cpp` **945** 行、`refs.h` **83** 行、`code_vcs.cpp` **1,401** 行、`code_vcs.h` **318** 行；
> `vcs help` **72** 行、smoke **598** 条、build **39 源**、capability **35/35/0/0**），
> 并标注 **P130 落盘观测**（2026-12-01 11:15–11:18 前后：`refs.h` **105**、`refs.cpp` **1,047**、
> `remote.h` **115**、`remote.cpp` **1,375**；smoke 待实现轮 +3 → **601**）。
> P130 落盘后 remote 行号会移动，**以最终代码为准**；实现轮实测、官方 build/build_gen/smoke、
> 自测/对拍全部用 `<!-- LEAD: ... -->` 标出（§4/§7/附录 D），由 Lead 回填并校正。
> **口径提示（重要）**：初稿设计把两个 helper 放在 remote.cpp 文件内；P130 实现轮选择把合并读
> **上提到 refs 层**（`code_vcs_refs.h/.cpp` 的共享读取器 + 类方法委托），比初稿更彻底。
> 本文 §2 已按**落盘实现**校正；`remote.cpp` 因此只删代码不改算法（1,392 → 1,375）。
> **输出契约**：P0–P129 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；**唯一行为变化**是「packed-only 远端」下原本被当作 none 的旧值现在被看见
> （non-fast-forward 真正生效、远端 HEAD 不再被误改写、坏 packed 文件 fail-closed），
> 以及 **3 条 smoke 断言** 598 → **601**；build **39 源不变**（不新增 `.cpp`）、help **72 行不变**、
> 动作表/枚举不变、capability **35 条不变**。

---

## 0. 结论摘要

1. **一个根因、四处绕过**：P129 的 packed 合并读只实现在 [`Ccode_vcs_refs`](../../src/code/code_vcs_refs.cpp)
   的方法里，而 remote.cpp 有四处**直接按文件读远端 ref**：
   ① push 单分支旧值（P129 末 [remote.cpp:1198-1215](../../src/code/code_vcs_remote.cpp)，
   `code_vcs_file_exists` + `read_text`）；
   ② push `--all`/`--tags` 旧值（P129 末 `code_vcs_remote_read_ref` [:588-611](../../src/code/code_vcs_remote.cpp)，
   调用点 [:1123](../../src/code/code_vcs_remote.cpp)，该 helper 在 P130 已删除）；
   ③ 远端 HEAD 的 unborn 判定（[`code_vcs_remote_head_unborn`](../../src/code/code_vcs_remote.cpp)，
   P129 末 [:548-582](../../src/code/code_vcs_remote.cpp)，目标 ref 存在性检查 [:574](../../src/code/code_vcs_remote.cpp)）；
   ④ fetch/clone 的远端 refs 枚举（P129 末 [:903-904](../../src/code/code_vcs_remote.cpp)、[:1327](../../src/code/code_vcs_remote.cpp)）
   ——④在 P129 落盘后**已经**经 refs 层看到 packed（见结论 4 的口径修正），但仍依赖「远端 `Ccode_vcs_refs`
   实例必须正确接线 repo_dir/odb」的隐式前提。
2. **合并读上提到 refs 层（P130 最终设计）**：[refs.h:28-44](../../src/code/code_vcs_refs.h) 新增两个
   **按仓库路径工作的自由读取器**：
   `code_vcs_read_repo_ref(repo_root, ref_name, sha, found)` = 单 ref，**loose 文件优先，缺失才读
   `<code>/packed-refs`**，两边都没有 = `found=false`（空 oid，不报错）；
   `code_vcs_list_repo_refs(repo_root, prefix, refs)` = 前缀枚举，**loose ∪ packed、loose 覆盖 packed**。
   `repo_root` 可以是「含 `.code` 的仓库根」或「`.code` 目录本身」，由
   [`code_vcs_refs_code_dir`](../../src/code/code_vcs_refs.cpp)（[:98-110](../../src/code/code_vcs_refs.cpp)）解析。
   **`Ccode_vcs_refs` 的 `read_packed_refs`/`read_ref_value`/`ref_exists`/`list_refs`/`walk_refs`
   全部委托给它们**（[refs.cpp:435-452](../../src/code/code_vcs_refs.cpp)、[:753-763](../../src/code/code_vcs_refs.cpp)、
   [:836-851](../../src/code/code_vcs_refs.cpp)），本地层与远端层不可能再漂移。
   **不复制解析逻辑**：`#` header 跳过、`^<peeled>` 行校验后丢弃（`^` 必须紧跟一条 ref 行、必须是 64 hex）、
   坏行 fail-closed，全部只有一份（[`code_vcs_refs_read_packed_file`](../../src/code/code_vcs_refs.cpp)
   [:143-228](../../src/code/code_vcs_refs.cpp)）。
3. **push 旧值可见 → non-fast-forward 真正生效**：单分支 push 的旧值（[remote.cpp:1195-1201](../../src/code/code_vcs_remote.cpp)）、
   `--all`/`--tags` 的 per-ref 旧值（[remote.cpp:1118-1124](../../src/code/code_vcs_remote.cpp)）都改走
   `code_vcs_read_repo_ref`。packed 远端上原本 `from=none` 的分支现在输出真实旧 oid；非快进按既有文本
   `vcs_error: non-fast-forward`（单分支，[:1202-1211](../../src/code/code_vcs_remote.cpp)）或
   `vcs_push_ref=fail ... reason=non-fast-forward`（多 ref，[:1124-1143](../../src/code/code_vcs_remote.cpp)）拒绝；
   标签「已存在且值不同」也恢复拒绝。**loose 远端/新分支的既有输出（含 `from=none`）逐字节不变**。
4. **口径修正（重要）**：任务前提里的「fetch 枚举也漏 packed refs」**在 P129 末基线不成立**。
   P129 的 [`list_refs`](../../src/code/code_vcs_refs.cpp) 已经是「先遍历 loose，再填 packed，同名 loose 覆盖」
   （P130 后为 [refs.cpp:836-843](../../src/code/code_vcs_refs.cpp)），fetch 经 `remote_refs.list_refs`
   （P129 末 [:903-904](../../src/code/code_vcs_remote.cpp)）**已经能枚举 packed heads/tags**；
   本轮实测（§1.3 E1）：对 `pack-refs --prune` 后的远端执行 `vcs fetch origin --tags` →
   `vcs_fetch=ok remote=origin refs=3 objects=6 tags=1 pruned=0`。P130 对 fetch/clone 的改动是
   **显式契约化**（fetch 直接调用 `code_vcs_list_repo_refs`，[remote.cpp:895-898](../../src/code/code_vcs_remote.cpp)；
   clone 经委托后的 `src_refs.list_refs`，[:1310-1313](../../src/code/code_vcs_remote.cpp)），语义/输出零变化，
   不是修一个不存在的漏读。真正的功能缺口是结论 3 与 5 的 push/HEAD 三处。
5. **远端 HEAD 不再被误判 unborn**：`code_vcs_remote_head_unborn` 的目标 ref 存在性检查改走
   `code_vcs_read_repo_ref`（[remote.cpp:557-597](../../src/code/code_vcs_remote.cpp)，[:591](../../src/code/code_vcs_remote.cpp)）。
   packed-only 远端上「HEAD 指向的分支已被折叠」时不再被判 unborn，首次 push 不会把 HEAD 改成第一个
   被推分支；坏 packed 文件则 fail-closed（push 报错而不是猜 `none`）。
6. **fetch/clone 枚举统一入口**：fetch 的 heads/tags 直接调用 `code_vcs_list_repo_refs`
   （[remote.cpp:895-898](../../src/code/code_vcs_remote.cpp)）；clone 仍用 `src_refs.list_refs`
   （[:1310-1313](../../src/code/code_vcs_remote.cpp)）——P130 后该方法委托共享读取器，二者是同一实现。
   clone 的 HEAD 保留判定（[:1323-1343](../../src/code/code_vcs_remote.cpp)）**不改**——它检查的是
   *目标仓库已复制的 loose heads*（clone 只复制 heads），而 HEAD 符号文件本身永不进 packed。
7. **写侧不变**：push 仍通过 `remote_refs.update_ref_atomic`/`create_ref_locked`/`write_head_atomic`
   写**loose**（[remote.cpp:1151](../../src/code/code_vcs_remote.cpp)、[:1157](../../src/code/code_vcs_remote.cpp)、
   [:1177](../../src/code/code_vcs_remote.cpp)、[:1218](../../src/code/code_vcs_remote.cpp)、
   [:1224](../../src/code/code_vcs_remote.cpp)）；packed 里的旧值被 loose 覆盖（P129 I4 的既有语义），
   远端下一次 `pack-refs` 重新折叠。**P130 只读远端 packed-refs，不写它**。
   fetch 在 P130 后不再创建远端 `Ccode_vcs_refs` 只读实例（[:830](../../src/code/code_vcs_remote.cpp) 只剩
   对象拷备用 `remote_odb`）；push 的 `remote_refs` 实例只用于写（[:1018](../../src/code/code_vcs_remote.cpp)）。
8. **改动面**：`code_vcs_refs.h/.cpp` 新增共享读取器并让类方法委托（P130 实现选择，见口径提示）；
   `code_vcs_remote.cpp` 删掉 loose-only helper、四处站点改调用共享读取器、契约注释更新；
   `code_vcs.cpp`/`code_vcs.h` **零改动**（无新命令/参数/输出，help 仍 72 行，动作表/枚举不变）；
   `build.ps1` 39 源不变（不新增 `.cpp`）。
9. **错误面不变（判定口径）**：missing ref 仍不是错误（empty oid / `from=none`）；
   不可读/坏格式仍是 `vcs_error` + exit 1。唯一文本归一：单分支 push 旧的
   `can not read remote branch: <b>` / `invalid remote branch value: <b>` 改为共享读取器的既有文本
   `can not read ref: refs/heads/<b>` / `invalid ref value: refs/heads/<b>`
   （这两条旧文本不在任何 smoke 断言里，见 §2.8/§4.3）。
10. **输出契约**：普通 loose 远端、空远端、本地命令的 stdout/stderr/exit code **零变化**；
    只有 packed-only 远端的三类 bug 场景行为改变（non-ff 从「误接受」变「拒绝」、HEAD 从「被改」变「保持」、
    坏 packed 文件从「被忽略」变「报错」）。这三类都是**修复**，不改变任何冻结断言行。
11. **规模/门禁（落盘观测，最终以 Lead 回填为准）**：`refs.h` **83→105**（+22：读取器声明/契约）、
    `refs.cpp` **945→1,047**（+102：读取器实现 + 类方法委托）、`remote.h` **106→115**（+9：契约注释）、
    `remote.cpp` **1,392→1,375**（−14：删 loose-only helper、站点改调用）；
    `vcs help` 仍 **72 行**；build **39 源**；smoke **598 → 601**（+3 条 packed 远端断言）；
    capability **35 条**只改 note。
12. **限制（先写在前面）**：远端仍是**本地路径协议**（无网络/认证）；远端 **packed 对象仍需先 `vcs unpack`**
    （对象传输只扫 loose 对象，[remote.cpp:364-410](../../src/code/code_vcs_remote.cpp)）；
    fetch `--prune` **不能删除只存在于 packed 文件里的 ref**（无 packed 行删除语义）；
    无 CAS/无跨进程锁；读不缓存（每次读取先解析仓库根 + 读一次 packed 文件）；不消费 `^peeled` 信息（只校验跳过）。

---

## 1. 背景

### 1.1 P129 做了什么、边界在哪

P129 交付了 `.code` 自己的 packed-refs 写侧与读侧（[126 §2](126-p129-pack-refs.md)）。
**P130 落盘后的统一形态**（行号为 2026-12-01 11:15–11:18 观测；`refs.cpp` 的解析逻辑由 P129 的类方法整体迁入
共享 helper，行为不变）：

| 层 | P130 落盘实现 | 位置 |
| --- | --- | --- |
| 共享读取器声明/契约 | `code_vcs_read_repo_ref` / `code_vcs_list_repo_refs`；`repo_root` 接受仓库根或 `.code` 目录 | [refs.h:28-44](../../src/code/code_vcs_refs.h) |
| 仓库根解析 | `code_vcs_refs_code_dir`：`<root>/.code` 存在则用它，否则把参数当 `.code` 目录；空参数 = 空仓库 | [refs.cpp:98-110](../../src/code/code_vcs_refs.cpp) |
| 有界文件读 | `code_vcs_refs_read_file`：无 `Ccode_vcs_odb` 实例也能读 ref/packed 文件（0 读/1 缺失/2 超限/−1 不可读） | [refs.cpp:112-141](../../src/code/code_vcs_refs.cpp) |
| packed 解析（唯一一份） | `code_vcs_refs_read_packed_file`：missing = 空表；`#` 跳过；`^<64hex>` 校验后丢弃；坏行/坏 refname/重复 fail-closed | [refs.cpp:143-228](../../src/code/code_vcs_refs.cpp) |
| loose 遍历（唯一一份） | `code_vcs_refs_walk`：深度上限、`.lock` 跳过、坏 loose warn+跳过 | [refs.cpp:230-287](../../src/code/code_vcs_refs.cpp) |
| 单 ref 合并读 | `code_vcs_read_repo_ref`：loose 优先 → packed 回退；两边都无 = found=false | [refs.cpp:289-340](../../src/code/code_vcs_refs.cpp) |
| 前缀枚举合并读 | `code_vcs_list_repo_refs`：loose ∪ packed，同名 loose 覆盖，std::map 字节序 | [refs.cpp:342-371](../../src/code/code_vcs_refs.cpp) |
| 类方法委托 | `read_packed_refs`/`read_ref_value`/`ref_exists`/`list_refs`/`walk_refs` 全部转发共享读取器 | [refs.cpp:435-452](../../src/code/code_vcs_refs.cpp)、[:753-763](../../src/code/code_vcs_refs.cpp)、[:836-851](../../src/code/code_vcs_refs.cpp) |
| 继承合并读的 API | `resolve_rev`/`read_head`/`resolve_checkout_target`/`resolve_commit`/`head_tree_files` | [refs.cpp:454-496](../../src/code/code_vcs_refs.cpp)、[:499-534](../../src/code/code_vcs_refs.cpp)、[:988-1030](../../src/code/code_vcs_refs.cpp) |
| 写侧 | `vcs pack-refs [--prune]` → 排序折叠 + 尽力 `^` peel + 原子整份重写 + loose 删除/空目录清理 | [refs.cpp:853-933](../../src/code/code_vcs_refs.cpp)、[code_vcs.cpp](../../src/code/code_vcs.cpp) `cmd_pack_refs` |

P129 头文件把边界写死：[refs.h:53-61](../../src/code/code_vcs_refs.h) 说明类读函数 consult the packed file
并让 loose 覆盖 packed；P130 把这句话升级为「**共享读取器是唯一实现**」（[refs.h:62-65](../../src/code/code_vcs_refs.h)）。
但 **remote.cpp 不属于 refs 层**，P129 的写域也不含它。[126 §2.6 的注](126-p129-pack-refs.md)
（:445-452）与 [126 §5 #12](126-p129-pack-refs.md)（:796-802）已经准确预言了本轮要修的东西：

> `push` 另有独立缺口：它读远端旧值走 `code_vcs_remote_read_ref`（remote.cpp:1123，仅 loose 文件）与
> `code_vcs_file_exists`（:1198），**P129 的 refs 合并读覆盖不到这两处**——推到 `.code` packed 远端时
> 旧值被当成 `none`，non-fast-forward 检查被绕过（写入 §5 #12；P130 修复建议见 §6 #5）。

两处与 [126 §2.6](126-p129-pack-refs.md)（:440、:445-452）的表述合起来，就是 P130 的任务来源
（[126 §6 #5 :829-832](126-p129-pack-refs.md)）：

> 把 `code_vcs_remote_read_ref`（remote.cpp:1123 一带）与 `code_vcs_file_exists`（:1198）改为用远端
> `Ccode_vcs_refs` 的合并读（`resolve_rev`/`lookup_ref`），消除「推到 packed 远端绕过 non-fast-forward」
> 的缺口；顺手让 `remote`/`clone` 的远端 refs 读取统一走 refs 层。

> 注：126 设计稿里的 `lookup_ref`/`unsigned int` 等签名与最终实现不同——P129 实际落盘为
> `read_ref_value`（`bool &found`）与 `pack_refs(bool, int &, int &)`，且空仓库 `pack-refs` 是
> `vcs_error: no refs to pack` + exit 1（不是设计稿的 header-only 文件）、成功行为
> `vcs_pack_refs=ok refs=N pruned=R`（无 `peeled=` 字段）。P130 以**实际代码**为准。

### 1.2 remote.cpp 的远端 ref 读取路径（P129 末基线 → P130 落盘）

远端在 P118/P122 的本地路径协议里是一个 `.code` 仓库目录；P129 末 remote.cpp 对它做了四类 ref 读取：

| # | 站点（P129 末基线） | 读法（P129 末） | packed-only 远端上的后果 |
| --- | --- | --- | --- |
| ① | push 单分支旧值：[remote.cpp:1198-1215](../../src/code/code_vcs_remote.cpp)（`code_vcs_file_exists` + `remote_odb.read_text` + `code_vcs_is_sha`） | **纯 loose 文件** | 旧值被当 `none`：non-ff 检查跳过，`from=none`，远端历史被倒退/分叉写坏 |
| ② | push `--all`/`--tags` 旧值：[`code_vcs_remote_read_ref`](../../src/code/code_vcs_remote.cpp) [:588-611](../../src/code/code_vcs_remote.cpp)，调用 [:1123](../../src/code/code_vcs_remote.cpp) | **纯 loose 文件**（missing = 空 oid） | 同上；`--all` 的 ancestor 检查与 `--tags` 的「已存在且值不同」检查都被整体绕过 |
| ③ | 远端 HEAD unborn：[`code_vcs_remote_head_unborn`](../../src/code/code_vcs_remote.cpp) [:548-582](../../src/code/code_vcs_remote.cpp)，目标存在性 [:574](../../src/code/code_vcs_remote.cpp) `code_vcs_file_exists(...)` | **目标 ref 纯 loose** | HEAD 指向的已折叠分支被判 unborn → 首次 push 把远端 HEAD 改成「第一个被推分支」 |
| ④ | fetch heads/tags 枚举：[:903-904](../../src/code/code_vcs_remote.cpp) `remote_refs.list_refs(...)`；clone heads：[:1327](../../src/code/code_vcs_remote.cpp) `src_refs.list_refs(...)` | **refs 层合并读**（P129 后 loose ∪ packed） | **已正确**（见 §1.3 E1）；P130 只是显式化/去隐式接线 |

写侧参照（P130 不改）：push 的远端写是 `remote_refs.update_ref_atomic`（P129 末 [:1154](../../src/code/code_vcs_remote.cpp)、
[:1232](../../src/code/code_vcs_remote.cpp)）与 `create_ref_locked`（[:1160](../../src/code/code_vcs_remote.cpp)），
HEAD 写是 `write_head_atomic`（[:1180](../../src/code/code_vcs_remote.cpp)、[:1238](../../src/code/code_vcs_remote.cpp)）；
它们都只写 loose（P129 I4 语义：新 loose 覆盖旧 packed，下次远端 `pack-refs` 重折叠）。

**P130 落盘后**（行号为观测值）：① [:1195-1201](../../src/code/code_vcs_remote.cpp) 改
`code_vcs_read_repo_ref`；② helper 删除，[:1118-1124](../../src/code/code_vcs_remote.cpp) 直接调用共享读取器；
③ [:557-597](../../src/code/code_vcs_remote.cpp) 目标检查改 [:591](../../src/code/code_vcs_remote.cpp)；
④ fetch 直接 `code_vcs_list_repo_refs`（[:895-898](../../src/code/code_vcs_remote.cpp)），
clone 仍调用 `src_refs.list_refs`（[:1310-1313](../../src/code/code_vcs_remote.cpp)）——该方法已委托共享读取器。

### 1.3 实测：packed-only 远端下的真实行为（2026-12-01，P129 末构建 = 修复前）

**环境**：Windows；`ai/code-package/validation/code_cli.exe`（P129 末构建，2026-12-01 10:58:38）；
夹具全部在 `%TEMP%\p130doc\` 下的临时 `.code` 仓库（不触碰工作区、不执行 git）。远端 A 执行
`vcs pack-refs --prune` 后 loose refs 全部消失、只剩 `.code\packed-refs`：

```text
# pack-refs with: peeled fully-peeled sorted
9e71700003250211db6d747e54d34cddb18d041190f04247de2239932c5263e2 refs/heads/master
9e71700003250211db6d747e54d34cddb18d041190f04247de2239932c5263e2 refs/heads/topic
9e71700003250211db6d747e54d34cddb18d041190f04247de2239932c5263e2 refs/tags/v1
```

| 编号 | 场景 | 实测输出（修复前） | exit | 结论 |
| --- | --- | --- | --- | --- |
| **E1** | 本地 B `vcs fetch origin --tags`（远端 packed-only） | `vcs_fetch=ok remote=origin refs=3 objects=6 tags=1 pruned=0` | 0 | **fetch 枚举不漏 packed**；P129 的 `list_refs` 已覆盖 |
| **E2** | 本地 B push 一个**分叉** master（B 的 master `7d7bbd5d…86b371` 不是远端 master `9e717000…63e2` 的后代） | `vcs_push=ok remote=origin branch=master from=none to=7d7bbd5d…86b371 objects=3` | **0** | **non-ff 被绕过**（bug）：应 `vcs_error: non-fast-forward` + exit 1 |
| **E3** | E2 之后远端状态 | `.code/packed-refs` 三行不变；新增 loose `.code\refs\heads\master`（= 7d7b…），读取被 loose 覆盖 | — | 远端 ref 被写坏（旧值 9e71 被分叉值覆盖）；下次 `rev-parse`/fetch 读到 7d7b |
| **E4** | push `--all`：本地 I（独立 master `fdc9782a…`）推到 packed-only 远端 H（master=`9e7170…`） | `vcs_push_ref=ok branch=master from=none to=fdc9782a…`、`vcs_push=ok remote=origin refs=1 objects=3` | **0** | 同一 bug 的多 ref 形态 |
| **E5** | 远端 D 的 HEAD 手工设为 `ref: refs/heads/topic`（topic 已折叠进 packed），本地 F push 一个新分支 master | `vcs_push=ok ... from=none to=c18438be…`；**远端 HEAD 从 `ref: refs/heads/topic` 变成 `ref: refs/heads/master`** | 0 | HEAD 被误判 unborn 并改写（bug） |
| **E6** | 远端 C 的 `.code\packed-refs` 追加一行 `garbage-line` 后 fetch / push | fetch：`vcs_error: invalid packed-refs line: <remote>\.code\packed-refs`，exit 1；push：`vcs_push=ok ... from=none ...`，exit **0** | 1 / 0 | fetch 走 refs 层已 fail-closed；push 完全忽略坏 packed 文件（同一根因） |
| **E7** | `vcs clone` 从 packed-only 远端 D | `vcs_clone=ok from=… to=… refs=2 objects=6 files=1` | 0 | clone 枚举 heads 经 `list_refs` 已正确 |

> **口径修正**：任务前提中的「fetch 枚举也漏 packed refs」与 E1 不符——P129 落盘后 fetch 枚举已经
> 合并 packed。P130 仍按计划把 fetch/clone 的读取显式化（fetch 直接调用共享读取器、clone 经委托），
> 但那是**契约统一**而非 bug 修复；真正的功能缺口是 E2–E6（push 两处旧值读取 + HEAD 目标存在性检查）。
> 本修正不改变 P130 的交付范围，只改变「哪几处是行为修复、哪几处是语义保持的重构」的归类（§2.4 表）。

### 1.4 为什么 P129 没修

- P129 写域是 `code_vcs_refs.*`（[126 写域 :14-18](126-p129-pack-refs.md)），`remote.cpp` 不由 P129 持有；
  `code_vcs_remote_read_ref` 是 remote.cpp 的 static helper（P129 末 [:590](../../src/code/code_vcs_remote.cpp)），
  无法从 refs 层自动覆盖；push 单分支旧值更是内联在命令函数里。
- P129 合并在 `Ccode_vcs_refs` 方法内部生效，前提是调用者把 `repo_dir`/`odb` 正确接线（如 fetch 的
  P129 末 [:900-904](../../src/code/code_vcs_remote.cpp)）。remote.cpp 里凡是「直接按路径读」的站点
  都不经过该对象，自然不受益。
- P129 文档已把该缺口列入 [126 §5 #12](126-p129-pack-refs.md) 与 [126 §6 #5](126-p129-pack-refs.md)，
  明确留给 P130；本轮只是兑现该待办，不是新发现。

### 1.5 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读（remote refs）** | `code_vcs_read_repo_ref`/`code_vcs_list_repo_refs` 共享读取器（refs 层）；push 单分支旧值、push `--all`/`--tags` 旧值、远端 HEAD 目标存在性、fetch heads/tags 枚举、clone heads 枚举全部走同一实现；`Ccode_vcs_refs` 读方法同步委托 |
| **不变** | 远端 ref **写**仍 loose（lock+rename）；clone 的 HEAD 保留判定（目标侧）不改；push/fetch/clone 的输出行、退出码、错误前缀不变；`code_vcs.cpp`/`code_vcs.h` 零改动 |
| **不做** | 远端 packed 对象的传输/解包（仍需 `vcs unpack`）；remote ref 删除（fetch `--prune` 只删本地 loose tracking refs）；push `--force`/`--force-with-lease`；CAS/跨进程锁；网络传输/认证/refspec；`^peeled` 信息的消费（只校验跳过）；packed-refs 写侧（远端由自己的 `pack-refs` 命令折叠） |

---

## 2. 设计

### 2.1 改动面（P129 末基线 → P130 落盘观测）

| 文件 | P129 末（本文实测） | P130 落盘（观测） | 角色 |
| --- | --- | --- | --- |
| [code_vcs_refs.h](../../src/code/code_vcs_refs.h) | **83** | **105**（+22：两个共享读取器声明与契约） | 合并读归属层 |
| [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) | **945** | **1,047**（+102：路径解析/有界读/packed 解析/loose 遍历/读取器实现；类方法委托） | P130 的读写主体（**不新增文件**） |
| [code_vcs_remote.h](../../src/code/code_vcs_remote.h) | **106** | **115**（+9：P130 契约注释；公开 API 不变） | 远端契约 |
| [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp) | **1,392** | **1,375**（−14：删 loose-only helper，四处站点改调用，契约注释） | 远端命令层 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) / [.h](../../src/code/code_vcs.h) | **1,401** / **318** | **不变**（无新命令/参数/输出；help 仍 72 行；动作表/枚举不变） | 命令层 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **598 条** | **+3 = 601**（§4.2） | 门禁断言（实现轮写域） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源** | **39 源不变**（不新增 `.cpp`） | 编译门禁 |

> 落盘观测时间 2026-12-01 11:15–11:18 前后；实现轮仍在收尾（smoke/build 证据待补），最终行数与门禁输出以
> Lead 回填为准（`<!-- LEAD: ... -->`）。初稿把 helper 设计在 remote.cpp 内；实现轮把合并读上提到
> refs 层，`remote.cpp` 因此只剩「删代码 + 改调用」，净 −14 行。

### 2.2 统一读取接口（P130 最终设计：refs 层共享读取器）

[refs.h:28-44](../../src/code/code_vcs_refs.h) 新增两个自由函数（`namespace n_code_vcs`）：

```cpp
//P130: repository-path ref readers shared by the local refs layer and by the remote
//protocol (push/fetch/clone no longer read a remote ref file with a bare loose-only
//fopen). `repo_root` is the repository root that holds .code, or the .code directory
//itself (the value code_vcs_remote_locate returns).
//  - code_vcs_read_repo_ref: one full ref name -> lowercase oid; a loose
//    <code>/refs/... file wins over the <code>/packed-refs entry (P129 format, '^'
//    peeled lines are validated and dropped). A ref that is neither loose nor packed is
//    "not found" (found=false, return 0); an unreadable or malformed store is an error.
//  - code_vcs_list_repo_refs: every ref below `prefix` (e.g. "refs/heads") of the loose
//    tree union the packed file, loose over packed, sorted by name (std::map order).
int code_vcs_read_repo_ref(const std::string &repo_root, const std::string &ref_name,
	std::string &sha, bool &found);
int code_vcs_list_repo_refs(const std::string &repo_root, const std::string &prefix,
	std::map<std::string, std::string> &refs);
```

实现要点（[refs.cpp:98-371](../../src/code/code_vcs_refs.cpp)）：

1. **仓库根解析一次**：`code_vcs_refs_code_dir(repo_root)`——`<root>/.code` 存在则用 `<root>/.code`，
   否则把 `repo_root` 当作 `.code` 目录本身；空参数 = 空仓库（所有读 miss，绝不落到进程 cwd 的相对路径）。
   所以调用者既可以从仓库根调用（本地层）也可以从 `locate` 返回的 `.code` 目录调用（远端层）。
2. **不依赖 `Ccode_vcs_odb`**：共享读取器走自己的有界文件读 `code_vcs_refs_read_file`
   （0 读 / 1 缺失 / 2 超限 / −1 不可读），因此远端读取**不需要**先创建/接线一个 odb 实例——
   「实例忘了接线就退化成 loose-only」的隐式前提被彻底删掉。
3. **单份 packed 解析**：`code_vcs_refs_read_packed_file` 就是 P129 的解析逻辑（missing = 空表；
   `#` header 跳过；`^<64hex>` 行必须紧跟一条 ref 行、合法则丢弃、非法则报错；坏行/坏 refname/重复
   fail-closed）。**`^peeled` 只在这一处处理**，读取器返回的永远是「refname → 对象 oid」，
   注释 tag 得到 tag 对象 oid（与 loose 一致）；peel 信息只由需要它的命令从对象库现算。
4. **单份 loose 遍历**：`code_vcs_refs_walk`（深度上限、`.lock` 跳过、坏 loose warn+跳过）。
5. **类方法委托**：`Ccode_vcs_refs::read_packed_refs`/`read_ref_value`/`ref_exists`/`list_refs`/`walk_refs`
   全部转发共享读取器（[refs.cpp:435-452](../../src/code/code_vcs_refs.cpp)、
   [:753-763](../../src/code/code_vcs_refs.cpp)、[:836-851](../../src/code/code_vcs_refs.cpp)），
   本地层（branch/tag/checkout/gc/export-git…）与远端层使用**字节相同**的合并顺序与错误规则。
6. **remote 的四个调用点**：
   - 远端 HEAD 目标存在性：[remote.cpp:591](../../src/code/code_vcs_remote.cpp)
     `code_vcs_read_repo_ref(remote_code, target, target_sha, found)`；
   - fetch heads/tags：[remote.cpp:895-898](../../src/code/code_vcs_remote.cpp) `code_vcs_list_repo_refs`；
   - push `--all`/`--tags` 旧值：[remote.cpp:1118-1124](../../src/code/code_vcs_remote.cpp) `code_vcs_read_repo_ref`；
   - push 单分支旧值：[remote.cpp:1195-1201](../../src/code/code_vcs_remote.cpp) `code_vcs_read_repo_ref`。
   clone 的 heads 枚举经 `src_refs.list_refs`（[:1310-1313](../../src/code/code_vcs_remote.cpp)）自动委托，
   语义等价。

设计理由（与初稿「remote.cpp 本地 static helper」方案对比）：

1. **两头都受益**：初稿只让远端复用 refs 层；最终设计反过来让 **refs 层也复用读取器**（类方法委托），
   本地与远端共享同一份解析/遍历/错误规则，未来改格式只改一处。
2. **按路径而不是按实例**：读取器只需要一个仓库路径，不需要 `Ccode_vcs_refs` 对象和 `Ccode_vcs_odb`
   指针；远端读取不再有「忘了接线」的失败模式，fetch 也因此删掉了远端只读实例。
3. **错误上下文一致**：坏 loose ref 的既有文本（`can not read ref: <name>` / `invalid ref value: <name>`）
   与坏 packed 文件文本（`can not read packed-refs: <path>` / `invalid packed-refs line: <path>` /
   `packed refs too large (max 64 MiB): <path>`）由读取器统一给出，push/fetch/clone 不再各写一套。
4. **无缓存**：与 P129 的 refs API 相同，每次调用解析一次仓库根（一次目录存在检查）+ 读一次 packed 文件
   （文件通常很小；本地路径协议不是高频网络循环）。代价写入 §5 #6。
5. **不新增全局常量**：复用 `CODE_VCS_MAX_FILE`（64 MiB，[odb.h:10](../../src/code/code_vcs_odb.h)）与
   `CODE_VCS_MAX_REF`（4096，[:14](../../src/code/code_vcs_odb.h)）；不新增 `.cpp`。

### 2.3 读取器语义细则

| 情形 | `code_vcs_read_repo_ref` | `code_vcs_list_repo_refs` |
| --- | --- | --- |
| loose 文件存在且合法 | 返回 loose 值（**覆盖**同名 packed） | loose 值进 map |
| loose 文件缺失、packed 有同名 | 返回 packed 值（found=true） | packed 值进 map（仅 prefix 匹配） |
| 两边都没有 | `sha=""`、found=false、return 0（= `from=none`） | 不出现；loose 目录与 packed 都无 = 空 map、return 0 |
| loose 文件不可读/超限 | `vcs_error: can not read ref: <name>`、return 1 | `walk` 既有 warn+跳过（P129 行为不变） |
| loose 文件内容非 64 hex | `vcs_error: invalid ref value: <name>`、return 1 | `walk` 既有 warn+跳过（不变） |
| `<code>/packed-refs` 缺失 | 空表，继续 | 空表，继续 |
| packed 文件不可读/超 64 MiB | `can not read packed-refs: <path>` / `packed refs too large (max 64 MiB): <path>`、return 1 | 同左 |
| packed 行非法（坏 hex/坏 refname/`^` 位置/重复） | `invalid packed-refs line|object name|ref name|peel line: <path>`、return 1（**fail-closed**） | 同左 |
| refname 非法 | `invalid ref name: <name>`、return 1 | prefix 由调用者给定合法值 |
| `repo_root` 为空 | 所有读取 miss（return 0） | 空 map（return 0） |

> 注：`list_repo_refs` 沿 P129 `list_refs` 的容错风格——坏 loose ref 文件是 warn+跳过（历史行为），
> 坏 **packed** 文件是硬错误（fail-closed，防止 ref 凭空消失）。两者都在 P129 已定义，P130 不改。

### 2.4 站点改造清单（P130 落盘后）

| # | 站点（P130 落盘行号） | P130 改法 | 输出/行为影响 |
| --- | --- | --- | --- |
| 1 | push 单分支旧值 [:1195-1201](../../src/code/code_vcs_remote.cpp) | `code_vcs_read_repo_ref(remote_code, ref_name, old_oid, old_found)`；原来的 `code_vcs_file_exists` + `read_text` + `is_sha` 整块删除 | packed 旧值可见：`from=<old>`；non-ff 生效；loose 远端/新分支 `from=none` 不变；坏值错误文本归一（§2.8） |
| 2 | push `--all`/`--tags` 旧值 [:1118-1124](../../src/code/code_vcs_remote.cpp) | 直接调用 `code_vcs_read_repo_ref`；`code_vcs_remote_read_ref` helper 删除 | packed 旧值可见：分支 non-ff per-ref 拒绝、tag 冲突拒绝恢复；既有 `vcs_push_ref=...` 行字段不变 |
| 3 | 远端 HEAD unborn：[:557-597](../../src/code/code_vcs_remote.cpp)，目标检查 [:591](../../src/code/code_vcs_remote.cpp) | `ref:` 目标改为 `code_vcs_read_repo_ref(remote_code, target, target_sha, found)` + `found` 判定存在 | packed-only 远端不再误判 unborn，HEAD 不被改写；坏 packed → head_unborn 返回 1，push 报错退出 1 |
| 4 | fetch heads/tags 枚举 [:895-898](../../src/code/code_vcs_remote.cpp) | 直接 `code_vcs_list_repo_refs(remote_code, "refs/heads"/"refs/tags", heads/tags)`；不再创建远端只读 `Ccode_vcs_refs` 实例 | **语义/输出零变化**（P129 已合并；E1 实测） |
| 5 | clone heads 枚举 [:1310-1313](../../src/code/code_vcs_remote.cpp) | 保留 `src_refs.list_refs(...)`——P130 后该方法委托 `code_vcs_list_repo_refs`，实现已统一 | **语义/输出零变化** |
| 6 | clone 的 HEAD 保留判定 [:1323-1343](../../src/code/code_vcs_remote.cpp) | **不改**：`src_odb.read_text(<src>/HEAD)` 读的是永不进 packed 的 HEAD 符号文件；目标存在性检查 [:1334](../../src/code/code_vcs_remote.cpp) 检查的是**目标仓库**已复制的 loose heads（clone 只复制 heads，不复制 tags/remotes） | 零变化 |
| 7 | push 远端写（update/create/HEAD） [:1151](../../src/code/code_vcs_remote.cpp)、[:1157](../../src/code/code_vcs_remote.cpp)、[:1177](../../src/code/code_vcs_remote.cpp)、[:1218](../../src/code/code_vcs_remote.cpp)、[:1224](../../src/code/code_vcs_remote.cpp) | **不改**：仍用接好线的 `remote_refs` 实例写 loose | 零变化（loose 覆盖 packed 的 P129 语义） |
| 8 | fetch `--prune` 本地 tracking refs 删除 [:963-980](../../src/code/code_vcs_remote.cpp)、[`code_vcs_remote_delete_ref`](../../src/code/code_vcs_remote.cpp) [:636-661](../../src/code/code_vcs_remote.cpp) | **不改**（本地 refs 层已合并读；删除仍只删 loose + reflog） | 零变化；packed-only tracking ref 删不掉 → §5 #3 |

`remote_refs` 实例保留说明：push 仍需要它做**写**（atomic update / create / HEAD）；fetch 在 P130 后
只需 `remote_odb`（对象拷贝）与共享读取器，不再创建远端只读 `Ccode_vcs_refs`。本地仓库侧
`this->refs` 的读写全部不变。

### 2.5 push non-fast-forward：旧值可见后的判定与输出

单分支 push（[remote.cpp:1202-1211](../../src/code/code_vcs_remote.cpp) 的判定逻辑不变，只是 `old_oid` 来源变了）：

```text
code_vcs_read_repo_ref(remote_code, "refs/heads/<branch>", old_oid, old_found)
if old_oid 非空 且 old_oid != new_oid:
    collect_ancestors(new_oid)
    if old_oid 不是 new_oid 的祖先: vcs_error: non-fast-forward; exit 1
if old_oid == new_oid: 不写 ref（from=old to=old 的既有输出）
```

多 ref 模式（`--all`/`--tags`，[:1124-1143](../../src/code/code_vcs_remote.cpp)）不变：
分支 non-ff 或 tag 已存在且值不同 → 该 ref `vcs_push_ref=fail ... reason=non-fast-forward`，
其余 ref 继续，结束后 `vcs_push=fail ... failed=F` + exit 1。

行为矩阵（`old` 是否可见是唯一变化点）：

| 远端 ref 存储 | 旧值读取 | 分支 non-ff | tag 已存在且值不同 |
| --- | --- | --- | --- |
| loose（无 packed） | 既有 loose 文件 | 拒绝（既有） | 拒绝（既有） |
| packed-only（P129 `--prune` 后） | **P130：packed 回退命中** | **拒绝（修复前误接受）** | **拒绝（修复前误接受）** |
| 两边都没有 | not found = none | 接受（新分支/首次 push） | 接受（新 tag） |
| packed 文件损坏 | fail-closed | —（push 整个失败，不再猜 none） | 同左 |

### 2.6 远端 HEAD：unborn 判定修正

`code_vcs_remote_head_unborn` 的判定表（P130 后，[remote.cpp:557-597](../../src/code/code_vcs_remote.cpp)）：

| HEAD 状态 | 旧判定（P129 末） | P130 判定 |
| --- | --- | --- |
| HEAD 文件缺失 | unborn | unborn（不变） |
| HEAD 不可读 | `vcs_error: can not read remote HEAD` exit 1 | 不变 |
| `ref: <target>` 且 target 名非法 | unborn | unborn（不变） |
| `ref: <target>`，target 在 loose **或 packed** 中存在 | loose 时非 unborn；**packed-only 时误判 unborn** | **非 unborn**（修复） |
| `ref: <target>` 两边都不存在 | unborn | unborn（不变；首次 push 写 HEAD） |
| detached oid 文本 | 非 unborn | 非 unborn（不变） |
| `ref: <target>` 但 packed 文件损坏 | 旧：误判 unborn/忽略 | **fail-closed：push 报错 exit 1** |

「首次 push 把 HEAD 指向第一个被推分支」的逻辑（[:1166-1178](../../src/code/code_vcs_remote.cpp)、
[:1221-1225](../../src/code/code_vcs_remote.cpp)）不变，只是**只在真正 unborn 时**触发。

### 2.7 fetch/clone 枚举：显式契约化（语义零变化）

- fetch 的远端 heads/tags 继续来自 refs 层合并读（P129），P130 改为直接调用 `code_vcs_list_repo_refs`
  （[remote.cpp:895-898](../../src/code/code_vcs_remote.cpp)）；E1 已证明当前行为正确，
  **输出逐字节不变**，包括 `vcs_fetch=ok remote=<name> refs=N objects=M tags=T pruned=P`。
- clone 的远端 heads 经 `src_refs.list_refs`（[:1310-1313](../../src/code/code_vcs_remote.cpp)），
  P130 后该方法委托共享读取器，因此**即使调用点不改也已经统一**；clone 输出
  `vcs_clone=ok from=... to=... refs=N objects=M files=K` 不变。
- 为什么还要改：remote.cpp 里「远端 `Ccode_vcs_refs` 实例必须且只能按 fetch 的接线方式创建」是隐式前提，
  任何新增远端读取站点都可能忘接线而退化回 loose-only；共享读取器把「读任意仓库 refs」变成
  一个不需要 odb 实例的函数，P131 的 packed 对象传输与未来的 fetch refspec 可以直接复用。
- 不改：fetch `--tags` 的冲突预检查（[:901-929](../../src/code/code_vcs_remote.cpp)）、
  tracking ref 写入（[:934-949](../../src/code/code_vcs_remote.cpp)）、fetch `--prune`（[:963-980](../../src/code/code_vcs_remote.cpp)）
  都走本地 `this->refs`（P129 已合并读），行为不变。

### 2.8 错误面与输出契约

**判定口径不变**：missing ref 永远不是错误；不可读/坏格式 = `vcs_error:` + exit 1；
所有降级/跳过仍 `vcs_warn` + exit 0（P129 面）。

| 场景 | stdout/stderr | exit | P130 变化 |
| --- | --- | --- | --- |
| 旧值 missing（新分支/首次 push） | 既有行 `from=none` | 0 | 不变 |
| 旧值在 packed 中 | `from=<old 64hex>`（既有行字段） | 0 | **修复**（旧为 `from=none`） |
| 单分支 non-ff | `vcs_error: non-fast-forward` | 1 | **修复**（旧为接受） |
| 多 ref non-ff | `vcs_push_ref=fail branch=... from=<old> to=<new> reason=non-fast-forward` + `vcs_push=fail remote=... refs=N failed=F` | 1 | **修复**（旧为 `from=none` 接受） |
| tag 冲突 | 同上 `reason=non-fast-forward` per-ref | 1 | **修复** |
| 远端 packed 文件不可读 | `vcs_error: can not read packed-refs: <path>` | 1 | **新增失败面**（P129 文本；fetch 旧已有） |
| 远端 packed 行非法 | `vcs_error: invalid packed-refs line: <path>`（或 object name/ref name/peel line 变体） | 1 | **新增失败面**（push 旧忽略；E6） |
| 远端 packed 超限 | `vcs_error: packed refs too large (max 64 MiB): <path>` | 1 | 新增失败面 |
| 单分支旧值坏文本 | 由 `can not read remote branch: <b>` / `invalid remote branch value: <b>` **归一**为 `can not read ref: refs/heads/<b>` / `invalid ref value: refs/heads/<b>` | 1 | 文本归一（判定不变；不在任何冻结断言里） |
| 远端 HEAD 不可读 | `vcs_error: can not read remote HEAD: <path>` | 1 | 不变 |
| 远端 HEAD 目标 packed-only | 无额外输出；HEAD 不被改写 | 0 | **修复** |

**输出契约**（冻结面）：普通远端（loose）、空远端、本地命令的 stdout/stderr、退出码、对象 oid、
VSPK/VSPI 容器字节与 `help` 既有行**全部不变**；P130 只影响「远端 refs 只存在于 packed」这一形态，
而该形态在 P129 前不可能出现（P129 才引入 `.code/packed-refs` 写侧），因此不构成对 P0–P128 的回归。

### 2.9 关键不变式（正确性/安全）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | **旧值必须可见**：push 读远端旧 ref 一律 loose→packed，缺失才当 none | packed 远端 non-ff 被绕过，远端历史被倒退/分叉写坏（E2–E4） |
| **I2** | **HEAD 存在性判定 = loose ∪ packed** | 已存在的 HEAD 目标被判 unborn，远端 HEAD 被改写（E5） |
| **I3** | **坏存储 fail-closed**：坏 packed 文件是错误，不静默当空表 | 坏远端被当成「无旧值」，绕过保护并可能覆盖正确 ref（E6） |
| **I4** | **loose 优先**：loose 值永远覆盖同名 packed 旧值（含并发新值） | 读到旧 oid / 覆盖新提交 |
| **I5** | **P130 只读远端 packed-refs**：push 写 loose，远端 `pack-refs` 才重折叠 | 在传输层引入 packed 写/锁问题 |
| **I6** | **输出契约**：普通远端/本地命令零变化 | 破坏 P0–P129 冻结的 smoke/对拍 |
| **I7** | **无解析重复**：`^peeled`/header/坏行/loose 遍历只在共享读取器里实现一次；类方法与远端都委托它 | 两份解析器漂移，错误面不一致 |

---

## 3. 使用示例

> **口径说明**：P130 实现落盘尚未全部收尾（smoke/build 证据待实现轮补齐）；以下命令与输出按 §2 契约编写，
> 行为修复部分已由 §1.3 的修复前实测反证。实现轮落盘后由 Lead 用实测输出校正 §3/§4（`<!-- LEAD: ... -->`）。
> 夹具与 E2–E6 的实测环境一致：Windows、`%TEMP%\p130doc\`、P129 末 `code_cli.exe`。

### 3.0 夹具：packed-only 远端

```powershell
# 远端 A：2 个 commit + 1 分支 + 1 轻量 tag，然后折叠 refs
mkdir E:\work\p130-a; cd E:\work\p130-a
code_cli.exe vcs init .
"one" > a.txt; code_cli.exe vcs add a.txt; code_cli.exe vcs commit -m "first"
"two" > b.txt; code_cli.exe vcs add b.txt; code_cli.exe vcs commit -m "second"
code_cli.exe vcs branch topic
code_cli.exe vcs tag v1
code_cli.exe vcs pack-refs --prune
# 预期：vcs_pack_refs=ok refs=3 pruned=3
# .code\refs 下无 loose ref；.code\packed-refs 含 refs/heads/master、refs/heads/topic、refs/tags/v1
```

### 3.1 分叉 push：P130 后拒绝（修复 E2/E4）

```powershell
# 本地 B：独立历史（B 的 master 不是远端 master 的后代）
mkdir E:\work\p130-b; cd E:\work\p130-b
code_cli.exe vcs init .
"independent" > i.txt; code_cli.exe vcs add i.txt; code_cli.exe vcs commit -m "independent"
code_cli.exe vcs remote add origin E:\work\p130-a
code_cli.exe vcs push origin master
# P130 后预期：vcs_error: non-fast-forward            exit 1
# 远端不变：.code\packed-refs 的 master 仍是 <old 64hex>；.code\refs\heads\master 不存在
# P129 末实测（修复前）：vcs_push=ok ... from=none ...  exit 0（bug，见 §1.3 E2）
```

### 3.2 快进 push：旧值出现在 `from=`（修复后）

```powershell
# 从 packed-only 远端克隆（clone 的 refs 枚举经共享读取器，语义与 P129 相同）
code_cli.exe vcs clone E:\work\p130-a E:\work\p130-c
cd E:\work\p130-c
"three" > c.txt; code_cli.exe vcs add c.txt; code_cli.exe vcs commit -m "third"
code_cli.exe vcs remote add origin E:\work\p130-a
code_cli.exe vcs push origin master
# 预期：vcs_push=ok remote=origin branch=master from=<old 64hex> to=<new 64hex> objects=N   exit 0
# 远端出现 loose .code\refs\heads\master（覆盖 packed 旧值，读取正确）
# 远端再执行 vcs pack-refs --prune 后，packed 行更新为新 oid、loose 被清理
```

### 3.3 远端 HEAD 保持（修复 E5）

```powershell
# 模拟：远端 HEAD 指向已折叠进 packed 的分支
Set-Content E:\work\p130-a\.code\HEAD "ref: refs/heads/topic"
# 本地 B 推一个远端不存在的新分支
cd E:\work\p130-b
code_cli.exe vcs branch feature
code_cli.exe vcs push origin feature
# 预期：vcs_push=ok ... from=none ...                    exit 0
# 远端 HEAD 仍为 "ref: refs/heads/topic"（P130 后不再被改成 refs/heads/feature）
# 远端只多出 loose .code\refs\heads\feature
```

### 3.4 多 ref push：`--all` / `--tags`

```powershell
cd E:\work\p130-b
code_cli.exe vcs tag v1                                # 与远端同名 tag
code_cli.exe vcs push origin --all
# 预期（B 的 master 与远端 packed master 分叉）：per-ref 行
#   vcs_push_ref=fail branch=master from=<old> to=<new> reason=non-fast-forward
#   其余可推分支 vcs_push_ref=ok ...；vcs_push=fail remote=origin refs=N failed=1   exit 1
code_cli.exe vcs push origin --tags
# 预期：远端已有同值 v1 → vcs_push_ref=ok branch=tag v1 from=<oid> to=<oid>（不重写）
#       若值不同 → vcs_push_ref=fail branch=tag v1 ... reason=non-fast-forward   exit 1
```

### 3.5 fetch / clone（语义零变化，E1/E7）

```powershell
cd E:\work\p130-b
code_cli.exe vcs fetch origin --tags
# 预期：vcs_fetch=ok remote=origin refs=3 objects=N tags=1 pruned=0
# .code\refs\remotes\origin\master、...\topic 为 loose tracking ref（读取经本地 refs 合并）
code_cli.exe vcs clone E:\work\p130-a E:\work\p130-d
# 预期：vcs_clone=ok from=... to=... refs=3 objects=N files=2
# HEAD 保留 topic（源 HEAD 指向已折叠的 topic；目标侧 copy 后为 loose）
```

### 3.6 错误场景

```powershell
# 远端 packed 文件损坏：push/fetch 都 fail-closed
Add-Content E:\work\p130-a\.code\packed-refs "garbage-line"
cd E:\work\p130-b
code_cli.exe vcs push origin feature
# P130 后：vcs_error: invalid packed-refs line: E:\work\p130-a\.code\packed-refs   exit 1
code_cli.exe vcs fetch origin
# 一直如此（P129 refs 层）：同上，exit 1
# P129 末实测（修复前）：push 忽略坏 packed 文件并从 none 开始推，exit 0（E6）

# 空远端首次 push：from=none 的冻结行不变
mkdir E:\work\p130-e; cd E:\work\p130-e
code_cli.exe vcs init .; "x" > x.txt; code_cli.exe vcs add x.txt; code_cli.exe vcs commit -m x
code_cli.exe vcs remote add origin E:\work\p130-new
code_cli.exe vcs push origin master
# 预期：vcs_push=ok remote=origin branch=master from=none to=<64hex> objects=N   exit 0
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | `<!-- LEAD: build 0/0 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=601 fail=0**（598 + 3 条 P130 断言） | `<!-- LEAD: smoke 601/601 -->` |
| `vcs help` | **72 行不变**（无新命令） | `<!-- LEAD: help 72 -->` |
| action_diff | 动作表/枚举不变（vcs=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=132 links=2592`（本文档轮实测，2026-12-01） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | `<!-- LEAD: POSIX 0 error -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式无回归（P130 不碰对象库） | `<!-- LEAD: vcs_oracle=ok 或 skipped -->` |
| 自测（packed 远端矩阵） | §4.3 的 4 组场景全部符合预期 | `<!-- LEAD: 自测 PASS=N/N，见 §4.3 -->` |

### 4.2 3 条新增 smoke 断言（设计草案，实现轮落盘后按实际文本校正）

建议插在 P129 断言（[smoke.ps1:1749-1774](../../ai/code-package/validation/smoke.ps1)）之后：

1. **`vcs push packed non-ff`**：建远端 R → commit → `vcs pack-refs --prune`；建本地 L（独立 commit）
   → `vcs remote add origin R` → `vcs push origin master`：退出 **1**、stdout/stderr 含
   `non-fast-forward`、且远端 `.code\packed-refs` 中 `refs/heads/master` 行仍是旧 oid、
   `.code\refs\heads\master` **不存在**（E2 的回归守卫）。
2. **`vcs push packed head keep`**：远端 D 的 HEAD 改为 `ref: refs/heads/<已折叠分支>`
   （用 `checkout <branch>` 后 `pack-refs --prune`，或直接写 HEAD 文件），本地 push 一个新分支：
   退出 0、远端 HEAD 文本**逐字节不变**（E5 的回归守卫）。
3. **`vcs fetch packed remote`**：对 packed-only 远端 `vcs fetch origin --tags`：退出 0、
   `vcs_fetch=ok ... refs=<heads+tags> ... tags=1`、本地 `.code\refs\remotes\<name>\<branch>` 存在
   （E1/E7 的回归守卫；P129 末已通过，防未来退化）。
   `<!-- LEAD: 三条断言的最终标签/文本以 smoke.ps1 落盘为准（598+3=601） -->`

### 4.3 自测脚本骨架（可复现，PowerShell）

```powershell
# 用法：powershell -File p130_self_test.ps1 <code_cli.exe> [work_root]
# 覆盖：E2 单分支非快进、E4 --all 非快进、E5 HEAD 保持、E6 坏 packed fail-closed、E1 fetch 枚举
param([Parameter(Mandatory=$true)][string]$Cli, [string]$Root = "$env:TEMP\p130_self")

function Run([string[]]$cmd, [string]$cwd) {
    Push-Location $cwd
    $out = & $Cli @cmd 2>&1 | Out-String
    $code = $LASTEXITCODE
    Pop-Location
    [pscustomobject]@{ Code = $code; Out = $out }
}

if (Test-Path $Root) { Remove-Item -Recurse -Force $Root }
New-Item -ItemType Directory -Path $Root | Out-Null
$env:VCS_AUTHOR_NAME = 'p130'; $env:VCS_AUTHOR_EMAIL = 'p130@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$fails = 0
function Assert([string]$name, [bool]$ok) {
    if ($ok) { Write-Host "PASS $name" } else { Write-Host "FAIL $name"; $script:fails++ }
}

# 远端 A：2 commit + 分支 + tag，折叠成 packed-only
$a = Join-Path $Root 'a'; New-Item -ItemType Directory -Path $a | Out-Null
Run @('vcs','init','.') $a | Out-Null
Set-Content (Join-Path $a 'a.txt') 'one' -NoNewline
Run @('vcs','add','a.txt') $a | Out-Null; Run @('vcs','commit','-m','first') $a | Out-Null
Set-Content (Join-Path $a 'b.txt') 'two' -NoNewline
Run @('vcs','add','b.txt') $a | Out-Null; Run @('vcs','commit','-m','second') $a | Out-Null
Run @('vcs','branch','topic') $a | Out-Null; Run @('vcs','tag','v1') $a | Out-Null
$r = Run @('vcs','pack-refs','--prune') $a
Assert 'packed remote built' ($r.Code -eq 0 -and $r.Out -match 'vcs_pack_refs=ok refs=3')
$old = ((Get-Content (Join-Path $a '.code\packed-refs') | Select-String 'refs/heads/master').Line -split ' ')[0]

# E2：独立历史的 push 必须被拒绝且远端不动
$b = Join-Path $Root 'b'; New-Item -ItemType Directory -Path $b | Out-Null
Run @('vcs','init','.') $b | Out-Null
Set-Content (Join-Path $b 'i.txt') 'independent' -NoNewline
Run @('vcs','add','i.txt') $b | Out-Null; Run @('vcs','commit','-m','independent') $b | Out-Null
Run @('vcs','remote','add','origin',$a) $b | Out-Null
$r = Run @('vcs','push','origin','master') $b
$after = ((Get-Content (Join-Path $a '.code\packed-refs') | Select-String 'refs/heads/master').Line -split ' ')[0]
Assert 'E2 non-ff refused'   ($r.Code -eq 1 -and $r.Out -match 'non-fast-forward')
Assert 'E2 remote untouched' ($after -eq $old -and -not (Test-Path (Join-Path $a '.code\refs\heads\master')))

# E4：--all 同样拒绝
$r = Run @('vcs','push','origin','--all') $b
Assert 'E4 --all non-ff' ($r.Code -eq 1 -and $r.Out -match 'reason=non-fast-forward')

# E5：HEAD 指向 packed 分支时不被改写
Set-Content (Join-Path $a '.code\HEAD') 'ref: refs/heads/topic'
Run @('vcs','branch','feature') $b | Out-Null
$r = Run @('vcs','push','origin','feature') $b
$head = (Get-Content (Join-Path $a '.code\HEAD') -Raw).Trim()
Assert 'E5 head kept' ($r.Code -eq 0 -and $head -eq 'ref: refs/heads/topic')

# E6：坏 packed 文件 fail-closed（fetch 与 push 都必须报错）
Add-Content (Join-Path $a '.code\packed-refs') 'garbage-line'
$r = Run @('vcs','fetch','origin') $b
Assert 'E6 fetch fails closed' ($r.Code -eq 1 -and $r.Out -match 'invalid packed-refs line')
$r = Run @('vcs','push','origin','master') $b
Assert 'E6 push fails closed' ($r.Code -eq 1 -and $r.Out -match 'invalid packed-refs line')

# E1：干净的 packed 远端 fetch 枚举（另建干净远端，避免坏文件影响）
$c = Join-Path $Root 'c'; New-Item -ItemType Directory -Path $c | Out-Null
Run @('vcs','init','.') $c | Out-Null
Set-Content (Join-Path $c 'a.txt') 'one' -NoNewline
Run @('vcs','add','a.txt') $c | Out-Null; Run @('vcs','commit','-m','first') $c | Out-Null
Run @('vcs','branch','topic') $c | Out-Null; Run @('vcs','tag','v1') $c | Out-Null
Run @('vcs','pack-refs','--prune') $c | Out-Null
$d = Join-Path $Root 'd'; New-Item -ItemType Directory -Path $d | Out-Null
Run @('vcs','init','.') $d | Out-Null
Run @('vcs','remote','add','origin',$c) $d | Out-Null
$r = Run @('vcs','fetch','origin','--tags') $d
Assert 'E1 fetch packed' ($r.Code -eq 0 -and $r.Out -match 'vcs_fetch=ok .* refs=3 .* tags=1')

Write-Host ("P130 self-test: fails={0}" -f $fails)
if ($fails -gt 0) { exit 1 }
exit 0
```

`<!-- LEAD: 自测脚本实际路径 + PASS 数（预期 9/9）+ 逐场景输出摘要 -->`

### 4.4 文档轮证据（P129 末源码快照 + 实跑，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P129 末源码快照（本文档轮实测） | `remote.cpp` **1,392** / `remote.h` **106**；`refs.cpp` **945** / `refs.h` **83**；`code_vcs.cpp` **1,401** / `code_vcs.h` **318**；`gc.cpp` 510 | 逐文件 `(Get-Content).Length` 实测 |
| P130 落盘观测（2026-12-01 11:15–11:18 前后） | `refs.h` **105**、`refs.cpp` **1,047**、`remote.h` **115**、`remote.cpp` **1,375**；共享读取器与委托已落盘；smoke 尚未更新（仍 598） | 实现轮进行中，以最终代码为准 |
| `vcs help` | **72** 行（无 P130 新命令） | `code_cli.exe vcs help` 计数 |
| smoke 断言 | **598** 条 `Check '...'`（P129 末基线；P130 目标 601） | 静态计数 |
| build 源 | **39 源**（不新增 `.cpp`） | [build.ps1](../../ai/code-package/validation/build.ps1) 源列表 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文追加 note 后实测） | 本文档轮（§4.1） |
| doc_links | `doc_links=ok files=132 links=2592`（新增本文后复跑） | 本文档轮 `doc_links_check.py` 实测 |
| 修复前行为（E1–E7） | 见 §1.3 表（fetch 已读 packed；push non-ff 被绕过；HEAD 被改写；push 忽略坏 packed；clone 正常） | 本文档轮 `%TEMP%\p130doc` 实测，P129 末 `code_cli.exe` |
| 实现/自测证据 | `<!-- LEAD: smoke 601 + 自测 9/9 + build 0/0 输出 -->` | — |

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. 官方 `smoke.ps1` 复跑确认 **pass=601 fail=0**，以及 3 条新断言的最终标签/文本；
3. `vcs help` 行数确认 **72**（应无 P130 帮助行）；
4. `action_diff`（动作表/枚举不变）与 POSIX 分支编译结果；
5. §4.3 自测脚本落盘位置与 PASS 数（尤其 E2/E4/E5/E6 四组修复证据）；
6. 实现文件最终行数与本文 §2.1/§7 观测数字的一致性（refs.h/refs.cpp/remote.h/remote.cpp）；
7. `capability_check.py` / `doc_links_check.py` 最终输出；
8. commit message（一行英文 ≤72 字符）与 tag（`code-package-p130`，是否推送由 Lead 定）；
9. `doc/code-database/README.md` 的文档索引（01–126 → 01–127，P130 行）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **远端仍是本地路径协议**：remote 只是「配置里的本地目录」，没有网络/认证/协议协商；
   P130 只统一 ref 读取，不改变传输层边界（P118 起如此）。
2. **远端 packed 对象仍需先 `vcs unpack`**：对象传输只扫描 loose 对象
   （[`code_vcs_remote_scan_objects`](../../src/code/code_vcs_remote.cpp) [:364-410](../../src/code/code_vcs_remote.cpp)），
   P130 的 packed-refs 读取**不会**让 packed 对象变得可传输——refs 折叠与对象打包是两件事
   （P129 §5 #11 的边界原样保留）。
3. **无 ref 删除同步**：push 从不删除远端 ref；fetch `--prune` 只删除本地
   `refs/remotes/<name>/**` 的 **loose** 文件与 reflog（[`code_vcs_remote_delete_ref`](../../src/code/code_vcs_remote.cpp)
   [:636-661](../../src/code/code_vcs_remote.cpp)）。若某个 tracking ref 只存在于本地 packed-refs 文件
   （手工构造），`--prune` 无法删除 packed 行 → 陈旧 tracking ref 永远可见（需要 ref 删除/整份重写，
   `pack-refs` 本身也不删 packed 行，见 126 §5 #4）。
4. **写侧仍 loose**：push 的远端 ref 更新只写 loose；packed 中的旧值保留到远端下一次 `pack-refs`
   （读取正确因为 loose 优先；但远端 packed 文件可能长期含过期行）。P130 **不写**远端 packed-refs。
5. **无 CAS / 无跨进程锁协议**：旧值读取与 ref 写入之间仍有并发窗口（P118 既有；P130 让旧值更准确，
   但不把「读旧值-比较-写」变成原子）。多写者并发 push 仍可能互相覆盖。
6. **读不缓存**：每次 `code_vcs_read_repo_ref` 都会解析一次仓库根（一次目录存在检查），并在 loose 缺失时
   读一次 packed 文件；push `--all` 对 N 个 ref 各读一次（O(N × 文件大小)）。本地路径 + 通常 refs 不多，
   可接受；refs 数万级时是额外 I/O（与 P129 的 refs API 同样的取舍，126 §5 #6）。
7. **不消费 `^peeled` 信息**：读取器只校验并跳过 `^` 行（唯一实现 `code_vcs_refs_read_packed_file`）；
   注释 tag 的 ref→oid 仍是 tag 对象 oid，peel 结果由需要它的命令（`vcs tag`/`export-git`/`pack-refs`）
   从对象库现算。因此「远端 packed-refs 有 peel 行」不会改变任何命令输出。
8. **坏 packed 文件在远端是硬错误**：P130 后 push 遇到坏远端 packed-refs 会失败（此前被忽略）。
   这是有意的 fail-closed（I3）；用户可用 `vcs pack-refs` 在远端重建该文件（会整份重写）。
9. **单分支 push 的错误文本归一**：旧 `can not read remote branch: <b>` / `invalid remote branch value: <b>`
   由读取器文本取代（§2.8）；判定口径（`vcs_error` + exit 1）不变。这两条旧文本不在任何冻结断言里（§4.3 已核）。
10. **clone 不复制 tags/remotes**：P118 起 clone 只复制 `refs/heads`；P130 不改（packed refs 的存在不改变
    clone 的命名空间集合）；clone 后的 HEAD 保留判定仍按目标仓库 loose heads 检查。
11. **读取器的 ref 名校验采用本地规则**：ref 名必须通过 `code_vcs_is_valid_ref_name`
    （[refs.cpp:37-54](../../src/code/code_vcs_refs.cpp)）；list 枚举出的 ref 已校验，单点读取的名字由
    调用者提供（push 的 `refs/heads/<branch>` 已在更早校验）。
12. **错误文本不冻结**：P130 新增的 packed 读取错误文本属于 P129 面（`vcs_error: cannot/invalid packed...`），
    判定以「`vcs_error:` 前缀 + exit 1」为准；`vcs_warn` + exit 0 的降级面（P129 prune/peel）不变。
13. **远端 ref 写与本地读的旧值仍非原子**：P130 只保证读取正确，不保证 push 的「读旧值→copy objects→
    rename ref」整体原子；第 5 条是同一件事的另一种表述，列在这里避免误读为「P130 修了并发」。

---

## 6. P131 建议

1. **round-trip 固化**（本轮验证的下一步）：把 P129 §4.3 的 A–F 与本文 §4.3 的 E1–E6 写进
   [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 或 smoke 的可跳过分支：
   `pack-refs` ↔ `export-git --packed-refs` ↔ 真实 git 2.45.2（sha256 仓 `packed-refs` 逐字节对拍
   refname 列/peel 行存在性/header trait），并加「packed-only 远端 push/fetch/HEAD」的回归矩阵。
2. **git index 回写 stat**：P128 的 `.git/index` stat 全零遗留（[125 §4.3 B/§4.5](125-p128-git-index-export.md)）；
   下一步实现 index 的 stat cache 回填 / `vcs update-index --refresh` 等价命令，并把「status 前后
   index 是否变化」固化为实测断言。
3. **SHA-1 全链路**：让 vcs 引擎以 git 原生 object-format=sha1 直接读写 `.git` 仓库，而不是
   「SHA-256 `.code` + P126/P127/P128 翻译层」；哈希宽度（40/64 hex）抽成参数后，P129 的 packed-refs
   读写与 P130 的共享 ref 读取器可直接复用。
4. **submodule / gitlink**：`160000` gitlink 的对象映射（import/export 不丢）、`.gitmodules`、嵌套仓库、
   递归物化；P128 工作区物化已对 symlink/gitlink fail-closed（[125 §5 #3](125-p128-git-index-export.md)），
   submodule 需要单独的 index/工作区语义设计。
5. **远端 packed 对象传输**：让 fetch/push 能直接读远端 VSPK `objects.pack`（本地先 unpack 或流式译码），
   消除「packed 远端需先 unpack」的边界；与 P130 的 packed-refs 读侧合起来才是完整的 packed 远端支持
   （126 §6 #9 的同一件事）。
6. **ref 删除/改名**：`branch -d/-m`、`tag -d`、`fetch --prune` 的 packed 行删除（需要 packed 文件的
   行级删除或整份重写），补上 P127/§1 的缺口；这也是 P130 §5 #3 陈旧 tracking ref 的正解。
7. **push `--force` / `--force-with-lease` + CAS**：P130 让旧值可见之后，下一步是在 ref lock 内
   **重新读取并比较**旧值（compare-and-swap），消灭 P118 起「读旧值不在锁内复核」的并发窗口（§5 #5）。
8. **reflog expire**：`vcs reflog expire --expire=<time>` 清理旧 reflog 行并联动 gc 的可达性根，
   与 P119 的 reflog 读侧形成闭环（126 §6 #8）。
9. **`pack-refs --dry-run`**：只报告将写多少 ref/将删多少 loose，不落盘；便于 CI 与脚本预览（126 §6 #7）。
10. **共享读取器继续收编**：P130 的 `code_vcs_read_repo_ref`/`code_vcs_list_repo_refs` 已在 refs 层公开，
    下一步让 import/export/gitpack/未来的网络传输也统一用它（而不是各自的 ref 文件读），并考虑给
    读取器加一层可选的「一次读 packed 供多次查询」批处理入口（避免 push `--all` 的 O(N×file) 读）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P130**（remote packed-refs 统一读取：refs 层新增共享读取器 `code_vcs_read_repo_ref`/`code_vcs_list_repo_refs`（loose 优先 + `<code>/packed-refs` 回退、`^peeled` 跳过校验），`Ccode_vcs_refs` 读方法委托；remote 的 push 单分支旧值、push `--all`/`--tags` 旧值、远端 HEAD 目标存在性、fetch heads/tags、clone heads 全部改走统一读取；远端正向写仍 loose；无新命令/参数） |
| 实现提交 | `<!-- LEAD: 一行英文 ≤72 字符 + commit hash -->` |
| 修改（实现，写域外） | [code_vcs_refs.h](../../src/code/code_vcs_refs.h)（83→105：共享读取器声明/契约）；[code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp)（945→1,047：读取器实现 + 类方法委托）；[code_vcs_remote.h](../../src/code/code_vcs_remote.h)（106→115：P130 契约注释）；[code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp)（1,392→1,375：删 loose-only helper、4 站点改调用）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（598→601，+3 断言）。`code_vcs.cpp`/`code_vcs.h`/`build.ps1` 不变（落盘中观测，最终以 Lead 回填为准） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P130 remote packed refs`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/127-p130-remote-packed-refs.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=132 links=2592`（本文写出后实测，2026-12-01） |
| build | `<!-- LEAD: build 39 源 0 error / 0 warning；build_gen ok -->` |
| smoke | `<!-- LEAD: pass=601 fail=0（598+3） -->` |
| help | `<!-- LEAD: 72 行（无变化） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| 实测（自测矩阵） | `<!-- LEAD: E1–E6 修复后 PASS 数（预期 9/9）+ 对拍结论 -->` |
| 规模基线（P129） | `code_vcs_remote.cpp` 1,392、`remote.h` 106、`code_vcs_refs.cpp` 945、`refs.h` 83、`code_vcs.cpp` 1,401、`code_vcs.h` 318；help 72；smoke 598；build 39 源；capability 35/35/0/0 |
| 规模（P130 落盘观测） | `refs.h` 105、`refs.cpp` 1,047、`remote.h` 115、`remote.cpp` 1,375（2026-12-01 11:15–11:18 前后；`<!-- LEAD: 最终行数 + help 72 + smoke 601 + build 39 -->`） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；P129 末 `code_cli.exe`（2026-12-01 10:58:38）；git 2.45.2.windows.1（仅对拍用，未执行 git 写操作）；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p130`（Lead 决定是否推送） |

---

## 附录 A：remote ref 读取契约速查

```text
远端 = 本地路径上的 .code 仓库（P118 本地协议）
  远端 ref 布局：<remote>/.code/refs/<...>            loose（写侧永远写这里）
                 <remote>/.code/packed-refs           P129 折叠文件（P130 只读）
                 <remote>/.code/HEAD                  符号引用，永不进 packed

统一读取（refs.h；repo_root = 含 .code 的仓库根 或 .code 目录本身）
  code_vcs_read_repo_ref(repo_root, ref_name, sha, found)
    loose 文件存在且合法 → 返回 loose 值（覆盖同名 packed）
    loose 缺失、packed 有     → 返回 packed 值（found=true）
    两边都没有                → sha=""、found=false、return 0
    坏 loose                  → vcs_error: can not read ref / invalid ref value、return 1
    坏 packed                 → vcs_error: ... packed-refs ...、return 1（fail-closed）
  code_vcs_list_repo_refs(repo_root, prefix, refs)
    loose ∪ packed，同名 loose 覆盖；std::map 字节序；坏 loose warn+跳过 / 坏 packed 硬错误

类方法委托（本地层同一条实现）
  Ccode_vcs_refs::read_packed_refs/read_ref_value/ref_exists/list_refs/walk_refs → 共享读取器

使用站点（P130 后）
  push <remote> <branch>   旧值              → code_vcs_read_repo_ref（non-ff 有效）
  push <remote> --all/--tags 每个 ref 旧值   → code_vcs_read_repo_ref（per-ref non-ff/tag 拒绝）
  远端 HEAD unborn 判定     目标 ref 存在性   → code_vcs_read_repo_ref（loose ∪ packed）
  fetch <remote> [--tags]  heads/tags 枚举   → code_vcs_list_repo_refs（语义不变）
  clone <path> <dir>       heads 枚举        → src_refs.list_refs（已委托共享读取器；语义不变）
  clone HEAD 保留判定                         → 不变（目标侧 loose heads）

写侧（不变）
  push 远端 ref 更新：update_ref_atomic / create_ref_locked（loose + lock + rename）
  远端 HEAD 写：write_head_atomic（仅真正 unborn 时）
  P130 不写、不删远端 packed-refs；远端下一次 pack-refs 重新折叠

与 git 对照
  git receive-pack / fetch 读 ref 同样是 files backend 顺序：loose 优先，缺失回退 packed-refs
  本引擎与 git 的差异仍在对象层：.code 用 64 hex SHA-256，远端的 packed 对象需先 unpack
```

## 附录 B：P130 错误面速查（细节不逐字冻结）

```text
共享读取器 / packed-refs 读取（P129 文本，P130 在 push/HEAD 路径上首次可见）
  can not read packed-refs: <path>
  invalid packed-refs line: <path>
  invalid packed-refs object name: <path>
  invalid packed-refs ref name: <name>
  invalid packed-refs peel line: <path>
  packed refs too large (max 64 MiB): <path>
  cannot read a ref file: can not read ref: <ref_name>     （共享读取器）
  invalid ref value: <ref_name>                            （共享读取器）
  invalid ref name: <ref_name>                             （共享读取器）

remote 既有（不变）
  can not read remote HEAD: <path>
  not a repository (no .code directory from <cwd>)
  remote repository not found: <url>
  not a .code repository: <url>
  unknown remote: <name>
  usage: push <remote> <branch> | push <remote> --all | push <remote> --tags
  non-fast-forward                        （单分支 push）
  vcs_push_ref=fail ... reason=non-fast-forward   （多 ref push）

兼容性
  判定口径：missing ref 不是错误；坏值/坏 packed = vcs_error + exit 1；降级 = vcs_warn + exit 0
  P0–P129 冻结的 stdout/退出码/对象 oid 不变；唯一行为变化是 packed-only 远端的旧值可见/HEAD 不被改写
```

## 附录 C：P129 → P130 的接口对照（实现以此为准）

| 能力 | P129 落盘实际接口 | P130 实现 |
| --- | --- | --- |
| 解析 packed 文件 | `Ccode_vcs_refs::read_packed_refs`（类内解析） | 解析逻辑迁入 `code_vcs_refs_read_packed_file`；类方法只委托 |
| 单 ref 合并读 | `Ccode_vcs_refs::read_ref_value(ref_name, sha, bool &found)` | 新增 `code_vcs_read_repo_ref(repo_root, ref_name, sha, found)`；类方法委托；remote 直接调用 |
| 前缀枚举 | `Ccode_vcs_refs::list_refs(prefix, map)` | 新增 `code_vcs_list_repo_refs(repo_root, prefix, map)`；类方法委托；fetch 直接调用 |
| loose 遍历 | `Ccode_vcs_refs::walk_refs`（类内） | 迁入 `code_vcs_refs_walk`；类方法委托 |
| 删除 loose ref + reflog | remote.cpp 内 `code_vcs_remote_delete_ref` | 不变（fetch --prune） |
| loose-only 单 ref 读 helper | remote.cpp `code_vcs_remote_read_ref` | **删除**，调用点改共享读取器 |
| 远端 ref 写 | `update_ref_atomic`/`create_ref_locked`/`write_head_atomic` | 不变（push） |

> 注：126 设计稿的 `lookup_ref`/`pack_refs(..., unsigned int &peeled, ...)` 与实际落盘不同；
> P130 不再新增 refs 层的第二套接口，而是把 P129 的解析逻辑收编为共享读取器 + 委托。

## 附录 D：P130 交付口径（实现轮落盘后由 Lead 校正）

> 说明：本文是 P130 的**设计/契约文档**，实现由 P130 实现轮落盘、Lead 集成；本附录记录
> 「设计契约 → 最终实现」的差异，作为 §2 各段的注脚。实现轮落盘后请按最终代码校正本文并回填
> §4/§7 的 `<!-- LEAD: ... -->`。

- **已确认差异（初稿 → 落盘）**：
  1. helper 位置：初稿设计为 remote.cpp 文件内 static；落盘上提到 `code_vcs_refs.h/.cpp`
     自由函数（`code_vcs_read_repo_ref`/`code_vcs_list_repo_refs`），`Ccode_vcs_refs` 读方法委托。
     本文 §2 已按落盘校正；`remote.cpp` 净减 14 行；
  2. fetch 不再创建远端只读 `Ccode_vcs_refs` 实例（直接调用共享读取器）；
  3. clone 的调用点保留 `src_refs.list_refs`（P130 后该方法委托共享读取器，属同一实现）。
- **待校正清单**：
  1. 单分支 push 旧值坏文本是否归一（§2.8）还是保留 `can not read remote branch` 包装；
  2. 远端 HEAD 目标存在性检查是否覆盖 detached HEAD / 非法 target 的既有分支；
  3. 新增源码行数与本文 §2.1/§7 观测数字的最终一致性（refs.h/refs.cpp/remote.h/remote.cpp）；
  4. smoke 三条断言的最终标签/文本与总条数（598+3=601）；
  5. 自测 E1–E6 的实测输出（尤其 E5 HEAD 逐字节不变、E6 push 坏 packed fail-closed）；
  6. `code_vcs_remote.h` 的 `missing behavior` 注释是否已同步（P130 落盘观测：:82-86 已补
     「P130 only merges the ref store, not the object store」）。
- **实现轮自测证据**：`<!-- LEAD: 自测脚本实际路径 + PASS 数 + 对拍结论 -->`。
