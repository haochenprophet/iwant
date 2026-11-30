# 27 编程语言能力底座：编译 / 数据结构 / 图论 / 线代 / 离散 / C++ 标准与 STL

> 目的：回答"是否具备帮你开发代码的能力"，并把这轮学习固化为可加载技能。
> 最终产品：`doc/coding-mastery/`（01–06 + demo）；技能卡：`ai/skills/iwant-coding-mastery/SKILL.md`。

## 0. 一句话结论

能力不是"知道很多名词"，而是**能把问题落到状态机、数据结构、复杂度、编译链路与验证门禁上**。
本轮用一份 C++17 可执行程序（AVL/线段树/Fenwick/Dijkstra/拓扑/矩阵/Pratt，18 项断言 PASS）自证了
"写得出、编得过、跑得对"；同时把编译全链路、树/图/线代/离散、C++11–26 与 STL 固化成文档。

## 1. 学习来源（2026-11-30）

| 来源 | 内容 | 状态 |
| --- | --- | --- |
| `red-arrows.cn/cpp.php` | 18 条 C++ 资源目录 | 已抓取、逐条解读（`06-red-arrows-cpp-map.md`） |
| cplusplus.com/reference | C 库/容器/IO/线程/工具头文件全表 | 已抓取 |
| Microsoft Learn C++ Standard Library | STL 定义、头文件参考、iostream | 已抓取（重定向后） |
| biancheng.net C++ 教程 | 12 章（C→C++、类、引用、继承、多态、运算符、模板、异常、OOP 进阶、IO、文件、多文件） | 已抓取 |
| isocpp.org | 标准委员会官网 | 403（Cloudflare），标注 |

## 2. 六篇文档

| 文档 | 核心 |
| --- | --- |
| `01-compiler-to-executable.md` | 预处理→前端→IR→优化→后端→汇编→链接→加载；ODR/UB/ABI/模板实例化 |
| `02-dsa-trees-graph-math.md` | 复杂度预算、线性结构、12 类树、图算法、DP 范式、线代、离散 |
| `03-cpp-standards-stl.md` | C++98→26 特性地图、STL 选型、异常安全、UB 清单 |
| `04-language-thinking.md` | 语言=状态机、类型=证明、编译=分阶段求值、树/图=问题形状、信任链 |
| `05-capability-assessment.md` | 能力分级（强/中/弱）、五个测试、合作方式 |
| `06-red-arrows-cpp-map.md` | 18 条资源逐条解读与学习路径 |

## 3. 可执行证据

```powershell
python -m ziglang c++ -std=c++17 -O1 -o $env:TEMP\trees_demo.exe doc\coding-mastery\demo\trees_demo.cpp
& $env:TEMP\trees_demo.exe
# PASS avl.size / avl.inorder.sorted / avl.balanced / avl.height<=20 / avl.contains
# PASS seg.full / seg.range / seg.add / fenwick.all / fenwick.first3
# PASS dijkstra / topo / matrix.multiply / matrix.trace
# PASS parser.precedence / parser.paren / parser.right_assoc / parser.unary
# ALL PASS checks=18
```

## 4. 能力自评（摘要）

- **强**：C++11/14/17 工程、数据结构/算法、文件与系统编程、编译/链接/ABI 理解、测试与验证、文档知识工程、SQL/数据建模、模板驱动代码生成（G1 已跑通）。
- **中**：模板元编程、并发、完整编译器实现、跨语言语义转换、大型重构（须分步验证）。
- **弱/不做**：权重级训练/微调（不存在该接口）、完整 C++ 标准实现、无验证的大规模生成、本机缺失环境的承诺。
- **合作方式**：验收条件先行、小步交付、证据交付（编译/测试输出）、边界明确、遵守 `AGENTS.md`。

## 5. 与 iwant 的映射

| 知识 | iwant 落点 |
| --- | --- |
| 编译链路/ODR/链接 | `[tag]` 模板生成、`g_code.i` 注册、LTO/ABI 边界 |
| 树/图 | `Ctree`、`Object::family`（对象世界图）、知识树（kb） |
| 复杂度/内存 | file 包 72 命令的性能与安全边界 |
| C++ 标准/UB | `AGENTS.md` §6、40 项缺陷分类 |
| 语言思维 | `ai/kb/22` 作者思维体系、`ai/kb/23` 会思考的代码 |

## 6. 使用方式

- 新会话：`AGENTS.md` 自动加载；做 C++/算法/编译相关任务时加载技能 `iwant-coding-mastery`。
- 判断我能否开发：用 `05-capability-assessment.md` §3 的五个测试，任选一个给我。
- 环境受限（无 MySQL/无 MSVC SDK）时，按文档中的替代验证方案（Zig clang + 桩）执行。
