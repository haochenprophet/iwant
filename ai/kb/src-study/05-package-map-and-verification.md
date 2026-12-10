# 05 iwant 包空间地图与构建/验证体系（源码研究）

> 范围：`src/` 顶层全部 103 个包目录（只读抽样，不逐文件深读）、`src/{main,file,path,uri,code,hardware,sensor}`、
> 域包 `car/satellite/rocket/airplane/earth/ocean`、`src/Makefile` 与 `src/*/Makefile`、`winIwant/`、`batch/`、
> `ai/*/validation`（file/code/net/path/interpret/cstdio/iwant/class/libc/object-expression）、`ai/tools`、`ai/code-package/tools`。
> 基线：`git rev-parse --short HEAD` = `f9eeae51`（2026-12-10）。工作树有并行未提交改动
> （`src/class/class.cpp`、`src/class/class.h`、`src/template/temp_def.h`）与未跟踪 `ai/class-class`、`ai/template-library`、
> `doc/class-class`，因此**行数在会话内仍在漂移**；本文件的计数统一标"本次实测"。未修改 `src/`，只写本文件。
> 分工：同目录 01 内核、02 代码生成、03 网络；本文只管"包空间 + 构建 + 验证"的整体地图。

## 0. 五条结论

1. **真实是 103 包，KB 仍写 101 包**：差额是后来新增的 `libc`、`wchar`（`src/` 目录数 103；`ai/kb/codebase-map.json:224` 也是 103；`ai/kb/README.md:20`、`ai/kb/05-modules.md:1`、`ai/kb/24-package-worldview-map.md:11`、`ai/kb/36-code-comprehension-map.md:12` 仍写 101）。
2. **3223 个类里约 2575 个是词条**（只有构造器/`my_init`/析构/关闭的测试 main），真正有行为的类集中在 `file/path/uri/code/keywords/hardware/http/ftp/smtp/my_sql/stock/class/main/object` 等少数包。
3. **动作表 14 张，原始 419 行，但真实命令只有 299 行，可派发 298 行**：逐行实点 418 = **299 条 `(ACTION_T)` + 105 行 `stock_db_action.i` 的 `ActionInfo` 查找表 + 14 行全零锚点**（survey 正则多计 1 行），再减 `build` 包里唯一 1 行没有 `do_action` 实现 = 298。
4. **依赖是"单点扇入 object"**：全仓 2799 处 `#include "object/object.h"`；域包只依赖 `object.h`（`car` 160 处、`sensor` 87 处）。`all/all_h_include.h` 的 fan-in 共 1551 处（`.cpp/.h/.i` 全计；另有 1 处只是 `temp_def.h` 宏字符串），**1551 处全部位于关闭的 `#if <PKG>_TEST` 块内**，是测试幻影，不是产品依赖。
5. **今天真正可复跑的是 `ai/*/validation` 的 Zig + stub 构建**；`src/Makefile` 源码清单静态上缺 `object/main/global`，`winIwant` 是唯一包含全部 3088 个 TU 的完整产品工程（含 `object.cpp`、`main.cpp`）。本次会话实际复跑 10 个验证工程的 **1774 条断言全绿**。

## 1. 统计口径与复核命令

| 指标 | 本次实测 | 机器/文档口径 | 证据 |
| --- | ---: | --- | --- |
| 顶层包目录 | **103** | `codebase-map.json` = 103 | `Get-ChildItem src -Directory` → 103 |
| `.cpp/.h` 文件 | **6520** | `codebase-map.json:114` 同 6520 | `src.rglob` 后缀统计 |
| `.cpp/.h` 物理行 | **214,157** | map 记 **213,842（已过期，差 315 行）** | `len(read_bytes().splitlines())` |
| `*_action.i` | **38 文件 / 1829 行** | — | 同上 |
| `Makefile` | **54**（`src/Makefile` + 53 包） | 旧文档"只编 12 个包" | `src.rglob("Makefile")` |
| `class C* : public Object` | **2812** | map 同 2812 | 与 `codebase_survey.py:70` 同正则 |
| `class C* : public <任意基类>` | **3223** | 01 号文同 3223 | 正则 `class\s+C\w+\s*:\s*public\s+\w+` |
| 词条型类（启发式） | **2575 / 3223（79.9%）** | 旧 KB 写 1396/1475 | 见 §9 |
| Action 表 / 原始行 | **14 / 419** | map 同 14 / 419 | `codebase_survey.py:58` |
| 真实 `(ACTION_T)` 行 | **299** | 旧 KB 未区分，419 是原始行 | `grep -c "(ACTION_T)"` |
| `deal_cmd/do_action/set_action_parameter` | **16 / 14 / 8** | map 16/14 | map:116-117 |
| 全局注册对象 | **69** | `24-package-worldview-map.md:111` 写"62 个" | `g_code_func.i` 69 条 `addMe` |
| 验证工程 `build.ps1` / `smoke.py` | **10 / 2** | 36 号文写 5 个 | `ai/**/build.ps1` |
| `doc/*.md` / KB / skills | **239 / 43 / 15** | map:238（+并行新增 doc/class-class） | `rglob` |

复现命令（不要手改 JSON）：

```powershell
python ai/tools/codebase_survey.py --check   # 本次实测=失败：codebase-map stale（见 §10.2）
python ai/tools/codebase_survey.py           # 重新生成（会把 103 包/419 行等写回）
```

## 2. 五界分类表（按 24 号 KB 的世界观，名字已按 `src/` 现状修正）

| 界 | 判断标准 | 代表包（当前真实存在） | 现状 |
| --- | --- | --- | --- |
| 造物界 | 会生成源码/注册表/构建文件 | `object` `class` `code` `main` `build` `make` `global` `all` | `code` 211 文件/38,431 行/104 类；`class` 只 2 文件但 1 个真引擎；`build` 的 `create_all_h` 只有表无实现 |
| 语词界 | 一词一类，类体只有 `my_init` | `instruction`(951 类) `keywords`(268 类) `sql`(185) `operator`(77) `cstdio`(89=88 包装+1 命令) `cstdlib`(39) `ctype`(33) `ctime`(10) `math`(67) `string`(23) `wchar`(21) `libc`(1) | 1766 类中 1230 词条；只有 `keywords` 有真解释器（261 词条 + 7 运行时类，`keywords_cli status` = `keywords=261 status=ready`） |
| 语法层 | 位/数据/动作/模板/符号 | `bit` `data` `template` `syntax` `symbol` `action` | `ACTION_T` 为 64 位（`src/action/action_type.h:4`）；`Action`/`ActionInfo` 定义在 `:27-45` |
| 器官层 | I/O、网络、记忆、输出 | `file` `path` `uri` `text` `socket` `http` `ftp` `smtp` `my_sql` `output` `message` `input` `command` `os` `memory` `uuid` `time` `relation` | 197 条真实动作行；CLI 可达能力的主落点 |
| 名册层 | 现实名词，一类一词 | `car` `satellite` `security` `ocean` `sensor` `radar` `spaceport` `home` `earth` `deploy` `materiel` `hardware` `life` `airplane` `money` `warship` `rocket` `mars` | 1181 类中 1164 词条；只有 `hardware` 带 20 条真动作（`cmos`） |

修正注：24 号文表格里的 `const`/`keyword`/`grammar`/`comment`/`sys`/`timer`/`exec`/`stock_db`/`knowledge` 在当前 `src/` **均不存在**（实测 `src` 目录名不存在这些项）；`template/syntax/symbol` 被 24 号文同时放在"造物"和"语法"两节（重叠，本文归语法层）。
24 号文 `:109-115` 的"未闭合清单"仍成立且更严重：全局注册只有 11 个包有 `*_g_code.i`（不是文中 7 个），69 个注册对象里**没有一个域包对象**。

## 3. 职责七类（严格划分 103 包，可复核）

划分脚本一次跑通：103 包全部覆盖、0 重复、0 遗漏（名单可由本节表复核）。数值为本次实测。

| 职责 | 包数 | `.cpp/.h` | 行 | 类 | Action 行 | 代表包与真实能力 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 内核/框架 | 20 | 85 | 8,557 | 31 | 7 | `object`(15 文件/3966 行)、`data`(3 文件/1690 行 union)、`relation`(7 动作)、`os/memory/uuid/time`；其余 `block/but/tag/system/tree` 是语法小件 |
| 语言镜像 | 14 | 3,558 | 76,929 | 1,766 | 4 | `instruction`(1902 文件/951 类)、`keywords`(546 文件/261 解释器)、`sql`(185)、`operator`(77)、`cstdio`(89)、`math`(67)… |
| 系统能力 | 14 | 231 | 20,642 | 110 | 197 | `file`(72)、`path`(81)、`my_sql`(12)、`uri`(15)、`http`(12)、`ftp`(13)、`smtp`(4)、`socket`(4 类/2109 行) |
| 生成器/自举 | 7 | 253 | 43,140 | 123 | 22 | `code`(104 类/38k 行)、`class`(创建 spec 类)、`main`(补测试 main)、`all`(1 文件 3074 行聚合头)、`iwant`(自动生成 13 类) |
| 域/名册 | 39 | 2,367 | 61,985 | 1,181 | 20 | `car/satellite/security/ocean/sensor/...`；仅 `hardware/cmos` 有 20 条真动作 |
| 数据/存储 | 4 | 16 | 2,653 | 7 | 49 | `my_sql`(12 动作/MySQL)、`stock`(37 动作/`Cstock_db`)、`database`/`dictionary` 空壳 |
| 工具/杂项 | 5 | 10 | 251 | 5 | 0 | `debug/test/error/register/status` 全是 49 行级空壳 |
| **合计** | **103** | **6,520** | **214,157** | **3,223** | **299** | 与 §1 同一时刻快照；行数随并行编辑漂移，引用前按 §12 重跑 |

## 4. 被点名的域包（真实能力全为零动作）

| 包 | `.cpp/.h` | 行 | 类 | Action | 生成脚本（词表） | 备注 |
| --- | ---: | ---: | ---: | ---: | --- | --- |
| `car` | 326 | 8,136 | 163 | 0 | `batch/car.bat` 328 条 `code class/main` | 有 `car_action.h` 无 `.i` |
| `satellite` | 336 | 8,386 | 168 | 0 | `batch/satellite.bat` 338 条 | 同上 |
| `security` | 362 | 9,050 | 181 | 0 | `batch/security.bat` 362 条 | 同上 |
| `ocean` | 192 | 4,800 | 96 | 0 | `batch/ocean.bat` 192 条 | 同上 |
| `sensor` | 180 | 4,434 | 87 | 0 | `batch/sensor.bat` 180 条 | `sensor_action.cpp` 是词条类，不是动作实现 |
| `hardware` | 49 | 2,569 | 25 | 20 | `batch/hardware.bat` 1,153 B | **唯一有动作表的域包**（`cmos`；`algorithm` 有真 worker 但无动作表） |
| `airplane` | 48 | 1,200 | 24 | 0 | `batch/airplane.bat` 48 条 | — |
| `rocket` | 38 | 950 | 19 | 0 | `batch/rocket.bat` 38 条 | — |
| `earth` | 100 | 2,500 | 50 | 0 | `batch/earth.bat` 100 条 | 无 `*_action.h` |

未列出的 `radar`(58 类)/`spaceport`(57)/`home`(54)/`deploy`(40)/`materiel`(38)/`mars`(16) 同构：全部 Action=0，
行数≈类数×50，生成脚本在 `batch/<pkg>.bat`；`materiel` 的动作头文件名是 `material_action.h`（与包名不同）。

规律：域包每类恰好约 50 行，形如 `src/sensor/sensor_temperature.cpp:1-30`（`my_init` 设 name/alias + 空析构 + 关闭的测试 main），
全部由 `batch/<domain>.bat` 的 `code class X` / `code main create_main X` 生成；模板见 `src/template/temp_def.h:6-16`。
`src/hardware/cmos.cpp:31`（读 CMOS）与 `:152/:166/:212`（do_action/set_action_parameter/deal_cmd）是"词条包 vs 真能力"的最佳对照。

## 5. 依赖方向：object 单点扇入；`all` 是测试幻影

```
L4 工具链/生成器  code(211) · class · main · build · make · all(generated)
                    │  仅 code 额外依赖 L2：file/path/ftp/http/socket/template
L3 域/名册        car satellite security ocean sensor radar spaceport home earth … (39 包)
                    │  只 include "object/object.h"（+ 关闭的测试 main 里的 all）
L2 系统能力       file · path · uri · text · socket · http · ftp · smtp · my_sql · output · message
                    │  file→{memory,algorithm,math,path,text,output,bit,action}；path→{uri,os}
L1 语言镜像       instruction · keywords · sql · operator · cstdio/cstdlib/ctime/ctype · math · string · wchar · libc
L0 内核           object(含全部 L1 头) · action · bit · data · template · syntax · symbol · global · os · memory · uuid · time · relation
```

实测边（本次用 `#include "<pkg>/..."` 统计，298 条包间边，排除 `all` 测试 include）：

| 事实 | 数值/证据 |
| --- | --- |
| `object/object.h` fan-in | **2799** 处（全仓最大） |
| `all/all_h_include.h` fan-out | 3068 条 include（`src/all/all_h_include.h:4-3072`，1 文件聚合全库头） |
| `all` fan-in | `.cpp/.h` 边 1365 条（含 `.i` 共 1551 处），**active=0**：`car`162/`satellite`167/`code`87/`file`1/`path`1 全部在 `#if <PKG>_TEST` 内（如 `src/car/car.cpp:24`） |
| `file` 出边 | `object`6、`algorithm`3、`math`2、`memory`/`output`/`path`/`text`/`bit`/`action` 各 1（`src/file/file.h:4-11`） |
| `code` 出边 | `object`89、`file`3、`http`2、`ftp`/`socket`/`path`/`template` 各 1（生成器可触达网络层） |
| 域包出边 | 只 `object.h`；`sensor` 87 类 87 条，无其他包依赖 |
| 反向边 | 未发现"域包→L1/L2"的反向依赖；L0 不被 L3 反向 include |

## 6. 构建入口（Linux / Windows / 生成器 / 验证侧）

**6.1 Linux Makefile（历史主入口，静态看已不完整）**

- `src/Makefile:2` `MK_TAG=iwant`；`:6` `source_code = *.cpp math/*.cpp file/*.cpp code/*.cpp stock/*.cpp time/*.cpp symbol/*.cpp make/*.cpp build/*.cpp my_sql/*.cpp home/*.cpp syntax/*.cpp`；`:10` `-DLINUX_OS -D$(main)_TEST=1`；`:18` `g++ $(CFLAGS)`。
- 53 个包级 Makefile 是同一模板复制（规范化后仅 **9 种变体**），只改 `MK_TAG`（`src/car/Makefile:1`）；**50 个包没有 Makefile**（含 `object/main/path/socket/relation/class`）。
- 入口脚本 `build.sh:7-9`：`cd src && make main=${1^^} debug=${2^^}`，成功后把 `src/iwant` 移到仓库根；README `:85` 写 `cd src; make`。
- **静态硬伤（未实测）**：`source_code` 没有 `object/*.cpp`、`main/*.cpp`、`global/*.cpp`、`action/*.cpp`；包级 Makefile 同样不含（`src/file/Makefile:5`）。仅 `object.cpp` 就 1810 行、承载全部虚函数实现，故默认目标在链接期缺 `main`/`Object` 符号；`$(src)`/`$(sql)` 变量是留给手工追加源码的钩子（`ai/kb/06-build-run.md`），但 `build.sh`/README 均未传。本机无 Linux/g++ 环境，标记 **未确认（需 Linux 实测）**。

**6.2 Windows Visual Studio（唯一完整产品构建）**

- `winIwant/winIwant.sln:6` 单工程 `winIwant`（VS14 格式），另有 `winIwant-vs2022.sln`；`winIwant/winIwant/winIwant.vcxproj` 406 KB、**3088 个 `ClCompile`**，确实包含 `src\object\object.cpp`（`:2201`）、`src\main\main.cpp`（`:1991`）、`src\class\class.cpp`（`:355`）、`all_h_include.h`（`:3278`）。
- 每配置以 `AdditionalOptions` 传 `/D WINDOWS_OS=1`（vcxproj:91/105/141）；仓库中**没有任何文件 `#define WINDOWS_OS/LINUX_OS`**，只能靠命令行 `-D`（全仓 grep 仅 `sample-code/serial/io.cpp:3` 与依赖头命中）。
- 依赖路径硬编码作者机器：`AdditionalIncludeDirectories` 含 `C:\OpenPower\Github\iwant\winIwant\mysql-connector-c++\include`；`winIwant/file/file/file.vcxproj` 用 `/D FILE_TEST=1 /D MYSQL_LIB_SUPPORT=0` 单编 file 包（338 TU / 357 头），产物 `winIwant/file/file/x64/{Debug,Release}` 留在磁盘（已被 `.gitignore`，勿入库）。

**6.3 生成/批处理（世界自举）**

- 域包词表：`batch/car.bat` 329 行 = 328 条 `code class`/`code main`；`batch/satellite.bat` 338 条；`batch/security.bat` 362 条……实际行为走 `batch/code.exe` → `Cclass`（`src/class/class.cpp:377` `deal_cmd`、`:235` `create_spec`）。
- `all_h_include.h`：当前 `src/all/all_h_include.h` 3074 行 / 3069 条 include（覆盖 103 包），但
  `batch/build-all_h_include.bat:12` 生成的是 `dir_tree.log`，`:28` 却读 `tree_math.log`（拼写错）→ 该脚本产不出当前这个文件；
  `src/build` 的 `create_all_h` 只有表行（`src/build/build_action.i:9`），`build.cpp:1-16` 只有 `my_init` + 构造/析构，**没有 `do_action`**。
  生成者 **未确认**（历史产物，需另查）。
- 自举链：`batch/iwant.bat` = `code.exe class` 生成 11 个骨架 → `ai/tools/iwant_selfgen.py --extend` → `ai/iwant-class/validation/build.ps1 -Stage 3` → 33 断言；`batch/iwant_loop.bat` = `iwant_selfgen.py --loop` 三阶段 16/32/33（`ai/iwant-class/selfgen_history.json`）。

**6.4 验证工程构建（真正可复跑的路）**

10 个 `build.ps1` 全部用 Zig 自带 clang（`python -m ziglang c++ -std=c++11 -Wall -Wextra`）+ 最小 `Object` 桩，不需要 MSVC SDK / MySQL / OpenSSL 头（如 `ai/file-class/validation/build.ps1:12-25`、`ai/code-package/validation/sources.ps1:16-20`）。
这是当前唯一能在本机端到端跑通真源码的构建面；代价是 `Object` 家族树/信号/`dispatch_cmd` 等被 stub 替换。

## 7. 验证工程覆盖与断言数（数字为本次会话复跑结果）

| 工程 | 覆盖的真实源码 | 入口/组成 | 断言（复跑） |
| --- | --- | --- | --- |
| `ai/file-class/validation` | `src/file` 5 个 worker（fileAllot 未编）+ `myMemory`（build.ps1:14-24），旧依赖 Cpath/text/crc/md5 用桩 | `file_class_test.exe` + `smoke.ps1`/`security.ps1`/`doc/file/file-class/demo/test_file.bat` | **60 / 12 / 39 全 PASS** |
| `ai/code-package/validation` | `src/code` + `file/memory` + `uri/socket/http/ftp` 共 **65 TU**（`sources.ps1:16-20`） | `code_cli.exe`；`gate.ps1` 5 阶段 | **smoke 641**（exit=0）、code_test 30、transport 66、gitfmt 33、diff 224 步（未复跑） |
| `ai/net-class/validation` | `src/{socket,uri,http,ftp,smtp}` 19 TU（`build.ps1:16-46`） | `net_class_test.exe`；`linux.ps1` 19 对象编译；`real-object.ps1` | **smoke 36**、`actions_check=ok packages=4` |
| `ai/path-class/validation` | `src/path` 5 TU + `src/uri` 4 TU（`build.ps1:17-29`） | `path_test.exe` + `path_cli.exe` | **smoke 506**、`actions_check=ok actions=64 words=81`、矩阵 87+50=137 |
| `ai/interpret/validation` | `src/keywords`（546 `.cpp/.h`）+ `src/code` 的 knowledge/lexer/parser（build.ps1:23-39） | `keywords_cli.exe` + `interpret_cli.exe` | **144**；6 语言 profile（c/cpp/java/php/py/sql） |
| `ai/cstdio-class/validation` | `src/cstdio` 全包 + `object_expr.cpp` | `cstdio_test.exe`；`build_all.ps1` 6 包 | **91**；多包 `CSTD pass=47` |
| `ai/iwant-class/validation` | `src/iwant`（自生成 13 类） | `build.ps1 -Stage 1..3` | **33**（阶段 16/32/33） |
| `ai/class-class/validation` | `src/class` + `src/file`/`myMemory`（新，未跟踪） | `class_test.exe` + `class_gen.exe` | **13**；三阶段自生成 2/2/3 |
| `ai/libc-class/validation` | `src/libc`（4 签名） | `libc_test.exe` | **6** |
| `ai/object-expression/validation` | `src/object/object_expr.*` | `object_expr_test.exe` | **17** |
| 合计 | — | — | **本次复跑 1774 条断言全绿** + diff 224 步未复跑 |

静态一致性检查（本次复跑）：`file_action_check errors=0`（72 表行/72 实现引用）、`command_catalog` 103 新命令 + 43 legacy、`kb_check` 300 条、
`code-package/tools_check` 18 个 checker 全过、`help_consistency commands=36`、`kdb_sql_sync` roundtrip ok。
**stub 边界**（AGENTS.md:133 同）：`list/find/fr/replace/insert/crc/md5/different` 只验证派发；`path` 的 POSIX 分支只编译未运行；
`net` 的 Linux TLS 只做语法编译；`cstdio` 有 6 个 link-only 包装；验证工程不等于完整对象宇宙。

## 8. 包开发最小骨架（从 file/path 的实测形态抽出）

```
src/<pkg>/
  <pkg>.h            class C<pkg> : public <base>; 参数槽成员放在 public 段
  <pkg>.cpp          my_init + 业务方法 + set_action_parameter + do_action + deal_cmd + #if <PKG>_TEST main
  <pkg>_action.h     enum class <Pkg>AtcionClass（处理器分组）+ <Pkg>Atcion（BITn 动作位）
  <pkg>_action.i     HELP 宏引用 + Action <pkg>_action[] = {...} + 全零锚点 + <PKG>_ACTION_COUNT
  <worker>.h/.cpp    worker/POD（无 deal_cmd，不写动作）
  Makefile           MK_TAG=<pkg>（照抄 src/file/Makefile，只改 tag）
```

命令对象必须实现六步骨架（`src/object/object.cpp:1584-1618`）：`argc/min_input` 校验 → 存 `cmd` → 读 `silent` → `get_action` →
`set_action_parameter` → `do_action`；入口派发在 `:1551-1582`（`isMe(argv[1])` 命中、`deal_cmd(argc-1,&argv[1])`，否则递归 `family`）。
动作表锚点与计数约定：AGENTS.md:24、`src/hardware/cmos_action.i:37-41`（20 行 + 锚点 + COUNT）；可构造类用 `REGISTER_OBJECT_CLASS`
（`src/object/object_def.h:25-27`）。新增包后要登记 `ai/kb/05-modules.md`、重跑 `codebase_survey.py`，并尽量挂一个 `ai/<pkg>-class/validation` 工程。
约束全文见 `ai/kb/19-package-constraints.md:179-190`（骨架）与 `:194-208`（9 步）。

## 9. 词条包 vs 真实实现：6 条判据

1. **有无 `*_action.i`**：11 个包只有 `*_action.h` 没有 `.i`（`car/home/iwant/materiel/ocean/radar/satellite/security/sensor/spaceport/text`），名字里有 "action" 也不代表有动作。
2. **有无 `deal_cmd/do_action` 实现**：全仓 16/14 处；`build` 有动作表（1 行）却 0 个 `do_action`，是唯一"表活人死"的包。
3. **类体形态启发式**：`.cpp` 中除 `Cxxx::Cxxx`/`my_init`/`~Cxxx` 外无成员函数 → 词条。结果 **2575/3223 ≈ 80%**；域包 1164/1181、语言镜像 1230/1766、系统能力 71/110、内核 21/31、生成器 80/123、数据 4/7、工具 5/5。
4. **验证工程是否点名**：10 个 `build.ps1` 的源码清单只覆盖 file/code/net/path/interpret/cstdio/iwant/class/libc/object-expr；域包零覆盖。
5. **全局注册**：只有 11 个包有 `*_g_code.i`；`g_code_func.i` 69 个 `addMe` 里无域包对象 → 域包"编译得进头文件，命令行不可达"。
6. **行为证据**：动作行数/验证断言数（§3/§7）；对照 `src/sensor/sensor_temperature.cpp:1-30`（词条）与 `src/hardware/cmos.cpp:31-212`（真读 CMOS 端口 + 命令对象）。

## 10. 坑（按踩中概率排序）

1. **101 包是旧账**：`ai/kb/README.md:20`、`05-modules.md:1`、`24:11`、`36:12` 全部过期；且 `ai/kb/README.md:17-18` 的 6201 文件/122,667 行、`05-modules.md` 的逐包数字（file 5 文件/1053 行、cstdio 50 类、code 134 文件/67 类）与现状差距已到 2–4 倍。**以 `codebase-map.json` + 本文 §1 命令为准。**
2. **`codebase-map.json` 本身已过期**：`python ai/tools/codebase_survey.py --check` 返回 `codebase-map stale`（exit 1）。原因可枚举：`.cpp/.h` 行数 213,842→214,157（并行未提交的 `src/class` 编辑）、`doc/*.md` 238→239、doc 目录 41→42（`doc/class-class`）、`ai/**/build.ps1` 9→10（`ai/class-class`）。提交前先跑 `codebase_survey.py`。
3. **动作数含锚点，还混入数据行**：`file_action.i` 73 行 = 72 动作 + 锚点；`path_action.i` 82 行 = 81 动作 + 锚点；`stock_db_action.i` 175 行里 **105 行是 5 张 `ActionInfo` 查找表**（SQL 语句数据，非命令），真正的 `stock_db_action[]` 只 37+1 行。逐行实点 418 = 299 真动作 + 105 ActionInfo + 14 锚点（survey 正则报 419，多计 1 行）→ 可派发 298（`build` 的 1 行无 `do_action`）。对外报"命令数"一律用 §7 的检查器数字（file 72 / path 81/64 / uri 15…）。
4. **`include/` 是过期镜像，永远不要编译它**：3068 个扁平头，最后一次提交 2024-05-10（`6e408850`）；`include/object.h` 20,871 B vs `src/object/object.h` 23,256 B，`include/file.h` 67 行 vs `src/file/file.h` 93 行。它只是旧快照，`all_h_include.h` 用 `src/` 版本。
5. **stub 边界不是产品结论**：`Object` 被最小桩替换，验证工程只证明"这些 TU 能编、CLI 语义对"；`dispatch_cmd`/family/信号/数据库/真实 TLS 未覆盖。
6. **`all` 依赖是测试幻影**：1551 处 include 全在关闭的 `#if <PKG>_TEST` 块内；`all_h_include.h` 3074 行若被真实 include 会把 3000+ 头拉进单个 TU（`object.cpp:4` 确实这样做），内核编译前置条件=所有包头可编译。
7. **Linux/VS 构建入口都带坑**：Makefile 缺 `object/main/global` 源且缺 `WINDOWS_OS` 定义（靠 `-D` 注入）、50 个包无 Makefile、`build.sh` 却直接 `make`；VS 工程带作者机器路径 `C:\OpenPower\Github\iwant\...`，`winIwant/` 下有 x64 obj/pdb/ilk 产物，提交前查 staged 路径。别把两者当"可复现构建"承诺。
8. **"action" 命名的词条类**：`sensor/sensor_action.cpp`、`home/home_action.h` 等只是词条；判断看 `.i` + `do_action`，不看名字。
9. **动作位风格不统一**：`path_action.h` 用 `1ull << n`（不是 `BITn` 宏），`file_action.h` 用顺序值（历史反例，见 `19-package-constraints.md:62-74`），`grep "= BIT"` 会漏判 path；新代码一律 `= BITn`。
10. **工作树当前不干净**：并行未提交的 `src/class` 改动使 `check_hygiene.py` 报 3 条 trailing whitespace（`src/class/class.cpp:353/358/361`），`class.cpp` 行数在 10 分钟内变化过；引用行号前先重跑检查。

## 11. 未确认 / 需实测

- Linux `make` / `build.sh` 端到端（本机无 Linux：静态清单缺 `object/main/global`，结论只能是"疑似不可链接"）。
- MSVC/VS 实际编译（本机无 MSVC SDK；只读了 `.sln/.vcxproj` 结构）。
- 当前 `all_h_include.h` 的真实生成者（批处理脚本有拼写 bug，`build` 包无派发，未见 C++ 实现）。
- `stock_db`/`my_sql` 的运行时行为（需 MySQL）；`net` 的 Linux TLS 握手、`path` 的 POSIX 运行（只编译未运行）。
- 域包 1181 类无任何注册/命令入口，"未来是否入网"无代码证据。
- `keywords_cli status` 报 261 个 keyword（类声明 268，其中 7 个是 `Cvalue/Cscope/Ccontext` 等运行时类）——两个口径都在用，引用时注明。
- `ai/class-class`、`ai/template-library`、`doc/class-class` 是本次会话的并行未跟踪产物，其中的断言数可能继续变化；本文所有计数以 2026-12-10 20:3x 的工作树为准。

## 12. 一页速查

```powershell
# 规模与地图（先跑这个；--check 失败=map 需刷新）
python ai/tools/codebase_survey.py --check
# 真源码行为门槛（Zig + stub；0 warning）
powershell -File ai/file-class/validation/build.ps1; powershell -File ai/file-class/validation/smoke.ps1
powershell -File ai/code-package/validation/gate.ps1          # build→smoke 641→tools×18→help 36
powershell -File ai/net-class/validation/build.ps1; python ai/net-class/validation/smoke.py
powershell -File ai/path-class/validation/build.ps1; python ai/path-class/validation/smoke.py
powershell -File ai/interpret/validation/build.ps1; powershell -File ai/interpret/validation/smoke.ps1
# 静态一致性
python ai/file-class/tools/file_action_check.py                # errors=0
python ai/tools/check_hygiene.py                              # 当前 red（见 §10.11）
# 自举
cmd /c batch\iwant.bat; cmd /c batch\iwant_loop.bat
```

读包顺序建议：本文 §2/§3 定位包 → `src/<pkg>/<pkg>.h` 看角色 → `<pkg>_action.i` 看命令 → `deal_cmd`/`do_action` 看语义 →
`ai/<pkg>-class/validation` 找证据；域包直接当"词条"读，不要把 `my_init` 当能力。
