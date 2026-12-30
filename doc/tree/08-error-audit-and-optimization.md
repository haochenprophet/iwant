# 08 Tree 错误检查与代码优化（O1–O20）

> 目标：在 `src/tree` 开展 20 轮错误检查与代码优化，追求世界级 tree 代码质量——正确性、内存/生命周期安全、
> 边界与契约、可移植性、性能与可维护性；每轮发现并修复真实问题、补充回归/差分/ASan/fuzz 证据、同步文档/KB/
> 矩阵/PROGRESS，所有门禁通过后才提交推送。
> 关联文档：[01 总览](01-tree-algorithm-library.md)、[04 验证](04-validation-and-fuzz.md)、
> [06 审计](06-audit-report.md)、[07 通用负载](07-generic-payload.md)。
> 验证入口：`python3 ai/tree-class/validation/robustness_check.py`（`TREE_ROBUSTNESS`，本轮 O1 起）。

## 1. 方法与原则

- **静态分析**：`cppcheck --enable=warning,performance,portability`、`g++ -fanalyzer`、严格告警
  (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`)；对静态分析可证实的问题
  修根因，不简单 suppress。
- **动态验证**：ASan/UBSan/LSan；`-D_GLIBCXX_DEBUG -D_GLIBCXX_ASSERTIONS` 容器/迭代器调试模式；既有
  payload/generic/fuzz/CLI/DB 差分测试；新增 `robustness_main.cpp` 针对每个发现做最小复现回归。
- **对抗性审查**：文件系统原子写/符号链接/并发命名、输入解析边界、整数溢出/回绕、资源上限、环/共享节点、
  所有权与异常安全、迭代器/引用生命周期、平台宽度与 CRLF。
- **兼容性**：不破坏既有 public API/格式（tree-codec/1、tree-db/1 字节兼容；v2 显式）；必要时只做内部实现
  与行为修复，并在文档说明契约。
- **性能**：每次优化以 benchmark 前后数据 + 输出一致性（哈希/格式/差分）为证据；不牺牲正确性。
- **每轮流程**：错误/优化点 → 最小修复 → 回归/对抗测试 → ASan → 相关门禁 → 文档/KB/矩阵/PROGRESS →
  英文单行提交 → 推送（失败最多重试 3 次并记录）。

## 2. 20 轮计划

| 轮次 | 重点 | 状态 |
| --- | --- | --- |
| O1 | 静态分析落地、`Ctree_db::save_file` 原子临时文件安全（O_EXCL/符号链接/短写）、codec/B-tree/payload 静态清理 + robustness 套件 | done |
| O2 | `tree_payload` 数值/Udata/codec 边界审计（跨类型比较/哈希、NaN/-0、整数/浮点转换、token 上限）与修复 | done |
| O3 | `Ctree_map`/`Ctree_payload_map` 迭代器、erase、区间、比较器/ctx、拷贝/移动/自赋值与异常安全审计 | done |
| O4 | `Ctree_generic` 遍历/visitor/walk_objects/enter-leave/skip-stop/环共享/非法输入审计 | done |
| O5 | `tree_generic` 比较/相等/同构/规范哈希/谓词与 traits 差分审计 | done |
| O6 | `tree_generic` 变换/剪枝/zip/路径/DP 溢出/负值/共享森林/失败原子性审计 | done |
| O7 | `tree_codec` 编解码器边界/变异/CRLF/二进制标签/上限/custom registry 审计与修复 | done |
| O8 | `Ctree_db` 内存 API/索引/validate/deserialize v1-v2-auto/变异原子性审计 | done |
| O9 | CLI 参数解析/文件/别名/payload/错误/退出码/帮助审计与修复 | done |
| O10 | `Ctree`/`tree_node` 所有权/拷贝/自赋值/环/外部节点/异常安全审计 | done |
| O11 | HLD/LCT/LCA/RMQ/iso/centroid/heap/leftist/skew/trie/segment/Fenwick/UF 边界、溢出、深栈审计 | done |
| O12 | BST/AVL/RB/B/B+/Treap/Splay 删除/order-stat/validate/深树与随机差分审计 | done |
| O13 | 热点性能剖析与优化（payload 比较/哈希/拷贝、generic、map、DB、codec），benchmark 前后对比 | done |
| O14 | 内存/UB 深水区：ASan/UBSan/LSan + `_GLIBCXX_DEBUG` + analyzer/cppcheck 全量复跑与修复 | done |
| O15 | Fuzz 扩展：新增对抗/差分 fuzz 组与回归种子，长跑验证 | done |
| O16 | API/契约/示例/KB/矩阵文档同步与限制清单更新 | done |
| O17 | 可移植性/64 位/告警/Windows 分支审查与加固 | done |
| O18 | 全量审计：扩展 O 战役 objective checker、矩阵/覆盖/边界复核 | done |
| O19 | 全门禁回归（smoke/payload/generic/robustness/fuzz/bench/CLI/demo/repo）+ 修复 | done |
| O20 | 最终收尾：文档/PROGRESS/审计、提交推送、远端确认、目标关闭 | done |

## 3. O1：静态分析落地 + DB 原子临时文件安全（2026-12-30）

### 3.1 发现

1. **`Ctree_db::save_file` 临时文件可预测且跟随符号链接**（`src/tree/tree_db.cpp`）：
   - 原实现 `temp = path + ".tmp"; fopen(temp, "wb")`，固定名、无 `O_EXCL`/`CREATE_NEW`；若同目录存在
     `<path>.tmp` 符号链接（或并发保存），会跟随/截断其他文件，违反 AGENTS §6“临时文件同目录独占创建
     (`O_CREAT|O_EXCL` / `CREATE_NEW`)、重试计数”的硬规则，也存在 TOCTOU/并发覆盖风险。
   - 原写文件用单次 `fwrite`，未处理短写/EINTR 重试。
2. **`tree_codec.cpp` 重复嵌套 `if (state == codec_expect_header)`**（cppcheck `identicalInnerCondition`）：
   合并重复条件，逻辑不变但属明显笔误/维护隐患。
3. **cppcheck `uninitStructMember`**：`tree_btree.cpp` 的 `inorder`/`validate` 局部 `Frame` 字段依赖使用模式
   初始化；虽当前路径不读未初始化字段，但显式构造初始化可消除隐患与静态告警。
4. **`tree.cpp` C 风格向下转换**（cppcheck `dangerousTypeCast`）改为 `static_cast`。
5. **`tree_payload.cpp` 浮点 token 解码**：重构 `pc_decode_float`（局部 `float`/`uint32_t` + `memcpy`）以
   消除 cppcheck 对引用 memcpy 的越界误报，并补充已知 bit 模式/NaN/-0/inf 回归。
6. **缺少 O 战役专用回归入口**：新增 `robustness_main.cpp` + `robustness_check.py`。

### 3.2 修复

- `save_file`：
  - 临时名改为 `path + ".tmp.<pid>.<attempt>"`，循环最多 128 次；以 `open(..., O_WRONLY|O_CREAT|O_EXCL, 0666)`
    （Windows `_open(..., _O_CREAT|_O_EXCL|_O_BINARY, ...)`）独占创建，`EEXIST` 换下一个 attempt；任何已存在
    文件/符号链接（包括旧 `<path>.tmp`）都不会被跟随或覆盖。
  - `fdopen` 后使用 `db_write_all` 循环写完整缓冲（短写继续、EINTR `clearerr` 重试、硬错误报错）；保持
    `fflush` → `fsync`/`_commit` → `fclose` 检查 → `rename`/`MoveFileExA` 原子替换与失败清理。
  - 旧 `<path>.tmp` 名字不再使用，行为兼容（既有测试“save 后无 `<path>.tmp`”仍通过）。
- `tree_codec.cpp` 删除重复 `if`；`tree.cpp` 改 `static_cast`；`tree_btree.cpp` 两个局部 `Frame` 加默认构造
  初始化；`tree_payload.cpp` 重构 float 解码。
- 校验：`cppcheck` 全 `src/tree` **0 warning/error**；`g++ -fanalyzer` 对
  tree/tree_db/tree_codec/tree_payload/tree_generic/tree_map 无告警；`_GLIBCXX_DEBUG` 下 payload 710/0、
  generic 925/0 通过。

### 3.3 回归测试（`robustness_main.cpp`，35 检查）

- DB 原子临时文件（POSIX 符号链接攻击面）：
  1. 旧 `<path>.tmp` 为指向受害文件的符号链接：`save_file` 成功、受害文件内容不变、符号链接未被覆盖、
     保存内容可回读；
  2. 精确候选 `path + ".tmp.<pid>.0"` 为符号链接：`O_EXCL` 触发 EEXIST 跳过到 `.1`，受害文件不变、候选链接
     未动、无 `.1` 残留、保存内容可回读；
  3. 旧 `<path>.tmp` 为普通文件：内容保持不变；
  4. 目标目录不存在：`save_file` 失败且 `err` 非空、不产生临时文件；
  5. 正常保存后无 `.tmp`/候选残留。
- 浮点 Udata codec：1.0/-0.0/+inf/NaN 编码 roundtrip；已知 token（`1:00000000`/`1:80000000`/`1:3f800000`/
  `1:7f800000`/`1:7fc00000`）解码；`udata.float` tag。
- codec 严格性：重复 `tree-codec/2` 头原子失败；CRLF 空森林 `tree-codec/2\r\nroots 0\r\n` 正常解码。
- 结果：`TREE_ROBUSTNESS pass=35 fail=0`（普通 + ASan/UBSan/LSan 35/0）。

### 3.4 计数与门禁

- `src/tree`：61 文件；25,963 → **26,056 行**（+93）；codebase-map 257,034 行；29 组件/36 算法/40 generic/
  33/35 CLI 不变；VS 7643/7486 不变。
- 新验证：`robustness_check.py`（`TREE_ROBUSTNESS pass=35 fail=0`，ASan 35/0）；矩阵 validation 13→14 条、
  gates 8→9 组；新增 `robustness_checks=35`。
- 回归：smoke 68,077/0；payload 710/0；generic 925/0；CLI 303/0；hardening 11/0；robustness 35/0（ASan 35/0）；
  matrix/objective 待同步后复跑。

## 4. O2：tree_payload 数值/Udata/codec 边界审计（2026-12-30）

### 4.1 发现并修复的真实缺陷：custom 比较回退不对称

`tree_payload.cpp` 的 `compare_custom` 在 A 无 `compare/equal`、B 仅有 `equal` 且 tag 相同的情况下，若
`B.equal(a,b)` 为真直接 `return 1`（应为 `0`）。由此 `compare(A,B) > 0` 而 `compare(B,A) == 0`，破坏
全序反对称性与 `operator==` 对称性（可通过同 tag 的不同 ops 表触发）。
修复：`return 1` → `return 0`；新增回归构造两个同 tag ops 表（A 无回调、B 仅 equal），验证双向 compare 均 0、
`a==b`/`b==a`、`a<b`/`b<a` 均 false。`hash` 一致性仍要求调用方为同 tag 提供一致回调（边界已记录）。

### 4.2 对抗性测试（`robustness_main.cpp` 35 → 68 检查，+33）

- **跨类型数值全序/哈希**：bool/int/uint/real 与 Udata bool/char/uchar/wchar/short/ushort/int/uint/long/ulong/
  ll/ull/float/double 共 67 个值（含 `LLONG_MIN/MAX`、`ULLONG_MAX`、`2^63`、`-0.0`、`±inf`、NaN、`1e19`、
  `2^64` 边界）两两 `compare` 反对称、`compare==0 ⇔ ==`、`<`/`>` 与 compare 一致、相等→哈希一致（双向）；
- **已知规范等价**：`1`（int/uint/real/Udata bool/int/double）相等且哈希一致；`LLONG_MIN == -2^63 real`；
  `2^63 uint == 2^63 real`（含 `num:u` 哈希桶）；real NaN == Udata float/double NaN 且哈希一致；
  `-0.0 == 0` 跨 real/Udata float；
- **转换边界**：`to_int/to_uint/to_real` 覆盖 LLONG_MIN/MAX、ULLONG_MAX、`2^63`/`-2^63` real、1.5、Udata
  bool/ll/ull/NaN；无 UB（ASan/UBSan 68/0）；
- **codec 边界**：i64/u64 溢出/负值拒绝与极值接受；`udata.int` 缺冒号/空 token/前导空格/`+5` 拒绝；
  `udata.none`/短/非十六进制 float 拒绝；大写 float bits 接受且 len 保留；Udata int len=7 往返保持；
  binary Udata string（含 NUL）往返；null/empty token（`-`/`.`）与 len 保留；bytes roundtrip。
- 未发现其他数值/Udata/codec 缺陷；`cppcheck` 仍 0 findings。

### 4.3 结果

- `TREE_ROBUSTNESS pass=68 fail=0`（普通）+ ASan/UBSan/LSan **68/0**；payload 710/0；generic 925/0。
- `src/tree` 行数 26,056 不变（`return 1`→`return 0` 单行修正；O3 后当前 26,073）；robustness_checks 35→68；
  matrix validation 结果、gates、文档/KB/README/AGENTS/objective 同步；optimization_round=2。
- 回归：smoke 68,077/0（随后全量复跑）；payload 710/0；generic 925/0；matrix/objective 绿灯。

## 5. O3：Ctree_map / Ctree_payload_map 迭代器、异常安全与区间优化（2026-12-30）

### 5.1 发现并修复的真实缺陷（异常安全）

1. **`Ctree_map` 拷贝赋值不满足强异常保证且可能泄漏**：原实现先 `clear()` 再 `clone_subtree()`；若
   Key/Value 拷贝构造抛出，目标 map 的旧内容已丢失，且 `clone_subtree` 递归 `new` 已建节点未释放。
   修复：`clone_subtree` 用 try/catch + `destroy_subtree` 清理半成品后重抛（AVL 深 O(log n)）；
   拷贝赋值改为 copy-and-swap（`Ctree_map tmp(other); swap(tmp)`），构造失败时 `*this` 不变。
2. **`Ctree_map` 移动赋值在比较器拷贝抛出时可能双重持有节点**：原实现 `clear(); root=other.root;
   comp=other.comp; other.root=nullptr;`；若 `comp` 拷贝抛出，两个 map 指向同一批节点（后续析构双删）。
   修复：先 `Ctree_map tmp(std::move(other))`（失败时 other 仍拥有原节点），成功后再 swap。
3. 迭代器稳定性/`erase(iterator)` 经审计正确（AVL 旋转不搬节点；先取 next 再按键删除；返回后继）。
   注意：迭代器持有 owner map 以供 `--end()` 使用；map `swap` 后元素迭代器仍指向有效节点，但旧 `end()`
   迭代器执行 `--` 会按旧 owner 查找（应使用新 map 的 `end()`）；属标准容器式边界，记录于限制。

### 5.2 性能优化

- **`Ctree_map::range_count(lo, hi)` O(k + log n) → O(log n)**：利用已有 `rank`（子树 size 计数）与
  `contains`：`[lo,hi]` 数量 = `rank(hi) - rank(lo) + (contains(hi) ? 1 : 0)`；`hi < lo` 返回 0。
  语义与逐项遍历完全一致（321 项检查中 15×15 全组合差分验证）。

### 5.3 新增回归（`robustness_main.cpp` 68 → **321** 检查，+253）

- 异常安全：`ThrowKey` 可配置第 N 次拷贝抛异常；验证拷贝构造中途失败（无泄漏，ASan；源完好）、
  拷贝赋值失败（目标保持 3 个旧条目，强保证；源完好）、移动赋值/自移动/自拷贝、普通拷贝；
- 迭代器/查询差分：10 键 + 随机边界，前向/反向（`--end()`）、`++/--` 前后缀、iterator→const_iterator、
  begin/end/cbegin/cend；`lower_bound/upper_bound/equal_range/find_it/rank/kth/min/max/floor/ceil/
  predecessor/successor` 与 `std::map` 对照；`range`/`range_count` 对 `lo,hi ∈ [-2,12]` 全 225 组合
  （含 `hi<lo`、缺失端点）与模型一致；
- erase/稳定性：erase 其他节点后既有迭代器仍有效；`erase(iterator)` 返回后继；`erase(range)` 返回 last
  并精确删除 `[first,last)`；`erase(end)` 无操作；逐个 erase(begin) 清空并 validate；
- 比较器/ctx：`ReverseLess` 状态比较器的 copy/move/assign/swap/self-assign 保持顺序与状态；
  `Ctree_payload_map` 自定义 comparator+ctx 的 copy/move/assign/self-assign 保持 comparator/ctx/值/validate。

### 5.4 结果

- `TREE_ROBUSTNESS pass=321 fail=0`（普通）+ ASan/UBSan/LSan **321/0**；payload 710/0；generic 925/0；
  smoke 68,077/0；hardening 11/0；`cppcheck` 0 findings。
- `src/tree` 行数 26,056 → **26,073**（+17）；codebase-map 257,051；robustness_checks=321；
  optimization_round=3；docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 6. O4：Ctree_generic 遍历/visitor/enter-leave 边界审计（2026-12-30）

### 6.1 发现并修复的真实缺陷

1. **森林 inorder 根 index 错误**：`walk_inorder` 根帧硬编码 `index=0`，而 G12 约定森林遍历根 index 为根在根列表中的位置；
   `walk`/`walk_forest`/`walk_objects` 的 inorder 在森林下第 2+ 个根都报 0。修复为传入 `root_index`；pre/post/level
   原本已正确。新增森林 inorder 顺序/根 index/parent/depth 与 pre/post/level 根 index 回归。
2. **空回调导致空指针崩溃**：`walk`/`walk_forest` 对 `visit==nullptr`、`walk_enter_leave` 对 `enter/leave==nullptr`
   直接调用回调（段错误）。现在入口统一校验：空回调返回 `tree_walk_invalid` 并置 `stats.invalid=true`（即使 root/森林为空）；
   合法回调 + null/空树仍返回 continue、stats 归零（`max_depth=-1`）。
3. **空树/空根 + 非法 order 未报 invalid**：`walk_one` 仅在存在根时调用，导致 `walk(nullptr, (TreeOrder)9, ...)`、
   空 Ctree/空根列表/`walk_objects` 返回 continue 而非 `tree_walk_invalid`。`walk_forest_impl` 现先统一校验 order
   （4 个合法枚举）与 visit，再遍历。
4. `walk_enter_leave` 根/森林入口与 impl 均加空回调校验（防御性一致）。

### 6.2 审计确认（无缺陷）

- 环/共享节点：`seen` 全局去重、`stats.repeated`、跳过后继；pre/post/level/inorder 与 enter/leave 均不会死循环；
- skip/stop/invalid：preorder skip 不进入子树；inorder skip 跳过右子树；postorder skip 视为 continue；level skip 不入队；
  enter skip 仍调用 leave；enter stop 不调用 leave；leave stop 终止；非法返回值置 `invalid`；均与文档一致；
- enter/leave 森林计数/顺序、根/子 index、null 子占位、深度统计正确；`walk_objects` 非法 order/空输入现随 walk 统一返回 invalid。

### 6.3 新增回归（`robustness_main.cpp` 321 → **355** 检查，+34）

- 森林两棵树：inorder 节点顺序、根 index 0/1、父/深度/统计；pre/post/level 根 index；空根/空 Ctree/空 roots 合法与非法 order；
- `walk`/`walk_forest`/`walk_objects` null 回调、null 根、空输入、非法 order、stats.invalid/visited/max_depth；
- `walk_enter_leave`：空 enter/leave、空根/空 Ctree、森林 enter/leave 10 事件顺序与计数、enter skip 仍 leave、enter stop 不 leave、
  leave stop、非法返回、root/child index。

### 6.4 结果

- `TREE_ROBUSTNESS pass=355 fail=0`（普通）+ ASan/UBSan/LSan **355/0**；generic 925/0；payload fuzz 95,520/0 + determinism；
  smoke 68,077/0；hardening 11/0；`cppcheck` 0 findings。
- `src/tree` 26,073 → **26,095 行**（+22）；codebase 257,073；robustness_checks=355；optimization_round=4；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 7. O5：compare/equal/iso/hash/predicates/traits 差分审计（2026-12-30）

### 7.1 发现并修复的真实缺陷：森林 compare 未校验尾随畸形根

`Ctree_generic::compare(Ctree, Ctree, out, ...)` 原实现边遍历根边比较：
- 根数不同时在 `i >= root_count` 直接返回 `out=±1`，不校验多出侧的根；
- 公共前缀出现差异时提前返回，不校验后续根；
- 两森林完全相同时若其中含畸形根（环/共享/null 子），也会在到达前提前返回或未校验。

因此“畸形输入 → false 且 `out` 不变”的契约被违反：例如 `a` 为单根，`b` 为同值根 + 自环根，原 `compare(a,b)` 返回
true/`-1`。修复：比较前先对两森林所有非空根调用 `validate_shape(root,false)`；任一畸形立即返回 false 且不改
`out`。新增 6 项回归：根数差异合法、多出侧畸形根（双向）、root0 已差异但尾随畸形根、相同畸形森林、null/malformed
组合、合法/畸形 `compare` 原子性。

### 7.2 契约澄清（traits compare/equal 一致性）

`equal`/`is_symmetric` 用 `equal_node`，`compare`/`iso*` 用 `compare_node`（或 payload 默认）；若调用方只提供
`equal_node` 且与 `compare_node` 不一致，`compare==0` 与 `equal` 可能不同。已在 `tree_generic.h` 的 G4/compare
注释与 `doc/tree/07` 明确：自定义等价需提供一致的 `compare_node`+`equal_node`+`hash_node`，并说明森林 compare
的全根预校验与畸形原子性。

### 7.3 新增差分测试（`robustness_main.cpp` 355 → **418** 检查，+63）

- **flags 矩阵**：克隆树 8 种 flags 组合下 `equal`/`compare==0`/`content_hash` 一致；仅值/标签/类型属性变化时
  各 flag 的选择性；value/label 比较方向；child_count 排序；
- **森林与 null 规则**：畸形尾随根/公共前缀、根数差异、相同畸形森林、null-vs-malformed 原子性、null==null；
- **谓词**：`is_binary_tree`/`is_bst`（合法、重复、无序、非二叉、反向 compare trait）、`is_symmetric`（镜像 true、
  值差异 false、标签忽略、null true）、`find_value`（payload/数值等价/旧字段/未命中/null）；
  `find_if/count_if/any/all`（先序首匹配、共享子只计一次、短路调用次数、null 谓词/根规则）；
- **同构/哈希**：子序置换 rooted/unrooted、重叠同树、纯结构 flags、路径改根（unrooted true/rooted false/iso_hash
  不变）、星形改根、节点数/环/null 拒绝、label/type/property flags；type-based traits 使 payload 不同的树
  equal/compare/content_hash/canonical_hash/rooted_iso_hash/iso/rooted_iso 全一致；
- **森林哈希**：`content_hash` 根序敏感、`canonical_hash` 根序无关、空森林稳定、畸形根失败且输出不变；
  `canonical_hash(root) == rooted_iso_hash(root)`。
- 审计未发现其他 compare/equal/iso/hash/predicate 缺陷；`cppcheck` 0 findings。

### 7.4 结果

- `TREE_ROBUSTNESS pass=418 fail=0`（普通）+ ASan/UBSan/LSan **418/0**；generic 925/0；smoke 68,077/0；
  hardening 11/0；payload fuzz 95,520/0 + determinism。
- `src/tree` 26,095 → **26,116 行**（+15）；codebase 257,094；robustness_checks=418；optimization_round=5；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 8. O6：transform/prune/zip/path-DP 溢出、负权、共享森林与失败原子性审计（2026-12-30）

### 8.1 发现并修复的真实缺陷

1. **G5 权重聚合未按契约拒绝畸形树**（[tree_generic.cpp](/home/hunter/github/iwant/src/tree/tree_generic.cpp)）：
   G5 节约定所有函数要求良构树、畸形输入返回 false 且聚合 out 不变；但 `sum_weights`/`min_weight`/`max_weight`
   直接走 `walk`（环/共享/null 子安全跳过），对畸形树仍返回 true 并累计（如环树 sum 得 7、null 子树被忽略）。
   修复：三函数先 `validate_shape(root,false)`，畸形返回 false、out 不变；空根规则保持不变（sum 0/true，min/max
   false/out 不变）。
2. **`map_values` / `prune_clone` / `zip_values` 丢失旧字段 `data`**：`filter_clone`（`copy_legacy_fields`）复制
   `node->data`，G11 文档要求 deep clone / legacy fields；但 map/prune/zip 仅复制 `value/type/property/label`。
   修复：三者复制 `data`（zip 取 `a` 的 data），与 filter_clone 一致；`map_values`/prune 契约补充 data。
3. **`zip_values` 形状不匹配时仍先调用回调**：深层才发现的形状差异会让 `fn` 在失败前产生副作用。修复：调用 fn
   前先用迭代 `g11_same_ordered_shape` 验证有序形状（两者已先 validate_shape）；不匹配时 fn 调用 0 次、out 清空。

### 8.2 审计确认（无缺陷）

- `path_nodes`：root 定根、忽略 parent、a..b 含端点、同点、到根、未知/不可达/null/畸形均 false 且 out 清空；
- `fold_path`：stop 提前结束 true 且 count 含已处理节点；非法返回 false 且 count 为已处理数；skip 视为 continue；
  null 回调/缺失路径 false/count=0；
- `path_sum` 64-bit 无符号回绕；min/max 负值/有符号比较；失败 out 不变；`max_path_sum` 单负/负权路径/空树 0；
  MIS 负权允许空集→0；畸形（null 子/环/共享）均 false 且 out 不变；溢出按无符号回绕（既有 20k 深链与随机对照）；
- `map_values`/`prune_clone`：失败清空、null 根/回调、环/共享、森林顺序、提升顺序既有测试通过；
- `transform_payloads`：非事务；回调 false 恢复当前节点、先前成功节点保留、count 正确；null 回调 false。

### 8.3 新增回归（`robustness_main.cpp` 418 → **452** 检查，+34）

- 权重聚合畸形（null 子/环/共享）原子拒绝；sum 溢出回绕、min/max 极值、空/null 规则；path_sum 回绕与失败保留；
  负权 path min/max、max_path_sum 负单点/4+2+5=11、MIS 空集；fold stop/invalid/skip/null/缺失路径的 count 与调用序列；
- map_values/prune_clone/zip_values/filter_clone 对 int/ll 旧 `data` 的复制与 value/type/property/label 保持；
   zip 形状不匹配回调 0 次；zip 旧字段取 a、payload 取 fn；transform 失败仅恢复当前节点。

### 8.4 结果

- `TREE_ROBUSTNESS pass=452 fail=0`（普通）+ ASan/UBSan/LSan **452/0**；generic 925/0；smoke 68,077/0；
  hardening 11/0；`cppcheck` 0 findings。
- `src/tree` 26,116 → **26,158 行**（+42）；codebase 257,136；robustness_checks=452；optimization_round=6；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 9. O7：tree_codec 解析/编码边界、CRLF、二进制、limits 与 registry 审计（2026-12-30）

### 9.1 发现并修复的真实缺陷：`max_nodes` 可绕过 1,000,000 硬上限

`tree_codec.cpp` 的 `codec_max_nodes` 注释声明“encode/decode 共享硬上限，decode 拒绝更大声明”，但
`decode`/`decode_v2` 仅把调用方传入的 `max_nodes` 直接用于 `roots`/`child_count`/`created` 校验；调用方传入
`max_nodes=2000000` 即可接受 `roots 1000001` 或 `child_count 1000001` 的文档（编码器本身永远无法产生 >1M 节点），
与文档“硬上限 1,000,000”和类注释“limits match v1”不一致，也削弱了对外部输入的边界保证。
修复：`decode`/`decode_v2`（`decode_auto` 透传）在解析前将 `max_nodes` 钳制到 `codec_max_nodes`——调用方只能降低
上限、不能提高；超硬上限的声明在字段解析阶段即报 `bad roots`/`invalid child count`。头文件同步说明。

### 9.2 审计确认（无缺陷）

- v1 编码：根/子序、null 根/子、环/共享、label >1MiB、节点数预算、空森林、失败清空均正确；v2 编码额外拒绝
  运行时负载、缺 `to_text`、超限 payload，并检查 tag/text 无空白；
- 解码状态机：先序父子填充、根计数/子计数、缺失/多余节点、重复/错位字段、空白只允许行首尾无空白（空行忽略）、
  单 CR 行尾剥离（CRLF）、tab 字段、NUL 在数值字段/标签中的处理、INT/LLONG 范围、label hex（大小写/偶数位/
  上限）、`max_nodes=0`/精确值、失败清空 out 与 `err` 清空/原因；
- v2 payload：内置标量/串/字节/Udata 边界往返、NaN/-0/inf、二进制 label、`equal(match_all)` 与 re-encode
  规范化一致；custom 缺 registry/坏 token/未知 tag 拒绝；v1/v2 严格互斥；`decode_auto` header 检测与 CRLF/空行；
- 构造捷径 `codec_new_root`/`codec_new_child` 保持根/子顺序与 parent 恢复；O(1) 追加正确（大量根/深链）。

### 9.3 新增回归（`robustness_main.cpp` 452 → **483** 检查，+31）

- 硬上限钳制：v1/v2 的 `roots`/`child_count` 超 1M（传 max_nodes=2M）在解析阶段拒绝、`decode_auto` 同样；
  max_nodes=0/1 精确边界；空森林；
- v1：LLONG_MIN/MAX、INT_MIN/MAX、type/property 极值、含 NUL/CR/LF/tab/高字节的 label、`-`/空 label、两棵树、
  CRLF+空行、大写 hex、tab、无末尾换行、NUL label `00`、re-encode 规范化；28 类畸形文档原子拒绝（空/错头/
  顺序/重复 roots/多缺根/缺子/缺多字段/行首尾空白/中间 CR/数值与计数字段溢出/正号/负数/坏 label/NUL 数值）；
- 编码失败：null 根/子、环、共享子、>1MiB label、空森林输出；v2 payload 边界（none+legacy LLONG_MIN、i64
  min/max、u64 max、-0/inf/NaN、NUL 二进制 string、空 bytes、Udata len 保持）往返 + re-encode + auto/CRLF；
  10 类 v2 畸形文档原子拒绝。

### 9.4 结果

- `TREE_ROBUSTNESS pass=483 fail=0`（普通）+ ASan/UBSan/LSan **483/0**；generic 925/0；smoke 68,077/0；
  hardening 11/0；`cppcheck` 0 findings。
- `src/tree` 26,158 → **26,163 行**（+5）；codebase 257,141；robustness_checks=483；optimization_round=7；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 10. O8：Ctree_db API/索引/校验/反序列化与变更原子性审计（2026-12-30）

### 10.1 发现并修复的缺陷与改进

1. **临时文件 `fdopen` 失败路径残留**（[tree_db.cpp](/home/hunter/github/iwant/src/tree/tree_db.cpp)）：`db_open_exclusive_temp`
   以 `O_CREAT|O_EXCL` 创建临时文件后，若 `fdopen`/`_fdopen` 失败，原实现只关闭 fd，未删除已创建的 0 字节临时文件；
   `save_file` 只在拿到 `FILE*` 后的 write/flush/sync/close/rename 失败路径清理。修复：`fdopen` 失败时在关闭 fd
   后 `std::remove(temp)`，保证独占临时文件在所有失败路径都被清理（该路径为源码审计修复；运行时故障注入不可行，
   其余写/刷/同步/关闭/重命名失败清理已由 O1 及正常路径测试覆盖）。
2. **`Ctree_db` 拷贝赋值不满足强异常保证**：原实现逐成员赋值（`nodes = other.nodes` 先替换，再 roots/indexes/
   next_id）；若深拷贝中途抛出，目标 store 可能 nodes 已换而索引未换，处于不一致状态。修复：拷贝构造直接成员
   初始化；拷贝赋值改为 copy-and-swap（`swap_state`，swap 五组状态），失败时 `*this` 保持原状。
3. **避免不必要的 payload/label 深拷贝（性能）**：
   - `add_node_impl` 与 `deserialize`/`deserialize_v2` 的 `nodes.insert(std::make_pair(id,node))` 会把已构建 Node
     再拷贝一次（owned custom payload 触发 clone、label 再分配）；改为 `emplace(id, std::move(node))` 并经由
     插入后的迭代器建索引。
   - `deserialize`/`deserialize_v2` 成功后原 `*this = tmp` 会再深拷贝整个临时 store（每个 custom payload 再 clone
     一次）；改为 `swap_state(tmp)` 直接交换已验证临时 store，旧 store 随 tmp 析构释放。
4. **契约澄清**：解码接受任意“父先于子”的节点顺序（不要求连续先序），序列化始终输出规范先序；`next_id` 载入
   时重建为 `max id + 1`（移除最高 id 后重载可能复用该 id）；`max_nodes` 恒钳制硬上限 1,000,000。已更新
   [tree_db.h](/home/hunter/github/iwant/src/tree/tree_db.h) 与 doc07 G7 说明。

### 10.2 审计确认（无其他功能缺陷）

- API/索引：add（根/子/负/零父/未知父/超长 label/节点上限/next_id 上限/失败不动 store）、payload 重载与
  legacy value=0；set/get/clear payload；update/set_value/set_label 保留 payload 且索引正确清理（含重复
  label/value）；move 环/自/未知拒绝、同父 no-op 保序、跨父/根追加、payload 保留；remove 叶/子树/递归非叶拒绝、
  大子树重建索引与小删除逐项清理、保留 next_id；copy/赋值/自赋值独立；查询（parent/child/children/roots/
  path/subtree/depth/is_ancestor/find_label/find_value）边界与环/断链保护正确；`validate` 全量一致性检查通过。
- 序列化/反序列化：v1/v2 互斥、auto 分派、空森林、CRLF/空行/tab/大小写 label/二进制 label、LLONG/INT 极值、
  ID 非升序、父先于子非连续先序、ID `LLONG_MAX-1` 接受与 `LLONG_MAX` 拒绝、next_id 重建、max_nodes 钳制、
  v2 payload 边界往返与规范化、custom 缺 registry 原子失败、20+ 类畸形文档保持非空目标不变。
- 文件：save/load v1/v2、覆盖、CRLF 文件、空/损坏/缺失文件保留旧 store、空路径错误；O1 的临时文件符号链接/
  独占/无残留回归继续通过。
- 未发现 DB 索引/子进程外功能错误；`cppcheck` 0 findings。

### 10.3 新增回归（`robustness_main.cpp` 483 → **541** 检查，+58）

- max_nodes 硬上限钳制（v1/v2/auto，max_nodes=2M、0、1、空森林）；父先于子非连续先序接受 + 规范先序重编码；
  非升序 ID/根序；ID `LLONG_MAX-1` 接受、`next_id=LLONG_MAX` 后 add 拒绝、`LLONG_MAX`/溢出拒绝；移除最高 ID
  后 next_id 重建=max+1 与 id 复用语义；28 类畸形 v1 文档原子失败且非空目标不变；CRLF/空行/tab/二进制 label/
  极值；v2 payload 边界 10 节点往返+规范化+auto；custom 缺 registry、10 类畸形 v2 原子失败；
- 大子树（91 节点）删除触发索引重建、重复 label/value 索引排序与清理、小树递归删除、同父 move no-op 保序、
  copy/self-assign 独立、失败 add/update 保持 next_id/store；payload 经 copy/move/update/remove 保留；
  save/load v1/v2、CRLF 文件、损坏/空文件保留旧 store、缺失文件与空路径错误。

### 10.4 结果

- `TREE_ROBUSTNESS pass=541 fail=0`（普通）+ ASan/UBSan/LSan **541/0**；smoke 68,077/0；generic 925/0；
  hardening 11/0；bench 219/0（total_ms=2438.806，payload_codec_db m=5000 83.2ms）；`cppcheck` 0 findings。
- `src/tree` 26,163 → **26,190 行**（+27）；codebase 257,168；robustness_checks=541；optimization_round=8；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 11. O9：CLI 参数/文件/别名/payload/错误/退出码/help 审计（2026-12-30）

### 11.1 发现并修复的真实缺陷

1. **`custom.point` 文本解析过宽**（[tree.cpp](/home/hunter/github/iwant/src/tree/tree.cpp)）：`tree_cli_point_from_text`
   使用 `sscanf("%d,%d")`：接受前导空白、前导 `+`、尾随垃圾、额外字段（`"1,2,3"`、`"1,2x"`）、尾随空白/换行/NUL，
   且超大坐标依赖 `%d` 未定义行为。修复为严格坐标解析：可选 `-` + 十进制数字、32-bit 范围、恰好一个逗号、
   必须消耗整个字节串（含 NUL 文本拒绝）；`set-payload custom.point` 与 `find-payload custom.point` 均使用该
   `from_text`，`get-payload` 规范化输出 `x,y`。合法负数、前导零、INT_MIN/MAX 仍支持。
2. **CLI 数字解析接受前导空白与 `+`**：`tree_cli_parse_ll` 直接 `strtoll`，`add-root " 5"`、`add-root "+5"`、
   `get "+1"`、`find-value "+1"` 等被静默接受。修复为严格可选负号 + 十进制数字（拒绝前导空白/`+`/尾随/
   十六进制/下划线），仍支持 LLONG 范围与负数；影响所有数值/ID/type/property 参数。
3. **无参命令忽略多余位置参数**：`init/roots/count/validate/dump/demo` 不检查 `cli_args`；`tree_cli init extra
   --file db` 会静默清空数据库，`count extra` 等也返回 0。现均校验空参数并输出 `usage:` 错误、退出 1。
4. **`--recursive/-r` 未限定动作**：任何动作都接受并忽略；现仅 `remove` 接受，其它动作报
   `--recursive is only valid for remove`。
5. **`to-codec` 非原子直写并跟随符号链接**：原 `fopen(path,"wb")` 会先截断目标（若写失败再 remove 目标），
   且目标为符号链接时写穿到受害者文件；文档已标注为非原子直写。修复为同目录独占临时文件（`O_CREAT|O_EXCL`/
   `CREATE_NEW`，PID+attempt，`EEXIST` 重试 128）+ 全量写入/`fflush`/`fsync`/`fclose` + `rename`/`MoveFileEx`
   原子替换；所有失败路径删除临时文件；目标符号链接被替换而非跟随；写失败不破坏已有目标。`fdopen` 失败路径
   同样清理临时文件；帮助文本更新为 atomically。

### 11.2 审计确认（无其他 CLI 缺陷）

- 参数：所有 33 动作的参数个数/usage、`--file`/`-f` 与 `--recursive`/`-r` 别名、flag 可置于位置参数之间、
  重复 `--file`、缺失/空 `--file` 值、未知 `--option`、`help/-h/--help` 别名、`demo` 无参、退出码
  （无参 2、错误 1、成功 0）与 `error:` 前缀均符合契约；
- 文件：`--file` 缺失视为空库、损坏库不覆盖、读操作不创建文件、`import`/`export`/`from-codec`/`to-codec`
  原子写（to-codec 本轮升级）、缺失/目录/损坏输入失败且保留目标；
- payload：内置 registry 仅 `point`、未知 custom 报错、数值等价、none/clear、set/find/get 往返、DB/codec v2
  保留 payload 与旧字段、未知 custom 文件原子失败；
- 算法：`lca`/`distance`/`path-stats` 同树/跨树/未知/单点、`demo` 23 检查；`actions_check` 33/35 一致。

### 11.3 新增回归（`cli_smoke.py` 303 → **393** 检查，+90）

- 无参命令多参（count/roots/validate/dump/demo/init，且失败 init 不清空已有库）、`--recursive` 作用域、
  `remove` 带 recursive 多参；严格数字 13 项（前导/尾随空白、`+`、十六进制、下划线、ID/值/子值/find-value）
  且失败不改库、`-0` 接受；
- `custom.point`：合法 `1,2` / `-1,-2` / 前导零规范化 / INT extrema；23 组畸形文本（缺坐标、多余字段/逗号/
  尾随、空白、换行、`+`、溢出、NUL、十六进制、双负号、小数、空坐标等）均被 set-payload 与 find-payload 拒绝，
  且失败保留旧 payload；
- 原子 `to-codec`：覆盖已有目标、无 `.tmp.*` 残留、符号链接目标不写穿受害者（链接被替换为普通文件）、
  目录目标失败且保留目录/无残留。

### 11.4 结果

- `TREE_CLI pass=393 fail=0`；`actions_check=ok actions=33 words=35 errors=0`；`demo_check` 88 命令/189 行
  golden 通过；smoke 68,077/0；robustness 541/0（ASan 541/0）；generic 925/0；`cppcheck` 0 findings。
- `src/tree` 26,190 → **26,411 行**（+221）；codebase 257,389；cli_checks=393；optimization_round=9；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 12. O10：Ctree/tree_node 所有权、拷贝/自赋值、环/共享、外部节点与异常安全审计（2026-12-30）

### 12.1 发现并修复的真实缺陷

1. **`Ctree` 拷贝/赋值对环/共享/DAG 外部分支不安全**（[tree.cpp](/home/hunter/github/iwant/src/tree/tree.cpp)）：
   `clone_subtree` 只跳过 `sc == sn` 自环，无 `seen` 集合；长度 ≥2 的环（A→B→A）会无限克隆直到内存耗尽，
   共享 DAG 会按路径指数展开，重复 list 根会克隆多次。修复：`seen` 在整个森林拷贝间共享，按前序首次出现
   克隆一次（与 `size/preorder/contains/height` 的环安全语义一致）；子帧按逆序压栈以保持前序首次出现顺序；
   克隆节点创建后立即登记 `owned_nodes`，异常时由拷贝构造 `clear()` 清理。
2. **拷贝赋值非异常安全**：原实现先 `clear()` 再逐根克隆，克隆抛出时原森林丢失且半成品不完整。修复：拷贝构造
   失败清理后重抛；拷贝赋值改为 copy-and-swap（`swap_state` 交换 `list/owned_nodes`），失败时 `*this` 保持原状；
   CLI 字段行为不变（不参与拷贝）。
3. **`remove_node` 跨 Ctree 误删/误拆**：原实现只要节点有 `parent` 就调用 `parent->remove_sub_node(node)`，
   不检查节点是否属于本树；`A.remove_node(node_in_B)` 会把 B 的子节点从 B 摘除并可能销毁/破坏 B 的森林。
   修复：仅当节点由本 Ctree 拥有（`owned_nodes`，允许混合所有权下挂在外部父节点）或可从本森林根可达（外部节点）
   时才允许；否则返回 false 且不触碰任何节点。
4. **`level_order` 重复 list 根输出两次**：根种子未查 `seen`；现插入成功才入队（与 size/preorder 一致去重）。
5. **`new_node/new_child` 异常安全**：`owned_nodes.insert` 或 `parent->add_sub_node` 抛出时清理已分配节点并重抛，
   避免异常路径泄漏/丢失所有权跟踪。

### 12.2 审计确认（无其他缺陷）

- 拷贝：legacy value/label/type/property/data、payload（含字符串/Udata 等）、森林根序/子序、父链接、owned 跟踪、
  空源/自赋值/从空赋值、与源独立；环/共享/DAG/重复根安全；外部节点拷贝后归副本所有、源不受影响；
- 所有权：`new_node` 孤立节点跟踪/clear 删除；`new_child(nullptr)` 不产生 ownership；混合所有权（owned 子挂在
  外部父、external 子挂在 owned 父、两个 Ctree 通过父/子节点互相挂接）在两种销毁顺序下均安全，ASan/LSan 通过；
- `remove_root/remove_node`：owned 根/叶/子树删除、external 节点只摘除不删除、external 子树中 owned 后代、
  owned 节点挂外部父节点可删、owned 孤立节点 remove false/clear 删除；`add_root` 去重/重挂/空指针；
- `add_sub_node`：祖先环拒绝、自环/null/重复子拒绝、跨父重挂先摘除旧父；`root/depth/is_ancestor_of` 在父环上
  终止；`clear` 先解绑外部父子再删除 owned；traversal/size/height/contains 既有环安全行为保持。

### 12.3 新增回归（`robustness_main.cpp` 541 → **584** 检查，+43）

- 正常深拷贝/赋值/自赋值/空拷贝：payload/data/type/property/value/label/森林顺序/父链接/owned 计数/独立性；
  环（A↔B）拷贝与赋值终止且只克隆一次、源环不变；共享 DAG 按前序首现克隆（B 路径保留 D，C 边跳过）、源 DAG 不变；
  重复 list 根 level_order 去重且拷贝只克隆一次；
- 跨 Ctree `remove_node` 拒绝且对方树完整；external 子/根可摘不可删；owned 节点挂外部父可删；external 子挂 owned 父
  摘除不删；owned 孤立节点 remove false/clear 删除；owned 根删除解绑 external 子；两 Ctree 混合所有权两种销毁顺序；
- `add_root` 重挂/去重/null；`add_sub_node` 环/自环/重复/null 拒绝与跨父重挂；重复根 level_order；父环上
  root/depth/is_ancestor_of 终止。

### 12.4 结果

- `TREE_ROBUSTNESS pass=584 fail=0`（普通）+ ASan/UBSan/LSan **584/0**；smoke 68,077/0；cli 393/0；
  generic 925/0；`cppcheck` 0 findings。
- `src/tree` 26,411 → **26,554 行**（+132）；codebase 257,532；robustness_checks=584；optimization_round=10；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 13. O11：HLD/LCT/LCA/RMQ/iso/centroid/heaps/trie/segment/Fenwick/UF 边界/溢出/深栈审计（2026-12-30）

### 13.1 发现并修复的真实缺陷

1. **`Ctree_lct` 有符号溢出 UB**（[tree_lct.cpp](/home/hunter/github/iwant/src/tree/tree_lct.cpp)）：
   `apply_add` 中 `val += delta`、`sum += delta * sz`、`mn/mx/lazy += delta`、`pull` 中子树 `sum +=`、`point_add` 中
   `val += delta` 都是原生 `long long` 加法/乘法；在 LLONG_MIN/MAX 附近触发 UBSan/未定义行为。修复：新增
   `lct_add_wrap/lct_mul_wrap`，全部聚合/懒加/点加改用无符号补码回绕（与 segment/HLD/G5 一致）。头文件补充
   溢出契约。
2. **`Ctree_lct` 回绕后 path_min/path_max 可能错误**：`apply_add` 在发生回绕时仍按 `mn+delta/mx+delta` 平移，
   批量 path_add 后 lazy 留在子树中，`path_min/max` 读取的聚合可与真实回绕值不符（批量压力：50 次极端 path_add
   后 `path_min(0,9)` 返回 -16 而真值 -17）。修复：`Node.stale` 标记；`apply_add` 仅在“全范围不回绕”
   （`lct_add_safe`）时平移 mn/mx，否则置 stale；`pull` 将子树 stale 向上传播；`path_min/max` 在根 stale 时调用
   迭代 `refresh_minmax`（推送全部懒标记后自底向上重建 size/sum/mn/mx），正常路径查询仍 O(1) 读聚合。
3. **`Ctree_segment`/`Ctree_hld` 回绕后 min/max 错误**：懒加对 mn/mx 直接平移；若区间内部分值回绕，
   平移后的最值不再成立（如 {LLONG_MAX,0} 整体 +1 后 min 应为 LLONG_MIN，原实现给 1）。修复：segment 增加
   `stale` 标记与 `segment_add_safe`；回绕加只更新精确的 sum（回绕）并置 stale；`pull` 传播 stale；
   `query_minmax_rec` 对 stale 或“carry 会回绕”的节点下探到叶子；`query_sum_rec` 独立保持 O(log n)（sum/点
   查询不受影响）；`range_min/max`/`value_at` 相应拆分。随机 300 步溢出差分与 HLD 200 步溢出差分均与暴力模型
   一致。
4. **`Ctree_algo` 旧聚合有符号溢出 UB**：`sum_depths/max_path_sum/tree_max_independent_set` 使用原生
   `long long` 加减；在极值下触发 UB。修复：改用 `ta_add_wrap` 补码回绕，与 G5 结果一致（测试 LLONG_MAX/1 链与
   两子 LLONG_MAX 的 MIS 均与 `Ctree_generic` 一致）。
5. **`Ctree_algo::equal` 对环/共享图不终止**：无 `seen`，两棵同构环会无限展开。修复：节点对 `(x,y)` 去重
   （重复对已验证过即跳过），有效树语义不变；环路/自环/环-叶对照回归。

### 13.2 审计确认（无其他缺陷）

- LCA/HLD/RMQ/centroid/iso 对环/共享/null 子构建返回 false 并清空；空树/null 根、单节点、深链、边界查询
  （kth_ancestor/node_at_depth/path_kth/on_path/euler/kth_on_path/nearest_marked/mark/reset）正确；
- LC R-link/cut/connected/find_root/make_root/lca、路径/点读写、已连接 link 拒绝、失败 cut 恢复代表根（既有随机
  动态森林差分通过）；HLD 路径/子树/点更新与 LCT 正常范围行为保持；
- 堆（二叉/左偏/斜堆）空、自合并、深形状、损坏校验（既有）；trie 空串/NUL 字/长词/剪枝/节点计数；Fenwick
  回绕与 lower_bound 边界；并查集 init(-1)/init(0)/非法元素/重复合并；RMQ euler 长度 2n-1；segment 空边界。

### 13.3 新增回归（`robustness_main.cpp` 584 → **630** 检查，+46）

- LCT：LLONG 极值 path/point 加/和/min/max 回绕、多点回绕、40 次批量极端 path_add 后全对路径 sum/min/max 与
  暴力模型一致（触发 stale 刷新）；HLD 同场景路径/子树回绕与随机 200 步差分；segment 2 节点回绕 sum/min/max、
  point_add、随机 300 步溢出差分（所有单点与后缀区间 sum/min/max）；Fenwick 回绕与 lower_bound 边界；
- legacy Ctree_algo：max_path_sum/MIS 极值回绕与 generic 一致、环/自环/值差/环-叶 equal；LCA/HLD/RMQ/centroid/
  iso 环拒绝与空清理；LCA/HLD/RMQ/centroid 边界查询；union-find/heap/leftist/skew/trie/segment 空/边界。

### 13.4 结果

- `TREE_ROBUSTNESS pass=630 fail=0`（普通）+ ASan/UBSan/LSan **630/0**；smoke 68,077/0；cli 393/0；
  generic 925/0；hardening 11/0；`cppcheck` 0 findings。
- `src/tree` 26,554 → **26,784 行**（+230）；codebase 257,762；robustness_checks=630；optimization_round=11；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 14. O12：BST/AVL/RB/B/B+/Treap/Splay 删除/order-stat/validate/深树/损坏拷贝审计（2026-12-30）

### 14.1 发现并修复的真实缺陷

1. **B 树/B+ 树超大 `min_degree` 有符号溢出 UB**（[tree_btree.cpp](/home/hunter/github/iwant/src/tree/tree_btree.cpp)、[tree_bplus.cpp](/home/hunter/github/iwant/src/tree/tree_bplus.cpp)）：
   构造函数只把 `< 2` 夹到 2，`INT_MAX` 直接保存；`max_keys() = 2*degree-1` 与 `max_children() = 2*degree`
   立即有符号溢出（UBSan：`2147483647 * 2 cannot be represented`，返回 -3/-2），插入/删除/validate 的占用判断
   使用被回绕后的 int 转 size_t。修复：构造时把度数夹到 `[2, INT_MAX/2]`，保证 `2*degree` 与 `2*degree-1`
   在 int 内；新增 INT_MAX/INT_MIN 构造 + 插入/kth/rank/erase/validate 回归。
2. **`Ctree_bst` 拷贝/清理对环/共享节点不安全**（[tree_bst.cpp](/home/hunter/github/iwant/src/tree/tree_bst.cpp)）：
   copy ctor 无 seen，环导致无限展开、共享节点被复制多次；`clear()` 无 seen，环/共享会二次 delete（ASan
   双重释放）。修复：拷贝用 `seen` 去重并按先父后子顺序自底向上重算 size；clear 先收集去重再释放。
3. **`Ctree_avl` 拷贝/清理同样无 seen**：环拷贝不终止、共享子树重复、clear 双重释放。修复同 BST，并重算
   height/size；新增损坏树拷贝/清理回归。
4. **`Ctree_rb` 拷贝无 seen**：环/共享源拷贝不终止或重复；clear 已有 seen、validate 已有 seen。修复：seen 去重、
   自底向上重算 size、保留首次出现的颜色/parent；`root == nil` 视为空拷贝。新增环根拷贝回归。
5. **`Ctree_btree` 克隆无 seen**：损坏共享/环子指针拷贝不终止/重复；clear 已有 seen。修复：seen 去重（重复子指针
   留空由 validate 拒绝）、自底向上重算 size；与 B+/Treap/Splay 既有 seen 行为一致。新增内部子环拷贝/恢复回归。
6. **B+ 树已具备 seen 克隆与叶链重建**；新增叶 `next` 指向根的损坏回归（拷贝重建叶链且 validate 通过；源清理
   安全）。Treap/Splay 既有 seen；新增损坏根拷贝终止回归。
7. **`Ctree_leftist`/`Ctree_skew` 私有 `count` 遮蔽继承的 `Object::count`**（cppcheck
   `duplInheritedMember`）：两个堆各自声明 `size_t count`，与 `Object` 的 `int count` 同名，继承的
   `set_count/get_count` 会操作另一字段。重命名为 `element_count`（纯内部字段，API/行为不变）；`cppcheck`
   全 `src/tree` 恢复 0 findings。

### 14.2 审计确认（无其他缺陷）

- 7 个有序容器（BST/AVL/RB/Treap/Splay/B 树 t=2,3/B+ 树 t=2,3）各 2600 步随机 insert/erase 对 `std::set`
  差分：validate、size、inorder、min/max、kth/rank、contains、floor/ceil/predecessor/successor、越界 kth 不写
  out；全部一致；
- B/B+ 删除借位/合并/根收缩/分隔符/子树 size/叶链/order-stat 经差分与手工构造校验（B+ 最小键合并右兄弟时
  `bplus_propagate_min` 正确更新祖先分隔符；validate 确认）；B 树/B+ 大度数、空树、INT_MIN 夹取正确；
- LLONG_MIN/LLONG_MAX/±1 键插入、排序、kth/rank/floor/ceil/pred/succ、删除边界全部正确（7 棵树 + 各度数 B/B+）；
- 有效树深拷贝与自赋值：root 独立、validate、inorder/size 一致、修改副本不影响源（7 个容器）；
- `Ctree_bst` 迭代、AVL O(log n) 递归、RB/B/B+ 迭代、Splay 迭代、Treap 期望 O(log n) 递归（既有深树/退化
  有序插入回归保持通过）。

### 14.3 新增回归（`robustness_main.cpp` 630 → **672** 检查，+42）

- 超大度数 B/B+：INT_MAX 夹取、max_keys/max_children 正值、插入/kth/rank/erase/validate；INT_MIN 夹 2；
- 模型差分 9 棵（BST/AVL/RB/Treap/Splay/B(2)/B(3)/B+(2)/B+(3)）；LLONG_KEY 极值 9 棵；深拷贝/自赋值 7 棵；
- 损坏拷贝/清理：BST/AVL/RB 自环根、B 树内部子环、B+ 内部子环与叶 next 环、Treap/Splay 环；ASan/LSan 无
  双重释放/无泄漏。

### 14.4 结果

- `TREE_ROBUSTNESS pass=672 fail=0`（普通）+ ASan/UBSan/LSan **672/0**；smoke 68,077/0；generic 925/0；
  hardening 11/0；matrix/objective/hygiene/codebase-map 绿。
- `src/tree` 26,784 → **26,885 行**（+101）；codebase 257,863；robustness_checks=672；optimization_round=12；
  docs/matrix/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 15. O13：热点性能剖析与优化（Ctree/DB/codec 文本路径；A/B benchmark）（2026-12-30）

### 15.1 方法

以 O12 提交 `2ebd906f` 建独立 `git worktree` 作为基线，同一机器、同一时段分别运行
`ai/tree-class/validation/bench.py`（n=50,000）与 `bench.py --quick`（n=10,000），取 `BENCH` 分项对比；
优化后全部功能门禁复跑。基线/优化后使用相同 `-O2` 31 源构建，未改 benchmark 负载。

### 15.2 已落地优化

1. **`Ctree` 森林遍历/拷贝去重结构**（[tree.cpp](/home/hunter/github/iwant/src/tree/tree.cpp)、[tree.h](/home/hunter/github/iwant/src/tree/tree.h)）：
   `size/height/contains/preorder/postorder/level_order`、拷贝构造 `seen`、`clone_subtree`、
   `destroy_owned_subtree` 的成员判断由 `std::set` 改为 `std::unordered_set`（仅成员判断，不依赖顺序）；
   `owned_nodes.insert(end(), node)` 使用 hint（顺序分配地址上升时为 O(1)）。节点遍历顺序、结果、异常安全语义
   保持不变；`owned_nodes` 公共类型不变。
   - n=50k：`ctree_chain_build` 248.0→**204.2ms**（−17.7%），`size_height` 42.9→**23.8ms**（−44.5%），
     `copy` 64.7→**45.5ms**（−29.7%）；`ctree_star_build` 236.9→**207.4ms**（−12.5%）。
2. **`Ctree_db` 文本序列化/解析/validate**（[tree_db.cpp](/home/hunter/github/iwant/src/tree/tree_db.cpp)）：
   - `db_append_ll/db_append_size` 改手写十进制（消除每字段 `snprintf`；`LLONG_MIN` 经无符号幅值处理）；
     `db_parse_ll/db_parse_size` 改逐字符严格解析（消除 `strtoll/strtoull`+errno，按 LLONG_MIN/MAX
     与 size_t 上界精确判溢出；仍拒绝 `+`/空白/尾随垃圾/前缀；接受前导零），不越出字段边界；
   - v1/v2 输出在 validate 后按节点数预留容量；`validate` 用排序 id 向量 + 并行节点指针数组做二分查找，
     替代逐链接 `std::map::find`（错误信息/拒绝顺序/语义不变）。
   - n=50k：`tree_db` 412.4→**342.3ms**（−17.0%），`serialize` 80.3→**52.0ms**（−35.2%），
     `deserialize` 103.5→**89.7ms**（−13.3%），`validate` 39.2→**34.3ms**（−12.5%），
     `reserialize` 79.7→**51.8ms**（−35.0%）。
3. **`Ctree_codec` 文本路径**（[tree_codec.cpp](/home/hunter/github/iwant/src/tree/tree_codec.cpp)）：
   同样的手写十进制编码/严格解析；v1/v2 编码 `seen` 改 `std::unordered_set`（只做环/共享判断）。
   - n=50k：`codec` 171.7→**143.2ms**（−16.6%），`encode` 38.0→**19.6ms**（−48.4%），
     `reencode` 37.2→**19.4ms**（−47.8%）；`decode` 两次 A/B 分别为 27.4→22.0 / 27.0→30.1ms（波动，
     未见稳定回归；quick 6.7→5.0ms）。`payload_codec_db` 76.8→**65.9ms**（−14.2%）。
4. **n=10k quick A/B（干净对照）**：`ctree_chain` 38.1→34.3ms（−10.0%），`tree_db` 76.5→62.2ms（−18.7%），
   `codec` 33.7→22.2ms（−34.1%），`iso` 49.3→46.0ms（−6.7%），`payload_codec_db` 15.3→13.2ms；
   总耗时 438.4→**397.9ms**（−9.2%）。n=50k 总耗时 2509.9→**2368.0ms**（−5.7%）；同轮 `iso` 源码未改
   但 `hash_ms` 出现 62.8→101.0ms 的分配器/时序波动，故总耗时仅作参考，分项提升才作为结论。

### 15.3 回退的负收益实验（未提交）

- `Ctree_iso` 图构建 `std::map`→`std::unordered_set`、规范 id intern `std::map`→`std::unordered_map`：
  A/B 后 `iso_ms` 44.5→59.3ms、`hash_ms` 62.1→96.1ms，明显变慢，已整体回退。（`Iso_key_hash` 需重算
  label/child_ids，且 25k 链上哈希表开销高于有序 map。）
- `Ctree::clear` 用排序指针向量替代 `std::set::count`：`clear_ms` 22.3→27.9ms（star 23.4→27.5ms），已回退为
  原实现；仅保留收益确定的遍历/拷贝优化。
- 结论：优化以 A/B 数据为准，负收益改动不进入主干；`bench.py` 219 checks 保持通过。

### 15.4 回归与门禁

- 新增 14 条 DB/codec 数值文本边界回归（`robustness_main.cpp` 672→**686**）：LLONG_MIN/MAX、INT_MIN/MAX
  字段往返与精确文本；`9223372036854775808`/`-9223372036854775809`/`+1`/`-`/`1x`/`0x10`/`1e3`/`--1`/
  超长数字拒绝；前导零/大写十六进制/CRLF 接受；奇数/非法 hex 标签拒绝；类型 int 溢出拒绝；
- `TREE_ROBUSTNESS pass=686 fail=0`（普通）+ ASan/UBSan/LSan **686/0**；smoke 68,077/0；cli 393/0；
  payload 710/0；generic 925/0；demo golden 88 命令/189 行；hardening 11/0；`cppcheck` 全 `src/tree` 0 findings；
  bench 219/0；matrix/objective/hygiene/codebase-map 全绿。
- `src/tree` 26,885 → **26,994 行**（+109）；codebase 257,972；robustness_checks=686；optimization_round=13；
  plan 表 O4–O10 状态修正为 done（日志早已完成），O13 done；docs/KB/README/AGENTS/objective 同步，`doc05` 重生成。

## 16. O14：内存/UB 深水区：ASan/UBSan/LSan + `_GLIBCXX_DEBUG` + analyzer/cppcheck 全量复跑（2026-12-30）

### 16.1 结论

本轮全量复跑未发现新的 `src/tree` 内存/UB/容器越界缺陷（O1–O13 修复与回归在更严格构建下全部通过），
因此没有为"找缺陷"而改动 `src/tree` 行为；产出是把 `_GLIBCXX_DEBUG` 变为可复现门禁选项，并补齐
sanitizer/debug/fuzz/analyzer 的完整证据与误报分诊。

### 16.2 新增可复现调试模式（验证脚本）

`robustness_check.py`、`generic_check.py`、`payload_check.py` 新增 `--debug`：
构建时加入 `-D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC`（可与 `--asan` 同时使用；输出二进制后缀
`_debug` / `_asan` / `_asan_debug`，原有默认名字不变）。这样 libstdc++ 迭代器/容器越界检查可纳入后续
每轮与 O19 全门禁，而不再依赖一次性手工命令。

### 16.3 全量证据（2026-12-30 实跑）

- **`TREE_ALGO pass=68077 fail=0`** 在 `-D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC -fsanitize=address,undefined`
  组合构建下通过（`tree_algo_debug`，含 LSan 默认检测；覆盖 68k 断言中全部树/容器/算法路径）。
- **`TREE_ROBUSTNESS pass=686 fail=0`**：普通；`--asan` ASan/UBSan/LSan **686/0**；`--debug`
  `_GLIBCXX_DEBUG` **686/0**。
- **`TREE_GENERIC pass=925 fail=0`**：普通；`--asan` **925/0**；`--debug` **925/0**。
- **`TREE_PAYLOAD pass=710 fail=0`**：普通；`--asan` **710/0**；`--debug` **710/0**。
- **`TREE_FUZZ`**：normal **21,810/0**（seeds=10 steps=120）；ASan/UBSan **5,876/0**（seeds=4 steps=80）；
  确定性对照 `seeds=2 steps=30` 输出一致。
- **`TREE_PAYLOAD_FUZZ`**：normal **95,520/0**（seeds=6 steps=250）；ASan/UBSan **15,234/0**
  （seeds=3 steps=80）；确定性对照一致。
- 其他门禁：smoke 68,077/0；cli 393/0；demo golden 88/189；examples 28/0；bench 219/0；hardening 11/0；
  `cppcheck --enable=warning,performance,portability` 全 `src/tree` **0 findings**；matrix/objective/hygiene/
  codebase-map 全绿。

### 16.4 GCC `-fanalyzer` 全量分诊

对全部 31 个 `src/tree/*.cpp` 运行 `g++ -fanalyzer -Wall -Wextra`：共 13 条 warning，全部位于
`/usr/include/c++/15/bits/` 标准库实现（`new_allocator<_Hash_node_base*>` 的 malloc-leak 误报 5 条、
`stl_deque`/`stl_vector`/`basic_string` 的 allocator use-of-uninitialized 误报 8 条）；项目源码行 0 条。
逐条核对调用点（`final` 清理、RAII 析构、SSO/空 allocator 拷贝）确认均为 GCC 15 analyzer 对 libstdc++
容器内部实现的已知误报，无可操作缺陷；未添加 suppression，也未为迎合误报改动源码。该结果与
ASan/LSan/UBSan、`_GLIBCXX_DEBUG`、`cppcheck` 0 findings 相互印证。

### 16.5 结果

- 源码行数不变：`src/tree` **26,994 行**；codebase 257,972；robustness_checks=686；`optimization_round=14`。
- 验证脚本新增 `--debug`（3 个脚本），docs 04/08、KB/README/AGENTS、matrix/objective 同步；`doc05` 重生成。

## 17. O15：Fuzz 扩展（map / overflow / core 三组 + `--seed-base` 回归种子 + 长跑）（2026-12-30）

### 17.1 新增 fuzz 组（`fuzz_main.cpp` 9 → 12 组）

1. **`map`**：`Ctree_map<long long,long long>`（升序）与 `Ctree_map<...,std::greater<long long>>`（降序）对
   `std::map` 差分：insert/insert_or_assign/move insert/erase(key)/erase(iterator)/erase(range)/`[]`/clear/
   copy/assign/self-assign/swap；每步校验 validate、size/height、inorder、双向迭代器、min/max/floor/ceil/
   predecessor/successor/kth/rank/count/get/find/find_it/lower_bound/upper_bound/equal_range/range/range_count
   （含排序器顺序与失败不写 out）。`Ctree_payload_map`：默认规范序 + 自定义绝对值比较器（带 ctx，校验
   copy/assign/self 后 comparator/ctx 保留）的 insert/erase/`[]`/迭代器 erase/inorder/min/max/kth/range/
   floor/ceil/pred/succ/rank/contains/get_value/find_value。
2. **`overflow`**：极端 `LLONG_MIN/LLONG_MAX/±1/±2` 值域下的回绕聚合差分：segment（point_set/add、
   range_add、全区间 sum/min/max + 全部 value）、Fenwick（prefix/range）、HLD 链（path/subtree add、
   path/subtree sum/min/max）、LCT 链（5 次批量极端 path/point add 后全对路径 sum/min/max，压 stale 刷新）、
   以及 legacy `Ctree_algo` 与 `Ctree_generic` 的 `max_path_sum`/`tree_max_independent_set` 极值一致性。
3. **`core`**：`Ctree` 随机森林的 new_root/new_child、size/height/root_count、preorder/postorder/level_order、
   contains、拷贝/赋值/自赋值独立、修改副本不影响源、copy.clear 不影响原、remove_node(owned leaf)、
   add_root/remove_root 外部节点不删除、最终 clear。

### 17.2 回归种子与长跑

- `fuzz_main.cpp`/`fuzz.py` 新增 **`--seed-base N`**（默认 0）：可从指定 seed 起跑连续区间，
  例如 `fuzz.py --no-asan --seeds 1 --steps 20 --seed-base 3` 固定复现单颗回归种子；确定性对照仍比较
  同参数两次输出（`base` 打印在 determinism 行）。
- 默认全量：普通 `--seeds 10 --steps 120` → **28,260/0**；ASan/UBSan/LSan `--seeds 4 --steps 80` →
  **7,644/0**；确定性 ok（旧 12 组为 21,810/5,876，新增组 +6,450/+1,768 checks）。
- 长跑：`--seeds 14 --steps 180 --asan-seeds 6 --asan-steps 100` → 普通 **58,730/0**、ASan
  **14,208/0**，确定性 ok，无失败/泄漏/UB。
- 备注：新组首轮调试暴露的两个问题均为 fuzz 校验模型自身（map `get` 复用了 floor 的 `has`、algo 比较误把
  bool 当 long long），已修正；未发现新的 `src/tree` 缺陷。`--seed-base` 快速回归
  `--seeds 1 --steps 20 --seed-base 3` 通过（542/0）。

### 17.3 结果

- `src/tree` 行数不变（26,994）；codebase 257,972；robustness_checks=686；fuzz 12 组、默认
  28,260/7,644；`optimization_round=15`；docs 01/02/04/05/06/07/08、KB/README/AGENTS、matrix/objective 同步。

## 18. O16：API/契约/示例/KB/矩阵文档同步与限制清单更新（2026-12-30）

### 18.1 API/契约审计发现并修复

1. **`Ctree_map` 拷贝/清理对损坏共享/环根不安全**（[tree_map.h](/home/hunter/github/iwant/src/tree/tree_map.h)）：
   `clone_subtree` 为无 `seen` 递归、`clear()` 无 `seen` 迭代栈；公开 `root`/`Node` 被损坏为环时拷贝会无限递归、
   共享节点重复复制，`clear()` 会二次 `delete`。修复：拷贝用 `std::unordered_set<const Node*>` 去重、跳过
   已见节点；`fix()` 对克隆形态重算 height/size；`clear()` 先收集唯一节点再释放；有效树形状/值/高度不变。
   `Ctree_payload_map` 底层 `Ctree_map` 自动继承。新增 robustness 回归 6 条（自环根拷贝/赋值、共享子节点
   去重、可见节点保留、损坏清理安全；686→**692**）。
2. **`Ctree_hld` weight 契约文档与实现不一致**（[tree_hld.h](/home/hunter/github/iwant/src/tree/tree_hld.h)）：
   头文件曾写 `weight must be non-null`，但实现与 `build(root)` 在 `weight==nullptr` 时回退 `node->value`。
   修改头文件契约为"null 回退 node->value（等价 build(root)）"，与实现/类型注释一致。
3. **DB/codec 十进制文本契约补全**（[tree_db.h](/home/hunter/github/iwant/src/tree/tree_db.h)、
   [tree_codec.h](/home/hunter/github/iwant/src/tree/tree_codec.h)）：明确接受可选 `-`、前导零、CRLF、标签大小写
   hex；拒绝 `+`、字段内空白、尾随字符、LLONG/INT 越界；编码输出最小十进制/小写 hex；与 O13 手写解析器及
   14 条边界回归一致。
4. **限制清单（`tree_matrix.json::limits`）从 17 条扩至 22 条并纠偏**：
   - 旧 limit 11"极端溢出未做饱和/测试值域安全"更新为 O11/O13 的明确回绕与 min/max 精确语义；
   - 旧 limit 12"to-codec 非原子"更新为 O9 的同目录独占临时文件+fsync+rename 原子写与实际 `--file` 缺失/
     损坏语义；
   - 新增 O11 回绕效率、O12 有序树损坏/度数、O13/O16 文本契约、O14/O15 验证工具、O16 映射/契约 5 条。
5. **文档同步**：doc 01/02/03/04/05/06/07/08、KB 47/README、ai/README、ai/tree-class/README、AGENTS、
   matrix/tool/objective 全部对齐当前 61 文件 / 27,017 行、codebase 257,995、robustness 692、fuzz 28,260/7,644；
   `doc/tree/03` 增加 O 战役修订段；`doc/tree/07` §5 指向矩阵 limits；`fuzz.py` 12 组/`--seed-base`、三脚本
   `--debug` 写入验证文档。

### 18.2 验证

- `TREE_ROBUSTNESS pass=692 fail=0`（普通）+ ASan/UBSan/LSan **692/0**；generic 925/0；payload 710/0；
  examples 28/0（示例仍通过，无需改示例契约）；fuzz 默认 28,260/7,644 与长跑 58,730/14,208 保持通过。
- `cppcheck` 全 `src/tree` 0 findings；matrix/objective/hygiene/codebase-map 全绿。
- `src/tree` 26,994 → **27,017 行**（+23，map 加固 + 头文件契约）；codebase 257,995；
  `robustness_checks=692`；`optimization_round=16`；docs/limit/matrix 同步，`doc05` 重生成。

## 19. O17：可移植性/64 位/告警/Windows 分支审查与加固（2026-12-30）

### 19.1 严格告警全量清零（29/29）

此前 `hardening_check.py` 只对 11 个文件启用 `-Wpedantic -Wconversion -Wsign-conversion -Wshadow`；
其余 9 个文件有 116 条严格告警（`tree_lct` 82、`tree_node` 19、`tree_bplus` 16、`tree_btree` 7、
`tree_treap` 2、`tree_bst`/`tree_avl`/`tree_rb`/`tree_splay` 各 1）。本轮逐类修复且不改语义：

- **`tree_lct.cpp`**：全部 `this->pool[...]` 索引显式 `(size_t)` 转换；`set_weight_provider` 形参改名
  `fn` 消除成员 shadow（82 条）。
- **`tree_btree.cpp`/`tree_bplus.cpp`**：`Node(bool is_leaf)` 参数改名；新增 `btree_off`/`bplus_off`
  返回 `std::ptrdiff_t` 供 `vector::begin() + offset` 使用，消除 size_t→difference_type 符号转换；
  B+ 的 `t/index/pos` 偏移统一走 helper。
- **`tree_node.cpp`**：构造参数 `value/label/type/property/payload` 改名 `v/lbl/t/prop/pl`，
  `set_user_data` 形参 `data`→`user_data`，消除与成员 shadow；头文件同步。
- **`tree_bst/avl/rb/splay/treap`**：`Node` 构造参数改名（`key`→`k`、`priority`→`prio`）。

`hardening_check.py` 的 `HARDEN_FILES` 由 11 个文件扩为全部 29 个 `src/tree/*.cpp`；输出
`hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok`。全部 31 个源文件
（29 cpp + 2 头文件参与语法）严格告警 0。

### 19.2 Windows 分支审查（可复现语法检查）

- 用最小 Win32 stub 头（`windows.h`/`io.h`/`fcntl.h`/`process.h`：`MoveFileExA`/`GetLastError`/
  `_open`/`_fdopen`/`_commit`/`_fileno`/`_getpid`/`_S_IREAD`/`_S_IWRITE`/`_O_*`）对
  `WINDOWS_OS=1` 的 `tree.cpp`、`tree_db.cpp` 做 `-Wall -Wextra -Werror` 语法/类型检查，结果为
  `win_branch=ok`（已纳入 `hardening_check.py` 成为可复跑门禁）。
- 审查确认临时文件路径/独占创建/写入/fsync/_commit/关闭/`MoveFileExA(MOVEFILE_REPLACE_EXISTING)` 的
  失败清理路径与 POSIX 对称；`db_fail_win` 以 `%lu` 输出 Win32 DWORD（LLP64 下 32 位）。
- 保留限制：尚未真实 MSVC/CRT 运行；`MoveFileExA` 使用 ANSI 路径（非宽字符），非 ASCII/长路径与
  目录级持久化未验证；`m32` 因缺 32 位 libstdc++ 头跳过。矩阵 `limits` 已由 22 条更新到 24 条。
- `python3 ai/tools/portability64_audit.py --check`：`errors=0 warnings=1`（唯一 warning 在
  `src/uri/uri_query.cpp`，不属 `src/tree`）；`vs_project_sync.py --check` ok；`hardening` 源码审计
  仍无裸 `long` 滥用（仅允许 tree_db DWORD 与 tree_payload Udata long 标签）。

### 19.3 回归与结果

- 全量回归（O17 告警修改后）：smoke **68,077/0**；robustness **692/0**；generic **925/0**；
  payload **710/0**；fuzz quick **542/0**；hardening **29/0 + win_branch=ok**；`cppcheck` 全 `src/tree`
  **0 findings**；matrix/objective/hygiene/codebase-map 绿。
- `src/tree` 27,017 → **27,030 行**（+13）；codebase 258,008；`hardening_files=29`；
  `optimization_round=17`；docs/KB/README/AGENTS/matrix/objective 同步，`doc05` 重生成。

## 20. O18：全量审计——扩展 O 战役 objective checker、矩阵/覆盖/边界复核（2026-12-30）

### 20.1 扩展 `objective_check.py`（555 → **690** 检查）

在既有旧 20 轮 + G1–G20 检查之上新增 O 战役审计段（+135 项）：

- **PROGRESS O 表**：20 行齐全；O1–O18 状态必须为 done 且各有 `### Round O1..O18` 日志标题；O19/O20 行存在且
  状态为 pending/done；`Campaign O`/`O17`/`O18` 标记存在。
- **doc08 计划表**：20 行齐全；O1–O18 done 且各有 `## N. O{r}` 正文章节；O19/O20 行存在；核对 A/B、
  `win_branch=ok`、`_GLIBCXX_DEBUG`、`-fanalyzer`、`Ctree_map`、`overflow`、`core`、`seed-base`、
  `TREE_ROBUSTNESS pass=692`、`TREE_FUZZ normal pass=28260`、`TREE_FUZZ asan pass=7644`、`24 条`、`O18` 等证据短语。
- **矩阵/覆盖/边界**：`limits` ≥24 且分别含 O11–O17 标记；`optimization_round` ≥17；hardening 结果含
  `files=29` + `win_branch=ok`；robustness 结果为 692；矩阵组件文件并集与 `src/tree` 实际 61 个文件**逐一相等**
  （29 cpp + 30 h + 1 i + Makefile，无遗漏/无重复）；`--debug` 三脚本、`--seed-base` fuzz、map/overflow/core 三组、
  hardening 全 cpp + Windows 分支检查；doc01/03/07 的 24 条 limits 与 O 战役修订段；doc06 的 O17/O18 收尾。
- 运行结果：`tree_objective=ok checks=690 rounds=20 errors=0`。

### 20.2 矩阵/覆盖/边界复核结论

- **覆盖**：`tree_matrix.py::check_source` 校验 61 个源文件与实际完全一致（组件 29、算法 36、泛化方法 40、
  CLI 33 actions/35 words、VS 7643/7486、limits 24）；本轮 objective 再次以独立实现校验组件文件并集。
- **边界清单**：`limits` 24 条逐条对照证据——CLI/Windows（1/2/12/23）、Ctree 复杂度与不变量（3/4/5）、DB/文本
  （6/7/20）、LCT/centroid/iso（8/9/10）、回绕（11/18）、G18 payload/map/walk/v2（13–17）、有序树损坏/度数
  （19）、验证工具（21）、map 契约（22）、O17 告警/Windows（24）；无未登记的新限制。
- **全量证据**：harness 68,077、fuzz 12 组 28,260/7,644（长跑 58,730/14,208）、robustness 692、payload 710、
  generic 925、payload fuzz 95,520/15,234、bench 219、demo 88/189、example 28、hardening 29/0 + win_branch=ok；
  `TREE_FUZZ normal pass=28260 fail=0`、`TREE_FUZZ asan pass=7644 fail=0`。
- **剩余**：O19 全门禁回归（含 fuzz 全量/bench/hardening/CLI/demo/repo）；O20 最终收尾、提交推送与目标关闭。
- 源码行数不变（27,030）；codebase 258,008；`optimization_round=18`；docs/matrix/objective 同步，`doc05` 重生成。

## 21. O19：全门禁回归（smoke/payload/generic/robustness/fuzz/bench/CLI/demo/repo）（2026-12-30）

### 21.1 全量结果

所有门禁在最终工作树（O17 源码 + O18/O19 文档/矩阵）上复跑，全部通过：

| 门禁 | 结果 |
| --- | --- |
| `smoke.py` | `TREE_ALGO pass=68077 fail=0`；`real_headers=ok files=29`；`build ok (31 sources)` |
| `actions_check.py` | `actions_check=ok actions=33 words=35 errors=0` |
| `cli_smoke.py` | `TREE_CLI pass=393 fail=0` |
| `fuzz.py`（12 组） | normal **28,260/0**（seeds=10 steps=120）；ASan/UBSan **7,644/0**（seeds=4 steps=80）；determinism ok |
| `payload_fuzz_check.py` | normal **95,520/0**（6×250）；ASan/UBSan **15,234/0**（3×80）；determinism ok |
| `robustness_check.py` | normal **692/0**；`--asan` **692/0**；`--debug` `_GLIBCXX_DEBUG` **692/0** |
| `payload_check.py` | normal **710/0**；`--asan` **710/0** |
| `generic_check.py` | normal **925/0**；`--asan` **925/0** |
| `bench.py` | **219/0**；n=50k total **2314.739ms**（`ctree_chain` 198.2ms、`tree_db` 322.4ms、`codec` 132.6ms；O13 A/B 后保持收益） |
| `demo_check.py` | `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0` |
| `examples_check.py` | `TREE_EXAMPLE pass=28 fail=0`（确定性/27 必需步骤） |
| `hardening_check.py` | `hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok` |
| `cppcheck` | 全 `src/tree` **0 findings** |
| 仓库门禁 | `vs_project_sync=ok`；`portability64` errors=0 warnings=1（`src/uri/uri_query.cpp`，非 tree）；`tree_matrix=ok`；`tree_objective=ok checks=704`（O20 最终；O19 时为 690）；`codebase-map=ok`；`hygiene 0/0` |

### 21.2 修复与结论

- 本轮全门禁**未发现新缺陷**，无 `src/tree` 行为改动；修正了 `tree_matrix.json` 中 `smoke.py` 历史结果仍写
  `files=26/28 sources` 的陈旧记录（改为 `files=29/31 sources`），并在各验证结果标注 O19 全门禁复跑。
- 与 O13 A/B 对比：O13 后 `bench` 同机测量 2314.7ms（本次）；O13 A/B 基线 2509.9ms、优化后 2368.0ms
  （负载波动），`tree_db` 322.4ms / `codec` 132.6ms 保持改善。
- `src/tree` 行数不变（27,030）；codebase 258,008；`robustness_checks=692`、`fuzz_normal=28260`、
  `fuzz_asan=7644`、`hardening_files=29`、`optimization_round=19`；docs/matrix/objective 同步，`doc05` 重生成。

## 22. O20：最终收尾——文档/PROGRESS/审计、提交推送、远端确认、目标关闭（2026-12-30）

### 22.1 O1–O20 战役总结

- **20 轮全部完成并逐轮提交推送**：O1 静态分析/DB 原子临时文件；O2 payload 数值/Udata/codec；O3 map 异常
  安全与区间优化；O4–O6 generic 遍历/比较/变换；O7–O9 codec/DB/CLI 边界与原子写；O10 Ctree 所有权/环；
  O11 HLD/LCT/segment 回绕；O12 有序树/B 树度数/损坏拷贝；O13 Ctree/DB/codec 热点 A/B 优化；O14
  ASan/UBSan/LSan + `_GLIBCXX_DEBUG` + `-fanalyzer` 深水区；O15 fuzz 扩至 12 组 + `--seed-base` 长跑；O16
  map 损坏拷贝/契约/limits；O17 29 文件严格告警清零 + Windows 分支语法检查；O18 objective 690 检查 + 矩阵/
  覆盖/限制复核；O19 全门禁回归；O20 收尾。
- **最终质量门禁**（O19 全量 + O20 复核；objective 检查 690→**704**，要求 O1–O20 全部 done/日志与章节）：smoke 68,077/0；actions 33/35；CLI 393/0；robustness
  692/0（ASan 692/0、`_GLIBCXX_DEBUG` 692/0）；payload 710/0（ASan 710/0）；generic 925/0
  （ASan 925/0）；payload fuzz 95,520/0（ASan 15,234/0）；fuzz 28,260/0（ASan 7,644/0，长跑
  58,730/14,208）；bench 219/0（n=50k total **2314.739ms**）；demo 88/189；examples 28/0；
  hardening 29/0 + `win_branch=ok`；`cppcheck` 0；`vs_project_sync=ok`；`portability64`
  errors=0（唯一 warning 在非 tree 的 `src/uri`）；matrix/objective(690)/codebase/hygiene 全绿。
- **代码与文档终态**：`src/tree` 61 文件 / **27,030 行**；codebase 257,995→**258,008**；矩阵 29 组件 /
  36 算法 / 40 泛化方法 / 24 limits；docs 01–08、KB、README、AGENTS、matrix、objective 全同步；`doc05` 已重生成。
- **远端与目标**：O19 提交 `295c4179` 已推送；O20 收尾提交推送后校验 `origin/master == HEAD`、工作树干净，
  随后关闭持久目标。所有验收证据可在 `ai/tree-class/validation/` 与 `docs/tree/08` 复跑。
