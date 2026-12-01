# 157 — P160：门禁回归流程固化

> 轮次：P160（goal 第 57 轮）｜写域：本文、`AGENTS.md` 门禁流程、smoke +1、README/状态计数｜状态：冻结于 smoke 633/633

## 1. 改动

- **AGENTS §5 门禁流程**（两行，写入 code package 门禁块）：
  1. 每轮通过后：`gate.ps1 -ArchiveBaseline`（把当前 exe 归档到 `validation/baseline/`）；
  2. 下一轮开始：`gate.ps1 -SkipBuild -WithDiff`（自动用归档基线跑 224 步差分）。
- **smoke +1 断言** `gate archive option`：读取 `gate.ps1` 文本，断言含 `ArchiveBaseline`（防止选项被误删）→ **632 → 633**。
- 未实现能力（递归 submodule / SHA-1 全链路）本轮未推进：剩余 goal 轮次仅 3 轮，优先保证门禁流程与文档一致性；已在 §4 明确留待后续会话。

## 2. 验证（实测）

- `build.ps1`：0 error / 0 warning（47 源）
- `smoke.ps1`：**633/633 PASS**（新断言 PASS，全量 632 无回归）
- `gate.ps1 -SkipBuild`：`gate=ok tests=633`
- diff 基线流程已验证（P159：`diff=ok steps=224` 对归档 p158 exe）
- 文档计数 01–157

## 3. 限制（如实）

- 断言只检查脚本文本包含关键字，不验证归档真正执行（P159 已人工验证）。
- 递归 submodule、SHA-1 全链路、交互式 rebase、notes/bisect/worktree/LFS 仍未实现（见 131 矩阵 planned 项）。
- 本轮无 src 变更，未跑 diff（基线 exe 是同一构建族）。

## 4. 后续（本会话剩余轮次）

1. **P161**：收尾核对（docs/README 索引、capability、checkers、smoke 计数一致性）+ plan checklist。
2. **P162**：capacity 收尾：对 131 矩阵中 planned 项补「未实现原因/后续优先级」并从 capability 引链。
3. 到达 60 轮上限后由用户决定是否继续。

## 5. 验证现状

- build 47 源 0/0、smoke **633/633**、checkers=18、capability 35（35/0/0）、docs 01–157
- tag `code-package-p160`
