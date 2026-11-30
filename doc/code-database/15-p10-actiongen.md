# 15 P10：动作表自举 B3（CcodeActionGen）

> 前置：P9 修复环（`14-p9-repair-loop.md`）。本轮完成 **自举 B3**：动作表由规格生成，而不是手写。
> 验证：编译 0 warning；`smoke.ps1` **127/127 PASS**（新增 15 项 actiongen 断言）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeActionGen` | 读 `actions.kdb`（`action <word> BITn "<help>"`）→ 生成 `.h/.i/check.cpp` → 编译校验 | `src/code/code_actiongen.{h,cpp}` |
| 生成物 | `code_action_gen.h`（enum + BITn）、`code_action_gen.i`（Action 行 + 锚点 + COUNT）、`code_action_check.cpp`（COUNT/首尾校验） | 输出目录 |
| 校验 | 词/位唯一、BIT 0–63、help 非空；重复词/位即拒绝（不生成） | 同上 |
| 动作 | `actiongen=BIT15`：`code actiongen <actions.kdb> <out_dir>` | `code_action.h/.i` |

## 2. 规格与实测

```
action create_h BIT0 "create_h <src_path> [pack]"
action lang BIT4 "lang [knowledge.kdb]"
...
action repair BIT14 "repair <source_file> <knowledge.kdb> <cpp|py> [out_file]"
```

```powershell
code_cli.exe actiongen actions.kdb %TEMP%\actiongen_out
actiongen_generated=...\code_action_gen.h
actiongen_generated=...\code_action_gen.i
actiongen_generated=...\code_action_check.cpp
actiongen_compiled=ok
actiongen_actions=15 generated=3 out_dir=...\actiongen_out
```

生成的头/表（节选）：

```cpp
enum class CodeActionGen
{
	none = 0,
	create_h = BIT0,
	...
	repair = BIT14,
};
```

```cpp
Action code_action_gen[] = {
	{ 0, (ACTION_T)CodeActionGen::lang, EatcionRelation::equal, nullptr, (char *)"lang", (char *)CODE_ACTION_GEN_LANG_HELP },
	...
	{ 0,0,EatcionRelation::none,nullptr,nullptr,nullptr },
};
#define CODE_ACTION_GEN_COUNT (sizeof(code_action_gen) / sizeof(Action))
```

## 3. 本轮修复的真实缺陷

- **UTF-8 BOM 导致首行被跳过**：Windows `Set-Content -Encoding utf8` 写 BOM，旧解析器把首行词条丢掉
  （导致"重复位"测试只解析 1 条）。已在 `code_knowledge/code_selfgen/code_actiongen` 三个加载器统一跳过 `EF BB BF`。
- **目录存在判断**：`ifstream` 判断目录不可靠 → 改用 `stat`；且 gen_all 先 validate 再建目录，
  重复规格不会留下半成品目录。

## 4. 测试（127 项中 actiongen 相关 15 项）

- 15 动作 → 生成 3 文件、编译通过、`actiongen_actions=15`
- 生成头含 `lang = BIT4`/`repair = BIT14`；表含 `(char *)"repair"` 与 COUNT 宏
- 重复位 → `duplicate bit`，退出 1（不生成文件）
- 重复词 → `duplicate action word`，退出 1
- 空规格/缺失文件 → 退出 1

## 5. 限制 / 下一步（P11）

- 生成物是"独立表"，尚未替换 `src/code/code_action.i`；替换需人工 diff + 回归（B4 再做）。
- 生成器只支持 `BITn` 动作（推荐），不解析 `ActionInfo`/关系列扩展。
- P11：**离线知识同步**（无 MySQL 环境也能跑）：
  - `tools/kdb_sql_sync.py`：`.kdb` ↔ `code_v2.sql` 的 `language/token/operator` INSERT 双向转换与校验；
  - roundtrip 测试（kdb→sql→kdb 等价）；文档 `16-p11-kdb-sql-sync.md`。
