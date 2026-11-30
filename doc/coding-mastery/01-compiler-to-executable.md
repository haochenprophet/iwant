# 01 从源代码到可执行程序：编译全链路

> 本文是"语言能力"的骨架：任何代码生成/代码分析工具，最终都要落到这条链路上。
> 证据：本仓库用 Zig 自带 clang 验证过 `src/file` 真实代码（见 `ai/file-class/validation/`），
> 演示程序见 `demo/trees_demo.cpp`（C++17 编译运行 18 项断言 PASS）。

## 0. 一张图

```
main.cpp
  │ ① 预处理 cpp（宏展开、#include 展开、条件编译）
  ▼
main.ii / TU（translation unit，一个 .cpp + 所有头 = 一个编译单元）
  │ ② 前端（词法→语法→AST→名字查找→类型检查→模板实例化→语义）
  ▼
GIMPLE / IR（与源语言无关的中间表示）
  │ ③ 中端优化（内联、常量传播、DCE、LICM、循环变换、向量化、去虚化）
  ▼
RTL / 机器相关 IR
  │ ④ 后端（指令选择、寄存器分配、调度、ABI 约定）
  ▼
main.s（汇编）
  │ ⑤ 汇编器 as
  ▼
main.o（可重定位目标文件：.text/.data/.bss/.rodata + 符号表 + 重定位表）
  │ ⑥ 链接器 ld（符号解析、重定位、静态库/动态库、LTO、COMDAT 折叠）
  ▼
a.out / main.exe（ELF / PE 可执行文件）
  │ ⑦ 加载器 execve/LoadLibrary（虚拟内存、ASLR、动态链接、重定位、启动代码）
  ▼
进程：_start → __libc_start_main → main → 返回/exit
```

## 1. 预处理（preprocess）

- 一个 `.cpp` + 它包含的所有头 = **一个 translation unit**；每个 TU 独立编译，最后链接。
- 宏是**文本替换**：没有类型、没有作用域，`#define` 的坑（重复求值、优先级、逗号）都来自这里。
- `#include` 是文本插入：头文件必须有 include guard 或 `#pragma once`；否则重复定义/重复展开。
- 条件编译 `#if WINDOWS_OS / #if LINUX_OS` 是 iwant 的跨平台手段（README 规则 7 的延伸）。
- `#include "x.i"`（如 `file_action.i`）是本仓库的"数据表内联"技巧：把表放进单个 TU，靠宏/结构体初始化生成代码。

**iwant 关联**：`src/object/object.cpp:2` 包含自己生成的 `global/g_code.i` —— 预处理期把"世界注册表"注入内核。

## 2. 前端（front-end）

| 阶段 | 做什么 | C++ 的难点 |
| --- | --- | --- |
| 词法 | 字符 → token | 原始字符串、用户定义字面量、`>>` 在模板中的歧义、行拼接 |
| 语法 | token → AST | 最难的歧义语言之一：`a<b>c`（模板 vs 比较）、most vexing parse |
| 名字查找 | 标识符 → 声明 | 依赖名、ADL（参数相关查找）、using、重载决议 |
| 类型检查 | 表达式/声明合法性 | 隐式转换序列、模板推导、SFINAE、concepts |
| 模板实例化 | 泛型 → 具体代码 | **两阶段查找**（定义期 + 实例化期）、实例化爆炸 |
| 语义 | 生成 IR | ODR（单一定义规则）、`constexpr` 求值、异常规格 |

- **ODR**：同一实体在所有 TU 中只能有一个定义；inline 函数/变量、模板、类定义可多 TU 相同。
  违反 ODR 通常**不报错**，链接器随机保留一个，产生"诡异行为"——这是 C++ 最危险的 bug 类型之一。
- **模板实例化**发生在编译期，实例化后的代码进 `.o`；`extern template` 可抑制重复实例化。
- **constexpr/consteval** 把计算前移到编译期：`constexpr` 函数在常量上下文求值，否则运行期。
- **C++20 modules** 取代文本 include，理论上消除宏泄漏与重复解析；本仓库仍用传统头文件。

## 3. 中端优化（optimizer）

- 现代编译器用 **SSA**（静态单赋值）形式；`-O2` 典型 pass：
  内联、常量传播、公共子表达式、死代码删除、循环不变量外提、循环展开、向量化（SIMD）、
  去虚化（devirtualization）、尾调用、寄存器分配前的指令合并。
- **UB 是优化的前提**：编译器假设"有符号溢出不会发生、空指针不会解引用"。一旦 UB，优化可能把
  "错误代码"变成任意行为（包括删除整个循环）。`-fsanitize=undefined` 可以在调试期抓 UB。
- `-O0` 与 `-O2` 行为不同，常见于"没 volatile 的共享变量""越界访问""未初始化读"——这些是 UB，不是优化 bug。
- **LTO**（链接时优化）把优化推迟到链接期，可跨 TU 内联/去虚化；iwant 的 `.i` 表若跨 TU 使用，LTO 会改变符号可见性。

## 4. 后端（back-end）与 ABI

- 指令选择 → 寄存器分配 → 指令调度 → 汇编输出。
- **ABI（应用二进制接口）**决定调用约定：参数放哪些寄存器/栈、返回值、栈对齐、名字修饰（name mangling）。
  - x86-64 System V（Linux/macOS）：整数参数 RDI/RSI/RDX/RCX/R8/R9，浮点 XMM0-7，红色区域 128B。
  - Windows x64：RCX/RDX/R8/R9 + XMM0-3，**32B shadow space**，无红色区域。
- C++ 特有布局：虚表指针 vptr（通常对象首地址）、虚基类偏移、RTTI、异常表（LSDA）、
  构造/析构的多个变体（完整对象 vs 基类子对象）。
- 跨编译器 ABI 不兼容：MSVC 与 GCC/Clang 的 `std::string` 布局、异常模型、名字修饰不同；
  插件/动态库接口应用 C ABI 或稳定 ABI 层。
- `-fno-exceptions/-fno-rtti` 会影响异常/RTTI 表；嵌入式常见。

## 5. 目标文件（.o / .obj）

- 节：`.text`（代码）、`.data`（已初始化全局）、`.bss`（零初始化）、`.rodata`（只读常量）、
  `.eh_frame`（异常展开）、`.init_array`（静态构造）、`.debug_*`（调试信息）。
- 重定位表：哪些位置需要链接器填地址（函数调用、全局变量、字符串常量）。
- 符号表：全局符号、局部符号、弱符号、未定义符号（UND）。
- PIC/PIE：位置无关代码，靠 GOT/PLT 间接寻址；现代 Linux 默认 PIE。

## 6. 链接（linker）

- **符号解析**：多个 `.o` 的未定义符号在其他 `.o`/库中找定义；强/弱符号规则；重复定义报错（除非 inline/COMDAT）。
- **重定位**：把占位地址替换成最终地址（相对/绝对）。
- **静态库 vs 动态库**：`.a` 按需抽取目标文件；`.so/.dll` 运行期加载，导出符号表。
- **COMDAT/弱符号**：模板实例化、inline 函数在多个 TU 重复时由链接器合并。
- **启动代码**：`_start`（CRT）→ 设置环境 → `__libc_start_main` → 全局构造（`.init_array`）→ `main` → 析构/`exit`。
- **静态初始化顺序问题**：不同 TU 的全局对象构造顺序未定义；iwant 的 `object_global` 负责信号注册，
  依赖"静态期构造"（`object.cpp:1254`），这类代码要避免跨 TU 依赖初始化顺序。

## 7. 加载与运行（loader / OS）

- 可执行文件映射进虚拟内存（代码段只读、数据段可写）；ASLR 随机化基址。
- 动态链接器解析依赖、重定位、调用 `init`；Windows 由 PE 加载器 + IAT 完成。
- 进程内存布局：代码/数据/BSS/堆（brk/mmap）/栈（向下增长，默认 1–8 MB）/共享库/环境/argv。
- 系统调用是用户态→内核态的唯一入口（Linux syscall，Windows ntdll/Syscall）。

## 8. C++ 编译期特有的机制

| 机制 | 发生阶段 | 影响 |
| --- | --- | --- |
| 模板实例化 | 编译期 | 代码膨胀、编译时间、错误信息长 |
| `constexpr` 求值 | 编译期 | 可把表/字符串/哈希放进 `.rodata` |
| `inline` 变量（C++17） | 链接期 | 头文件定义全局对象不再 ODR 冲突 |
| `static` 局部对象 | 运行期首次 | 线程安全初始化（C++11 magic statics） |
| 预编译头（PCH）/modules | 编译期 | 减少重复解析 |
| LTO | 链接期 | 跨 TU 优化/内联 |
| 异常表/RTTI | 链接+运行 | 体积、ABI、二进制兼容 |

## 9. 调试与诊断工具

- 调试信息：`-g` 生成 DWARF/PDB；调试器按行/变量映射回源码。
- Sanitizers：ASan（越界/UAF）、UBSan（UB）、TSan（数据竞争）、MSan（未初始化）。
- 分析：`nm/objdump/readelf`（Linux）、`dumpbin`（Windows）、`-fdump-tree-*`（GCC IR）。
- 性能：`perf`、VTune、`-ftime-trace`（Clang 编译耗时）。

## 10. 对代码生成/分析工具的直接启示

1. **任何"生成代码"必须能被编译验证**：语法正确 ≠ 语义正确 ≠ 链接通过；三层门禁缺一不可。
2. **表驱动生成要过 ODR/链接关**：`[tag]` 模板生成的类若重复定义/内联不一致，错误在链接期才暴露。
3. **ABI 是跨语言/跨编译器的硬边界**：生成 C++ 插件接口时用 C ABI（`extern "C"`）。
4. **UB 是"看不见的语义"**：生成器必须避免有符号溢出、空指针、越界、未初始化，否则优化会放大错误。
5. **构建缓存**：生成器应输出确定性内容（顺序、换行、格式），否则 LTO/增量构建失效。
