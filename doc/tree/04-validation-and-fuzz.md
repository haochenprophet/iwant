# 04 Tree 验证矩阵与随机 Fuzz

> 能力覆盖矩阵见 [05-coverage-matrix.md](05-coverage-matrix.md)。

> 对应 Round 15：把 `src/tree` 的验证整合为四层门禁——**团队 harness**、**动作表/CLI 黑盒**、
> **确定性随机差分 + 变异 fuzz**、**独立 agent 压力测试**——并统一在 ASan/UBSan/LSan 下复跑。
> 详见 [01-tree-algorithm-library.md](01-tree-algorithm-library.md)、[02-tree-cli.md](02-tree-cli.md)、
> [03-tree-advanced-algorithms.md](03-tree-advanced-algorithms.md)，能力覆盖矩阵见 [05-coverage-matrix.md](05-coverage-matrix.md)，总审计见 [06-audit-report.md](06-audit-report.md)。

## 1. 四层门禁

| 层 | 入口 | 内容 | 当前结果（2026-12-27） |
| --- | --- | --- | --- |
| 团队 harness | `python3 ai/tree-class/validation/smoke.py` | 旧 `Ctree`/`Ctree_algo` + 全部新结构/算法/DB/CLI 核心断言 + 真实头 `-fsyntax-only` | `TREE_ALGO pass=68077 fail=0`；`real_headers=ok files=29`；`build ok (31 sources)` |
| 动作表/CLI 黑盒 | `actions_check.py` + `cli_smoke.py` | BITn/HELP/锚点/COUNT/`do_action` 覆盖；`tree_cli` 增删改移/索引/格式/算法动作/payload get-set-clear-find/自动 v2/demo/损坏文件 | `actions_check=ok actions=33 words=35 errors=0`；`TREE_CLI pass=393 fail=0` |
| 随机差分/变异 fuzz | `python3 ai/tree-class/validation/fuzz.py` | 确定性 seed 的模型差分、输入变异、原子性、确定性校验；普通 + ASan/UBSan/LSan | `TREE_FUZZ normal pass=28260 fail=0 seeds=10 steps=120`；`TREE_FUZZ asan pass=7644 fail=0 seeds=4 steps=80`；determinism ok（O15 12 组长跑 58,730/14,208） |
| 性能/加固 | `bench.py` + `hardening_check.py` | 219 项正确性+计时（n=50k/100k/200k）；29 核心文件严格告警与源码审计 + Windows 分支语法检查 | `TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490`（2350–2950 load-dependent；G19 实测 2490ms；新基准约 0.29s；quick n=10000≈0.43s）；`hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok` |
| 通用负载 | `payload_check.py` + `payload_main.cpp` | `tree_payload` 类型/全序/哈希/Udata 桥/自定义 ops/生命周期 + 节点/Ctree 集成 + payload codec + Udata 32 类型/Object* 共享所有权；普通+ASan/UBSan | `TREE_PAYLOAD pass=710 fail=0` |
| 通用负载 fuzz | `payload_fuzz_check.py` + `payload_fuzz_main.cpp` | 随机 payload 不变量/全序/hash/codec、随机森林 v2/DB v2 往返与文本变异原子性、generic 变换/iso/map 差分、Udata 随机一致性、owned custom/Object 生命周期与每步 alloc/free、alive 平衡；确定性+ASan | `TREE_PAYLOAD_FUZZ normal pass=95520 fail=0 seeds=6 steps=250`；`asan pass=15234 fail=0 seeds=3 steps=80`；determinism ok |
| 错误审计/鲁棒性 | `robustness_check.py` + `robustness_main.cpp` | O 战役回归：DB 原子临时文件（O_EXCL/符号链接/EEXIST 跳过/无残留/错误路径）、Udata 浮点 codec 已知 bit/NaN/-0/inf、codec 严格头/CRLF；普通 + ASan/UBSan/LSan | `TREE_ROBUSTNESS pass=692 fail=0`（ASan 692/0；见 08 文档） |
| 可运行示例 | `examples_check.py` + `ai/tree-class/examples/generic_payload_demo.cpp` | 8 类路径端到端示例：原生/Udata 32/custom/Object shared + walk_objects/generic 变换+哈希+iso/map 迭代器范围/codec v2/DB v2/生命周期守恒；两次运行输出逐字节一致 + 27 必需步骤 | `TREE_EXAMPLE pass=28 fail=0`（31 sources，determinism ok） |
| 泛化算法 | `generic_check.py` + `generic_main.cpp` | `Ctree_generic` 遍历/visitor/traits/搜索/加权聚合/transform/filter_clone/equal/谓词/同构/哈希/路径聚合/加权 DP/HLD+LCT 权重投影/codec v2/DB v2/Ctree_map+Ctree_payload_map 差分/迭代器范围/高级键/map_values/prune/zip/compare/canonical_hash + Ctree_algo/Ctree_iso 差分；深链/环/共享 | `TREE_GENERIC pass=925 fail=0` |
| 目标审计 | `objective_check.py` | 旧 20 轮 + G1–G20 + O1–O20：26 类 + G 7 类/API、CLI、脚本、文档/PROGRESS 20+G20+O20 行、矩阵计数/组件/门禁/limits>=24、组件文件全覆盖、golden、审计报告与边界复核 | `tree_objective=ok checks=704 rounds=20 errors=0`（见 06-audit-report.md） |
| 可运行演示 | `demo_check.py` + `doc/tree/demo/run_demo.sh` | 构建 `tree_cli`、运行 88 条命令端到端演示（建库/查询/算法动作/错误路径/移动/删除/dump/export/import/codec 桥 + G17 payload 往返 i64/custom.point/udata.int/数值等价/clear/none/错误/dump v2/export/import/to-codec/from-codec + demo），与 189 行 golden 逐字节比对并校验 doc 02 命令表/节选 | `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0` |
| Agent 独立压力 | 各轮 `/tmp` 独立测试（未入库） | 每结构 10^5–10^7 级检查、深链/星形/拷贝/损坏/ASan | 见 §3 |

通用构建参数（stub Object + shadow include 根）：

```bash
-I ai/iwant-class/validation/stub -I /tmp/iwant_tree_incroot -I src/tree
-std=gnu++11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter
-DLINUX_OS=1 -DWINDOWS_OS=0 -DWHERE_I='((void)0)'
```

`/tmp/iwant_tree_incroot` 是 `src/*`（排除 `src/debug`，避免遮蔽系统 `<debug/debug.h>`）的符号链接根；
真实头检查额外加 `-Wno-overloaded-virtual`（旧 `Ctree_func::runme` 隐藏 `Object::runme`，属既有情况）。

## 2. Fuzz 套件（`fuzz_main.cpp` + `fuzz.py`）

- 文件：`ai/tree-class/validation/fuzz_main.cpp`（约 6,300 行，独立入口）与 `fuzz.py`（构建/运行/校验/确定性）。
- 参数：`--seeds N`（默认 10）、`--steps N`（默认 120）、`--seed-base N`（默认 0，固定回归种子区间）、
  `--verbose`；`fuzz.py` 另有 `--asan-seeds`/`--asan-steps`/`--no-asan`/`--seed-base`（0 起）。未知/非法参数返回 2。
- 确定性：每 seed 用 splitmix64 派生各子组种子；相同参数重复运行 stdout 完全一致（`fuzz.py` 用
  `seeds=2 steps=30` 两次输出比对验证）。
- 输出：最后一行严格 `TREE_FUZZ pass=<p> fail=<f> seeds=<S> steps=<N>`；失败打印
  `FAIL seed=<i> group=<name>: <detail>`；仅 fail=0 返回 0。
- 组（每 seed 全跑）：

| 组 | 被测对象 | 差分/变异模型 | 覆盖要点 |
| --- | --- | --- | --- |
| `ordered` | BST/AVL/RB/B-tree/B+ tree/Treap/Splay | `std::set<long long>` | insert/erase/contains/min/max/floor/ceil/pred/succ/kth/rank/inorder/level_order/validate/拷贝独立性/clear；唯一键、重复插入 false、边界与空集 |
| `heaps` | `Ctree_heap`、`Ctree_leftist`、`Ctree_skew` | `std::multiset<long long>` | push/pop/top/validate/merge（左偏/斜堆破坏性合并、源清空、可复用）、`to_vector` 排序内容、重复/负值 |
| `lca_rmq` | `Ctree_lca`、`Ctree_rmq` | `Ctree_algo::lca/distance` + 两索引互查 | 随机树全对/随机对、深度、跨树/未知、`euler` 基本性质 |
| `hld` | `Ctree_hld` | 暴力节点值模型 + `Ctree_algo` 路径/子树 | 路径 sum/min/max/add、点 set/add、子树聚合/add、拷贝、负值 |
| `lct` | `Ctree_lct` | 暴力邻接/路径/根模型 | link/cut/connected/find_root/make_root/lca/point/path 聚合与 path_nodes、失败 cut 不改根、随机动态森林 |
| `centroid` | `Ctree_centroid` | 暴力最近标记距离（`Ctree_algo::distance`） | mark/nearest/reset/ancestors/parent/depth/validate、重复 mark、无标记、未知节点 |
| `iso` | `Ctree_iso` | 同构变体（重排 child）+ metadata 变异 + 非法图 | rooted/unrooted、哈希一致、flags 忽略字段、环/共享/null 拒绝、hash out 不变 |
| `codec` | `Ctree_codec` | 随机森林 encode/decode + 文本变异 | 结构/字段/顺序往返、字节 label、变异输入不得崩溃；失败清空 out 且 err 非空；成功结果可 validate |
| `db` | `Ctree_db` | 暴力模型（parent/children/roots/index） | 增删改移/索引/查询/validate、serialize 往返、文本变异 load 原子性（失败保留旧状态）、未知 id（含 0/负） |
| `map`（O15） | `Ctree_map`（升序/`std::greater`）、`Ctree_payload_map`（默认序/自定义绝对值 cmp+ctx） | `std::map` 对应模型 | insert/insert_or_assign/move insert/erase(key/iter/range)/`[]`/clear/copy/assign/self/swap；迭代器/范围/kth/rank/floor/ceil/pred/succ/get/find/equal_range；payload 自定义比较器与 ctx 跨拷贝保留 |
| `overflow`（O15） | `Ctree_segment`/`Ctree_fenwick`/`Ctree_hld`/`Ctree_lct`、legacy `Ctree_algo` vs `Ctree_generic` | 补码回绕暴力模型（LLONG 极值） | 极值点/区间/路径/子树加与 sum/min/max、批量 LCT add 触发 stale 刷新、legacy/generic 路径和与 MWIS 极值一致 |
| `core`（O15） | `Ctree` 随机森林 | 节点/父子/深度模型 | new_root/new_child、size/height/root_count、三种遍历、contains、copy/assign/self 独立、remove_node、外部 add_root/remove_root、clear |

- 运行结果（O15 12 组）：普通 `--seeds 10 --steps 120` → **`pass=28260 fail=0`**；ASan/UBSan/LSan
  `--seeds 4 --steps 80`（`detect_leaks=1`）→ **`pass=7644 fail=0`**；确定性 ok。长跑
  `--seeds 14 --steps 180 --asan-seeds 6 --asan-steps 100` → 普通 **58,730/0**、ASan **14,208/0**。
  固定回归种子可用 `--seed-base 3 --seeds 1 --steps 20`（542/0）。旧 9 组计数为 21,810/5,876。
  `--no-asan --seeds 2 --steps 30` 可做快速冒烟。
- **fuzz 发现并修复的真实缺陷**：`Ctree_db::path(0, out)` 曾因 `while (cur != 0)` 直接跳过循环而返回
  `true` 且空路径，与“未知 id 返回 false”的契约不符；已修 `src/tree/tree_db.cpp::path` 入口存在性检查，
  并在 harness 增加 `path(0)`/`path(-5)` 回归检查（断言数 67,995 → 68,077 中新增 2 条 DB 回归）。

### 2.0 可运行示例（`examples_check.py` + `generic_payload_demo.cpp`，G16）

- 文件：`ai/tree-class/examples/generic_payload_demo.cpp`（约 510 行）与 `examples_check.py`；构建 31 sources，
  连续运行两次并校验 27 个必需 `example: ok <step>` 行、汇总与输出一致性。
- 覆盖 8 类路径：原生 payload/int↔Udata 等价；Udata 32 助手/typed array/codec；owned custom Point + registry；
  owned/borrowed/null `Object*` + `walk_objects` + Ctree 拷贝共享/清空计数；mixed 树 equal/compare/canonical_hash/
  rooted_iso_hash/isomorphic/map_values/filter_clone/prune_clone/zip_values/walk/find_value/sum_weights；
  `Ctree_map` 与 `Ctree_payload_map` 迭代器/lower_bound/range/inorder；codec v2 往返+再编码；DB v2 payload
  重载/往返/再编码；末尾 alloc/free 与 alive 守恒。
- 结果：**`TREE_EXAMPLE pass=28 fail=0`**；`examples: 27 required steps ok`；`determinism ok (two runs identical)`；
  `tree example validation: PASS`。完整代码与输出见 [07-generic-payload.md](07-generic-payload.md) §6.1。

### 2.1 Payload fuzz 套件（`payload_fuzz_main.cpp` + `payload_fuzz_check.py`，G13）

- 文件：`ai/tree-class/validation/payload_fuzz_main.cpp`（约 1,080 行）与 `payload_fuzz_check.py`。
- 默认：`--seeds 6 --steps 250`（普通）与 `--asan --asan-seeds 3 --asan-steps 80`；另用 `seeds=2 steps=30`
  两次运行比对 stdout 验证确定性；`--asan` 构建带 `-fsanitize=address,undefined` 并 `detect_leaks=1`。
- 每步六组检查：
  1. **payload 不变量**：随机 none/bool/int/uint/real（含 NaN/inf/-0/极值）/string/wstring/bytes/pointer/
     object/全部 32 Udata/custom（借用/拥有、text ops）的拷贝/移动/赋值相等与 hash、format 非空、codec 往返
     与再编码规范化和运行时拒绝、两两 compare 反对称/equal⇔compare0/hash 一致、int↔Udata 数值等价；
  2. **tree-codec/2**：随机树（含 custom/Udata/binary label/旧字段）v2 encode→decode→equal(all)、decode_auto、
     再编码字节一致；1–3 字节随机变异后解码必须原子清空或得到可再编码/可 walk 的合法树；随机垃圾拒绝；
  3. **tree-db/2**：随机 DB（payload+旧值+标签+类型属性）serialize_v2→deserialize_v2→再编码一致、payload 相等；
     变异/auto 变异成功则 validate、失败保持原 store 不变；随机垃圾原子失败；
  4. **generic**：随机树（含 object/pointer/custom）copy、`map_values` identity、`filter_clone`/`prune_clone`
     keep-all、`zip_values` pick-a 均 equal(all)、`compare`、`canonical_hash==rooted_iso_hash`、兄弟交换后
     纯结构 isomorphic；`Ctree_map` 20 步随机操作对 `std::map` 差分；`Ctree_payload_map` 16 步三分支数值键
     （int/uint/Udata.int）对 `std::map` 差分与 inorder 校验；
  5. **生命周期压力**：随机 owned custom FuzzPoint（clone/from_text/destroy 计数）与 owned FuzzObj
     （alive 计数）经 Ctree/Ctree_db/Ctree_payload_map/Ctree_map 的拷贝、清空、`map_values` 后每步
     `alloc==free`、`alive` 回到基线；
  6. **变异/边界**：随机 tag/text 解 payload、随机垃圾解 codec/DB（失败清空/原子保留）、随机 Udata
     make/get/copy/hash/codec 一致与运行时拒绝。
- 结果：普通 **`TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250`**；ASan/UBSan/LSan
  **`pass=15234 fail=0 seeds=3 steps=80`**；确定性 ok；全程无泄漏/UB。

### 2.2 O1 错误审计/鲁棒性（`robustness_check.py` + `robustness_main.cpp`，2026-12-30）

- 详见 [08-error-audit-and-optimization.md](08-error-audit-and-optimization.md)（O1–O20 战役）。O1 修复
  `Ctree_db::save_file` 可预测临时文件/跟随符号链接问题：改为 `<path>.tmp.<pid>.<attempt>` + `O_EXCL`/
  `CREATE_NEW` 独占创建（EEXIST 重试 128 次）、短写/EINTR 循环、保留 fsync/close/rename；旧 `<path>.tmp`
  文件/符号链接不再被跟随或覆盖。同步清理 cppcheck 告警（codec 重复条件、B-tree Frame 初始化、C++ cast、
  float token 解码重构）。
- 新门禁：`python3 ai/tree-class/validation/robustness_check.py`（`--asan` 可复跑）；O1/O2 结果
  **`TREE_ROBUSTNESS pass=692 fail=0`**（ASan/UBSan/LSan 692/0）；`cppcheck` 全 `src/tree` 0 findings；O13 DB/codec 数值文本边界在 harness（14 条）与 fuzz 变异中双重复核；O16 增 6 条 `Ctree_map` 损坏环/共享根拷贝/清理回归（686→692）；
  `_GLIBCXX_DEBUG` payload 710/0、generic 925/0。见 08 文档 §3。

### 2.3 O14 深水区：sanitizer / `_GLIBCXX_DEBUG` / analyzer（2026-12-30）

- `robustness_check.py`/`generic_check.py`/`payload_check.py` 新增 `--debug`
  （`-D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC`，可与 `--asan` 组合）；三套件 `_GLIBCXX_DEBUG` 全绿：
  robustness 692/0（O14 当轮 686；O16 +6 后 692）、payload 710/0、generic 925/0；`tree_algo_debug`（`_GLIBCXX_DEBUG` + ASan/UBSan）
  68,077/0。
- 全量 fuzz：normal 21,810/0 + ASan 5,876/0；payload fuzz normal 95,520/0 + ASan 15,234/0；确定性一致。
- GCC `-fanalyzer` 扫描全部 31 个 `src/tree/*.cpp`：13 条 warning 全部位于 libstdc++ 头文件
  （hash bucket malloc-leak ×5、deque/vector/string allocator uninitialized ×8），项目源码 0 条；
  与 ASan/LSan/UBSan、`_GLIBCXX_DEBUG`、`cppcheck` 0 findings 相互印证。详见 08 文档 §16。
- O15 扩展（`map`/`overflow`/`core` 三组 + `--seed-base` 回归种子）把默认 fuzz 提升至 28,260/7,644，
  长跑 58,730/14,208 全绿；详见 08 文档 §17。
- O16：`Ctree_map` 损坏共享/环根的 copy/assign/clear 加固（+6 robustness → 692/0），HLD weight=null
  契约与 DB/codec 数值文本契约写入头文件，matrix `limits` 扩至 22 条；详见 08 文档 §18。
- O19 全量回归：smoke 68,077/0、CLI 393/0、robustness 692/0（ASan/debug 692/0）、payload 710/0、generic 925/0、
  payload fuzz 95,520/15,234、fuzz 28,260/7,644、bench 219/0（n=50k 2314.739ms）、demo 88/189、examples 28/0、
  hardening 29/0 + win_branch=ok、cppcheck 0；全部通过，无新缺陷（见 08 §21）。
- O17：严格告警覆盖全部 29 个 `src/tree/*.cpp`（`-Wpedantic -Wconversion -Wsign-conversion -Wshadow`
  零告警），`hardening_check.py` 增加 WINDOWS_OS=1 分支 stub 语法检查（`win_branch=ok`）；matrix
  `limits` 增至 24 条；详见 08 文档 §19。

## 3. 分结构独立压力测试（agent，未入库）

| 结构/类 | 独立检查量 | 关键场景 |
| --- | --- | --- |
| RB 树 | 262,342 | 随机对照 `std::set`、有序退化、`validate` |
| B 树 | 850,612 | t=2..6、删除重平衡、随机模型 |
| B+ 树 | 8,100,546 | 叶链/范围/顺序/删除/随机模型 |
| Treap | 339,736 | split/merge、随机优先级、`std::set` 对照 |
| Splay | 4,837,979 | 访问 splay、30,000 深链、随机对照、join 删除 |
| LCA | 781,893 | 300 节点全对/随机对、100,000 深链、环/共享拒绝 |
| HLD | 3,607,921 | 90,000 全对、1,200 随机更新+800 极值回绕、100,000 深链 |
| LCT | 3,144 + 随机动态森林 | 800 步 N=60、20,000 深链、根/LCA/路径对照 |
| Codec | 8,662 | 1,000 随机树、93 损坏 + 4,000 fuzz、50,000 深链、1 MiB 标签 |
| DB | 2,153 + 112 内部不变量 | 850 步随机、~70 损坏保持旧状态、50,000 深链、文件原子性 |
| RMQ | 513（92,194 对） | 100,000 深链、20,000 星形、Euler 合法性 |
| Iso | 12,620（+ 中心 848,239） | 400 对暴力 oracle、200 随机变体、50,000 深链、20,000 星 |
| Centroid | 3,257,830 | 随机 brute、100,000 深链（小栈）、10,000 星、全量 validate |
| Leftist | 164,240 + 45,542 白盒 | 2,000 步随机、20,000 升/降序、深左链拷贝/清理 |
| Skew | 17,521 | 2,000 步随机、20,000 升/降序、200,000 深链 256 KB 栈 |

以上独立测试与团队 harness/fuzz 均在 `-fsanitize=address,undefined` + `ASAN_OPTIONS=detect_leaks=1` 下
复跑通过，无泄漏/越界/UB 报告。

## 4. 性能基准与加固（Round 16）

- 文件：`ai/tree-class/validation/bench_main.cpp`（约 2,840 行）+ `bench.py`（`-O2`，默认 `--n 50000`，`--quick`=10000）。
- 命令与结果：

```bash
python3 ai/tree-class/validation/bench.py --quick   # TREE_BENCH pass=219 fail=0 n=10000 total_ms≈0.43s
python3 ai/tree-class/validation/bench.py           # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2.65s (2.35–2.95s load-dependent)
python3 ai/tree-class/validation/bench.py --n 100000 # TREE_BENCH pass=219 fail=0 n=100000 total_ms≈4.5s
python3 ai/tree-class/validation/bench.py --n 200000 # TREE_BENCH pass=219 fail=0 n=200000 total_ms≈10s
```

### 4.1 G14：payload / map / generic / codec v2 性能基准与优化

新增五组 benchmark（`bench_main.cpp`；node 规模 `m=payload_scale(n)` = `n/10` 上限 20000，map 规模 `n/5` 上限 30000；`--quick` 时 m=1000/2000）：

| benchmark | 内容 | checks | n=50k 代表耗时 |
| --- | --- | --- | --- |
| `payload_family` | m=5000 混合 payload（int/string/Udata int/Udata string/real/bytes/owned custom）构建、拷贝+hash、排序、全部 codec 往返+再编码规范化 | 6 | total 16ms（sort 6.8 / codec 6.6 / copy_hash 1.2） |
| `payload_map` | m=10000 混合 int/Udata 键 `Ctree_payload_map` vs `std::map`：随机顺序 insert/find/erase、inorder、缺失键、value 抽查 | 6 | total 61ms（insert 22.4 / find 10.8 / erase 16.9） |
| `template_map` | m=10000 `Ctree_map<long long,long long>` 与 `Ctree_map<long long,tree_payload>` 随机 insert/find/erase/validate | 3 | total 41ms（insert 13.3 / find 5.4 / erase 11.3） |
| `generic_payload_ops` | m=5000 平衡负载树：map_values identity、filter_clone/prune_clone keep-all、zip pick-a、compare、walk、canonical_hash/rooted_iso_hash | 9 | total 85ms（map_values 12.8 / zip 10.7 / canonical_hash 5.5） |
| `payload_codec_db` | m=5000 含 custom/Udata/string/int：v2 encode/decode/再编码 + DB 构建/建立/序列化 v2/反序列化/校验/再编码 | 8 | total 84ms（decode_v2 11.5 / db_deserialize 22.1 / db_verify 9.9） |

新增 32 项检查（187 → **219**）；n=50k G14 首次实测 2653ms，G19 全回归实测 **2490ms**（其中五组新基准约 290ms），n=10k 约 427ms。

**G14 优化（语义与哈希值不变）**
- `tree_generic.cpp`：`validate_shape` 的去重集合由 `std::set` 改为 `std::unordered_set`；`GenericGraph` 删除未使用的
  `std::map<const tree_node*,size_t> index`，`build_generic_graph` 用局部 `std::unordered_set` 做重复/环检测。
  形状校验与图构建（equal/compare/map_values/filter_clone/prune_clone/hash/rooted_iso/isomorphic/canonical_hash 共用）
  由 O(n log n) 成员查找降为均摊 O(1)；5000 节点 payload 树 `canonical_hash` 实测 9.0ms → **5.5ms（约 -39%）**，
  结果与既有哈希完全一致（generic 925 检查 + payload fuzz 95,520 检查复验）。
- `payload_map` benchmark 的 find 使用单次 `find_value`（原实现重复查询并每键构造期望字符串），测得 find 21.6ms → 10.8ms。

- n=50,000 代表性分项（历史 2026-12-28 数据，负载相关，仅供量级参考；G14 后总耗时约 2.65s）：

| benchmark | 主要耗时（ms） | 说明 |
| --- | --- | --- |
| `ctree_chain_build` | total 181.6（build 24.1 / size+height 37.7 / copy 21.3 / clear 21.2） | 50k 深链 `new_child` 无 O(n²)；`owned_nodes` 的 set 使其实际 O(n log n)；拷贝/清理同 |
| `ctree_star_build` | total 169.5（build 14.9 / size+height 33.0 / copy 15.9 / clear 17.5） | 50k 叶星形 |
| `lca` | total 96.2（build 19 左右 / query 约 31，q=20000） | 链建 + O(n log n) LCA 索引 |
| `rmq` | total 88.9（build 约 27 / query 约 24） | Euler 2n-1 + 稀疏表 |
| `hld` | total 75.7（build 约 20 / query 约 9） | 50k 链、20k 路径查询；另含 255 节点多链分支校验 |
| `tree_db` | total 396.8（50k）；100k 821.4（deserialize 约 291） | 50k 链约 1.47 MiB 文本 |
| `codec` | total 167.3（50k）；100k 348.7（text_len≈1.99 MiB） | 50k 链约 0.99 MiB 文本 |
| `lct` | total 83.8（m=25000）；100k 160.0（m=50000，link 87.5/query 33.2） | 25k 链 link + 20k 路径查询 |
| `centroid` | total 86.7（m=25000）；100k 190.6（build 74.7/validate 72.8） | 25k 链点分治 + 全量 validate |
| `iso` | total 191.7（m=25000）；100k 383.0（iso 75.3/hash 100.8，m=50000） | 25k 链拷贝同构/哈希 |
| `ordered_*` | BST 39.2 / AVL 35.7 / RB 44.4 / B-tree 18.7 / B+ 24.9 / Treap 59.9 / Splay 53.3 | 25k 随机键插入+查询+validate |
| `meldable_*` | heap 5.2 / leftist 30.5 / skew 48.2 | 25k push + pop 升序 |
| `misc` | 78.9（segment/Fenwick/UF/Trie） | 50k/25k 规模 |

- **Round 16 建树优化**：`tree_node::add_sub_node` 对无子叶节点跳过祖先链（叶子不可能是祖先），重复子通过
  维护的 `parent` 链接判定；`Ctree::new_root` 与拷贝路径直接追加根（`add_root` 保留外部根去重扫描，空表快
  路径）。`new_child` 建深链/星形不再 O(n²)：20 万节点链 build 约 103 ms、星形约 83 ms（约 2×/倍增长）；
  实际为 O(n log n)，因 `owned_nodes` 是 `std::set`（`new_node`/clone 每节点 O(log n)）且 `size/height/clear`
  依赖 set/map。若调用方**直接篡改 `sub_node` 且不维护 `parent`**，重复/环检测依赖不变量，属已声明边界。
  外部反复 `add_root()` 仍 O(roots) 查重；`remove_root`/`root(index)` 也线性扫 list（均不在 benchmark 热路径）。
  严格 O(n) 需替换 `owned_nodes` 容器（未做，n≤200k 实际无问题）。
- **加固门禁** `hardening_check.py`（G15 起 11 文件；O17 扩至全部 29 个 `src/tree/*.cpp` + Windows 分支语法检查）：
  1) 对 `tree.cpp`、`tree_rmq.cpp`、`tree_iso.cpp`、`tree_centroid.cpp`、`tree_leftist.cpp`、`tree_skew.cpp`、
     `tree_db.cpp`、`tree_codec.cpp`、`tree_payload.cpp`、`tree_generic.cpp`、`tree_map.cpp`（含 `tree_map.h`）
     以 `-Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror` 语法检查 → **全部零告警**；
     G15 另验证 `tree_map.cpp` 在不加 `-Wno-unused-parameter` 时也零告警（清理了四个 insert 递归 helper 的
     未使用 `parent` 形参并简化公开 `insert/insert_or_assign` 的根处理，行为不变）。
  2) 全 `src/tree` 源码审计：无 `#ifdef`、无 `atoi/atol/system/popen`、无非 64 位 `long` 数据（`tree_db.cpp`
     Windows `DWORD` 的 `unsigned long` 例外，LLP64 上正确）。
  3) `g++ -m32` 可用时再做 32 位语法检查；本机无 32 位 libstdc++ 头文件 → `m32=skipped`，32 位可移植性由
     `portability64_audit.py`（pass）做源码级保证。
  4) G12 新增 Udata/Object 代码、G13 fuzz harness 与 G14 `tree_generic` 优化均在门禁内；`tree_map` 模板在
     `tree_map.cpp` 实例化 `tree_payload` 键/值后同样通过严格告警。
  5) 旧文件仍存在已知告警类别（不纳入默认门禁）：`tree_lct.cpp` 约 65 处 `int→size_t`（`-Wsign-conversion`）、
     `tree_btree/tree_bplus` 迭代器差 `-Wsign-conversion`、`tree_bst/avl/rb/treap/splay/btree/node` 构造参数
     `-Wshadow`；均为既有风格与安全索引（经 harness/fuzz/ASan 验证），仅在开启额外告警时出现。
- 限制：计时受机器负载与编译优化影响（n=50k G14 后观察到 2.35–2.95 s，典型 2.65 s），不设硬阈值；benchmark 检查的是**正确性 + 规模行为**，不是绝对性能承诺；n=200k 时内存占用较高（DB/codec 文本与结构并存仅在同一 benchmark 内局部作用域）。

## 5. 复跑与限制

```bash
python3 ai/tree-class/validation/smoke.py          # TREE_ALGO pass=68077 fail=0; real_headers=ok files=29
python3 ai/tree-class/validation/actions_check.py  # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py      # TREE_CLI pass=393 fail=0
python3 ai/tree-class/validation/fuzz.py           # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0
python3 ai/tree-class/validation/fuzz.py --no-asan --seeds 1 --steps 20 --seed-base 3  # pinned regression seed
python3 ai/tree-class/validation/fuzz.py --no-asan --seeds 2 --steps 30   # 快速冒烟
python3 ai/tree-class/validation/payload_fuzz_check.py       # TREE_PAYLOAD_FUZZ pass=95520 fail=0 (+ determinism)
python3 ai/tree-class/validation/payload_fuzz_check.py --asan # asan pass=15234 fail=0
python3 ai/tree-class/validation/examples_check.py          # TREE_EXAMPLE pass=28 fail=0
python3 ai/tree-class/validation/robustness_check.py        # TREE_ROBUSTNESS pass=692 fail=0 (+ --asan/--debug)
python3 ai/tree-class/validation/generic_check.py --debug  # TREE_GENERIC pass=925 fail=0 (_GLIBCXX_DEBUG)
python3 ai/tree-class/validation/payload_check.py --debug  # TREE_PAYLOAD pass=710 fail=0 (_GLIBCXX_DEBUG)
python3 ai/tree-class/validation/demo_check.py              # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
python3 ai/tree-class/validation/bench.py --quick  # TREE_BENCH pass=219 fail=0 n=10000
python3 ai/tree-class/validation/bench.py          # TREE_BENCH pass=219 fail=0 n=50000
python3 ai/tree-class/validation/hardening_check.py # hardening_check=ok files=11 warnings=0 m32=skipped
```

- 所有 fuzz/独立测试在 Linux x86_64 + g++ 下运行；Windows/MSVC 未实编，`Ctree_db` 的 Windows 文件分支
  仅做语法桩检查。
- Fuzz 值域控制在安全范围（避免 `long long` 溢出 UB）；`long long` 补码回绕语义由专门测试覆盖
  （HLD/segment/Fenwick）；不把溢出当 fuzz 失败。
- `fuzz.py` 默认同时编译/运行普通与 ASan，耗时约 5 分钟；CI/快速迭代用 `--no-asan` 或调小 seeds/steps。
- `payload_fuzz_check.py` 是独立的 payload 专项 fuzz（G13）；默认普通跑 6×250 步、ASan 跑 3×80 步并校验
  确定性；可用 `--seeds/--steps/--asan-seeds/--asan-steps` 调整。
- `examples_check.py` 是 G16 可运行示例门禁；`generic_payload_demo.cpp` 同时是 07 文档 §6.1 的完整示例源码。
- 独立 agent 测试位于 `/tmp`，未入库；其数字作为验证证据记录在本表与各轮 `PROGRESS.md`。
- 已知未覆盖：真实 `Ciwant` 主程序注册 CLI、>2^31 节点、多线程并发、Windows 持久化分支、与
  `src/algorithm/graph` 互操作。
