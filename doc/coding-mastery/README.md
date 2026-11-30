# coding-mastery：编译原理 / 数据结构 / 图论 / 线代 / 离散 / C++ 标准与 STL

> 定位：**语言与工程能力的知识底座**，服务于 iwant 的代码分析、代码生成与重构。
> 学习来源（2026-11-30）：`red-arrows.cn/cpp.php` 的 18 条 C++ 资源（已抓取其中 3 个源）、
> cplusplus.com 标准库参考、Microsoft STL 文档、biancheng C++ 教程 12 章、以及本仓库源码实践。
> 可执行证据：`demo/trees_demo.cpp`（C++17，18 项断言全 PASS）。

## 文档地图

| 文档 | 内容 | 什么时候看 |
| --- | --- | --- |
| [01-compiler-to-executable.md](01-compiler-to-executable.md) | 预处理→前端→IR→后端→汇编→链接→加载全链路；ODR/UB/ABI/模板实例化 | 要理解"代码如何变成进程" |
| [02-dsa-trees-graph-math.md](02-dsa-trees-graph-math.md) | 复杂度预算、线性结构、树的 12 种、图算法、DP 范式、线代、离散 | 选结构/估复杂度/面试复习 |
| [03-cpp-standards-stl.md](03-cpp-standards-stl.md) | C++98→26 特性地图、STL 容器/算法/迭代器/异常安全、UB 清单 | 写 C++/选型/评审 |
| [04-language-thinking.md](04-language-thinking.md) | 语言=状态机、类型=证明、编译=分阶段求值、树/图=问题形状、信任链 | 想建立"语言思维" |
| [05-capability-assessment.md](05-capability-assessment.md) | **能力自评与证据**：能做什么/不能做什么/五个测试/合作方式 | 判断我能否帮你开发 |
| [06-red-arrows-cpp-map.md](06-red-arrows-cpp-map.md) | 18 条资源逐条解读 + 学习路径 + 已抓取源笔记 | 查资料/继续学习 |
| [demo/trees_demo.cpp](demo/trees_demo.cpp) | AVL/线段树/Fenwick/Dijkstra/拓扑/矩阵/Pratt 解析器 | 验证代码能力 |

## 一分钟结论

1. **语言**：读代码先找状态与转移；编译是"分阶段求值 + 保语义改写"；**UB 是语义裂缝**。
2. **结构**：树=递归的形状，图=关系的形状，集合/位=状态的压缩；先判性质，再选算法。
3. **C++**：C++11 移动/智能指针/lambda 是分水岭；C++17 是工程性价比最高的一版；STL 选择看复杂度与失效规则。
4. **工程**：可验证的小步交付 > 一次性大改；编译/测试/回归是代码生成的生命线。
5. **能力边界**：能交付"可编译、可测试、可解释"的代码；不做无证据的承诺。

## 可执行自证（本机实测）

```powershell
cd E:\github\iwant
$env:PYTHONPATH=(Resolve-Path ai\file-class\tools\deps).Path
python -m ziglang c++ -std=c++17 -O1 -o $env:TEMP\trees_demo.exe doc\coding-mastery\demo\trees_demo.cpp
& $env:TEMP\trees_demo.exe
# ALL PASS checks=18
```

覆盖：AVL（旋转/平衡/中序）、线段树（区间和/点改）、Fenwick（前缀和）、
Dijkstra（优先队列）、Kahn 拓扑、矩阵乘法/迹、Pratt 解析器（优先级/括号/右结合/一元负）。

## 与 iwant 的关系

| 本目录 | iwant 落点 |
| --- | --- |
| 编译链路 | `[tag]` 模板生成、`g_code.i` 注册、ODR/链接约束 |
| 树/图 | `Ctree`、`Object::family`（对象世界图）、AST/知识树 |
| 复杂度/内存 | `file` 包 72 命令的性能与安全边界（64 位偏移、原子写、无界内存） |
| C++ 标准/UB | `AGENTS.md` §6 的健壮性规则、40 项缺陷修复的分类依据 |
| 语言思维 | `ai/kb/22` 作者思维体系、`ai/kb/23` 会思考的代码蓝图 |
