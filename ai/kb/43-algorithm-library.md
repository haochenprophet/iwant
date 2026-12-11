# 43 algorithm 通用算法库扩展（87 方法 / 9 域 / 84 断言）

> 文档：[doc/algorithm-class/01-general-algorithm-library.md](../doc/algorithm-class/01-general-algorithm-library.md)
> 矩阵：`ai/algorithm-class/algorithm_matrix.json`（9 域、87 方法、84 断言、0 warning）
> 验证：`ai/algorithm-class/validation`（build.ps1 + harness_main.cpp）
> 理论：`ai/kb/35-accumulation-thinking.md`（时空积分）、`ai/kb/27-coding-mastery.md`（算法/DSA 基础）

## 1. 本次做了什么

`src/algorithm` 原有 `Cfind/Creplace/Cget/Cinsert/Csearch/...`（文本/文件查找替换插入），
本次按其风格新增 9 个通用算法类，共 **87 个静态方法**：

| 域 | 类 | 方法 | 代表 |
| --- | --- | ---: | --- |
| 排序 | `Csort` | 9 | 插入/选择/冒泡/希尔/快排/归并/堆排/计数/有序判定 |
| 位运算 | `Cbits` | 10 | popcount/奇偶/反转/最低位/2 的幂/gray/next-pow/hamming/mask |
| 数论 | `Cnumber` | 12 | gcd/lcm/快速幂/素性/筛法/阶乘/Fib/欧拉函数/组合数/数位和/回文/质因数 |
| 统计 | `Cstatistics` | 10 | 均值/中位/方差/标准差/分位/极值/协方差/相关/z-score |
| 字符串 | `Cstring_alg` | 10 | KMP/Rabin-Karp/编辑距离/LCS/最长公共子串/回文/变位词/Hamming/单词反转 |
| DP | `Cdp` | 9 | LIS/0-1 背包/零钱/组合数/LCS/Kadane/爬梯/编辑距离/最小路径和 |
| 图 | `Cgraph` | 7 | BFS/DFS/Dijkstra/拓扑/连通分量/无环判定/Kruskal MST |
| 线代 | `Cmatrix` | 8 | 单位阵/乘法/转置/行列式/迹/矩阵幂/点积/范数 |
| AI/ML | `Cml` | 12 | sigmoid/softmax/熵/Gini/欧氏/manhattan/cosine/kNN/线性回归/k-means/perceptron |

## 2. 选型速查

| 需求 | 用 |
| --- | --- |
| 对数组排序、判断有序 | `Csort::quick/merge/counting/is_sorted` |
| 子串查找（含全部重叠位置） | `Cstring_alg::kmp_find/kmp_all/rabin_karp` |
| 模糊匹配/拼写距离 | `Cstring_alg::levenshtein`、`Cdp::edit_distance` |
| 两序列相似度 | `Cdp::lcs_length`、`Cstring_alg::longest_common_subsequence` |
| 最大子段/最优选择 | `Cdp::max_subarray/knapsack01` |
| 图的最短路径/连通性 | `Cgraph::dijkstra/bfs/dfs/count_components` |
| 最小生成树 | `Cgraph::kruskal_mst` |
| 向量/矩阵运算 | `Cmatrix::dot/multiply/determinant/power` |
| 特征/分类/聚类/距离 | `Cml::knn_classify/kmeans_1d/euclidean/cosine` |
| 基础统计 | `Cstatistics::mean/median/stddev/correlation` |
| 位技巧 | `Cbits::popcount/lowest_set_bit/is_power_of_two` |

## 3. 时空积分视角：只把正确增量计入能力

- **时间轴**：9 个算法域 = 9 个增量轮次，每轮"实现 → 断言 → 矩阵入账"；
- **空间轴**：`src/algorithm/<tag>.h/.cpp`，与既有包同构（`:public Object`、static、Tab/Allman）；
- **滤波器**：84 条断言 + 0 warning 才计入 `algorithm_matrix.json` 的 `complete`；
- **复利**：统一命名/边界约定，使上层 `file/path/code/ml` 等包可直接复用；
- **负债披露**：模板化/并行化/负权图/最大流/后缀结构/浮点补偿未实现，列入局限而不计分。

## 4. 复现命令

```powershell
powershell -File ai/algorithm-class/validation/build.ps1    # 0 warning
& ai/algorithm-class/validation/algorithm_test.exe          # ALGORITHM pass=84 fail=0
python ai/tools/algorithm_matrix.py                         # domains=9 methods=87
```

## 5. 结论与下一步

- 结论：`algorithm` 从"文本查找/替换工具"扩展为覆盖排序、位、数论、统计、字符串、DP、图、
  线代、ML 基础的通用算法库；接口纯 std/C++11，无第三方依赖；84/84 断言通过。
- 下一步：与 `src/code` 的生成能力结合，按 spec 自动生成新算法类骨架/动作表；
  引入基准测试（正确性之外的复杂度实测）；把 AI 部分扩展到训练/评估闭环；
  为上层包（file/path/net/ml/code）建立"算法选择"门面（facade）。
