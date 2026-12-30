---
name: iwant-file-class
description: 处理 iwant 的 file 包（src/file）或任何"文件操作、CLI 文件命令、五层建包、动作表"任务前加载。给出 Cfile 全 API 与 73 条动作（含 2026-11-28 新增 29 条与 2026-12-30 File Tree `ftree`）、CLI 调用链与退出码、40 条缺陷与已修 12 处、300 条优化编号表、代码风格铁律与参考实现位置。
---

# iwant file-class：`src/file` 的事实卡与行动规程

## 何时用我

- 要读/改 `src/file/`（`Cfile`、`CfileAllot`、`file_action.*`）
- 要给 file 包加命令、加动作、改参数、改返回码
- 要判断某个文件操作该用哪条优化、或某条缺陷是否已修
- 要写新的"文件类"包（照抄五层结构时，`src/file` 是范本也是反面教材）

## 三分钟事实基线

| 事实 | 值 | 位置 |
| --- | --- | --- |
| 包规模 | 19 文件 / 8,425 行 / 9 个类（`Cfile`、`CfileAllot`、`CfileMem`、`CfileMeta`、`CfileText`、`CfileDir`、`CfileHash`、`CfilePath`、`CfileTree`） | `src/file/` |
| `Cfile` 成员 | 17 个公有数据成员、55 个函数声明、52 个逻辑成员函数（另 2 构造 + 1 析构） | `src/file/file.h` |
| 虚函数 | 精确覆盖 6 个：`my_init`/`func`/`create`/`do_action`/`set_action_parameter`/`deal_cmd` | `file.h` vs `object.h:369-428` |
| 动作 | **73 条 + 1 锚点 = 74 行；枚举 74 项**；值是顺序整数（1..73），不是 `BITn` | `file_action.h`、`file_action.i` |
| 新增命令 | 29 条：`write append truncate touch stat type times chmod du head tail wc od grep mkdir rmdir walk tree glob sha256 verify cmp realpath normalize basename dirname ext join temp` | `11-implementation-log.md` |
| 派发 | `do_action` 的 40+ 行 `if` 链；`Object::deal_action` 因表 `action` 列全空而是死代码 | `file.cpp:639-667`、`object.cpp:886-897` |
| CLI 链路 | `main → deal_cmd → get_cmd("silent") → get_action → atoll 回退 → set_action_parameter → do_action` | `file.cpp:790-820` |
| 退出码 | 成功路径恒 0；`main` 只看 `main_return_value`（初值 -1）；结果值/状态码混用 | `file.cpp:817-832` |
| 目录枚举 | `find`/`list` 都转发 `Cpath::list(dir,term,0,1,1)`；不校验缺参 | `file.cpp:315-337`、`path.cpp` |
| 工作角色 | `CfileAllot` **未被 `Cfile` 引用**（孤立 worker） | `file.cpp:1-9` 的 include 列表 |

## 五层铁律（写新代码时逐条对照）

1. **package**：目录名 = 命名空间后缀 = `alias` = `MK_TAG`。
2. **namespace**：`n_<pkg>`，闭合后立即 `using namespace n_<pkg>;`。
3. **class**：包根类 = `C` + 包名；一个包只有一个命令对象（实现 `deal_cmd`）；worker/POD 另起文件、不写动作。
4. **command**：六步 `数量 → cmd → silent → get_action → set_action_parameter → do_action`；缺参 → `action_help + 返回失败`。
5. **action**：值必须 `BITn`（`ACTION_T` 是 64 位掩码）；命令词是用户契约；每动作别名 ≤ 2；表放 `.i`；必须有锚点与 COUNT。
6. **返回码**：`<0` 失败/无事可做、`==0` 成功、`>0` 结果值必须走单独出参（禁止把"校验和/字节数"当状态码返回）。

## 40 条缺陷里最该先查的 10 条

> 2026-11-28 已修 12 处（`f_read` 短读、`f_size` off-by-one、`cat` 区间、`cut` 失败忽略、`swap` 负 size、`checksum` 溢出、`f_append` 状态、`create` 检查、`merge` 注入、`different` 成员指针、`is_exist_func` 越界、`f_find` 二进制），详见 `11-implementation-log.md` §4；第二轮又修 17 项（默认参数、`size_t` -1、32 位 `long`、junction 递归、1 MiB 栈缓冲、头文件自足、原子 merge 等，见 §4.1）。下表保留原始记录。

| 症状 | 位置 | 条目 |
| --- | --- | --- |
| `cat` 带 `start` 时显示到文件尾 | `file.cpp:241` | `O-021` |
| `f_size()` 总比真实小 1 | `file.cpp:107-109` | `O-018` |
| `swap` 在 `size==-1` 时越界读 1 字节 | `file.cpp:614-626` | `O-041` |
| `merge` 用 `system()` → 注入/空格失败 | `file.cpp:538-570` | `O-171`/`O-132` |
| `different` 打印成员指针（API 调用时为空） | `file.cpp:493`（2 参版 507-509） | `F-04` |
| `checksum` 用 `int` 累加会溢出 | `file.cpp:152-165` | `O-141` |
| `f_append` 不检查流状态、失败报成功 | `file.cpp:63-75` | `O-012` |
| 缺参静默成功（`find`/`list`） | `file.cpp:662-664` | `O-246` |
| 未知动作被 `atoll` 前缀解析接受 | `file.cpp:809-811` | `O-242` |
| `add` 实为 `create`（trunc，清空已有文件） | `file_action.i:76`、`file.cpp:645` | `F-28` |

## 300 条优化怎么用

- 台账：[`doc/file/file-class/data/optimizations.csv`](../../../doc/file/file-class/data/optimizations.csv)（300 行，14 列），JSON 版含完整 `plan` 字段。
- 分区：P1 `O-001..060` I/O；P2 `O-061..120` 元数据/路径；P3 `O-121..180` 可靠性/安全；P4 `O-181..240` 性能/算法；P5 `O-241..300` 架构/CLI。
- **编号不可重排**：修复时在 CSV 里把 `status` 置 `done`，不要删除或重编号。
- 先看 [`08-optimization-roadmap.md`](../../../doc/file/file-class/08-optimization-roadmap.md) 的阶段与依赖：`O-121`（原子写）与 `O-248`（BITn）是两条总闸门。

## 该照抄与不该照抄的

**照抄**：包内三角色、`.i` 动作表、六步 `deal_cmd`、HELP 宏、`#if <PKG>_TEST` 自测入口、`file.h` 的命名空间收口。

**不要照抄**：顺序值动作枚举、`do_action` 的 if 链、`size_t` 返回 `-1`、查询函数里 `printf`、公有数据成员、整文件 `f_read`、`strstr` 处理二进制、`system()` 拼命令、默认输出名静默覆盖。

**参考实现**：[`doc/file/file-class/refsrc/`](../../../doc/file/file-class/refsrc/README.md) 给出可编译的对照写法（`Status`/`Result`、move-only `FileHandle`、`write_atomic`、流式 SHA-256/CRC32C、Myers diff、`BITn` 命令表、退出码 0/1/2/3/4），实测 44 项冒烟测试通过。

## 回答与改动规程

1. **先给行号**：任何结论必须附 `src/file/file.cpp:114` 形式的证据；不确定就写"需实测确认"。
2. **改 `src/file` 前**：先列影响面（哪些动作/哪些重载/是否改变输出或退出码），再给最小 diff 与回归用例。
3. **提交信息**：一行英文、`Add/Update/Fix` + 具体 class/file/function，≤72 字符，无 body/无中文/无 emoji；规范见 `doc/file/file-class/13-commit-convention.md`。示例：`Add class CfileMeta CfileText, update Cfile`。
4. **不要顺手重排 300 条编号**，也不要改 `doc/file/file-class/data/` 的生成文件（用 `python ai/file-class/tools/kb_check.py all` 重新生成）。
5. **校验命令**：`python ai/file-class/tools/kb_check.py check`（编号/字段/优先级/引用/近似重复）。
6. 回答用简体中文，技术名词保留英文；引用文献用 `[Sxx]`（60 条见 `06-filesystem-literature.md`）。

## 文档索引（按需读）

| 需求 | 文档 |
| --- | --- |
| 五层框架/43 动作全表 | `doc/file/file-class/01-five-layer-framework.md` |
| 某个函数的前置条件/副作用/重载陷阱 | `02-cfile-api-reference.md` |
| 某个命令的参数/默认值/缺参行为/退出码 | `03-cli-mechanics.md` |
| 写代码的风格判据（28 条） | `04-code-style.md` |
| 缺陷证据与修复方向（F-01..F-40） | `05-walkthrough-and-defects.md` |
| 改法的理论依据（60 篇文献） | `06-filesystem-literature.md` |
| 300 条逐条方案 | `07-optimizations/` |
| 命令扩充/CLI 设计（124 条命令、14 族） | `10-command-catalog.md`（数据 `data/commands.json`） |
| 已实现 29 条命令与 12 处修复、验证方式 | `11-implementation-log.md`、`ai/file-class/validation/` |
| 命令行逐条帮助（73 条、退出码、默认值） | `12-cli-reference.md`；File Tree 见 `15-file-tree.md`；可直接跑 `doc/file/file-class/demo/test_file.bat` |
| 思维起点（10 迭代研究） | `doc/file/file-class/14-object-universe-origin.md` |
| 永久约束 / 验证门禁 / 提交规范 | 仓库根 `AGENTS.md`；会话规程 `ai/kb/21-file-class-playbook.md` |
| 作者思维体系 / 会思考的代码 / 世界观地图 | `ai/kb/22-iwant-thought-system.md`、`ai/kb/23-thinking-code-blueprint.md`、`ai/kb/24-package-worldview-map.md` |
| 排期、指标、PR 拆分 | `08-optimization-roadmap.md` |
| 可编译样板与回接步骤 | `09-reference-implementation.md`、`refsrc/` |
