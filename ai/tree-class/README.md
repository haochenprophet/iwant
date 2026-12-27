# ai/tree-class — Tree 通用数据结构与算法验证工作区

> 对应 `src/tree` 底层树数据结构/算法库（2026-12-22；基线 commit `f04597da`）。
> 设计/API/复杂度：`doc/tree/01-tree-algorithm-library.md`；KB：`ai/kb/47-tree-algorithm-library.md`。

## 目录

| 路径 | 内容 |
| --- | --- |
| `validation/harness_main.cpp` | 67,793 条断言：旧 `Ctree` API、`Ctree` 所有权/拷贝/森林、`Ctree_algo` 36 算法、深链 5,001、BST/AVL/RB/B-tree/B+ tree/Treap/Splay/LCA/HLD/LCT/codec/db/堆/Trie/线段树/Fenwick/并查集随机对照与深拷贝 |
| `validation/build.py` | 用 g++/clang++ 构建 harness（`-std=gnu++11 -Wall -Wextra -Werror`；stub Object + shadow include 根） |
| `validation/smoke.py` | 一键门禁：构建 → 67,793 断言 → 21 个 `src/tree/*.cpp` 真实头 `-fsyntax-only` |

## 复跑

```bash
python3 ai/tree-class/validation/smoke.py
# tree validation: build ok (23 sources)
# TREE_ALGO pass=67793 fail=0
# real_headers=ok files=21
# tree validation: PASS
```

## 边界

- 复用 `ai/iwant-class/validation/stub` 的 Object/Udata 最小桩；真实头文件用 shadow include 根（排除 `src/debug`）检查。
- 未做 MSVC/Windows 实编、未链接完整 Object 全宇宙、未启用各 `*_TEST` 独立 main。
- 本轮只做通用树数据结构与算法；不含 code tree、knowledge tree、4D/Object 世界模型。
