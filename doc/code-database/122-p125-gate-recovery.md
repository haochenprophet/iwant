# 122 P125：并发框架迁移下的验证门禁恢复（harness stub REGISTER_OBJECT_CLASS no-op 兼容）

> **轮次**：P125 = P124（[121-p124-deflate.md](121-p124-deflate.md)）之后的**守门轮**。P124 冻结的
> `code` 包门禁是 **38 源 `build.ps1` + 584 条 `smoke.ps1`**；并发工作流在 P124 之后连续落地
> `9910038c`（Ckeyword executors / interpret / C++/Python runtime）、`ca8fe4d5`（P124 deflate 收口 +
> interpret/runtime 迁入 keywords）、`bc38bb1c`（Ckeyword_sql / 逐类 execute / 545 个 keyword 文件），
> 工作区又叠加 `Round 004/005` 的类注册改造——其中 [src/code/code.cpp:8](../../src/code/code.cpp) 新增
> `REGISTER_OBJECT_CLASS(Ccode)`，而验证桩
> [stub/object/object.h](../../ai/code-package/validation/stub/object/object.h) 没有这个宏，
> `build.ps1` 随即编译失败（`unknown type name`）。
> **任务**：只做门禁恢复——在**验证桩**里补一个 no-op 宏，让冻结的 38 源 harness 继续编译，
> 不修改 `src/` 产品代码、不影响真实框架注册语义（真实宏在
> [src/object/object_def.h:25-27](../../src/object/object_def.h)）。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json)
> 只在 `vcs-object-store` 的 note 末尾追加 `; P125 harness REGISTER_OBJECT_CLASS compat`（条目数 35 不变）。
> `src/`、[build.ps1](../../ai/code-package/validation/build.ps1) /
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) /
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由并发工作流与 Lead 持有，本文只读引用、不越界；
> **不执行任何 git 写操作**。
> **证据（文档轮只读实测，2026-12-01 07:18–07:26）**：`git log --oneline -3` → `bc38bb1c` / `ca8fe4d5` /
> `9910038c`；`git status --porcelain -uall` 文档轮观测 **102 → 110** 条（19 修改 + 83→91 未跟踪）；
> 三态隔离编译（`%TEMP%`）复核"无宏失败 → 有宏警告 → 有 unused 属性 0/0"；
> [build.log](../../ai/code-package/validation/build.log) 与 `code_cli.exe` 时间戳；
> `smoke.ps1` 独立复跑 **pass=584 fail=0**。
> **输出契约**：P0–P124 冻结的全部 `code` 包行为、**584 条断言**、**38 源**列表、**24 个** `vcs_*` 文件
> （15,027 行）、30 个业务子命令 + `vcs help` 66 行、capability **35 条** **全部不变**；
> 本轮**不新增**命令、断言、源文件，不改 `src/` 与任何门禁脚本。

---

## 0. 结论摘要

1. **一句话根因**：并发工作流给 `src/code/code.cpp` 加了文件级 `REGISTER_OBJECT_CLASS(Ccode)`
   （[code.cpp:8](../../src/code/code.cpp)），而验证桩
   [stub/object/object.h](../../ai/code-package/validation/stub/object/object.h) 的假 `Object`
   既没有这个宏、也没有真实框架的注册表 → clang 把该行当未知类型声明解析，
   `src\code\code.cpp:8:1: error: unknown type name 'REGISTER_OBJECT_CLASS'`（本机隔离复现，§3.1）。
2. **最小修复**：stub 里加 `#ifndef` 守卫的 no-op 宏
   `#define REGISTER_OBJECT_CLASS(cls) static int cls##_stub_registered_ __attribute__((unused)) = 0;`
   （[stub:5-8](../../ai/code-package/validation/stub/object/object.h)）。宏只展开为每个 TU 一个
   **未引用**的 `static int` 变量；不调用 `Object::register_class`、不 `new`、不改全局状态。
   **产品代码 0 改动**。
3. **为什么不能直接搬真实宏**：stub 的 `Object`（[stub:55-95](../../ai/code-package/validation/stub/object/object.h)）
   **没有** `register_class` 静态成员，真实宏（[object_def.h:25-27](../../src/object/object_def.h)）
   引用 `Object::register_class` 会直接编不过；harness 只需要"能编译"，不需要注册表语义（§2.3）。
4. **只补宏还差一步**：该 `static` 变量未引用，`-Wall` 下每个使用宏的 TU 报一条
   `-Wunused-variable`（HEAD 版 stub 实测 1 条）；`__attribute__((unused))` 把它压到 **0 warning**。
   三态对照见表 §3.1。
5. **`build.ps1` 0 error / 0 warning**：`[build] ok: ...\code_cli.exe`
   （[build.log](../../ai/code-package/validation/build.log) 仅 1 行，2026-12-01 07:18:51），
   `code_cli.exe` **1,809,920 B**（07:18:50）；harness 冒烟命令 `lang` 退出 0（§3.2）。
6. **`smoke.ps1` pass=584 fail=0**：584 = 脚本中行首 `Check` 调用条数（汇总行
   [smoke.ps1:1693](../../ai/code-package/validation/smoke.ps1)），与 P124 冻结数**逐条一致**——
   没有新增/删改断言；其中 **vcs 断言 85 条全绿**。文档轮独立复跑一致（§3.3）。
7. **并发未提交改动未影响冻结行为**：38 源中与未提交改动相交的只有 `code.cpp` 的 2 行注册；
   `src/keywords`（545 文件）、`src/object`、`src/action` 等不在 harness 源列表里（§3.5 影响矩阵）。
8. **capability 35/35/0/0**：只追加 note 文本；`json.load` 与 `capability_check.py` 均通过（§3.4）。
9. **未做/不在本轮**：不改产品代码；不把 `src/keywords` 新包纳入 harness；不重跑 `build_gen.ps1`
   与 tools 全量（并发收口后 P126 补，§4/§5）。
10. **结论**：P124 冻结门禁已恢复，且恢复手段没有让验证变宽——**584 条断言原样通过**，
    不是"改指标换绿"。

---

## 1. 背景

### 1.1 并发工作流：三个提交 + 一个仍在变的工作区

P124 结束时的门禁基线（[121-p124-deflate.md](121-p124-deflate.md) §0/§1.1）：38 源、smoke **584**、
capability **35**、`vcs help` **66 行**、30 个业务子命令、24 个 `vcs_*` 文件（P123 末 14,180 行，
P124 deflate 落盘后本机实测 **15,027 行**）。随后并发工作流在 `code` 包之外连续落地三个提交：

| 提交 | 主题（`git log --oneline -3`） | 规模（`git show --stat`） |
| --- | --- | --- |
| `9910038c` | Add Ckeyword executors, interpret package, C++/Python runtime | 305 文件，+4,897/−548 |
| `ca8fe4d5` | Add RFC1951 inflate and VSPK v3 deflate records | 31 文件，+1,978/−130 |
| `bc38bb1c` | Add Ckeyword_sql, per-class execute, move interpreter into keywords | 557 文件，+3,446/−622 |

三个提交去重后触及 **584 个路径**（`git diff --name-only 9910038c^ HEAD`）；`src/interpret` +
`src/runtime` 以 100% rename 迁入 `src/keywords`（现 **545 个文件**），当前 HEAD 已没有
`src/interpret/`、`src/runtime/` 目录。工作区同时还有 `Round 004/005` 的类注册改造**未提交**：

- **Lead 轮次快照**：**581 个未提交路径**（并发轮次叠加时的口径，含新包、生成物与文档）。
- **文档轮实测**（07:19–07:26）：`git status --porcelain -uall` = **102 → 110 条**
  （19 修改 + 83→91 未跟踪）；默认目录折叠口径 33 条。数字在文档轮内还在增长——并发工作流仍在落盘。
- 未跟踪面里有**重资产**：`doc/codeOfAssembly/booktool/`（`.exe/.bin/.img/.pdf/.doc`）、
  `doc/intel/*.pdf`、`ai/object-factory/*.pdb` 等，提交前必须逐路径审查、禁止 `git add -A`（AGENTS §7）。

> 精确条数不是门禁判据；它只说明**并发面很大，本轮不能假设工作区静止**。
> P125 的判定标准是：在并发改动存在的前提下，P124 冻结的 584 条断言是否仍然全绿。

### 1.2 失败现场：`code.cpp` 多了一行注册，验证桩没有这个宏

- `src/code/code.cpp` 在工作区新增（未提交，`git diff -- src/code/code.cpp` 仅 +2 行：空行 + 注册行）：

  ```cpp
  REGISTER_OBJECT_CLASS(Ccode)//Round 005: constructible by name
  ```

  位于动作表 include 之后、`template/temp_def.h` 之前（[code.cpp:8](../../src/code/code.cpp)）；
  `code.cpp` 其余内容未改（当前 978 行）。
- 产品真实框架的宏定义在 [src/object/object_def.h:25-27](../../src/object/object_def.h)：

  ```cpp
  #define REGISTER_OBJECT_CLASS(cls) \
      static Object *cls##_class_create(void) { return new cls(); } \
      static int cls##_class_registered = Object::register_class(#cls, cls##_class_create);
  ```

  它要求 `Object::register_class` 存在，并在静态初始化期登记 `#cls`（`Round 004` 的 opt-in 注册，
  `object_def.h:24` 注释）。
- `ai/code-package/validation/stub/object/object.h` 是 harness 的**最小假 `Object`**（文件头注释：
  "仅用于编译/行为验证的最小 Object 桩，不是产品代码"）：它按需复制字段/虚函数，**没有**
  `register_class`，修复前也**没有** `REGISTER_OBJECT_CLASS`。
- 于是 harness 编译 `code.cpp` 时：`REGISTER_OBJECT_CLASS(Ccode)` 既不是已定义宏，也不是可识别声明
  → 失败。文档轮用 `9910038c` 版 stub 在 `%TEMP%` 隔离复现（§3.1）：

  ```text
  src\code\code.cpp:8:1: error: unknown type name 'REGISTER_OBJECT_CLASS'
  src\code\code.cpp:8:29: error: expected ';' after top level declarator
  ```

- **时间线**（由 git 历史 + 工作区 diff 还原）：`9910038c` 的 stub 还没有该宏（上表复现所用版本）→
  `bc38bb1c` 的提交里 stub 已带**无 unused 属性**的 no-op 宏（编译通过但 1 条警告）→
  本轮工作区在宏体上补 `__attribute__((unused))`（0 error / 0 warning）。
  两段状态对应两种失败：**无宏 = 编译错误**；**有宏无属性 = `-Wunused-variable` 警告**。

### 1.3 为什么产品构建不会碎、只有 harness 碎

| 维度 | 产品构建（真实框架） | 验证 harness（38 源） |
| --- | --- | --- |
| `Object` 来源 | `src/object/object.h` + `object.cpp` 真实实现 | `stub/object/object.h` 假 `Object` |
| 注册宏 | [object_def.h:25-27] 真实宏，`Object::register_class` 可用 | 修复前**无宏**；修复后 no-op |
| include 顺序 | 正常包含链 | [build.ps1:56-64] 先 `-I stub`，再 `-I src` / `src/file` / `src/code` |
| `code.cpp` 结果 | `Round 005` 注册可用 | 修复前 unknown type name；修复后 0/0 |

关键点：harness 的 `-I stub` 排在 `-I src` **之前**
（[build.ps1:59-62](../../ai/code-package/validation/build.ps1)），所以 `#include "object/object.h"`
解析到桩；`src/object/object.cpp`（含注册表实现）根本不在 38 源列表里
（[build.ps1:14-52](../../ai/code-package/validation/build.ps1)）。
**这不是产品缺陷，是验证桩与产品框架的接口漂移**：产品新增了一个框架级宏，桩没跟上。

### 1.4 为什么这轮必须先守门

- P0–P124 的冻结语义是"**源列表 + 断言数都不变**"；`build.ps1` 是这一切的前置条件——
  编译不过，584 条断言一条都跑不了。
- 并发工作流改的是 `code` 包**外面**的新包（`src/keywords` 等），但它的工作区把
  `code.cpp`/`object_def.h` 一并带进了注册改造；`code` 包是 P106–P124 的承载者，必须保持可验证。
- 恢复手段必须**只动验证侧**：任何改产品代码/门禁脚本的方案都会把"验证"和"被封装的实现"耦合，
  下一轮并发再改就再碎一次（§2.3 方案对照）。

---

## 2. 修复

### 2.1 约束（写死，避免越界）

1. **只改验证桩**：`src/code/code.cpp` 的注册行属于并发工作流写域（未提交），本轮不碰。
2. **不改真实宏**：[src/object/object_def.h](../../src/object/object_def.h) 是产品框架，
   harness 不包含它；改它等于改产品语义。
3. **不动门禁脚本**：`build.ps1` / `build_gen.ps1` / `smoke.ps1` 一字未改
   （`git status` 可证），保证 584 条断言仍是 P124 原版。
4. **不 git**：不提交、不推送，修复与本文档以工作区状态交给 Lead 收口。

### 2.2 落盘改动（最终状态）

[ai/code-package/validation/stub/object/object.h:5-8](../../ai/code-package/validation/stub/object/object.h)：

```cpp
// harness-only no-op: real framework registers classes in src/object/object_def.h
#ifndef REGISTER_OBJECT_CLASS
#define REGISTER_OBJECT_CLASS(cls) static int cls##_stub_registered_ __attribute__((unused)) = 0;
#endif
```

- 语义改动仅 **4 行**（含注释）；stub 总行数保持 **101**。
- 工作区 diff 里还有 stub **首行注释的编码回写**（见 §4 风险 6），不属于修复语义。
- 落盘顺序：`bc38bb1c` 已提交 `#ifndef` + 无属性版本；本轮工作区在宏体上补
  `__attribute__((unused))`，形成最终 **0 warning** 版本。

### 2.3 方案取舍

| 方案 | 结果 | 结论 |
| --- | --- | --- |
| 把真实宏搬进桩 | 编译期找不到 `Object::register_class`（桩无该成员）→ 还要伪造整个注册表 | 过度，且把桩做成半个产品 |
| 在 `code.cpp` 加 `#if HARNESS` 跳过注册 | 改产品代码 + 与并发写域冲突 | 违反约束 |
| 在 `build.ps1` 加 `-D` 忽略宏 | 改门禁脚本，584 断言面被动变化 | 不必要 |
| **stub 定义 no-op 宏（本轮）** | 宏展开为每 TU 一个未引用 `static int`；0 行为、0 链接副作用 | **最小、可逆、只动桩** |

为什么展开式选 `static int cls##_stub_registered_ = 0;`：

- 宏参数 `cls` 是类型名（`Ccode`），`##` 拼接成合法标识符，避免注册处生成同名符号；
- `static`（命名空间作用域）→ 内部链接，每个 TU 各自一份，**无 ODR/重复符号问题**；
- 只做常量 0 静态初始化，不引用、不产生运行期工作，优化后无代码；
- `__attribute__((unused))` 让 GCC/Clang 不报 `-Wunused-variable`
  （否则 `-Wall` 下每个使用该宏的 TU 各报 1 条；HEAD 版实测 1 条，§3.1）；
- `#ifndef` 守卫保证：若将来某个编译单元先包含真实 [object_def.h](../../src/object/object_def.h)，
  真实宏不会被覆盖（当前 38 源不会走到这条路径）。

### 2.4 这个修复明确"不验证"什么

- **不验证注册表**：`Object::create_by_name("Ccode")` 在 harness 里不可用（桩无 `register_class`/工厂）；
  类注册语义只在真实框架构建中成立。
- **不验证并发工作流新包**：`src/keywords`（545 文件，含 interpret/runtime 迁移）、C++/Python runtime
  均不在 38 源里；harness 绿不代表它们可编译/行为正确（它们有 `ai/interpret/validation/` 自己的门禁）。
- **不验证 `code.cpp` 注册行本身**：它属于并发写域，本轮只保证"harness 能编译"，不保证
  `Round 005` 注册在真实框架里已完整接线（真实构建才测得到）。

---

## 3. 验证

### 3.1 三态隔离编译（`%TEMP%`，flags 与 `build.ps1` 一致）

用 `python -m ziglang c++`（`build.ps1` 同一工具链）对同一份 `src/code/code.cpp` 分别配三种 stub 头
（`-I` 指向对应桩目录，其余 flags 与 [build.ps1:56-64](../../ai/code-package/validation/build.ps1) 相同）：

| stub 状态 | 来源 | exit | errors | warnings | 关键诊断 |
| --- | --- | --- | --- | --- | --- |
| 修复前（无宏） | `9910038c:stub/object/object.h` | **1** | **2** | 0 | `unknown type name 'REGISTER_OBJECT_CLASS'` + `expected ';' after top level declarator` |
| 宏已补、无 unused 属性 | `HEAD`（`bc38bb1c`） | 0 | 0 | **1** | `unused variable 'Ccode_stub_registered_' [-Wunused-variable]` |
| **本轮工作区**（宏 + unused） | 工作区 | **0** | **0** | **0** | — |

复现命令（节选，完整见 §6）：

```powershell
$env:PYTHONPATH = 'E:\github\iwant\ai\file-class\tools\deps'
python -m ziglang c++ -std=c++11 -c -O1 -Wall -Wextra -Wno-unused-parameter `
  -DWINDOWS_OS=1 -DLINUX_OS=0 -DFILE_TEST=0 -DCODE_TEST=0 `
  -DCODE_KNOWLEDGE_TEST=0 -DCODE_LEXER_TEST=0 -DCODE_PARSER_TEST=0 `
  -I <stub-variant> -I src -I src/file -I src/code -o $env:TEMP\x.o src\code\code.cpp
```

> 38 源里只有 `code.cpp` 使用 `REGISTER_OBJECT_CLASS`（`src/object/object.cpp`、`src/action/action.cpp`
> 等注册者不在 harness 源列表），所以 0 warning 只需覆盖这一处。

### 3.2 `build.ps1`：0 error / 0 warning

| 证据 | 值 |
| --- | --- |
| 命令 | `powershell -File ai/code-package/validation/build.ps1` |
| 输出 | `[build] ok: E:\github\iwant\ai\code-package\validation\code_cli.exe`（[build.log](../../ai/code-package/validation/build.log) 仅 1 行） |
| 时间戳 | `build.log` 2026-12-01 **07:18:51**；`code_cli.exe` **07:18:50** |
| 产物 | `code_cli.exe` **1,809,920 B**；`code_cli.pdb` 6,516,736 B |
| 编译 flags | `-std=c++11 -O1 -Wall -Wextra -Wno-unused-parameter`（[build.ps1:56](../../ai/code-package/validation/build.ps1)）→ 0 warning 门禁成立 |
| harness 冒烟 | `code_cli.exe lang knowledge/cpp.kdb` → `knowledge lang=cpp version=cpp17 keywords=21 operators=14`，exit 0 |

> `build.ps1` 只在失败时输出 `[build] FAILED`（[build.ps1:67-68](../../ai/code-package/validation/build.ps1)）；
> 本次日志只有单行 ok、无 warning/error 行 = **0 error / 0 warning**。

### 3.3 `smoke.ps1`：pass=584 fail=0（vcs 全绿）

文档轮**独立复跑**（不改脚本、沿用 07:18:50 的 `code_cli.exe`；本会话 pwsh 受执行策略限制，
命令加 `-ExecutionPolicy Bypass`，脚本内容未动）：

| 项 | 值 |
| --- | --- |
| 命令 | `powershell -NoProfile -ExecutionPolicy Bypass -File ai/code-package/validation/smoke.ps1` |
| 日志 | `%TEMP%\p125_smoke.log`（31,950 B，2026-12-01 **07:25:53**，正文 586 行） |
| 汇总 | `code-cli: pass=584 fail=0`，**exit 0** |
| PASS / FAIL 行 | **584 / 0** |
| vcs 断言 | `PASS  vcs ...` **85 条全绿** |
| 断言计数 | `smoke.ps1` 行首 `Check` 调用 **584** 条（`function Check` 之外）；与 P124 冻结数**逐条一致**，未增删 |

> 584 这个数字**不是手写对齐**：`smoke.ps1` 的 584 个 `Check` 调用全部执行且全部 PASS，
> 汇总行（[smoke.ps1:1693](../../ai/code-package/validation/smoke.ps1)）由 `$script:pass`
> 累加得到，`fail>0` 才 exit 1（[smoke.ps1:1694-1695](../../ai/code-package/validation/smoke.ps1)）。

### 3.4 capability：35/35/0/0

| 检查 | 结果 |
| --- | --- |
| `python -c "import json; json.load(...)"` | `json=ok`（UTF-8 可解析） |
| `python ai/code-package/tools/capability_check.py` | `capability=ok total=35 supported=35 partial=0 planned=0`，exit 0 |
| note 追加 | `vcs-object-store` note 末尾 `; P125 harness REGISTER_OBJECT_CLASS compat`；条目数 **35 不变** |

### 3.5 并发改动 × harness 冻结面：影响矩阵

| 未提交/并发改动 | 是否落在 harness 可见面 | 说明 |
| --- | --- | --- |
| `src/code/code.cpp`（+2 行：空行 + `REGISTER_OBJECT_CLASS(Ccode)`） | **是**（38 源之一） | 宏展开为 no-op，无行为；`code.cpp` 其余未改 |
| `src/object/object.h` / `object.cpp` / `object_def.h`（Round 004/005） | 否 | 桩头遮蔽 `object.h`；`object.cpp` 不在源列表；`object_def.h` 未被 harness 包含 |
| `src/action/action.cpp`、`class.cpp`、`main.cpp`、`my_sql.cpp`、`stock_db.cpp`、`cmos.cpp`、`relation.cpp/h` | 否 | 不在 38 源 |
| `src/keywords/`（545 文件，含 interpret/runtime 迁移） | 否 | 不在 38 源；有 `ai/interpret/validation/` 独立门禁 |
| `src/code/code_vcs*`（P124 deflate，已提交 `ca8fe4d5`） | **是** | 已提交版本；vcs 85 条断言全绿 |
| `stub/object/object.h`（本轮修复） | **是** | 只影响 `REGISTER_OBJECT_CLASS` 展开；无运行期代码 |
| `build.ps1` / `build_gen.ps1` / `smoke.ps1` | **是** | 本轮未改（`git status` 可证）；P124 原版断言 |
| `capability.json`（本轮 note） | **是** | 只加 note 文本，不影响 `supported` 计数与 checker 判定 |

结论：**并发未提交改动没有触及 harness 的可执行路径**（唯一相交的 `code.cpp` 只有一行无行为注册），
所以 584 全绿是"原样通过"，不是"改指标换绿"。

### 3.6 门禁对照：P124 冻结值 vs P125 本轮

| 门禁 | P124 冻结基线 | P125 文档轮实测 | 判定 |
| --- | --- | --- | --- |
| `build.ps1` | 0 error / 0 warning | 0 error / 0 warning（`[build] ok`） | 不变 |
| `build_gen.ps1` | `[build_gen] ok` | 未留 pass 记录（产物窗口内刷新，§3.7） | 待 P126 复跑 |
| `smoke.ps1` | **pass=584 fail=0** | **pass=584 fail=0** | 不变 |
| 源列表 | **38** 源（[build.ps1:14-52](../../ai/code-package/validation/build.ps1)） | **38**（未增删） | 不变 |
| 断言数 | **584** | **584**（未增删，逐条 PASS） | 不变 |
| vcs 断言 | 85 条 | 85 条全绿 | 不变 |
| capability | **35**（35 supported / 0 / 0） | **35**（35/0/0，note +1 句） | 不变 |
| `vcs help` / 文档 | 66 行 / 文档 `01`–`121` | 66 行（未改）/ 本文后 `01`–`122`（README 待补） | help 不变；README 待补 |

### 3.7 本轮其它观察（不作为门禁判据，只记录状态）

- `python ai/code-package/tools/test_kdb_sql_sync.py` → exit 0，
  `kdb_sql_roundtrip=ok language=cpp version=cpp17 keywords=21 operators=14`（AGENTS §5 的冻结门禁之一，
  文档轮顺带复跑一次）。
- `build_gen` 产物在本窗口被刷新：`gen_table/code_action_gen_compat.i` 07:15:22、
  `code_cli_gen.exe` 07:16:06 → 生成表变体本轮窗口内跑过；但没有留下对应 pass 日志，
  本轮权威门禁仍只记 `build.ps1` + `smoke.ps1`，`build_gen` 留到并发收口后复跑（§5.2）。
- 文档轮 `git status --porcelain -uall` 由 102 涨到 110 条——并发工作流仍在推进，
  提交前必须重新确认工作区状态（§4 风险 1/8）。

---

## 4. 限制 / 风险（如实）

1. **581 条未提交路径（Lead 快照）+ 文档轮仍在增长（实测 102→110）**：未跟踪面含
   `doc/codeOfAssembly/booktool/*.exe|.bin|.pdf|.doc`、`doc/intel/*.pdf`、`ai/object-factory/*.pdb` 等重资产。
   风险：`git add -A` 会把它们带进提交。对策：按 AGENTS §7 逐路径审查后再暂存。
2. **stub 只是验证桩**：no-op 宏 ≠ 真实注册；`Object::create_by_name("Ccode")` 未被 harness 覆盖；
   桩的 `Object` 没有 `register_class`/工厂。
3. **真实框架新增包未进 build 源列表**：38 源是固定清单，不含 `src/keywords`（545 文件）与迁移后的
   解释器/runtime；`src/interpret`、`src/runtime` 目录已不存在（100% rename 进 `src/keywords`）。
   harness 绿 ≠ 新包可编译/行为正确，新包有 `ai/interpret/validation/` 自己的 `build.ps1` / `smoke.ps1`（48 断言）。
4. **`build_gen` 与 tools 未在本轮收口**：本轮只到 `build.ps1` + `smoke.ps1`；`build_gen.ps1` 产物窗口内刷新
   但无记录，tools（`capability_check`/`doc_links_check`/`format_consistency`/`help_text_check`/`tools_check` 等）
   未全跑。下一轮与并发对齐后必须重跑（§5.3 清单）。
5. **`__attribute__((unused))` 非标准 C++**：GCC/Clang 扩展；当前工具链是 Zig clang
   （[build.ps1:66](../../ai/code-package/validation/build.ps1)）成立。若将来用 MSVC 构建 harness，
   需要 `#if defined(_MSC_VER)` 分支（或 `(void)cls##_stub_registered_;` 形式）。
6. **stub 首行注释编码被回写损坏**：工作区 diff 显示首行从 UTF-8 中文变成
   **BOM（`EF BB BF`）+ GBK 乱码**（`// 浠呯敤浜庣紪璇?琛屼负楠岃瘉...`）。
   注释不参与编译、功能无影响，但提交前应以 **UTF-8 无 BOM** 还原（本文只读记录，不越界改）。
7. **文档索引未同步**：`doc/code-database/README.md` 页首写"文档 `01`–`121`"，新增本文后应为
   `01`–`122`，且 README 索引表未列本文；写域限制本轮不改 README，由 P126/Lead 收口补。
8. **并发写域仍会动**：文档轮 102→110 说明工作区在变；若并发工作流再次回退 `code.cpp` 注册行
   或 stub，需重跑 `build.ps1` 确认。本文档快照不能替代最终门禁。
9. **不执行 git**：本轮修复与文档仅在工作区，未提交；P126 收口统一提交（一行英文，AGENTS §7）。

---

## 5. P126 建议

### 5.1 主线：git pack 只读翻译层（`.git` SHA-1 pack/idx v2 → SHA-256 导入）

目标：把真实 git 仓库的 `.git/objects/pack/*.pack|*.idx`（**SHA-1 世界**）**只读**翻译成 C++ `code`
包的 **SHA-256** 对象存储（`.code`），让 P106–P124 的 vcs 能力能读真实 git 历史，而**不写回 `.git/`**。

读侧范围：

- **`.idx` v2**：magic `\xfftOc` + version=2；256×`u32` BE fan-out；oid 表（20B SHA-1 升序）；
  CRC32 表；32-bit offset 表 + 大 offset 64-bit 表尾；pack SHA-1 与 idx SHA-1 校验。
- **`.pack`**：`PACK` + BE version + BE 对象数；逐对象 type/size varint
  （1 commit / 2 tree / 3 blob / 4 tag / 6 OFS_DELTA / 7 REF_DELTA）；zlib 流——
  **直接复用 P124 全路径 inflate**（stored/fixed/dynamic，[121](121-p124-deflate.md) §4）；
  delta：OFS_DELTA 负偏移 varint 基址、REF_DELTA 20B 基对象 oid、copy/insert 指令重建；
  **CRC32 校验**（P124 容器没有，本轮新增）。
- **翻译**：重建后的对象字节按 git 信封（`blob <len>\0` 等）算 **SHA-256**（与 P106 `hash-object`
  同一规则）→ 导入 `.code` loose 对象或 P124 VSPK v3 pack；`tree`/`commit` payload 保持 git 原始字节，
  导入后可被 P108–P124 的 status/diff/log/tree/commit **只读**消费。
- **只读承诺**：永不写 `.git/`；导入只写 `.code/`；`--dry-run` 只报告不落盘。

验证对拍：

- `git verify-pack -v`（对象数/类型/解压 size/OFS-DELTA 链）对拍导入统计。
- `git cat-file -p <sha1>` 与导入后 `vcs cat-file -p <sha256>` **逐字节一致**。
- `git rev-list --objects --all` 与可导入对象集合对拍；sha1→sha256 映射只读导出（json）供审计。
- 错误面：截断 pack、坏 CRC32、delta 基缺失、REF_DELTA 环、checksum 不符 → **写文件前失败、exit 1**。

实施步骤（建议顺序，具体命名以 P126 设计冻结为准）：

1. **只读索引先行**：先解析 `.idx` v2（fan-out / oid 表 / CRC32 / offset / checksums），不碰 pack 数据；
   `--dry-run` 报 `objects=N`、offset 范围与 checksum 是否自洽。
2. **单对象 inflate**：按 offset 读 type/size + zlib 流，复用 P124 inflate，先只支持
   commit/tree/blob/tag（type 1–4）；用 `git cat-file` 对拍 payload 字节。
3. **delta 链**：OFS_DELTA/REF_DELTA 递归求基对象（带深度上限与环检测），实现 copy/insert 指令；
   先只读不缓存，再按需加内存 LRU。
4. **SHA-256 导入**：信封（`<type> <len>\0`）→ SHA-256 → 写 `.code`（loose 或 VSPK v3 pack）；
   `git rev-list --objects --all` 与导入对象集合对拍；最后接 P108–P124 只读链路做端到端
   （log / tree / status / cat-file）。

落地位置：建议新增 `src/code/code_git_pack.cpp/h`（不在 38 源里，先由独立验证 harness 编译），
`.idx`/`.pack` 解析与 delta 重建独立成函数，vcs 侧只加**只读**入口；是否进 `vcs` 动作表由 P126 设计定。

- 不做（留 P127+）：写 pack / 推回 git、multi-pack-index、bitmap、alternates、gzip/RFC1952 外壳。

### 5.2 门禁增补

1. **`build_gen.ps1` 纳入同一轮必跑门禁**：本轮它只在窗口内刷新过产物、没有 pass 记录；
   P126 起与 `build.ps1` 成对执行并留日志。
2. **源列表漂移检查**：新增 checker（或 `build.ps1` 自检）保证 `src/code/*.cpp` 每个编译单元
   要么在 38 源清单里、要么在显式排除表里；当 `REGISTER_OBJECT_CLASS` 出现在 harness 源里而 stub
   无宏时直接失败（本轮正是这类漂移，靠人眼发现）。
3. **桩属性兼容**：stub 的 `__attribute__((unused))` 加 `#if defined(__GNUC__) || defined(__clang__)`
   分支，MSVC 下用 `(void)0` / 空展开，避免换工具链再碎。
4. **文档索引**：README 的"文档 01–N"与索引表随新增文档同步（本轮受写域限制未改）。

### 5.3 并发改动收口后的全量复验清单

- [ ] `git log --oneline` 确认并发工作流提交完毕；`git status --porcelain -uall` 重新清点（581 快照→实际）
- [ ] `build.ps1` → 0 error / 0 warning
- [ ] `build_gen.ps1` → `[build_gen] ok`
- [ ] `smoke.ps1` → pass=584 fail=0（vcs 85 全绿）
- [ ] `capability_check.py` → 35/35/0/0；`doc_links_check.py` → 含本文链接 broken=0
- [ ] `test_kdb_sql_sync.py` → 7/7；`tools_check.py` → failed=0
- [ ] 编码体检：stub 首行 UTF-8 无 BOM；新增文档 UTF-8（§4 风险 6）
- [ ] 逐路径审查 staging（禁 `git add -A`）；一行英文 commit；按需打 tag
- [ ] file 包冻结门禁不回归（AGENTS §5：60/60、12/12、39/39、demo 18 断言）

---

## 6. 复现命令与证据

### 6.1 命令

```powershell
# 1) 三态隔离编译（等价 build.ps1 flags，stub 目录换成对应历史版本）
$env:PYTHONPATH = 'E:\github\iwant\ai\file-class\tools\deps'
python -m ziglang c++ -std=c++11 -c -O1 -Wall -Wextra -Wno-unused-parameter `
  -DWINDOWS_OS=1 -DLINUX_OS=0 -DFILE_TEST=0 -DCODE_TEST=0 `
  -DCODE_KNOWLEDGE_TEST=0 -DCODE_LEXER_TEST=0 -DCODE_PARSER_TEST=0 `
  -I <stub-variant> -I src -I src/file -I src/code -o $env:TEMP\x.o src\code\code.cpp

# 2) 构建门禁
powershell -File ai/code-package/validation/build.ps1

# 3) 行为门禁（本会话 pwsh 受执行策略限制，加 Bypass；脚本内容未改）
powershell -NoProfile -ExecutionPolicy Bypass -File ai/code-package/validation/smoke.ps1

# 4) capability
python -c "import json; json.load(open('ai/code-package/validation/capability.json', encoding='utf-8')); print('json=ok')"
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/doc_links_check.py
```

### 6.2 证据快照（2026-12-01）

| 项 | 值 | 来源 |
| --- | --- | --- |
| 最近提交 | `bc38bb1c` / `ca8fe4d5` / `9910038c` | `git log --oneline -3` |
| 并发提交去重路径 | **584** | `git diff --name-only 9910038c^ HEAD` |
| 未提交路径 | Lead 快照 **581**；文档轮 `-uall` **102→110**（19 M + 83→91 ??） | `git status --porcelain -uall` |
| 失败诊断 | `code.cpp:8:1: error: unknown type name 'REGISTER_OBJECT_CLASS'` | `%TEMP%` 隔离编译（`9910038c` 版 stub） |
| 修复后单 TU | errors=0 / warnings=0 | `%TEMP%` 隔离编译（工作区 stub） |
| `build.ps1` | 0 error / 0 warning（单行 `[build] ok`） | [build.log](../../ai/code-package/validation/build.log) 07:18:51 |
| `smoke.ps1` | **pass=584 fail=0**，vcs 85 全绿，exit 0 | `%TEMP%\p125_smoke.log` 07:25:53 |
| capability | 35/35/0/0 | `capability_check.py` |
| 编码 | stub 首行 BOM + GBK 乱码（仅注释） | `git diff` + 首字节 `EF BB BF` |

> `%TEMP%` 下的隔离产物（`p125_smoke.log`、`p125_*.log`、`p125_*.o`、stub 变体副本）**不进仓库**。

---

## 7. 版本与执行分工

| 项 | 改动 | 说明 |
| --- | --- | --- |
| `ai/code-package/validation/stub/object/object.h` | +4 行（`#ifndef` 守卫 + no-op 宏 + unused 属性） | 只动验证桩；101 行总数不变 |
| `ai/code-package/validation/stub/object/object.h` 首行 | 编码回写损坏（BOM + 乱码） | 功能无影响；提交前应还原 UTF-8 无 BOM（§4 风险 6） |
| `src/code/code.cpp` | +2 行 `REGISTER_OBJECT_CLASS(Ccode)`（未提交） | 并发工作流写域，本轮只读 |
| `ai/code-package/validation/capability.json` | `vcs-object-store` note 追加 1 句 | 条目数 35 不变 |
| `doc/code-database/122-p125-gate-recovery.md` | 新增（本文） | P125 文档记录 |
| `build.ps1` / `build_gen.ps1` / `smoke.ps1` | **未改** | 584 断言保持 P124 原版 |
| `src/` 产品代码 | **未改** | 真实框架 `object_def.h` 宏不受影响 |
| 验证 | build 0/0；smoke 584/0；capability 35/35/0/0 | 文档轮独立复跑 |
| 提交 | **本轮不 git** | 待并发收口后由 Lead 统一提交（一行英文，AGENTS §7） |
