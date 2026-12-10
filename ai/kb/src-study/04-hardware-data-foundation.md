# 04 · 硬件/驱动/数据/时间存储层源码研究（hardware · sensor · data · SQL · ctime · math · file · path · uri）

> 范围：`src/hardware`（24 组 cpp/h + cmos_action.h/.i，含 register_hw/io/cmos/gpio/pcie_class_code）、`src/sensor`、`src/data`、`src/database`、`src/my_sql`、`src/sql`、`src/stock`、`src/ctime`、`src/math`（含 crc/md5/sha）、`src/file`、`src/path`、`src/uri`，及其经 `object`/`action`/`public` 的依赖。
> 基线 `git HEAD f9eeae51`（2026-12-10）。只读源码，未修改 `src/`；本文件是唯一产物。
> 计数口径：物理行（按行尾切分，含 Makefile 与 `_action.i`）。`ai/modules/*.md` 是非空/旧口径（hardware 49 文件 2562 行 vs 实测 51/2634；path README 记 smoke 492 vs 本次 506），冲突处以源码与本次运行为准。
> 环境：Windows 11 x64、zig clang 0.17（`ai/file-class/tools/deps/ziglang`）、无 MSVC、无 Linux 实机/root、MySQL 服务未运行。

## 1. 一句话结论

这一层有四条互不相同的“通路”：**寄存器模型是设计先行、实现只落在 x86 PIO/CMOS 一条**；**存储只有 MySQL + 文件两种落点（无 SQLite）**；**时间由 ctime（libc 包装）与 time 包（Ctimeline）分担，与硬件的 `timeline` 钩子未接通**；**算法层 crc/md5/sha 是真实可用的，file 包通过 math 复用 CRC/MD5、却自带一份 SHA-256**。`hardware`/`sensor`/`data`/`database`/`sql` 五包大部分是命名与生成壳，真正可执行的只有 10 个文件（hardware）、`my_sql`+`stock_db`（MySQL）与 `file`/`path`/`uri`。

## 2. 实测统计（物理行，含 Makefile/`_action.i`）

| 包 | 文件 | 物理行 | >40 行“实文件” | 命令对象（deal_cmd） | 动作值 / 命令词 | 判定 |
| --- | --- | --- | --- | --- | --- | --- |
| `src/hardware` | 51 | 2,634 | 10 | 仅 `Ccmos` | 7 动作 / 20 词 | 外壳多，真实只有 io/cmos/gpio 接口/PCI 查表 |
| `src/sensor` | 181 | 4,455 | 0 | 无 | 无动作表 | **100% 生成壳** |
| `src/data` | 3 | 1,690 | 2 | 无 | 无 | 内存值模型，无持久化 |
| `src/database` | 3 | 70 | 0 | 无 | 无 | **纯壳**，无抽象层实现 |
| `src/my_sql` | 5 | 792 | 3 | `Cmy_sql` | 12 动作 / 12 词 | 真实 MySQL C-API 适配器 |
| `src/sql` | 371 | 5,385 | 0 | 无 | 185 个词类 | SQL 关键字词典，不是数据库 |
| `src/stock` | 9 | 1,987 | 6 | `Cstock_db` | 37 动作 / 37 词 | 真实但硬编码 `stock` 库的 SQL 脚本 |
| `src/ctime` | 25 | 657 | 2 | 无 | 10 包装类 | libc 薄包装（原生对比已验证） |
| `src/math` | 139 | 6,210 | 46 | 无 | 64 个全局对象 | C 数学包装 + CRC/MD5/SHA；RSA 空壳 |
| `src/file` | 17 | 3,583 | 11 | `Cfile` | 72 动作 / 72 词 | 真实，worker 分层 |
| `src/path` | 12 | 4,373 | 11 | `Cpath` | 64 / 81 词 | 真实，10 轮验证 |
| `src/uri` | 12 | 1,824 | 7 | `Curi` | 9 / 15 词 | 真实 RFC 3986 实现 |

旁证：`src/public/sql.h:19-33` 是 `Csql` 基类；`src/os/os.h:8,23` 直接 `#include <mysql.h>`；产品 VS 工程 `winIwant/winIwant/winIwant.vcxproj:521,561,562,671,686,2062,2090,2104,2197,2384,2820,3161,3213` 实际编译 ctime/database/data/cmos/register_hw/crc/md5/sha/my_sql/path/sensor/stock_db/uri，并在 `:91` 加 `mysql-connector-c/include`；`src/time` 在 `:3205-3208` 参与编译。

## 3. 关键类与结构

| 类/结构（声明处） | 职责 | 关键点 |
| --- | --- | --- |
| `hardware_register`（`src/hardware/register_hw.h:64-83`） | 一条寄存器访问描述 | 16 字段：type/mode/address/and_data/or_data/read_data/write_data/read_back/delay/input/output/function/func_ret/ret/func_disable/timeline |
| `hw_reg_addr_type`（`register_hw.h:27-53`） | 24 种地址类型 | none/io/mmio/memory/cpu_msr/cpu/pci/acpi/hdd/audio/ec/bmc/sio/cpld/fpga/me/network/gpu/i2c/usb/serial/gpio/can/cmos |
| `hw_reg_access_mode`（`register_hw.h:55-61`） | 4 种位宽 | byte/word/dword/qword |
| `Chardware_rw`（`register_hw.h:86-104`） | 访问后端的虚接口 | 只存 `hw_addr_type`；8 个虚 read/write + `delay`，默认实现全部报错 |
| `Cregister_hw`（`register_hw.h:106-135`） | 寄存器执行器 | `hw_rw` 后端指针 + 4KiB 共享 `hw_reg_buf`（`:110`）；read/write/read_write/write_read/execute/reset/time_action |
| `Cio`（`src/hardware/io.h:12-29`） | x86 端口 I/O 静态函数 | 8 个按位宽 read/write 重载 + ISA index/data 两式（`:27-28`） |
| `CioHwRw`（`io.h:31-47`） | io 型后端 | 唯一 `Chardware_rw` 实现，`hw_addr_type=io`（`io.cpp:128`） |
| `Ccmos`（`src/hardware/cmos.h:27-52`） | CMOS/RTC 命令对象 | read/write/and/or/rw/dump/chksum + `deal_cmd`；索引 0x70/0x71、扩展 0x72/0x73（`cmos.h:7-12`） |
| `Cgpio`（`gpio.h:7-35`） | GPIO 抽象 | 22 个虚接口，实现全部 `OUT_ERROR; return -1`（`gpio.cpp:19-149`） |
| `Cpcie_class_code`（`pcie_class_code.h:18-28`） | PCI class code 查表 | 表 `pcie_class_code.cpp:4-199` 按 PCI Code and ID Assignment Spec 1.12；文件为 GBK 编码 |
| `Csensor`（`sensor.h:7-14`） | 传感器基类壳 | 仅 name/alias/my_size；另有 86 个 `sensor_*.h` 同类壳（87 个类） |
| `Udata`/`CdataTypeToken`（`data.h:88-587`） | 32 种类型的联合值模型 | `u_data` union（`data.h:17-51`）、`UdataType` 32 值（`:53-86`）、按类型 set/get/cmp/and/or + C 运算符重载 |
| `Csql`（`src/public/sql.h:19-33`） | SQL 命令基类字段 | `SqlOperate` 状态、db/tab/field/sql 指针、4KiB `sql_buf`（`public/sql.cpp:14` 经 `Object::allot`） |
| `Cmy_sql`（`my_sql.h:8-62`） | MySQL 客户端封装 | MYSQL/MYSQL_RES/MYSQL_ROW + connect/query/get/execute/建库表/uuid 校验 |
| `Cstock_db`（`stock_db.h:8-131`） | 股票 SQL 驱动器 | 持有 `Cmy_sql*`，37 个动作，生成 `stock.ID/stock.dir/<tab>` 的 SQL |
| `Cfile` + 6 worker（`file.h:16-93`） | 文件命令对象 + worker | `Cfile : CmyMemory`；worker：CfileMeta/CfileText/CfileDir/CfileHash/CfilePath/CfileAllot |
| `Cpath`（`path.h:11-69`） | 路径命令对象 | 路径代数 +/=/-、list、64 个动作；worker：CpathParse/CpathUrl/CpathMatch/CpathFs |
| `Curi`（`uri.h:22-100`） | RFC 3986 命令对象 | 7 组件 + 空组件标志、parse/build/normalize/resolve；worker：CuriCodec/CuriQuery；Curl 兼容壳（`url.h:12`） |

## 4. 硬件寄存器访问模型（本层核心）

```text
hardware_register[] 表（type/mode/addr/and/or/function/timeline）
   │  Cregister_hw::execute(hw_reg)  register_hw.cpp:234
   ▼
[1] and/or 位修改：read → write（:237-245）        [4] read_back 回读（:261-265）
[2] delay：hw_rw->delay / Object::delay（:247-251） [5] timeline → time_action（:268-272，未实现）
[3] function 回调：execute(func,input,output)（:254-258）
   │ read/write 按 mode 分派（register_hw.cpp:123-145）
   ▼
Chardware_rw 虚接口 ── 唯一实现 CioHwRw（io.cpp:125-206）
   │ Cio::read/write 静态重载（io.cpp:25-123）
   ▼
inb/inw/inl/outb/outw/outl（仅 #if LINUX_OS；Windows 下为空函数体仍 return 0）
```

- 设计容量：24 种 `hw_reg_addr_type`、4 种位宽、and/or 位运算、函数回调、回读、延迟、timeline 钩子；范例表 `io_register_tab` 见 `register_hw.cpp:309-312`（基址 0x500）。
- **实际只实现 io 型**：`Chardware_rw::word_read` 仅有 io/memory/mmio/pci/cpu_msr/cpu 的 `switch` 占位（`register_hw.cpp:61-84`），其余 read/write 直接 `ERROR_EXIT`/`OUT_ERROR`（`:42-120`）。`mmio`/`pci`/`memory`/`cpu*` 没有 `mmap`/`/dev/mem`/MSR 指令实现——全 `src` grep 无 `mmap|/dev/mem|__readmsr|__write_msr`。
- CMOS 是唯一的硬件命令对象（Linux 下有真实 inb/outb，Windows 下空转返回 0）：`Ccmos::read/write`（`cmos.cpp:36-56`）→ `Cio::read(index_port,index,data_port)`（`io.cpp:107-114`）→ `outb/inb`；`deal_cmd` 六步见 `cmos.cpp:212-246`，动作表 `cmos_action.i:8-41`（7 个动作分组、20 个命令词、含锚点）。
- 其它总线的“实现”都是壳：GPIO 22 个虚接口全 -1（`gpio.cpp:19-149`）；`Cpcie`/`Ci2c`/`Cusb`/`Cblock_dev`/`Ccpu`/`Cmemory`/`Cnetwork`/`Cdriver`/`Cprotocol`/`Cpin`/`Cclock_tree`/`Cvoltage*`/`Creset*`/`Cpower_tree` 均只有 name/alias/my_init 与测试 main。
- `Cregister_hw` 不是命令对象（无动作表/`deal_cmd`）；`CioHwRw` 在 `src` 与 `winIwant` 中均无实例化点（grep 无命中），因此寄存器模型目前只有“可编译的骨架”，无产品调用方。
- 静态检查（本次临时桩编译）：`register_hw.cpp`/`io.cpp`/`cmos.cpp`/`gpio.cpp` 0 error，2 warning：`register_hw.cpp:242` 的 `a & b | c` 括号告警、`cmos_action.i:38` 锚点行缺字段初始化；Windows 空跑 `Cio::read` 返回 0 但 data 未变、`Ccmos::read` 返回 0（假成功），`Cgpio::get_level` 返回 -1。

三域关系（采集/控制 → 值模型 → 落点/时间）：

```text
采集/控制域                              值/对象域                     存储与基础域
Ccmos ───────────────┐
Cregister_hw → Chardware_rw → Cio ─┤→ Udata（32 类型, data.h:97）─┬→ 文件：src/file（Cfile+6 worker）
Cgpio/Cpcie/…（壳）  ┘   Object 内嵌 5 个 Udata（object.h:150）  ├→ 校验：src/math crc/md5/sha；fileHash sha256
sensor_*（87 壳，未接硬件）                                        ├→ DB：src/my_sql → MySQL（stock 脚本层）
                                                                   └→ 时间：src/ctime（10 包装）/ src/time Ctimeline
```


## 5. 数据落点：内存 / 文件 / MySQL（无 SQLite）

- **内存值模型（`src/data`）**：`Udata` 用 32 种基本类型 union + `len` 表达任意值（`data.h:17-51,97-587`）；`runme` 以字符串 `set/get/cmp/and/or/not` 分派（`data.cpp:71-80`）；`CdataTypeToken::isme` 用正则式 token 表识别 C 类型名（`data.cpp:4-59`，如 `unsigned[ \t]char`），面向代码生成/解析。`Object` 内嵌 5 个 `Udata` 槽（`src/object/object.h:150-152,181-183`），因此整个对象宇宙共享该值模型；**data 包自身不落盘、不连库**，`CdataTypeToken` 在 `src` 内无外部调用者（grep 仅 data.cpp/data.h）。
- **文件（`src/file`）**：`Cfile : CmyMemory`（`file.h:16`），读入内存 `f_read`（`file.cpp:191`），原子写 `f_write_atomic`（`:663` 同目录临时文件 + rename），72 行动作表（`file_action.i`，检查器输出 73 枚举/72 行/72 派发）；worker 分派集中在 `file.cpp:794-874`。校验工具链：`checksum` 累加和（`:236-249`）、`crc` 调 `Ccrc`（`:257-279`）、`md5` 调 `Cmd5`（`:287-296`）、`sha256` 走自带 `CfileHash`（`:851`）。
- **MySQL（唯一数据库后端）**：`Csql` 持 4KiB `sql_buf`（`public/sql.cpp:3-20`）与操作状态；`Cmy_sql` 直接调 libmysqlclient：`mysql_init/mysql_real_connect`（`my_sql.cpp:73-97`）、`mysql_query`（`:106-116`）、`mysql_fetch_row/lengths` 逐行回调 `o->execute(row,&num_fields,&lengths)`（`:181-209`），`execute(sql,Object*)` 负责连接/查询/结果回调（`:257-273`）。默认 `MYSQL_LIB_SUPPORT=1`（`:10-11`），置 0 时全部返回 -1/空可编译但不工作。
- **MySQL 表模型**：`CREATE_TAB` 是一张通用“object+unique data”表，含 uuid/time/type/object/value/digital/text/`memory LONGBLOB`/priority/status/关系字段（node/parents/depend/feedback/ext_*/task/plan/event/timeline/location 等，`my_sql_action.h:53-101`），另有 CREATE/DROP/ALTER/SELECT/SHOW 宏族（`:35-52`）。
- **`src/stock` 是 MySQL 的“脚本层”**：`Cstock_db` 用 `sprintf` 拼 SQL 后 `Cmy_sql::execute`（`stock_db.cpp:29-121`，更多 `:900-947`），库名硬编码 `stock.ID`/`stock.dir`（`stock_db_action.h:63-72,74,80`）；37 行动作表（数据行 `stock_db_action.i:132-168`，锚点 `:170`）+ 5 组 `ActionInfo` 步骤脚本（`:7-128`，`calculate_dir` 一组即 40+ 条 UPDATE `:27-113`）；MA/AVG/涨跌幅全部在 SQL 表达式里算（`stock_db_action.h:100-107`），不走 C++ `src/math`。
- **`src/database` 与 `src/sql` 不是存储**：`database` 仅 `Cdatabase` 壳（`database.cpp:2-12`、`database.h:7-12`）；`sql` 是 185 个 SQL 关键字词类（每个 12–13 行，例 `sql_ADD.cpp:1-12`），只提供 `Csql_*` 命名与注册，无解析/执行。真正的 SQL 基类在 `src/public/sql.h:19`。
- **SQLite 不存在于 C++ 源码**：`src` 内 0 处 sqlite 引用；只有 AI 工具做离线模拟（`ai/code-package/tools/sqlite_sim.py:3-8` 明说是 MySQL schema 的仿真），真实 MySQL 冒烟工具在无客户端时跳过（`ai/code-package/tools/mysql_smoke.py:3-26`）。`src/code` 的 MySQL 源仍是 TODO（`code_store.h:9-11`，`code_store.cpp:351` 打印 `not_configured`）。

## 6. 时间与算法基础

- **`src/ctime`（10 个包装类）**：asctime/clock/ctime/difftime/gmtime/localtime/mktime/strftime/time + timespec_get，全局对象见 `ctime_g_code.i:5-14`；每个 `*_c` 一行转调 libc（`ctime.cpp:20-23`、`time.cpp:19-22`）；`timespec_get` 用 `std::chrono` 实现以规避工具链缺 C11 符号（`timespec_get.cpp:3,26-33`）；`Cctime::add_global_objects` 注册 10 对象（`ctime.cpp:25-28`）。
- **`src/ctime` vs `src/time`**：`src/time` 才是 `Ctimeline`/`TimePoint`（`src/time/timepoint.cpp` 的 `now/adjust_status`，VS 工程 `winIwant.vcxproj:3205-3208` 实际编译 time 包）。`hardware_register.timeline` 的注释正是指向 `Ctimeline`（`register_hw.h:82`），但 `Cregister_hw::time_action` 是空实现（`register_hw.cpp:290-298`）——**硬件定时/时序链未接通**。
- **`src/math`（真实算法层）**：64 个全局对象（`math_g_code.i:5-68`）、46 个 >40 行文件。CRC 21 种（`crc.h:16-36`；`crc32` 0xEDB88320 反射实现 `crc.cpp:575-590`，`crc16_modbus` `:412`）；MD5 流式 + str/file 接口（`md5.cpp:141-208`；`md5.h:61-72`）；SHA224/256/384/512（`sha.cpp:456-865`）；`Crsa` 只是 31 行空壳（`rsa.cpp`）。`Ccrc::execute` 以函数名分派 21 种 CRC（`crc.cpp:20-49`），`Cfile::crc` 依赖它（`file.cpp:257-279`）。
- **重复实现警告**：`src/file/fileHash.cpp:24-179` 另写了一份独立 SHA-256（不调用 `src/math/sha.cpp`），两处实现均通过同一 `abc` 向量（见 §10），但长期存在漂移风险；`fileHash.cpp:181-216` 的 `sha256`/`verify` 是 `file` 包 sha256/verify 动作的唯一实现。

## 7. 依赖关系（经 include 实测）

```text
object/object.h ──include──► data/data.h（值模型）、action/action_type.h（动作契约）   object.h:25-26
  ├─ hardware/*  → object（25 个文件仅此一条跨包边）；hardware 内部 io→register_hw、cmos→io
  ├─ sensor/*    → object；data/database/sql → object（纯壳）
  ├─ ctime/*     → object；Cctime::add_global_objects → ctime_add_objects
  ├─ math/*      → object；math::sum.cpp → file/file.h（1 条回边）
  ├─ file/*      → math（crc/md5）、path、memory、algorithm、text、output、action   file.cpp:7-12; file.h:4-6
  ├─ path/*      → uri（path_url.cpp:3-4）、os、object、action
  ├─ uri/*       → object、action（不依赖 socket）
  ├─ public/sql.h→ os/os.h → <mysql.h>；my_sql → public/sql、action
  └─ stock_db → my_sql；stock_question → file + stock_db   stock_db.h:4; stock_question.h:49-51
```

- 上层链路实例：`stock_question.h:49-56`（`Cquestion : Cstock_db` + file）→ `stock_db.h:4`（my_sql）→ `my_sql.h:4`（public/sql）→ `public/sql.h:5`（os）→ `os/os.h:8,23`（mysql.h）；`file.cpp:9-11`（math/crc.h、math/md5.h、path/path.h）→ `path_url.cpp:3-4`（uri）。
- 代码生成侧：`batch/hardware.bat:1-20`、`batch/sensor.bat`、`batch/cmos.bat` 等用 `code class`/`code main create_main` 生成这些 18–31 行壳；聚合头 `src/all/all_h_include.h` 由 `batch/build-all_h_include.bat:6-28` 合成；全局对象表 `src/global/g_code.i:8,44,46,51,54,60,62,72`（ctime/math/my_sql/path/register/sql/stock_db/uri）与 `g_code_func.i:75-82`（C 库包加载）；**hardware/sensor/data 不在全局注册表**（g_code.i 无对应 `g_hardware`/`g_sensor`/`g_data`）。

## 8. 空壳 / 未实现 / 已知缺陷

| 项 | 证据 | 影响 |
| --- | --- | --- |
| hardware 41/51 文件 ≤40 行（40 个源码壳 + Makefile） | `src/hardware/*.cpp` 多数 31 行（name/alias+main） | 总线/设备/驱动/电源/复位/时钟仅命名 |
| MMIO/PCI/MSR/CPU 后端缺失 | `register_hw.cpp:61-84` 占位 switch；全 `src` 无 mmap/MSR | `hw_reg_addr_type` 24 值中 20+ 不可用 |
| GPIO 全 -1 | `gpio.cpp:19-149` 每个方法 `OUT_ERROR; return -1` | 上层无法读写引脚 |
| sensor 全壳 | 86 个 `sensor_*.h:6-14` 仅 name/alias；无动作表 | 传感器无采样/标定/校准实现 |
| CMOS 在 Windows 假成功 | `io.cpp:25-123` 函数体在 `#if LINUX_OS` 外为空并 `return 0` | Windows 下配置读写静默无效（本次空跑 `data` 未变而返回 0） |
| `time_action` 空实现 | `register_hw.cpp:290-298` | 硬件 timeline/延时链断 |
| database 壳 | `database.cpp:2-12` | 无数据库抽象/迁移层 |
| sql 词类无行为 | `sql_ADD.cpp:1-12` | 不解析 SQL；`Csql` 基类在 public |
| stock 规则硬编码 | `stock_db_action.h:63-125` 固定 `stock` 库名与表结构 | 只能用于该库；拼串无转义（`sprintf(%s)`），SQL 注入风险 |
| Cmy_sql 构造不初始化 | `MYSQL_INIT_IN_CONSTRUCTOR=0`（`my_sql.cpp:14-20`），`connect()` 懒初始化（`:78-87`）；`deal_cmd` 传的 `argv[2]` 是密码（`:543`） | 密码出现在命令行；未连接时动作返回 >0 |
| 重复 SHA-256 | `fileHash.cpp:24-179` vs `math/sha.cpp` | 维护双份实现 |
| 锚点/括号告警 | `cmos_action.i:38`、`register_hw.cpp:242` | 仅 warning，语义按 C++ 优先级为 `(a&b)|c`（正确但可读性差） |

## 9. 对代码生成 / 上层包的接口

1. **动作表契约**：`ACTION_T` 是 `unsigned long long`（`action/action_type.h:4`），动作值是 `BITn`（例 `uri_action.h:19-30`），`Action{action_class,t,relation,action,name,help}`（`action_type.h:36-45`），表尾必须全零锚点（`cmos_action.i:37-39`、`uri_action.i:25-27`），`<PKG>_ACTION_COUNT` 计入锚点。
2. **命令对象契约**：唯一 `deal_cmd` 六步（`file.cpp:1227-1262`、`my_sql.cpp:517-548`、`cmos.cpp:212-246`），返回 `set_main_ret`（`src/object/object.h:317`）；`silent` 控制打印（`src/object/object.h:183`）；CLI 参数槽沿用 `s_offset/s_size/s_data/s_time/recursive`（`file.h:27-34`）。
3. **类注册**：`REGISTER_OBJECT_CLASS` 生成“按名构造”工厂（`object/object_def.h:25-27`），被 cmos/my_sql/stock_db/crc/md5/sha 使用（如 `cmos.cpp:4`、`crc.cpp:2`）；`Cmath::add_global_objects`→`math_add_objects` 注册 64 个算法对象（`math_g_code_func.i:3-68`）；`Cctime::add_global_objects` 注册 10 个时间对象（`ctime.cpp:25-28`）。
4. **代码生成输入**：`batch/*.bat` 是生成清单（`batch/hardware.bat:1-20`、`batch/sensor.bat` 的 `code class sensor_*`），产物即统计表里的壳；`src/all/all_h_include.h` 与 `src/global/g_code.i` 是聚合头/全局对象的生成目标（`batch/build-all_h_include.bat:6-28`）。
5. **上层可用接口**：BSP/驱动可用 `hardware_register` + `Cregister_hw::execute` + `Chardware_rw` 子类（需自写后端）；持久化用 `Cmy_sql::execute(sql,Object*)` + 行回调（stock 是范例）；校验用 `Ccrc`/`Cmd5`/`CfileHash`；时间用 10 个 ctime 包装；路径/URI 用 `Cpath`/`Curi`（file/path/uri 是已验证可复用的三个真实命令对象）。

## 10. 验证证据（本次实跑/实编）

| 对象 | 命令/证据 | 结果 |
| --- | --- | --- |
| file 包 | `ai/file-class/validation/smoke.ps1`、`security.ps1`、`file_action_check.py` | pass=60 fail=0、security 12/0、枚举 73/表 72/派发 72 errors=0 |
| path 包 | `ai/path-class/validation/smoke.py`、`actions_check.py` | `SMOKE pass=506 fail=0`；`actions=64 words=81 errors=0`（README 记 492，本次 506） |
| uri（含 socket/http/ftp/smtp） | `ai/net-class/validation/smoke.py`、`actions_check.py` | `SMOKE pass=36 fail=0`；actions_check ok packages=4 |
| ctime | `ai/cstdio-class/validation/cstd_all_test.exe`（原生对比 harness） | `CSTD pass=47 fail=0`；ctime 断言 `harness_all.cpp:195-256,349-354` |
| math CRC/MD5/SHA | 本次临时桩编译（zig clang，`%TEMP%\iwant-hw-study`）+ 已知向量 | `CRYPTO pass=6 fail=0`：crc32("123456789")=cbf43926、crc16_modbus=4b37、md5/sha256/sha512("abc") 全对 |
| fileHash SHA-256 | 同上临时桩，对 "abc" 文件调用 `CfileHash::sha256_hex` | `FILEHASH pass=1 fail=0`（与 math/sha 同向量一致） |
| hardware 核心 | 同上临时桩编译 register_hw/io/cmos/gpio，Windows 空跑 | 0 error、2 warning；io/cmos 返回 0 但未写硬件；gpio 返回 -1 |
| 静态调用图 | `ai/callgraph/stats.json`、`modules-md/{hardware,sensor,data,my_sql,stock}.md` | hardware 出边 19/入边 0；sensor 出/入 0；data 出/入 0；my_sql 入 108（stock 106）；stock 出 127 |

## 11. 未确认 / 不在本次范围

- Linux 真实端口 I/O 与 `iopl(3)`（`io.cpp:14`）需 root + 实机，本次未测；Windows 下“返回 0 但未访问硬件”是源码事实；是否有产品依赖该行为**未确认**。
- MySQL 往返：`my_sql`/`stock_db` 未编译（本机无 MySQL 客户端库运行时；仅 VS 工程声明 include），`ai/code-package/tools/mysql_smoke.py` 存在但未运行；表结构是否符合本仓库 `stock` 数据**未确认**。
- MMIO/PCI/MSR 后端在私有分支/产品工程是否存在：`src` 与 `winIwant` 均无命中，**未确认**外部实现。
- 文档口径冲突：AGENTS.md 记 file 包 8 类，源码实测 7 个 class（Cfile+6 worker）；`ai/modules/hardware.md` 记 49 文件/2562 行 vs 实测 51/2634；`ai/path-class/README.md` 记 smoke 492 vs 本次 506。以源码/本次运行为准，差异**未逐项溯源**。
- `src/sensor` 有 6 个只有 cpp 无 h 的残留（air_pressure/blood_pressure/water_pressure/count/horizontal/pressure，只含测试 main 无类定义），是否为生成中断痕迹**未确认**。

## 12. 复现命令（本次实际执行）

```powershell
powershell -File ai\file-class\validation\smoke.ps1        # pass=60 fail=0
powershell -File ai\file-class\validation\security.ps1     # pass=12 fail=0
python ai\file-class\tools\file_action_check.py            # 73/72/72 errors=0
python ai\path-class\validation\smoke.py                   # SMOKE pass=506 fail=0
python ai\path-class\validation\actions_check.py           # actions=64 words=81
python ai\net-class\validation\smoke.py                    # SMOKE pass=36 fail=0
ai\cstdio-class\validation\cstd_all_test.exe               # CSTD pass=47 fail=0
# 临时桩（%TEMP%\iwant-hw-study，未写入 src）：
# zig c++ -std=c++11 -DWINDOWS_OS=1 -DLINUX_OS=0 -I <stub> -I E:\github\iwant\src \
#   crypto_test.cpp src\math\crc.cpp src\math\md5.cpp src\math\sha.cpp   → CRYPTO pass=6 fail=0
#   filehash_test.cpp src\file\fileHash.cpp                              → FILEHASH pass=1 fail=0
#   hw_smoke.cpp src\hardware\{register_hw,io,cmos,gpio}.cpp             → 0 error（2 warning）
```
