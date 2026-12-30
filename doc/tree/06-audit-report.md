# 06 Tree 库总审计报告（旧 20 轮 + 通用负载 G1–G20）

> 审计对象：`src/tree` 通用树数据结构/算法库、`tree` CLI/动作表、`Ctree_db` 持久化、`tree_payload` 通用负载与
> `Ctree_generic` 泛化算法、`Ctree_map`/`Ctree_payload_map`、验证/文档/VS/仓库门禁。
> 审计依据：用户 20 轮目标（旧基础库 + 新通用负载 G1–G20）、`ai/tree-class/PROGRESS.md`、
> `ai/tree-class/tree_matrix.json`、`doc/tree/01..07`、实际门禁输出。
> 自动审计入口：`python3 ai/tree-class/tools/objective_check.py`（本报告 + 源码 + 矩阵 + PROGRESS 联动校验）。
> 结论：旧 20 轮结构/算法/CLI/DB 基线保持全绿；新通用负载与泛化算法 G1–G20 均已落地并通过门禁（G20 收尾完成，目标关闭）；已知边界与不宣称项见 §6 与 07 文档 §5。本报告在 G16 做文档口径刷新、G17 做 CLI/demo payload 往返与 golden 刷新、G18 做全量审计/objective 升级/边界复核、G19 完成全门禁回归（含完整 fuzz 与 ASan）、G20 完成最终文档/PROGRESS 收尾、推送与远端确认；
> 本报告为 G 战役最终审计口径（2026-12-30）；后续错误检查与优化战役 O1–O20 见
> [08-error-audit-and-optimization.md](08-error-audit-and-optimization.md)（O1 起进行中，最终以 O20 审计为准）。

## 1. 旧 20 轮目标逐项核对（结构/算法/CLI/DB 基线）

| 目标项 | 实现/交付物 | 验证证据 | 状态 |
| --- | --- | --- | --- |
| 红黑树（Red-Black） | `Ctree_rb`：parent/size/color、迭代插入删除与五条性质修复、`black_height/validate`、深拷贝 | harness 全 API；独立 262,342 checks；fuzz ordered；bench ordered_rb | 完成 |
| B 树 | `Ctree_btree`：可配置最小度数、分裂/借位/合并/根收缩、`range/kth/rank/validate` | harness；独立 850,612 checks；fuzz；bench | 完成 |
| B+ 树 | `Ctree_bplus`：键只在叶、叶链 `next/prev`、`range/first_leaf/validate` | harness；独立 8,100,546 checks；fuzz；bench | 完成 |
| Treap | `Ctree_treap`：确定性 PRNG、split/merge、order stats、`validate` | harness；独立 339,736 checks；fuzz；bench | 完成 |
| Splay 树 | `Ctree_splay`：parent/size、迭代 zig/zig-zig/zig-zag、访问即 splay、join 删除 | harness；独立 4,837,979 checks；fuzz；bench | 完成 |
| 二分提升 LCA | `Ctree_lca`：O(n log n) 建、O(log n) `lca/distance/kth_ancestor/node_at_depth/path_kth/on_path` | harness 全对/随机；独立 781,893 checks；fuzz；bench | 完成 |
| 重链剖分 HLD | `Ctree_hld`：懒标记段树、路径 sum/min/max/add、点/子树、`lca/kth/path_nodes`；G5 权重投影 | harness 随机暴力差分；独立 3,607,921 checks；fuzz；bench | 完成 |
| Link-Cut Tree | `Ctree_lct`：动态森林 link/cut/connected/find_root/make_root/lca、路径聚合/加/nodes；G5 provider | harness 动态森林模型；独立 3,144 checks + 随机；fuzz；bench | 完成 |
| 树序列化 | `Ctree_codec`：`tree-codec/1` 先序 child_count + hex 标签、严格解码/上限；G6 `tree-codec/2` payload 列 | harness；独立 8,662 checks；fuzz 变异；bench codec；CLI to/from-codec | 完成 |
| Ctree_db | 自动 id/父子根顺序/索引、增删改移、`tree-db/1`、原子 save/load、`validate`；G7 `tree-db/2` payload | harness；独立 2,153+112 checks；fuzz；CLI 全链路；bench db；`path(0)` 缺陷已修 | 完成 |
| CLI/动作表 | `Ctree` + `tree_action.h/.i`：33 actions / 35 words + 锚点、`TREE_*_HELP`、`--file`/`--recursive`、`lca/distance/path-stats/demo`；G8 payload 命令与自动 v2 | `actions_check=ok actions=33 words=35 errors=0`；`TREE_CLI pass=393 fail=0`；demo 88 命令 golden | 完成 |
| 随机/差分/ASan 验证 | harness 68,077；`fuzz_main.cpp` 12 组（O15 增 map/overflow/core）；payload 专项 fuzz；各结构独立压力；ASan+UBSan+LSan | `smoke.py`、`fuzz.py`、`payload_fuzz_check.py`、`bench.py`、`hardening_check.py`、`demo_check.py` | 完成 |
| 仓库门禁/工程同步 | `vs_project_sync`（7643 items / 7486 src）、`codebase_survey`、`portability64_audit`、`check_hygiene` | 每轮门禁输出；见 §4、§5 | 完成 |
| 轮次跟踪 | `ai/tree-class/PROGRESS.md`：旧 20 行计划 + Round 1–20 日志 + G1–G18 日志 | `objective_check.py`；`PROGRESS.md` | 完成（G20 收尾） |

## 2. 通用负载目标逐项核对（G1–G16）

| 目标项 | 实现/交付物 | 验证证据 | 状态 |
| --- | --- | --- | --- |
| 任意数据类型负载 | `tree_payload`：none/bool/int/uint/real/string/wstring/bytes/pointer/object/custom/Udata；`Udata` 32 类型桥、规范全序、一致哈希、format、type_tag、深拷贝/拥有/借用 | `payload_main.cpp` **710** 检查 + ASan/UBSan/LSan；`payload_fuzz` 95,520/15,234 | 完成 |
| owned/borrowed Udata/void*/Object*/custom | `make_pointer`/`make_object`/`make_owned_object`/`make_object(obj,owned)`/`make_custom(...,owned)`；G12 Object 共享所有权（shared_ptr 控制块、末次拷贝虚删除、借用不删除）；custom ops clone/destroy | payload 710；generic 925；payload fuzz 生命周期每步 alloc/free、alive 平衡 | 完成 |
| 节点/容器集成 | `tree_node::payload` + `set/get/clear/has_payload`；`Ctree` payload 重载/深拷贝；codec/DB/CLI 自动 v2 | smoke 68,077；CLI 393；payload 710；generic 925 | 完成 |
| 泛化遍历/visitor/traits/搜索/加权 | `Ctree_generic`：walk pre/in/post/level（skip/stop/环/共享）、enter/leave、`Ctree_visitor`、`walk_objects` + `visit_object`、traits、find_if/count_if/any/all、find_value、sum/min/max weights、transform_payloads、filter_clone | `generic_main.cpp` **925** 检查（含 ASan/UBSan/LSan）；`walk_objects` 对象 visitor | 完成 |
| 比较/相等/谓词/同构/哈希 | compare_nodes/equal_nodes/hash_node；equal/is_bst/is_symmetric/content_hash/rooted_isomorphic/isomorphic/rooted_iso_hash/iso_hash；G11 compare/canonical_hash；G12 walk_objects | generic 925（含 60 组随机 equal/反对称/传递、Ctree_algo/Ctree_iso 差分） | 完成 |
| 路径/DP/权重投影 | path_nodes/fold_path/path_sum/path_min/path_max/max_path_sum/tree_max_independent_set；HLD/LCT weight provider | generic 925；bench hld/lct/generic | 完成 |
| 泛化变换/剪枝/zip | map_values/prune_clone（删除提升）/zip_values/compare/canonical_hash | generic 925；payload fuzz 95,520 | 完成 |
| 值节点/有序映射 | `Ctree_map<K,V,Cmp>` AVL；`Ctree_payload_map`；G10 双向迭代器/range/lower_bound/erase；G15 纳入 hardening | generic 925；bench `payload_map`/`template_map`；hardening 11 | 完成 |
| codec v2 / DB v2 / CLI | `tree-codec/2`（tag+text、custom registry、运行时拒绝）；`tree-db/2`（serialize_v2/deserialize_auto）；CLI payload 命令与自动 v1/v2 | generic 925；payload 710；CLI 393；fuzz 往返；payload fuzz v2 变异原子性 | 完成 |
| 随机/差分/ASan | G13 payload 专项确定性 fuzz（6 组、每步生命周期守恒）；既有 fuzz 9 组；ASan/UBSan/LSan 复跑 | `TREE_PAYLOAD_FUZZ pass=95520 fail=0`；ASan 15,234/0；determinism ok | 完成 |
| 性能基准与优化 | G14 五组新 benchmark（187→219 checks）；`unordered_set` 形状/图优化（canonical_hash 9.0→5.5ms） | `TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490` | 完成 |
| 文档/KB/矩阵/示例 | `doc/tree/01..07`、KB47/KB README/ai README/tree README、AGENTS、05 生成矩阵、G16 可运行示例、G17 payload demo golden | `tree_matrix.py --check`；`examples_check.py` **TREE_EXAMPLE pass=28 fail=0**；`demo_check.py` **commands=88 lines=189** | 完成 |
| 轮次/提交/推送 | G1–G18 每轮一条英文单行提交 + 推送（失败重试 ≤3 并记录）；PROGRESS 日志 | `git log`；`origin/master`；PROGRESS | 完成（G20 最终确认） |

## 3. 交付物与当前计数（G16 快照，2026-12-30）

- **源码 `src/tree`**：**29 `.cpp` + 30 `.h` + 1 `.i` = 61 文件 / 27,030 行**（G12/G13 不增文件；G15 cleanup −32 行）。
  组件 29：`Ctree`/`tree_node`/`Ctree_algo`/`Ctree_func` + BST/AVL/RB/B-tree/B+ tree/Treap/Splay/heap/leftist/skew/
  trie/segment/Fenwick/union-find + LCA/HLD/LCT/RMQ/iso/centroid/codec/db + `tree_payload`/`Ctree_generic`/`tree_map`。
  `Ctree_algo` 36 方法；`Ctree_generic` 40 个唯一方法名；CLI 33 actions/35 words。
- **验证资产 `ai/tree-class/validation`**：`harness_main.cpp`/`smoke.py`、`actions_check.py`、`cli_main.cpp`/`cli_smoke.py`、
  `fuzz_main.cpp`/`fuzz.py`、`bench_main.cpp`/`bench.py`、`hardening_check.py`、`demo_check.py`、
  `payload_main.cpp`/`payload_check.py`、`generic_main.cpp`/`generic_check.py`、
  `payload_fuzz_main.cpp`/`payload_fuzz_check.py`、`examples_check.py`；
  **示例** `ai/tree-class/examples/generic_payload_demo.cpp`。
- **工具/矩阵**：`tree_matrix.json`、`tools/tree_matrix.py`（生成/校验 05 与文档数字）、`tools/objective_check.py`、
  `PROGRESS.md`、`README.md`。
- **文档 `doc/tree`**：`01`、`02`、`03`、`04`、`05`（生成）、`06`（本文件）、`07`（通用负载 G1–G16）；
  `demo/run_demo.sh` + `expected_output.txt`（88 命令 / 189 行 golden）。
- **KB/仓库**：`ai/kb/47-tree-algorithm-library.md`、KB README、`ai/README.md`、`AGENTS.md`；
  VS `winIwant`（7643 items / 7486 src；ClCompile 3671 / ClInclude 3872 / None 95）；
  `codebase-map.json`（103 packages / 7393 文件 / 262,769 行 / 2846 class_decls / 456 action_rows / 251 docs）。

## 4. 关键证据（G18 审计复跑）

| 门禁 | 结果 |
| --- | --- |
| `smoke.py` | `TREE_ALGO pass=68077 fail=0`；`real_headers=ok files=29`；`build ok (31 sources)` |
| `actions_check.py` | `actions_check=ok actions=33 words=35 errors=0` |
| `cli_smoke.py` | `TREE_CLI pass=393 fail=0` |
| `fuzz.py`（O15 全量） | `TREE_FUZZ normal pass=28260 fail=0`；`asan pass=7644 fail=0`；确定性 ok；长跑 58,730/14,208 |
| `payload_check.py` | `TREE_PAYLOAD pass=710 fail=0`（+ ASan/UBSan/LSan 710/0） |
| `generic_check.py` | `TREE_GENERIC pass=925 fail=0`（+ ASan/UBSan/LSan 925/0） |
| `payload_fuzz_check.py` | `TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250`；ASan `pass=15234 fail=0 seeds=3 steps=80`；determinism ok |
| `examples_check.py` | `TREE_EXAMPLE pass=28 fail=0`（27 必需步骤，两次运行输出一致，31 sources） |
| `bench.py` | `TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490`（2350–2950；quick n=10k≈427ms） |
| `hardening_check.py`（全部 29 文件 + Windows 分支语法检查） | `hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok` |
| `demo_check.py` | `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0` |
| `tree_matrix.py --check` | `files=29 components=29 algo=36 cli=33/35 docs=ok vs=7643/7486 errors=0` |
| `objective_check.py` | `tree_objective=ok checks=704 rounds=20 errors=0`（旧 20 轮 + G1–G20 类/API/门禁/矩阵/文档/边界/收尾联动） |
| `vs_project_sync.py --check` | `vs_project_sync=ok projects=3`（7643 items / 7486 src） |
| `codebase_survey.py --check` | `packages=103 files=7393 actions=456` |
| `portability64_audit.py --check` | `errors=0 warnings=1`（既有 `src/uri/uri_query.cpp:40`，与 tree 无关） |
| `check_hygiene.py` | `scanned=9095 errors=0 warnings=0` |
| ASan/UBSan/LSan | harness 68,077、payload 710、generic 925、payload fuzz 15,234、各结构独立压力均无泄漏/UB；G12–G16 新增 owned custom/Object 生命周期计数每步平衡 |

## 5. G1–G16 轮次摘要与修复

| 轮次 | 交付 | 关键修复/决策 |
| --- | --- | --- |
| G1 | `tree_payload` 核心（类型/ops/全序/哈希/Udata 桥/注册表） | 数值跨类型规范等价（int/uint/real/Udata）；指针/对象身份语义；owned custom 需 clone+destroy |
| G2 | `tree_node`/`Ctree` payload 集成、codec v1 保持字节不变 | payload 与旧 value/label/type/property 独立；`write` 节点所有权 |
| G3 | `Ctree_generic` 遍历/visitor/traits/搜索/加权/transform/filter | 环/共享安全；inorder 二叉约束；`transform_payloads` 移动语义 |
| G4 | equal/谓词/精确同构/哈希 | AHU 精确同构；拒绝 null 子/环；traits 覆盖 |
| G5 | 路径 fold/聚合、加权 DP、HLD/LCT 权重投影 | 64 位无符号回绕；provider 只影响后续注册 |
| G6 | `tree-codec/2` | 运行时负载显式拒绝；v1 字节兼容/v1-only；1MiB 标签等上限 |
| G7 | `tree-db/2` payload 持久化 | v1 serialize 拒绝 payload 存储；save/load 自动 v2；原子替换 |
| G8 | CLI payload 命令/自动 v2 | `to-codec` 非原子直写已记录；CLI registry 仅内置 point |
| G9–G10 | `Ctree_map`/`Ctree_payload_map` + 迭代器/范围/高级键 | AVL 旋转不搬节点→迭代器稳定；迭代校验/清理；`insert_or_assign` 替换返回 false |
| G11 | map_values/prune_clone/zip_values/compare/canonical_hash | 删除提升；compare child_count 先于子节点；canonical 根无序 |
| G12 | Udata 32 类型 conformance + Object* 共享所有权 + walk_objects | shared_ptr 控制块末次虚删除；forest 根 index 修正；visitor 仅分派 object 节点 |
| G13 | payload 专项确定性 fuzz | 6 组/步；每步 alloc/free、alive 平衡；v2 变异原子性；ASan 零泄漏 |
| G14 | 五组 benchmark + `unordered_set` 优化 | canonical_hash 9.0→5.5ms；find 21.6→10.8ms；哈希/输出不变 |
| G15 | `tree_map` 纳入 hardening（11 文件） | 清理 insert 递归未使用 parent；无裸 long；tree 25,995→25,963 行（G15 时点）；O1 后 26,056 行；O3 后 26,073 行；O4 后 26,095 行；O5 后 26,116 行；O6 后 26,158 行；O7 后 26,163 行；O8 后 26,190 行；O9 后 26,411 行；O10 后 26,554 行；O11 后 26,784 行；O12 后 26,885 行；O13 后当前 26,994 行；O14 无源码行变化（26,994 行）；O15 无源码行变化（26,994 行）；O16 后 27,017 行；O17 后 27,030 行；O18 全量审计（objective 690→704、limits 24、61 文件组件全覆盖）；O19 全门禁；O20 收尾 |
| G16 | 文档/KB/矩阵同步 + 可运行示例 | 修正陈旧计数（bench 187/2218、hardening 8、cpp 26 等）；`TREE_EXAMPLE pass=28`；示例覆盖 8 类路径 |
| G17 | CLI/demo payload 往返 + golden 刷新 | `pay.db` 36 条 payload 命令（i64/custom.point/udata.int、u64/i64 等价、clear/none、错误路径、dump v2、export/import、to/from-codec）；demo 52→88 命令、113→189 行；`demo_check` 从矩阵取命令数并校验 payload 节选 |
| G18 | 全量审计/objective 升级/边界复核 | objective 254→539 检查（G 类/API、G13/G16/G17 门禁、G 轮次、矩阵 13 validation/8 gates/17 limits、docs/KB/AGENTS、审计短语）；G18 边界 4 条；矩阵/覆盖复核；本审计刷新 |
| G19 | 全门禁回归 | smoke 68,077/0；payload 710/0（ASan 710/0）；generic 925/0（ASan 925/0）；payload fuzz 95,520/0（ASan 15,234/0）；fuzz 21,810/5,876；bench 219/0（2490ms）；hardening 11/0；demo 88/189；example 28/0；CLI 303/0；全部 repo/静态门禁通过；无源码修改 |
| G20 | 最终收尾 | objective 539→545（G1–G20 done/日志、审计 G19/G20 与收尾措辞）；最终文档/PROGRESS 同步；推送与 `origin/master` 校验；目标关闭 |

提交（G1–G20，均已推送）：`af5ccfb2`（G1）、`158df732`（G2）、`0295ed13`（G3）、`3a1053b2`（G4）、`45ea5726`（G5）、
`38dcffc1`（G6）、`418e83ae`（G7）、`f11d8148`（G8）、`de7c990c`（G9）、`bb02a326`（G10）、`6389737a`（G11）、
`2f3895f3`（G12）、`76e927a9`（G13）、`f3784213`（G14）、`0bd2f377`（G15）、`f4ac6a06`（G16）、`edf1054b`（G17）、`d5f7ddab`（G18）、`28039778`（G19）、G20 提交见 `git log -1`。

## 5.1 G18 全量审计：objective 升级、矩阵/覆盖复核与边界复核

- **objective_check 升级**（`tree_objective=ok checks=539 rounds=20 errors=0`，旧 254 → 539）：
  1) G1–G18 类/API 符号检查：`tree_payload`/`tree_payload_registry`/`tree_payload_codec`/
     `Ctree_generic`/`Ctree_visitor`/`Ctree_map`/`Ctree_payload_map` 及 `udata_type_count`、
     `make_owned_object`、`walk_objects`、`visit_object`、`map_values`、`prune_clone`、`zip_values`、
     `canonical_hash`、`rooted_isomorphic`、`max_path_sum`、`lower_bound`、`range_count` 等；
  2) G13/G16/G17 资产与脚本（`payload_fuzz_main/check`、`examples_check`、`generic_payload_demo.cpp`、
     `07` 文档）；3) PROGRESS G1–G18 行 done + G1–G18 日志；4) 矩阵计数（27,030 行、29 组件、
     36 算法、40 generic 方法、payload 710、generic 925、payload fuzz 95,520/15,234、example 28/27、
     bench 219、hardening 11、demo 88/189）、组件文件存在、13 validation 条目（12 自动门禁 + ASan）、8 gates 分组、17 limits；
  5) docs/KB/README/AGENTS 的 G 门禁/示例/命令数/API 短语；6) 审计报告 G1–G18 关键词与边界复核标记。
- **矩阵/覆盖复核**：snapshot 2026-12-30、`generic_round=18`；61 文件/27,030 行（29 cpp + 30 h + 1 i）；
  29 组件唯一且文件全部存在；CLI 33 actions/35 words；`Ctree_generic` 40 唯一方法名；`Ctree_algo` 36；
  12 个 validation 条目与 9 个 gates 全部核对；`tree_matrix.py --check` docs=ok、VS 7643/7486。
- **边界复核**（`07-generic-payload.md` §5 / 矩阵 `limits` 17 条）：新增/复核 5 类：
  1) owned Object 共享所有权与 payload 引用计数非线程安全；
  2) `Ctree_map` Key/Value 可拷贝 + Compare 严格弱序，`Ctree_payload_map` comparator/ctx 生命周期；
  3) payload codec 上限（tag 128/custom 64/text 1 MiB/Udata len 1e6）与 v2 上限（1e6 节点/label 1 MiB）；
  4) `walk_objects` 回调不得改拓扑、`walk_enter_leave` forest index=0、确定性 fuzz/示例仅在 Linux g++ 实测；
  5) 运行时负载不可 codec/DB v2、owned custom clone 失败降级 none、无异常契约（OOM 仍可抛 bad_alloc）。
- 审计结论：旧 20 轮基线 + G1–G18 目标全部有实现/验证/文档/矩阵证据；G19 全回归与 G20 收尾待执行。

## 5.2 G19 全回归（2026-12-30，最终门禁证据）

| 门禁 | 结果 |
| --- | --- |
| `smoke.py` | `build ok (31 sources)`；`TREE_ALGO pass=68077 fail=0`；`real_headers=ok files=29`；PASS |
| `payload_check.py` | `TREE_PAYLOAD pass=710 fail=0`；`--asan` 710/0；PASS |
| `generic_check.py` | `TREE_GENERIC pass=925 fail=0`；`--asan` 925/0；PASS |
| `payload_fuzz_check.py` | 普通 `TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250` + determinism ok；`--asan` `pass=15234 fail=0 seeds=3 steps=80` |
| `fuzz.py`（完整） | normal `pass=28260 fail=0 seeds=10 steps=120`；determinism ok；ASan `pass=7644 fail=0 seeds=4 steps=80`；长跑 58,730/14,208；PASS |
| `bench.py` | `TREE_BENCH pass=219 fail=0 n=50000 total_ms=2489.878`（G19 standalone；新五组约 289ms） |
| `hardening_check.py` | `hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok` |
| `demo_check.py` | `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0` |
| `examples_check.py` | `examples: 27 required steps ok`；`determinism ok`；`TREE_EXAMPLE pass=28 fail=0`；PASS |
| `actions_check.py` | `actions_check=ok actions=33 words=35 errors=0` |
| `cli_smoke.py` | `TREE_CLI pass=393 fail=0`；PASS |
| `tree_matrix.py --check` | `files=29 components=29 algo=36 cli=33/35 docs=ok vs=7643/7486 errors=0` |
| `objective_check.py` | `tree_objective=ok checks=539 rounds=20 errors=0` |
| `vs_project_sync.py --check` | `vs_project_sync=ok projects=3` |
| `codebase_survey.py --check` | `codebase-map=ok packages=103 files=7393 actions=456` |
| `portability64_audit.py --check` | `errors=0 warnings=1 status=pass`（既有 uri warning） |
| `check_hygiene.py` | `scanned=9097 errors=0 warnings=0` |
| `robustness_check.py`（O1） | `TREE_ROBUSTNESS pass=692 fail=0`；ASan/UBSan/LSan 692/0；`cppcheck` 全 `src/tree` 0 findings |

G19 未发现需修改源码/测试/文档的缺陷；全部为既有 G1–G18 状态复跑通过，回归期间无新增改动（仅本文档与
PROGRESS/矩阵回归记录更新）。G20 收尾将确认 `origin/master`、工作树、hygiene、PROGRESS 状态并关闭目标。

## 5.3 G20 最终收尾与远端确认（2026-12-30）

- **PROGRESS**：旧 20 轮 + G1–G20 全部 `done`，每轮日志齐备；G20 记录最终状态、证据、提交与推送。
- **O20 收尾（2026-12-30）**：O1–O20 全部完成并推送，最终全门禁沿用 O19 结果（smoke 68,077/0、robustness 692/0
  normal/ASan/debug、fuzz 28,260/7,644、bench 219/0 2314.739ms、hardening 29/0 + win_branch=ok、cppcheck 0）；
  远端 `origin/master == HEAD` 已校验，工作树干净；持久目标关闭。详见 08 §22。
- **O19 全门禁（2026-12-30）**：smoke 68,077/0、actions 33/35、CLI 393/0、robustness 692/0（ASan/debug 692/0）、
  payload 710/0（ASan）、generic 925/0（ASan）、payload fuzz 95,520/15,234、fuzz 28,260/7,644、bench 219/0
  （n=50k total 2314.739ms）、demo 88/189、examples 28/0、hardening 29/0 + win_branch=ok、cppcheck 0；
  无新缺陷，修正 matrix smoke 历史结果（files=29/31 sources）。
- **objective**：`tree_objective=ok checks=704 rounds=20 errors=0`（G1–G20 done/日志、O1–O20 done/日志与矩阵/限制/覆盖复核、审计 G19/G20/收尾措辞、
  类/API/矩阵/门禁/文档/边界联动；较 G18 的 539 增加 6 项）。
- **最终门禁**：沿用 G19 全回归（§5.2）全部通过，G20 仅文档/PROGRESS/矩阵/objective 变更；最终复跑
  `tree_matrix.py --check`、`objective_check.py`、`check_hygiene.py`、`vs_project_sync.py --check`、
  `codebase_survey.py --check`、`portability64_audit.py --check` 均为绿。
- **提交/推送**：G1–G20 每轮一条英文单行提交；G19 提交 `28039778`；G20 提交见 `git log -1`。推送按
  “最多重试 3 次”规则执行，最终确认 `git status -sb` 无 ahead/behind、`origin/master` 与本地 `HEAD` 一致、
  工作树干净（若网络失败则保留本地并在最终响应明确报告，不伪称成功）。
- **目标关闭**：用户 20 轮目标（旧基础库 + 通用负载 G1–G20）均有实现、测试（differential/fuzz/ASan）、
  文档/KB/矩阵、门禁、提交与推送证据；无未解决实现缺陷；已知边界见 §6 与 07 §5。满足完成条件后关闭目标。

## 6. 已知边界与不宣称项

- 完整列表见 `07-generic-payload.md` §5：custom compare/equal/hash/to_text 一致性由调用方保证；Udata 指针数组
  `len` 契约；指针/对象/wstring/指针数组不可 codec；owned Object 共享身份不深克隆；map 迭代器拷贝/移动后失效；
  `walk_enter_leave` forest 根 index 仍为 0；insert_or_assign 返回值语义等。
- 旧 `Ctree_algo` 读旧 `value` 字段，不自动读取 payload（需 `Ctree_generic` 或显式 traits/投影）；泛化算法在
  畸形树（环/共享/null 子）上更严格（返回 false/拒绝而非循环）。
- CLI 未在完整 `Ciwant` 主程序注册；Windows/MSVC 未实编（文件分支仅语法桩）；无 32 位 libstdc++（`m32=skipped`，
  由 `portability64_audit.py` 源码级保证）；benchmark 不承诺绝对性能，只验证正确性+规模行为。
- 旧 20 轮独立 agent 压力测试位于 `/tmp` 未入库，数字作为历史证据记录在 `04` 文档；G13 fuzz 与 G16 示例均已入库。

## 7. 复跑顺序（G16 当前）

```bash
python3 ai/tree-class/validation/smoke.py
python3 ai/tree-class/validation/actions_check.py
python3 ai/tree-class/validation/cli_smoke.py
python3 ai/tree-class/validation/payload_check.py
python3 ai/tree-class/validation/generic_check.py
python3 ai/tree-class/validation/payload_fuzz_check.py
python3 ai/tree-class/validation/examples_check.py
python3 ai/tree-class/validation/bench.py
python3 ai/tree-class/validation/hardening_check.py
python3 ai/tree-class/validation/demo_check.py
python3 ai/tree-class/tools/tree_matrix.py --check
python3 ai/tree-class/tools/objective_check.py
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/portability64_audit.py --check
python3 ai/tools/check_hygiene.py
```

G18 审计将把 `payload_fuzz`/`examples` 纳入 `objective_check.py` 的强制项并刷新最终数字；G20 收尾确认
`origin/master`、工作树、hygiene 与 PROGRESS 状态。
