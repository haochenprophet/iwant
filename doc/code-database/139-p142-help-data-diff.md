# 139 — P142：help 文本数据驱动（cmd_help 抽表）

> 轮次：P142（goal 第 37 轮）｜写域：本文、capability note、README 索引｜状态：冻结于 smoke 617/617
> 说明：并行子智能体负责的 `diff.ps1` 固化脚本本轮未按期落盘，顺延 P143（本文如实记录范围收缩）。

## 1. 背景

P141 后 `code_vcs.cpp` 449 行，其中 `cmd_help` 是约 81 行、每行一个 `printf` 的硬编码输出块；命令帮助文本与命令实现同处命令层，新增/修改命令需要改多处。P142 把它抽成数据表，命令层只保留「遍历数据表逐行打印」的小循环。

## 2. 设计

- 新增 `src/code/code_vcs_help.h/.cpp`（`namespace n_code_vcs`）：一个只读数据表（`const char *const` 行数组）+ `code_vcs_help_lines()` 访问器；内容为原 `printf` 文本逐字节搬移（含缩进、空行、两空格对齐）。
- `Ccode_vcs::cmd_help` 改为：取 `code_vcs_help_lines()`，逐行 `printf("%s", line)`；参数/错误路径不变。
- build/build_gen 源列表 45 → 46（`code_vcs_help.cpp` 位于 work 与 `code_vcs.cpp` 之间）。
- 输出兼容性：`vcs help` 与旧 exe **逐字节相同**（81 行）。

## 3. 行数（实测）

| 文件 | 行数 |
| --- | --- |
| `code_vcs_help.h` + `code_vcs_help.cpp` | 约 8 + 320 |
| `code_vcs.cpp` | 449 → **327**（−122，目标 <380 达成） |
| `code_vcs.h` | 约 450 → 约 455（include + 访问器声明） |

## 4. 验证（实测）

- `build.ps1`：0 error / **0 warning**（46 源）
- `smoke.ps1`：**617/617 PASS**（零漂移，无新增断言）
- `vcs help`：81 行；与 P141 旧 exe 输出逐字节一致（help 差分门禁）
- 并行工作区改动（code.cpp/action/kdb 等）未参与本轮提交

## 5. 限制（如实）

- help 文本仍为英文单语、未接 i18n/数据文件（仍在编译期表内）。
- **`ai/code-package/validation/diff.ps1` 本轮未落盘**：差分脚本固化仍是 P143 的首要项；本轮零漂移结论来自实现轮子智能体的临时差分与 help 逐字节比对，正式 `diff.ps1` 门禁尚未入库。
- 命令帮助与命令实现仍是两份数据（表 + 分派），未做一致性校验脚本。

## 6. P143 建议

1. **diff.ps1 固化**（最高优先）：≥120 命令步 + 状态哈希，`diff=ok steps=N`，git/旧 exe 缺省时 skip。
2. **help 一致性检查**：解析分派表与 help 表，验证每个子命令在 help 中出现且有说明。
3. **index stat 回写**：export-git 后 git 首次 status 行为与 `--no-stat` 选项。
4. submodule/gitlink、SHA-1 全链路、tools 收口。

## 7. 验证现状

- build 46 源 0/0、smoke **617/617**、`vcs help` 81 行、capability 35（35/0/0）
- tag `code-package-p142`（提交信息见 git log）
