# 03 Tree 进阶通用算法：Euler RMQ、同构/哈希、点分治

> 对应旧 Round 13：`Ctree_rmq`（`src/tree/tree_rmq.*`）、`Ctree_iso`（`src/tree/tree_iso.*`）、
> `Ctree_centroid`（`src/tree/tree_centroid.*`）。总览见 [01-tree-algorithm-library.md](01-tree-algorithm-library.md)，
> CLI 见 [02-tree-cli.md](02-tree-cli.md)，验证/性能见 [04-validation-and-fuzz.md](04-validation-and-fuzz.md)，
> 通用负载与泛化算法 G1–G16 见 [07-generic-payload.md](07-generic-payload.md)，能力覆盖矩阵见
> [05-coverage-matrix.md](05-coverage-matrix.md)，KB 见 `ai/kb/47-tree-algorithm-library.md`。

## 1. `Ctree_rmq` — Euler 游程 + 稀疏表 RMQ 的 O(1) LCA

**文件/类**：`src/tree/tree_rmq.h/.cpp`，`n_tree_rmq::Ctree_rmq : Object`（`name="Ctree_rmq"`，`alias="tree_rmq"`）。

**语义**：从 `build(root)` 给出的根沿 `sub_node` 子链迭代遍历（不读 `parent`），生成标准 Euler 游程
（长度 `2n-1`，根开始/结束，每相邻两步深度差 1），记录每个节点首次出现位置 `first`，在 Euler 深度序列上
建稀疏表（`st[k][i]` 存区间内最小深度所在 Euler 位置）。预处理 O(n log n) 时间/空间；查询
`lca`/`distance` 为两次 `std::map` 节点查找 O(log n) + O(1) RMQ。

**API**：`build/clear/empty/size/euler_size/root/max_depth/contains/depth/lca/distance/euler`；
`explicit Ctree_rmq(tree_node*)`；默认拷贝/赋值安全（索引独立、节点指针共享）。

**不变量与拒绝**：根为 `nullptr` → `build` 成功且空索引（`max_depth=-1`、`euler_size=0`）；环、共享节点、
重复子、空子 → 清空并返回 `false`；建树不改动节点；`euler(out)` 先清空，空索引返回 `false`。

**验证**（Round 13）：8 节点样例全 64 对；随机 300 节点全 90,000 对 + 全节点深度 + Euler 合法性；
100,000 深链（`euler_size=199,999`、18 层稀疏表、约 26.7 MB）；20,000 星形；快照/拷贝/重建/非法拒绝；
ASan+UBSan+LSan。独立测试 `TREE_RMQ_TEST pass=513 fail=0`（92,194 对、240,644 Euler 位置）。

**限制**：快照语义（建后改树需 rebuild）；不校验/修复 `parent`；`std::map` 查找使单次查询 O(log n)
而非严格 O(1)；深链/星形遍历用子节点迭代器游标避免 O(n²)。

## 2. `Ctree_iso` — 精确树同构与 64-bit 结构哈希

**文件/类**：`src/tree/tree_iso.h/.cpp`，`n_tree_iso::Ctree_iso : Object`（`name="Ctree_iso"`，`alias="tree_iso"`）。

**语义**：
- 输入是**入参 root 沿 `sub_node` 可达的树**（不读 `parent`，不把入参当作整棵树）；空根、环、自环、共享节点、
  重复子、空子 → 全部函数返回 `false`（哈希输出参数保持原值）。
- 精确同构：AHU 规范化子树 id，a/b 共用同一个 intern map；`Key = 所选 metadata + 排序后的子 id 列表`；
  先序迭代后序计算；子顺序无关。
- `rooted_isomorphic(a,b,...)`：以入参为根比较；`isomorphic(a,b,...)`：无根同构——各自校验后仅按 `sub_node`
  边建无向快照，两遍 BFS 找 1/2 个中心；1 中心比较以该中心为根的 id；2 中心比较无序对（共享 map）。
- metadata flags：`match_values`（`node->value`）、`match_labels`（`node->label` 字节精确）、
  `match_type_property`（`node->type` 与 `node->property`）；默认全比较；全部传 `false` 即纯结构同构。
- 哈希：`rooted_hash` 为 64-bit 确定性结构指纹（所选 metadata + 排序子哈希折叠，如 splitmix/FNV 风格）；
  `hash` 为无根哈希：1 中心取中心 rooted hash；2 中心取两中心 rooted hash 的有序对（min,max）组合。
  同构（同 flags）⇒ 哈希相等；哈希碰撞理论存在，**精确判定一律用 `isomorphic`**；哈希不额外编码 flags，
  所选字段值相同时不同 flags 可能同哈希。

**API**（全部静态、无状态）：`rooted_isomorphic/isomorphic/rooted_hash/hash`，后四个参数为三个 bool flags。

**验证**（Round 13）：400 对小树（n=1..6）全排列暴力 oracle（含 3 组随机 flags）逐对一致；200 棵随机树
重排/重挂/reroot 变体、800 次 metadata 单字段变异、200 次非同构判定、53 次同尺寸搬叶变异；P3 链 vs P3 星
（无根同构、有根不同）、P4 vs 星4、P4 反向端点（值 1,2,3,4 vs 4,3,2,1：无根同构、默认有根不同、忽略 value 有根同构）；
NUL/全字节/长 label、LLONG/INT 边界；50,000 深链、20,000 星；环/共享/null 拒绝；哈希一致性；
ASan+UBSan+LSan。独立测试 `TREE_ISO_TEST pass=12620 fail=0`；中心辅助与 `Ctree_algo::centers` 在 2,057 棵树上
0 不一致（`pass=848239`）。

**限制**：仅 `sub_node` 可达子树；哈希 64-bit 有碰撞可能；`isomorphic` 需两树各自可达节点数一致（不同中心数直接 false）；
非法输入不修改哈希 out。

## 3. `Ctree_centroid` — 点分治（质心分解）与动态最近标记

**文件/类**：`src/tree/tree_centroid.h/.cpp`，`n_tree_centroid::Ctree_centroid : Object`
（`name="Ctree_centroid"`，`alias="tree_centroid"`）。

**语义**：`build(root)` 把 `sub_node` 边视为无向树（不依赖 `parent`），迭代建邻接；对每个组件求质心
（使各分支 ≤ 组件一半），记录质心树父/深度，并对组件内所有节点计算到该质心的距离、按“根质心→当前质心”
顺序追加到 `paths[node]`；随后标记质心已删并压入各未删邻居子组件任务。每个节点最终成为某层质心。
迭代任务栈 + 迭代 BFS/DFS，深链 100,000 不爆栈；O(n log n) 最坏时间/空间（路径表 O(n log n)）。

**API**：`build/clear/empty/size/root/max_centroid_depth/contains/centroid_root/centroid_parent/centroid_depth/
centroid_ancestors/reset_marks/mark/nearest_marked/marked_count/validate`；
`explicit Ctree_centroid(tree_node*)`；默认拷贝/赋值独立（含 marks/best 快照）。

**动态查询**：
- `mark(node)`：O(log n) 沿 `paths[node]` 更新各质心 `best = min(best, dist)`；幂等；未知/null false；
  多次 `mark` 单调累积，`mark` 后 `marked_count` 为去重节点数。
- `nearest_marked(node,out)`：遍历 `paths[node]` 取 `min(best[c]+dist)`；无标记/未知/null 返回 false 且
  **不写 out**；O(log n)。
- `reset_marks()` 清 marks/best 与计数，保留分解；`clear()` 清全部分解。

**委托语义**：`centroid_ancestors` 先清空 out，按根质心→自身质心追加；`centroid_parent` 对根质心/未知
返回 `nullptr`（用 `centroid_depth` 区分 -1/0）；`centroid_root` 空索引返回 `nullptr`。

**`validate(err)`**：全量校验（Round 13 实测 O(n log n)，50k/100k 深链快速通过）：结构、质心树父/深度、
`paths` 链与每项真实树距离一致、每个质心满足各分支 ≤ 一半、marks 与 `best` 精确一致；成功清 err 返回 true，
失败写 err 返回 false（拓扑变更后旧快照会报错，如 `tree distance mismatch`）。

**验证**（Round 13）：空/单节点/样例/随机 8/97/200 节点多种子；多轮随机 mark 集合对照多源 BFS 暴力最近距离；
深链 20,000/50,000/100,000（`ulimit -s 256` 小栈）、星形 10,000（中心/叶为根）、森林只覆盖 root 可达树；
非法 build；拷贝后 marks 双向独立；build 不改 `node->value/parent`；ASan+UBSan+LSan。
独立测试 `TREE_CENTROID_TEST pass=3257830 fail=0`（含 100k 深链 `validate` 0.32s）。

**限制**：`centroid_root()` 为 O(n) 扫描（头文件未缓存该字段）；其余查询 O(log n)；距离/深度为 `int`；
`paths` 空间 O(n log n)；快照语义（不拥有/不删除节点）。

## 4. 验证与门禁

```bash
python3 ai/tree-class/validation/smoke.py
# tree validation: build ok (31 sources)
# TREE_ALGO pass=68077 fail=0
# real_headers=ok files=29
# tree validation: PASS
python3 ai/tree-class/validation/actions_check.py   # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py       # TREE_CLI pass=303 fail=0
```

- 团队 harness 新增 `test_rmq()` / `test_iso()` / `test_centroid()`：样例全对、随机差分、深链/星形、
  非法拒绝、拷贝、mark/最近标记暴力、`validate`；ASan+UBSan+LSan 复跑通过。
- 三份独立测试（/tmp，未入库）数字见上；当前总 harness 断言 68,077（Round 13 时为 67,995）；`real_headers=ok files=29`（Round 13 时为 24）。
- 未验证/不宣称：Windows/MSVC 实编；完整 Object 全宇宙链接；极端 >2^31 节点；多线程并发 build/查询。

## 5. 选型建议

| 需求 | 推荐 |
| --- | --- |
| 静态树 LCA/距离，查询极多、内存充足 | `Ctree_rmq`（O(1) RMQ + O(log n) 映射） |
| 静态树 LCA/距离，内存更省 | `Ctree_lca`（O(n log n) 预处理、O(log n) 查询，约 O(n log n) 但常数更小） |
| 一次性 LCA 或小树 | `Ctree_algo::lca`（O(h)，零预处理） |
| 静态树路径聚合/子树聚合/点更新 | `Ctree_hld` |
| 动态森林 link/cut/路径聚合 | `Ctree_lct` |
| 判断两棵树是否同构（含 label/value/type/property 选择） | `Ctree_iso::isomorphic`（精确）；快速指纹用 `hash` |
| 动态最近标记节点（无删除标记） | `Ctree_centroid`（O(log n) mark/query） |
| 需要取消标记/带权最短路 | 当前未实现（见限制）；用扩展或其它结构 |

## G11 泛化值变换/剪枝/zip/比较/规范哈希（补充）

`Ctree_generic` 增 `map_values`/`prune_clone`/`zip_values`/`compare`/`canonical_hash`：值变换深克隆、删除提升式
剪枝、同形 zip、带 flags 的字典序比较、根无序规范结构哈希（森林根序无关）。语义与差分测试见
[07-generic-payload.md](07-generic-payload.md) §4.10。

## G9/G10 泛化有序映射（补充）

`tree_map.h/.cpp` 新增 `Ctree_map<Key,Value,Compare>`（AVL 有序映射，唯一键/顺序统计/范围查询/迭代式 validate 与清理）与
运行时 `Ctree_payload_map`（`tree_payload` 键值、默认规范全序或自定义 key 比较器、Udata/void*/Object/custom 键）；G10 增
双向迭代器（只读键/可写值代理）、范围查询与 `erase(iterator/range)`、高级 payload 键与随机迭代器差分。设计、API、
差分/边界测试与限制见 [07-generic-payload.md](07-generic-payload.md) §4.8–4.9 与 [01-tree-algorithm-library.md](01-tree-algorithm-library.md) §3.9。

## G12 Udata 32 类型与 Object* 共享所有权/visitor（补充）

`tree_payload` 增 Udata 32 类型 conformance 助手及 `Object*` 共享所有权（`make_owned_object`/`make_object(obj,owned)`，
末次拷贝析构虚删除、借用不删除）；`Ctree_generic::walk_objects` + `Ctree_visitor::visit_object` 对 object 负载节点做
order 感知分派（skip/stop/invalid/stats 同 walk）。详见 [07-generic-payload.md](07-generic-payload.md) §4.11。

## G13–G16 通用负载验证/性能/加固与示例（补充）

- G13：`payload_fuzz_check.py` + `payload_fuzz_main.cpp` 以确定性随机种子验证 payload 全序/hash/codec、随机树/DB
  v2 往返与变异原子性、generic 变换/iso/map 差分、Udata 随机一致性与 owned custom/Object 生命周期守恒
  （普通 95,520 / ASan 15,234 检查，零泄漏/零 UB）。
- G14：`bench_main.cpp` 增 `payload_family`/`payload_map`/`template_map`/`generic_payload_ops`/`payload_codec_db`
  五组基准（187→219 检查；n=50k 总耗时约 2.65s）；`tree_generic` 形状校验/图构建改用 `unordered_set`，
  `canonical_hash` 9.0→5.5ms，语义与哈希值不变。
- G15：`tree_map` 纳入 `hardening_check.py`（10→11 文件，严格告警零告警 + 源码审计）；清理 `tree_map.h` insert
  递归未使用 `parent` 参数；全 `src/tree` 无裸 32 位 `long`。
- G16：文档/KB/AGENTS/matrix 全量同步 + 可运行示例 `ai/tree-class/examples/generic_payload_demo.cpp`
  （`TREE_EXAMPLE pass=28 fail=0`，27 必需步骤，两次运行一致）；详见 07 §4.15/§6.1 与 04 §2.0。

## O 战役修订（O1–O16，2026-12-30）

O1–O16 对上述结构/算法做了错误审计、鲁棒性加固与热点优化，详细记录见
[08-error-audit-and-optimization.md](08-error-audit-and-optimization.md)，契约与限制以
[`ai/tree-class/tree_matrix.json`](../../ai/tree-class/tree_matrix.json) `limits`（24 条）为准。要点：

- **溢出/回绕（O11/O13）**：`Ctree_segment`/`Ctree_hld`/`Ctree_lct` 的 `long long` 聚合/懒加按二补码回绕（无 UB），
  min/max 为回绕后精确最值（segment 回绕加标记 stale 并下探叶子；LCT 惰性 stale + `path_min/max` 叶子刷新）；
  legacy `Ctree_algo` 的 `sum_depths`/`max_path_sum`/`tree_max_independent_set` 同样回绕并与 `Ctree_generic` 对齐；
  `Ctree_fenwick::lower_bound` 仍只对非负值且总和不溢出有定义。
- **有序树（O12/O16）**：B 树/B+ `min_degree` 夹取 `[2, INT_MAX/2]`；BST/AVL/RB/B/B+ 与 `Ctree_map`/底层
  `Ctree_payload_map` 的拷贝对损坏共享/环根去重并重算 size/height，`clear()` 去重释放（validate 仍拒绝）；
  `Ctree_btree`/`Ctree_bplus` 损坏拷贝会截断为首次出现结构，不保证 validate 通过。
- **文本格式（O7–O9/O13/O16）**：`tree-db/1|2`、`tree-codec/1|2` 严格十进制/hex 解析（允许前导零、CRLF、大小写
  hex 标签；拒绝 `+`、字段内空白、尾随字符与 LLONG/INT 越界）；编码输出最简十进制/小写 hex；DB/codec 节点、
  label、文件大小上限见 limits；CLI `to-codec`/`--file` 保存走同目录独占临时文件+fsync+rename 原子写。
- **验证**：harness 68,077、CLI 393、payload 710、generic 925、payload fuzz 95,520/15,234、fuzz 12 组
  28,260/7,644（长跑 58,730/14,208）、robustness 692、bench 219（n=50k）；`--debug` `_GLIBCXX_DEBUG` 与
  ASan/UBSan/LSan 全量复跑，`cppcheck` 0 findings，GCC `-fanalyzer` 仅标准库内部误报（O14 分诊）。
- **告警/可移植（O17）**：全部 29 个 `src/tree/*.cpp` 通过 `-Wpedantic -Wconversion -Wsign-conversion
  -Wshadow` 严格告警；`hardening_check.py` 增加 Windows 分支 stub 语法检查（`win_branch=ok`）；真实
  MSVC 运行与 ANSI `MoveFileExA` 非 ASCII/长路径仍未验证。
