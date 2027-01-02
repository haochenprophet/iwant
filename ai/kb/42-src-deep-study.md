# 42 全库深读（src 103 包 / 214k 行）：架构、证据与对代码生成的结论

> **2026-01-02 object-R1 更新**：本文为历史基线/思维起点；其中 `removeMe` 不对称、`dispatch_runme`/`dispatch_cmd` 无环保护、`get_action` 自增表指针、`sort_family` 不排序、`Otime` localtime 三别名、`dispatch_cmd` 恒返 -1 等已在 object-R1 修复；同时新增统一 `add`/`remove`、函数库 alias/order、`name`/`where`/`uuid`/`id` 时空定位（`locate_*`、`locate_at_time`、`where_text`）。最新 API/状态见 `doc/object-class/01-object-library.md`、`02-object-add-and-space-time.md`、`04-validation.md` 与 `ai/kb/49-object-dynamic-extension.md`。

> 目的：回应"真正理解全部代码"的要求。五个研究代理分域通读 `E:\github\iwant\src`，每域产出
> 带 `path:line` 证据的独立报告；本文是总纲与交叉结论。分域原文：
> [01 内核对象模型](src-study/01-core-object-model.md)、
> [02 代码生成链](src-study/02-code-generation.md)、
> [03 网络协议栈](src-study/03-network-stack.md)、
> [04 硬件/数据基座](src-study/04-hardware-data-foundation.md)、
> [05 包地图与验证体系](src-study/05-package-map-and-verification.md)。

## 0. 规模与方法（实测）

| 指标 | 值 | 证据 |
| --- | ---: | --- |
| `src/` 包目录 | **103** | 目录计数；`codebase-map.json` 同 |
| `.cpp/.h` 文件 | **6,520** | 全树统计 |
| 代码行 | **≈214,157** | 物理行 |
| 直接 `: public Object` 类 | **2,812** | 任意基类 3,223 |
| 词条型类（启发式） | **2,575 / 3,223** | 只有 `my_init`/空壳 |
| 动作表 | **14 张** | `.i` 表 |
| 真实 `ACTION_T` 动作值 | **299**（+105 `ActionInfo` 数据 +14 锚点 = 418 行） | 逐行清点 |
| 可派发动作 | **298** | `build` 1 行无 `do_action` |
| 验证工程 | **10 个，1,774 条断言全绿** | 各 validation 复跑 |

方法：五个研究代理分别负责内核/生成/网络/硬件数据/包与验证；每个结论要求 `path:line`，
实测与文档冲突时以代码与复跑结果为准；不确定项明确标注"未确认"。

## 1. 内核：Object + 六步 deal_cmd + 两条注册链（详见 01）

```text
入口 → dispatch_cmd(argv[1]) → isMe → deal_cmd 六步
  step1 参数校验 → step2 cmd 存档 → step3 silent → step4 查 action 表(+atoll 兜底)
  → step5 set_action_parameter → step6 do_action
```

- 基准实现 `src/object/object.cpp:1584-1618`；`Cfile` 逐字重写（`file.cpp:1227-1262`）；
  14 个 `deal_cmd` 实现仅 file/cmos 保留 step 注释，8 个复用参数解析，6 个内联。
- `Action[]` 末行全零锚点、`COUNT` 含锚点（`file_action.i:103-107`）；file 实测 72 动作行。
- **ACTION_T 三种并存**：file 顺序码 + `equal`；relation 位值 + `equal`；code 位掩码 + `bit_and`。
- **两条注册链**：类工厂 `class_map()` + `REGISTER_OBJECT_CLASS`（仅覆盖 62/2812 类）；
  全局家族 `global/g_code.i`（62 本地 + 6 extern）+ `g_code_func.i` 68 个 `addMe` + 6 个 C 库递归。
- 关键缺陷（01 §缺口，17 条）：`get_action(char*)` 自增 `action_table` 造成永久偏移
  （object.cpp:1065,1092）、`dispatch_cmd` 委托成功后仍返回 -1、`action_info` 从未初始化、
  `dispatch_runme` 无环/深度保护、`sort_family` 不排序等。
- 模板替换是生成引擎的公共底座：`s_replace/replace_temp/tag_temp`（object.cpp:734-808）。

## 2. 代码生成：真实引擎与两代实现（详见 02）

**真实链路（已核实）**：

```text
batch/*.bat (67 份含 code class，1,559 class 行)
  → batch/code.exe = src/code/code.cpp CODE_TEST main + add_global_objects()
  → Object::dispatch_cmd(argv[1])
      class → Cclass (src/class/class.cpp) → CLASS_H_TEMP/CLASS_CPP_TEMP
      main  → Cmain (src/main/main.cpp)   → MAIN_TEMP（is_exist_func 去重）
      code  → Ccode (src/code/code.cpp)   → GLOBAL_*/G_CODE_* 包胶水 g_code.h/i/func.i
```

- `batch/code.exe` 是**旧修订**构建：有统一 dispatch，但**无 spec 分支**；`code class "<spec>"`
  静默不生成（02 §2 实测）。
- `src/class` 的 `template_spec/decl_spec/base_list/member_list/func_list` 原为占位；
  本次已实现 `Cclass::create_spec`（class.cpp:191-314）：解析基类/字段/方法/内联方法体，
  用新增 `CLASS_H_TEMP_SPEC/CLASS_CPP_TEMP_SPEC` 生成；`class_gen.exe` 为独立 CLI。
- 验证：`ai/class-class/validation` 13 断言全绿；自迭代
  `ai/tools/selfgen_engine_loop.py` 四阶段 2/2/3/3 全绿（fields → methods → inline → edge）；
  `ai/template-library/template_formulas.json` 共 47 条公式。
- `code actiongen/selfhost` 已在 Ccode CLI 中，但内部硬编码字符串（`code_actiongen.cpp:143-181`、
  `code_selfgen.cpp:110-121`），尚未复用 `temp_def.h`/`CG_*`，也不生成类体——这是后续接入点。

## 3. 网络：5 包 / 52 文件 / 8,767 行（详见 03）

- uri/socket/http/ftp/smtp：19 类、31 动作值、44 命令词；`src/net`（1 类）、`src/openssl`（2 类）、
  `src/security`（181 类）为无动作表空壳。
- 端到端实测：`http get`（`GET / HTTP/1.1 → 200 OK`）、`smtp send`、`uri parse` 可用；
  `net-class` smoke **36/36**、actions_check ok。
- TLS：Windows 固定 `SP_PROT_TLS1_2_CLIENT`；Linux OpenSSL 只编译未运行；
  无 ALPN/HTTP2/HTTP3/UDP/NCSI/代理 CONNECT；FTP 无 `PROT P`，SMTP 无 MIME/DKIM。
- 构建缺口：`winIwant.vcxproj` 只收 6 个网络 .cpp，13 个 worker 未入工程。
- 检查器缺陷：`actions_check.py:33` 的 `rows[:-1]` 让每包最后一行（`--help` 别名）从未被校验。

## 4. 硬件/数据/时间：真实后端只有 x86 PIO + MySQL + 文件（详见 04）

- `hardware_register` 16 字段 + 24 种地址 + 4 位宽；真实后端只有
  `Chardware_rw→CioHwRw→Cio→inb/outb`（io.cpp:25-206，仅 Linux）；MMIO/PCI/MSR/memory 全是占位。
- CMOS 是唯一硬件命令对象（20 词动作表）；Windows 下空实现返回 0（假成功，已实测）。
- 存储只有 MySQL + 文件，**无 SQLite**（src 0 引用）；`src/data` 是 32 类型内存值模型；
  `database` 纯壳；真实存储 = `Cmy_sql` + `stock` SQL 脚本层 + `Cfile`。
- 时间/算法：ctime 10 个 libc 包装有原生对比；math CRC 21 种/MD5/SHA 真实；
  `sensor` 181 文件全词条；`timeline` 的 time_action 空实现。

## 5. 包地图与验证体系（详见 05）

- 七类划分（0 重/0 漏）：内核 20、语言镜像 14、系统能力 14、生成器 7、域 39、数据 4、工具 5。
- 域包 1,181 类仅 17 个非词条，只有 `hardware` 有 20 条动作。
- 依赖：`object.h` fan-in 2,799；`all/all_h_include.h` 的 1,551 处 include 全在关闭的
  `#if <PKG>_TEST` 内（测试幻影）。
- 构建：`src/Makefile:5-6` 缺 object/main/global（静态看不可链接，未确认）；
  `winIwant/winIwant.vcxproj` 3,088 TU 是唯一完整工程；`build-all_h_include.bat:12/28` 有
  `tree_math.log` 拼写 bug。
- 验证：10 个工程 1,774 条断言全绿（file 60/12/39、code 641+30+66+33、net 36、path 506、
  interpret 144、cstdio 91+47、iwant 33、class 13、libc 6、object-expr 17；diff 224 未复跑）。

## 6. 对"扩展代码生成 + 自我迭代"的直接结论（结合 KB35 时空积分）

1. **生成能力必须建在真实引擎上**：`Cclass::create_spec` 已具备基类/字段/方法/内联体；
   这是"正确增量"，已用 13 断言 + 四阶段自迭代闭环验证；
2. **模板公式要集中**：`temp_def.h`（类级）、`code.h`（包胶水）、`code_generate.h`（扩展包级）
   三层；`ai/template-library` 已把 47 条公式机器化，新增公式自动入账；
3. **自我迭代的积分算子**：生成 → 编译（0 warning）→ 断言 → 记录 history → 下一阶段；
   当前 4 阶段全绿，`ai/class-class/selfgen_history.json` 是可复核账本；
4. **下一步（P3–P5）**：把 `actiongen/selfhost` 接入 `create_spec` 的包级扩展（动作表/注册）；
   把规格从 `.spec` 文件迁到 `code.kdb/SQL`；失败走 `code_repair`；写回生产前必须
   （a）沙箱、（b）0 warning + 断言全绿、（c）git 可回滚、（d）复核门禁；
5. **不夸大**：词条包 2,575/3,223 属 name-first 占位；网络 TLS/UDP 缺失、硬件 MMIO 未实现、
   对象分发有 17 条已知缺陷；生成器也只覆盖类体子集（模板参数/构造析构/运算符不支持）。

## 7. 阅读路线

- 想改内核：01 → `object.cpp:1584-1618` → `file_action.i` → `ai/kb/03`；
- 想改生成器：02 → `src/class/class.cpp` → `src/template/temp_def.h` → `ai/template-library`；
- 想改网络：03 → `net-class/validation` → `uri/socket/http`；
- 想碰硬件/数据：04 → `hardware/register_hw.*`、`my_sql.*`；
- 想全面理解包：05 → `ai/kb/codebase-map.json`、`05-modules.md`、`24-package-worldview-map.md`。
