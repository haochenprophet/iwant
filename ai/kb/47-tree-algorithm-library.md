# 47 Tree 通用数据结构与底层算法库

> 快照：2026-12-30（G17）；旧 20 轮基线 commit `f04597da`，通用负载扩展 G1–G16 已落地（G20 收尾）。
> 技术文档：[doc/tree/01-tree-algorithm-library.md](../../doc/tree/01-tree-algorithm-library.md)；
> 验证：[ai/tree-class/validation](../../ai/tree-class/validation)；
> 复跑：`python3 ai/tree-class/validation/smoke.py` → `TREE_ALGO pass=68077 fail=0`、`real_headers=ok files=29`、`TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490`、`hardening_check=ok files=29`。

## 1. 一句话结论

`src/tree` 现在是一个可独立使用的**通用有序树/森林容器 + 树算法库**：`Ctree`/`tree_node` 提供节点、父子/所有权、迭代遍历与深拷贝；`Ctree_algo` 提供 36 个通用算法；另有 BST、AVL、红黑树、B 树、B+ 树、Treap、Splay、二叉堆、Trie、线段树、Fenwick、并查集 12 个专用结构，以及 `Ctree_lca` 二分提升索引、`Ctree_hld` 重链剖分、`Ctree_lct` Link-Cut Tree、`Ctree_codec` 树序列化、`Ctree_db` 通用持久化树存储、`Ctree_map`/`Ctree_payload_map` 泛化有序映射、`Ctree_rmq` Euler RMQ LCA、`Ctree_iso` 树同构/哈希、`Ctree_centroid` 点分治、`Ctree_leftist` 左偏堆、`Ctree_skew` 斜堆；`Ctree` 同时是包命令对象（`tree_action.h/.i`，33 actions / 35 words，`--file` 自动持久化；`lca`/`distance`/`path-stats`/`demo` 扩展动作；详见 `doc/tree/02-tree-cli.md`）。旧 `Ctree`/`tree_node`/`Ctree_func` 符号兼容；`Ctree_db` 旧桩已替换为真实实现。

## 2. 文件与规模（2026-12-30 快照）

| 文件 | 内容 |
| --- | --- |
| `src/tree/tree_node.h/.cpp` | 节点 `parent/sub_node/value/label/type/property/data`；防环挂接/重挂/摘除；迭代 `traversal` 返回真实计数 |
| `src/tree/tree.h/.cpp` | `Ctree` 森林：旧 `list/add/+=/traversal` 非拥有兼容；`new_node/new_root/new_child` + `owned_nodes`；`remove_root/remove_node/clear`；深拷贝；`preorder/postorder/level_order`；`size/height/contains` |
| `src/tree/tree_algo.h/.cpp` | `Ctree_algo` 36 个静态算法 |
| `src/tree/tree_bst.h/.cpp` | `Ctree_bst`：唯一 `long long` 键，`size` 子树计数，迭代增删查/kth/rank/floor/ceil/pred/succ/validate，深拷贝 |
| `src/tree/tree_avl.h/.cpp` | `Ctree_avl`：`height/size` 维护、四类旋转与删除重平衡、validate、深拷贝 |
| `src/tree/tree_rb.h/.cpp` | `Ctree_rb`：红黑树（唯一键、parent/color/size、迭代插入删除与五条性质修复、`black_height`/`validate`、深拷贝）；空树 root=nullptr |
| `src/tree/tree_btree.h/.cpp` | `Ctree_btree`：B 树（最小度数 t 默认 3；分裂/借位/合并/根收缩；`kth/rank/range`；`validate`；深拷贝） |
| `src/tree/tree_bplus.h/.cpp` | `Ctree_bplus`：B+ 树（键在叶子；内部为右子树最小键分隔符；叶 next/prev 链表；range/inorder 叶链扫描；kth/rank；validate；深拷贝） |
| `src/tree/tree_treap.h/.cpp` | `Ctree_treap`：Treap（确定性 PRNG 优先级、min-heap+BST、静态 `split/merge`、order stats、validate、深拷贝） |
| `src/tree/tree_splay.h/.cpp` | `Ctree_splay`：Splay（parent 指针、迭代 zig/zig-zig/zig-zag、访问即 splay、join 删除、order stats、validate、深拷贝） |
| `src/tree/tree_lca.h/.cpp` | `Ctree_lca`：二分提升 LCA 索引（迭代构建、O(n log n) 预处理、O(log n) lca/distance/kth_ancestor/node_at_depth/path_kth/on_path、环/共享拒绝、不拥有节点） |
| `src/tree/tree_hld.h/.cpp` | `Ctree_hld`：重链剖分 + 内部懒标记线段树（路径 sum/min/max/add、点/子树操作、lca/kth/path_nodes/on_path；heavy-first 位置序；不拥有节点） |
| `src/tree/tree_lct.h/.cpp` | `Ctree_lct`：Link-Cut Tree 动态森林（link/cut/connected/find_root/make_root/lca、路径 sum/min/max/add/nodes、point set/add/value_at；下标池、迭代 splay/access、惰性注册；路径查询/失败 cut 恢复根；默认拷贝独立） |
| `src/tree/tree_codec.h/.cpp` | `Ctree_codec`：`tree-codec/1` 树/森林序列化（roots + 先序 child_count + hex 标签；迭代 encode/decode；严格校验/上限/错误信息；decode 归 Ctree 所有） |
| `src/tree/tree_payload.h/.cpp` | 通用节点负载 `tree_payload`：原生标量/字符串/字节串/Udata 32 类型/借用 `void*` 与 `Object*`/自定义 ops；规范全序+一致哈希+format/type_tag；owned custom clone/destroy；G12 `Object*` 共享所有权（`make_owned_object`/`make_object(obj,owned)`、shared_ptr 控制块末次虚删除、借用不删除）；`tree_payload_codec`（tag+text、custom registry、运行时拒绝）；G12 Udata conformance 助手；详见 `doc/tree/07-generic-payload.md` |
| `src/tree/tree_generic.h/.cpp` | `Ctree_generic` 泛化算法（40 唯一方法）：遍历 pre/in/post/level（skip/stop/环/共享）、enter/leave、visitor、`walk_objects`+`visit_object`、traits、find_if/count_if/any/all、find_value、sum/min/max weights、transform_payloads、filter_clone、equal/谓词/精确同构/哈希、路径 fold/聚合/加权 DP、map_values/prune_clone/zip_values/compare/canonical_hash；G5 HLD/LCT 权重投影；G14 形状/图 `unordered_set` 优化；详见 07 文档 |
| `src/tree/tree_map.h/.cpp` | `Ctree_map<Key,Value,Compare>`（header-only AVL 有序映射：唯一键/parent/height/size、insert/insert_or_assign/erase/find/get/[]/min/max/floor/ceil/predecessor/successor/kth/rank/inorder/validate/copy/move/swap；G10 双向 `iterator/const_iterator`、begin/end/lower_bound/upper_bound/equal_range/find_it/range/range_count/erase(iterator/range)）+ `Ctree_payload_map`（payload 键值、默认规范序/自定义 cmp+ctx、Udata/void*/Object/custom 键、get_value/find_value、同套迭代器/范围、copy/move/validate） |
| `src/tree/tree_db.h/.cpp` | `Ctree_db`：通用持久化树存储（自动 id、父子/根/兄弟顺序、value/label/type/property、标签/值索引、增删改移、path/depth/subtree/is_ancestor；`tree-db/1` 严格序列化；原子 deserialize/load_file；临时文件+fsync+rename 保存；validate） |
| `src/tree/tree_rmq.h/.cpp` | `Ctree_rmq`：Euler 游程 + 稀疏表 RMQ（O(n log n) 构建、O(1) RMQ、迭代、拒绝环/共享/空子、100k 深链） |
| `src/tree/tree_iso.h/.cpp` | `Ctree_iso`：AHU 精确有根/无根同构 + 64-bit 结构哈希；flags 选 value/label/type+property；只走 sub_node；1/2 中心重根 |
| `src/tree/tree_centroid.h/.cpp` | `Ctree_centroid`：点分治/质心分解、`mark`/`nearest_marked` O(log n)、`validate` 全量、深链 100k |
| `src/tree/tree_action.h/.i`、`tree.cpp` | CLI 命令面：`Ctree::deal_cmd/do_action/set_action_parameter`；33 actions/35 words；`--file` 载入/自动保存、`--recursive`、`get/set/clear/find-payload`、`export/import`、`to-codec/from-codec` 自动 v1/v2、内置 `custom.point` registry、`lca/distance/path-stats/demo`；独立 `cli_main.cpp` 验证 |
| `src/tree/tree_heap.h/.cpp` | `Ctree_heap`：min/max 二叉堆，`push/pop/top/build/validate/heap_sort` |
| `src/tree/tree_leftist.h/.cpp` | `Ctree_leftist`：左偏堆（dist/size；破坏性 merge；迭代合并/清理/拷贝/校验；O(log n) 最坏；允许重复） |
| `src/tree/tree_skew.h/.cpp` | `Ctree_skew`：斜堆（merge 无条件换子；摊还 O(log n)；迭代全操作；深链安全；允许重复） |
| `src/tree/tree_trie.h/.cpp` | `Ctree_trie`：字节前缀树，空串/空 prefix、剪枝、字典序 collect、长词迭代安全、深拷贝 |
| `src/tree/tree_segment.h/.cpp` | `Ctree_segment`：sum/min/max + point/range add 懒标记，const carry 查询 |
| `src/tree/tree_fenwick.h/.cpp` | `Ctree_fenwick`：前缀/区间和、非负数据 `lower_bound` |
| `src/tree/tree_union_find.h/.cpp` | `Ctree_union_find`：迭代路径压缩 + 按 rank |
| `src/tree/tree_func.*` | 旧 visitor（未改） |

合计 `src/tree` **29 `.cpp` + 30 `.h` + 1 `.i` = 27,030 行**；`#include "tree/tree.h"` 为伞形入口。

## 3. `Ctree_algo` 方法速查（36 个）

- 遍历：`preorder`、`postorder`、`level_order`、`inorder`（二叉）+ `preorder_recursive`、`postorder_recursive`、`inorder_recursive`（均先清空 out）
- 度量：`size`、`height`（叶=1，空=0）、`leaves`、`degree`、`depth`（根=0）、`max_width`、`sum_depths`
- 路径：`lca`、`distance`（跨树=-1）、`path_between`、`ancestors`（严格祖先近→远）、`is_ancestor`（严格）、`subtree_size`
- 直径/中心：`diameter`（边数，可选路径）、`centers`（1/2 个）、`center`、`centroid`
- 树 DP：`max_path_sum`（节点值和；空=0；可为负）、`tree_max_independent_set`（允许空集，>=0）
- 二叉树：`is_balanced`、`is_full`、`is_complete`、`is_perfect`、`is_bst`（严格唯一）、`is_symmetric`、`mirror`（任意 n 叉逆序子节点）
- 其他：`find`、`equal`（value/label/type/property+形状）、`has_cycle`（重复/断链/根父链回入）

边界：空树度量 0，空树 `is_*` 为 true；二叉辅助遇 >2 子节点 false；除递归遍历外均迭代；算法假设合法树（环检测用 `has_cycle`）。

## 4. 关键语义与坑

- **所有权**：`add`/`+=` 为旧非拥有契约（栈节点安全）；`new_*` 分配节点归 `owned_nodes`，`remove/clear/~Ctree` 只删除 owned；外部节点只摘除。不要把 `owned_nodes` 里的节点跨 `Ctree` 共享。
- **`tree_node::detach()` 返回 void**；`remove_sub_node` 返回 bool；`add_sub_node` 返回 bool 并自动从旧父重挂。
- **key/value 类型**：通用节点与 BST/AVL/堆/线段树/Fenwick 均用 `long long`（避免 32 位 `long` 可移植性问题）。
- **BST/AVL 唯一键**；`floor/ceil/pred/succ/kth` 失败不改 out；`rank(key)` 是严格小于 key 的个数；`kth` 0-based；`inorder/level_order` 覆盖 out。
- **Trie**：`starts_with("")` 恒 true（含空 trie）；`insert` 新词 true、重复 false；`erase` 剪掉 `pass==0` 分支；`node_count` 含 root；`collect` 追加到 out（不覆盖）。
- **线段树**：非法下标/区间返回 false 且不改 out；`const` 查询不修改 lazy；`long long` 溢出按补码回绕；`n` 为 `int`，超大输入防御性清空。
- **Fenwick**：`lower_bound` 要求非负值且总和不溢出；`target<=0` 或 `target>总和` 返回 -1。
- **并查集**：非法下标 false/-1；`init(n<0)` false 保留原状态；构造负 n 为空集。
- **深拷贝**：`Ctree`、`Ctree_bst`、`Ctree_avl`、`Ctree_trie` 已实现深拷贝；其余只含 vector 的类默认拷贝安全。
- **Ctree_func**：真实头文件下 `runme(void*)` 会隐藏 `Object::runme(void*,void*)`，真实头检查需 `-Wno-overloaded-virtual`；旧 API 保持不动。

## 5. 验证

```bash
python3 ai/tree-class/validation/smoke.py
# tree validation: build ok (31 sources)
# TREE_ALGO pass=68077 fail=0
# real_headers=ok files=29
# tree validation: PASS
python3 ai/tree-class/validation/actions_check.py   # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py       # TREE_CLI pass=393 fail=0
python3 ai/tree-class/validation/fuzz.py            # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0
python3 ai/tree-class/validation/bench.py           # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490
python3 ai/tree-class/validation/hardening_check.py # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python3 ai/tree-class/validation/demo_check.py      # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
python3 ai/tree-class/validation/payload_check.py   # TREE_PAYLOAD pass=710 fail=0
python3 ai/tree-class/validation/generic_check.py   # TREE_GENERIC pass=925 fail=0
python3 ai/tree-class/validation/payload_fuzz_check.py # TREE_PAYLOAD_FUZZ pass=95520 fail=0; asan 15234/0
python3 ai/tree-class/validation/examples_check.py   # TREE_EXAMPLE pass=28 fail=0 (deterministic; examples/generic_payload_demo.cpp)
python3 ai/tree-class/validation/robustness_check.py  # TREE_ROBUSTNESS pass=692 fail=0 (O1; + --asan/--debug)
```

- 断言覆盖：旧 API/栈节点；所有权/深拷贝/森林；`Ctree_algo` 36 方法（空/单/负值/损坏）；5,001 节点深链；BST/AVL 随机对照 `std::set` + 有序退化；堆随机；Trie 空串/剪枝/8,000 字长词；线段树懒标记随机对照；Fenwick；并查集；BST/AVL/RB/B-tree/B+ tree/Trie 深拷贝；RB 262,342 checks；B-tree 850,612 checks；B+ tree 8,100,546 checks；Treap 339,736 checks；Splay 4,837,979 checks；`Ctree_lca` 781,893 checks（300 节点全对/25,000 随机对差分、100,000 深链、环/共享拒绝、ASan）；`Ctree_hld` 3,607,921 checks；`Ctree_lct` 3,144 checks + 随机动态森林差分；`Ctree_codec` 8,662 checks（1,000 随机树/39,362 节点、93 损坏 + 4,000 fuzz、50,000 深链、10k 宽星、2,000 根、1 MiB 标签、ASan）；`Ctree_rmq` 513 checks（92,194 对、100k 深链、20k 星）；`Ctree_iso` 12,620 checks（400 对暴力 oracle、200 随机变体、50k 深链、20k 星；中心辅助 848,239 检查）；`Ctree_centroid` 3,257,830 checks；`Ctree_leftist` 164,240 黑盒 + 45,542 白盒；`Ctree_skew` 17,521 checks（200k 深链小栈、20k 升降序、随机模型、ASan）。
- 验证现状（G16）：ASan+UBSan+LSan 全 harness `pass=68077 fail=0`；`fuzz.py`（12 组）普通 28,260 / ASan 7,644（长跑 58,730/14,208）；payload 专项 fuzz 普通 95,520 / ASan 15,234（确定性）；`payload_check.py` 710；`generic_check.py` 925（含 ASan）；`examples_check.py` `TREE_EXAMPLE pass=28 fail=0`（可运行示例）；`bench.py` 219 检查（n=50k 约 2.5–2.7s（G19 实测 2490ms）；n=100k≈4.5s、n=200k≈10s）；`hardening_check.py` 全部 29 个 cpp 严格告警零告警（含 `tree_map`/LCT/B/B+）+ Windows 分支语法检查；`cli_smoke.py` 393；`demo_check.py` 88 命令 golden；详见 `doc/tree/04-validation-and-fuzz.md`、`doc/tree/06-audit-report.md`、`doc/tree/07-generic-payload.md`。
- 建树性能（Round 16）：`add_sub_node` 叶子跳过祖先链、`new_root`/拷贝直接追加、`add_root` 空表快路径；`new_child` 深链/星形不再 O(n²)（20 万链 build ≈ 103 ms、星形 ≈ 83 ms；实际 O(n log n) 来自 `owned_nodes` set）。外部 `add_root` 仍 O(roots) 重复扫描；直接篡改 `sub_node` 且不维护 `parent` 属调用方破坏不变量。
- 严格告警（O17）：全部 29 个 `src/tree/*.cpp` 在 `-Wpedantic -Wconversion -Wsign-conversion -Wshadow` 下零告警（LCT 池索引显式 size_t、B/B+ 迭代器 ptrdiff_t offset、Node 构造参数不再 shadow）；`hardening_check.py` 同时做 WINDOWS_OS=1 分支 stub 语法检查（win_branch=ok）；`-m32` 因无 32 位 libstdc++ 头文件跳过，32 位以 `portability64_audit.py` 源码审计为准。
- 未做：MSVC/Windows 实编；完整 Object 全宇宙链接；`Ctree_db` Windows 文件分支实跑；各 `*_TEST` main 的真实环境编译；CLI 在完整 `Ciwant` 主程序中的注册。基准已覆盖旧结构 + G14 payload/map/generic/codec v2 五组。

## 6. 边界与后续

- 本轮仅底层通用数据结构/算法；**未恢复**前次回退的 code tree、多语言 profile、knowledge tree、4D/Object 世界、技能与知识库；`doc/tree` 图片保持原样。
- 未实现：与 `src/algorithm/graph` 的树图互操作、可撤销标记/点分治计数、可删除任意键的可合并堆（红黑树、B 树、B+ 树、Treap、Splay、二分提升 LCA、HLD、Link-Cut Tree、序列化、`Ctree_db`、命令对象/动作表与 demo、Euler RMQ、同构/哈希、点分治、左偏堆/斜堆已于 2026-12-27 Round 1–14 完成）；详见 `doc/tree/03-tree-advanced-algorithms.md`。
- 扩展：新结构按 `src/tree/tree_*.h/.cpp` 与 `Ctree_* : Object` 风格添加；`Ctree_algo` 保持静态纯函数；改后跑 `smoke.py`、`vs_project_sync.py`、`portability64_audit.py`。
