---
name: iwant-coding-mastery
description: 做 iwant 的 C++ 开发、代码评审、算法/数据结构选型、编译链接问题定位、代码生成设计前加载。给出编译全链路、复杂度预算、树/图算法清单、C++ 标准与 STL 选型、UB 检查单、语言思维模型，并附可执行自证 demo（18 项 PASS）。
---

# iwant coding-mastery：语言与工程能力底座

## 何时用我

- 写/审 C++11/14/17 代码，尤其 `src/` 下的包、worker、CLI 命令
- 需要数据结构/算法选型与复杂度判断（树、图、DP、位运算）
- 排查"编译能过但运行诡异"的问题（UB/ODR/生命周期/链接/ABI）
- 设计代码生成/转换/解析器/知识库（编译原理与 IR）
- 要回答"这段代码为什么这样写、有没有更好的"

## 三分钟基线

| 主题 | 必记 |
| --- | --- |
| 编译链路 | 预处理 → 前端（AST/类型/模板）→ IR → 优化 → 汇编 → 链接 → 加载 → 进程 |
| UB 清单 | 有符号溢出、空指针、越界、未初始化读、悬空引用、数据竞争、严格弱序、格式串 |
| 复杂度预算 | 1s≈1e8 操作；n=1e5 需 O(n log n)；n=1e6 需 O(n) |
| 树 | BST/AVL/RB/B+/Trie/堆/线段树/Fenwick/并查集/LCA/树 DP |
| 图 | BFS/DFS/拓扑/SCC(Dijkstra/Bellman/Floyd/Kruskal/Prim/匹配/最大流) |
| C++ | C++11 移动/智能指针/lambda；C++17 optional/variant/string_view/if constexpr |
| STL | vector 默认；map 有序、unordered 平均 O(1)；sort 必须严格弱序；erase-remove |
| 链接 | 每个 .cpp 一个 TU；ODR/inline/COMDAT；`extern "C"` 稳定 ABI |

## 工作规程（改代码前）

1. 读 `AGENTS.md` + 本目录 01/02/03 相关章节；先给"状态/转移/边界"分析。
2. 定复杂度预算与数据结构；写前说清"为什么选它、代价是什么"。
3. 只做最小 diff；默认 C++11，跨平台用 `#if WINDOWS_OS`。
4. 每个改动配可执行验证：编译（0 warning）+ 单元断言/黄金测试 + 回归。
5. 生成/解析类代码必须过"结构校验 → 编译 → 运行"三层门禁，缺一不算完成。
6. 报告里写：根因（行号）、修法、验证输出；不写"应该可以"。

## 检查单

**写新代码**：生命周期/所有权？失败路径？边界（空/0/负数/超大/并发）？复杂度？内存/异常安全？UB？可测试？
**读旧代码**：状态在哪？谁改？错误码语义？隐式转换？迭代器/引用失效？链接/ODR？
**性能**：先复杂度，再内存布局，再指令；无 profiler 不下结论。
**代码生成**：知识→模板→语法→编译→测试→评审，信任链不可跳步。

## 自证与参考

```powershell
python -m ziglang c++ -std=c++17 -O1 -o $env:TEMP\trees_demo.exe doc\coding-mastery\demo\trees_demo.cpp
& $env:TEMP\trees_demo.exe   # ALL PASS checks=18
```

| 内容 | 路径 |
| --- | --- |
| 编译全链路 / 数据结构 / C++ 标准 / 语言思维 / 能力自评 | `doc/coding-mastery/01–05` |
| red-arrows 18 条资源地图 | `doc/coding-mastery/06-red-arrows-cpp-map.md` |
| 可执行 demo | `doc/coding-mastery/demo/trees_demo.cpp` |
| 项目永久约束 | `AGENTS.md` |
| 作者思维体系 | `ai/kb/22-iwant-thought-system.md` |

## 常见失败模式（避免）

- 先写实现再想边界 → 返工；先写验收再写代码。
- 用 `int` 算大数 → 溢出；用 `long` 存 Windows 偏移 → 32 位截断。
- `sort` 用 `<=` 比较 → UB。
- 返回局部引用/悬空 `string_view`。
- 只看编译过就宣布完成 → 必须跑测试。
- 生成代码不做确定性输出 → 增量构建/哈希对比失效。
