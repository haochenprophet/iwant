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
| O2 | `tree_payload` 数值/Udata/codec 边界审计（跨类型比较/哈希、NaN/-0、整数/浮点转换、token 上限）与修复 | pending |
| O3 | `Ctree_map`/`Ctree_payload_map` 迭代器、erase、区间、比较器/ctx、拷贝/移动/自赋值与异常安全审计 | pending |
| O4 | `Ctree_generic` 遍历/visitor/walk_objects/enter-leave/skip-stop/环共享/非法输入审计 | pending |
| O5 | `tree_generic` 比较/相等/同构/规范哈希/谓词与 traits 差分审计 | pending |
| O6 | `tree_generic` 变换/剪枝/zip/路径/DP 溢出/负值/共享森林/失败原子性审计 | pending |
| O7 | `tree_codec` 编解码器边界/变异/CRLF/二进制标签/上限/custom registry 审计与修复 | pending |
| O8 | `Ctree_db` 内存 API/索引/validate/deserialize v1-v2-auto/变异原子性审计 | pending |
| O9 | CLI 参数解析/文件/别名/payload/错误/退出码/帮助审计与修复 | pending |
| O10 | `Ctree`/`tree_node` 所有权/拷贝/自赋值/环/外部节点/异常安全审计 | pending |
| O11 | HLD/LCT/LCA/RMQ/iso/centroid/heap/leftist/skew/trie/segment/Fenwick/UF 边界、溢出、深栈审计 | pending |
| O12 | BST/AVL/RB/B/B+/Treap/Splay 删除/order-stat/validate/深树与随机差分审计 | pending |
| O13 | 热点性能剖析与优化（payload 比较/哈希/拷贝、generic、map、DB、codec），benchmark 前后对比 | pending |
| O14 | 内存/UB 深水区：ASan/UBSan/LSan + `_GLIBCXX_DEBUG` + analyzer/cppcheck 全量复跑与修复 | pending |
| O15 | Fuzz 扩展：新增对抗/差分 fuzz 组与回归种子，长跑验证 | pending |
| O16 | API/契约/示例/KB/矩阵文档同步与限制清单更新 | pending |
| O17 | 可移植性/64 位/告警/Windows 分支审查与加固 | pending |
| O18 | 全量审计：扩展 O 战役 objective checker、矩阵/覆盖/边界复核 | pending |
| O19 | 全门禁回归（smoke/payload/generic/robustness/fuzz/bench/CLI/demo/repo）+ 修复 | pending |
| O20 | 最终收尾：文档/PROGRESS/审计、提交推送、远端确认、目标关闭 | pending |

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
