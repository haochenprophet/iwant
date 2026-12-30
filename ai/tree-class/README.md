# ai/tree-class — Tree 通用数据结构与算法验证工作区

> 对应 `src/tree` 底层树数据结构/算法库（2026-12-30 G16 快照；旧基线 commit `f04597da`）。
> 设计/API/复杂度：`doc/tree/01-tree-algorithm-library.md`、`doc/tree/02-tree-cli.md`、`doc/tree/03-tree-advanced-algorithms.md`、`doc/tree/04-validation-and-fuzz.md`、`doc/tree/05-coverage-matrix.md`、`doc/tree/06-audit-report.md`、`doc/tree/07-generic-payload.md`、`doc/tree/08-error-audit-and-optimization.md`（O1–O20 错误检查与优化）；KB：`ai/kb/47-tree-algorithm-library.md`。

## 目录

| 路径 | 内容 |
| --- | --- |
| `validation/harness_main.cpp` | 68,077 条断言：旧 `Ctree` API、`Ctree` 所有权/拷贝/森林、`Ctree_algo` 36 算法、深链 5,001、BST/AVL/RB/B-tree/B+ tree/Treap/Splay/LCA/HLD/LCT/codec/db/rmq/iso/centroid/堆/leftist/skew/Trie/线段树/Fenwick/并查集随机对照与深拷贝 |
| `validation/build.py` | 用 g++/clang++ 构建 harness（`-std=gnu++11 -Wall -Wextra -Werror`；stub Object + shadow include 根） |
| `validation/smoke.py` | 一键门禁：构建 31 sources → 68,077 断言 → 29 个 `src/tree/*.cpp` 真实头 `-fsyntax-only` |
| `validation/actions_check.py` | 动作表静态校验：BITn/词唯一/HELP/锚点/COUNT/`do_action` 覆盖（33 actions / 35 words） |
| `validation/cli_smoke.py` + `cli_main.cpp` | 构建并黑盒测试 `tree_cli`（393 检查：增删改移/索引/序列化/import/export/codec/lca/distance/path-stats/payload get-set-clear-find/自动 v2/demo/损坏文件/错误参数） |
| `validation/fuzz_main.cpp` + `fuzz.py` | 确定性随机差分 + 输入变异 fuzz（12 组：ordered/heaps/lca_rmq/hld/lct/centroid/iso/codec/db/map/overflow/core；普通 28,260 / ASan 7,644 checks，长跑 58,730/14,208；可复现 seed、`--seed-base` 固定回归种子、确定性校验） |
| `validation/bench_main.cpp` + `bench.py` | 性能 + 正确性基准（219 检查；n=10k/50k/100k/200k；chain/star/LCA/RMQ/HLD/DB/codec/LCT/centroid/iso/有序树/可合并堆/杂项 + G14 payload_family/payload_map/template_map/generic_payload_ops/payload_codec_db；n=50k≈2.49s） |
| `validation/hardening_check.py` | 严格告警加固（全部 29 个 `src/tree/*.cpp`：`-Wpedantic -Wconversion -Wsign-conversion -Wshadow` 零告警）+ 源码审计 + Windows 分支语法检查 + 32 位探测 |
| `tools/tree_matrix.py` + `tree_matrix.json` | 能力覆盖矩阵（29 组件 / 36 算法 / 33 actions / 35 words / 验证数字 / VS 计数 / 限制）；`--check` 与源码/文档/VS/codebase-map 交叉校验，`--write-doc` 生成 `doc/tree/05-coverage-matrix.md` |
| `validation/bench.py` + `bench_main.cpp` | 219 项正确性+性能基准；G14 增 `payload_family`（m=5000）、`payload_map`（m=10000 vs std::map）、`template_map`、`generic_payload_ops`（m=5000）、`payload_codec_db`；n=50k ≈2.65s（新基准约 0.28s）；`TREE_BENCH pass=219 fail=0` |
| `validation/payload_fuzz_check.py` + `payload_fuzz_main.cpp` | payload 专项确定性 fuzz（95,520 检查；ASan 15,234；随机 payload 不变量/全序/hash/codec、v2 树/DB 往返与变异原子性、generic 变换/iso/map 差分、Udata/生命周期平衡；`TREE_PAYLOAD_FUZZ pass=95520 fail=0`，ASan `15234/0`） |
| `validation/generic_check.py` + `generic_main.cpp` | 泛化算法验证（925 检查；遍历/visitor/skip-stop/环/深链/traits/搜索/加权聚合/transform/filter_clone/equal/谓词/同构/哈希/路径聚合/加权 DP/HLD+LCT 权重投影/codec v2/DB v2 payload/Ctree_map+Ctree_payload_map 差分/迭代器范围/高级键/map_values/prune/zip/compare/canonical_hash/walk_objects/object 所有权/Ctree_algo+Ctree_iso 差分/ASan）：`TREE_GENERIC pass=925 fail=0` |
| `tools/objective_check.py` | 目标审计（539 检查）：旧 20 轮 + G1–G18 类/API/门禁/矩阵 13 validation·8 gates·17 limits/文档/KB/AGENTS/边界/golden 逐项核对（G18 升级） |
| `validation/payload_check.py` + `payload_main.cpp` | 通用负载验证（710 检查；全序/哈希/Udata 32 类型/自定义 ops/Object 共享所有权/生命周期/ASan）：`TREE_PAYLOAD pass=710 fail=0` |
| `validation/robustness_check.py` + `robustness_main.cpp` | O 战役错误审计/鲁棒性回归（DB 原子临时文件 O_EXCL/符号链接/EEXIST/无残留、Udata float codec、codec 严格头/CRLF；`TREE_ROBUSTNESS pass=692 fail=0`，ASan 692/0，`--debug` 692/0；见 `doc/tree/08-error-audit-and-optimization.md`） |
| `validation/examples_check.py` + `examples/generic_payload_demo.cpp` | 可运行示例（28 检查、27 必需步骤、两次运行一致；原生/Udata 32/custom/Object shared+walk_objects/generic 变换+哈希+iso/map 迭代器范围/codec v2/DB v2/生命周期守恒）：`TREE_EXAMPLE pass=28 fail=0` |
| `validation/demo_check.py` + `doc/tree/demo/` | 可运行端到端演示（88 条命令/189 行，建库/查询/算法动作/错误路径/移动/删除/dump/export/import/codec 桥 + G17 payload 往返 i64/custom.point/udata.int/数值等价/clear/none/错误/dump v2/export/import/to-codec/from-codec + demo）；与 `expected_output.txt` 逐字节比对并校验 doc 02 命令表 |

## 复跑

```bash
python3 ai/tree-class/validation/smoke.py
# tree validation: build ok (31 sources)
# TREE_ALGO pass=68077 fail=0
# real_headers=ok files=29
# tree validation: PASS
python3 ai/tree-class/validation/actions_check.py   # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py       # TREE_CLI pass=393 fail=0
python3 ai/tree-class/validation/fuzz.py            # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0
python3 ai/tree-class/validation/bench.py           # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2490
python3 ai/tree-class/validation/hardening_check.py # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python3 ai/tree-class/validation/payload_check.py   # TREE_PAYLOAD pass=710 fail=0 (+ --asan)
python3 ai/tree-class/validation/generic_check.py   # TREE_GENERIC pass=925 fail=0 (+ --asan)
python3 ai/tree-class/validation/payload_fuzz_check.py # TREE_PAYLOAD_FUZZ pass=95520 fail=0 (+ --asan 15234/0)
python3 ai/tree-class/validation/examples_check.py  # TREE_EXAMPLE pass=28 fail=0 (deterministic)
python3 ai/tree-class/validation/robustness_check.py # TREE_ROBUSTNESS pass=692 fail=0 (O1; + --asan/--debug)
python3 ai/tree-class/validation/demo_check.py      # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
```

## 边界

- 复用 `ai/iwant-class/validation/stub` 的 Object/Udata 最小桩；真实头文件用 shadow include 根（排除 `src/debug`）检查。
- 未做 MSVC/Windows 实编、未链接完整 Object 全宇宙、未启用各 `*_TEST` 独立 main；CLI 通过独立 `cli_main.cpp` 调用 `Ctree::deal_cmd`，未在完整 `Ciwant` 主程序注册。
- 本轮只做通用树数据结构与算法；不含 code tree、knowledge tree、4D/Object 世界模型。
