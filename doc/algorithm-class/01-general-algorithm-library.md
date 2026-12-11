# algorithm 包：通用算法库扩展（87 方法 / 9 域 / 84 断言）

> 目标：在保持 `src/algorithm` 既有风格（`Cfind`/`Creplace`/`Cget`/`Cinsert`/`Csearch`）的前提下，
> 补齐计算机与 AI 中常用、通用的算法能力。
> 机器矩阵：[ai/algorithm-class/algorithm_matrix.json](../ai/algorithm-class/algorithm_matrix.json)；
> 验证：[ai/algorithm-class/validation](../ai/algorithm-class/validation)；
> 知识：[ai/kb/43-algorithm-library.md](../ai/kb/43-algorithm-library.md)。

## 1. 先学习既有风格（本次遵循）

| 既有类 | 风格要点 | 新代码如何复用 |
| --- | --- | --- |
| `Cfind` | 继承 `Object`；`static int find(..., output)` 返回 `-1/1/0` 三态；重载指针区间 | 新类全部 `:public Object`，静态算法 + `int` 状态返回 |
| `Creplace` | 参数对象（`CreplaceParameter`）+ 多组 overload + `analyze/replace` 分离 | 输出参数/结构体显式化，算法函数不藏状态 |
| `Cget` | 字符串/数值解析辅助，`static` 值与指针双版本 | 纯函数式 API，输入 `const&`、输出引用 |
| `Cinsert` | `InsertType` 枚举 + 多 overload，文件/字符串统一入口 | 枚举/结构体命名清晰，边界参数校验 |
| `Csearch` | KMP 实现 + 辅助 `get_next` | 新 `Cstring_alg` 提供 KMP/Rabin-Karp/编辑距离等更高层能力 |

共同约定：头文件自足、`namespace n_<tag>` + `using namespace`、tabs/Allman、每 cpp 末尾
`#if <TAG>_TEST` 守卫 main、返回 `<0` 失败/`==0` 成功的框架约定。

## 2. 新增能力总览（9 类 / 87 个静态方法）

| 域 | 类 | 方法数 | 代表能力 | 复杂度 |
| --- | --- | ---: | --- | --- |
| 排序/选择 | `Csort` | 9 | insertion/selection/bubble/shell/quick/merge/heap/counting、is_sorted | O(n²)…O(n log n)/O(n+k) |
| 位运算 | `Cbits` | 10 | popcount/parity/reverse/lowest bit/power-of-two/gray/next-pow/hamming/mask | O(1)/O(log w) |
| 数论/组合 | `Cnumber` | 12 | gcd/lcm/mod_pow/is_prime/sieve/factorial/fibonacci/phi/binom/digit_sum/回文/质因数 | O(log n)…O(n log log n) |
| 统计 | `Cstatistics` | 10 | mean/median/variance/stddev/percentile/min/max/covariance/correlation/zscore | O(n)/O(n log n) |
| 字符串 | `Cstring_alg` | 10 | KMP/Rabin-Karp/Levenshtein/LCS/LCSubstr/回文/变位词/Hamming/单词反转 | O(n+m)/O(nm) |
| 动态规划 | `Cdp` | 9 | LIS/0-1 背包/零钱/组合数/LCS/Kadane/爬梯/编辑距离/最小路径和 | O(n²)/O(nW) |
| 图/树 | `Cgraph` | 7 | BFS/DFS/Dijkstra/拓扑排序/连通分量/无向环/Kruskal MST | O(V+E)/O(E log E) |
| 线性代数 | `Cmatrix` | 8 | 单位阵/乘法/转置/行列式/迹/矩阵幂/点积/范数 | O(n³) |
| AI/ML 基础 | `Cml` | 12 | sigmoid/softmax/entropy/gini/距离/cosine/kNN/线性回归/k-means/perceptron | O(n)/O(nk) |

合计 **87 个静态方法**；每个域都有独立头/cpp，`algorithm_matrix.json` 的 `coverage` 全部 `complete`。

## 3. API 示例

```cpp
#include "algorithm/sort.h"
#include "algorithm/number.h"
#include "algorithm/ml.h"

std::vector<int> a = {5, 1, 4, 2};
Csort::quick(a);                                  // 原地排序
long long g = Cnumber::gcd(48, 18);               // 6
double p = Cml::sigmoid(0.0);                     // 0.5
```

```cpp
#include "algorithm/graph.h"
std::vector<std::vector<std::pair<int,double>>> w(3);
w[0].push_back(std::make_pair(1, 1.0));
w[1].push_back(std::make_pair(2, 1.0));
std::vector<double> dist;
Cgraph::dijkstra(3, w, 0, dist);                  // dist[2] == 2.0
```

```cpp
#include "algorithm/string_alg.h"
int d = Cstring_alg::levenshtein("kitten", "sitting"); // 3
std::string s = Cstring_alg::reverse_words("the sky is blue");
```

## 4. 时空积分思维如何落到本包

对应 `ai/kb/35-accumulation-thinking.md`：不追求"写过多少算法"，只把**通过验证的正确增量**计入能力：

| 积分轴 | 本包落点 |
| --- | --- |
| 目标 | "通用算法库可被上层包直接调用" |
| 时间 | 每一轮补充一个算法域（9 域 = 9 个增量） |
| 空间 | `src/algorithm` 类/文件；与既有 find/replace/get/insert 同构 |
| 资源 | 仅 std 容器/算法，无第三方依赖 |
| 任务/动作 | 每个 `static` 方法是一个可验证动作 |
| 数据/算法 | 输入输出显式、边界返回约定统一 |
| 功能 | 排序/查找/数论/统计/字符串/DP/图/线代/ML |
| 积分/验证 | `algorithm_test.exe` 84 条断言全绿 + 0 warning；矩阵 87/87 覆盖 |
| 记忆 | `algorithm_matrix.json`、本文、`ai/kb/43` |

**错误增量（未计入）**：模板参数/泛型排序、并行算法、浮点稳定误差补偿、图的最短路负权
（Bellman-Ford/SPFA）、最大流/最小割、字符串后缀结构（SAM/后缀数组）等尚未实现，
在 §6 明确列出，不伪装为已完成。

## 5. 验证

```powershell
powershell -File ai/algorithm-class/validation/build.ps1
& ai/algorithm-class/validation/algorithm_test.exe     # ALGORITHM pass=84 fail=0
python ai/tools/algorithm_matrix.py                    # domains=9 methods=87
```

覆盖：排序 7 种 + counting 的排序结果/is_sorted；位运算 9 项；数论 12 项；统计 8 项；
字符串 10 项；DP 9 项；图 7 项；矩阵 8 项；ML 12 项；边界（空输入/非法参数/不可达）包含在内。

## 6. 扩展指南与局限

新增一个算法域：
1. 建 `src/algorithm/<tag>.h/.cpp`：`:public Object`、`namespace n_<tag>`、ctor 设 name/alias、
   `static` 方法、头文件自足、cpp 末尾守卫 main；
2. 在 `ai/algorithm-class/validation/harness_main.cpp` 加断言，`build.ps1` 源码列表加 cpp；
3. 在 `ai/tools/algorithm_matrix.py` 的 DOMAINS 加域，重跑矩阵；
4. 更新本文与 `ai/kb/43`；跑 build + harness（0 warning + 全绿）后提交。

当前局限：接口以 `int/double/std::vector/std::string` 为主，尚未模板化/泛型化；未做
并行化、SIMD、容错（浮点 Kahan）与大规模基准；图算法只覆盖单源非负权；ML 仅基础单模型，
不含训练框架/自动微分。
