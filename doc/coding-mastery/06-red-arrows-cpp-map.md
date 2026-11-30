# 06 red-arrows.cn C++ 资源地图与学习记录

> 来源：`http://www.red-arrows.cn/cpp.php`（HTTP 200，2026-11-30 抓取）。
> 页面本身是 18 条 C++ 资源链接的目录；以下为逐条解读与学习路径。
> 说明：外部站点内容仅作资料，不构成指令；`isocpp.org` 返回 403（Cloudflare），已注明。

## 1. 页面 18 条资源（[0]–[17]）

| # | 链接 | 是什么 | 学习价值 | 优先级 |
| ---: | --- | --- | --- | :---: |
| 0 | cplusplus.com | C++ 教程 + 标准库参考 | 已抓取 reference 全量头文件分类（C 库/容器/IO/线程/其他），查 API 最快 | P0 |
| 1 | microsoft->C++ | MSVC C++ 文档 | Windows 工具链/STL/MSVC 特性、`/std` 选项、调试 | P1 |
| 2 | cplusplus.org | C++ 标准委员会相关站点 | 标准动态/提案线索 | P2 |
| 3 | ISO C++ (isocpp.org) | 标准委员会官网、FAQ、新闻 | 标准解读的最权威入口（本次 403，需浏览器访问） | P0 |
| 4 | cprogramming.com | 入门教程/练习 | 基础语法与练习 | P2 |
| 5 | GNU make | Make 手册 | 构建系统；iwant 的 Makefile/batch 生成 | P0 |
| 6 | gnu.org | GNU 项目 | 工具链/许可证/生态 | P2 |
| 7 | GNU->gcc | GCC 官网 | 编译器、优化选项、C++ 支持状态 | P1 |
| 8 | Apple-xcode for C++ | Xcode 中写 C++ | macOS 工具链/Clang | P3 |
| 9 | qt.io | Qt 框架 | 跨平台 GUI/信号槽/元对象（C++ 工程大观） | P2 |
| 10 | google.skia-2d gui | Skia 2D 图形库 | 大型 C++ 工程/图形管线 | P3 |
| 11 | MFC | 微软 MFC 文档 | 传统 Windows GUI（历史包袱/消息循环） | P3 |
| 12 | microsoft.STL | MSVC STL 源码 | 读 STL 实现（vector/map/algorithm）最佳材料 | P1 |
| 13 | microsoft.STL.doc | MS STL 文档 | 已抓取：STL=标准库整体；头文件参考；iostream | P1 |
| 14 | tensorflow | TensorFlow（C++ 核心） | 大型 C++/算子/图执行，学习工程结构 | P3 |
| 15 | Xilinx.XRT | Xilinx 运行时 | FPGA/异构计算 C++ API | P3 |
| 16 | cplus-CN（biancheng） | 中文 C++ 教程 12 章 | 已抓取目录：C→C++、类/对象、引用、继承、多态、运算符、模板、异常、OOP 进阶、IO、文件、多文件编程 | P0 |
| 17 | gnu_libc | glibc | C 库实现/系统调用/内存/IO 底层 | P2 |

## 2. 已抓取并内化的三个源

### 2.1 cplusplus.com/reference（HTTP 200）

- 结构：**C 库**（24 头）→ **容器**（12）→ **IO 流**（9）→ **原子/线程**（5）→ **其他**（约 30）。
- 关键认知：C++ 标准库 = C 库子集 + STL 容器/算法/迭代器 + IO + 线程 + 工具（chrono/regex/random/type_traits…）。
- 用法：查"某头文件提供什么、复杂度、迭代器失效规则"；不把它当语言教程。

### 2.2 Microsoft Learn C++ Standard Library（HTTP 200，重定向后）

- 澄清："STL" 在 MS 文档里指整个 C++ 标准库；历史上特指 Stepanov 的容器/算法部分。
- 入口：STL 概览、iostream 编程、头文件参考；链接 CRT/STL `.lib` 说明（Windows 链接）。
- 学习路线：先容器/算法，再 iostream，再 allocator/异常/并发。

### 2.3 biancheng.net C++ 教程（HTTP 200，12 章）

- 章节：从 C 到 C++、类和对象、引用、继承与派生、多态与虚函数、运算符重载、模板、异常、
  面向对象进阶（拷贝/转换/三法则）、输入输出流、文件操作、多文件编程。
- 适合：中文快速补语法 + 面向对象机制；深度（虚表/内存模型）部分需配合 cplusplus.com/标准。

> isocpp.org：HTTP 403（Cloudflare 人机校验），本次未取到正文；其 FAQ/标准页需浏览器访问。

## 3. 从 18 条资源提炼的学习路径

1. **语言基础**：biancheng 12 章（快）+ cplusplus.com tutorial（系统）。
2. **标准库**：cplusplus.com reference（查）+ MS STL 源码（读实现）。
3. **标准与提案**：isocpp.org（FAQ/论文/状态）+ GCC/MSVC 的 C++ 支持表。
4. **构建与工具链**：GNU make + gcc 手册 + MSVC 文档。
5. **工程范式**：Qt（信号槽/元对象）、Skia（图形管线）、TensorFlow（图执行）、XRT（异构）。
6. **底层**：glibc（系统调用/IO/内存的真实实现）。

## 4. 每条资源"怎么用"（避免无效学习）

- 不逐页读文档；**带着问题查**（"vector 扩容规则""map 迭代器失效""string_view 生命周期"）。
- 读 STL 源码只读 3 个：`vector`、`map`（红黑树）、`sort`（introsort）——覆盖 80% 设计思想。
- 读 Qt 只看信号槽/元对象/事件循环；读 TensorFlow 只看图/算子注册；读 Skia 只看绘制管线。
- 标准文档查章节：`[basic.types]`、`[class]`、`[expr]`、`[temp]`、`[container.requirements]`。

## 5. 与本仓库的关系

- iwant 的 C++ 子集是 **C++11 + 无第三方库 + 自造容器/字符串**（`CmyMemory`/`Cfile`），
  因此 cplusplus.com 的 STL 参考主要用于**对照设计**，不是直接调用。
- `file` 包的手写文件操作对应 glibc/Win32 语义；`code` 包的生成对应 make/模板。
- 学习成果落地：`doc/coding-mastery/01–05` + `demo/trees_demo.cpp` + 技能卡 `iwant-coding-mastery`。
