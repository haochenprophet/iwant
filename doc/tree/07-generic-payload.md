# 07 Tree 通用负载（tree_payload）与算法泛化

> 目标：让 `src/tree` 适配**任意数据类型**的树形结构运算。节点可以通过 `Udata`/`u_data`、
> 借出/拥有的 `void*`、`Object*`、自定义 C++ 结构（带 ops 回调）或原生标量/字符串/字节串承载数据；
> 泛化算法、序列化、DB、CLI、有序映射与验证都在同一负载抽象上工作，同时保持旧
> `value`/`label`/`type`/`property` API 与 `tree-codec/1`、`tree-db/1` 字节兼容。
>
> 设计/实现轮次：G1–G20（见 `ai/tree-class/PROGRESS.md` 的 Generic payload campaign 表）。
> 验证入口：`python3 ai/tree-class/validation/payload_check.py`（普通 / `--asan`）。

## 1. 设计原则

1. **值语义、显式所有权**：`tree_payload` 可拷贝、可移动、可 `swap`；字符串/字节串/`Udata`
   文本与缓冲深拷贝；拥有型自定义负载通过 `ops->clone`/`ops->destroy` 管理生命周期；借用型指针
   只复制地址，生命周期由调用方保证（与仓库 `key_value`/`Orelation`/`ObjectRelation` 一致）。
2. **类型安全、无 UB**：不依赖 `Udata` 内部有缺陷的 `cmp_t`/`cmp_by_type`；对每个 `UdataType`
   按活动联合成员取值；对空指针、畸形 buffer、NaN、`-0.0`、边界整数与浮点比较做显式处理。
3. **全序且哈希一致**：`compare()` 是规范全序，`equal(a,b) <=> compare(a,b)==0`；对内置类型，
   `hash()` 与相等语义一致（跨 `bool/int/uint/real/Udata` 数值表示、跨原生/`Udata` 字符串/宽串/字节）。
4. **可扩展**：自定义类型只需提供 `tree_payload_ops`（tag + 可选 compare/equal/hash/text/clone/destroy）；
   注册表 `tree_payload_registry` 为 `tree-codec/2`、`tree-db/2` 的反序列化提供 tag→ops 解析。
5. **增量兼容**：旧字段 `tree_node::value/label/type/property/data` 保留；新负载作为可选增强层，
   旧算法/格式/CLI 行为不变；新能力以新版本格式或新动作/新 API 显式启用。

## 2. `tree_payload` 类型模型

| 种类（`TreePayloadKind`） | 工厂 | 存储/所有权 | tag |
| --- | --- | --- | --- |
| `none` | `make_none()` | 空 | `none` |
| `boolean` | `make_bool(b)` | 内联 bool | `bool` |
| `integer` | `make_int(i64)` | 内联有符号 64 位 | `i64` |
| `unsigned_integer` | `make_uint(u64)` | 内联无符号 64 位 | `u64` |
| `real` | `make_real(double)` | 内联 double | `f64` |
| `string` | `make_string(str)` | 拥有 `std::string`（可含 NUL） | `string` |
| `wstring` | `make_wstring(wstr)` | 拥有 `std::wstring` | `wstring` |
| `bytes` | `make_bytes(data,size)` / `make_bytes(str)` | 拥有二进制字节串 | `bytes` |
| `pointer` | `make_pointer(void*)` | 借用地址，身份语义 | `ptr` |
| `object` | `make_object(Object*)` / `make_owned_object(Object*)` / `make_object(Object*,bool)` | 借用（不删除）或共享拥有（G12：`shared_ptr` 控制块，末次拷贝析构虚删除）；身份语义（按地址比较/哈希）；运行时不可序列化 | `object` / `object(owned,0x...)` |
| `custom` | `make_custom(data,size,ops,owned)` | 借用或拥有（`ops->clone/destroy`） | `custom.<tag>` |
| `udata` | `make_udata(Udata)` | 复制 `Udata` 元数据；字符串/宽串/buffer 内容深拷贝 | `udata.<type>` |

`udata` 桥接保留原始 `UdataType` 与 `len`：标量/指针/数组按原类型解码；`std_string_ss`、
`std_wstring_sws`、`buffer` 复制所指内容并在 `to_udata`/`get_udata` 时把指针指向负载内部副本
（`udata_view()` 返回同一视图）。`null` 字符串/宽串/buffer 与空内容严格区分（排在最前）。
`pointer`/`object`/自定义指针与 `Udata` 指针数组保持借用语义，不 dereference 所有权。

### 2.1 规范全序（`compare`）

```
none < numeric < string < wstring < bytes < pointer < object < udata 类型化指针数组 < custom
```

- **numeric**：原生 `bool/int/uint/real` + `Udata` 数值标量；按数学值跨类型比较
  （`int 5 == uint 5 == real 5.0`）；`-0.0 == +0.0`；NaN 与 NaN 相等且排在所有数之前（稳定全序）。
  整数/浮点边界（`LLONG_MIN/MAX`、`ULLONG_MAX`、`2^63`、`2^64`）按精确规则比较，不经 `long double` 丢失精度。
- **string / wstring / bytes**：原生与 `Udata` 内容互通；`Udata` null 排最前且不等于空；字节按无符号比较。
- **pointer**：原生 `pointer` 与 `Udata void_p` 同族，按地址；**object** 单独按地址。
- **udata 类型化指针数组**：同 `UdataType` 才内容比较（逐元素、`min(len)`、再 `len`）；不同元素类型按类型名排序。
- **custom**：按 `tag` 字典序；同 tag 时用 `ops->compare`（否则 `ops->equal`/指针身份），哈希用 `ops->hash`（否则地址）。

`hash()` 与相等一致：数值统一按有符号 64 位可表示 / 无符号高半区 / 其他 double 位型三类归一化；
字符串/宽串/字节按内容 + 家族标签；`udata` 标量与原生数值同哈希；`string`/`bytes`/`wstring` 与对应 `Udata` 互通。

### 2.2 生命周期与失败语义

- 拷贝构造/赋值：内置种类深拷贝；借用负载复制指针；**拥有型 custom 调用 `ops->clone`**。
  `clone == nullptr` 时拷贝结果为 `none`（`make_custom(owned=true)` 要求 `clone` + `destroy` 同时存在，否则拒绝）。
- 析构/`clear()`/重新赋值：拥有型 custom 调用 `ops->destroy`；移动后源为 `none`。
- `Udata` 桥接时源字符串/buffer 之后被修改或释放不影响负载；`to_udata()` 返回的内部指针仅在
  负载存活且未修改期间有效（与 `Udata` 借用语义一致）。
- 空指针/畸形范围/未知 `UdataType` 均安全降级（`none` 或 null 视图），不解引用非法地址。

## 3. API 速览

```cpp
#include "tree/tree_payload.h"

tree_payload p = tree_payload::make_string("hello");
tree_payload q = tree_payload::make_udata(udata);      // Udata -> payload
long long v;
if (p.to_int(v)) { /* ... */ }                          // 严格转换
double d = p.as_real();                                 // 宽松投影（不可表示时为 0）
int c = p.compare(q);                                   // 全序 <0/0/>0
if (p == q) { /* equal == (compare==0) */ }
unsigned long long h = p.hash();                        // 与相等一致
Udata out;
p.get_udata(out);                                       // payload -> Udata
std::string tag = p.type_tag();                         // "i64"/"udata.string"/"custom.point"...
std::string text = p.format();                          // 调试文本
```

自定义类型：

```cpp
struct Point { int x, y; };
int cmp(const void *a, size_t an, const void *b, size_t bn);
bool eq(const void *, size_t, const void *, size_t);
unsigned long long hsh(const void *, size_t);
bool to_text(const void *, size_t, std::string &);
bool from_text(const std::string &, void **, size_t &);
void *clone(const void *, size_t);
void destroy(void *, size_t);
static const tree_payload_ops point_ops = {
    "point", cmp, eq, hsh, to_text, from_text, clone, destroy
};
tree_payload borrowed = tree_payload::make_custom(&pt, sizeof(pt), &point_ops, false);
tree_payload owned = tree_payload::make_custom(new Point(pt), sizeof(Point), &point_ops, true);
```

- `ops->tag` 必须为 `[A-Za-z0-9_.-]{1,64}`（不能含 `:`），生命周期覆盖负载。
- `to_text/from_text` 在 G6 的 `tree-codec/2`/`tree-db/2` 中用于自定义负载序列化；`from_text`
  分配的内存必须可由 `destroy` 释放。
- 自定义类型若参与哈希/有序映射，`equal`/`compare`/`hash` 必须互相一致（推荐三者都提供）。

## 4. 与其他模块的关系（G1 起逐步落地）

| 轮次 | 模块 | 内容 |
| --- | --- | --- |
| G1 | `tree_payload` | 类型/ops/全序/哈希/Udata 桥/注册表/测试（本文件） |
| G2 | `tree_node` / `Ctree` | 节点 `payload` 成员、set/get/clear、Udata/void* 便捷接口、深拷贝与释放（已完成） |
| G3–G5 | `tree_generic` | traits、访问器/遍历/fold/transform、查找/相等/同构、加权 DP/路径聚合、HLD/LCT 权重投影（G3 遍历/visitor/traits/搜索/加权聚合/transform/filter；G4 相等/谓词/同构/哈希；G5 路径/DP/HLD/LCT 投影） |
| G6–G8 | codec / DB / CLI | `tree-codec/2`（G6）、`tree-db/2`（G7）、`get/set/clear/find-payload` 与自动 v2 CLI（G8 已落地） |
| G9–G11 | `tree_map` / `tree_generic` | `Ctree_map`+`Ctree_payload_map`（G9 核心、G10 迭代器/范围/高级键）；G11 泛化值变换/剪枝提升/zip/compare/规范结构哈希（`Ctree_generic`） |
| G12–G15 | 集成/测试/性能/加固 | `Udata` 32 类型一致性 + `Object*` 共享所有权/visitor（G12）；G13 payload 专项确定性 fuzz + ASan/UBSan/LSan；G14 五组基准 + `unordered_set` 优化；G15 `tree_map` 纳入 hardening（11 文件）+ `tree_map.h` 内部参数清理（全部已落地） |
| G16–G20 | 文档/示例/审计/回归/收尾 | G16 文档/KB/README/AGENTS/matrix 全量同步 + 可运行示例（`TREE_EXAMPLE pass=28`）；G17 已落地 CLI/demo payload 往返与 golden 刷新（88 命令/189 行）；G18 审计/objective 全量；G19 全回归；G20 收尾推送 |

旧 `Ctree_algo` 36 方法保持原语义；新泛化算法位于 `Ctree_generic`（G3+）。旧 `value`/`label` 路径
仍为默认回退：节点同时带旧字段与 `payload` 时，泛化算法按显式 traits → `payload` → 旧字段的顺序取值。

## 4.1 G2：节点/`Ctree` 集成

`tree_node` 新增值语义成员 `tree_payload payload`（与旧 `Udata data` 并存），接口：

```cpp
tree_node *n = tree.new_root(tree_payload::make_string("root"));
n->set_payload(tree_payload::make_udata(udata)); // Udata/u_data
n->set_user_data(&obj, &ops, sizeof(obj), false); // 借用 void* + ops
n->set_udata(udata);  n->get_udata(out);          // Udata 桥（类型/len 保留）
n->set_object_data(object); n->object_data();     // Object* 借用
n->user_data();                                    // 借用地址视图
n->clear_payload(); n->has_payload();
```

- 构造：`tree_node(payload, label[, type, property])` 支持左值深拷贝/右值移动；旧
  `tree_node(value,label,type,property)` 不变。
- `Ctree`：`new_node/new_root/new_child` 新增 `const tree_payload&` 与 `tree_payload&&` 重载；
  新节点仍由 `owned_nodes` 管理。`clone_subtree`/拷贝构造/赋值深拷贝 `payload`（拥有型 custom 走
  `ops->clone`，失败时该节点拷贝负载为 `none`、旧字段照常复制）。
- 生命周期：节点析构/`Ctree::remove_*`/`clear()` 释放自身负载（拥有型 custom 调 `ops->destroy`）；
  未入 `owned_nodes` 的外部节点（`+=`/`add_root`）永不被 `Ctree` 删除，其负载随外部节点生命周期；
  `Ctree::clear()` 仅解除外部子节点链接。
- 测试（`payload_main.cpp`，G1 阶段 261 → 当前 **710** 检查）：节点默认/旧构造、左值/右值构造、set/get/clear、
  Udata 标量/字符串/buffer 深拷贝与回读、void*/Object*/custom 借用与拥有、`set_user_data` 拒绝
  owned 裸指针/缺 clone、节点拷贝深克隆与析构、`Ctree` 拷贝独立/释放/外部节点保留、克隆失败回退。
- ASan/UBSan/LSan 通过（G1 阶段 `pass=261`；当前 `TREE_PAYLOAD pass=710 fail=0`，普通与 `--asan`）。

## 4.2 G3：`Ctree_generic` 泛化遍历与变换

任何 `tree_node` 树（旧字段或 `payload` 混合）都可用 `Ctree_generic` 运算。节点有效值 =
`node->payload`（非 `none`）否则旧 `value` 的 i64 负载；`tree_traits` 可覆盖
`compare_node/equal_node/hash_node/weight_node`（`ctx` 传入），优先级：显式 traits → `payload` → 旧字段
（`weight_of` 在 payload 非数值时回退旧 `value`）。

| API | 语义 |
| --- | --- |
| `value_of(node)` | 有效负载（payload 或旧 value）；null → none |
| `weight_of/compare_nodes/equal_nodes/hash_node` | traits 感知的节点值操作；null 节点有确定顺序/哈希 |
| `walk(root/Ctree/roots, order, visit, ctx, stats)` | 迭代先/中/后/层序；`tree_visit_continue/skip/stop`；返回 0/2/-1；`stats` 记录 visited/entered/skipped/repeated/max_depth/stopped/invalid |
| `walk_enter_leave(root/Ctree, enter, leave, ctx, stats)` | DFS enter 前/leave 后；enter skip 跳过子树仍 leave；enter stop 不 leave；leave stop 停止 |
| `Ctree_visitor` + OO `walk` 重载 | 面向对象访问器（`visit`/`enter`/`leave` 虚函数） |
| `find_if/count_if/any/all` | 先序、环安全；null 根：nullptr/0/false/true |
| `sum_weights/min_weight/max_weight` | 权重投影聚合；min/max 空树返回 false 且不改 out；sum 溢出按 64 位无符号回绕（无有符号 UB） |
| `transform_payloads(root/Ctree, fn, ctx, count)` | 先序原地替换 payload（move 语义，owned custom 不额外 clone）；false 时回调须不改 `value`，节点恢复原状态并停止；`count` 为成功数 |
| `filter_clone(root/Ctree, keep, ctx, out)` | 保留节点/子树深拷贝到 `out`（先清空）；被丢弃节点整棵子树丢弃；丢根→0；环/共享节点只克隆一次；保留旧字段与 payload |

遍历规则与边界：入根 parent=nullptr/depth=0，子索引为 `sub_node` 位置（null 子占位跳过）；中序仅限二叉树
（>2 子→invalid）；重复/环引用计入 `stats.repeated` 并跳过；20k 深链迭代安全；回调不得在遍历中修改拓扑。
`filter_clone` 输出节点由 `out` 拥有，`clear()` 释放其 payload；源树不被修改。

测试（`generic_main.cpp` + `generic_check.py`，G3 阶段 152 → 当前 **925** 检查）：四种顺序与 `Ctree_algo` 交叉、深度/父/索引、
skip/stop/invalid、中序非法度、环/共享/DAG、20k 深链、enter/leave 全事件序列、OO visitor、谓词/Udata/旧字段、
traits 权重/比较/相等/哈希、溢出回绕、transform 成功/失败/owned custom、filter_clone 结构/旧字段/自定义
payload 深拷贝/环/共享/forest；普通与 `--asan` 均 `TREE_GENERIC pass=925 fail=0`。

```bash
python3 ai/tree-class/validation/generic_check.py          # TREE_GENERIC pass=925 fail=0
python3 ai/tree-class/validation/generic_check.py --asan
```

## 4.3 G4：泛化相等、结构谓词、同构与哈希

匹配 flags（`TreeMatchFlags`，用于 `equal/content_hash/isomorphic*`）：`tree_match_values`（默认）、
`tree_match_labels`、`tree_match_type_property`、`tree_match_default`、`tree_match_all`；`0` 表示纯结构。
`data`/`node_id` 不参与匹配。所有完全性/同构/哈希函数要求输入良构（无 null 子、无环、无共享节点；与
`Ctree_iso` 一致：null 根或畸形 → false，不循环）；`equal(null,null)=true` 是唯一例外。节点值比较默认使用
有效 payload 的规范序/相等/哈希；`traits.compare_node/equal_node/hash_node` 可覆盖（`equal`/`is_bst`/
`is_symmetric` 用 `equal_nodes`/`compare_nodes`；`iso` 的值等价类按 `compare_nodes` 分组，`iso_hash` 用
`hash_node`，自定义等价时请同时提供一致的 `hash_node`）。O5 补充：`equal`/`is_symmetric` 用 `equal_node`，
而 `compare` 与 `iso*` 按 `compare_node`（或 payload 默认）排序/分组；自定义等价请提供一致的 `compare_node`+
`equal_node`+`hash_node`，否则 `compare==0`、`equal`、`content_hash` 可能不一致。`compare(Ctree,Ctree)` 会先校验
全部非空根（含公共前缀之外、根数更多一侧的尾随根），畸形森林返回 false 且 `out` 不变。

| API | 语义 |
| --- | --- |
| `is_binary_tree(root)` | 空树 true；每个节点 ≤2 个非空子节点、无环/共享；否则 false |
| `find_value(root, target)` | 先序首个有效值等于 target 的节点（payload 规范相等；环安全） |
| `equal(a,b,traits,flags)` | 有序结构相等 + flags 选中字段；`null==null` true；畸形 false |
| `is_bst(root,traits)` | 二叉树 + 中序严格递增（`compare_nodes < 0`，重复键失败）；空树 true |
| `is_symmetric(root,traits)` | 二叉树 + 按 payload/`equal_nodes` 的镜像对称；空树 true |
| `content_hash(root/Ctree,out,traits,flags)` | 有序结构指纹，与 `equal` 同 flags 一致（子序敏感）；Ctree 重载对非空根按序折叠，空森林稳定哈希，畸形根 false |
| `rooted_isomorphic(a,b,traits,flags)` | 有根无序树精确同构（AHU 规范子树 id 共享 intern map，无碰撞风险） |
| `isomorphic(a,b,traits,flags)` | 无根无序树精确同构（1/2 中心配对；与 `Ctree_iso` 语义一致） |
| `rooted_iso_hash(root,out,traits,flags)` / `iso_hash(root,out,traits,flags)` | 有根/无根无序结构 64-bit 指纹（与同构用途一致；碰撞可能，判定用精确 iso） |

O6 补充：`map_values`/`prune_clone`/`zip_values` 现复制旧字段 `data`（与 `filter_clone` 一致；`zip` 取 `a` 的
`data`）；`zip_values` 在调用 `fn` 前先验证两树良构并比较有序形状，形状不匹配时 `fn` 调用 0 次、输出清空。
`prune_clone` 保持旧 `value/type/property/data` 与 payload 深拷贝。

实现要点：等价类按 `compare_nodes` 排序分组（不依赖哈希）；`IsoKey = (value_class, label?, type/property?,
sorted child ids)` 在一个 map 内共享 id，因此有根/多中心/两树之间完全精确；无根中心用 O(n) 叶剥离；
`iso_hash` 对子哈希排序后折叠并对中心哈希排序折叠。全部迭代实现（深链安全），畸形输入拒绝。

测试（`generic_main.cpp` 增至 251 检查）：`equal` 跨 int/uint/real/Udata、label/type/property flags、
纯结构、顺序敏感、畸形/环/null；traits equal/hash；`find_value` Udata/字符串/数值等价/旧字段/环；
`is_bst` payload/旧字段/重复/无序/非二叉树/traits 按 label、`is_symmetric`、`is_binary_tree`；
`content_hash` 与 `equal` 一致、顺序/flag/森林/empty/畸形；`rooted_isomorphic`/`isomorphic` 顺序无关、
root 位置、路径/星形、Udata/自定义 payload、flags、畸形/null；随机 80 组旧树对 `Ctree_algo`
（is_bst/is_symmetric/equal）与 70 组×5 flags 对 `Ctree_iso`（rooted/unrooted iso）差分；哈希与 iso
一致性；普通与 `--asan` 均 `TREE_GENERIC pass=251 fail=0`。

## 4.4 G5：加权 DP、路径累加器与 HLD/LCT 权重投影

权重统一由 `weight_of(node, traits)`（traits → 数值 payload → 旧 `value`）投影；所有函数迭代实现、
要求良构树（null 子/环/共享 → false；聚合 out 不变）：

| API | 语义 |
| --- | --- |
| `path_nodes(root,a,b,out)` | `root` 定根、忽略 `parent`；`a..b` 含两端顺序（a→b）；单点/同点；未知/不可达/畸形 false；out 先清空 |
| `fold_path(root,a,b,fn,ctx,count)` | 任意累加器；`fn(ctx,node,index)` 返回 continue/skip/stop；stop 提前结束仍 true；非法返回/missing path false；`count` 处理数 |
| `path_sum/min/max(root,a,b,out,traits)` | 路径权重聚合；sum 按 64 位无符号回绕；min/max 普通有符号比较 |
| `max_path_sum(root,out,traits)` | 任意简单路径最大节点权和；空树 out=0 true；单节点可为负；迭代后序 DP；与 `Ctree_algo::max_path_sum` 旧值语义一致 |
| `tree_max_independent_set(root,out,traits)` | 最大权独立集（空集允许，结果 ≥0）；空树 0；与 `Ctree_algo` 一致 |
| `Ctree_hld::build(root, weight, ctx)` | payload 权重投影构建 HLD；默认 `build(root)` 仍读 `node->value`；路径/子树/点更新接口不变 |
| `Ctree_lct::set_weight_provider(fn, ctx)` | 懒登记时取 `fn(ctx,node)` 作为初始值；仅影响之后登记节点；`clear()` 保留 provider；拷贝/赋值复制 provider/ctx；`weight_provider()/weight_provider_ctx()` 查询 |

O6 补充：`sum_weights`/`min_weight`/`max_weight` 现也先验证良构（null 子/环/共享 → false 且 out 不变；sum 空根仍 0/true）；
`fold_path` 接受 `tree_visit_skip` 并按 continue 处理（计入 `count`）。

实现：`path_nodes` 先验证良构再建 parent map 求 LCA 并拼路径；`max_path_sum`/MIS 使用 `GenericGraph` 的
BFS 索引逆序（子节点索引恒大于父节点）迭代 DP；`wrap_add_ll` 用无符号加法避免有符号溢出 UB；20k 深链
（路径/DP/路径聚合）全部通过。HLD `build(root, weight, ctx)` 在初始位置权重处读取 provider；LCT `ensure`
在新建池节点时使用 provider。两者仍为 `long long` 数值聚合（任意大/复合数据类型可通过 traits 投影或
`fold_path` 自定义累加器实现）。

测试（`generic_main.cpp` 增至 332 检查）：path_nodes（祖先/兄弟/根/同点/未知/null/环）、fold_path
（完整/stop/非法/空回调/单点）、path_sum/min/max（含负值、traits 按 label、Udata、溢出回绕、失败保留 out）；
max_path_sum/MIS（known/null/单负/custom traits/label traits/Udata/畸形/20k 深链 iter）；随机 80 组旧树
DP 与 3200 次路径与 `Ctree_algo`/暴力差分；HLD provider（初始值、全对 5×5 路径聚合与暴力一致、subtree_sum、
path_add/point_set、重建、默认 build、provider ctx）；LCT provider（全对路径聚合与暴力一致、value_at、
copy 独立性/provider 保留、晚设置 provider 只影响新登记、clear 保留 provider、重新登记生效）；普通与
`--asan` 均 `TREE_GENERIC pass=332 fail=0`。

## 4.5 G6：`tree-codec/2` payload 序列化

`tree_payload_codec`（`tree_payload.h/.cpp`）提供单负载 `tag + text` 编解码；`Ctree_codec` 增 v2 API。

**token 格式**（tag 与 text 均无空白；`none` 列 `none -`）：

| 类型 | tag | text |
| --- | --- | --- |
| none/bool | `none`/`bool` | `-` / `0`,`1` |
| i64/u64 | `i64`/`u64` | 有符号/无符号十进制（严格范围） |
| f64 | `f64` | 16 位小写十六进制 IEEE-754 binary64 位型（精确保 NaN/-0） |
| string/bytes | `string`/`bytes` | 空 `-`；否则偶数位十六进制字节 |
| custom | `custom.<ops tag>` | 空文本 `-`；否则 `ops->to_text` 字节的十六进制 |
| Udata | `udata.<type>` | `<len>:<data>`；data：整数/布尔/wchar 十进制，float/double 位型十六进制，string/buffer 为 `-`（null）/`.`（空）/十六进制；len 精确保留 |

- 限制：tag ≤128 字节（custom tag 本体 ≤64 且匹配 `[A-Za-z0-9_.-]`）；text token ≤1 MiB；Udata len ≤1,000,000。
  O7 补充：`decode`/`decode_v2`/`decode_auto` 的 `max_nodes` 现被钳制到硬上限 1,000,000（调用方只能降低、不能
  提高）；超过硬上限的 `roots`/`child_count` 声明在解析阶段即报 `bad roots`/`invalid child count`。v1/v2 全矩阵
  边界（LLONG/INT 极值、二进制 label、大写 hex、tab、CRLF/空行、畸形字段与原子清空）回归见 `robustness`。
- 运行时负载显式拒绝：`wstring`、`pointer`、`object`、`udata.wstring`、`udata.voidp` 与全部类型化指针数组；
  custom 编码需 `to_text`，解码需 registry 解析且 ops 具 `from_text`+`clone`+`destroy`。
- `tree-codec/2` 行格式：`node <value> <type> <property> <child_count> <label_hex_or_-> <payload_tag> <payload_text>`
  （8 字段；先序；`roots`/结构/嵌套/节点上限规则与 v1 相同；仍不序列化 `data` 与 `node_id`）。
- `Ctree_codec::format_v2()` = `"tree-codec/2"`；`encode_v2(root/Ctree)`（始终 v2；payload 不可序列化/超限→
  false 且 out 清空）；`decode_v2(text,out,err,max_nodes,registry)`（严格 8 字段、先清空 out、失败清空并记录
  短原因）；`decode_auto(text,out,err,max_nodes,registry)`（按首非空行 `tree-codec/1`/`tree-codec/2` 分派；
  其它 header → `bad header`）；v1 `format/encode/decode` 字节不变且保持 v1-only（v1 decode 拒绝 v2，
  v2 decode 拒绝 v1）。
- 测试（`payload_main.cpp` 261→365，`generic_main.cpp` 332→395）：payload token 全类型（含 Udata 全部可序列化
  标量/串/缓冲、len/null/empty、custom registry/缺失回调/坏 token/范围/极限）、v2 丰富树往返（含 owned custom、
  Udata、legacy 节点、label/type/property 保留、re-encode 规范化、`equal(match_all)`）、v1/v2 互斥与
  `decode_auto`、空森林、畸形字段/头/payload/根/子/节点上限/空白、CRLF/空行、2000 深链、运行时负载拒绝；
  普通与 `--asan` 均 `TREE_PAYLOAD pass=710`、`TREE_GENERIC pass=395`。

## 4.6 G7：`tree-db/2` payload 持久化

`Ctree_db` 每个节点/记录现在持有 `tree_payload payload`（旧节点为 none），新增 API：

| API | 语义 |
| --- | --- |
| `add_node/add_root/add_child(parent?, payload, label?, type?, property?)` | payload 重载（const&/&&）：新节点旧 `value=0`，payload 拷入/移入 store；label/type/property/索引语义同旧 |
| `set_payload(id, payload)` / `get_payload(id, out)` / `payload_of(id)` / `clear_payload(id)` | 替换/读取（get 返回拷贝）/指针查看（未知 nullptr）/清空；未知 id 返回 false |
| `Ctree_db_node.payload` | `get_node` 返回 payload 拷贝（不别名 store） |
| `serialize`（`tree-db/1`） | 保持 v1 字节格式；若 store 含任何非 none payload → 清空 out 并返回 false（禁止静默丢数据） |
| `serialize_v2`（`tree-db/2`） | 始终 v2：`node <id> <parent> <value> <type> <property> <label> <payload_tag> <payload_text>`；先序；payload 经 `tree_payload_codec`；不可序列化/超限→清空 out false |
| `deserialize_v2(text,err,max_nodes,registry)` | 严格 9 字段 + payload 解码；custom 需 registry；原子（临时 store，失败保留原 store）；短原因含行号与 payload 原因 |
| `deserialize_auto(text,err,max_nodes,registry)` | 按首非空行 `tree-db/1`→`deserialize`、`tree-db/2`→`deserialize_v2`；其它 `bad header`；两者均原子 |
| `save_file` / `load_file(path,err,registry)` | save 自动：含 payload 写 v2，否则仍写 v1；load 自动识别并透传 registry；原子 temp+fsync+rename 不变 |
| 旧 `update_node/set_value/set_label` | 仅改旧字段/索引，**保留 payload**；DB 拷贝/赋值深拷贝 payload（owned custom 走 clone） |

O8 补充：DB 拷贝赋值改为 copy-and-swap（`swap_state`，深拷贝失败时旧 store 不变）；`add_node` 与
`deserialize`/`deserialize_v2` 用 `emplace` 移入 Node（避免 payload/label 额外拷贝），成功反序列化直接
swap 已验证的临时 store（不再二次深拷贝整个 DB）；`save_file` 的独占临时文件在 `fdopen` 失败路径也删除
临时文件。解码接受任意“父先于子”的节点顺序（不要求连续先序），序列化始终输出规范先序；`next_id` 载入时
重建为 `max id + 1`（移除最高 id 后重新载入可能复用该 id，属已记录语义）。硬上限 `max_nodes` 恒钳制到
1,000,000。测试（`generic_main.cpp` 395→480）：空 store v1/v2/auto、v1/v2 互斥与 `bad header`；payload
增删改查/未知 id/record 拷贝/get_node 拷贝/payload_of/clear；legacy 更新保留 payload；DB 拷贝/赋值独立；
9 节点富树 v2 往返（legacy + int/bool/uint/real/string/bytes/Udata(null)/owned custom、字段/父子/索引/next_id、
canonical 重编码）；v1 serialize 拒绝含 payload、pointer 运行时 payload 在内存可用但 v2/save 失败；缺 registry
失败原子与错误信息；auto v1/v2；畸形 v2（字段/标签/文本/payload/上限/空白/CRLF/空行）；save/load 自动
v1/v2 头与 registry、覆盖、空路径；普通与 `--asan` 均 `TREE_GENERIC pass=925 fail=0`。

## 4.7 G8：CLI payload 命令与 v1/v2 自动切换

`Ctree` CLI（`tree_action.h/.i`、`tree.cpp`）在 G8 从 29 actions / 31 words 扩为 **33 actions / 35 words**：

| 命令 | 语义 |
| --- | --- |
| `get-payload <id>` | 输出 `id=<id> tag=<tag> text=<token>`；`none` 为 `none -`；运行时负载（pointer/object/wstring 等）报不可序列化 |
| `set-payload <id> <tag> <text>` | 用 `tree_payload_codec::decode` 解析 token 并写入；不改旧 value/label/type/property；内置 registry 支持 `custom.point`（`x,y` 文本的 hex token，如 `312c32`=1,2）；未知 id/坏 token/未知 custom 报错 |
| `clear-payload <id>` | 清空 payload 为 none（旧字段不变） |
| `find-payload <tag> <text>` | 解码目标后按 payload 规范相等查找并升序打印 ids；`none -` 查无负载节点；数值等价（i64/u64/udata.int）可命中 |

自动格式与兼容：
- `dump`：库内存在非 none payload → `tree-db/2`（9 列），否则保持 `tree-db/1`（字节不变）。
- `export`：自动 v1/v2（`save_file`）；`import`/`--file` 载入走 `deserialize_auto`，v2 custom 用内置 registry。
- `to-codec`：DB→Ctree 保留 payload 与旧 value/type/property/label；含 payload 写 `tree-codec/2`，否则 v1；
  `from-codec` 用 `decode_auto` + 内置 registry，DB 重建保留 payload 与旧字段（id 按 CLI 既有“先根后子”规则重排）。
- `update/set-value/set-label` 保留 payload；`get` 仍输出旧字段；`clear-payload` 全部清空后 `dump` 回 v1。
- 限制：CLI 内置 registry 仅 `point`；其它 custom tag 的 DB/codec 文件在 CLI 中报未知 custom；完整自定义
  类型请用 C++ API 传入自己的 `tree_payload_registry`。
- O9 补充：CLI 数字参数严格（可选负号+十进制数字；拒绝前导空白/`+`/尾随/十六进制/下划线）；`custom.point`
  文本严格 `-?digits,-?digits`（32-bit 范围、必须恰好一个逗号、无空白/尾随/NUL，前导零规范化为十进制）；
  无参命令 `init/roots/count/validate/dump/demo` 拒绝多余位置参数；`--recursive/-r` 仅 `remove` 接受；`to-codec`
  使用同目录独占临时文件 + 完整写入 + `fflush`/`fsync`/`fclose` + `rename` 原子替换（不跟随目标符号链接、
  失败不截断已有目标、不残留临时文件）。

测试：`actions_check` 校验 33 BITn/35 words/33 HELP/锚点/`do_action`；`cli_smoke.py` 228→**393 检查**新增
payload 命令（i64/u64/string/custom.point/udata.int、数值等价、none、未知 id/坏 token/未知 custom、旧字段
保 payload）、自动 v2 dump/export/import/to-codec/from-codec 与 id 重排、未知 custom 文件失败保留目标、
清空全部 payload 回 v1；O9 增补严格数字/point 解析、无参多参、recursive 作用域、原子 to-codec 符号链接/
无残留/目录失败测试；普通 `TREE_CLI pass=393 fail=0`。

## 4.8 G9：泛化有序映射 `Ctree_map<K,V,Cmp>` 与运行时 `Ctree_payload_map`

新增 `src/tree/tree_map.h/.cpp`（伞形 `tree.h` 已包含）：

**`Ctree_map<Key, Value, Compare = std::less<Key>>`（header-only，AVL）**
- 每个节点 `key/value/height/size/left/right/parent`；每次变更后 AVL 平衡，insert/erase/find/kth/rank O(log n)
  最坏；`clear`/`find`/有序查询/`validate` 迭代实现；递归仅用于 O(log n) 高度路径与深拷贝。
- 核心 API：`insert(const&)`/`insert(&&)`（重复键返回 false 保留旧值）、`insert_or_assign`（新键 true/替换 false）、
  `erase`、`contains`、`find`（指针，变更/清空前有效）、`get`（拷贝）、`operator[]`（缺失插 `Value()`）、
  `count`、`size/height/empty`、`min/max`、`floor/ceil`（按 Compare 的 ≤/≥）、`predecessor/successor`（严格 </>）、
  `kth`（0-based）、`rank`（严格小于个数）、`inorder/inorder_keys/inorder_values`、`validate`、`clear`、`swap`、
  深拷贝/赋值/移动语义；比较器随 map 复制（`std::greater` 等可反序）。
- `validate()` 迭代检查 BST 严格边界、AVL 平衡、存储 height/size、父指针、环/共享节点、重复键与节点计数；
  即使手工破坏 `root` 也安全返回 false。失败查询不写 out。

**`Ctree_payload_map`（`Object` 子类，运行时键值均为 `tree_payload`）**
- 默认键序为 payload 规范全序（int/uint/real/Udata 数值等价；string < wstring < bytes < pointer < object <
  custom 等）；可传 `tree_payload_key_cmp cmp + ctx` 覆盖（如 Object.name、指针目标值、custom 字段）。
- API 镜像 `Ctree_map`：`insert/insert_or_assign`（&/&&）、`erase/contains/get_value/find_value/operator[]/
  count/empty/size/height/min/max/floor/ceil/predecessor/successor/kth/rank/inorder(_keys/_values)/validate/clear`；
  另 `key_comparator()/key_comparator_ctx()`；`get_value` 避开 `Object::get(void*)` 隐藏。
- 键/值独立持有 payload 拷贝（owned custom 走 clone；borrowed raw pointer 保持借用语义）；`find_value` 返回
  可写指针（改值不影响键序）；未知键/失败查询失败且保留 out。

测试（`generic_main.cpp` 480 → **668**；`TREE_GENERIC pass=925 fail=0` 普通 + ASan/UBSan/LSan）：
- `Ctree_map`：空/基本增删改查/重复/`operator[]`/min/max/floor/ceil/pred/succ/kth/rank/inorder/失败保 out；
  1..31 有序插入 AVL 高度界与全删；降序比较器（inorder/kth/rank/pred/succ/floor/ceil）；string 键；
  Point 键/值（自定义比较器）；拷贝/赋值/移动/自赋值；手工破坏 height/size/parent/顺序/环/共享节点后
  `validate` 均拒绝并可修复；5000 次随机操作对 `std::map<long long,long long>` 差分（每 5 步 validate/inorder/
  高度界，每 500 步拷贝独立性）。
- `Ctree_payload_map`：int/uint/Udata 键等价与跨类型 floor/get/erase；string/Udata 串/bytes 区分；owned/borrowed
  custom 键值、更新与拷贝独立；混合规范序（int<string<bytes<custom）；pointer 默认地址键 + pointee 值比较器；
  Object.name 比较器；custom Point 按 (y,x) 比较器；`find_value` 改值；copy/move/self-assign/clear/失败保 out；
  3000 次随机操作（三种数值键形式）对 `std::map<long long,std::string>` 差分并周期性 validate/inorder/高度界/拷贝。

## 4.9 G10：映射迭代器、范围查询与 payload 高级键

**`Ctree_map` 双向迭代器（`iterator` / `const_iterator`）**
- 解引用代理：`it->first`/`it->key` 为 `const Key&`（键只读，不能破坏顺序）；`it->second`/`it->value`
  为非 const 迭代器下的 `Value&`（const 迭代器为 `const Value&`），修改值不影响键序；`(*it).second` 等同。
  代理带 `operator->` 使 `it->first` 可用；`std::distance` 等迭代器 traits 可用。
- `begin/end/cbegin/cend`（begin 为最小节点，end 为空哨兵；`--end()` 到最大节点；`++end()`/`--begin()`
  未定义但内存安全）；`++/--` 前/后缀、`iter→const_iterator` 转换、跨 const 比较。
- 查询：`lower_bound/upper_bound/equal_range`（按 Compare 顺序）、`find_it`、`range(lo,hi)`（闭区间，
  `hi<lo` 为空）、`range_count(lo,hi)`。
- 修改：`erase(iterator)`（返回后继）、`erase(const_iterator)`、`erase(first,last)`（返回 last）、
  `erase(end())` 安全、空范围无操作。
- 稳定性：AVL 旋转不搬节点；对其它节点的 insert/erase 不使已有迭代器失效；仅被删节点的迭代器失效；
  map 拷贝/移动/销毁后旧迭代器不再保证有效。

**`Ctree_payload_map` 迭代器/范围**：`iterator`/`const_iterator` 直接复用 `Ctree_map`（键值均为
`tree_payload`）；`begin/end/cbegin/cend/lower_bound/upper_bound/equal_range/find_it/range/range_count/
erase(iterator/const_iterator/range)`；跨 int/uint/Udata 键形式查询。

**payload 高级键测试**：数值等价（int/uint/real/Udata double/llong 同键、ULLONG_MAX 极大键、负值）；
Udata string/null/empty/native string 与 Udata buffer/null/empty/native bytes；wstring 键；类型化指针数组
`UdataType::int_ip` 键；none/bool/int/string/bytes/wstring/pointer/object/custom 混合键严格递增；Object 名称
比较器+ctx（反序、同名不同对象按地址区分、拷贝保持 ctx）；指针目标值比较器+ctx（反序、move 保持 ctx）；
owned/borrowed custom 键查找/删除/拷贝生命周期。

测试（`generic_main.cpp` 668 → **786**；`TREE_GENERIC pass=925 fail=0` 普通 + ASan/UBSan/LSan）：
- `Ctree_map`：前后向遍历/const/转换/后缀/值修改/`find_it`/边界/equal_range/range/range_count/越界空范围/
  迭代器跨插入删除稳定；按下标删除与范围删除、const 删除、清空；降序比较器迭代语义（lb/ub/equal_range/
  range/erase）；string 键范围；**2000 次随机操作对 `std::map` 的迭代器差分**（随机按迭代器删除并核对
  后继、find_it/lb/ub、range/range_count、整表/反向遍历、周期性 validate）。
- `Ctree_payload_map`：5 键遍历/反向/const/改值/跨 int/uint/Udata 边界/equal_range/range/稳定迭代器/
  erase(iterator)/erase(range)/erase(const)/清空；**1500 次随机迭代器差分**（三种数值键、按迭代器删除与
  后继核对、find_it/lb、range/range_count、整表遍历、周期性 validate）；数值/Udata/wstring/typed-array/
  混合键/Object+ctx/pointer+ctx/owned-borrowed 生命周期。

## 4.10 G11：泛化值变换、剪枝提升、zip、compare 与规范结构哈希

`Ctree_generic` 新增 5 个 API（唯一方法名 34 → **39**；全部迭代实现、深链安全）：

| API | 语义 |
| --- | --- |
| `map_values(root/Ctree, tree_value_fn fn, ctx, out)` | 深克隆有序结构，保留标签/type/property/旧 value；每个节点 payload 由 `fn(ctx,src,out)` 生成（回调可看 `value_of`）；null 根/空森林→空 out true；畸形（null 子/环/共享）或回调 false→清空 out false；森林共享根只克隆一次 |
| `prune_clone(root/Ctree, tree_filter_fn keep, ctx, out)` | 保留 `keep=true` 节点；被删节点的保留后代**提升**到最近保留祖先（无则成根），顺序保持；深拷贝 payload/旧字段；返回保留数（null 根/空森林/null keep 返回 0 并清空 out）；环/共享只访问一次，null 子跳过；迭代 |
| `zip_values(a, b, tree_zip_fn fn, ctx, out)` | 要求 a/b 有序形状一致（逐节点 child_count 相同）；每节点值 = `fn(ctx, value_of(a), value_of(b))`，标签/type/property/旧 value 取自 a；两侧 null→空 out true；单侧 null/形状不符/畸形/回调 false→清空 out false |
| `compare(a, b, int &out, traits, flags)` | 有序树字典序：逐节点依次比较值（flags）、label（flags）、type/property（flags）、child_count、子节点（按序）；null==null→0、null<非空（非空侧仍校验）；畸形→false 且 out 不变；forest 重载按根序再根数；`out==0` 当且仅当同 flags 的 `equal` 成立 |
| `canonical_hash(root/Ctree, out, traits, flags)` | 根无序规范结构哈希（等价于 `rooted_iso_hash`，子序无关、metadata 按 flags）；森林重载对非空根哈希排序折叠（根序无关、跳过 null 根、空森林稳定哈希）；畸形 false；迭代 |

测试（`generic_main.cpp` 786 → **872**，普通 + ASan/UBSan/LSan：`TREE_GENERIC pass=925 fail=0`）：
- `map_values`：describe 覆盖 int/string/Udata/custom/legacy 且逐节点核对标签/type/property/旧 value/新 payload；数值+legacy+Udata 增量；回调失败/恒失败/null 回调/非数值失败清空；null 根；数值/字符串/`Udata` 森林；null 子/环拒绝；20k 深链。
- `prune_clone`：根提升（4 根/5 节点，顺序 keep1..keep4）、保留父下子提升（[keep1,keep2,keep3]）、keep all 等价 base（owned custom/Udata/string/legacy 深拷贝）、keep none、null 参数、森林根提升、环/共享安全、null 子跳过；**50 组随机树 vs 递归暴力提升差分**；20k 深链保留偶数（10k 节点）。
- `zip_values`：字符串/混合 join 与数值 sum（metadata/旧 value 取自 a、标签子序）、形状不符/回调 abort/null/null 回调/畸形/环拒绝、交换子值验证顺序、5000 深链自 zip。
- `compare`：相等/克隆/纯结构、值/label/type/property flags、子序、child_count、null 语义、畸形保 out、traits 比较器、森林根序/根数、**60 组随机 compare==equal(all) 与反对称**、6 树传递性、20k 深链等/差。
- `canonical_hash`：根哈希==`rooted_iso_hash`、子序无关、labels/type flags、trait hash、null/环拒绝；森林根序无关/空森林稳定/值差异；与 `rooted_isomorphic` 语义一致。

## 4.11 G12：`Udata` 32 类型一致性 + `Object*` 共享所有权与 visitor

**Udata 32 类型 conformance**
- 新公开助手：`udata_type_count()`（32）、`udata_type_at(i)`（越界返回 none）、`udata_type_is_numeric`（14：bool/整数/浮点）、
  `udata_type_is_typed_pointer`（13 个类型化指针数组）、`udata_type_is_codec_serializable`（16：14 数值 + string + buffer）。
  `udata_type_name/from_name/valid` 覆盖全部 32 个名字（none + 31 payload 类型），越界返回 `"invalid"`。
- `tree_payload` 的 Udata 桥：全部 32 类型逐一验证 `make_udata` 类型/len/tag/format/get_udata 往返、拷贝/移动/赋值、
  等价变体相等与哈希一致、变化变体严格全序、codec 可序列化类型（16）token 往返（保留 len 与 null/empty 区分）、
  运行时类型（wstring/void_p/13 指针数组）显式拒绝；null string/wstring/buffer/void_p/指针数组语义与异常 buffer 范围
  （start>end 或单侧 null → 视为 null，不解引用）覆盖；13 个指针数组按元素内容比较/哈希（同内容不同地址相等）。
- 测试（`payload_main.cpp` 365 → **710**）：32 类型循环 + 每类型 11+ 项断言，null/畸形/invalid enum 边界；普通与
  ASan/UBSan/LSan：`TREE_PAYLOAD pass=710 fail=0`。

**`Object*` 共享所有权**
- `tree_payload::make_owned_object(Object*)` / `make_object(Object*, bool)`：owned object 经 `std::shared_ptr<Object>`
  控制块共享拥有（自定义 deleter 虚删除）；拷贝/赋值/入库/入树分享同一对象身份且不深拷贝；**最后一个** payload
  拷贝析构/清空时删除对象；借用 object（`make_object(obj)`）永不被删除；null object 不取得所有权。
  move 转移；`format()` 对 owned 显示 `object(owned,0x...)`（借用仍 `object(0x...)`）；`is_owned()`/`object()`/`get_udata`
  可用；object 负载仍为运行时负载（codec/DB v2 拒绝）；`compare`/`hash` 按对象地址（owned 与借用同一对象相等）。
- 生命周期覆盖：payload 拷贝/赋值/移动/clear、`tree_node` set/replace/clear、`Ctree` 拷贝/清空、`filter_clone`/
  `prune_clone`/`map_values`/`zip_values`、`Ctree_db`（内存态 + 拷贝，v2 序列化失败）、`Ctree_payload_map` 键值、
  `Ctree_map` 值；ASan/LSan 验证零泄漏/零 double-free。

**Visitor 集成**
- `Ctree_visitor` 新虚钩子 `visit_object(node, Object *object, bool owned, depth, parent, index)`；默认 continue。
- 新 `Ctree_generic::walk_objects(root/Ctree, order, visitor, stats)` 与回调重载
  `walk_objects(root/Ctree, order, tree_object_visit_fn fn, ctx, stats)`：按指定 order 遍历整棵树，但只把
  `payload.kind()==object` 的节点分派给 object 钩子（非 object 节点直接 continue 继续子树）；返回语义与 `walk`
  一致（skip 跳过该 object 节点子树、stop 停止、其它值 invalid）；`stats` 仍统计全部节点；迭代、环/共享安全；
  forest 重载根 `index` 为根在森林中的序号（G12 同时修正 walk 森林根 index 语义）；`walk_objects` 不调用 `visit()`。
- 测试（`generic_main.cpp` 872 → **925**）：preorder/postorder 对象分派顺序与 node/object/owned/depth/parent/index
  字段、null object 节点、borrowed/owned 混合、visitor `visit_calls==0`、回调重载、forest 顺序/根 index/深度、
  skip/stop/invalid/bad order/null callback、stats；对象负载经 `find_if`/`equal`/`compare`/`hash_node`/
  `canonical_hash`/`map_values`/`filter_clone`/`prune_clone`/`zip_values`/walk_objects 后的身份与所有权；
  `Ctree`/`tree_node`/DB/payload map/`Ctree_map` 生命周期计数；普通与 ASan/UBSan/LSan：
  `TREE_GENERIC pass=925 fail=0`。

## 4.12 G13：Payload 专项确定性 fuzz + ASan/UBSan/LSan 门禁

新增 `ai/tree-class/validation/payload_fuzz_main.cpp` + `payload_fuzz_check.py`（不加入 src 计数）：

- 默认普通 `seeds=6 steps=250` → **`TREE_PAYLOAD_FUZZ pass=95520 fail=0`**；ASan/UBSan/LSan
  `seeds=3 steps=80` → **`pass=15234 fail=0`**；`seeds=2 steps=30` 两次 stdout 完全一致（确定性）。
- 每步六组：
  1. payload 不变量（随机全类型含 32 Udata/custom text ops/object/pointer）：copy/move/assign、hash/format、
     codec 往返+再编码规范化/运行时拒绝、两两 compare 反对称/equal⇔0/hash 一致、int↔Udata 数值等价；
  2. tree-codec/2：随机树 v2 往返/equal(all)/decode_auto/再编码一致；1–3 字节变异后失败清空或合法可重编码；
     随机垃圾拒绝；
  3. tree-db/2：随机 DB v2 往返/再编码/payload 相等；变异/auto 变异成功 validate、失败原子保留；垃圾原子失败；
  4. generic：随机树 copy/`map_values` identity/`filter_clone`/`prune_clone` keep-all/`zip_values` pick-a 均
     equal(all)、compare/canonical_hash==rooted_iso_hash、兄弟交换结构 iso；`Ctree_map` 20 步与
     `Ctree_payload_map` 16 步（int/uint/Udata 键）对 `std::map` 随机差分；
  5. 生命周期：owned custom（alloc/free 计数）与 owned `FuzzObj`（alive 计数）经 Ctree/DB/payload map/
     `Ctree_map` 拷贝/清空/`map_values` 后每步平衡；
  6. 变异/边界：随机 tag/text 解 payload、垃圾解 codec/DB（原子）、随机 Udata 一致性。
- 所有随机种子确定；失败最多打印前 25 条；ASan 设置 `ASAN_OPTIONS=detect_leaks=1:abort_on_error=1`、
  `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`。缺陷：ASan 曾捕获测试外无泄漏；本套件运行零泄漏/零 UB。

## 4.13 G14：Payload/Map/泛化算法/Codec v2 基准与优化

**benchmark 扩展（`bench_main.cpp`，187 → 219 检查）**
- 新增五组（`m = n/10` 上限 20000；map `m = n/5` 上限 30000；n=50k 时 m=5000 / map=10000）：
  1. `payload_family`：混合 int/string/Udata int/Udata string/real/bytes/owned custom 的构建、拷贝+hash、排序、
     全量 codec 往返+再编码规范化（6 checks；n=50k total 16ms）；
  2. `payload_map`：混合 int/Udata 键 `Ctree_payload_map` 对 `std::map` 随机顺序 insert/find/erase、inorder、
     缺失键、value 抽查（6 checks；61ms）；
  3. `template_map`：`Ctree_map<long long,long long>` 与 `Ctree_map<long long,tree_payload>` 随机操作（3 checks；41ms）；
  4. `generic_payload_ops`：5000 节点平衡负载树的 `map_values` identity、`filter_clone`/`prune_clone` keep-all、
     `zip_values` pick-a、`compare`、`walk`、`canonical_hash`/`rooted_iso_hash`（9 checks；85ms）；
  5. `payload_codec_db`：5000 节点 custom/Udata/string/int 树的 v2 编解码/再编码 + DB 构建/序列化/反序列化/校验/
     再编码（8 checks；84ms）。
- 结果：`TREE_BENCH pass=219 fail=0 n=50000 total_ms=2490`（G19 复测；2350–2950 load-dependent；新五组约 290ms）；
  `--quick` n=10000 ≈ 427ms；确定性正确性为主，不设硬性时间阈值。

**优化（输出语义与哈希值不变）**
- `tree_generic.cpp`：`validate_shape` 去重改为 `std::unordered_set`；`GenericGraph` 删除未使用的
  `std::map<const tree_node*,size_t> index`，`build_generic_graph` 用局部 `unordered_set` 检测重复/环。
  equal/compare/map_values/filter_clone/prune_clone/rooted_iso/isomorphic/canonical_hash 共用的形状校验与图构建
  从 O(n log n) 降为均摊 O(1)。5000 节点 payload 树 `canonical_hash` 实测 9.0ms → **5.5ms（约 -39%）**；
  generic 925 检查、payload fuzz 95,520 检查、smoke 68,077 检查确认结果/哈希不变。
- benchmark `payload_map` find 改为单次 `find_value` + 抽查（原为双查+每键构造期望字符串），find 21.6→10.8ms。
- 未改动树/哈希算法语义；`TREE_BENCH` 仍是正确性+规模行为基准，不承诺绝对性能。

## 4.14 G15：严格告警/可移植性加固（`tree_map` 纳入 hardening）

- `hardening_check.py` 的 `HARDEN_FILES` 由 10 增至 **11**（O17 后扩至全部 29 个 cpp，win_branch=ok），加入 `tree_map.cpp`（同时严格编译 `tree_map.h` 及其
  `tree_payload` 键/值实例化）：
  `hardening_check=ok files=11 warnings=0 m32=skipped source_audit=ok`（G15 时）；O17 后为 `files=29 ... win_branch=ok`；`-Wpedantic -Wconversion
  -Wsign-conversion -Wshadow -Werror` 零告警。
- `tree_map.h` 清理：四个内部递归 helper（`insert_rec`、`insert_move_rec`、`insert_or_assign_rec`、
  `insert_or_assign_move_rec`）移除未使用的 `parent` 形参；四个公开 `insert/insert_or_assign` 去掉重复的
  `root==nullptr` 分支与中间 `nr`，统一 `root = helper(root, ...); root->parent = nullptr`。行为不变
  （generic 925/0、payload fuzz 均匀 95,520/0 复验）；`tree_map.cpp` 在**不**带 `-Wno-unused-parameter` 时也零告警。
- 源码/可移植性：全 `src/tree` 审计无 `#ifdef`、无 `atoi/atol/system/popen`、无裸 32 位 `long` 数据；`tree_map`
  使用 `size_t`/`int` 高度、模板 `Key/Value/Compare`，无平台宽度假设；`portability64_audit.py --check`
  `errors=0 warnings=1`（唯一 warning 为既有 `src/uri/uri_query.cpp:40`，与 tree 无关）。
- 计数：`src/tree` 25,995 → **25,963 行**（G15 时点，−32；61 文件/29 cpp）；codebase-map 256,941 行；VS 7643/7486 不变；O12 后 26,994 行；O13–O15 保持 26,994 行；O16 后 27,017 行；O17 后当前 27,030 行（见 08 文档）。
- 回归：hardening 29/0（O17）；generic 925/0；payload fuzz 95,520/0 + determinism；smoke 68,077/0；payload 710/0；
  CLI 303/0；actions 33/35；demo 52；bench 219/0；objective 254；matrix `files=29 components=29 algo=36
  generic_methods=40 cli=33/35 vs=7643/7486`。

## 4.15 G16：文档/KB/矩阵全面同步 + 可运行示例

- 新增可运行示例 **`ai/tree-class/examples/generic_payload_demo.cpp`**（约 510 行）与
  **`ai/tree-class/validation/examples_check.py`**：以 stub Object + 全部 `src/tree/*.cpp` 构建（31 sources），
  连续运行两次要求输出完全一致，并逐条校验 27 个必需步骤；结果 **`TREE_EXAMPLE pass=28 fail=0`**，
  确定性 ok，`tree example validation: PASS`。示例覆盖：
  1. 原生 payload 种类 + int↔Udata 数值等价、format/type_tag/hash；
  2. Udata 32 类型助手、类型化指针数组内容相等、运行时负载拒绝、Udata string codec 往返；
  3. owned custom Point 的 clone/compare/hash 与 text codec+registry；
  4. owned/borrowed/null `Object*` 挂载、`walk_objects` visitor 分派、Ctree 拷贝共享、清空析构计数；
  5. mixed payload 树的 equal/compare/canonical_hash/rooted_iso_hash/isomorphic、map_values/filter_clone/
     prune_clone/zip_values、walk 计数、find_value+sum_weights；
  6. `Ctree_map` 迭代器/lower_bound/range；`Ctree_payload_map` insert_or_assign（返回值约定：替换已有键
     返回 false）/lower_bound/range_count/erase/inorder；
  7. tree-codec/2 encode/decode_v2/decode_auto + 再编码一致（含 custom/Udata）；
  8. tree-db/2 payload 重载、serialize_v2/deserialize_auto、payload 相等与再编码一致；
  9. 末尾校验 custom alloc/free 与 Object alive 平衡。
- 文档一致性清理：修正 02 的陈旧 bench 行（187→219/≈2490ms）、06 审计报告的 legacy 数字与 G1–G16 证据、
  KB47/KB README/ai README/tree README 的重复/过期 bench/hardening 项、07 §6 验证命令；更新
  `tree_matrix.json`（snapshot 2026-12-30、`example_checks=28`、`examples_check.py` validation、gates、
  Ctree 33/35 actions、tree_payload/Ctree_generic/Ctree_map 摘要）并重生成 05。
- 计数：`src/tree` 仍 61 文件 / 27,030 行；example 属验证资产不计入；VS 7643/7486 不变；codebase 256,941 行。
- 回归：examples 28/0（determinism）；matrix docs=ok；objective 254；其余不受影响。

## 4.16 G17：CLI/demo payload 往返与 golden 刷新

- `doc/tree/demo/run_demo.sh` 在原有 52 条命令（v1 持久化/查询/算法/错误路径/导出导入/codec 桥/内置 demo）
  之后新增 **36 条 payload 往返命令**（`pay.db`），总 **88 条命令 / 189 行 golden**：
  - 建 3 节点（root/child/uchild），`set-payload` 写入 `i64 42`、`custom.point 312c32`（"1,2"）、
    `udata.int 2:9`；`get-payload` 回读 `id=<id> tag=<tag> text=<token>`；
    `find-payload` 三类查找（i64 → 1、custom.point → 2、udata.int → 3）；
  - `u64`/`i64` 数值等价（写 `u64 42` 后 `find-payload i64 42` 命中 1）；恢复 `i64 42`；
  - `clear-payload 3` → `get-payload` 输出 `none -`、`find-payload none -` 命中 3，再恢复 `udata.int 2:9`；
  - 错误路径：`set-payload ... custom.unknown ...` → `error: unknown custom payload tag`；
    `get-payload 99` → `error: unknown id`；
  - `count`/`validate`；`dump` 自动输出 **`tree-db/2`**（9 列）；
  - `export pay.db.bin` → `import ... --file pay2.db` → `get-payload` 保真；
  - `to-codec pay.tree` → `from-codec ... --file pay3.db` → `get-payload`/`find-payload`/`validate` 保真。
- `demo_check.py` 从矩阵读取 `demo_commands=88`，逐字节比对 189 行 golden，新增 payload 段节选校验
  （`set/get/find`、`tree-db/2` 节点行、`export`、`to-codec`）；`doc/tree/02-tree-cli.md` §4 更新命令数/
  覆盖说明/节选与 G17 说明；`tree_matrix.json` `demo_commands=88`、`demo_lines=189`、demo validation 结果
  更新，`doc/tree/05` 重生成；objective golden 断言更新为 `commands=88`。
- 结果：`tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0`；`actions_check=ok actions=33
  words=35`；`TREE_CLI pass=393 fail=0`；其余门禁不受影响。

## 4.17 G18：全量审计、objective 升级与边界复核

- `objective_check.py` 由旧 254 检查升级为 **539 检查**（`tree_objective=ok checks=539 rounds=20
  errors=0`），新增覆盖：G1–G18 类/API 符号；G13/G16/G17 脚本与资产（`payload_fuzz_*`、
  `examples_check`、`generic_payload_demo.cpp`、07 文档）；PROGRESS G1–G18 行与日志；矩阵计数/组件/文件/
  13 个 validation 条目（12 自动门禁 + ASan）/8 个 gates 分组/17 条 limits；文档/KB/README/AGENTS 的 G 门禁与示例/命令数一致性；
  审计报告 G1–G18 关键词与边界复核标记。
- 覆盖矩阵复核：snapshot 2026-12-30、generic_round 18；61 文件 / 27,030 行 / 29 cpp + 30 h + 1 i；
  29 组件文件全部存在；36 算法 / 40 generic 方法 / 33 actions / 35 words；13 validation 条目（12 自动门禁 + ASan）、17 limits。
- 边界复核（G18 新增，矩阵 `limits` 与本节同步）：
  - `tree_payload` owned `Object*` 的 `shared_ptr` 控制块与 payload 引用计数**非线程安全**（无原子/锁；
    多线程共享需外部同步；g++ 单线程 fuzz/ASan 验证）。
  - `Ctree_map<Key,Value,Compare>` 要求 Key/Value 可拷贝构造/赋值、Compare 为**严格弱序**；
    `Ctree_payload_map` 的 comparator/ctx 须覆盖 map 生命周期；map 非线程安全。
  - `tree_payload_codec` 限制：tag≤128、custom tag≤64、text≤1 MiB、Udata len≤1,000,000；v2 单树≤1,000,000
    节点、label≤1 MiB；缺 to_text 的 custom 或运行时负载显式失败。
  - `walk_objects` 与 walk 同回调约束（遍历中不得改拓扑）；`walk_enter_leave` forest 根 index 仍为 0；
    `payload_fuzz`/示例确定性验证在 Linux g++ 环境执行，Windows 未实跑。
  - `tree_payload` 运行时负载（指针/对象/wstring/类型化数组）不可 codec/DB v2；owned custom 在 copy 时
    clone 失败降级为 none（旧字段仍复制）；DB/CLI v2 对不可序列化负载显式报错。
- 结果：`tree_objective=ok checks=539 rounds=20 errors=0`；`tree_matrix.py --check` docs=ok；其余门禁
  由 G19 全回归复跑。

## 4.18 G19：全门禁回归（2026-12-30）

- 完整回归结果：smoke `68,077/0`（31 sources / real_headers 29）；payload `710/0`（ASan 710/0）；
  generic `925/0`（ASan 925/0）；payload fuzz 普通 `95,520/0` + determinism、ASan `15,234/0`；
  完整 fuzz 普通 `28,260/0` + determinism、ASan `7,644/0`（O15 12 组；长跑 58,730/14,208）；bench `219/0`（n=50k，`total_ms=2489.878`）；
  hardening `11/0`；demo `commands=88 lines=189`；example `28/0`；CLI `303/0`；actions `33/35`；
  matrix docs=ok；objective `539`；VS/survey/portability/hygiene 通过。
- 未发现需修复缺陷；回归期间无源码/测试改动。详细证据见 `06-audit-report.md` §5.2 与 PROGRESS G19。
- 剩余 G20：最终文档/PROGRESS 收尾、提交推送、远端校验与目标关闭。

## 4.19 G20：最终收尾与目标关闭

- PROGRESS 旧 20 轮 + G1–G20 全部 `done`；`objective_check.py` 升级为 545 检查（G1–G20 行/日志、审计
  G19/G20 与收尾措辞），`tree_objective=ok checks=704 rounds=20 errors=0`。
- 最终文档同步：`06-audit-report.md` 增 §5.2（G19 全回归）/§5.3（G20 收尾与远端确认），01/04/KB/README/
  AGENTS 更新最终状态；`tree_matrix.json` snapshot 2026-12-30、`generic_round=20`、objective 结果 545；
  `doc/tree/05` 重生成。
- 最终验证沿用 G19 全回归（全部通过，见 06 §5.2）；G20 仅文档/PROGRESS/矩阵/objective 变更；最终复跑
  matrix/objective/VS/survey/portability/hygiene 均为绿。
- 提交与推送：G1–G20 提交齐全；推送按最多 3 次重试规则执行并确认 `origin/master`/干净工作树；若网络不可达
  则保留本地并如实报告。目标在远端确认与最终证据收集后关闭。
- 已知边界（G18 17 条；O 战役后矩阵 `limits` 24 条）保持；无新增未解决缺陷。O17 后严格告警覆盖全部
  29 个 cpp 并加入 Windows 分支语法检查（`win_branch=ok`）；详见 08 §19。2026-12-30 收尾。

## 5. 已知边界（G20；O 战役边界见 08 文档 §18 与 `tree_matrix.json::limits` 24 条）

- O1 起 `Ctree_db::save_file` 使用独占临时文件 `<path>.tmp.<pid>.<attempt>`（`O_EXCL`/`CREATE_NEW`），
  不再读取/覆盖旧 `<path>.tmp`；错误/并发清理见 [08-error-audit-and-optimization.md](08-error-audit-and-optimization.md)。

- 自定义类型的 `compare/equal/hash/to_text` 一致性由调用方保证；负载层只校验 tag 与 owned 所需的
  `clone`/`destroy`，不自动补全缺失回调。
- `tree_payload` owned `Object*` 的 `shared_ptr` 控制块与拷贝引用计数**非线程安全**；`Ctree_map` 要求
  Key/Value 可拷贝且 Compare 满足**严格弱序**，`Ctree_payload_map` comparator/ctx 须覆盖 map 生命周期。
- `tree_payload_codec`（tag≤128/custom≤64/text≤1 MiB/Udata len≤1e6）与 codec v2（≤1e6 节点、label≤1 MiB）
  超限显式失败；`walk_objects` 回调期间不得改拓扑；`payload_fuzz`/示例只在 Linux g++ 实测。
- 无异常契约：`tree_payload` 不使用异常类，但标准容器/`new` 分配失败仍可抛 `std::bad_alloc`（同仓库
  `std::string` 用法）；测试不在 OOM 路径做恢复承诺。
- `Udata` 类型化指针数组按调用方给出的 `len` 访问；`len` 必须与实际数组一致（与 `Udata` 原契约相同）。
- 指针/对象/`wstring`/类型化指针数组为运行时负载，G6 序列化会显式拒绝（不静默丢失）。
- `tree_payload` 不使用异常类；仅标准容器分配失败可抛 `std::bad_alloc`（与仓库其它 `std::string` 用法一致）。
- G2 已接入 `tree_node`/`Ctree`；G3 遍历/visitor/traits/搜索/加权聚合/transform/filter_clone；G4 相等/谓词/精确同构/哈希；G5 路径 fold/聚合、加权 DP、HLD/LCT 权重投影；G6 `tree-codec/2`；G7 `tree-db/2` payload 持久化；G8 CLI payload 命令与自动 v2；G9 `Ctree_map`+`Ctree_payload_map`；G10 双向迭代器/范围/高级键；G11 `map_values`/`prune_clone`/`zip_values`/`compare`/`canonical_hash`；G12 Udata 32 类型 conformance + `Object*` 共享所有权/`walk_objects`；G13 payload 专项 fuzz + ASan/LSan 生命周期压力；G14 五组基准 + `unordered_set` 形状/图优化；G15 严格告警/可移植性加固（`tree_map` 纳入 hardening，11 文件）；G16 文档/KB/矩阵 + 可运行示例；G17 CLI/demo payload 往返 + golden 88 命令；G18 审计/objective 539 检查 + 边界复核；G19 全门禁回归（全部通过）；G20 最终收尾/推送/远端确认/目标关闭。
- 数值 DP/路径聚合返回 `long long`（超范围按 64 位无符号回绕）；任意精度/任意类型累加请用 `fold_path`/`walk` 自定义 ctx；`max_path_sum`/`tree_max_independent_set` 对非法有符号溢出不做检测，仅保证不触发 C++ UB（输出为回绕值）。
- DB 节点/记录仍保留旧 `value`/`label`/`type`/`property`，payload 与旧字段完全独立；payload 重载新节点 `value=0`，旧 `update_node/set_value/set_label` 不改 payload。
- v2 不序列化旧 `Udata data` 与 `node_id`（与 v1 一致）；指针/对象/wstring 负载不可序列化，需要持久化时请改用 string/bytes/custom（提供 text ops）。
- owned `Object*` 负载采用共享身份：拷贝共享同一对象，不复制派生对象状态；最后一个 payload 拷贝销毁时 `delete` 该对象。若多个独立对象需要内容语义比较/克隆，请用 custom payload（`tree_payload_ops`）提供 clone/compare。object 负载不可 codec/DB v2 持久化。
- `walk_objects(forest)` 的根 `index` 为森林根序号；`walk_enter_leave` 的 forest 根 index 仍为 0（未改）；`walk`/`walk_forest` 根 index 语义为根在传入根列表中的序号。
- 迭代器代理的 `operator->` 返回临时代理对象（标准链式 `operator->`）；不要在 `auto&&`/长期引用中保存 `it->first` 以外的临时引用，键只读。迭代器在 map 拷贝/移动/销毁后失效；`--begin()`/`++end()` 为未定义。
- `Ctree_map` 的 `validate` 为迭代实现，可安全检测环/共享节点；但 find/迭代/修改操作假定 `root` 结构有效（人工破坏后请先修复或丢弃）。
- `compare` 的 child_count 比较位于节点 metadata 之后、子节点之前：两侧子数不同时直接按子数定序，不再比较共同子节点的值；这是本 API 明确定义的字典序（`compare==0` 与 `equal` 同 flags 一致）。`canonical_hash` 是根无序哈希（碰撞概率同 `iso_hash`），精确判定请用 `rooted_isomorphic`/`isomorphic`。
- `prune_clone`/`zip_values`/`map_values` 的 `map_values` 对森林共享根只克隆一次；`prune_clone` 环/共享按首次访问保留或提升，之后重复引用跳过。
- `Ctree_hld::build(root, weight, ctx)` 要求 `weight` 非空（传 null 等同默认旧值语义但不建议）；`Ctree_lct` provider 只影响尚未登记的节点，已登记值需 `clear()` 重登或 `point_set`。
- `isomorphic` 精确算法使用 `compare_nodes` 形成值等价类；若只提供 `traits.equal_node` 而无 `compare_node`，iso 会按默认 payload 序分组（请为自定义等价提供 `compare_node`；`equal`/`is_bst`/`is_symmetric` 则使用 `equal_node`/`compare_node`）。
- `equal`/`iso`/哈希拒绝含 null 子、环或共享节点的畸形树（返回 false/不循环）；`Ctree_algo` 旧实现未做此保护，泛化版本更安全但语义更严格。
- 节点同时有旧字段与 `payload` 时，旧算法（`Ctree_algo` 等）仍读旧字段；`Ctree_generic`（G3+）按显式 traits → `payload` → 旧字段回退。

## 6. 验证与可运行示例

```bash
# 核心/泛化/专项门禁（详见 04 文档）
python3 ai/tree-class/validation/smoke.py            # TREE_ALGO pass=68077 fail=0; real_headers=ok files=29
python3 ai/tree-class/validation/payload_check.py    # TREE_PAYLOAD pass=710 fail=0 (+ --asan)
python3 ai/tree-class/validation/generic_check.py    # TREE_GENERIC pass=925 fail=0 (+ --asan)
python3 ai/tree-class/validation/payload_fuzz_check.py # TREE_PAYLOAD_FUZZ pass=95520 fail=0; asan 15234/0
python3 ai/tree-class/validation/examples_check.py   # TREE_EXAMPLE pass=28 fail=0
python3 ai/tree-class/validation/hardening_check.py  # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python3 ai/tree-class/validation/robustness_check.py # TREE_ROBUSTNESS pass=692 fail=0 (O1; + --asan)
python3 ai/tree-class/validation/bench.py            # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490
python3 ai/tree-class/validation/cli_smoke.py        # TREE_CLI pass=393 fail=0
python3 ai/tree-class/tools/tree_matrix.py --check   # files=29 components=29 algo=36 cli=33/35 docs=ok
python3 ai/tree-class/tools/objective_check.py       # tree_objective=ok checks=539 rounds=20 errors=0
# G19 全回归（2026-12-30）：fuzz.py 21810/5876；payload/generic ASan 710/925；payload fuzz ASan 15234；
# bench 219/0 total_ms=2489.878；demo 88/189；example 28/0；CLI 303/0；hardening 11/0
```

### 6.1 完整可运行示例（G16）

源码：`ai/tree-class/examples/generic_payload_demo.cpp`；运行/校验：

```bash
python3 ai/tree-class/validation/examples_check.py
# building: /tmp/iwant_tree_validation/tree_generic_example
# examples: build ok (31 sources)
# examples: 27 required steps ok
# examples: determinism ok (two runs identical)
# TREE_EXAMPLE pass=28 fail=0
# tree example validation: PASS
```

示例输出（节选，完整 28 行 `example: ok ...` + 汇总）：

```text
example: ok native/int + Udata numeric equivalence
example: ok Udata 32-type helpers
example: ok Udata typed array content equality
example: ok runtime-only typed array rejected by codec
example: ok Udata string codec roundtrip
example: ok owned custom clone/compare/hash
example: ok custom payload text codec + registry
example: ok owned Object payload attached
example: ok walk_objects dispatch owned/borrowed/null
example: ok Ctree copy shares owned object
example: ok copy clear keeps shared object alive
example: ok tree clear deletes owned, borrowed stack object intact
example: ok Object shared ownership balanced
example: ok equal(all)/compare(0)
example: ok canonical hash / rooted iso hash / isomorphic
example: ok map_values/filter_clone/prune_clone/zip_values
example: ok walk preorder count
example: ok find_value + sum_weights fallback
example: ok Ctree_map iterators/lower_bound/range
example: ok Ctree_payload_map insert_or_assign/lower_bound/range/erase
example: ok payload map inorder keys/values
example: ok codec v2 encode/decode_v2/decode_auto roundtrip
example: ok codec v2 canonical re-encode
example: ok db payload overloads
example: ok db v2 serialize_v2/deserialize_auto payload equality
example: ok db v2 canonical re-encode
example: ok custom payload alloc/free balanced
TREE_EXAMPLE pass=28 fail=0
```

要点：owned `Point`/`TrackedObject` 的 alloc/free 与 alive 在作用域结束后严格归零；`insert_or_assign`
更新已有键返回 `false`（G9 约定）；`walk_objects` 只分派 object 负载节点，非 object 节点直接继续；
codec/DB v2 使用 registry 还原 custom 与 Udata，二者再编码均按规范字节一致。

### 6.2 CLI payload 流程（对应示例覆盖的存储/序列化路径）

```bash
tree_cli init --file pay.db
tree_cli add-root 1 root --file pay.db             # id=1
tree_cli add-child 1 2 child --file pay.db         # id=2
tree_cli set-payload 1 i64 42 --file pay.db
tree_cli set-payload 2 custom.point 312c32 --file pay.db   # 312c32 = "1,2"
tree_cli get-payload 2 --file pay.db               # id=2 tag=custom.point text=312c32
tree_cli find-payload i64 42 --file pay.db         # 1
tree_cli dump --file pay.db                        # 自动 tree-db/2（9 列）
tree_cli to-codec pay.tree --file pay.db           # tree-codec/2
tree_cli from-codec pay.tree --file pay.db         # 重建并保持 payload/custom.point
```

完整命令表、错误路径与 golden 见 [02-tree-cli.md](02-tree-cli.md) 与 `doc/tree/demo/`；CLI 黑盒断言
`TREE_CLI pass=393 fail=0`（`cli_smoke.py`）。
