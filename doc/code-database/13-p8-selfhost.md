# 13 P8：自举 B1——从词表生成 iwant 风格类

> 前置：P7 trace（`12-p7-debug-trace.md`）。本轮完成方案中的 **自举 B1**：
> 数据库/词表 → 生成 `Ccode_<word>` 类（iwant 风格）→ 逐个编译验证。
> 验证：编译 0 warning；`smoke.ps1` **103/103 PASS**（新增 13 项 selfhost 断言）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeSelfGen` | 读词表（`word <name>` 行）→ 生成 `code_<name>.h/.cpp` → 调 `CcodeProc` 编译 | `src/code/code_selfgen.{h,cpp}` |
| 动作 | `selfhost=BIT13`：`code selfhost <words.kdb> <out_dir>` | `code_action.h/.i` |
| 生成风格 | iwant 标准：include guard、`namespace n_code_<word>`、`class Ccode_<word> : public Object`、`my_init` 设 name/alias、TEST main | 同上 |
| 编译 | `CODE_CC`（默认 `zig c++`）+ `CODE_INC`（include 路径）；逐个 `-c`，失败保留日志 | 同上 |

## 2. 词表格式与实测

```
# word list for code self-host B1
word class
word function
word namespace
word statement
word expression
word token
word parser
word template
word package
word module
```

```powershell
code_cli.exe selfhost selfhost_words.kdb %TEMP%\selfhost_out
selfhost_generated=...\code_class.h/...\code_class.cpp
...
selfhost_compiled=class
...
selfhost_words=10 generated=10 compiled=10 out_dir=...\selfhost_out
```

生成物示例（`code_class.h` 节选）：

```cpp
#ifndef CODE_CLASS_H
#define CODE_CLASS_H

#include "object/object.h"

namespace n_code_class {
	class Ccode_class : public Object
	{
	public:
		Ccode_class();
		~Ccode_class();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_class); }
	};
}
using namespace n_code_class;
#endif
```

## 3. 自举的意义（对应 handoff 方案 B1）

- `src/code` 里原本手写的 66 个 `code_*` 词条类，可以由**同一份词表**生成；
- 本轮的 10 个类全部通过 `zig c++ -c` 编译，证明"生成物可编译"；
- 下一阶段（B2/B3）：把动作表/动作枚举也由词表/规则生成，逐步替换手写代码；
- 全链路仍保持：词表 → 生成 → 编译 → （后续）注册 → 运行。

## 4. 测试（103 项中 selfhost 相关 13 项）

- 10 词 → `selfhost_words=10 generated=10 compiled=10`
- 生成 `.h/.cpp` 存在；header guard、namespace、`class ... : public Object`、`my_init` name/alias 断言
- 空词表 → `word list is empty`，退出 1
- 缺失词表 → `can not open the word list`，退出 1

## 5. 限制 / 下一步（P9）

- 生成类目前是"空壳"（无字段/行为），与仓库 66 个词条类现状一致；B2 再补字段/注册。
- 未写入 `src/code` 真实目录（避免自动覆盖仓库代码）；如需合入，走人工 diff。
- P9：**修复环**：
  - `CcodeRepair`（`repair=BIT14`）：verify 失败 → 诊断 → 换生成策略（style A/B）→ 重试 ≤2 轮，记录 attempts；
  - 测试钩子 `CODE_REPAIR_FORCE_FAIL_FIRST=1` 让第 1 轮必失败、第 2 轮通过，验证重试逻辑；
  - smoke 扩到 ~115 项；文档 `14-p9-repair-loop.md`。
