# 05 Tree 能力覆盖矩阵

> 自动生成：`python3 ai/tree-class/tools/tree_matrix.py --write-doc`（数据源 `ai/tree-class/tree_matrix.json`，快照 2026-12-30）。
> 手工修改请改 JSON；`--check` 会校验本文件与源码、文档、VS 工程、codebase-map 计数一致。总览见 01–07，KB 47。

## 1. 规模与计数

| 项 | 值 |
| --- | ---: |
| `src/tree` 文件 | 29 `.cpp` + 30 `.h` + 1 `.i` |
| `src/tree` 行数 | 27,030 |
| 组件数 | 29 |
| `Ctree_algo` 方法 | 36 |
| `Ctree_generic` 方法（唯一名） | 40 |
| CLI actions / words / HELP | 33 / 35 / 33 |
| 团队 harness 断言 | 68,077 |
| 真实头检查 | 29 个 cpp（build 31 sources） |
| CLI 黑盒检查 | 393 |
| Fuzz（普通 / ASan） | 28260 / 7644 |
| Bench（检查 / n / 总耗时） | 219 / 50000 / 2350-2950 (typical 2490; load-dependent; new payload benches ~0.29s) ms |
| 严格告警加固文件 | 29 |
| VS 主工程 items / src | 7667 / 7510（ClCompile 3683 / ClInclude 3881 / None 98） |
| codebase-map | 103 packages / 7412 files / 274619 lines / 2846 class_decls / 468 action_rows / 260 docs |

## 2. 组件覆盖（29 个组件，覆盖全部 `src/tree` 文件）

| 组件 | 类别 | 文件 | 类 | 说明 | 文档 |
| --- | --- | --- | --- | --- | --- |
| `Ctree` | container + command object | `tree.h`, `tree.cpp`, `tree_action.h`, `tree_action.i`, `Makefile` | `Ctree` | 通用有序树/森林容器（所有权/深拷贝/迭代遍历）+ tree 包命令对象（deal_cmd/do_action，33 actions/35 words）；G2 新增 payload 版 new_node/new_root/new_child 与 clone 深拷贝；G8 CLI payload 命令 get/set/clear/find-payload、内置 point 自定义负载、dump/export/import/to-codec/from-codec 自动 v2 与 registry | 01, 02 |
| `tree_node` | node | `tree_node.h`, `tree_node.cpp` | `tree_node` | 有序多叉节点：parent/sub_node/value/label/type/property/data；防环挂接/摘除/重挂；迭代 traversal；G2 起带值语义 `tree_payload payload`（Udata/void*/Object*/custom/原生负载），set/get/clear、深拷贝与释放 | 01 |
| `Ctree_algo` | static algorithms | `tree_algo.h`, `tree_algo.cpp` | `Ctree_algo` | 36 个静态通用树算法（遍历/度量/LCA/路径/直径/中心/质心/树 DP/二叉树判定/环检测） | 01 |
| `Ctree_func` | legacy visitor | `tree_func.h`, `tree_func.cpp` | `Ctree_func` | 旧 visitor 兼容保留 | 01 |
| `Ctree_bst` | ordered tree (unbalanced) | `tree_bst.h`, `tree_bst.cpp` | `Ctree_bst` | 唯一键 BST；迭代插入/删除/查询/order stats；不自动平衡 | 01 |
| `Ctree_avl` | ordered tree (balanced) | `tree_avl.h`, `tree_avl.cpp` | `Ctree_avl` | AVL：height/size、四类旋转、删除重平衡；O(log n) | 01 |
| `Ctree_rb` | ordered tree (balanced) | `tree_rb.h`, `tree_rb.cpp` | `Ctree_rb` | 红黑树：五条性质修复、black_height、迭代校验；O(log n) 最坏 | 01 |
| `Ctree_btree` | ordered tree (B-tree) | `tree_btree.h`, `tree_btree.cpp` | `Ctree_btree` | B 树：可配置最小度数、分裂/借位/合并/根收缩；range/kth/rank | 01 |
| `Ctree_bplus` | ordered tree (B+ tree) | `tree_bplus.h`, `tree_bplus.cpp` | `Ctree_bplus` | B+ 树：键只在叶、叶链 next/prev、range/inorder 顺序扫描 | 01 |
| `Ctree_treap` | ordered tree (randomized) | `tree_treap.h`, `tree_treap.cpp` | `Ctree_treap` | Treap：确定性 PRNG、split/merge、期望 O(log n) | 01 |
| `Ctree_splay` | ordered tree (self-adjusting) | `tree_splay.h`, `tree_splay.cpp` | `Ctree_splay` | Splay：parent 指针、迭代 zig/zig-zig/zig-zag、访问即 splay、join 删除 | 01 |
| `Ctree_lca` | tree index (LCA) | `tree_lca.h`, `tree_lca.cpp` | `Ctree_lca` | 二分提升 LCA：O(n log n) 建、O(log n) lca/distance/kth_ancestor/path_kth/on_path | 01 |
| `Ctree_rmq` | tree index (LCA/RMQ) | `tree_rmq.h`, `tree_rmq.cpp` | `Ctree_rmq` | Euler 游程 + 稀疏表 RMQ；O(1) RMQ、分查 O(log n) | 03 |
| `Ctree_hld` | tree index (HLD) | `tree_hld.h`, `tree_hld.cpp` | `Ctree_hld` | 重链剖分 + 内部懒标记段树；路径聚合/加、点/子树操作；G5 `build(root, weight_fn, ctx)` payload 权重投影重载（默认仍读 node->value） | 01 |
| `Ctree_lct` | dynamic tree (LCT) | `tree_lct.h`, `tree_lct.cpp` | `Ctree_lct` | Link-Cut Tree 动态森林：link/cut/connected/find_root/make_root/lca、路径聚合/加/nodes；G5 `set_weight_provider(fn,ctx)` 懒登记权重投影（clear 保留、拷贝保留、仅影响之后登记节点） | 01 |
| `Ctree_iso` | tree isomorphism/hash | `tree_iso.h`, `tree_iso.cpp` | `Ctree_iso` | AHU 精确有根/无根同构 + 64-bit 结构哈希（metadata flags） | 03 |
| `Ctree_centroid` | centroid decomposition | `tree_centroid.h`, `tree_centroid.cpp` | `Ctree_centroid` | 点分治 + 质心树 + 动态最近标记（mark/nearest_marked O(log n)）+ 全量 validate | 03 |
| `Ctree_codec` | serialization | `tree_codec.h`, `tree_codec.cpp` | `Ctree_codec` | tree-codec/1 文本序列化：先序 child_count + hex 标签；严格校验/上限/错误；G6 增 `tree-codec/2` payload 列（`encode_v2`/`decode_v2`/`decode_auto`，v1 字节兼容并保持 v1-only） | 01 |
| `Ctree_db` | persistent store | `tree_db.h`, `tree_db.cpp` | `Ctree_db` | 通用持久化树存储：自动 id、索引、增删改移、tree-db/1、原子 load/save；G7 payload 持久化（节点/记录含 tree_payload；`tree-db/2` + `serialize_v2/deserialize_v2/deserialize_auto`；v1 serialize 拒绝含 payload 存储；save/load 自动 v2/registry） | 01 |
| `Ctree_heap` | heap | `tree_heap.h`, `tree_heap.cpp` | `Ctree_heap` | min/max 二叉堆；push/pop O(log n)、build O(n)、heap_sort | 01 |
| `Ctree_leftist` | meldable heap | `tree_leftist.h`, `tree_leftist.cpp` | `Ctree_leftist` | 左偏堆：dist/size、破坏性 merge；O(log n) 最坏；迭代全操作 | 01 |
| `Ctree_skew` | meldable heap | `tree_skew.h`, `tree_skew.cpp` | `Ctree_skew` | 斜堆：merge 无条件换子；摊还 O(log n)；迭代全操作 | 01 |
| `Ctree_trie` | trie | `tree_trie.h`, `tree_trie.cpp` | `Ctree_trie` | 字节前缀树：空串/空 prefix、剪枝、字典序 collect、长词迭代安全 | 01 |
| `Ctree_segment` | segment tree | `tree_segment.h`, `tree_segment.cpp` | `Ctree_segment` | sum/min/max + point/range add 懒标记；const carry 查询 | 01 |
| `Ctree_fenwick` | Fenwick tree | `tree_fenwick.h`, `tree_fenwick.cpp` | `Ctree_fenwick` | 前缀/区间和、非负数据 lower_bound | 01 |
| `Ctree_union_find` | union-find | `tree_union_find.h`, `tree_union_find.cpp` | `Ctree_union_find` | 迭代路径压缩 + 按 rank 合并 | 01 |
| `tree_payload` | generic payload | `tree_payload.h`, `tree_payload.cpp` | `tree_payload`, `tree_payload_registry` | 通用节点负载：原生标量/字符串/字节串/Udata 桥/借用 void* 与 Object*/自定义 ops（compare/equal/hash/text/clone/destroy）；规范全序与一致哈希、注册表、RAII 深拷贝；G6 增 `tree_payload_codec`（tag+text 编解码：内置/Udata 标量与字符串/缓冲/custom to_text/from_text+registry；拒绝指针/对象/wstring/类型化数组）；G12 增 Udata 32 类型 conformance 助手（`udata_type_count/at/is_numeric/is_typed_pointer/is_codec_serializable`）与 `Object*` 共享所有权（`make_owned_object`/`make_object(obj,owned)`、shared_ptr 控制块、末次拷贝析构虚删除、借用不删除）；G13 增 payload 专项确定性 fuzz（`payload_fuzz_main.cpp`/`payload_fuzz_check.py`）；G14 增 payload/map/codec 基准；G16 增可运行示例 `ai/tree-class/examples/generic_payload_demo.cpp` + `examples_check.py` | 07 |
| `Ctree_generic` | generic algorithms | `tree_generic.h`, `tree_generic.cpp` | `Ctree_generic`, `Ctree_visitor` | 任意负载泛化算法：value_of/weight/compare/equal/hash（traits 覆盖+旧字段回退）；迭代遍历 pre/in/post/level（skip/stop/环/共享节点/20k 深链）；enter/leave、OO visitor、find_if/count_if/any/all、sum/min/max、transform_payloads、filter_clone（深拷贝/过滤/环安全）；G4 增 equal/content_hash/rooted_isomorphic/isomorphic/rooted_iso_hash/iso_hash（任意负载+traits+匹配 flags，AHU 精确同构/中心无根比较）及 is_binary_tree/find_value/is_bst/is_symmetric；G5 增 path_nodes/fold_path/path_sum/path_min/path_max/max_path_sum/tree_max_independent_set（traits 权重投影、迭代 DP、任意路径累加器、wrap 算术）；G11 增 map_values（值变换深克隆）/prune_clone（删除提升/剪枝）/zip_values（同形值合并）/compare（有序字典序比较）/canonical_hash（根/森林无序规范哈希）；G12 增 `walk_objects`（root/Ctree × visitor/回调，仅 object 负载节点分派，skip/stop/invalid 同 walk；`Ctree_visitor::visit_object` 钩子）；G14 形状校验/图构建改用 `unordered_set`（canonical_hash 9.0→5.5ms） | 07 |
| `Ctree_map` | generic ordered map | `tree_map.h`, `tree_map.cpp` | `Ctree_map`, `Ctree_payload_map` | C++11 AVL 泛化有序映射 Ctree_map<K,V,Compare>（唯一键、parent/height/size、insert/insert_or_assign/erase/find/get/[]/min/max/floor/ceil/predecessor/successor/kth/rank/inorder/validate/copy/move/swap；迭代校验/清理、父指针与 O(log n) 平衡）+ 运行时 Ctree_payload_map（tree_payload 键值、默认规范序或自定义 key cmp+ctx、Udata/void*/Object/custom 键、copy/move/validate；G10 增迭代器/范围/order stats）；G10 增双向 `iterator`/`const_iterator`（只读键代理 first/key、可写值 second/value、++/--、--end、iterator→const 转换）、begin/end/cbegin/cend/lower_bound/upper_bound/equal_range/find_it/range/range_count/erase(iterator/const_iterator/range) 与运行时 payload map 同位 API；迭代器稳定（AVL 旋转不搬节点）；G15 纳入 hardening（文件 10→11）并清理 insert 递归未使用 parent 形参 | 01, 07 |

## 3. `Ctree_algo` 方法（36 个）

`preorder`, `postorder`, `level_order`, `inorder`, `preorder_recursive`, `postorder_recursive`, `inorder_recursive`, `size`, `height`, `leaves`, `degree`, `depth`, `max_width`, `sum_depths`, `lca`, `distance`, `path_between`, `ancestors`, `is_ancestor`, `subtree_size`, `diameter`, `center`, `centers`, `centroid`, `max_path_sum`, `tree_max_independent_set`, `is_balanced`, `is_full`, `is_complete`, `is_perfect`, `is_bst`, `is_symmetric`, `mirror`, `find`, `equal`, `has_cycle`

## 3.1 `Ctree_generic` 方法（40 个唯一名，含重载）

`value_of`, `weight_of`, `compare_nodes`, `equal_nodes`, `hash_node`, `walk`, `walk_forest`, `walk_enter_leave`, `walk_objects`, `find_if`, `count_if`, `any`, `all`, `sum_weights`, `min_weight`, `max_weight`, `transform_payloads`, `is_binary_tree`, `find_value`, `equal`, `is_bst`, `is_symmetric`, `content_hash`, `rooted_isomorphic`, `isomorphic`, `rooted_iso_hash`, `iso_hash`, `path_nodes`, `fold_path`, `path_sum`, `path_min`, `path_max`, `max_path_sum`, `tree_max_independent_set`, `map_values`, `prune_clone`, `zip_values`, `compare`, `canonical_hash`, `filter_clone`

## 4. CLI 动作表（33 actions / 35 words）

- actions（`TreeAtcion`）：`help`, `init`, `add_root`, `add_child`, `get`, `get_payload`, `update`, `set_value`, `set_label`, `set_payload`, `clear_payload`, `move`, `remove`, `roots`, `children`, `parent`, `path`, `depth`, `subtree`, `find_label`, `find_value`, `find_payload`, `count`, `validate`, `dump`, `export_`, `import`, `to_codec`, `from_codec`, `lca`, `distance`, `path_stats`, `demo`
- words（`tree_action[]`）：`help`, `-h`, `--help`, `init`, `add-root`, `add-child`, `get`, `get-payload`, `update`, `set-value`, `set-label`, `set-payload`, `clear-payload`, `move`, `remove`, `roots`, `children`, `parent`, `path`, `depth`, `subtree`, `find-label`, `find-value`, `find-payload`, `count`, `validate`, `dump`, `export`, `import`, `to-codec`, `from-codec`, `lca`, `distance`, `path-stats`, `demo`
- 表：`src/tree/tree_action.i`（全零锚点行，`TREE_ACTION_COUNT`）；`demo` 自检 checks=23。
- 说明：33 BITn actions / 35 words + anchor; --file auto load/save, --recursive; payload get/set/clear/find + auto v2 dump/export/codec/import; lca/distance/path-stats/demo

## 5. 验证门禁与结果

| 门禁 | 命令 | 结果 |
| --- | --- | --- |
| smoke.py | `python3 ai/tree-class/validation/smoke.py` | TREE_ALGO pass=68077 fail=0; real_headers=ok files=29; build ok (31 sources) (O19 full gate) |
| actions_check.py | `python3 ai/tree-class/validation/actions_check.py` | actions_check=ok actions=33 words=35 errors=0 |
| cli_smoke.py | `python3 ai/tree-class/validation/cli_smoke.py` | TREE_CLI pass=393 fail=0 (O9 strict args/point + atomic to-codec) |
| fuzz.py | `python3 ai/tree-class/validation/fuzz.py` | TREE_FUZZ normal pass=28260 fail=0 seeds=10 steps=120; asan pass=7644 fail=0 seeds=4 steps=80; determinism ok; long run normal 58730/0 (14x180) + asan 14208/0 (6x100); 12 groups incl map/overflow/core; --seed-base pinned seeds; O19 full gate confirmed |
| bench.py | `python3 ai/tree-class/validation/bench.py` | TREE_BENCH pass=219 fail=0 n=50000 total_ms=2314.739 (O19 full gate; 2350-2950 load-dependent; payload benches ~0.29s); n=100k/200k covered by bench |
| hardening_check.py | `python3 ai/tree-class/validation/hardening_check.py` | hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok (+ all src/tree/*.cpp; O17) |
| ASan/UBSan/LSan | `manual ASan build of harness/fuzz/CLI` | pass=68077 fail=0; fuzz asan 7644; no leaks/UB |
| demo_check.py | `python3 ai/tree-class/validation/demo_check.py` | tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0 (+ payload round-trip) |
| objective_check.py | `python3 ai/tree-class/tools/objective_check.py` | tree_objective=ok checks=704 rounds=20 errors=0 (legacy + G1-G20 + O1-O20 audit; O19/O20 full gates passed) |
| payload_check.py | `python3 ai/tree-class/validation/payload_check.py` | TREE_PAYLOAD pass=710 fail=0 (+ ASan/UBSan 710/0) |
| generic_check.py | `python3 ai/tree-class/validation/generic_check.py` | TREE_GENERIC pass=925 fail=0 (+ ASan/UBSan 925/0) |
| payload_fuzz_check.py | `python3 ai/tree-class/validation/payload_fuzz_check.py` | TREE_PAYLOAD_FUZZ normal pass=95520 fail=0 seeds=6 steps=250 (determinism seeds=2 steps=30 ok); asan pass=15234 fail=0 seeds=3 steps=80; O19 full gate confirmed |
| examples_check.py | `python3 ai/tree-class/validation/examples_check.py` | TREE_EXAMPLE pass=28 fail=0 (27 required steps, deterministic two runs, 31 sources) |
| robustness_check.py | `python3 ai/tree-class/validation/robustness_check.py` | TREE_ROBUSTNESS pass=692 fail=0 (+ ASan/UBSan/LSan 692/0 + _GLIBCXX_DEBUG 692/0; O1 DB temp + O2 numeric/Udata/codec + O3 map + O4 traversal + O5 compare/iso + O6 DP/transforms + O7 codec limits + O8 DB + O9 CLI + O10 Ctree ownership + O11 overflow/stale + O12 ordered-tree copy/degree + O13 DB/codec numeric edges + O14 debug/sanitizer + O16 map corrupt copy/clear); O19 full gate confirmed |

## 6. 独立压力测试（agent，/tmp，未入库）

| 结构/类 | 独立检查量 |
| --- | --- |
| bplus | 8,100,546 checks |
| btree | 850,612 checks |
| centroid | 3,257,830 checks |
| codec | 8,662 checks |
| db | 2,153 + 112 internal checks |
| hld | 3,607,921 checks |
| iso | 12,620 checks (+ centers 848,239) |
| lca | 781,893 checks |
| lct | 3,144 checks + random dynamic forest |
| leftist | 164,240 + 45,542 whitebox checks |
| rb | 262,342 checks |
| rmq | 513 checks (92,194 pairs) |
| skew | 17,521 checks |
| splay | 4,837,979 checks |
| treap | 339,736 checks |

## 7. 已知边界与限制

- CLI 未在完整 Ciwant 主程序注册（独立 cli_main.cpp 调用 Ctree::deal_cmd）
- Windows/MSVC 未实编；O17 增加 stub Win32 头的 WINDOWS_OS=1 分支语法/类型检查（tree.cpp/tree_db.cpp，win_branch=ok），但真实 MSVC/CRT 运行、ANSI MoveFileExA 的非 ASCII/长路径仍未验证；无 32 位 libstdc++ 头文件（-m32 跳过，源码审计由 portability64_audit.py 保证）
- Ctree 外部反复 add_root() 仍 O(roots) 查重；owned_nodes 仍为 std::set（O13 对顺序地址加 end() hint，典型 O(1)，最坏 O(n log n)）
- 直接篡改 sub_node 且不维护 parent 属调用方破坏不变量（add_sub_node 重复检测依赖 parent）
- O17 告警/可移植：全部 29 个 src/tree/*.cpp 在 -Wall -Wextra -Werror -Wpedantic -Wconversion -Wsign-conversion -Wshadow 下零告警（LCT 池索引显式 size_t 转换、B/B+ 迭代器 ptrdiff_t offset、Node 构造参数不再 shadow 成员）；bare long 审计仅允许 tree_db DWORD 与 tree_payload Udata long 标签
- Ctree_db 的 tree-db/1 不存 next_id：载入后按 max_id+1 重建（删除尾部最大 id 后可能复用，无冲突）
- Ctree_db::path 为快照；拓扑变更需 rebuild；不拥有节点
- Ctree_lct/path 查询与失败 cut 恢复代表根；成功 cut 按 a/b 两侧定根；link 根为 b 侧原根
- Ctree_iso 哈希为 64-bit 结构指纹（理论碰撞，精确判定用 isomorphic）；只走 sub_node 可达树
- Ctree_centroid 仅支持标记单调累积 + reset_marks（无单点取消）；centroid_root 为 O(n) 扫描
- O11/O13 回绕契约：Ctree_segment/Ctree_hld/Ctree_lct/Ctree_fenwick 与 legacy Ctree_algo 的 long long 运算按 64-bit 二补码回绕（无 signed-overflow UB、不做饱和）；segment/HLD/LCT 的 min/max 为回绕后精确最值（stale/叶刷新）；Ctree_fenwick::lower_bound 仅对非负值且总和不溢出有定义；DB/codec 十进制越界字段拒绝
- CLI to-codec 与 --file 保存均走同目录独占临时文件+fsync+rename 原子写（O9）；--file 缺失按空库处理、无 --file 仅内存；unreadable/corrupt 文件报错；Ctree_db::path 快照语义见 limit 7
- G18 边界复核：`tree_payload` owned `Object*` 的 shared_ptr 控制块与 payload 拷贝/引用计数不是线程安全的（无原子/锁；多线程共享同一 payload 需外部同步）
- G18 边界复核：`Ctree_map<Key,Value,Compare>` 要求 Key/Value 可拷贝构造/赋值且 Compare 满足严格弱序；`Ctree_payload_map` 的 comparator/ctx 生命周期须覆盖 map 使用期，非线程安全
- G18 边界复核：`tree_payload_codec` 限制 tag≤128、custom tag≤64、text≤1 MiB、Udata len≤1,000,000；codec v2 单树≤1,000,000 节点、label≤1 MiB；超限/缺 to_text 显式失败
- G18 边界复核：`walk_objects` 与 walk 同回调约束（遍历中不得改拓扑）；`walk_enter_leave` forest 根 index 仍为 0；`payload_fuzz`/示例确定性验证在 Linux g++ 下执行，Windows 未实跑
- G18 边界复核：`tree_payload` 运行时负载（指针/对象/wstring/类型化数组）不可 codec/DB v2；owned custom 在 copy 时 clone 失败会降级为 none（旧字段仍复制）；DB/CLI v2 对不可序列化负载显式报错
- O11 溢出/效率：Ctree_lct 的 path_min/path_max 仅在 stale（发生回绕的 lazy add）时做叶子刷新，正常路径 O(log n)；Ctree_segment 的 sum/点查询保持 O(log n)，回绕后的 min/max 可能下探叶子；Ctree_fenwick 回绕 sum 精确
- O12 有序树/损坏输入：B 树/B+ 的 min_degree 夹取 [2, INT_MAX/2]（防 2t-1/2t int 溢出）；BST/AVL/RB/B/B+ 拷贝跳过已见节点并按克隆形态重算 size/height，clear 去重释放；损坏共享/环可由 validate 拒绝，拷贝结果为截断的合法/待验证结构
- O13/O16 文本契约：tree_db/tree_codec 接受前导零、CRLF、大小写 hex（标签解码）；拒绝 "+"、字段内空白、尾随字符与越界十进制；编码输出小写 hex/无前导零；Ctree_db::validate 使用排序 id 向量+并行节点指针二分，错误文本/拒绝顺序不变
- O14/O15 验证工具：robustness_check.py/generic_check.py/payload_check.py 支持 --debug（-D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC，可与 --asan 组合）；fuzz.py 12 组并支持 --seed-base 固定回归种子；GCC -fanalyzer 仅剩 libstdc++ 内部误报（O14 分诊）
- O16 映射/契约：Ctree_map（及 Ctree_payload_map 底层）拷贝跳过已见节点并重算 height/size、clear 去重释放，损坏共享/环根不再无限递归/二次释放（validate 仍拒绝）；Ctree_hld::build(root, weight, ctx) 的 weight=nullptr 回退 node->value 并已写入头文件契约；Ctree_map 的 Compare/Key/Value 复制异常语义与 O3 一致
- O17 Windows 分支：tree.cpp/tree_db.cpp 的 WINDOWS_OS=1 路径（_open/_fdopen/_commit/MoveFileExA/_getpid/GetLastError）用 stub Win32 头做语法/类型检查；MoveFileExA 使用 ANSI 路径（非宽字符），真实 MSVC 运行、非 ASCII/长路径与目录 fsync 语义未验证
- O17 严格告警门禁扩展：hardening_check.py 从 11 文件扩至全部 29 个 src/tree/*.cpp（含 LCT/B/B+/BST/AVL/RB/Treap/Splay/tree_node），并加入 Windows 分支语法检查；m32 仍因缺 32 位 libstdc++ 头跳过，32 位可移植以 portability64_audit.py 与严格 64 位类型审计为准

## 8. 一致性门禁

- `python3 ai/tree-class/tools/objective_check.py`（audit）
- `python3 ai/tree-class/tools/tree_matrix.py --check`
- `python3 ai/tree-class/validation/examples_check.py`（examples）
- `python3 ai/tree-class/validation/generic_check.py`（generic）
- `python3 ai/tree-class/tools/tree_matrix.py --check`（matrix）
- `python3 ai/tree-class/validation/payload_check.py`（payload）
- `python3 ai/tree-class/validation/payload_fuzz_check.py`（payload_fuzz）
- `python3 ai/tools/check_hygiene.py`
- `python3 ai/tools/codebase_survey.py --check`
- `python3 ai/tools/vs_project_sync.py --check`
- `python3 ai/tools/portability64_audit.py --check`
- `python3 ai/tree-class/validation/robustness_check.py`（robustness）
