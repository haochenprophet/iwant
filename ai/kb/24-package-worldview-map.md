# 24 101 包的世界观地图：从"造物"到"名册"

> 依据：`ai/kb/05-modules.md`（逐包实测规模）、`ai/kb/22-iwant-thought-system.md`（作者思维体系）、
> 本次深读 `object/code/class/main/build/make/global/template/keywords/instruction/operator/file/text/path/socket/http/...` 的结果。
> 本文回答一个问题：**作者不是按"功能模块"分目录，而是按"世界如何构成"分目录。**

---

## 1. 一句话结论

全库 101 个包不是"工具库集合"，而是一张**按存在层级展开的世界地图**：

```
造物层（谁生成世界）→ 语词层（世界有哪些词）→ 语法层（词如何组合）
        → 器官层（世界如何感知/记忆/行动）→ 名册层（世界有哪些具体事物）
```

目录即本体：包 = 存在域，文件 = 实体，类 = 名词，动作表 = 该域允许的行为。

---

## 2. 五界与代表包

### 2.1 造物界：元层（谁生成世界）

| 包 | 规模（约） | 在世界观中的角色 |
| --- | ---: | --- |
| `object` | 6 文件 / 2,200 行 | 唯一根 `Object`；身份、时空、家族、记忆、动作位 |
| `class` | 2 文件 | 用 `[tag]` 模板生成"类"（造物之手） |
| `code` | 多文件 | 扫描目录生成 `g_code.i`/`addMe`，把世界装订进注册表 |
| `main` | 2 文件 | 生成入口类 |
| `build` / `make` | 各 2 文件 | 构建与 Makefile 的"声明"（未完全实现） |
| `global` | 生成物 | 全局 62 个对象的注册表 |
| `template` / `syntax` / `symbol` | 小包 | 模板字符串、语法占位、符号表 |

**世界观**：世界不是被写出来的，是被**生成**出来的；生成器先生成自己的注册表，再生成万物（衔尾蛇）。

### 2.2 语词界：词法宇宙（世界有哪些词）

| 包 | 类数 | 角色 |
| --- | ---: | --- |
| `instruction` | 951 | x86 汇编指令名词表（无操作码） |
| `keywords` | 262 | C/C++/Python/Java 关键字（一词一类） |
| `operator` | 77 | 运算符（带优先级/结合性） |
| `cstdio` / `cstdlib` / `ctime` / `ctype` / `math` | 196 | C 库函数对象化（`_c` 包装） |
| `sql` | 185 | SQL 关键字（`SELECT/WHERE/...`） |
| `dictionary` | 少量 | 自然语言词条（空壳） |

**世界观**：语言本身就是世界的一部分；**先有词，后有句，再有行为**。
全库 1,475 个词条类中约 1,396 个只有 `name/alias`——词法宇宙已铺开，语义引擎尚未消费。

### 2.3 语法层：词如何组合

`template`（模板替换）、`syntax`（语法占位）、`symbol`（符号）、`bit`（位运算/`BIT0..BIT63`）、
`data`（`Udata` 万能联合体）、`action`（15 种关系 + `ACTION_T`）。

**世界观**：组合规则 = 模板 + 位掩码 + 关系算子；`[tag]` 是"名字的洞"，`BITn` 是"状态的爻"。
`doc/tree/taiji-tree.jpg` 把太极→阴阳→四象→八卦标成二进制 0/1/10/11/100..111，正是位掩码的图示。

### 2.4 器官层：世界如何感知/记忆/行动

| 器官 | 包 | 角色 |
| --- | --- | --- |
| 眼/鼻/口 | `input`（InputType 含 eye/nose/mouth/file/sql/xml） | 感官槽 |
| 手 | `file` / `text` / `path` / `string` | 读写、切分、路径、字符串 |
| 记忆 | `memory` / `time` / `uuid` / `stock` | 地址、时间轴、身份、存储 |
| 神经 | `socket` / `http` / `smtp` / `ftp` / `openssl` | 通信 |
| 语言器官 | `cstdio`/`cstdlib`/… | libc 词表 |
| 输出 | `output` / `message` / `error` / `debug` | 表达与报错 |
| 调度 | `task` / `control` / `plan` / `status` | 任务/控制/计划（多为空壳） |

**世界观**：对象是一具"长着眼睛、鼻子、嘴巴的身体"；I/O 不是系统调用，是对象的官能。

### 2.5 名册层：世界有哪些具体事物

领域包按规模从大到小：`security`(181) · `satellite`(168) · `car`(163) · `ocean`(96) · `sensor`(87) ·
`radar`(58) · `spaceport`(57) · `home`(54) · `earth`(50) · `warship`(44 文件/22 类) · `rocket`(19) ·
`mars`(16) · `airplane`(24) · `life`(27) · `money`(22) · `hardware`(28) · `materiel`(38) · `deploy`(40) ·
`company`/`organization`/`power`/`engine`/`collect`/`stratagem`/`recognition`/`plan`/`status`/`step`/`block`/`wait`/`warning`/`die`/`locate` 等。

**世界观**：现实名词一律变成类；部件不继承母体（`car_battery : public Object`），
用命名前缀（`mars_weather`、`ocean_ultrasonic_radar`）表达"属于"，用 `family` 表达"群"。

---

## 3. 三条生成链（词 → 类 → 世界）

```
① 词表      batch/mars.bat：16 条 code class + 16 条 code main
              ↓
② 造类      src/code/code.cpp：把词填进 CLASS_H_TEMP/CLASS_CPP_TEMP，写 .h/.cpp
              ↓
③ 装配      src/class/class.cpp + src/code/code.cpp：生成 g_code.i / addMe 行
              ↓
④ 注册      src/global/g_code_func.i：62 个全局对象 addMe 进 family
              ↓
⑤ 编译面    batch/build-all_h_include.bat → all/all_h_include.h（3,072 行）
              ↓
⑥ 命令      <pkg>_action.i + deal_cmd 六步 → 命令行可调用
```

实测：`mars` 16 个头文件全部由 `batch/mars.bat:1-32` 生成（`all_h_include.h:1825-1840` 恰 16 个）；
`warship` 44 文件/22 类；`car` 163 类。**类不是手写的，是词表被程序落盘的结果。**

---

## 4. 世界地图的未闭合处（诚实清单）

| 断点 | 证据 | 后果 |
| --- | --- | --- |
| 域包未入网 | 只有 7 个包（cstdio/cstdlib/ctime/ctype/math/message/operator）有 `*_g_code_func.i`；mars/ocean/car 无 | 名册层大量类停留在"编译进头文件"，命令行不可达 |
| 编译面 ≠ 运行面 | `all_h_include.h` 3,072 行；`g_code.i` 只挂 62 个对象 | "世界被编译进来"但多数未"活着" |
| 生成物被手改 | `home.cpp` 只有构造器；`company/organization` 头缺 `my_size`；`batch/build-all_h_include.bat:28` 把 `dir_tree.log` 误写 | 模板与源码漂移，自举链不干净 |
| 词条无行为 | 1,396/1,475 词条类只有 name/alias；951 指令无操作码；`Ctimetree` 空壳 | 语词层没有解释器 |
| `src/Makefile` 只编 12 个包 | `ai/kb/05-modules.md:132-135` | 真实可运行面远小于目录面 |

---

## 5. 如何按这张地图行动

### 5.1 找东西

- 找"某个现实名词"：先看 `ai/kb/05-modules.md` 的规模表 → 进 `src/<pkg>/` → 看 `n_<pkg>` 与 `C<word>`。
- 找"某个能力"：先看器官层（file/text/path/…）→ 再看 `_action.i` 与 `deal_cmd`。
- 找"某个词法"：`keywords/instruction/sql/operator` 一词一文件。

### 5.2 新增一个域包（六步，已被验证）

1. 写词表：`batch/<domain>.bat`（`code class <词>` + `code main <词>`）。
2. 生成：跑 `[tag]` 模板，得到 `src/<domain>/*.h/.cpp`。
3. 建模：给类加字段（优先复用 `Osetting` 的时空/关系槽）与 `my_size`。
4. 定行为：`<domain>_action.h/.i` + `do_action` 分支（用 `BITn`，别混序号）。
5. 入网：生成 `<domain>_g_code_func.i`，登记进 `g_code_func.i`。
6. 验证：编译 0 warning；至少 6 场景（正常/缺参/不存在/越界/并发/权限）。

### 5.3 读代码的顺序

```
README.md → doc/think.txt → ai/kb/22（思维体系）→ ai/kb/24（本图）
→ ai/kb/05（包地图）→ src/object/object.h（根）→ 目标包的 _action.i → deal_cmd
```

---

## 6. 一句话记住每一界

| 界 | 一句话 | 证据入口 |
| --- | --- | --- |
| 造物界 | 程序会造类、造源码、造注册表——世界自举 | `src/class/class.cpp:40-49`、`src/code/code.cpp:61-91` |
| 语词界 | 先给万物命名，行为慢慢补 | `src/keywords/`、`src/instruction/` |
| 语法层 | `[tag]` 是名字的洞，`BITn` 是状态的爻 | `src/template/temp_def.h:7-10`、`src/bit/bits_def.h` |
| 器官层 | I/O 是对象的官能，不是外部调用 | `src/input/input.h`、`src/file/` |
| 名册层 | 现实名词一人一个类，群靠 `family` | `src/mars/`、`src/car/`、`src/object/object.h:222` |

> 读到这里再回看 `doc/think.txt`："I am Object / I am everything" 不是诗，是**基类与注册表的规格说明**。
