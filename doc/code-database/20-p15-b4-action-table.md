# 20 P15：B4 可行性——生成动作表替换手写表

> 前置：P14 扫描（`19-p14-scan.md`）。本轮完成 **自举 B4 可行性验证**：
> 用 `CcodeActionGen` 生成动作表，编译进真实 Ccode，与手写表比对并运行验证；默认构建行为不变。
> 验证：默认构建 0 warning；生成表变体构建通过；`smoke.ps1` **163/163 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| compat 生成 | `code actiongen <spec> <dir> compat` → `code_action_gen_compat.i`：`static_assert` 位值 + HELP 宏 + `Action code_action[]` + COUNT | `src/code/code_actiongen.{h,cpp}` |
| 条件包含 | `#if CODE_ACTION_USE_GEN` 用生成表，否则用手写 `code_action.i` | `src/code/code.cpp` |
| 生成表构建 | `build_gen.ps1`：生成 → 定义宏 → 编译 `code_cli_gen.exe` | `ai/code-package/validation/build_gen.ps1` |
| 差异检查 | `action_diff.py`：spec（16 命令）× enum 位值 × 表行 三方比对 | `ai/code-package/tools/action_diff.py` |

## 2. 兼容性设计

- `code_action.h` 仍是枚举唯一来源；生成的 compat 表**不重复定义枚举**，只用 `static_assert` 校验：
  `static_assert((int)(ACTION_T)CodeAtcion::lang == (int)BIT4, "...")` → 位值不一致直接编译失败。
- 默认构建（`CODE_ACTION_USE_GEN` 未定义）走原 `code_action.i`，**零行为变化**；
  现有 16 条命令行 + 锚点与生成表完全一致。
- `set_package` 是内部动作位（不是命令行词），不在表中；spec 只收录 16 条命令行。

## 3. 实测

```powershell
# 1) 生成 compat 表
code_cli.exe actiongen actions.kdb gen_table compat
actiongen_compat=...\gen_table\code_action_gen_compat.i actions=16

# 2) 用生成表编译真实 Ccode
powershell -File build_gen.ps1
[build_gen] ok: ...\code_cli_gen.exe

# 3) 生成表版本运行
code_cli_gen.exe lang knowledge\cpp.kdb      → knowledge lang=cpp ... keywords=14
code_cli_gen.exe parse samples\sample.cpp ... → ast_nodes=32 errors=0

# 4) 差异报告
python action_diff.py
action_diff=ok actions=16 enum_bits=16 table_words=16
```

## 4. 测试（163 项中 B4 相关 5 项）

- `build_gen.ps1` 构建成功、`code_cli_gen.exe` 存在
- 生成表版本 `lang`/`parse` 行为正确
- `action_diff.py` 退出 0（16/16/16）

## 5. 限制 / 下一步（P16）

- 生成表尚未设为默认（默认仍手写表）；切换需一次完整回归 + 人工 diff 审阅（B4 正式收尾）。
- compat 生成不包含 `ActionInfo`/关系列扩展；只支持纯 BITn 动作。
- P16：**kdb JSON 存储**：`store` 增加 JSON 导入/导出（`export json` / 从 JSON 载入），
  与 `.kdb`、SQL 三格式互通；测试往返一致。
