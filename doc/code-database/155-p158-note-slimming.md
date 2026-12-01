# 155 — P158：capability note 瘦身 + 门禁基线目录

> 轮次：P158（goal 第 54 轮）｜写域：本文、`capability.json` note、`gate.ps1` 基线目录、`.gitignore`、README/状态计数｜状态：冻结于 smoke 632/632

## 1. 改动

- **capability note 瘦身**：`vcs-object-store` 的 `note` 从「P106–P157 逐轮追加史」改为一句摘要（指向 `131` 命令矩阵、`153/154` 结构化数据与校验器），历史仍可经文档 131 附录追溯；`vcs_commands`（34）与 `vcs_command_count` 字段保持不变。
- **门禁基线目录约定**：`gate.ps1 -WithDiff` 未显式给 `-Old` 时，优先从 `ai/code-package/validation/baseline/` 取最新 `*.exe`；目录不存在或无 exe 时回退旧的 `code_cli_p*.exe` 扫描；仍无则 `gate_diff=skipped`。
- **`.gitignore`**：新增 `ai/code-package/validation/baseline/`（基线 exe 为构建产物，不入库）。

## 2. 验证（实测）

- `capability_check`：35/35/0/0；`capability_commands_check`：`ok commands=34`；`tools_check`：checkers=18
- `build.ps1` 0 error / 0 warning（47 源）；`smoke.ps1` **632/632 PASS**
- `gate.ps1 -SkipBuild`：**`gate=ok tests=632 ms=75186`**（阶段 smoke/tools/help 全过）
- 文档计数 01–155

## 3. 限制（如实）

- 基线目录当前为空（不提交 exe），`-WithDiff` 实际仍可能回退到 `code_cli_p*.exe`；跨轮基线归档需人工复制（可后续用 `gate.ps1 -ArchiveBaseline` 自动化）。
- note 瘦身后 `capability.json` 的其余历史信息只能从文档追溯（已记入 131 附录要求）。
- 本轮无 src/smoke 语义变更，未跑 diff 门禁；`gate_last.txt` 已生成且被 gitignore。

## 4. P159 建议

1. **`-ArchiveBaseline`**：gate 成功后把当前 `code_cli.exe` 复制为 `baseline/code_cli_<tag>.exe`。
2. **回归矩阵复核**：全量跑 `diff.ps1 -Old <上一轮归档>`，确认 P148–P157 累积变更的预期差异清单。
3. 递归 submodule、SHA-1 全链路、交互式 rebase 等未实现能力。

## 5. 验证现状

- checkers=18、capability 35（35/0/0，vcs_commands=34）、build 47 源 0/0、smoke **632/632**、`gate=ok tests=632`、docs 01–155
- tag `code-package-p158`
