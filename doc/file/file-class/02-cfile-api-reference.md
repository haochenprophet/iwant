# 02 `Cfile` API 全参考（草稿）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/02-cfile-api-reference.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 定位：`src/file/` 的逐函数 API 契约。事实基线为 `ai/file-class/_brief.md` 第 1 节；本文所有行号均按 `src/file/file.h`（85 行）、`src/file/file.cpp`（834 行）实读核对，跨包引用标注文件与行号。
> 阅读约定：`f_read` 等名字不带 `Cfile::` 前缀时均指文件包内的成员；`argv[1]=动作词` 口径沿用 brief 1.4；返回码语义用 `<0 失败/==0 成功/>0 结果值`（brief 1.6），file 包大量违反该约定，本文在「返回值语义」处逐条标出。
> 计数口径：`file.h` 共 **54** 条函数声明（3 构造/析构 + **51** 个成员函数），`file.cpp` 共 **56** 个定义点（51 个成员函数中 `merge` 因平台宏有两个定义点，另加 `main`）。task-2 与 brief 写的「39 个成员函数定义 / 44 个声明」与实读不符，见 §7。

---

## 1. 类骨架

### 1.1 继承与命名

| 项 | 事实 | 证据 |
| --- | --- | --- |
| 继承链 | `Cfile : public CmyMemory : public Object : public Osetting` | `file.h:11`、`myMemory.h:16`、`object.h:246`、`object.h:172` |
| 命名空间 | `n_file`，闭合后 `using namespace n_file;` | `file.h:9`、`file.h:82-83` |
| `name` / `alias` | `"Cfile"` / `"file"`（`my_init` 设置） | `file.cpp:13-14` |
| 内存 | 缓冲区由基类 `CmyMemory` 持有：`char* addr; size_t size; int type;`（public），`allot_flag`（private）；`allot()` 用 `new char[size]`，`delete_me()` 用 `delete[]` | `myMemory.h:18-31`、`myMemory.cpp:55`、`myMemory.cpp:76` |
| 同包角色 | `Cfile` 命令对象、`CfileAllot` worker（实际无人调用）、`CfileMem` POD | `fileAllot.h:7-43` |

### 1.2 数据成员

`Cfile` 直接声明的公有数据成员共 **12 个**（`file.h:14-24`，其中 `swap_start, swap_size` 同一行）：

| # | 成员 | 类型 | 声明行 | 初值（`my_init`） | 语义 | 备注 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `f_name` | `string` | 14 | 空 | 目标文件（大多数无参成员函数的数据源） | `set_action_parameter` 无条件 `= argv[2]`（`file.cpp:674`） |
| 2 | `s_output_fname` | `string` | 15 | `"out_file"`（`file.cpp:24`） | 输出文件名 | 与 `CFILE_FILE_OUT="cfile.out"`（`file.h:8`）、`swap` 形参默认 `"out"`（`file.h:75`）三套默认值并存 |
| 3 | `ap_fs` | `std::fstream` | 16 | 未显式初始化 | `f_append` 的持久流，也被 `create` 复用 | 生命周期跨调用，`~Cfile` 才关闭（`file.cpp:41`） |
| 4 | `src_file` | `char*` | 17 | `nullptr` | `swap` 源文件 | 只存 `argv` 指针，不拥有 |
| 5 | `target_file` | `char*` | 18 | `nullptr` | `swap` 目标文件 | 同上 |
| 6 | `fname_left` | `char*` | 19 | `nullptr` | `compare`/`different` 左文件 | 无参版本的唯一数据源 |
| 7 | `fname_right` | `char*` | 20 | `nullptr` | 右文件 | |
| 8 | `diff_file` | `char*` | 21 | `"diff.log"` | diff 输出文件 | 字符串字面量转 `char*` |
| 9 | `crc_func` | `char*` | 22 | `nullptr` | crc 算法名 | 指向 `argv[3]` |
| 10 | `swap_start` | `size_t` | 23 | 0 | swap 起点 | `set_action_parameter` 用 `strtoll` 后强转 `size_t`（`file.cpp:782`） |
| 11 | `swap_size` | `size_t` | 23 | 0 | swap 长度 | 同上；`-1` 经 `size_t` 往返会失真（见 F-03） |
| 12 | `display_type` | `DisplayType` | 24 | `DisplayType::string` | `cat` 显示格式 | 枚举在 `display.h:7-15` |

继承而来的、影响 API 语义的字段（不在 `file.h` 计数内）：

| 来源 | 字段 | 用途 |
| --- | --- | --- |
| `CmyMemory` | `addr`、`size`、`type` | `f_read` 写 `addr`/`size`；`f_write(name)`、`cat`、`checksum`、`crc`、`f_find`、`different` 读它们 |
| `Osetting` | `silent` | 诊断输出门控（`file.cpp:53,103,163,193,247`） |
| `Osetting` | `cmd`（`Ccmd{argc,argv}`） | `do_action`/`func`/`set_action_parameter` 的入参来源 |
| `Osetting` | `action`、`main_return_value` | 动作值与 `main()` 退出码 |
| `Osetting` | `range_start`、`range_amount`（`Udata`） | `cut()`/`cat` 的 start/size 存储 |
| `Osetting` | `before`、`after` | `md5` 前后缀打印字符串 |
| `Osetting` | `error` | `f_read` 读不满时 `error++`（`file.cpp:136`） |

> task-2 描述中的「14 个数据成员」与 `file.h:14-24` 的实读（12 个）不一致；若把继承来的 `addr`/`size`/`type` 也算入则更多。本文按"直接声明 12 个 + 继承"给出。

### 1.3 构造 / 析构 / `my_init`

#### `int Cfile::my_init(void* p)`
- 声明/定义：`file.h:29` / `file.cpp:11-26`
- 前置条件：无；在构造链中由派生类构造函数体再次显式调用。
- 副作用：写 `name/alias`（13-14）、把 `src_file/target_file/fname_left/fname_right/crc_func` 置 `nullptr`（15-18,20）、`diff_file="diff.log"`（19）、`display_type=string`（21）、`swap_start=swap_size=0`（22-23）、`s_output_fname="out_file"`（24）。
- 返回值：恒 `0`。
- 调用者：`Cfile()`（`file.cpp:30`）、`Cfile(char*)`（`file.cpp:35`）。派生类 `Cmain` 的构造函数先跑基类 `Cfile()`（此时虚派发到 `Cfile::my_init`），再由 `Cmain::my_init`（`main.cpp:9-16`）覆盖 `name/alias/temp/s_tag`，**不会**再调 `Cfile::my_init`。
- 陷阱：`my_init` 是虚函数（`object.h:380`），在基类构造期间调用只派发到当前构造层；`Cmain` 的 12 个 `Cfile` 字段仍由 `Cfile::Cfile()` 初始化，属"两段初始化"链，新增字段必须两边都不漏。

#### `Cfile::Cfile()`
- 声明/定义：`file.h:26` / `file.cpp:28-31`
- 前置条件：无。
- 副作用：调 `my_init()`；不分配缓冲区（`addr=nullptr,size=0` 由 `CmyMemory` 构造设置，`myMemory.cpp:11-17`）。
- 返回值：不适用。
- 调用者：`Cfile` 栈对象（`file.cpp:442-443,470-471,599-600`、`replace.cpp:326`、`insert.cpp:163-165` 等）。`Cmain` 的基类构造自动调用。
- 陷阱：无拷贝控制；`Cfile a; Cfile b=a;` 会复制 `addr` 指针（若已 `f_read`）导致 double free（F-15）。

#### `Cfile::Cfile(char* fname)`
- 声明/定义：`file.h:27` / `file.cpp:33-37`
- 前置条件：`fname` 非空且是文件路径。
- 副作用：`my_init()` 后立即 `f_read(fname)`（36）——**构造即读盘**：一次 open/seek/read/close + 一次 `new char[]`。
- 返回值：不适用（`f_read` 失败被丢弃，对象以 `addr=nullptr,size=0` 状态存活）。
- 调用者：`compare`（442-443）、`different`（470-471）、`swap`（599-600）；用户代码。
- 陷阱：构造无失败通道 → 调用方无法区分"空文件"和"打不开"；`fname==nullptr` 时 `ifstream(nullptr)` UB（F-39）。

#### `Cfile::~Cfile()`
- 声明/定义：`file.h:28` / `file.cpp:39-42`
- 前置条件：无。
- 副作用：若 `ap_fs.is_open()` 则 `close()`；**不**释放缓冲区（由 `CmyMemory::~CmyMemory` → `delete_me()` 完成，`myMemory.cpp:28-31`）。
- 返回值：不适用。
- 调用者：所有 `Cfile` 对象析构；作为派生类 `Cmain` 的基类析构。
- 陷阱：`~Cfile`、`~CmyMemory`、`~Object` 均非虚（`file.h:28`、`myMemory.h:27`、`object.h:250`），经 `Object*` 删除 `Cfile` 是 UB（F-15）；析构顺序为 `~Cfile` → `~CmyMemory` → `~Object`，因此 `~Cfile` 时缓冲区仍有效。

---

## 2. 重载决议总表

### 2.1 全量重载清单（`file.h`，按函数名排序）

| 函数名 | 重载数 | 声明行 | 定义行 | 备注 |
| --- | --- | --- | --- | --- |
| `my_init` | 1 | 29 | 11 | 覆盖 `Object::my_init` |
| `Cfile` | 2 | 26,27 | 28,33 | 默认 + 构造即读 |
| `~Cfile` | 1 | 28 | 39 | 非虚 |
| `is_exist` | 2 | 30,31 | 44,57 | `(char*)` / `()` |
| `f_append` | **6** | 32-37 | 63,83,77,89,286,292 | 见 §2.2 |
| `f_size` | 2 | 38,39 | 96,107 | 返回 `size_t`，失败 `-1` |
| `f_read` | 2 | 40,41 | 114,146 | |
| `checksum` | 2 | 42,43 | 152,167 | 返回 `int` 结果值 |
| `crc` | 2 | 44,45 | 173,197 | 单参重载是**算法名**，见 §2.4 |
| `md5` | 2 | 46,47 | 203,214 | |
| `before_md5` | 1 | 48 | 219 | 打印钩子 |
| `after_md5` | 1 | 49 | 227 | 打印钩子 |
| `f_write` | **3** | 50-52 | 513,526,532 | 见 §2.3 |
| `cat` | 1 | 53 | 235 | 三个默认参数 |
| `cut` | 2 | 54,55 | 245,271 | |
| `copy` | 2 | 56,57 | 276,281 | 内部都是 `cut` |
| `f_find` | 2 | 58,59 | 297,310 | |
| `find` | 1 | 61 | 315 | |
| `list` | 1 | 60 | 324 | `find` 的别名 |
| `find_relpace` | 1 | 62 | 329 | 拼写错误（应为 replace） |
| `is_exist_func` | 1 | 63 | 341 | 形参名 `dispaly` 拼写错误 |
| `func` | 1 | 64 | 366 | 覆盖 `Object::func` |
| `create` | 1 | 65 | 393 | 覆盖 `Object::create` |
| `rm` | 1 | 66 | 408 | |
| `rn` | 1 | 67 | 422 | |
| `compare` | 2 | 68,69 | 435,456 | |
| `different` | 2 | 70,71 | 467,502 | 见 §2.5 |
| `merge` | 1 | 72 | 538(Linux)/556(Win) | 平台宏双定义 |
| `replace` | 1 | 73 | 573 | 转发 `Creplace` |
| `insert` | 1 | 74 | 585 | 转发 `Cinsert` |
| `swap` | 2 | 75,76 | 597,633 | |
| `do_action` | 1 | 77 | 639 | 覆盖 `Object::do_action` |
| `set_action_parameter` | 1 | 78 | 671 | 覆盖 |
| `deal_cmd` | 1 | 79 | 790 | 覆盖 2 参版本 |

### 2.2 `f_append` 六个重载：调用形式 → 选中重载

实现全部收敛到 `#1`（`file.cpp:63-75`），区别只在"参数校验 + 谁提供 `this->f_name`"。

| # | 签名 | 声明/定义 | 校验 | 文件名来源 | 追加串来源 |
| --- | --- | --- | --- | --- | --- |
| 1 | `int f_append(char* filename, char* ap_str)` | `file.h:32` / `file.cpp:63` | `!(filename && ap_str)` → -1（65） | 形参 | 形参 |
| 2 | `int f_append(string* filename, string* ap_str)` | `file.h:34` / `file.cpp:77` | 只查 `empty()`，**不判空指针**（79）→ 空指针解引用 | `filename->c_str()` | `ap_str->c_str()` |
| 3 | `int f_append(string filename, char* ap_str)` | `file.h:33` / `file.cpp:83` | 只查 `filename.empty()`（85）；`ap_str` 交给 #1 兜底 | 按值传入 | 形参 |
| 4 | `int f_append(char* filename, string ap_str)` | `file.h:35` / `file.cpp:89` | `filename==nullptr || ap_str.empty()`（91） | 形参 | 按值传入 |
| 5 | `int f_append(char* ap_str)` | `file.h:36` / `file.cpp:286` | `this->f_name.empty()`（288） | `this->f_name` | 形参 |
| 6 | `int f_append(string* ap_str)` | `file.h:37` / `file.cpp:292` | **无任何校验**（294 直接 `ap_str->c_str()`） | `this->f_name` | 指针 |

调用形式 → 决议（"无可行"= 编译失败）：

| 调用形式 | 选中 | 说明 |
| --- | --- | --- |
| `f_append(cp_name, cp_str)`（两个 `char*`） | #1 | 精确匹配 |
| `f_append("a", "b")` | #1 | 字面量→`char*` 是 C++11 起的废弃转换，GCC/MSVC 放宽接受；标准语义下属 ill-formed，**需实测**编译器开关 |
| `f_append(&s1, &s2)`（两个 `string*`） | #2 | 指针版；空指针 UB |
| `f_append(s1, cp_str)`（`string` + `char*`） | #3 | 拷贝一份 `string` |
| `f_append(cp_name, s2)`（`char*` + `string`） | #4 | |
| `f_append(cp_str)` | #5 | 写 `this->f_name` |
| `f_append(&s)` | #6 | 写 `this->f_name`；空指针 UB |
| `f_append(s1, s2)`（两个 `string`） | **无可行** | 6 个重载组合不出 `(string,string)`：`(string,char*)` 第二参不匹配、`(char*,string)` 第一参不匹配、指针版要地址 |
| `f_append(s)`（单个 `string` 左值/右值） | **无可行** | 没有 `f_append(string)`；只能传指针 `&s` |
| `f_append(&s1, cp_str)` / `f_append(cp_name, &s2)` | **无可行** | 指针与值混搭无重载 |
| `f_append(nullptr)` | **二义**（#5/#6） | 编译错误 |
| `f_append(nullptr, nullptr)` | **二义**（#1/#2） | 编译错误 |

语义注意：`in|out|app` 打开（69）、写完**立即 `close()`**（73）、**不检查 open/写/close 状态**、恒 `return 0`（74）→ 失败报成功（F-08）。与 `create()` 的交互见 §3.15：若 `create()` 已把 `ap_fs` 打开，`f_append` 因 `is_open()` 为真而**跳过 open**（67），沿用 `trunc` 流写入，此时不具 `app` 语义。

### 2.3 `f_write` 三个重载

| # | 签名 | 声明/定义 | 行为 | 返回值 |
| --- | --- | --- | --- | --- |
| 1 | `size_t f_write(char* f_name, void* addr, size_t size)` | `file.h:50` / `file.cpp:513-524` | `fopen(f_name,"wb")` 全量覆盖（517）；写 `size` 字节（521）；`fclose` | `fwrite` 返回的**条数（= 字节数）**；open 失败返回 `-1`（519，`size_t`）→ `SIZE_MAX` |
| 2 | `size_t f_write(char* f_name, uint8_t* start, uint8_t* end)` | `file.h:51` / `file.cpp:526-530` | `end <= start` 直接 `-1`（528）；否则委托 #1 写 `end-start` 字节（529） | 同 #1；**不校验 `f_name`** |
| 3 | `size_t f_write(char* f_name)` | `file.h:52` / `file.cpp:532-535` | 委托 #1，数据源为当前对象 `this->addr`、长度 `this->size`（534） | 同 #1 |

决议差异与陷阱：
- 3 个参数且第 3 参是整数 → #1；第 2/3 参都是 `uint8_t*` → #2；1 个参数 → #3。
- `f_write(name)` 在未 `f_read` 的对象上 `size==0` → 创建空文件并返回 0，"成功"与"什么都没写"不可区分。
- #2 的 `end<=start` 用指针比较，`start/end` 为 `nullptr` 时也返回 `-1`；不检查 `f_name`（若传 `nullptr` 落到 #1 的 `fopen(nullptr)` UB）。
- 返回"写成功字节数"当状态码：短写（磁盘满）返回 `< size` 但调用方多不检查（`insert.cpp:189,221,256`、`replace.cpp:343`），见 F-29。
- `f_write(name, addr, 0)` 第三参为字面量 `0` 时，#2 的 `0 → uint8_t*` 空指针转换可能参与重载，是否二义**需实测**。

### 2.4 `crc` 两个重载：单参数是算法名，不是文件名

| # | 签名 | 声明/定义 | 参数角色 | 行为 |
| --- | --- | --- | --- | --- |
| 1 | `int crc(char* f_name, char* crc_func, unsigned int* sumchk_crc = nullptr)` | `file.h:44` / `file.cpp:173-195` | 文件名 + 算法名 + 结果出参 | `f_read(f_name)`（178）→ `Ccrc::execute(func, addr, size, &out)`（183/187），`func==nullptr` 时用 `"crc32"`；成功把结果写出参（192）并打印（193）；返回 `execute` 的返回码 |
| 2 | `int crc(char* crc_func = nullptr)` | `file.h:45` / `file.cpp:197-201` | **只有算法名** | `this->f_name` 为空则 `-1`（199），否则转 #1 |

| 调用形式 | 选中 | 语义 |
| --- | --- | --- |
| `crc()` | #2（默认 null） | 对 `this->f_name` 用 `crc32` |
| `crc("crc32")` | #2 | **把 `"crc32"` 当作算法名**，对 `this->f_name` 计算（若对象未设文件名 → 直接 -1） |
| `crc("data.bin")` | #2 | 同上 → `Ccrc::execute` 找不到算法，`crc.cpp:47` 返回 -1；**不会**去读 `data.bin` |
| `crc(f_name, func)` | #1 | 文件名 + 算法名 |
| `crc(f_name, nullptr)` | #1 | 算法名空 → 默认 `crc32` |
| `crc(f_name, func, &out)` | #1 | 结果走出参 |

CLI 侧：`set_action_parameter` 只在 `argc>3 && strstr(argv[3],"crc")` 时接受算法名（`file.cpp:679`），因此 `file crc f crc32` 有效，`file crc f xyz` 静默退回 `crc32`。

### 2.5 其余重载族的决议差异

| 函数 | 重载 | 调用形式 → 决议 | 陷阱 |
| --- | --- | --- | --- |
| `f_size` | `(char*)` 96 / `()` 107 | `f_size(cp)`→带参；`f_size()`→无参 | 带参版失败 `-1`→`SIZE_MAX`；无参版在 `size>0` 时返回 `this->size-1`（off-by-one，F-02），否则回落带参版 |
| `f_read` | `(char*)` 114 / `()` 146 | `f_read(cp)`；`f_read()` 用 `f_name` | `f_read(nullptr)` → `ifstream(nullptr)` UB；无 `f_read(f_name, offset, len)` |
| `checksum` | `(char*,uint*=0)` 152 / `()` 167 | `checksum(cp)`→带参；`checksum()`→无参 | `checksum(cp)` 丢弃 `sum`（无出参）；返回 `int` 结果值不是状态（F-06） |
| `md5` | `(char*)` 203 / `()` 214 | `md5(cp)`；`md5()` 用 `f_name` | `md5()` 不判 `f_name` 是否为空；`md5(nullptr)` → `fopen(nullptr)` UB |
| `is_exist` | `(char*)` 44 / `()` 57 | `is_exist(cp)`；`is_exist()` 用 `f_name` | 返回 1=存在 → 当退出码时语义反转（F-17/F-25） |
| `cat` | 1 个定义（3 默认参）53/235 | `cat()`、`cat(start)`、`cat(start,size)`、`cat(start,size,type)` | 第二参 `size_t`：传 `-1` 即 `SIZE_MAX`；`start>size` 时 `this->size-start` 无符号下溢（F-21） |
| `cut` | `(char*,long,long,char*)` 54/245 / `()` 55/271 | `cut(f)`、`cut(f,start)`、`cut(f,start,size)`、`cut(f,start,size,out)`；`cut()` 用 `f_name + range_start/range_amount + s_output_fname` | 带参版默认 `out` 是 `cfile.out`（`file.h:8`），无参版用 `s_output_fname`（默认 `out_file`）→ 同名函数两种输出默认值；返回写出的字节数 |
| `copy` | `()` 56/276 / `(char*,char*)` 57/281 | `copy()` = `cut(f_name,0,-1,s_output_fname)`；`copy(f,to)` = `cut(f,0,-1,to)` | 无 `copy(f)`；`copy(nullptr,to)` 透传 |
| `f_find` | `(char*,char*,char*)` 58/297 / `(char*,char*)` 59/310 | `f_find(name,str,start)`；`f_find(str,start)` 用 `f_name` | 两参版第一参是**模式串**不是文件名；`f_find(str)` 无此重载，编译失败 |
| `compare` | `(char*,char*)` 68/435 / `()` 69/456 | `compare(l,r)`；`compare()` 用成员 `fname_left/right` | 单参数 `compare(f)` 编译失败 |
| `different` | `(char*,char*,char*="diff.log")` 70/467 / `(char* diff_log="diff.log")` 71/502 | `different(f1,f2)`、`different(f1,f2,log)`；`different("x.log")` 是**日志名**；`different()` 用成员 | 两文件版内部打印用成员指针而非入参（F-04） |
| `swap` | `(src,tgt,long=0,long=-1,char*="out")` 75/597 / `()` 76/633 | `swap(a,b)`、`swap(a,b,s)`、`swap(a,b,s,n)`、`swap(a,b,s,n,out)`；`swap()` 用成员 | 三处输出默认名 `"out_file"`(成员)/`"out"`(形参)/`"cfile.out"`(cut) 不一致 |
| `find` / `list` | 各 1 个（315/324） | `list(dir,term)` 内部直接 `return this->find(dir,term)`（326） | `list` 是 `find` 的纯别名；两者都不校验第 2 参 |
| `before_md5` / `after_md5` | 各 1 个（219/227） | `before_md5(p)`、`after_md5(p)` 与 `md5()` 内部调用 | 只有 `md5` 使用（207/210） |

### 2.6 名字隐藏（不是重载，也不是覆盖）

| 基类虚函数 | 派生类同名 | 关系 | 后果 |
| --- | --- | --- | --- |
| `virtual int64_t Object::copy(uint8_t*,uint8_t*,int64_t)`（`object.h:425`）、`copy(uint8_t*,uint8_t*,uint8_t*)`（426） | `Cfile::copy()`、`Cfile::copy(char*,char*)`（`file.h:56-57`） | 隐藏（参数列表不同，非 override） | 在 `Cfile` 上调用 `c.copy(buf,dest,16)` → 编译失败，基类 copy 不可见 |
| `virtual int Object::different(void*)`（`object.h:388`） | `Cfile::different(char*,char*,char*)`、`different(char*)`（`file.h:70-71`） | 隐藏 | `Cfile c; c.different(nullptr)` 实际调用 `different(char*)`（把 null 当日志名），不会走到 `Object::different`；只有经 `Object*` 才虚派发到基类空实现（`object.cpp:1546-1550`） |

---

## 3. 逐函数参考

> 模板：`签名` → 声明/定义行 → 前置条件 → 副作用 → 返回值语义 → 调用者 → 陷阱。
> 组顺序沿用 brief 1.2。

### 3.A 存在性

#### `int is_exist(char* filename)` — `file.h:30` / `file.cpp:44-55`
- 前置条件：`filename != nullptr`（否则 `-1`，46）。
- 副作用：临时 `std::fstream` `open(in)` 再 `close`（49-52）；`silent==0` 时向 stdout 打印 `is_exist=<0|1>`（53）。
- 返回值：`1` 存在，`0` 不存在，`-1` 空指针。**1 是"成功命中"却违反仓库"0 成功"返回码约定**。
- 调用者：`is_exist()`（60）、`do_action` 的 `exist/ex` 分支（652）。
- 陷阱：以 `fstream::in` 打开判存在 → 目录在部分平台可被打开（**需实测** Windows/Linux 差异）；存在性检查与真正读写之间存在 TOCTOU；除 `silent` 外没有"安静"或结构化输出开关（F-30）。

#### `int is_exist()` — `file.h:31` / `file.cpp:57-61`
- 前置条件：`this->f_name` 非空（否则 `-1`，59）。
- 副作用/返回值：同带参版；`silent` 生效。
- 调用者：`do_action:652`（经由无参版）。
- 陷阱：`f_name` 里若含 `silent` 词不影响本函数；空串直接 -1，不打印。

### 3.B 追加

逐重载一句话契约（完整决议矩阵见 §2.2；#1-#6 的声明/定义行：`file.h:32/33/34/35/36/37` 对应 `file.cpp:63/83/77/89/286/292`）：

| # | 定义行 | 契约一句话 |
| --- | --- | --- |
| 1 | `file.cpp:63` | `(char*,char*)`：两参都判非空；`in\|out\|app` 打开、写完即关；**I/O 失败也返回 0**（F-08） |
| 2 | `file.cpp:77` | `(string*,string*)`：只判 `empty()`、不判空指针 → 空指针解引用 UB（F-39） |
| 3 | `file.cpp:83` | `(string,char*)`：`filename` 按值拷贝；`ap_str` 交给 #1 判空 |
| 4 | `file.cpp:89` | `(char*,string)`：两参都判；`ap_str` 按值拷贝 |
| 5 | `file.cpp:286` | `(char*)`：文件名取 `this->f_name`，空则 -1 |
| 6 | `file.cpp:292` | `(string*)`：文件名取 `this->f_name`；不判 `ap_str` 空指针（294） |

共用契约：
- 前置条件：#1 要求两参非空；#2/#6 未校验指针；#5 要求 `this->f_name` 非空。
- 副作用：可能创建文件（`out|app` 且不存在时）；写流后立即关闭；`this->ap_fs` 状态（failbit/eofbit）跨调用残留。
- 返回值：成功恒 `0`，参数不合法 `-1`，**I/O 失败也返回 0**（F-08）。
- 调用者：`Ccode` 生成代码（`code.cpp:72,79,88,120,122,126,127,138,140,144,145,156,158,162,163,177,181,185,189,193,197,199,203,204`；其中 79 在 `/* */` 注释块内）、`Cmain::create_main_cmd`（`main.cpp:53`）、`Cstock_question` 日志（`stock_question.cpp:179`）、重载互调（77-93、286-295）。
- 等价关系：#5 ≡ `f_append(this->f_name, ap_str)`；#6 ≡ `f_append(&this->f_name, ap_str)`；#3/#4 只是为 `std::string` 按值入参提供适配。

### 3.C 尺寸

#### `size_t f_size(char* f_name)` — `file.h:38` / `file.cpp:96-105`
- 前置条件：`f_name` 可被 `ifstream` 打开。
- 副作用：新建 `ifstream(binary)`，`seekg(end)` + `tellg`（100-101）；`silent==0` 时打印 `<name> size=<len>`（103）。
- 返回值：文件字节数；**打开失败返回 `-1`，但返回类型是 `size_t` → `SIZE_MAX`**（99，F-19）。
- 调用者：`f_size()`（111）、`compare`（437-438）。
- 陷阱：`tellg()` 失败时 `len=SIZE_MAX`（101 的转换），无校验；目录/管道行为平台相关（**需实测**）。

#### `size_t f_size()` — `file.h:39` / `file.cpp:107-112`
- 前置条件：已 `f_read` 过（`size>0`）或 `f_name` 非空。
- 副作用：命中 `size>0` 分支时无 I/O；否则回落带参版（会打印）。
- 返回值：`size>0` 时 `size-1`（109）；否则带参版结果；两者都不成立时 `-1`→`SIZE_MAX`。
- 调用者：`do_action:653`（`size/sz` 动作，此时对象未读盘 → 走文件名分支，结果正确）；API 序列 `f_read()` 后调用会 off-by-one（F-02）。
- 陷阱：`f_read` 把 `this->size` 设为 `len`（140），而 `allot` 分配的是 `len+1`（122），`size` 字段与分配容量脱钩；`f_size()` 的 `-1` 语义与 `CmyMemory::size` 的 `size_t` 类型冲突。

### 3.D 读

#### `int f_read(char* f_name)` — `file.h:40` / `file.cpp:114-144`
- 前置条件：`f_name` 非空可打开（未校验 `nullptr`，F-39）。
- 副作用：`open + seekg(end) + tellg`（116-120）→ `allot(len+1, FileData_T, MY_MEMORY_REALLOT)`（122，旧缓冲被 `delete[]` 后 `new char[len+1]`）→ `seekg(0)` + `read(addr,len)`（130-131）→ `addr[len]='\0'`（139）→ `this->size=len`（140）→ `close`。读不满时打印 `error: only N could be read`（135）并 `this->error++`（136）。
- 返回值：`0` 成功；`-1` 打开失败/分配失败。
- 调用者：`Cfile(char*)`（36）、`checksum`（156）、`crc`（178）、`cat`（237）、`cut`（249）、`f_find`（301）、`func`（387）、`swap`（602-603）、`compare`/`different`（经构造）、`replace.cpp:329,364-365`、`insert.cpp:169,176,204,208,237,241`、`sum.cpp:33`、`sha.cpp:36,44,52,60`、`f_read()`（149）。
- 陷阱：短读仍以 `len` 为有效长度，`[gcount,len)` 是未初始化堆内存却参与后续 checksum/crc/cat/compare（F-07）；`size=len` 使 `CmyMemory::allot` 的"size 相等则复用"快路径永远不命中（`myMemory.cpp:50`），同一文件重复 `f_read` 每次都会 `delete[] + new[]`（额外的释放/分配与潜在整块拷贝）；失败时不清空旧 `addr/size`。

#### `int f_read()` — `file.h:41` / `file.cpp:146-150`
- 前置条件：`this->f_name` 非空（148）。
- 副作用：同带参版。
- 返回值：`0`/`-1`。
- 调用者：`cat`（237）走无参版（无参版是 `read`/`cat` 动作的主路径）。
- 陷阱：与带参版之间没有一致性检查——`f_read(name)` 后再 `f_read()` 会按 `f_name` 重读，可能覆盖刚读入的另一文件。

### 3.E 校验

#### `int checksum(char* f_name, unsigned int* sum = nullptr)` — `file.h:42` / `file.cpp:152-165`
- 前置条件：文件可读（`f_read` 成功，否则 `-1`，156）。
- 副作用：整文件读入内存；`silent==0` 时打印 `check_sum=0x%08X`（163）；若 `sum` 非空写结果（162）。
- 返回值：**校验和本身**（`unsigned int` 累加，`unsigned char` 提升逐字节相加，158-161）；`>0x7FFFFFFF` 时转 `int` 为实现定义（通常为负）→ 既当结果又当状态（F-06）。
- 调用者：`checksum()`（170）、`do_action:659`。
- 陷阱：结果值被 `set_main_ret` 当退出码；大文件全 0xFF 时约 8.42MB 即越 `INT_MAX`；`addr` 中未初始化区（F-07）也被累加。

#### `int checksum()` — `file.h:43` / `file.cpp:167-171`
- 前置条件：`f_name` 非空（169）。
- 副作用/返回值：同带参版，无出参。
- 调用者：`do_action:659`。
- 陷阱：无法取回校验和值（只能看 stdout）。

#### `int crc(char* f_name, char* crc_func, unsigned int* sumchk_crc = nullptr)` — `file.h:44` / `file.cpp:173-195`
- 前置条件：文件可读；`crc_func` 是 `Ccrc::execute` 认识的 21 个算法名之一（`crc.cpp:24-46`）或 `nullptr`（默认 `crc32`，183）。
- 副作用：整文件读入；`Ccrc::execute` 计算；`silent==0` 时打印 `check_crc=0x%08X`（193）；出参写结果（192）。
- 返回值：`Ccrc::execute` 的返回码（`0` 成功，`-1` 未知算法，190-194）；**不是校验值**（值走 `sumchk_crc`）。
- 调用者：`crc(crc_func)`（200）、`do_action:660`。
- 陷阱：算法名来自 `argv[3]`，若用户省略则默认 crc32；`crc_func` 指针直接指向 `argv`，生命周期依赖调用方。

#### `int crc(char* crc_func = nullptr)` — `file.h:45` / `file.cpp:197-201`
- 前置条件：`this->f_name` 非空（199）。
- 副作用：同带参版（转调）。
- 返回值：转调结果。
- 调用者：`do_action:660`（`crc` 动作）。
- 陷阱：单参数是**算法名**（§2.4），最常见的误用是 `crc("file.bin")`。

#### `int md5(char* f_name)` — `file.h:46` / `file.cpp:203-212`
- 前置条件：文件可被 `Cmd5::file` 打开（`fopen rb`，`md5.cpp:195`）。
- 副作用：`before_md5()`（207）→ `Cmd5::file(f_name)` 流式 1KB 分块（`md5.cpp:162-183`，不整文件读入）→ `md5.display(false)` 打印 32 位十六进制（209，无换行）→ `after_md5()`（210）并补 `\n`。
- 返回值：`Cmd5::file` 的返回码（`0` 成功 / `-1` 打不开）。
- 调用者：`md5()`（216）、`do_action:661`。
- 陷阱：`before_md5`/`after_md5` 的打印副作用不可关（不受 `silent` 影响）；`f_name==nullptr` → `fopen(nullptr)` UB（F-39）；`Cmd5::file(char*)` 内部忽略 `file(fp,...)` 的返回值（`md5.cpp:199-201`），内层失败也返回 0。

#### `int md5()` — `file.h:47` / `file.cpp:214-217`
- 前置条件：`this->f_name` 非空（未校验，F-39）。
- 副作用：同带参版。
- 返回值：转调结果。
- 调用者：`do_action:661`。
- 陷阱：不判 `f_name.empty()`，`Cfile().md5()` 会 `fopen("")` 失败并打印错误（不崩）。

#### `int before_md5(void* p = nullptr)` — `file.h:48` / `file.cpp:219-225`
- 前置条件：`this->before != nullptr` 或 `p != nullptr`（否则 `-1`，221）。
- 副作用：`printf("%s", p)`（222）与 `printf("%s", this->before)`（223），**均无换行**。
- 返回值：打印了返回 `0`，无内容返回 `-1`。
- 调用者：`md5(char*)`（207）。
- 陷阱：`p` 与 `this->before` 同时存在时两者都打印（顺序：入参在前）；`%s` 不校验可打印长度。

#### `int after_md5(void* p = nullptr)` — `file.h:49` / `file.cpp:227-233`
- 前置条件/副作用/返回值：同 `before_md5`，但每个 `printf` 自带 `\n`（230-231）。
- 调用者：`md5(char*)`（210）；返回值 `!=0` 时 `md5` 再 `printf("\n")`（210）。
- 陷阱：`md5` 用"`after_md5` 返回非 0"决定是否补换行，逻辑依赖钩子实现细节而非语义。

### 3.F 显示与切片

#### `int cat(size_t start = 0, size_t size = -1, DisplayType t = DisplayType::string)` — `file.h:53` / `file.cpp:235-243`
- 前置条件：`this->f_name` 可读（`f_read()` 失败则 `-1`，237）。
- 副作用：整文件读入；`Cdisplay::display(addr+start, addr+size, t)`（241）向 stdout 输出。
- 返回值：`0` 成功 / `-1` 读失败；不返回显示字节数。
- 调用者：`do_action` 的 `read`（641，无参）与 `cat`（642，`range_start/range_amount/display_type`）。
- 陷阱：区间 clamp 逻辑（238-239）三处缺陷：①`size==-1` 时先被设为 `this->size`（238），随后 `start+size>this->size` 时 `size=this->size-start`（239）；②`start>this->size` 时无符号下溢 → `SIZE_MAX` 级长度 → 越界读（F-21）；③传给 `Cdisplay::display` 的第二参是 `addr+size` 而不是 `addr+start+size` → `start>0` 时区间错（F-01）。另外 `DisplayType::string` 分支忽略 end，直接按 C 字符串打印（`display.cpp:113`），`size` 对 string 类型完全无效。

#### `int cut(char* f_name, long start = 0, long size = -1, char* out_file = "cfile.out")` — `file.h:54` / `file.cpp:245-269`
- 前置条件：`f_name` 可读、`out_file` 可写（未校验 `out_file==nullptr`）。
- 副作用：`silent==0` 时先打印 `cut file:... from=... size=... out=...`（247，十六进制 `%08lX`）；`f_read(f_name)`（249，返回值被丢弃）；`fopen(out_file,"wb")`（258）；`fwrite(addr+start,1,size,fp)`（265）；`fclose`（266）。
- 返回值：成功写出的**字节数**（`size` 值，268）；`fopen` 失败 `-1`；**`start>this->size` 时打印后 `return 0`**（251-255，假成功，F-13）。
- 调用者：`cut()`（273）、`copy()`（278）、`copy(from,to)`（283）、`do_action:643`（`cut` 动作）。
- 陷阱：忽略 `f_read` 失败 → 用旧缓冲/空缓冲写出垃圾（F-13）；`size` 超过剩余长度时被截断（263）但不报错；输出文件默认名 `cfile.out` 会静默覆盖同名文件（F-20）；返回字节数当状态码。

#### `int cut()` — `file.h:55` / `file.cpp:271-274`
- 前置条件：`f_name` 非空（未校验，但 `.c_str()` 恒非空）；`range_start/range_amount` 已由 `set_action_parameter` 填好。
- 副作用：同带参版；输出名取 `this->s_output_fname`。
- 返回值：带参版结果。
- 调用者：`do_action:643`（`cut` 动作）。
- 陷阱：带参版默认输出是 `cfile.out`（`file.h:8`），无参版是 `s_output_fname`（默认 `out_file`）→ **同一命令 `cut` 的分支不同、默认输出名不同**；`range_amount.data.l` 默认 `-1`（`file.cpp:690`）。

#### `int copy()` — `file.h:56` / `file.cpp:276-279`
- 前置条件：`f_name` 非空。
- 副作用：`cut(f_name,0,-1,s_output_fname)`——整文件读入 + 写 `s_output_fname`。
- 返回值：`cut` 的字节数。
- 调用者：`do_action:644`（`copy/cp`）。
- 陷阱：无覆盖保护（F-20）；`copy` 动作无参数时输出到 `out_file` 而非原目录。

#### `int copy(char* from, char* to)` — `file.h:57` / `file.cpp:281-284`
- 前置条件：`from` 可读、`to` 可写。
- 副作用：`cut(from,0,-1,to)`。
- 返回值：`cut` 的字节数。
- 调用者：无（仅 API 提供；`do_action` 用无参版）。
- 陷阱：`to==nullptr` 会在 `fopen(nullptr)` UB；与基类 `Object::copy(uint8_t*,...)` 同名不同参（§2.6）。

### 3.G 查找

#### `char* f_find(char* f_name, char* str, char* start)` — `file.h:58` / `file.cpp:297-308`
- 前置条件：`f_name` 非空可读；`str` 非空；`start` 可空（空则从 `addr` 开始，304）。
- 副作用：条件 `this->size==0 || this->f_name != f_name`（299）成立时 `f_read(f_name)`（301）；`std::string != char*` 比较在 `f_name==nullptr` 时 UB。
- 返回值：指向匹配起点的**缓冲区内部指针**；未找到 `nullptr`；读入失败 `nullptr`。
- 调用者：`is_exist_func`（348）、`f_find(str,start)`（312）。
- 陷阱：`strstr` 遇到缓冲区中第一个 `'\0'` 即停 → 二进制不安全、跨 NUL 漏匹配；只检查 `start >= addr+size`（305）**不检查 `start < addr`**；返回指针在下一次 `f_read` 后悬空（F-12/F-36）。

#### `char* f_find(char* str, char* start)` — `file.h:59` / `file.cpp:310-313`
- 前置条件：`this->f_name` 非空；`str` 为模式串。
- 副作用：同带参版（可能重读 `f_name`）。
- 返回值：同带参版。
- 调用者：无（外部可调）。
- 陷阱：两参版第一参是**模式**不是文件名；`f_find("abc")` 无可行重载（编译失败）。

#### `int find(char* dir, char* term)` — `file.h:61` / `file.cpp:315-322`
- 前置条件：`dir`/`term` 由调用方保证；**函数内不校验**。
- 副作用：无条件 `printf("dir=%s\\%s\n", dir, term)`（318，硬编码反斜杠、不受 `silent` 控制）；`Cpath p` 栈对象；`p.list(dir, term, 0, 1, 1)`（319，display=0、入列表、递归）；`p.display()`（320）打印全部命中路径。
- 返回值：恒 `0`（失败也被吞掉）。
- 调用者：`do_action:662`（`find/fd`）、`list`（326）。
- 陷阱：缺 `term` 时 `argv[3]` 为 `nullptr`（C 标准保证 `argv[argc]==nullptr`），`printf("%s",nullptr)` UB；`Cpath::list` 在 Windows 侧对 `term==nullptr` 返回 -1（`path.cpp:215`）、Linux 侧返回 -1（`path.cpp:45`），但本函数不检查；`term` 语义是 `strstr` 子串匹配（`path.cpp:77`）而非 glob；递归无符号链接环检测（`path.cpp:59-75`）。

#### `int list(char* dir, char* term)` — `file.h:60` / `file.cpp:324-327`
- 前置条件：同 `find`。
- 副作用：`return this->find(dir,term)`（326）——完全等价于 `find`。
- 返回值：恒 `0`（转发）。
- 调用者：`do_action:664`（`list/dir/ll/ls`）。
- 陷阱：`find` 与 `list` 在 CLI 上是同一行为（同 help 文案不同、实现相同）；`do_action` 对 `ll/ls/dir` 也走这里。

#### `int find_relpace(char* dir, char* term, char* find, char* target)` — `file.h:62` / `file.cpp:329-337`
- 前置条件：`dir/term` 可列目录（`find` 同名参数）；`find/target` **实际不被使用**。
- 副作用：打印 `dir=%s\%s`（332）→ `Cpath::list(dir,term,0,1,1)`（333）→ `p.execute(this)`（335，逐文件回调 `Cfile::func`，见 `path.cpp:274-286`）→ 每个文件调 `Creplace::replace(p,p,find,target)`。
- 返回值：恒 `0`（`p.execute` 返回值被丢弃）。
- 调用者：`do_action:663`（`fr/find_replace`）。
- 陷阱：`find/target` 形参是装饰性的——`func` 实际读 `this->cmd.argv[4]/[5]`（`file.cpp:376/380`），因此 API 直调 `find_relpace(dir,term,"a","b")` 会用 `cmd.argv`（可能为空）而不是传入的 `"a"/"b"`（F-24）；`p.display()` 被注释掉（334）→ 无命中列表输出。

#### `int is_exist_func(char* f_name, char* func_name, int dispaly = 0)` — `file.h:63` / `file.cpp:341-364`
- 前置条件：`f_name` 可读；`func_name` 非空；`strlen(func_name)` 非 0（为 0 时循环不前进，见下）。
- 副作用：循环 `f_find(f_name,func_name,cp)`（348）；`dispaly` 非 0 时 `std::cout << cp`（356）；成功返回前不再输出。
- 返回值：`1` 命中"空白 + 函数名 + 空白/`(`"的 C/C++ 函数模式；`0` 未命中。
- 调用者：`Cmain::is_exist_main`（`main.cpp:25`，查 `"main"`）。
- 陷阱：`*(cp-1)`（351）在匹配位于缓冲区首字节时越界读 1 字节（F-10）；`cp==addr` 时无保护；`func_name` 为空串时 `cp+=0` 无限循环（S3 级挂死）；`dispaly` 拼写错误（`file.h:63`）；缓冲区无函数声明时的语义靠"前一个字符是空白"近似。

#### `int func(void* p = nullptr)` — `file.h:64` / `file.cpp:366-391`
- 前置条件：`p != nullptr`（否则 `-1`，368）；`p` 是 `Cpath` 列表里的一项：Linux 为 `char*` 路径、Windows 为 `wchar_t*` 路径（`DIR_T` 见 `os.h:10-29`）。
- 副作用：`action` 为 `fr/find_replace` 时构造 `Creplace r` 并 `r.replace(p, p, cmd.argv[4], cmd.argv[5])`（373-381，Linux/Windows 两分支）；`action` 为 `read/cat` 时 `f_read((char*)p)`（385-388）——把每个命中文件读入**同一个** `this` 缓冲区（前一次内容被覆盖）。
- 返回值：`fr` 分支恒 `0`（忽略 `Creplace` 返回值，F-27）；`read/cat` 分支返回 `f_read` 结果；其他动作 `0`。
- 调用者：`Object::execute(void*)`（`object.cpp:490-493`）→ `Cpath::execute`（`path.cpp:282`）；即经 `find_relpace`、以及任何把 `Cfile` 当回调对象的 `Cpath` 使用点。
- 陷阱：**覆盖了 `Object::func` 虚函数**（不是隐藏）；依赖 `this->cmd.argv` 全局命令上下文；Windows 分支把 `p` 当 `wchar_t*` 传入 `Creplace::replace(wchar_t*,wchar_t*,...)`，后者经 `wc_s` 有损转换（`object.cpp:1600-1605`），非 ASCII 路径会坏。

### 3.H 创建与元数据

#### `int create(void* p = nullptr)` — `file.h:65` / `file.cpp:393-406`
- 前置条件：`p==nullptr` 时要求 `this->f_name` 非空（397）；`p!=nullptr` 时 `p` 是文件名字符串。
- 副作用：把 `this->f_name = (char*)p`（403）；`ap_fs.open(name, in|out|trunc)`（398/404）——**截断已有文件**、**失败不检查**、**不关闭**（由析构兜底）。
- 返回值：恒 `0`（397 的空名分支返回 -1）。
- 调用者：`do_action:645`（`create/add` 动作）、`Ccode`（`code.cpp:115,133,150`）、`Cclass`（`class.cpp:100`，`Cclass : public Cfile`，见 `class.h:18`；该行在 `/* */` 注释块内、当前不编译）。
- 陷阱：`open` 失败仍返回 0 → 后续 `f_append` 静默失败（F-09）；`add` 与 `create` 共用该函数 → `file add 已有文件` 直接清空（F-28）；打开后的 `trunc` 流与 `f_append` 的 `app` 语义冲突（F-31）。

#### `int rm(char* filename = nullptr)` — `file.h:66` / `file.cpp:408-420`
- 前置条件：`filename` 非空或 `this->f_name` 非空；目标是普通文件。
- 副作用：`remove(filename)`（414）；失败时 `printf("Error deleting file :%s\n")`（416，不受 `silent` 控制）。
- 返回值：`0` 删除成功 / `-1` 失败（**语义正确，是全包少数符合约定的函数**）。
- 调用者：`do_action:648`（`remove/rm/delete/del`）。
- 陷阱：`remove` 对目录的行为 = `rmdir`（POSIX 可删空目录，Windows `remove` 对目录失败，**需实测**）；空 `f_name` 时 `c_str()` 为 `""` → `remove("")` 失败并打印。

#### `int rn(char* oldname = nullptr, char* newname = nullptr)` — `file.h:67` / `file.cpp:422-433`
- 前置条件：源存在、目标可写、同卷（跨卷需回退，未实现）。
- 副作用：`rename(old,new)`（427）；失败打印（429）。
- 返回值：`0`/`-1`（语义正确）。
- 调用者：`do_action:650-651`（`rename/rn/move/mv`）。
- 陷阱：无参时 `newname` 默认 `this->s_output_fname`（默认 `"out_file"`，425）→ `file rn a` 静默改名为 `out_file` 并可能覆盖已存在文件（F-20）；不检查 `newname` 是否已存在（`rename` 会覆盖）。

### 3.I 比较与差分

#### `int compare(char* fname_left, char* fname_right)` — `file.h:68` / `file.cpp:435-454`
- 前置条件：两文件应存在且可读（未检查）。
- 副作用：`f_size` 两次（437-438，各一次 open/close；`silent==0` 时各打印一次 size）→ 构造两个 `Cfile`（442-443，再各一次 open/read/close，整文件入内存）→ 大小相等时逐字节比较（447-450）。
- 返回值：`0` 相等 / `1` 不等 / `-1` 错误（注释 `file.cpp:434` 与实现一致）。
- 调用者：`compare()`（460）、`do_action:656`。
- 陷阱：双倍 I/O 与双倍峰值内存（F-11）；任一文件打开失败 → `f_size` 返回 `SIZE_MAX`；**两个都失败时 `SIZE_MAX==SIZE_MAX` → 继续走到两个空对象 → `left.size==right.size(0)` → 返回 0（假相等）**（F-22）；一个失败一个成功时返回 1（"不同"）而非 -1；`silent` 无法抑制 `f_size` 之外的打印（`compare()` 的 printf 在 461-463，不受 silent 控制）。

#### `int compare()` — `file.h:69` / `file.cpp:456-465`
- 前置条件：`fname_left`/`fname_right` 非空（458）。
- 副作用：转调带参版，并按 0/1/-1 三种结果 `printf` 一行结论（461-463，不受 `silent` 控制）。
- 返回值：`0/1/-1`。
- 调用者：`do_action:656`（`compare/fc`）。
- 陷阱：返回值 `1` 是"文件不同"这一正常业务结果，却被 `set_main_ret` 当成失败退出码（F-25）。

#### `int different(char* fname_left, char* fname_right, char* diff_log_file = "diff.log")` — `file.h:70` / `file.cpp:467-500`
- 前置条件：两文件可读（未检查）。
- 副作用：构造两个 `Cfile`（470-471，整文件入内存）→ `Ctext_line::split_line(addr, addr+size)`（476-477）→ 大小相等时先逐字节比较（482-490）→ 不等时 `printf("%s vs %s\n", this->fname_left, this->fname_right)`（493）→ `text_line_left.diff(&text_line_right, diff_log_file)`（494，写日志文件 + 逐行打印差异）。
- 返回值：`0` 相等 / `1` 不等 / `-1` 打开 diff 文件失败（来自 `Ctext_line::diff`，`text_line.cpp:116-151`）。
- 调用者：`different(diff_log_file)`（506）、`do_action:657`。
- 陷阱：493 打印的是**成员** `fname_left/right` 而非入参 → API 直调时为 `nullptr`，`printf("%s",nullptr)` UB（F-04）；两文件都缺失时 0（F-23）；`diff` 语义是"行集合差"（重复行/乱序会误报，`text_line.cpp:128-146`），不是编辑脚本；输出日志强制写盘。

#### `int different(char* diff_log_file = "diff.log")` — `file.h:71` / `file.cpp:502-511`
- 前置条件：成员 `fname_left`/`fname_right` 非空（504）。
- 副作用：转调带参版 + 461 式结论打印（507-509）。
- 返回值：`0/1/-1`。
- 调用者：`do_action:657`（`different/diff` 动作，参数来自 `set_action_parameter` 的 `fname_left/right/diff_file`）。
- 陷阱：单参数重载是"日志文件名"（§2.5），语义极易误读。

### 3.J 写

逐重载一句话契约（完整矩阵见 §2.3）：

| # | 定义行 | 契约一句话 |
| --- | --- | --- |
| 1 | `file.cpp:513-524` | `(char*,void*,size_t)`：`fopen("wb")` 全量覆盖 + `fwrite` + `fclose`；返回写入字节数；open 失败返回 `-1`→`SIZE_MAX` |
| 2 | `file.cpp:526-530` | `(char*,uint8_t*,uint8_t*)`：`end<=start` 返回 `-1`；否则委托 #1 写 `end-start`；不校验 `f_name` |
| 3 | `file.cpp:532-535` | `(char*)`：数据源为 `this->addr`、长度 `this->size`（未读盘时 size=0 → 空文件） |

共用契约：
- 前置条件：#1 `f_name` 可写（未判空）；#2 `end>start`；#3 对象需已 `f_read`。
- 副作用：`fopen("wb")` 全量覆盖、`fwrite`、`fclose`（#1）；不检查 `fclose` 结果。
- 返回值：#1/#2/#3 均返回"写入字节数"，失败 `-1`（`size_t` 化）。
- 调用者：`replace.cpp:343`、`insert.cpp:189,221,256`（都是 #2 指针区间版）；`f_write(name)`（#3）与 `f_write(name,addr,size)`（#1）在包内**无 CLI 调用者**（`do_action` 不含 `write` 动作）。
- 陷阱：见 F-19/F-29；`replace.cpp`/`insert.cpp` 只传参不检查返回。

### 3.K 合并 / 替换 / 插入

#### `int merge(int argc, char* argv[])` — `file.h:72` / `file.cpp:537-553`（Linux）、`555-570`（Windows）
- 前置条件：`argv[0]` 是动作词（`merge` 或 `+`），`argv[1..argc-2]` 是输入文件，`argv[argc-1]` 是输出文件；至少 1 个输入 + 1 个输出。
- 副作用：拼命令字符串 → `std::cout` 打印命令（548/567）→ `system(cmd)`（549/568）。Linux：`cat a b > out`；Windows：`copy /B a + b out`。
- 返回值：`system()` 的返回码（**不是** `<0/0/>0` 约定：POSIX 下 `wait(status)` 编码，失败命令可能返回 256 等值，经 `main` 截断后语义错乱）。
- 调用者：`do_action:654`（`merge/+`），传参 `(cmd.argc-1, &cmd.argv[1])`。
- 陷阱：文件名不转义/不加引号 → 空格失败、`&|><"` 命令注入（F-05）；两边 `+` 拼接规则不同（Windows 在 `n<argc-2` 时补 `"+ "`，564），只有 ≥2 个输入才正确；Linux 版 551 行 `return 0` 不可达。

#### `int replace(int argc, char* argv[])` — `file.h:73` / `file.cpp:573-583`
- 前置条件：`argc>=6`（`file.cpp:576`，与 `Creplace::replace(argc)` 的 `<6` 一致）；`argv[0]` 是动作词，`argv[1]=InFile`、`argv[2]=OutFile`、`argv[3]=find`、`argv[4]=replace`、`argv[5]=type(S/F/L)`，可选 `argv[6]=end_find`、`argv[7]=1/0`。
- 副作用：全部委托 `Creplace::replace(argc,argv)`（582）：读入 → 替换 → 写 OutFile（`replace.cpp:371-433`）。
- 返回值：`Creplace` 的返回码（`0`/`-1`/`-2`）；`argc` 不足时打印并 `-1`。
- 调用者：`do_action:655`（`replace/rp`），传参 `(cmd.argc-1, &cmd.argv[1])`。
- 陷阱：参数槽是"动作词占 argv[0]"的约定，与 Cfile 自身"argv[1]=动作词"不同（F-37）；若 InFile==OutFile 为原地替换——先读后写，顺序安全但非原子（崩溃留下半文件）；`type` 首字符分派（386-387），非法 type 返回 -2 而非 0。

#### `int insert(int argc, char* argv[])` — `file.h:74` / `file.cpp:585-595`
- 前置条件：`argc>=7`（`file.cpp:588`，比 `Cinsert::insert` 的 `<6` 更严）；`argv[0]=动作词`、`argv[1]=input`、`argv[2]=output`、`argv[3]=insert_data`、`argv[4]=type(F/S)`、`argv[5]=offset/line/find`、`argv[6]=L/O/B/A`。
- 副作用：委托 `Cinsert::insert(argc,argv)`（594）→ 读入/插入/写盘（`insert.cpp:262-313`、187-189 等）。
- 返回值：`Cinsert` 返回码；参数不足打印并 `-1`。
- 调用者：`do_action:658`（`insert/ins`）。
- 陷阱：`Cfile::insert` 的 `argc<7` 恰好补住 `Cinsert` 在 `argc==6` 时读 `argv[6][0]` 的越界（`insert.cpp:271`）——两处阈值必须同步修改；输出文件会覆盖（`foutput.f_write`，`insert.cpp:189`）。

### 3.L 交换

#### `int swap(char* source_file, char* target_file, long start = 0, long size = -1, char* out_file = "out")` — `file.h:75` / `file.cpp:597-631`
- 前置条件：两文件可读；`0 <= start <= target.size`（605 只检查了 `start > target.size`）；`size` 应为 `-1`（表示 `src.size`）或 `0 <= size <= src.size`（**未校验**）；`out_file` 可写。
- 副作用：`src.f_read`（602）、`target.f_read`（603）；`fopen(out_file,"wb")`（609）；三段 `fwrite`：`target[0,start)`（615）、`src[0,size或src.size)`（619）、`target[start+size, target.size)`（622-626）；`fclose`（628）；所有 `fwrite` 返回值写入未使用的 `ret`（608/615/619/625）。
- 返回值：`0` 成功 / `-1` 前置失败；**不返回写出字节数、不报短写**。
- 调用者：`swap()`（636）、`do_action:665`（`swap/sw`）。
- 陷阱：`size==-1` 时 617-618 把 `write_size` 改为 `src.size`，但 622/625 仍用 `size=-1` 计算 `start+size`/`&target.addr[start+size]` → 偏移 `start-1`、长度多 1（F-03）；`size>src.size` 时 `fwrite(src.addr,1,size)` 越界读堆（F-03）；`size` 为其他负数或超大值 → `size_t` 巨量长度 → 崩溃；`start<0` 会被 605 的 `long→size_t` 比较判为 -1（幸免）；输出默认名三套不一致（§2.5）。

#### `int swap()` — `file.h:76` / `file.cpp:633-637`
- 前置条件：`src_file`/`target_file` 非空（635），`swap_start/swap_size` 已由 `set_action_parameter` 填好。
- 副作用：转调带参版，输出 `s_output_fname`。
- 返回值：转调结果。
- 调用者：`do_action:665`（`swap/sw`）。
- 陷阱：`swap_size` 存 `size_t`，CLI 的 `-1` 经 `(size_t)strtoll`（783）再 `(long)` 回转（636）在 64 位下可还原，32 位平台会失真（**需实测**）。

### 3.M 命令框架

#### `int do_action(void* a = nullptr)` — `file.h:77` / `file.cpp:639-667`
- 前置条件：`this->action` 已由 `deal_cmd` 设置；`this->cmd.argc/argv` 已指向原始命令行。
- 副作用：43 条 `if` 链（641-665），逐条 `set_main_ret(<函数返回值>)`；通过 `find`/`list`/`fr` 等向 stdout 输出；无 `else if`，每条都独立比较（互相短路不影响，但也意味着**漏写 return 后同一次调用最多命中一条**，因为 `action` 是单值）。
- 返回值：恒 `0`（666）；各动作结果只进 `main_return_value`。
- 调用者：`deal_cmd`（817）；理论上 `Object::deal_cmd(argc,argv,action,count,min)` 也会虚派发到它（`object.cpp:1501`），但 file 包不用那条路径。
- 陷阱：忽略各函数返回值的语义差异（`exist` 的 1 是命中、`compare` 的 1 是不同、`cut` 的返回值是字节数、`checksum` 是校验和）→ 退出码语义混乱（F-25）；`find/list/fr` 直接用 `cmd.argv[2..5]`，无长度校验（F-18）；`(int)f_size()` 截断（F-38）；完全没有用动作表（F-16）。

#### `int set_action_parameter(int argc, char* argv[])` — `file.h:78` / `file.cpp:669-788`
- 前置条件：`argc>=3`（`deal_cmd` 已保证）；`argv[1]` 是动作词。
- 副作用：`this->f_name = argv[2]`（674，**所有动作无条件**）；按动作分支解析：`crc`（677-681）、`cut`（683-694）、`cat`（697-713）、`copy/cp/rn/rename/mv/move`（716-724）、`compare/fc/different/diff`（727-739，缺参调 `action_help` 并 `-1`）、`fr/find_replace` 两段重复校验（742-759）、`md5` 前后缀（762-771）、`swap`（774-785，缺参 help + `-1`）；其余动作只落 `f_name`。
- 返回值：`0` 成功 / `-1` 参数不足（调用 `action_help`）。
- 调用者：`deal_cmd`（814）；若走 `Object::deal_cmd(5 参)` 则是 `object.cpp:1494`。
- 陷阱：`find/list` **完全不校验** `argv[3]`（F-18）；`fr` 的两段校验重复且第一段为空块（742-749），实际由第二段 `argc>5` 生效；`silent` 词不剔除、仍占参数槽 → 可被 `strtoll` 解析成 0（§4.3）；`cut/cat` 用 `strtoll` 不检查 `endptr`（686/689/699/702）→ 非数字静默变 0；`swap` 用 `argc<6` 要求 `argv[4]/[5]` 必填，与 help 中 `[start] [size]` 可选文案不符（`file_action.i:66`）。

#### `int deal_cmd(int argc, char* argv[])` — `file.h:79` / `file.cpp:790-820`
- 前置条件：`argc>=3`（795，否则打帮助并 `-1`）；`argv[1]` 是动作名或数字动作值。
- 副作用：`cmd.argc/argv = argc/argv`（802-803）；`get_cmd(...,"silent")>0` → `silent=1`（806，**不删除该词**）；`get_action(file_action,44,argv[1])`（809），未命中则 `atoll(argv[1])`（810）；`set_action_parameter`（814）；`do_action()`（817）。
- 返回值：`0`（成功路径恒 0，819）/ `-1`（参数不足、无动作、参数解析失败）；**丢弃 `main_return_value`**（F-17）。
- 调用者：测试 `main`（831）、`Object::dispatch_cmd`（`object.cpp:1448`，把 argv 前移一位后调用）。
- 陷阱：`get_action` 用无副作用的 3 参版本（`object.cpp:934`，安全）；数字动作回退 `atoll` 使 `file 3 ...` 直接执行 `cut`；恒返回 0 导致"退出码丢失"（F-17）；`silent` 位置敏感（见 §4.3）。

#### `int main(int argc, char* argv[])`（仅 `#if FILE_TEST`） — `file.cpp:826-833`
- 前置条件：宏 `FILE_TEST` 为真（Windows 工程 `/D FILE_TEST=1`，`winIwant/file/file/file.vcxproj:108,124`；Linux `-D$(main)_TEST=1`，`Makefile:9`）。
- 副作用：构造 `Cfile f`（830）→ `f.deal_cmd(argc,argv)`（831）→ `return f.main_return_value`（832）。`#include "all/all_h_include.h"`（827）在 Linux 上因反斜杠路径不可用（`ai/kb/10-pitfalls.md` P2）。
- 返回值：动作结果（初值 `-1`，`object.cpp:123`），不是 `deal_cmd` 的 0。
- 调用者：OS。
- 陷阱：`main` 返回的是"结果值/退出码混合体"（F-17/F-25/F-38）。

---

## 4. 虚函数与继承

### 4.1 `Object` 完整虚函数表（共 **61** 个）

> 位置：`object.h:298-299`（2 个 `execute`）+ `object.h:369-428`（59 个；其中 371 行是注释行，不计数）。brief 1.1 只写了 369-428，漏了 298-299 的 2 个 `execute`。
> 覆盖列：`✔` = `Cfile` 中以完全相同签名重新声明（override）；`隐藏` = 同名不同参（overload/hide）；`—` = 未触及。
> 全部 61 个都**未写 `override` 关键字**（C++11 起可用），编译器不做签名漂移检查。

| # | 虚函数（声明行） | Cfile 覆盖 | 说明 |
| --- | --- | --- | --- |
| 1 | `execute(void*,void*)`（298） | — | |
| 2 | `execute(void*,void*,void*)`（299） | — | |
| 3 | `set_action_parameter(int,char*[])`（369） | **✔** `file.h:78` / `file.cpp:671` | CLI 参数落字段 |
| 4 | `do_action(void*)`（370） | **✔** `file.h:77` / `file.cpp:639` | 43 条 if 链 |
| 5 | `get_class()`（372） | — | |
| 6 | `where()`（373） | — | |
| 7 | `who()`（374） | — | |
| 8 | `when()`（375） | — | |
| 9 | `my_size()`（376） | — | `Cfile` 未提供 `my_size`（违反 `ai/kb/08-conventions.md` B 表"每类提供 my_size"） |
| 10 | `how()`（377） | — | |
| 11 | `func(void*)`（378） | **✔** `file.h:64` / `file.cpp:366` | 逐文件回调（`Cpath::execute`） |
| 12 | `create(void*)`（379） | **✔** `file.h:65` / `file.cpp:393` | 建/截断文件 |
| 13 | `my_init(void*)`（380） | **✔** `file.h:29` / `file.cpp:11` | 构造期两段初始化 |
| 14 | `my_exit(void*)`（381） | — | |
| 15 | `my_clear(void*)`（382） | — | |
| 16 | `deal_cmd(int,char*[])`（383） | **✔** `file.h:79` / `file.cpp:790` | 重写六步 |
| 17 | `deal_cmd(int,char*[],Action*,int,int)`（384） | — | 通用六步版，file 包未用 |
| 18 | `display(void*)`（385） | — | |
| 19 | `display(Object*)`（386） | — | |
| 20 | `deploy(void*)`（387） | — | |
| 21 | `different(void*)`（388） | 隐藏（`file.h:70-71`） | `different(char*)` ≠ `different(void*)` |
| 22 | `question(void*)`（389） | — | |
| 23 | `url(void*)`（390） | — | |
| 24 | `vray(void*)`（391） | — | |
| 25 | `style(void*)`（392） | — | |
| 26 | `image(void*)`（393） | — | |
| 27 | `audio(void*)`（394） | — | |
| 28 | `video(void*)`（395） | — | |
| 29 | `get(void*)`（396） | — | |
| 30 | `help(void*)`（397） | — | |
| 31 | `ui(void*)`（398） | — | |
| 32 | `event(void*)`（399） | — | |
| 33 | `task(void*)`（400） | — | |
| 34 | `transaction(void*)`（401） | — | |
| 35 | `commit(void*)`（402） | — | |
| 36 | `interrupt(void*)`（403） | — | |
| 37 | `callback(void*)`（404） | — | |
| 38 | `exception(void*)`（405） | — | |
| 39 | `message(void*)`（406） | — | |
| 40 | `feedback(void*)`（407） | — | |
| 41 | `past(void*)`（408） | — | |
| 42 | `rollback(void*)`（409） | — | |
| 43 | `previous(void*)`（410） | — | |
| 44 | `future(void*)`（411） | — | |
| 45 | `next(void*)`（412） | — | |
| 46 | `reservation(void*)`（413） | — | |
| 47 | `current(void*)`（414） | — | |
| 48 | `condition(void*)`（415） | — | |
| 49 | `depend(void*)`（416） | — | |
| 50 | `environment(void*)`（417） | — | |
| 51 | `context(void*)`（418） | — | |
| 52 | `secure(void*)`（419） | — | |
| 53 | `runme(void*,void*)`（420） | — | |
| 54 | `transfer(void*,void*,Object*)`（421） | — | |
| 55 | `go(void*)`（422） | — | |
| 56 | `register_signal(int)`（423） | — | |
| 57 | `rejoin_signal(int)`（424） | — | |
| 58 | `copy(uint8_t*,uint8_t*,int64_t)`（425） | 隐藏（`file.h:56-57`） | `Cfile::copy()`/`copy(char*,char*)` 是不相干的重载 |
| 59 | `copy(uint8_t*,uint8_t*,uint8_t*)`（426） | 隐藏 | 同上 |
| 60 | `before_object(void*)`（427） | — | |
| 61 | `after_object(void*)`（428） | — | |

### 4.2 `Cfile` 覆盖的 6 个虚函数（修正 task-2 的说法）

task-2 写"3 个虚函数 my_init/do_action/set_action_parameter，另 func/create/rm 等是隐藏而非覆盖"。按签名逐条实读，正确结论是：**覆盖 6 个**，其中 `func` 与 `create` 是**真正的覆盖**（参数表完全相同），`rm/rn/cat/...` 在基类里根本没有同名虚函数（是新名字），只有 `different`/`copy` 属于隐藏。

| 基类虚函数 | Cfile 声明 | 判定依据 | 判定 |
| --- | --- | --- | --- |
| `virtual int my_init(void*)` `object.h:380` | `int my_init(void* p=nullptr);` `file.h:29` | 名字/参数/返回类型完全一致 | **override** |
| `virtual int do_action(void*)` `object.h:370` | `int do_action(void* a=nullptr);` `file.h:77` | 同上 | **override** |
| `virtual int set_action_parameter(int,char*[])` `object.h:369` | 同签名 `file.h:78` | 同上 | **override** |
| `virtual int func(void*)` `object.h:378` | `int func(void* p=nullptr);` `file.h:64` | 同上 | **override** |
| `virtual int create(void*)` `object.h:379` | `int create(void* p=nullptr);` `file.h:65` | 同上 | **override** |
| `virtual int deal_cmd(int,char*[])` `object.h:383` | `int deal_cmd(int argc,char*[]);` `file.h:79` | 同上 | **override** |
| `virtual int different(void*)` `object.h:388` | `different(char*,char*,char*)` / `different(char*)` | 参数表不同 | 隐藏（非覆盖） |
| `virtual int64_t copy(uint8_t*,...)` `object.h:425-426` | `copy()` / `copy(char*,char*)` | 参数表不同 | 隐藏（非覆盖） |
| 无同名基类函数 | `rm`、`rn`、`cat`、`cut`、`f_read` 等 | 基类无 `rm/rn/...` | 新名字（既非覆盖也非隐藏） |

补充：`CmyMemory::my_init`（`myMemory.cpp:3-9`）也覆盖 `Object::my_init`，`Cfile::my_init` 是三层链中的最后一层；`Cfile` 构造完成后 `name="Cfile"`（不再带 `Object` 构造时追加的 id 后缀，见 `ai/kb/10-pitfalls.md` P8）。

### 4.3 派生类 `Cmain` 的再覆盖

`Cmain : public Cfile`（`main.h:7`）声明了 `my_init`、`do_action`、`deal_cmd`（`main.h:11,14,15`），对应定义 `main.cpp:9,59,66`。它复用 `Cfile` 的 `is_exist_func`/`f_append`/`f_read`，但 `deal_cmd` 只认 `main_action` 表（`main.cpp:80`），`do_action` 只处理 `create_main`（`main.cpp:62`）。

### 4.4 继承相关陷阱清单

1. **构造期虚派发**：`Cmain::Cmain()` 先跑 `Cfile::Cfile()`（`file.cpp:28-31`），其中 `this->my_init()` 派发到 `Cfile::my_init`，然后 `Cmain` 构造函数体再调 `Cmain::my_init`。两段初始化必须都写全，否则字段漏初始化。
2. **基类指针删除**：`Object* o = new Cfile; delete o;` → `~Object` 非虚（`object.h:250`）→ UB（`CmyMemory::addr` 不释放，且可能只跑部分析构）。见 F-15。
3. **按值传参/返回**：无拷贝控制，`Cfile` 按值传递会复制 `addr`/`ap_fs` → 双 free / 流状态共享（F-15）。
4. **`silent` 位置敏感**：`get_cmd` 从尾向头扫到即返回下标（`object.cpp:1649-1657`），`deal_cmd` 只判断 `>0`（`file.cpp:806`），词不删除；因此 `file cat f silent` 的 `silent` 会落在 `argv[3]` 被 `strtoll` 解析为 0（`file.cpp:699`），而 `file cat f 5 silent` 的 `display_type` 位（`argv[5]`）= `"silent"` 不匹配任何枚举 → 保持默认。参数越靠后又越容易被 silent 顶掉。
5. **`cmd` 上下文耦合**：`func`/`do_action` 直接用 `this->cmd.argv`，非 CLI 路径（直接调成员函数）下 `cmd.argv` 是 `nullptr`（`object.cpp` 构造未初始化 `cmd`，`Ccmd` 构造函数把 `argv=nullptr`，`object.h:129`）→ `fr` 回调必崩（F-24）。

---

## 5. `CfileAllot` / `CfileMem` 全 API

> `CfileAllot` 只出现在自己的测试 `main`（`fileAllot.cpp:165-171`）中，**生产代码零调用者**：它既没有被 `Cfile` 使用，也不在 `do_action` 里。定位是"未接入的 worker/参考实现"。
> 它与 `Cfile` 用**两套分配器**：`CfileAllot` 用 `malloc/free`，`CmyMemory` 用 `new[]/delete[]`。

### 5.1 `CfileMem`（POD，`fileAllot.h:7-18`）

| 成员 | 类型 | 行 | 语义 |
| --- | --- | --- | --- |
| `start` | `char*` | 12 | 缓冲区首地址（`malloc` 所有） |
| `current` | `char*` | 13 | 游标 |
| `end` | `char*` | 14 | `start + read_size` |
| `file_size` | `size_t` | 15 | `fsize()` 结果 |
| `read_size` | `size_t` | 16 | 实际 `fread` 字节数 |
| `empty` | `bool` | 17 | `file_size>0` 时置 false |

- `CfileMem::CfileMem()`（`fileAllot.cpp:4-7`）→ `clear()`。
- `void clear()`（`fileAllot.cpp:9-17`）：6 个字段清零（`start=current=end=0`、`empty=true`）。**只清结构不释放内存**——`clear()` 前必须先 `freeMe()`，否则泄漏。

### 5.2 `CfileAllot : public Object`（`fileAllot.h:20-43`）

| # | 成员 | 签名 | 定义行 | 行为 / 返回值 / 陷阱 |
| --- | --- | --- | --- | --- |
| 1 | 构造 | `CfileAllot()` | 26-30 | `my_init()` + `clear()`；不分配 |
| 2 | 构造 | `CfileAllot(char* fname)` | 32-37 | 构造即读盘：`allot(fname,&file_m)`；失败被吞 |
| 3 | 构造 | `CfileAllot(FILE* fp)` | 39-44 | 构造即读流；不接管 `fp` 所有权 |
| 4 | 析构 | `~CfileAllot()` | 46-49 | `freeMe()`；非虚（同 F-15 问题） |
| 5 | 初始化 | `int my_init(void* p=nullptr)` | 19-24 | 只设 `name/alias`；不初始化 `file_m`（由构造里的 `clear()` 负责）；恒返回 0 |
| 6 | 清空 | `void clear()` | 64-67 | 委托 `file_m.clear()`（不释放） |
| 7 | 清空 | `void clear(CfileMem* p)` | 69-72 | 委托 `p->clear()`；不判空 |
| 8 | 分配 | `int allot(FILE* fp)` | 74-77 | 委托 #9 |
| 9 | 分配 | `int allot(FILE* fp, CfileMem* p)` | 79-96 | `fsize`→`malloc(file_size+1)`→`fseek(0)`→`fread`→置 `end/current`→`*end='\0'`；返回 `0` 成功、`1` fsize 失败、`2` malloc 失败、`3` ferror；**把 `fp` 位置留在 EOF**（副作用）；`p->start` 非空时先 `freeMe` |
| 10 | 分配 | `int allot(char* fname)` | 98-101 | 委托 #11 |
| 11 | 分配 | `int allot(char* fname, CfileMem* p)` | 103-113 | `fopen("rb")` 失败 `printf` 并返回 `EOF`（-1，与 #9 的 1/2/3 错误码混用）；成功后 `fclose` |
| 12 | 尺寸 | `size_t fsize(FILE* fp)` | 115-119 | `fseek(END)+ftell`；`ftell` 返回 `long`，32 位平台 >2GB 溢出（源码注释自认，118）；失败 `-1`→`SIZE_MAX` |
| 13 | 显示 | `void display(CfileMem* p, bool binary=false)` | 121-129 | 从 `p->start` 到 `p->end` 逐字节 `printf`；不判空 |
| 14 | 显示 | `void display(bool binary=false)` | 131-134 | 委托 #13（`file_m`） |
| 15 | 显示 | `void display(char* cp, size_t count, bool binary=false)` | 136-144 | 按 `count` 逐字节；不判 `cp` 空 |
| 16 | 分词 | `int token(const char* delimit)` | 146-157 | `strtok` **原地改写**缓冲区（149）；循环丢弃每个 token；`token>=end` 时置 null（154）；恒返回 0（失败仅 `-1` 当 `start` 空） |
| 17 | 分词 | `int token()` | 159-162 | 委托 `token("\n\r")` |
| 18 | 释放 | `void freeMe()` | 51-54 | 委托 #19（`file_m`） |
| 19 | 释放 | `void freeMe(CfileMem* p)` | 56-62 | `p->start` 非空时 `free(p->start)` 再 `p->clear()` |
| 20 | 测试 main | `int main()`（`#if FILEALLOT_TEST`） | 165-171 | 读自身源文件并显示 |

API 契约要点：
- **前置条件**：#9 要求 `fp` 可 seek（管道/终端失败）；#11 要求 `fname` 可打开；#16 要求 `file_m.start` 非空。
- **副作用**：`allot` 破坏 `FILE*` 当前位置；`token` 破坏缓冲区内容（不可重复使用原数据）。
- **返回值**：`allot` 系 `0` 成功、`1/2/3`/`EOF` 混用；`fsize` 返回 `size_t` 且失败 `-1` → `SIZE_MAX`；`token` 恒 0，无法知道 token 数。
- **调用者**：仅构造/析构/自身测试；无跨包调用。
- **缺陷**：无拷贝控制（默认拷贝 → double free，F-35）；`freeMe` 与 `clear` 的职责分裂易泄漏；`fsize` 32 位截断（F-33）；`token` 原地改写 + 丢结果（F-34）；与 `CmyMemory` 分配器不一致。

---

## 6. 能力矩阵：`Cfile` vs PHP Filesystem 函数（`doc/file/file.txt`）

> 基准：`doc/file/file.txt` 共 82 行，第 1 行是标题，第 2-82 行是 **81** 个函数名（brief 写"约 80 个"，实为 81）。
> 数据源卫生：该文件是 PHP 手册粘贴物，其中 **19 个函数名夹带 U+200B 零宽空格**（如 `disk_​free_​space`、`is_​file`、`file_​exists`、`realpath_​cache_​get`），直接 `grep`/复制会造成"看起来一样但匹配不上"；本文表格一律按可见字符（无零宽）书写，并在自检笔记记录了该现象。
> 状态定义：`✅ 已覆盖` = 有直接对应的公开 API 且主语义一致；`◐ 部分覆盖` = 有对应但能力/语义有明显缺口；`❌ 缺失` = 无对应 API。全表 80 行覆盖 81 个函数名（`is_writable`/`is_writeable` 合行，`disk_free_space`/`diskfreespace` 分列）。
> 统计：**✅ 6 个（7.4%）、◐ 9 个（11.1%）、❌ 66 个（81.5%）**。

### 6.1 文件内容读写（24 个）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 1 | `fclose` | — | ❌ | 无句柄 API；`ap_fs` 是 public 成员，可绕过（Cfile 未封装） |
| 2 | `feof` | — | ❌ | |
| 3 | `fflush` | — | ❌ | `f_append` 直接 `close`，无 flush 语义 |
| 4 | `fgetc` | — | ❌ | |
| 5 | `fgetcsv` | — | ❌ | |
| 6 | `fgets` | — | ❌ | 无按行读取 API；`Ctext_line::split_line` 属 text 包内部 |
| 7 | `fgetss` | — | ❌ | |
| 8 | `file` | — | ❌ | 无"按行转数组"API |
| 9 | `file_get_contents` | `f_read`（114/146） | ✅ | 整文件读入 `addr` |
| 10 | `file_put_contents` | `f_write`（513/532） | ◐ | 无 `FILE_APPEND`、无原子写、无返回字节数语义 |
| 11 | `fopen` | — | ❌ | |
| 12 | `fpassthru` | `cat`（235）/`read` 动作（641） | ◐ | 输出到 stdout，但无字节计数/无句柄 |
| 13 | `fputcsv` | — | ❌ | |
| 14 | `fputs` | `f_append`（63） | ◐ | 追加语义、无返回值/错误 |
| 15 | `fread` | `f_read`（114） | ◐ | 只能整文件，无 offset/length/流式 |
| 16 | `fscanf` | — | ❌ | |
| 17 | `fseek` | — | ❌ | |
| 18 | `fstat` | — | ❌ | 见 §6.2 的 `stat` |
| 19 | `ftell` | — | ❌ | |
| 20 | `ftruncate` | `create`（393） | ❌ | `create` 的 trunc 是副作用，不是可指定长度的截断 API |
| 21 | `fwrite` | `f_write`（513） | ◐ | 无句柄/偏移/短写状态 |
| 22 | `readfile` | `cat`（235）/`read` 动作 | ◐ | 打印语义近似，返回值不同（PHP 返回字节数） |
| 23 | `rewind` | — | ❌ | |
| 24 | `set_file_buffer` | — | ❌ | |

### 6.2 元数据与判断（24 行 / 25 个函数名）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 25 | `fileatime` | — | ❌ | |
| 26 | `filectime` | — | ❌ | |
| 27 | `file_exists` | `is_exist`（44/57） | ✅ | 目录/特殊文件语义平台相关（需实测），TOCTOU（F-30） |
| 28 | `filegroup` | — | ❌ | |
| 29 | `fileinode` | — | ❌ | |
| 30 | `filemtime` | — | ❌ | |
| 31 | `fileowner` | — | ❌ | |
| 32 | `fileperms` | — | ❌ | |
| 33 | `filesize` | `f_size`（96） | ✅ | `f_size()` 无参版有 off-by-one（F-02） |
| 34 | `filetype` | — | ❌ | |
| 35 | `is_dir` | — | ❌ | 目录只能经 `find/list` 侧面观察 |
| 36 | `is_executable` | — | ❌ | |
| 37 | `is_file` | — | ❌ | |
| 38 | `is_link` | — | ❌ | |
| 39 | `is_readable` | — | ❌ | 只有"能否 `ifstream` 打开"的隐式判定 |
| 40 | `is_uploaded_file` | — | ❌ | Web 专用 |
| 41 | `is_writable` / `is_writeable` | — | ❌ | 两者是同一能力（PHP 别名），此处合并计 2 个函数名 |
| 42 | `lstat` | — | ❌ | |
| 43 | `stat` | — | ❌ | |
| 44 | `clearstatcache` | — | ❌ | PHP 特有缓存 |
| 45 | `linkinfo` | — | ❌ | |
| 46 | `realpath` | — | ❌ | |
| 47 | `realpath_cache_get` | — | ❌ | |
| 48 | `realpath_cache_size` | — | ❌ | |

> 编号 41 行同时覆盖 `is_writable` 与 `is_writeable` 两个 PHP 函数名。整个 §6.2 共 24 行、覆盖 25 个函数名；因此全表 80 行覆盖 81 个函数名（§6.4 的 glob 等 8 行、§6.6 有 1 行覆盖 2 个别名）。

### 6.3 复制 / 改名 / 删除（4 个）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 49 | `copy` | `copy`（276/281）→`cut` | ✅ | 整文件读写；无元数据/权限复制 |
| 50 | `delete` | `rm`（408，别名） | ◐ | 只删普通文件；无递归/目录 |
| 51 | `rename` | `rn`（422） | ✅ | 无跨卷回退、无覆盖保护 |
| 52 | `unlink` | `rm`（408） | ✅ | `delete` 的 PHP 别名族 |

### 6.4 目录与创建（8 个）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 53 | `glob` | `find`/`list`（315/324） | ◐ | `term` 是 `strstr` 子串过滤（`path.cpp:77`），非 glob 语法 |
| 54 | `fnmatch` | — | ❌ | |
| 55 | `mkdir` | — | ❌ | |
| 56 | `rmdir` | — | ❌ | `remove()` 对空目录的跨平台行为未封装 |
| 57 | `tempnam` | — | ❌ | |
| 58 | `tmpfile` | — | ❌ | |
| 59 | `touch` | — | ❌ | |
| 60 | `umask` | — | ❌ | |

### 6.5 权限 / 属主 / 链接（9 个）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 61 | `chgrp` | — | ❌ | |
| 62 | `chmod` | — | ❌ | |
| 63 | `chown` | `create`（间接） | ❌ | 只能靠进程 umask/默认权限，无显式控制 |
| 64 | `lchgrp` | — | ❌ | |
| 65 | `lchown` | — | ❌ | |
| 66 | `link` | — | ❌ | |
| 67 | `symlink` | — | ❌ | |
| 68 | `readlink` | — | ❌ | |
| 69 | `flock` | — | ❌ | 无文件锁；并发写 `ap_fs` 无保护 |

### 6.6 进程 / 磁盘 / 其他（11 个函数名 / 10 行）

| # | PHP 函数 | Cfile 对应 | 状态 | 说明 |
| --- | --- | --- | --- | --- |
| 70 | `popen` | `merge`（538/556） | ◐ | 用 `system()` 拼命令，非进程句柄，且存在注入（F-05） |
| 71 | `pclose` | — | ❌ | 无 `popen` 句柄可关 |
| 72 | `disk_free_space` | — | ❌ | |
| 73 | `disk_total_space` | — | ❌ | |
| 74 | `diskfreespace` | — | ❌ | 同上（PHP 别名） |
| 75 | `parse_ini_file` | — | ❌ | |
| 76 | `parse_ini_string` | — | ❌ | |
| 77 | `basename` | — | ❌ | `Cpath::push_back` 有拼接但无反向解析 |
| 78 | `dirname` | — | ❌ | |
| 79 | `pathinfo` | — | ❌ | |
| 80 | `move_uploaded_file` | — | ❌ | Web 专用 |

### 6.7 能力矩阵小结

| 能力域 | PHP 函数数 | ✅ | ◐ | ❌ | Cfile 的实际能力 |
| --- | --- | --- | --- | --- | --- |
| 内容读写/流式 | 24 | 1 | 6 | 17 | 只有"整文件读 + 全量写"，缺流式/句柄层 |
| 元数据/判断 | 25 | 2 | 0 | 23 | 只有 exists/size，缺 stat 家族 |
| 复制/改名/删除 | 4 | 3 | 1 | 0 | 基本满足普通文件 |
| 目录/创建 | 8 | 0 | 1 | 7 | 目录只能递归列出，不能创建/删除 |
| 权限/属主/链接 | 9 | 0 | 0 | 9 | 全缺 |
| 进程/磁盘/路径 | 11 | 0 | 1 | 10 | 无磁盘/路径解析；`system` 代替 popen |
| **合计** | **81** | **6** | **9** | **66** | 覆盖率 7.4%（含部分覆盖 18.5%） |

> 注：PHP 自身的"流抽象（stream wrapper）"在 Cfile 中没有对应物；Cfile 的 18 个动作（CLI）中真正做文件内容的只有 `read/cat/cut/copy/f_write`（经 swap/merge 等间接），校验只有 `checksum/crc/md5`。做"文件工具"定位可用，做"文件库/API"定位远不够。

---

## 7. 计数核对与与 brief 的不一致

| 项 | brief / task-2 说法 | 实读结果 | 证据 |
| --- | --- | --- | --- |
| `Cfile` 公有数据成员 | 14（task-2） | **12**（`file.h:14-24`） | 逐行清点，见 §1.2 |
| `file.h` 声明数 | 44（brief 1.2） | **54**（3 构造/析构 + 51 成员函数） | 函数声明行 26-79 共 54 条（行 23 的 `size_t swap_start, swap_size;` 是数据成员，不计） |
| `file.cpp` 成员函数定义 | 39（brief 1.2 / task-2） | **51 个逻辑成员函数 / 52 个定义点**（`merge` 平台宏两次），加 3 构造/析构与 `main` 共 **56** 个定义点 | `file.cpp` 逐行清点 |
| `CfileAllot::allot` 重载数 | 5（brief 1.5） | **4**（`fileAllot.h:31-34`） | `fileAllot.cpp:74,79,98,103` |
| `Object` 虚函数 | 369-428 共 60 个（brief 1.1 隐含） | **61**（含 `object.h:298-299` 的 2 个 `execute`；369-428 区间内 371 是注释行） | §4.1 |
| `Object::~Object` 行号 | `object.h:249`（brief 1.1） | **`object.h:250`**（249 是构造函数声明） | `object.h:249-250` |
| `Cfile` 覆盖的虚函数 | 3 个（my_init/do_action/set_action_parameter），func/create 属隐藏（task-2） | **6 个**：+ `func`、`create`、`deal_cmd` | §4.2 |
| `f_append` / `f_write` / `crc` 重载数 | 6 / 3 / 2 | 6 / 3 / 2（一致） | §2.2-2.4 |
| `cat` 重载数 | "2 个 cat/cut/copy"（task-2 表述含糊） | `cat` **1** 个；`cut` 2 个；`copy` 2 个 | `file.h:53-57` |
| `doc/file/file.txt` 函数数 | 约 80 个（brief 1.7/§7） | **81** 个（行 2-82） | §6 |

> 声明数复核方法：`file.h` 中函数声明行为 26,27,28,29,30,31,32-37(6),38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79 = **54**（其中 26/27/28 是构造/析构，其余 51 是成员函数）。若把 `file.h:23` 的 `size_t swap_start, swap_size;` 也算进去会得到 55，但那不是函数。
> 定义点复核方法：`file.cpp` 中 `Cfile::` 定义点 56 个（行 11,28,33,39,44,57,63,77,83,89,96,107,114,146,152,167,173,197,203,214,219,227,235,245,271,276,281,286,292,297,310,315,324,329,341,366,393,408,422,435,456,467,502,513,526,532,538,556,573,585,597,633,639,671,790,828），最后一个 `828` 是 `main` 不是成员函数 → 55 个成员定义点，其中 `merge` 两个（538/556）是同一逻辑函数的平台分支 → **51 个逻辑成员函数**。

---

## 8. 本文标注"需实测"的项

| 项 | 为什么要实测 | 建议验证方式 |
| --- | --- | --- |
| `f_append("a","b")` 字面量→`char*` | 标准 C++11 起 ill-formed，GCC/MSVC 以兼容扩展接受 | 用 `-std=c++11 -pedantic-errors` 编译 |
| `f_append(nullptr)` / `f_append(nullptr,nullptr)` 二义性 | 依赖重载集与指针转换 | 编译试错 |
| `f_write(name, addr, 0)` 是否二义 | 第三参 `0` 可作 `size_t` 也可作 null pointer | 编译试错 |
| `is_exist` 对目录返回 1 | `fstream` 打开目录：Linux（libstdc++）与 Windows（MSVC）行为不同 | 双平台跑 `file exist <dir>` |
| `remove()` 对空目录 | POSIX `remove`=rmdir、Windows `remove` 只删文件 | 双平台实测 |
| `swap` 在 32 位平台 `size_t`↔`long` 往返 | `swap_size` 存 `size_t`、`swap()` 转子 `long` | 32 位构建/`-m32` |
| `system()` 返回码编码 | POSIX 是 `wait(status)`，Windows 是子进程退出码 | 双平台跑 `merge` 一个不存在的文件 |
| 目录 `f_size`/`f_read` 行为 | 平台文件系统差异 | 双平台实测 |
| `Cpath::list` 在 Linux 的 `char*` 路径 | Windows 专有 `list(char*,...)` 重载（`path.h:21-23`）；Linux 走 `DIR_T*`＝`char*` 的同一版本 | 双平台编译 + 运行 `find` |

---

## 9. 版本记录

- 2026-11-28：首版草稿，基于 `src/` 2024-06-22 快照实读；行号均为该快照行号。若 `src/` 更新，需重跑 §7 的计数脚本并抽查行号。


