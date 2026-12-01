# 158 — P161：一致性核对与能力矩阵补链

> 轮次：P161（goal 第 58 轮）｜写域：本文、`capability.json`（`doc_refs` 字段）、README/状态计数｜状态：冻结于 smoke 633/633

## 1. 一致性核对（实测）

| 项 | 结果 |
| --- | --- |
| `capability_check.py` | `capability=ok total=35 supported=35 partial=0 planned=0` |
| `capability_commands_check.py` | `capability_commands=ok commands=34`（分派表 ↔ `vcs_commands` 全等） |
| `help_consistency_check.py` | `help_consistency=ok commands=35`（含 help 自身） |
| `tools_check.py` | `tools_check=ok checkers=18 failed=0 skipped=0` |
| `doc_links_check.py` | `doc_links=ok files=162 links=3869` |
| smoke Check 数 | **633**（静态计数与运行结果一致） |
| 文档索引 | `01`–`158`，README 行覆盖到 158 |

## 2. capability 补链

`vcs-object-store` 条目新增 `doc_refs` 字段（4 条）：131 命令矩阵、153 capability 命令结构化、154 命令表校验器、157 门禁流程；使机器可读数据可直接指向权威文档，避免 note 继续膨胀。

## 3. 未实现能力与原因（131 矩阵 planned 项）

| 能力 | 未实现原因 | 后续优先级 |
| --- | --- | --- |
| 网络协议（https/ssh） | 需传输层/认证/证书，超出本地路径协议范围 | P1（大工程） |
| 递归 submodule / submodule update | 需嵌套仓库检出与 .gitmodules 双向同步 | P2 |
| SHA-1 全链路（原生 sha1 仓库） | 当前对象库固定 SHA-256，需 oid 宽度全链改造 | P2 |
| 交互式 rebase / --onto / --skip | 线性重放已覆盖主要场景，交互语义复杂 | P3 |
| notes / bisect / worktree / LFS / hooks | 与代码版本管理主目标正交 | P3 |

## 4. 限制（如实）

- 本轮无 C++ 变更、无 smoke 语义变更（计数 633 不变），未跑差分门禁。
- `doc_refs` 为静态数组，未纳入自动校验（可仿 154 扩展 checker）。

## 5. P162 建议（若继续）

1. **doc_refs 自动校验**：断言引用的文档存在（doc_links 已覆盖链接，但字段未校验）。
2. **能力矩阵回填**：把 131 的 planned 项与上表对齐，标注「本会话内不实现」。
3. 递归 submodule 或 SHA-1 全链路起步（需新会话，工作量大于一轮）。

## 6. 验证现状

- build 47 源 0/0（沿用 P160 构建）、smoke **633/633**、checkers=18、capability 35（35/0/0，commands=34）、docs 01–158
- tag `code-package-p161`
