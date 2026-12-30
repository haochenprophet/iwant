# 01 Tree 通用数据结构与底层算法库

> 状态（2026-12-30，G17 快照）：**已实现并验证**；旧 20 轮基线 + 通用负载 G1–G16 已落地。基线 commit `f04597da` 的 `src/tree` 是 8 文件旧桩；
> 本轮以“树作为通用数据结构”为目标，修复/扩展底层核心，并补齐通用树算法、12 个专用树结构、二分提升 LCA 索引、重链剖分 HLD、Link-Cut Tree、树序列化、通用持久化树存储 `Ctree_db`、`Ctree` 命令对象/动作表 CLI，Euler RMQ LCA、树同构/哈希与点分治（见 [03-tree-advanced-algorithms.md](03-tree-advanced-algorithms.md)），以及可合并堆（左偏堆/斜堆）。
> 不包含 code tree、knowledge tree、4D/Object 快照等上层应用（那些不在本轮范围）。
> 验证入口：`python3 ai/tree-class/validation/smoke.py`、`actions_check.py`、`cli_smoke.py`、`fuzz.py`、`bench.py`、`hardening_check.py`、`demo_check.py`（总览见 [04-validation-and-fuzz.md](04-validation-and-fuzz.md)，能力覆盖矩阵见 [05-coverage-matrix.md](05-coverage-matrix.md)，总审计见 [06-audit-report.md](06-audit-report.md)，通用负载与算法泛化见 [07-generic-payload.md](07-generic-payload.md)，错误检查与优化战役 O1–O20 见 [08-error-audit-and-optimization.md](08-error-audit-and-optimization.md)）。

## 1. 本轮范围与结果

| 层次 | 内容 | 文件 |
| --- | --- | --- |
| 节点 | 有序多叉节点：`parent`/`sub_node`，`value`/`label`，`type`/`property`/`data`，防环挂接/摘除/重挂，迭代先序遍历 | `src/tree/tree_node.h/.cpp` |
| 森林容器 | `Ctree`：保留旧 `list/add/operator+=/traversal`，新增 `new_root/new_child/remove_root/remove_node/clear`、深拷贝、迭代 `preorder/postorder/level_order`、`size/height/contains` | `src/tree/tree.h/.cpp` |
| 通用算法 | `Ctree_algo`：36 个静态算法（遍历、度量、LCA/路径、直径/中心/质心、树 DP、二叉树判定/镜像、环检测等）；**`Ctree_generic`（G3–G5）**：任意负载泛化遍历/visitor/traits/搜索/加权聚合/transform/filter_clone + equal/谓词/精确同构/哈希 + 路径 fold/聚合/加权 DP；HLD/LCT payload 权重投影 | `tree_algo.h/.cpp`、`tree_generic.h/.cpp` |
| 专用结构 | `Ctree_bst`、`Ctree_avl`、`Ctree_rb`、`Ctree_btree`、`Ctree_bplus`、`Ctree_treap`、`Ctree_splay`、`Ctree_lca`、`Ctree_hld`、`Ctree_lct`、`Ctree_codec`、`Ctree_db`、`Ctree_rmq`、`Ctree_iso`、`Ctree_centroid`、`Ctree_heap`、`Ctree_leftist`、`Ctree_skew`、`Ctree_trie`、`Ctree_segment`、`Ctree_fenwick`、`Ctree_union_find` | `src/tree/tree_{bst,avl,rb,btree,bplus,treap,splay,lca,hld,lct,codec,db,rmq,iso,centroid,heap,leftist,skew,trie,segment,fenwick,union_find}.h/.cpp` |
| 兼容保留 | `Ctree_func` 旧 visitor 与旧 `tree_node` 字段/操作符；旧 `traversal` 从“只访问直接子节点且恒返回 0”修为真实递归计数；`Ctree_db` 旧桩已替换为真实通用持久化树存储（保留类名/命名空间/`my_init`） | `tree_func.*`、`tree_db.*`、`tree_node.cpp` |
| 泛化有序映射（G9/G10） | `Ctree_map<Key,Value,Compare>`（header-only AVL：唯一键、parent/height/size、insert/insert_or_assign/erase/find/get/[]/min/max/floor/ceil/predecessor/successor/kth/rank/inorder/validate/copy/move/swap；G10 双向 `iterator/const_iterator`、begin/end/lower_bound/upper_bound/equal_range/find_it/range/range_count/erase(iterator/range)）+ `Ctree_payload_map`（`tree_payload` 键值、默认规范序/自定义 cmp+ctx、Udata/void*/Object/custom 键、get_value/find_value、同套迭代器/范围、copy/move/validate） | `tree_map.h/.cpp` |
| 命令面 | `Ctree` 命令对象 + `tree_action.h/.i`（33 个 BITn action / 35 个命令词：`init/add-root/add-child/get/get-payload/update/set-value/set-label/set-payload/clear-payload/move/remove/roots/children/parent/path/depth/subtree/find-label/find-value/find-payload/count/validate/dump/export/import/to-codec/from-codec/lca/distance/path-stats/demo/help`；`--file` 自动加载/保存、`--recursive`；payload 命令与 v1/v2 自动切换） | `src/tree/tree_action.h/.i`、`tree.cpp`、`ai/tree-class/validation/cli_smoke.py` |
| 验证 | 68,077 条断言 + 393 条 CLI 断言 + payload fuzz（普通 95,520 / ASan 15,234）+ fuzz（普通 28,260 / ASan 7,644 检查，12 组；长跑 58,730/14,208）+ 性能基准 219 检查（n=50k 约 2.5–2.7s（G19 实测 2490ms），含 payload/map/generic/codec v2 新基准）+ 严格告警加固 29 文件（全部 cpp，含 `tree_map`/LCT）+ Windows 分支语法检查；真实头文件 `-fsyntax-only`（29 个 cpp）；ASan/UBSan 复跑通过；通用负载 `tree_payload` 710 检查 + 泛化算法 `Ctree_generic` 925 检查（含 codec v2 / DB v2）（含 ASan） | `ai/tree-class/validation/` |

`src/tree` 当前 **29 `.cpp` + 30 `.h` + 1 `.i` = 27,030 行**（2026-12-30 快照）。`#include "tree/tree.h"` 为伞形入口，包含全部新算法/结构；`all_h_include.h` 通过它可见。

> **通用负载泛化（2026-12-29 起，G1–G20；G1–G20 已全部落地）**：新增 `tree_payload.h/.cpp`（`src/tree/tree_payload.{h,cpp}`），节点负载支持任意数据类型——原生标量/字符串/字节串、`Udata`/`u_data` 桥、借用 `void*`/`Object*`、自定义 C++ 结构（`tree_payload_ops`）——并提供规范全序、一致哈希、深拷贝/所有权与注册表；详见 [07-generic-payload.md](07-generic-payload.md)。旧 `value`/`label`/`type`/`property` 与 `tree-codec/1`、`tree-db/1` 保持兼容。

## 2. 核心树：`tree_node` 与 `Ctree`

### 2.1 `tree_node`

- 旧字段保留：`node_id/type/property/data/sub_node`、`get_id()`、`operator+=`。
- 新字段：`long long value`（算法权重/键）、`std::string label`、`tree_node *parent`；G2 新增 `tree_payload payload`（任意数据类型：原生标量/字符串/字节串、`Udata`、`void*`、`Object*`、自定义 ops），配套 `set_payload/get_payload/clear_payload/has_payload`、`set_udata/get_udata`、`set_user_data/user_data`、`set_object_data/object_data`；`Ctree::new_node/new_root/new_child` 提供 payload 重载（含右值移动），`clone_subtree` 深拷贝负载；旧字段/旧构造保持不变。
- 操作：`child(i)`、`children()`、`sub_node_count()`、`is_leaf()`、`is_root()`、`depth()`、`root()`、`is_ancestor_of()`、`add_sub_node()`、`remove_sub_node()`、`clear_sub_nodes()`、`detach()`。
- 不变量：单亲、有序；`add_sub_node` 拒绝 `nullptr`/自身/祖先成环/重复子节点；从旧父自动摘除（重挂）；`parent` 字段只能通过方法维护（直接改 `sub_node` 需自行修复 `parent`）。
- `traversal(node, func)` 改为**迭代**先序、带 `seen` 环保护，返回实际访问节点数；`Ctree_func` 默认 `runme` 打印 node_id 的旧行为保留。
- 节点不拥有/不删除子节点；内存由 `Ctree` 的 `new_*`/`owned_nodes` 或调用方管理。

### 2.2 `Ctree`

- 兼容契约：`list` 公开；`add`/`operator+=` 为**调用方所有权**（栈节点安全，不删除）；`traversal(Ctree*, Ctree_func*)` 返回真实节点数。
- 新增所有权辅助：`new_node/new_root/new_child` 分配并登记 `owned_nodes`；`remove_root/remove_node/clear` 只删除本 `Ctree` 拥有的节点，外部节点只摘除不删除（混合树中外部子节点会被解除父指针，避免悬空）。
- 建树性能（Round 16）：`add_sub_node` 对无子叶节点跳过祖先链检查（叶子不可能是祖先），重复子节点通过维护的 `parent` 链接判定；`new_root` 与拷贝路径直接追加根，`add_root` 空表快路径。因此 `new_child` 建深链/星形不再 O(n²)：20 万节点链 build 约 103 ms、星形约 83 ms（增长约 2×/倍，实际 O(n log n) 来自 `owned_nodes` 的 `std::set`）；50,000 节点全基准约 2.0 s、100,000 约 4.3 s；外部 `add_root` 仍保留 O(roots) 重复扫描。
- 森林：`root_count()/root(i)/empty()/size()/height()/contains()`；`preorder()/postorder()/level_order()` 跨所有根、迭代、有环保护。
- 深拷贝：拷贝构造与赋值克隆整棵树（节点归新 `Ctree` 所有）；`Ctree` 析构 `clear()` 释放 owned 节点。
- 旧 `TREE_TEST` 守卫保留在 `tree.cpp` 末尾（默认不编译）；等价栈节点/`operator+=`/`traversal` 场景由 harness 覆盖。
- `Ctree_db` 已替换为真实持久化树存储（Round 10；G7 增 payload）：自动 id、父/子/根顺序、值/标签/类型/属性、`tree_payload payload`、标签/值二级索引、增删改移、路径/深度/子树/祖先查询、`tree-db/1`/`tree-db/2` 序列化、`serialize_v2/deserialize_v2/deserialize_auto`、原子文件保存/加载（自动 v2）。

## 3. `Ctree_algo`：36 个通用树算法

所有算法输入 `const tree_node*`，不分配/删除节点；除 `*_recursive` 外均为迭代实现（防深树栈溢出），输出 vector 的算法会先清空输出。

| 类别 | 方法 | 复杂度/语义 |
| --- | --- | --- |
| 遍历 | `preorder` / `postorder` / `level_order` / `inorder`（二叉：child(0)=左、child(1)=右）；`preorder_recursive` / `postorder_recursive` / `inorder_recursive` | O(n)（递归版栈深=树高） |
| 度量 | `size`、`height`（节点数，空=0/叶=1）、`leaves`、`degree`、`depth`（根=0）、`max_width`、`sum_depths` | O(n)、O(h) |
| 路径 | `lca`、`distance`（边数，跨树=-1）、`path_between`、`ancestors`（严格祖先，近→远）、`is_ancestor`（严格）、`subtree_size` | O(h)（LCA/路径）…O(n) |
| 直径/中心 | `diameter`（边数，可选输出路径）、`centers`（1 或 2 个）、`center`、`centroid`（任选一个质心） | 直径两次 BFS O(n log n)（`std::map`）；centroid O(n log n) |
| 树 DP | `max_path_sum`（节点值最大路径和；空=0，非空可为负）、`tree_max_independent_set`（最大权独立集，允许空集，结果 >= 0） | O(n log n)（`std::map`） |
| 二叉树判定/变换 | `is_balanced`、`is_full`、`is_complete`、`is_perfect`、`is_bst`（严格左<中<右、无重复）、`is_symmetric`（按 value/结构）、`mirror`（每层子节点逆序；二叉即左右交换） | O(n log n) |
| 搜索/结构 | `find`（先序首个匹配 value）、`equal`（比较 value/label/type/property+形状，按序）、`has_cycle`（重复节点、断链、根父链回入子树） | O(n) |

约定与边界：
- 空树：`size/leaves/height/max_width/sum_depths/diameter=0`；`is_balanced/is_full/is_complete/is_perfect/is_bst/is_symmetric=true`；`center/centroid/lca/find=nullptr`；`distance/path_between` 失败返回 `-1/false`。
- 二叉辅助遇到 >2 子节点返回 `false`（`mirror` 对任意 n 叉有效）。
- 带环/损坏父链由 `has_cycle` 检测；遍历/度量对重复节点有 `seen` 保护，但其他假设合法树的算法不保证损坏输入下的结果。
- `max_path_sum` 与 `tree_max_independent_set` 读取 `node->value`；边权未建模。

示例：

```cpp
Ctree t;
tree_node *r = t.new_root(1, "root");
tree_node *a = t.new_child(r, 2, "a");
tree_node *b = t.new_child(r, 3, "b");
t.new_child(a, 4, "c");

std::vector<tree_node *> pre;
Ctree_algo::preorder(r, pre);                 // {1,2,4,3}
int d = Ctree_algo::diameter(r);              // 3
int h = Ctree_algo::height(r);                // 3
tree_node *l = Ctree_algo::lca(a, b);         // r
std::vector<tree_node *> path;
Ctree_algo::path_between(a, b, path);         // {a, r, b}
```

## 3.9 泛化有序映射（G9）

`tree_map.h` 提供两个新结构（`tree.h` 伞形包含）：

- **`Ctree_map<Key, Value, Compare = std::less<Key>>`**：C++11 header-only AVL 有序映射；节点带
  `parent/height/size`；`insert`/`insert_or_assign`/`erase`/`find`/`get`/`operator[]`/`contains`/`count`/
  `size/height/empty`、`min/max/floor/ceil/predecessor/successor/kth/rank`、`inorder(_keys/_values)`、
  `validate`、`clear`、`swap`、深拷贝/移动；键唯一，查找与更新 O(log n) 最坏；`validate` 迭代检查 BST 严格边界、
  AVL 平衡、height/size、父指针、环/共享节点、重复键；失败查询不写 out。比较器可为 `std::greater` 等反序。
  拷贝跳过已见节点并按克隆形态重算 height/size，`clear()` 先去重再释放，因此损坏共享/环根不会无限递归或二次释放（`validate()` 仍拒绝，O16）。
- **`Ctree_payload_map`**（`Object` 子类）：键/值均为 `tree_payload`；默认按 payload 规范全序（int/uint/real/Udata
  数值等价，string < bytes < pointer < object < custom 等），可传 `tree_payload_key_cmp`+ctx 自定义顺序
  （Object.name、指针目标值、custom 字段）；`get_value`/`find_value`（可写指针）/`inorder(_keys/_values)` 等；
  键/值独立持有 payload 拷贝，owned custom 走 clone，borrowed raw pointer 保持借用语义。

G10 补齐双向迭代器与范围查询：`iterator/const_iterator`（只读键代理 `first/key`、可写值 `second/value`、
`++/--`、`--end()`、iterator→const 转换、`std::distance`）、`begin/end/cbegin/cend`、`lower_bound/upper_bound/
equal_range/find_it/range/range_count`、`erase(iterator/const_iterator/range)`；AVL 旋转不搬节点，迭代器在
其它节点插入/删除后保持有效；`Ctree_payload_map` 提供同套迭代器/范围 API；`Ctree_map` 增 2000 次随机迭代器
差分，`Ctree_payload_map` 增 1500 次随机迭代器差分及 Udata string/buffer/wstring/typed-array、Object/pointer
自定义比较器+ctx、混合键严格序、owned/borrowed custom 生命周期测试。

测试在 `generic_main.cpp`（`TREE_GENERIC pass=925`）：5000 次随机 `Ctree_map` 操作对 `std::map` 差分、AVL
高度界、全部查询/错误语义、手工破坏 `validate` 检测、拷贝/移动；3000 次 `Ctree_payload_map` 随机差分（int/uint/
Udata 三种键形式）+ Udata/string/bytes/custom/pointer/Object 键与自定义比较器、`find_value` 改值、拷贝独立；
2000/1500 次随机迭代器差分与高级键/生命周期用例。

## 3.10 泛化值变换/剪枝/zip/比较/规范哈希（G11）

见下节；G12 增 Udata 32 类型 conformance、`Object*` 共享所有权与 `walk_objects` 对象负载 visitor。


`Ctree_generic` 新增（方法名 34 → 40，全部迭代、深链安全）：`map_values`（深克隆并逐一变换 payload，
保留旧字段；畸形/回调失败清空 out）、`prune_clone`（保留节点、删除节点提升保留后代到最近保留祖先或成根，
返回保留数；环/共享安全）、`zip_values`（同有序形状两树按节点合并值，metadata 取自 a；形状不符/失败清空）、
`compare`（同 flags 的有序字典序：值→label→type/property→child_count→子节点；`out==0` 当且仅当 `equal`；
forest 重载按根序/根数）、`canonical_hash`（根无序规范结构哈希；森林按根哈希排序折叠、根序无关）。
详细语义、边界与测试见 `07-generic-payload.md` §4.10。

**G12 补充**：`tree_payload` 增 Udata 类型 conformance 助手（count/at/is_numeric/is_typed_pointer/is_codec_serializable）与
`Object*` 共享所有权（`make_owned_object`/`make_object(obj,owned)`；`shared_ptr` 控制块，末次拷贝虚删除，借用不删除）；
`Ctree_generic` 增 `walk_objects`（root/Ctree × visitor/回调，仅 object 负载节点分派；`Ctree_visitor::visit_object` 钩子；
skip/stop/invalid/stats 同 walk；forest 根 index 为根序号）。测试见 07 §4.11；`TREE_PAYLOAD pass=710`、`TREE_GENERIC pass=925`。


## 4. 专用树结构

| 结构 | 类/文件 | 关键 API | 复杂度与不变量 |
| --- | --- | --- | --- |
| 二叉搜索树 | `Ctree_bst`（`tree_bst.*`） | `insert/erase/contains/min/max/floor/ceil/predecessor/successor/kth/rank/inorder/level_order/height/size/validate/clear` | 唯一 `long long` 键；节点存 `size`；插入/查找/删除/`kth`/`rank` **迭代**，退化树不爆栈；不自动平衡，最坏 O(n)；深拷贝按克隆形态重算 size，拷贝/清理对环/共享节点去重终止（O12） |
| AVL 树 | `Ctree_avl`（`tree_avl.*`） | 同 BST API | 唯一键；节点存 `height/size`；`insert/erase` 递归（高度 O(log n)）四类旋转 + 删除重平衡；`validate` 检查 BST 序、平衡因子、height/size、环；O(log n)；深拷贝重算 height/size，拷贝/清理环/共享安全（O12） |
| 红黑树 | `Ctree_rb`（`tree_rb.*`） | 同 BST API + `black_height` | 唯一键；节点存 `color/parent/size`；迭代插入/删除与五条红黑性质修复；`height()`/`validate()` 迭代 O(n)/O(n log n)；`root` 空树归一为 nullptr；深拷贝重算 size、环/共享安全；O(log n) 最坏（O12） |
| B 树 | `Ctree_btree`（`tree_btree.*`） | `insert/erase/contains/min/max/floor/ceil/predecessor/successor/kth/rank/range/inorder/level_order/height/validate/clear` | 最小度数 t（默认 3；<2 夹为 2，>INT_MAX/2 夹为 INT_MAX/2 以防 2t 溢出）；节点 keys/children/size；自顶向下分裂插入、借位/合并/根收缩删除；`range` 闭区间升序；节点操作 O(log_t n)；`validate` 检查 key 数/子节点数/同深/键范围/子树 size；深拷贝重算 size、环/共享安全（O12） |
| B+ 树 | `Ctree_bplus`（`tree_bplus.*`） | 同 B 树 API + `first_leaf` | 键只存叶子；内部存分隔符（右子树最小键）；叶子按 `next/prev` 双向链表串接，`range/inorder` 沿叶链扫描；叶/内部 occupancy、借位/合并/根收缩；`kth/rank` 用子树 size；`validate` 检查分隔符、叶链、同深、size；深拷贝重建叶链/size；t 上下界同 B 树（O12） |
| Treap | `Ctree_treap`（`tree_treap.*`） | 同 BST API + `reseed`、静态 `split/merge` | 唯一键；节点含 `priority/size`；确定性 64-bit PRNG（默认固定 seed）；min-heap 优先级 + BST 序；`split`（<key / >=key）、`merge`；期望 O(log n)；`validate` 检查 BST/堆序/size/环；深拷贝保留 priority/结构与 `rng_state`（高度期望 O(log n)，递归深度期望 O(log n)） |
| Splay 树 | `Ctree_splay`（`tree_splay.*`） | 同 BST API（查询非 const，访问即 splay） | 唯一键；节点含 `parent/size`；迭代 zig/zig-zig/zig-zag；`contains/min/max/floor/ceil/pred/succ/kth/rank` splay 目标/最后访问节点；`insert` splay 新/重复节点；`erase` splay 后 join 左右子树；摊还 O(log n)（单次最坏 O(n)，升序插入成链属正常）；`validate` 检查 BST/parent/size/环；深拷贝 |
| 二分提升 LCA 索引 | `Ctree_lca`（`tree_lca.*`） | `build/clear/contains/depth/lca/distance/kth_ancestor/node_at_depth/path/path_kth/on_path` | 静态索引（不拥有节点）：迭代遍历子链建 depth/parent/up 表，O(n log n) 预处理、O(log n) 查询；拒绝环/共享/空子并清空；`build(nullptr)` 为空；修改树后需 rebuild；路径输出 O(路径长度)；深链 100,000 验证 |
| 重链剖分 HLD | `Ctree_hld`（`tree_hld.*`） | `build/clear/contains/depth/subtree_size/lca/distance/kth_ancestor/kth_on_path/path_nodes/on_path/path_sum/path_min/path_max/path_add/point_set/point_add/value_at/subtree_sum/subtree_min/subtree_max/subtree_add` | 静态索引 + 内部 `Ctree_segment` 懒标记段树（值存位置序，不修改 `node->value`）：迭代建 parent/depth/subsize/heavy/head/pos（heavy-first 使子树连续）；路径聚合/加 O(log² n)、点/子树 O(log n)；建树拒绝环/共享/空子；深链 100,000 验证；拷贝后段树独立 |
| Link-Cut Tree | `Ctree_lct`（`tree_lct.*`） | `contains/size/clear/link/cut/connected/find_root/make_root/lca/path_sum/path_min/path_max/path_add/path_nodes/point_set/point_add/value_at` | 动态森林；下标池 Node（ch/fa/rev/val/sum/mn/mx/lazy/sz/ref/stale）+ `std::map` 映射；迭代 splay/access/reverse/add lazy；节点惰性注册、初始值取 `node->value`；link/cut/connected/find_root/make_root/lca 摊还 O(log n)；路径聚合/加 O(log n)，`path_nodes` O(路径长)；路径查询与失败 cut 恢复代表根；`cut` 成功按 a/b 两侧定根；默认拷贝为独立快照；`long long` 聚合/懒加按补码回绕（无 UB），回绕后 min/max 精确（stale 标记 + 叶子刷新，正常路径仍 O(log n)）；20,000 深链、随机动态森林与溢出批量回归验证 |
| 树序列化 | `Ctree_codec`（`tree_codec.*`） | 静态 `format/encode(root)/encode(Ctree)/decode(text,out,err,max_nodes)` | `tree-codec/1`：`roots <n>` + 先序 `node value type property child_count label_hex`（`-` 空标签，hex 支持任意字节/CRLF/空行）；`tree-codec/2`（G6）追加 `<payload_tag> <payload_text>` 两列（`tree_payload_codec`、custom registry、运行时负载拒绝、`encode_v2/decode_v2/decode_auto`，v1 字节不变且 v1-only）；迭代 encode/decode；拒绝 null/环/共享/重复根/坏字段/根数不符/child_count 不符；label≤1MiB、节点≤1,000,000、`max_nodes` 可调；失败清空 out 并 `*err` 给原因；decode 节点归 out 所有；不序列化 attrs/node_id/data |
| Euler RMQ LCA | `Ctree_rmq`（`tree_rmq.*`） | `build/clear/empty/size/euler_size/root/max_depth/contains/depth/lca/distance/euler` | Euler 游程（2n-1）+ 稀疏表 O(n log n) 预处理；`lca`/`distance` 为分查 O(log n) + O(1) RMQ；迭代构建、拒绝环/共享/重复子/空子；`build(nullptr)` 空；快照不拥有；深链 100,000 / 星形 20,000 验证；详见 [03](03-tree-advanced-algorithms.md) |
| 树同构/哈希 | `Ctree_iso`（`tree_iso.*`） | 静态 `rooted_isomorphic/isomorphic/rooted_hash/hash`（三 flags：value/label/type+property） | AHU 规范化子树 id + 共享 intern map 精确判定；无根同构按 1/2 中心重根/无序对；64-bit 结构哈希（理论碰撞，精确判定不用哈希）；只走 `sub_node`、不读 parent；拒绝 null/环/共享/空子；深链 50,000 / 星形 20,000 验证；详见 [03](03-tree-advanced-algorithms.md) |
| 点分治/最近标记 | `Ctree_centroid`（`tree_centroid.*`） | `build/clear/empty/size/root/max_centroid_depth/contains/centroid_root/centroid_parent/centroid_depth/centroid_ancestors/reset_marks/mark/nearest_marked/marked_count/validate` | 迭代质心分解（O(n log n) 路径表）；`mark`/`nearest_marked` O(log n) 动态最近标记；`validate` 全量校验质心性质/路径距离/marks；默认拷贝含 marks 独立；深链 100,000 验证；详见 [03](03-tree-advanced-algorithms.md) |
| 持久化树存储 | `Ctree_db`（`tree_db.*`） | `format/format_v2/add_node/add_root/add_child(payload 重载)/contains/size/root_count/empty/next_id/clear/get_node/update_node/set_value/set_label/set_payload/get_payload/payload_of/clear_payload/remove_node/move_node/parent_of/child_count/children/roots/path/subtree/depth/is_ancestor/find_label/find_value/validate/serialize/serialize_v2/deserialize/deserialize_v2/deserialize_auto/save_file/load_file` | 通用树数据库（不拥有外部节点对象，节点记录归 DB）：自动递增 id、父/子/根/兄弟顺序、value/label/type/property、标签/值二级索引；增删改移（环检测、递归子树删除）、路径/深度/子树/祖先查询；`tree-db/1` 先序 `node id parent value type property label_hex` 严格序列化；`tree-db/2`（G7）追加 `<payload_tag> <payload_text>` 并支持 `serialize_v2/deserialize_v2/deserialize_auto`；v1 `serialize` 拒绝含 payload 存储（防静默丢数据）；`deserialize`/`load_file` 原子（失败保留旧状态）、`save_file` 临时文件+fsync+rename（含 payload 自动 v2）；1,000,000 节点/1MiB 标签/256MiB 文件上限；节点/记录含 `tree_payload payload`，旧字段与 payload 独立 |
| 命令对象/动作表 | `Ctree` + `tree_action.h/.i`（`tree_action.*`、`tree.cpp`） | `help/init/add-root/add-child/get/get-payload/update/set-value/set-label/set-payload/clear-payload/move/remove/roots/children/parent/path/depth/subtree/find-label/find-value/find-payload/count/validate/dump/export/import/to-codec/from-codec/lca/distance/path-stats/demo`；全局 `--file <db>`/`-f`、`--recursive`/`-r` | `Ctree` 同时是森林容器与包命令对象（`deal_cmd`/`do_action`/`set_action_parameter`）；CLI 用局部 `Ctree_db`：`--file` 存在则载入、变更动作成功后自动保存（缺失文件视为空库、损坏文件报错不改写）；`export`/`import` 与 `to-codec`/`from-codec` 自动选择 v1/v2、在 DB 与 `Ctree` 间保序并保留 payload/旧字段；G8 payload 命令 `get/set/clear/find-payload` + 内置 `custom.point` registry；`lca`/`distance` 走 `Ctree_lca`，`path-stats` 走 `Ctree_hld`（只读、跨树报错），`demo` 自包含演示；`get` 输出 `id= parent= value= type= property= label=<hex>`；标签参数可为空/含空格/换行；错误返回 1；33 actions / 35 words + 锚点；详见 [02-tree-cli.md](02-tree-cli.md) |
| 二叉堆 | `Ctree_heap`（`tree_heap.*`） | `push/pop/top/build/validate/to_vector/clear`；`heap_sort(values, ascending)` | 默认 min-heap，可 `Ctree_heap(false)`/`max_heap`；`push/pop` O(log n)，`build` Floyd O(n)，`heap_sort` 非破坏 O(n log n) |
| 左偏堆 | `Ctree_leftist`（`tree_leftist.*`） | `push/top/pop/merge/size/empty/clear/to_vector/validate`；拷贝/赋值 | 可合并 min-heap（允许重复键）；节点 `key/dist/size`；左偏不变量 `dist(left)>=dist(right)`、`dist=dist(right)+1`、`size`；`merge(other)` 破坏性合并（other 清空、所有权转移；自合并无操作）；`push/pop/merge` O(log n) 最坏、`top` O(1)；合并/清理/拷贝/校验/遍历全迭代；深左链与 20,000 节点验证 |
| 斜堆 | `Ctree_skew`（`tree_skew.*`） | 同左偏堆 API（无 dist 字段） | 可合并 min-heap（允许重复键）；`merge` 每层无条件交换左右孩子（自调整）；`push/pop/merge` 摊还 O(log n)（单次最坏 O(n)）；迭代合并/清理/拷贝/校验/遍历，深降序链 200,000 与小栈验证；合并后 other 清空/所有权转移 |
| 前缀树 | `Ctree_trie`（`tree_trie.*`） | `insert/contains/starts_with/erase/count/size/node_count/collect/clear` | 字节字母表（`std::map<unsigned char,Node*>`）；支持空串、空 prefix（`starts_with("")==true`）、NUL/高位字节；`collect` 字典序；`insert/erase/collect/析构` 迭代，长词安全；O(L log σ) |
| 线段树 | `Ctree_segment`（`tree_segment.*`） | `build/point_set/point_add/range_add/range_sum/range_min/range_max/value_at/clear` | 区间闭区间；懒标记 range add；`const` 查询用 carry lazy 不下推；非法下标/区间返回 false 不写 out；`long long` 运算按补码回绕；min/max 为回绕后值的精确最值（会回绕的懒加标记 stale，min/max 查询下探叶子；sum/点查询仍 O(log n)）；O(log n)/次，build O(n) |
| Fenwick 树 | `Ctree_fenwick`（`tree_fenwick.*`） | `build/reset/add/prefix_sum/range_sum/lower_bound/clear` | 前缀/区间和 O(log n)，build O(n)；`lower_bound(target)` 要求值非负，返回最小 0-based 下标使前缀和 >= target，`target<=0` 或超过总和返回 -1 |
| 并查集 | `Ctree_union_find`（`tree_union_find.*`） | `init/find/unite/connected/component_size/count/size/valid/clear` | 迭代路径压缩 + 按 rank 合并；非法下标返回 false/-1；近似 O(α(n)) |

补充约定：
- `Ctree_bst`/`Ctree_avl`/`Ctree_trie` 都实现**深拷贝**构造与赋值；`Ctree_heap`/`Ctree_segment`/`Ctree_fenwick`/`Ctree_union_find` 只含 `std::vector`，默认拷贝即深拷贝。
- 所有查询 out 参数只在成功时写入；`min/max/floor/ceil/predecessor/successor/kth` 失败不改 out；空树查询返回 false。
- `Ctree_bst`/`Ctree_avl` 不允许重复键（`insert` 返回 false）；`inorder/level_order` 先清空 out 再填充。
- 线段树/Fenwick/HLD/LCT 的 `long long` 运算溢出按二进制补码回绕（无 signed-overflow UB）；线段树/HLD/LCT 的 min/max 在回绕后仍为精确最值（stale/刷新或叶子下探，正常路径保持 O(log n)）；`fenwick::lower_bound` 只在非负值且总和不溢出的前提下有定义。`Ctree_algo` 的 `sum_depths/max_path_sum/tree_max_independent_set` 同样回绕；legacy `equal` 对环/共享节点按节点对去重终止。
- 通用结构与专用结构都不依赖第三方库，仅 C++11 标准库 + `Object`。

## 5. 验证与门禁

```bash
python3 ai/tree-class/validation/smoke.py
# tree validation: build ok (31 sources)
# TREE_ALGO pass=68077 fail=0
# real_headers=ok files=29
# tree validation: PASS
python3 ai/tree-class/validation/actions_check.py   # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py       # TREE_CLI pass=393 fail=0
python3 ai/tree-class/validation/fuzz.py            # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0
python3 ai/tree-class/validation/bench.py           # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2000
python3 ai/tree-class/validation/hardening_check.py # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python3 ai/tree-class/validation/demo_check.py      # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
python3 ai/tree-class/validation/payload_check.py   # TREE_PAYLOAD pass=710 fail=0
python3 ai/tree-class/validation/generic_check.py   # TREE_GENERIC pass=925 fail=0 (+ --asan)
python3 ai/tree-class/validation/payload_fuzz_check.py # TREE_PAYLOAD_FUZZ pass=95520 fail=0; asan 15234/0
python3 ai/tree-class/validation/examples_check.py  # TREE_EXAMPLE pass=28 fail=0 (deterministic)
python3 ai/tree-class/validation/robustness_check.py # TREE_ROBUSTNESS pass=692 fail=0 (O1; + --asan/--debug)
```

- 构建：`g++ -std=gnu++11 -O1 -g -Wall -Wextra -Werror`（关闭 `-Wno-unused-parameter`），使用 `ai/iwant-class/validation/stub` 的 Object/Udata 桩；真实头文件用 shadow include 根（排除 `src/debug`，避免遮蔽系统 `<debug/debug.h>`）逐文件 `-fsyntax-only`。
- 断言覆盖：旧 `tree_node`/`Ctree_func` API；`Ctree_leftist`/`Ctree_skew` 随机 push/pop/merge 对照 `std::multiset`、破坏性合并所有权、拷贝独立性、深形状；`Ctree_rmq` 全对/随机差分/Ctree_lca 交叉；`Ctree_iso` 同构/非同构/flags/哈希/非法/深链；`Ctree_centroid` 质心树/随机最近标记暴力/拷贝 marks/深链/星形；`Ctree` 所有权/深拷贝/森林遍历；`Ctree_algo` 全部 36 方法（含空树/单节点/负值/损坏结构）；5,001 节点深链不爆栈；BST/AVL/RB/B-tree/B+ tree/Treap/Splay 随机对照 `std::set` + 退化有序插入；`Ctree_lca` 对全部/随机节点对差分 `Ctree_algo`；`Ctree_hld` 路径/子树/更新随机差分暴力模型；`Ctree_lct` 动态森林随机 link/cut/路径/根/LCA 差分暴力邻接；`Ctree_codec` 随机森林/特殊标签/损坏输入往返；`Ctree_db` 增删改移/序列化/损坏/文件持久化/深链；堆随机对照；Trie 空串/剪枝/8,000 字符长词；线段树懒标记随机对照暴力；Fenwick 前缀/区间/`lower_bound`；并查集随机连通分量；BST/AVL/RB/B-tree/B+ tree/Treap/Splay/Trie 深拷贝独立性；O12 增加 7 个有序容器（BST/AVL/RB/Treap/Splay/B-tree/B+ 各度数）2600 步 `std::set` 模型差分（validate/inorder/min/max/kth/rank/contains/floor/ceil/pred/succ）、LLONG_MIN/MAX 键边界、t=INT_MAX/INT_MIN 夹取、损坏环/共享根的拷贝与清理、深拷贝/自赋值独立性；O13 优化 Ctree 遍历/拷贝去重（unordered 成员集）、DB/codec 十进制编解码（手写解析/格式化）与 DB validate 二分查找，新增 14 条 DB/codec 极值/畸形数值回归（robustness 686/0，ASan 686/0），A/B benchmark 见 08 文档 §15；O14 深水区：`_GLIBCXX_DEBUG`/ASan/UBSan/LSan 全量复跑（68,077 harness 断言 + 686 robustness + 925 generic + 710 payload + 当轮 fuzz 21,810/5,876 + payload fuzz 95,520/15,234）无新缺陷，GCC `-fanalyzer` 0 项目源码告警（详见 08 文档 §16）；O15 fuzz 扩至 12 组（新增 `map`/`overflow`/`core`）并加 `--seed-base` 回归种子：默认 28,260/7,644、长跑 58,730/14,208 全绿（详见 08 文档 §17）；O16 API/契约审计修复 `Ctree_map` 损坏环/共享根拷贝与清理（+6 robustness 回归，692/0）、修正 HLD weight=null 契约、补齐 DB/codec 数值文本契约与 matrix limits（详见 08 文档 §18）；O17 严格告警覆盖全部 29 个 cpp（LCT/B/B+/BST/AVL/RB/Treap/Splay/tree_node 清零）、增加 Windows 分支 stub 语法检查（win_branch=ok），limits 24 条（详见 08 文档 §19）。
- 额外验证（本轮）：ASan+UBSan+LSan 全 harness 通过（`pass=68077 fail=0`，无泄漏）；`actions_check.py` 静态校验动作表（BITn/词唯一/HELP/锚点/COUNT/do_action 覆盖）与 `cli_smoke.py` 黑盒 CLI 393 条（含 G8 payload 命令与自动 v2）；`fuzz.py` 确定性随机差分/输入变异（12 组；普通 28,260 checks、ASan/UBSan/LSan 7,644 checks，长跑 58,730/14,208，seed 可复现/`--seed-base` 固定回归种子，详见 [04-validation-and-fuzz.md](04-validation-and-fuzz.md)）；fuzz 发现并修复 `Ctree_db::path(0)` 返回 true 的契约缺陷（新增 harness 回归）；`bench.py` 性能/正确性基准（n=50k 约 2.5–2.7 s（G19 实测 2490ms），负载下 2.35–2.95 s；n=100k 约 4.5 s；深链/星形/DB/codec/LCT/centroid/iso/有序树/可合并堆/杂项）；`hardening_check.py` 对全部 29 个 `src/tree/*.cpp`（含 G15 纳入的 `tree_map.cpp`、O17 补齐的 LCT/B/B+/BST/AVL/RB/Treap/Splay/tree_node）`-Wpedantic -Wconversion -Wsign-conversion -Wshadow` 零告警 + 源码审计 + Windows 分支 stub 语法检查（win_branch=ok）；`demo_check.py` 运行 `doc/tree/demo/run_demo.sh` 88 条命令/189 行演示（含 G17 payload 往返：i64/custom.point/udata.int、数值等价、clear/none、错误路径、dump v2、export/import、to-codec/from-codec）并与 golden 逐字节比对、校验 doc 02 命令表一致；`payload_check.py` 验证通用负载核心与 payload codec（`TREE_PAYLOAD pass=710 fail=0`，ASan/UBSan 通过）；`payload_fuzz_check.py` 做 payload 专项确定性 fuzz（`TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250`；ASan/UBSan/LSan `pass=15234`；确定性 ok）；`bench.py` 的 219 检查含 G14 新增 `payload_family`/`payload_map`/`template_map`/`generic_payload_ops`/`payload_codec_db` 五组（n=50k 时 m=5000–10000；总耗时约 2.65s，其中新基准约 0.28s）；`tree_generic` 形状校验/图构建改用 `unordered_set` 后 `canonical_hash` 由 9.0ms 降至 5.5ms（约 39%，语义/哈希值不变）；`objective_check.py` 升级为 539 检查（旧 20 轮 + G1–G18 类/API/矩阵/文档/边界；G18 全量审计）；`examples_check.py` 构建并运行 `ai/tree-class/examples/generic_payload_demo.cpp`（28 检查、27 必需步骤、两次运行一致；`TREE_EXAMPLE pass=28 fail=0`），覆盖原生/Udata/custom/owned Object 负载、walk_objects、generic 变换/哈希/同构、`Ctree_map`/`Ctree_payload_map`、codec v2 与 DB v2；`generic_check.py` 验证泛化算法（`TREE_GENERIC pass=925 fail=0`，含 20k 深链、环/共享节点、skip/stop、traits、transform、filter_clone、equal/is_bst/is_symmetric/同构/哈希及与 Ctree_algo/Ctree_iso 的随机差分）。
- 未验证/不宣称：Windows/MSVC 实编；完整 `all_h_include`/Object 全宇宙链接；`Ctree_db` 的 Windows 文件持久化分支实跑；通用负载已接入节点/Ctree（G2）、泛化算法（G3–G5）、`tree-codec/2`（G6）、`tree-db/2`（G7）与 CLI payload 命令/自动 v2（G8）；`TREE_TEST`/各 `*_TEST` 独立 main 在真实环境下的编译；`src/algorithm` 与 `src/tree` 的合并基线；大数据量性能基准（复杂度为算法分析）。

## 6. 与前次 tree 工作的边界

- 本轮只做**通用数据结构与算法**；前次被回退的 code tree/多语言 profile/knowledge tree/4D-Object-World/技能与知识库**未恢复、未重做**，`doc/tree` 下的图片保持原样。
- `Ccode_tree`、`Ccode_vcs_tree`、`Ckeyword_tree`、`src/hardware/*_tree` 等未改；`Ctree_db` 已实装，`tree_db.*` 旧桩内容已替换。
- 后续可选扩展（未实现）：与 `src/algorithm/graph` 的树图互操作、带回滚的最近标记/点分治计数、可删除任意键的可合并堆；红黑树、B 树、B+ 树、Treap、Splay、二分提升 LCA、HLD、Link-Cut Tree、树序列化、`Ctree_db`、命令对象/动作表、Euler RMQ LCA、树同构/哈希、点分治、左偏堆/斜堆已在 2026-12-27 20 轮计划 Round 1–14 落地（`Ctree_algo::lca` 仍保留 O(h) 的通用父指针版本）。
