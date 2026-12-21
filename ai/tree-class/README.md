# ai/tree-class — Tree 知识、语言 profile 与验证工作区

> 对应 `src/tree` 通用树类库（2026-12-22 tree-upgrade；基线 commit `f04597da`）。
> 理论/图片：`doc/tree/01-tree-theory.md`；全仓树代码：`doc/tree/02-tree-code-inventory.md`；
> API/用法/边界：`doc/tree/03-tree-class-library.md`；KB：`ai/kb/47-tree-knowledge.md`；
> 技能卡：`ai/skills/iwant-tree/SKILL.md`。

## 目录

| 路径 | 内容 |
| --- | --- |
| `knowledge/tree_languages.kdb` | 23 个语言 profile（22 个关键字语言 + SQL）；数据驱动 code tree；由 `tools/tree_languages_check.py --write` 生成，勿手改 |
| `tools/tree_languages_check.py` | `--write` 生成 kdb；`--check` 校验 profile 数量/别名/扩展名冲突、与 `ai/interpret/knowledge/*.kdb` 的覆盖映射 |
| `validation/samples/` | 24 份多语言样本：`sample.c/.cpp/.java/.php/.py/.js/.ts/.cs/.go/.rs/.kt/.scala/.dart/.groovy/.rb/.pl/.lua/.sh/.r`、`sample_objc.m`、`sample.swift`、`sample_matlab.mlx`、`sample.sql`、`sample_unknown.xyz` |
| `validation/harness_main.cpp` | 476 断言：旧 `tree_node/Ctree` API、核心、Spec、知识/域树、文件/源码树、Object/4D、timeline/world、tree_db、表达式求值、23 profile + generic、span/token 不变量、legacy `code_tree/1` 桥 |
| `validation/stub/` + `stub_impl.cpp` | 仅验证用的最小 Object/time 桩（不是产品代码）；真实头用 shadow include 做 `-fsyntax-only` |
| `validation/build.py` | 用 g++/clang++ 构建 harness（`-std=gnu++11 -Wall -Wextra -Werror`）；默认输出 `/tmp/iwant_tree_validation/tree_test` |
| `validation/smoke.py` | 一键门禁：语言数据 → 构建 → 476 断言 → 13 个 `src/tree/*.cpp` 真实头语法检查 |

## 复跑

```bash
python3 ai/tree-class/validation/smoke.py
# tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
# tree validation: build ok (15 sources)
# TREE pass=476 fail=0
# real_headers=ok files=13
# tree validation: PASS

python3 ai/tree-class/tools/tree_languages_check.py --check
python3 ai/tree-class/tools/tree_languages_check.py --write   # 仅修改 profile 表后
```

## 边界

- 验证基于迷你 Object/time 桩 + 真实头语法检查；未做 MSVC/Windows 实编、未链接完整 Object 宇宙、未跑原 PowerShell 全量套件。
- code tree 是启发式结构/表达式树，不是完整编译器前端；未知语言走 `generic`（只出 token/statement/block，不猜声明）并写 `unknown-language` 诊断。
- 旧 `Ccode_tree`/`code_tree/1`、`Ccode_vcs_tree`、`Ckeyword_tree` 未修改；`Ctree` 未接入 `Ckeyword_exec`。
