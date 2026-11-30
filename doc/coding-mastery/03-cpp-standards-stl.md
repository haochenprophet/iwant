# 03 C++ 标准与 STL：版本地图与工程用法

> 目标：能回答"这个特性是哪个标准引入的、能不能用、代价是什么、替代方案是什么"。
> 本仓库约束：**C++11**（`gnu++11`）+ 不用第三方库；新代码优先 C++11 子集，文档标注更高标准特性。

## 1. 标准时间线

| 标准 | 常用名 | 关键新增 | 工程影响 |
| --- | --- | --- | --- |
| C++98/03 | C++98 | STL、异常、RTTI、模板 | 基础盘；`auto_ptr` 等已废弃 |
| C++11 | C++0x | 移动语义、`auto`、`nullptr`、`enum class`、lambda、`constexpr`、智能指针、线程库、变参模板、`static_assert`、`override/final` | **现代 C++ 起点**；本仓库目标 |
| C++14 | — | 泛型 lambda、变量模板、`constexpr` 放宽、`make_unique` | 小步改进 |
| C++17 | — | `if constexpr`、结构化绑定、`optional/variant/any/string_view`、`filesystem`、`inline` 变量、折叠表达式、CTAD、并行算法 | 工程性价比最高的一版 |
| C++20 | — | concepts、ranges、协程、modules、`span`、`format`、`jthread`、三路比较 `<=>` | 范式升级；编译器支持参差 |
| C++23 | — | `expected`、`print`、`flat_map/flat_set`、`mdspan`、`std::byteswap`、ranges 增强、deducing this | 渐进落地 |
| C++26 | 草案 | 反射（P2996）、契约、模式匹配、`std::execution` 等 | 方向明确，尚未全面可用 |

## 2. C++11 核心（必须吃透）

- **移动语义**：右值引用 `T&&`、移动构造/赋值、`std::move`（只是 cast）、`std::forward`（完美转发）。
  陷阱：`move` 后对象"有效但未指定"；不要返回局部变量的 `&&`；`noexcept` 影响 `vector` 扩容选择移动还是拷贝。
- **智能指针**：`unique_ptr`（独占，零开销）、`shared_ptr`（引用计数，控制块）、`weak_ptr`（破循环）。
  规则：默认 `unique_ptr`；需要共享才 `shared_ptr`；不要 `shared_ptr` 管理 `this`（用 `enable_shared_from_this`）。
- **auto/decltype**：`auto` 默认丢弃引用/const（`auto&`/`const auto&` 显式）；`decltype(auto)` 保留。
- **nullptr**：类型安全，替代 `NULL/0`；重载决议中优先匹配指针。
- **enum class**：强类型、限定作用域、可指定底层类型；iwant 动作枚举用它（`FileAtcion`）。
- **constexpr**：编译期求值；C++11 限制多（单 return），C++14 放宽；`static_assert` 做编译期断言。
- **lambda**：捕获列表（`[&]`/`[=]`/`[this]`）、`mutable`、返回类型推导；捕获生命周期风险（悬空引用）。
- **线程**：`std::thread`、`mutex`、`condition_variable`、`atomic`、`future/promise`；C++11 内存模型（顺序一致默认）。
- **变参模板**：`template<class... Ts>` + 递归/折叠；`std::tuple`/`apply` 基础。
- **RAII**：构造获取、析构释放；异常安全的基础；`lock_guard`/`unique_lock`/自定义 guard。

## 3. C++14/17 工程重点

- **C++14**：`make_unique`、泛型 lambda（`[] (auto x){}`）、`std::integer_sequence`、变量模板、`constexpr` 放宽。
- **C++17**：
  - `if constexpr`：编译期分支，替代 SFINAE 的一部分；
  - 结构化绑定 `auto [a,b] = pair`；
  - `std::optional/variant/any`：类型安全的"可能没有/多选一/任意"；
  - `std::string_view`：只读视图，零拷贝，注意**生命周期**（不拥有内存）；
  - `std::filesystem`：路径/目录/文件操作（本仓库 file 包不用它，手写 Win32/POSIX）；
  - `inline` 变量：头文件定义全局对象不再 ODR 冲突；
  - 折叠表达式 `(args + ...)`；
  - CTAD：类模板实参推导；
  - 并行算法（`std::execution`，需 TBB 后端）。
- **C++20**：concepts（约束模板）、ranges（管道 `|`）、协程（`co_await`）、modules（`import`）、
  `std::span`（连续内存视图）、`std::format`（类型安全格式化）、`jthread`（自动 join + stop_token）、`<=>`。
- **C++23**：`std::expected<T,E>`（错误即值）、`std::print`、`flat_map`、`mdspan`、`deducing this`。
- **C++26（方向）**：反射、契约、模式匹配、`std::execution` 正式化；当前不用于本仓库。

## 4. STL：选择与代价

### 4.1 容器

| 需求 | 首选 | 理由/代价 |
| --- | --- | --- |
| 默认序列 | `vector` | 连续、缓存友好、摊还 O(1) 尾插 |
| 两端进出 | `deque` | 分段连续；中间操作贵 |
| 频繁中间插入 | `list` | O(1) 已知位置；缓存差 |
| 有序映射 | `map/set`（红黑树） | O(log n)；迭代器稳定 |
| 哈希映射 | `unordered_map/set` | 平均 O(1)；最坏 O(n)、迭代器失效 |
| 固定大小 | `array` | 无堆分配、编译期大小 |
| 位集 | `bitset`/`vector<bool>` | 空间省；`vector<bool>` 是特化，慎用 |
| 字符串 | `string` | SSO；`string_view` 只读零拷贝 |
| 适配器 | `stack/queue/priority_queue` | 底层容器可换（`vector`/`deque`） |

### 4.2 迭代器与算法

- 迭代器类别：输入/输出/前向/双向/随机访问/连续（C++20）。
- `<algorithm>` 必会：`sort/stable_sort/nth_element/lower_bound/upper_bound/equal_range/unique/partition/merge/inplace_merge/heap_*/minmax_element/all_of/any_of/find_if/copy_if/transform/accumulate`（`<numeric>`）。
- 谓词/比较器：严格弱序（`sort` 必须严格 `<`；`<=` 会 UB）；捕获状态要可复制。
- **erase-remove idiom**：`v.erase(remove(v.begin(),v.end(),x),v.end())`；C++20 有 `std::erase`。
- ranges（C++20）：`views::filter/transform/take/drop/join`，惰性求值；注意 view 生命周期。

### 4.3 内存与异常安全

- 分配器：`allocator<T>` 接口；自定义分配器（池/共享内存）用于性能/嵌入式。
- `new/delete` 配对；数组用 `new[]/delete[]`；优先容器/智能指针。
- 异常安全三级：基本保证（不泄漏）、强保证（回滚）、不抛保证（`noexcept`）。
- Rule of 0/3/5：能默认就不写；写了析构/拷贝/移动之一，通常五个都要考虑。
- 拷贝省略（RVO/NRVO）与 `std::move` 返回局部变量（多余，反而可能阻止 RVO）。

### 4.4 C++ 常见 UB 清单（生成代码/评审必查）

有符号整数溢出；空指针解引用；越界访问；未初始化读；`delete` 非 `new` 指针/重复 delete；
`memcpy` 非平凡类型；`reinterpret_cast` 后对齐/别名违规；`std::sort` 比较器非严格弱序；
悬空引用/迭代器；数据竞争；`printf` 格式与参数不匹配；`switch` 落空；返回局部引用。

## 5. 编译/链接/ABI 工程要点

- 每个 `.cpp` 是独立 TU；头文件只放声明 + inline/模板/constexpr。
- `#pragma once` 或 include guard；iwant 用 `#ifndef X_H`。
- 符号可见性：`static`（TU 内）、匿名 namespace（TU 内）、`extern`（跨 TU）、`inline`（多 TU 合并）。
- `extern "C"` 关掉名字修饰，用于 C 接口/动态库导出。
- ABI 兼容：不要跨编译器边界传 STL 类型；用 C 结构体/裸指针接口。
- 调试/优化：`-O0 -g` 调试；`-O2 -DNDEBUG` 发布；`-fsanitize=address,undefined` 测试。

## 6. 与本仓库（iwant）的约束对照

| iwant 规则 | C++ 依据 |
| --- | --- |
| C++11、无第三方库 | 兼容老工具链；`gnu++11` |
| 返回码 `<0/0/>0` | 不用异常做控制流；跨 ABI 稳定 |
| 所有类继承 `Object` | 统一内存/生命周期/注册 |
| `#if WINDOWS_OS` / `#if LINUX_OS` | 条件编译，避免 `#ifdef` 宏污染 |
| 头文件 include 具体依赖 | 避免"桩恰好有"掩盖缺失（`fileText.h` 教训） |
| `[tag]` 模板生成类 | C++ 源码即数据；生成物要过 ODR/编译 |

## 7. 学习路径（按投入产出）

1. C++11 核心（移动/智能指针/lambda/constexpr/线程）→ 能写现代 C++。
2. C++17（optional/variant/string_view/if constexpr/结构化绑定）→ 工程最实用。
3. STL 容器/算法/迭代器 → 选型不犯错。
4. 编译/链接/ABI/UB → 能定位"诡异 bug"。
5. C++20 concepts/ranges/modules → 写库/模板进阶。
6. C++23/26 按需跟踪（expected/print/反射/契约）。
