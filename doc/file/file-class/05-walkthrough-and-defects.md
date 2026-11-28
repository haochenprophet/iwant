# 05 `file.cpp` 逐段精读与缺陷清单 F-01…F-40（草稿）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/05-walkthrough-and-defects.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 对象：`src/file/file.cpp`（834 行，2024-06-22 快照）+ 直接依赖 `file.h`、`file_action.*`、`fileAllot.*`、`object/`、`memory/`、`output/display.cpp`、`algorithm/{replace,insert}`、`math/{crc,md5}`、`text/text_line.cpp`、`path/path.cpp`、`main/main.cpp`。
> 方法：按 `_brief.md` 1.2 的分组逐段读；每段给「意图 / 实现 / 问题」；所有缺陷给证据行号、触发条件、影响、修复方向。行号全部实读核对，未核实处标「需实测」。
> 编号规则：**F-01…F-20 严格对应 brief 1.7 的 20 条种子**（映射见 §C.2），**F-21…F-40 为本次新挖**（不与种子重复；同一根因若必须在不同函数上分别修，拆成不同条目）。
> 严重度：`S1` 崩溃/数据损坏；`S2` 错误结果/安全；`S3` 资源/性能；`S4` 风格/可维护性。

---

## A. 逐段精读

### A.0 文件头与整体（`file.cpp:1-9`）
- **意图**：单 TU 组织——`file.h` 声明、`file_action.i` 数据表、标准头与 5 个依赖头。
- **实现**：见 `file.cpp:1-9`；`file_action.i` 带守卫但内含定义（F-40）；`<string.h>/<stdlib.h>` 未显式包含，靠传递包含。
- **问题**：include 缺标准头（CS-06）；`file.h:5` 多 include `algorithm/search.h` 未使用；`#include "file_action.i"` 是 ODR 隐患（F-40）。

### A.1 `my_init` / 构造 / 析构（`file.cpp:11-42`）
- **意图**：把 12 个数据成员归零、给输出名与显示类型默认值，构造即可用。
- **实现**：`my_init`（11-26）逐字段赋值；`Cfile()`（28-31）只调 `my_init`；`Cfile(char*)`（33-37）构造即 `f_read`；`~Cfile`（39-42）只关 `ap_fs`。
- **问题**：指针字段靠 `my_init` 而非成员初始化列表（若有人只 `memset`/只调基类构造会漏）；`Cfile(char*)` 吞掉读盘失败；析构非虚（F-15）；无拷贝控制（F-15）。

### A.2 `is_exist`（`file.cpp:44-61`）
- **意图**：判断文件是否存在，CLI 的 `exist/ex`。
- **实现**：`fstream` 以 `in` 打开成功即 1（49-51）；`silent==0` 打印 `is_exist=`（53）；无参版判 `f_name` 空（59）。
- **问题**：以"能否打开读"代替 `stat`，目录/特殊文件语义平台相关、TOCTOU、stdout 污染（F-30）；成功返回 1 违反返回码约定（F-25 的一部分）。

### A.3 `f_append` 六重载（`file.cpp:63-93` + `286-295`）
- **意图**：向文件追加字符串，为 `Ccode` 生成源码与 `Cmain` 生成 main 服务。
- **实现**：全部收敛到 `(char*,char*)` 版；`in|out|app` 打开（69）、`<<` 写入（72）、立刻 `close`（73）、恒 `return 0`（74）。
- **问题**：不检查 open/写/close 状态 → 失败报成功（F-08）；与 `create` 共享 `ap_fs`（F-31）；`(string*,string*)`/`(string*)` 版不解引用判空（79/294，F-39）；`(string,string)` 组合无法调用（§02 §2.2 的决议表）。

### A.4 `f_size`（`file.cpp:96-112`）
- **意图**：取文件大小；`f_size()` 复用已读入的缓冲区大小。
- **实现**：带参版 `ifstream + seekg(end) + tellg`（98-101）并打印（103）；无参版 `size>0` 时 `return size-1`（109）。
- **问题**：`size_t` 返回 `-1`（99/110，F-19）；无参版 off-by-one（F-02）；`tellg` 失败无检查；目录行为平台相关（F-30）。

### A.5 `f_read`（`file.cpp:114-144`）
- **意图**：把文件读进 `CmyMemory::addr`，供 checksum/crc/cat/cut/f_find/compare 使用。
- **实现**：`tellg` 取长度（119-120）→ `allot(len+1,FileData_T,MY_MEMORY_REALLOT)`（122）→ `read(addr,len)`（131）→ `addr[len]='\0'`（139）→ `size=len`（140）→ `close`。
- **问题**：短读仍以 `len` 为有效长度（F-07）；`size` 与分配容量脱钩导致 realloc 快路径失效（§02 §3.D）；失败不清旧状态；`nullptr` 未校验（F-39）；整文件读入的内存模型（P1 区话题，这里只记为约束）。

### A.6 `checksum`（`file.cpp:152-171`）
- **意图**：逐字节求和，做一个最廉价的完整性校验。
- **实现**：复用 `f_read`（156）→ `unsigned char` 逐字节累加（158-161）→ 出参（162）+ 打印（163）→ `return check_sum`（164）。
- **问题**：返回"结果值"当状态码，且 `unsigned→int` 溢出（F-06）；整文件驻留；未初始化区参与（F-07）。

### A.7 `crc`（`file.cpp:173-201`）
- **意图**：用 `Ccrc` 的 21 种算法之一算 CRC。
- **实现**：`f_read`（178）→ `Ccrc::execute(func,addr,size,&out)`（183/187）→ 出参（192）+ 打印（193）→ 返回 `execute` 的状态。
- **问题**：`crc()` 单参数是算法名而非文件名（§02 §2.4 的 API 陷阱）；`crc_func` 来自 `argv[3]`、CLI 层用 `strstr(...,"crc")` 做白名单（`file.cpp:679`）——非 crc 前缀的合法算法名（当前 21 个都带 `crc` 前缀，所以暂不出错）会被静默忽略；整文件驻留。

### A.8 `md5` / `before_md5` / `after_md5`（`file.cpp:203-233`）
- **意图**：MD5 摘要，支持前后缀打印（`md5 <file> [before] [after]`）。
- **实现**：`before_md5()`（207）→ `Cmd5::file`（208，内部 1KB 流式，`md5.cpp:162-183`）→ `display(false)` 打印（209）→ `after_md5()`（210）补换行。
- **问题**：前后缀打印钩子返回 `-1` 表示"没设"、却被 `md5` 用来判断是否补换行（210）；打印不受 `silent` 控制；`Cmd5::file(char*)` 吞掉内层失败（`md5.cpp:199-201`）；`md5()` 不判空（F-39）。

### A.9 `cat`（`file.cpp:235-243`）
- **意图**：按 `[start] [size] [DisplayType]` 显示文件片段。
- **实现**：`f_read()`（237）→ 两次 clamp（238-239）→ `Cdisplay::display(addr+start, addr+size, t)`（241）。
- **问题**：end 指针用 `addr+size` 而非 `addr+start+size`（F-01）；`start>size` 时无符号下溢（F-21）；`string` 类型忽略 end（`display.cpp:113`）。

### A.10 `cut` / `copy`（`file.cpp:245-284`）
- **意图**：按区间切出文件片段（`cut`），整文件复制（`copy`）。
- **实现**：`cut` 打印参数（247）→ `f_read`（249，返回值丢弃）→ 越界检查并 `return 0`（251-255）→ `fopen`（258）→ 截断长度（263）→ `fwrite`（265）→ 返回字节数（268）。`cut()` 取 `range_start/range_amount/s_output_fname`（273）。`copy()`=`cut(f_name,0,-1,s_output_fname)`（278）；`copy(f,t)`=`cut(f,0,-1,t)`（283）。
- **问题**：忽略读失败、越界假成功（F-13）；返回字节数当状态（F-25）；默认输出名静默覆盖（F-20）；`copy` 与基类 `copy` 同名隐藏（§02 §2.6）。

### A.11 `f_find`（`file.cpp:297-313`）
- **意图**：在文件内容里找子串，返回缓冲区指针，供 `is_exist_func` 迭代。
- **实现**：条件 `size==0 || f_name!=f_name` 时重读（299-302）→ `start` 缺省 `addr`（304）→ 只检查上界（305）→ `strstr(start,str)`（307）。两参版用 `this->f_name`（312）。
- **问题**：`strstr` 遇 NUL 停止 → 二进制不安全；`f_name` 为 null 时字符串比较 UB；下界未校验；返回指针的缓存生命期（F-12/F-36）。

### A.12 `find` / `list`（`file.cpp:315-327`）
- **意图**：列目录（`<dir> <term>`，递归、term 过滤），`list` 为 `find` 别名。
- **实现**：打印 `dir=%s\%s`（318）→ `Cpath p; p.list(dir,term,0,1,1)`（319）→ `p.display()`（320）。`list` 直接 `return find(dir,term)`（326）。
- **问题**：不校验参数（F-18）；硬编码反斜杠、不受 silent 控制（F-32）；`term` 是子串过滤而非 glob；递归无符号链接环检测（`path.cpp:59-75`）。

### A.13 `find_relpace`（`file.cpp:329-337`）
- **意图**：递归对目录内文件做查找替换（`fr`）。
- **实现**：打印（332）→ `p.list(dir,term,0,1,1)`（333）→ `p.execute(this)`（335）。`find/target` 形参不参与（见 `func`）。
- **问题**：形参装饰化、依赖 `cmd.argv`（F-24）；返回值恒 0；`p.display()` 被注释（334）→ 无命中反馈。

### A.14 `is_exist_func`（`file.cpp:341-364`）
- **意图**：判断文件里是否定义了 C/C++ 函数 `func_name`（"空白 + 名字 + `(`"模式），供 `Cmain` 查 `main()`。
- **实现**：`while(1)` 循环 `f_find`（346-348）→ 检查 `*(cp-1)` 是否空白（351）→ 打印（356）→ 跳过 `len` 后看 `(` 或跳过空白再看 `(`（359-361）。
- **问题**：`cp==addr` 时 `*(cp-1)` 越界（F-10）；空 `func_name` 死循环；`dispaly` 拼写（CS-05）。

### A.15 `func`（`file.cpp:366-391`）
- **意图**：作为 `Cpath::execute` 的回调，对每个文件执行 `fr` 替换或 `read/cat` 读取。
- **实现**：`fr/find_replace` 时按平台调 `Creplace::replace(p,p,cmd.argv[4],cmd.argv[5])`（370-382）；`read/cat` 时 `f_read(p)`（385-388）；其它返回 0。
- **问题**：`fr` 忽略替换返回值（F-27）；`cmd.argv` 耦合（F-24）；Windows `wc_s` 有损转换；`read/cat` 反复覆盖同一缓冲区。

### A.16 `create`（`file.cpp:393-406`）
- **意图**：创建/清空文件，供 `Ccode` 生成新文件。
- **实现**：`p==nullptr` 用 `f_name`，否则先把 `p` 写入 `f_name`（403）→ `ap_fs.open(in|out|trunc)`（398/404）→ **不关**、不查失败。
- **问题**：失败静默（F-09）；`add` 动作被映射到这里 → 截断已有文件（F-28）；与 `f_append` 共享流（F-31）。

### A.17 `rm` / `rn`（`file.cpp:408-433`）
- **意图**：删除/改名，是全包少数返回值语义正确的函数。
- **实现**：`remove()`/`rename()` 薄封装（414/427），失败打印（416/429）。
- **问题**：错误走 stdout 不受 silent 控制（F-26）；`rn()` 无参时默认新名 `out_file` → 静默改名/覆盖（F-20）；无目录递归删除、无跨卷回退。

### A.18 `compare`（`file.cpp:435-465`）
- **意图**：比较两个文件是否逐字节相同。
- **实现**：`f_size` 两次（437-438）→ 大小不同直接 1（439）→ 构造两个 `Cfile` 读入（442-443）→ 再比一次 size（445）→ 逐字节（447-450）。无参版打印结论（461-463）。
- **问题**：双倍 I/O（F-11）；两文件都不存在时假相等（F-22）；返回值 1 表示"不同"（F-25）；输出不受 silent 控制。

### A.19 `different`（`file.cpp:467-511`）
- **意图**：行级差异并写 `diff.log`。
- **实现**：构造两个 `Cfile`（470-471）→ `Ctext_line::split_line`（476-477）→ 大小相等时先逐字节（482-490）→ 不等则打印（493）→ `Ctext_line::diff`（494）。无参版打印结论（507-509）。
- **问题**：493 打印成员指针而非入参 → API 直调 null UB（F-04）；两文件都不存在 → 0（F-23）；diff 是"行集合差"不是编辑脚本；`diff.log` 强制写盘、失败 -1。

### A.20 `f_write` 三重载（`file.cpp:513-535`）
- **意图**：整块写文件，被 `replace`/`insert` 复用。
- **实现**：`#1` `fopen("wb")`+`fwrite`+`fclose`（513-524）；`#2` 指针区间（526-530）；`#3` 当前缓冲区（532-535）。
- **问题**：返回字节数当状态、失败 `-1`→`SIZE_MAX`（F-19）；短写不报（F-29）；`#2` 不校验文件名；`#3` 在未读盘对象上写 0 字节。

### A.21 `merge`（`file.cpp:537-553` Linux / `555-570` Windows）
- **意图**：把多个文件按序拼接到输出文件（`merge` / `+`）。
- **实现**：拼命令行 → `cout` 打印 → `system()`：Linux `cat a b > out`；Windows `copy /B a + b out`。
- **问题**：命令注入/空格失败（F-05）；`system` 返回码语义失真；两平台拼接规则不同；Linux 551 行不可达 `return 0`。

### A.22 `replace` / `insert`（`file.cpp:573-595`）
- **意图**：转发给 `Creplace`/`Cinsert` 的命令行入口。
- **实现**：`Cfile::replace` 校验 `argc<6`（576）→ `Creplace::replace(argc,argv)`（582）；`Cfile::insert` 校验 `argc<7`（588）→ `Cinsert::insert(argc,argv)`（594）。
- **问题**：`argc` 阈值与子组件不一致（`Creplace` 也判 6、`Cinsert` 判 6 但实际读 `argv[6]`）；argv 槽语义不一致（F-37）；输出文件覆盖无保护；返回值语义（-2/0/1）混入退出码。

### A.23 `swap`（`file.cpp:597-637`）
- **意图**：把 `src[0,size)` 覆盖到 `target[start,]`，输出到 `out_file`。
- **实现**：读两文件（602-603）→ `start>target.size` 检查（605）→ 打开输出（609）→ 三段 `fwrite`（615/619/625）→ `fclose` → 0。
- **问题**：`size==-1` 偏移错位、`size>src.size` 越界读、其它负/超大 `size` 巨量读（F-03）；`fwrite` 返回值全不看；`start<0` 靠无符号比较"侥幸"拦截；输出默认名三套（F-20）。

### A.24 `do_action`（`file.cpp:639-667`）
- **意图**：按 `this->action` 派发到 43 个动作。
- **实现**：43 条 `if`，逐条 `set_main_ret(<函数返回值>)`（641-665），最后 `return 0`（666）。
- **问题**：43 条 if 与动作表双轨（F-16）；结果值与状态码混用（F-25）；`find/list/fr` 用 `cmd.argv[2..5]` 无校验（F-18）；`(int)` 截断（F-38）；没有处理"函数返回 -1 但 main_return_value 已写"的区分。

### A.25 `set_action_parameter`（`file.cpp:669-788`）
- **意图**：把 CLI 参数解析进成员字段。
- **实现**：`f_name=argv[2]`（674）→ 各动作分支解析（crc/cut/cat/copy-rename/compare-different/fr/md5/swap）→ 缺参 `action_help` + `-1`。
- **问题**：`find/list` 无分支（F-18）；`fr` 两段校验重复且第一段空（742-749）；`strtoll` 不检查 `endptr`（CS-18）；silent 不剔除（F-37）；`swap` 阈值与帮助文案不符。

### A.26 `deal_cmd`（`file.cpp:790-820`）
- **意图**：六步命令入口（参数检查、存 cmd、silent、动作、参数、执行）。
- **实现**：`argc<3` → help + -1（795-799）；存 `cmd`（802-803）；`silent`（806）；`get_action` + 数字回退（809-811）；`set_action_parameter`（814）；`do_action`（817）；恒 `return 0`（819）。
- **问题**：退出码丢失（F-17）；`silent` 位置敏感（F-37）；`atoll` 数字回退把拼错的动作名变成 0（CS-18）；与 `Object::deal_cmd(5 参)` 功能重叠但少了 `min_input` 参数（brief 1.6）。

### A.27 `main`（`file.cpp:822-833`）
- **意图**：`FILE_TEST` 下的独立可执行入口。
- **实现**：`#include "all/all_h_include.h"`（827）→ `Cfile f; f.deal_cmd(argc,argv); return f.main_return_value;`（830-832）。
- **问题**：`all_h_include.h` 反斜杠路径在 Linux 不可用（F-40）；退出码是"结果值混合体"（F-17/F-25/F-38）；`deal_cmd` 的 -1 被忽略（参数错误时退出码仍是 `main_return_value`，初值 -1，恰好也是失败，但语义偶然一致）。

---

## B. 缺陷清单 F-01…F-40

### F-01 [S2] `cat` 显示区间的 end 指针算错
- 目标：`Cfile::cat` — `src/file/file.cpp:235-243`（关键行 241）
- 证据：`Cdisplay::display((uint8_t*)(this->addr+ start), (uint8_t*)(this->addr + size), t)`；`size` 已在 238-239 被 clamp 成"相对长度"，end 却用 `addr+size`。`Cdisplay::display` 对 `string` 类型直接 `std::cout << (char*)start`（`src/output/display.cpp:113`），完全忽略 end；只有 `ascii/hex/hex_offset` 才用区间（`display.cpp:114-116`）。
- 触发条件：`file cat <file> <start> <size> <hex|hex_offset|ascii>` 且 `start>0`；或任何 `cat(start,size,t!=string)` 的 API 调用。
- 影响：显示区间错误（`start>0` 时少显示/错位 `start` 字节）；`string` 类型下 `size` 参数被无声忽略，且遇到文件内 NUL 提前截断；`start>end` 时 `Cdisplay::display` 返回 -1 无任何提示（`display.cpp:112`）。
- 修复方向：`end = addr + start + size`（先校验 `start+size<=this->size` 且无溢出）；`string` 类型改用带长度打印函数（`std::cout.write(addr+start, size)`）；`Cdisplay::display` 增加"长度版"重载，不依赖 NUL。
- 关联：brief 种子 1；§02 §3.F。

### F-02 [S2] `f_size()` 无参版 off-by-one
- 目标：`Cfile::f_size` — `src/file/file.cpp:107-112`（关键行 109）
- 证据：`if(this->size>0) return this->size-1;`；而 `f_read` 在 140 行把 `this->size` 设为 `len`（不含 `'\0'`），分配容量才是 `len+1`（122 行 `allot(len+1,...)`）；`f_read` 行 114 的注释 `//this->size=file_sile+1;'\0'` 与 140 行代码自相矛盾。
- 触发条件：`Cfile c; c.f_read("x"); c.f_size();` → 返回 `len-1`。CLI 的 `size` 动作因对象未读盘而走 `f_name` 分支（111），不受影响，所以这是 API 序列缺陷。
- 影响：少 1 字节；若调用方用它分配/循环，会漏掉最后一个字节（例如把 `f_size()` 传给 `f_write(name)` 会少写 1 字节）；空文件时 `size==0` 落到文件名分支。
- 修复方向：统一 `size` 语义为"文件字节数"（`f_read` 140 行不再覆盖分配字段，另设 `capacity`），`f_size()` 直接 `return this->size`；或废弃无参版，只留 `f_size(char*)`。
- 关联：brief 种子 2；§02 §3.C。

### F-03 [S1] `swap` 在 `size==-1`/越界尺寸下错位与越界读
- 目标：`Cfile::swap` — `src/file/file.cpp:597-631`（关键行 614-626）
- 证据：`write_size = size; if (size == -1) { write_size = src.size; }`（617-618）只修正了第二段的长度；622-625 的第三段仍用 `start + size` 与 `&target.addr[start+ size]` 计算偏移与长度 → `size==-1` 时偏移变成 `start-1`、长度变成 `target.size-start+1`（多读 1 字节、整体错位 1 字节）。`size > src.size` 时 619 行 `fwrite(src.addr,1,size,fp)` 直接越界读 `src` 的堆缓冲。所有 `fwrite` 返回值写入 `ret`（608/615/619/625）后从不检查或返回。
- 触发条件：①`file swap a b 1 -1 out`（size=-1 → 错位）；②`file swap a b 0 <大于a的大小> out`（越界读）；③`file swap a b 0 -2 out`（`(size_t)(-2)` 巨量长度 → 崩溃/写出巨量垃圾）。`set_action_parameter` 把 `argv[5]` 用 `strtoll` 后强转 `size_t` 存 `swap_size`（783），`swap()` 再转回 `long`（636）。
- 影响：堆越界读 → 段错误/把相邻堆内存写进输出文件（信息泄漏）；输出文件内容错位；短写被当成功。
- 修复方向：进入函数即规范化为 `size_t n = (size==-1) ? src.size : (size_t)size;`，校验 `0<=start<=target.size`、`0<=n<=src.size`、`start+n<=target.size`；三段 `fwrite` 用同一个 `n`；检查每次写入字节数；用 `size_t`/`uint64_t` 统一参数类型，禁止 `long`↔`size_t` 往返。
- 关联：brief 种子 3；§02 §3.L。

### F-04 [S2] `different` 打印的是成员指针而不是入参
- 目标：`Cfile::different(char*,char*,char*)` — `src/file/file.cpp:467-500`（关键行 493）
- 证据：`printf("%s vs %s\n", this->fname_left, this->fname_right);`；而该函数的两个文件名来自入参 `fname_left/fname_right`（470-471），成员指针只在无参版（502-511）里由 `set_action_parameter` 赋值（`file.cpp:732-733`）。
- 触发条件：直接调用 `Cfile c; c.different("a.txt","b.txt")`（不经 CLI）→ 成员为 `nullptr` → `printf("%s",nullptr)` UB（glibc 打印 `(null)`，MSVC 的部分 CRT 会崩，**需实测**）。
- 影响：API 路径下未定义行为；CLI 路径下打印正确但掩盖了"参数被忽略"；空指针打印在 Windows 上可能直接崩溃。
- 修复方向：改为打印入参 `fname_left/fname_right`；或删除该 printf，由调用方负责输出。
- 关联：brief 种子 4；§02 §3.I。

### F-05 [S1] `merge` 用 `system()` 拼命令：注入 + 空格失败 + 返回码失真
- 目标：`Cfile::merge` — `src/file/file.cpp:537-553`（Linux）/ `555-570`（Windows）
- 证据：Linux `cmd = "cat "; ... cmd += argv[n]; ... " > " ...; return system(cmd.c_str());`（541-549）；Windows `cmd = "copy /B "; ... cmd += argv[n];`（559-568）。文件名/输出名未加引号、未转义。
- 触发条件：文件名或输出名含空格（`my file.txt`）、shell 元字符（`& | > < " ^ %`）、以 `-` 开头；Windows 下 `cmd += argv[n]` 直接拼接，Linux 下 `> out` 的重定向目标同理由用户控制。
- 影响：`&` 等字符导致**任意命令执行**（CWE-78，安全 S1）；空格文件名静默合并失败/并到错误文件；输出重定向可写任意路径、覆盖任意文件（数据损坏）；`system()` 返回码 POSIX 为 `wait(status)`（失败命令可能返回 256，`main` 退出时被截断为 0 → 失败报成功，**需实测**平台）。
- 修复方向：删除 `system()`，改用 `f_read`/`f_write` 流式拷贝（或用 `copy_file_range`/`sendfile`）；输出文件用 `open(O_CREAT|O_EXCL)` 或 temp+rename；至少把每个路径用平台正规的引号函数转义并校验。
- 关联：brief 种子 5；§03 区间 P3 的安全条目。

### F-06 [S2] `checksum` 返回 `int`：求和溢出/负值被当错误码
- 目标：`Cfile::checksum` — `src/file/file.cpp:152-165`（关键行 154/164）
- 证据：`unsigned int check_sum = 0; ... check_sum += (unsigned char)addr[i];`（154-161）；`printf("check_sum=0x%08X\n", check_sum)`（163）；`return check_sum;`（164）→ `unsigned int` 到 `int` 实现定义转换。`do_action:659` 直接 `set_main_ret((int)this->checksum())`。
- 触发条件：字节和 ≥ 2^31（全 `0xFF` 文件约 8.42MB 即达到）→ 返回负值；≥ 2^32 时按无符号回绕。
- 影响：校验和结果错误（回绕）或被解释为"失败"（负值）；`%08X` 打印与返回值的符号不一致；大文件校验不可用。
- 修复方向：返回类型改 `int` 状态 + `uint64_t* out`；或返回 `uint64_t` 校验和并用独立状态通道；打印统一 `PRIX64`。
- 关联：brief 种子 6；§02 §3.E。

### F-07 [S2] `f_read` 短读仍以 `len` 为有效长度
- 目标：`Cfile::f_read` — `src/file/file.cpp:114-144`（关键行 131-140）
- 证据：`size_t len = is.tellg();`（120）→ `read(addr,len)`（131）→ 失败时只 `error++` 并打印 `gcount()`（133-137），**没有把 `len` 改成 `gcount()`** → `addr[len]='\0'`（139）、`this->size=len`（140）。`[gcount, len)` 区间来自 `new char[]`，未初始化。
- 触发条件：文件在 `tellg` 与 `read` 之间被截断/改写（并发写、日志轮转、网络文件系统）；或读到部分数据。属于 TOCTOU 类（`tellg` 后文件变化）。
- 影响：后续 `checksum`/`crc`/`cat`/`compare`/`f_find` 处理未初始化堆内存 → 校验值随内存内容漂移、显示/比较出现垃圾、可能把堆残留写入输出（信息泄漏）；对空文件之外的边界场景极难复现。
- 修复方向：`std::streamsize got = is.gcount();` 若 `got != len` 则 `this->size = got;` 并返回 `-1`（或返回实际长度）；以 `gcount()` 为唯一有效长度；分配改为 `len` 精确值，`'\0'` 单独存。
- 关联：brief 种子 7；§02 §3.D。

### F-08 [S2] `f_append` 忽略流状态，失败报成功
- 目标：`Cfile::f_append(char*,char*)` — `src/file/file.cpp:63-75`（关键行 67-74）
- 证据：`if(!ap_fs.is_open()) ap_fs.open(...in|out|app);`（67-70）不检查 open 结果；`ap_fs << ap_str;`（72）不检查流状态；`ap_fs.close();`（73）不检查；`return 0;`（74）恒成功。
- 触发条件：目标目录只读、磁盘满、路径是目录、文件名过长、文件被独占锁定（Windows）。
- 影响：所有调用方（`Ccode` 生成源码 `code.cpp:120` 等、`Cmain` 生成 main `main.cpp:53`、`Cstock_question` 日志 `stock_question.cpp:179`）都以为写入成功 → 生成物缺内容且无任何报错，问题延迟到编译期才暴露。
- 修复方向：检查 `open` 结果与 `ap_fs.good()`；写后 `flush` 再检查；失败返回 `-1` 并把 `errno`/错误信息走 stderr。
- 关联：brief 种子 8；§02 §3.B。

### F-09 [S3] `create` 不检查 open 失败、不关闭流、trunc 无告警
- 目标：`Cfile::create` — `src/file/file.cpp:393-406`（关键行 398/404）
- 证据：`this->ap_fs.open(this->f_name.c_str(), in|out|trunc); return 0;`（398-399）；`p` 分支同理（403-405）；流不关闭，直到 `~Cfile`（41）才 close。
- 触发条件：目录不可写、磁盘满、`f_name` 是目录；`create` 后未调用 `f_append` 就析构。
- 影响：失败静默；`Ccode` 的"create 后连续 f_append"模式（`code.cpp:115,133,150`）得到空文件；`ap_fs` 长期占用句柄（资源）；`trunc` 直接清空已有文件（与 F-28 联动）。
- 修复方向：检查 `open` 结果；`create` 结尾 `flush`/`close`（或改为局部 `ofstream` 一次性写）；创建语义用 `O_CREAT|O_EXCL` 与"覆盖"分离。
- 关联：brief 种子 9；§02 §3.H。

### F-10 [S2] `is_exist_func` 的 `*(cp-1)` 越界读
- 目标：`Cfile::is_exist_func` — `src/file/file.cpp:341-364`（关键行 351）
- 证据：`if( *(cp-1)!=' '&&*(cp-1)!='\t' )`；`cp` 由 `f_find` 返回（348），当匹配出现在缓冲区第 0 字节时 `cp-1` 指向 `addr` 之前 1 字节（堆块外）。
- 触发条件：被检查文件以 `func_name` 开头且紧跟 `(`（例如文件首行是 `main(`）；`Cmain::create_main_cmd` 对每个 `.cpp` 调 `is_exist_func(f_name,"main")`（`main.cpp:25`）。
- 影响：越界读 1 字节（UB，ASan 必报；实际是否崩溃取决于堆布局）；读到空格时把非函数声明误判为函数；读到 `' '`/`'\t'` 的随机分布导致结果不稳定。
- 修复方向：先判 `cp > this->addr` 再读 `cp-1`；或改语义为"行首/前导空白 + 名字 + `(`"，用固定窗口（最多回看整行）实现。
- 关联：brief 种子 10；§02 §3.G。

### F-11 [S3] `compare` 双倍 I/O 与双倍峰值内存
- 目标：`Cfile::compare` — `src/file/file.cpp:435-454`（关键行 437-443）
- 证据：先 `size_t left_size=f_size(fname_left);`（437）与 `right_size=f_size(fname_right)`（438）——各一次 `ifstream` open/seek/close；再 `Cfile left(fname_left);`、`Cfile right(fname_right);`（442-443）——各一次 `f_read`（open/read/close + `new char[]`）。合计每文件 2 次 open、2 次读盘（一次只读 metadata，一次全量），且两个文件同时常驻内存。
- 触发条件：任何 `file compare a b`；大文件（GB 级）时最明显。
- 影响：syscall 与读带宽 ×2；峰值内存 = 两文件大小之和；对 > 可用内存的文件直接 `bad_alloc`（`CmyMemory::allot` 的 catch 静默，`myMemory.cpp:59-62`）。
- 修复方向：一次 `fopen` + `fstat` 拿大小（或 `std::filesystem::file_size`），再用定长 buffer 流式比较；两文件轮流读块，遇到差异立即返回。
- 关联：brief 种子 11；§02 §3.I。

### F-12 [S2] `f_find` 用 `strstr`：二进制不安全 + 空指针 UB
- 目标：`Cfile::f_find` — `src/file/file.cpp:297-308`（关键行 299/305/307）
- 证据：`if(this->size==0||this->f_name!=f_name)`（299）中 `std::string != char*` 在 `f_name==nullptr` 时 UB；`if(start>=(this->addr+this->size)) return nullptr;`（305）只判上界；`return strstr(start,str);`（307）遇 `'\0'` 即停。
- 触发条件：文件含 `'\0'`（二进制/UTF-16/压缩数据）→ 首个 NUL 之后永不被搜索；`f_name` 传 `nullptr`；`start` 指向 `addr` 之前。
- 影响：二进制文件查找静默失败；空指针崩溃；越界读；返回的内部指针在下一次 `f_read` 后悬空（F-36）。
- 修复方向：改用 `memmem(addr, size, pattern, len)`（或自实现 KMP/BM），显式传长度；所有参数先判空；`start` 校验 `addr <= start <= addr+size`；对外返回偏移量而不是裸指针。
- 关联：brief 种子 12；§02 §3.G。

### F-13 [S2] `cut` 忽略 `f_read` 失败、越界返回 0（假成功）
- 目标：`Cfile::cut` — `src/file/file.cpp:245-269`（关键行 249/251-255/268）
- 证据：`this->f_read(f_name);`（249）返回值丢弃；`if(start >this->size) { printf("Cfile::cut start out of file size\n"); return 0; }`（251-255）→ 成功退出码；`size` 截断在 263；`fwrite` 返回值不查（265）；返回 `size`（268）。
- 触发条件：源文件不存在/不可读（f_read 失败，`addr` 可能为旧缓冲或 `nullptr`）、`start` 大于文件大小、`out_file` 可写但源不可读。
- 影响：生成 0 字节或旧缓冲内容的输出文件；调用方（`do_action:643`）把它当成功并把字节数写进退出码；源文件不可读与"空文件"不可区分。
- 修复方向：`if (0 != this->f_read(f_name)) return -1;`；越界返回 `-1`；`fwrite` 用 `write_all` 并校验；返回值改状态码，字节数走出参。
- 关联：brief 种子 13；§02 §3.F。

### F-14 [S2] `Object::get_action(char*)` 有移动 `action_table` 的副作用
- 目标：`Object::get_action(char* name)` — `src/object/object.cpp:944-955`（关键行 951）
- 证据：`do { ... if (0 == strcmp(this->action_table->name,name)) return this->action_table->t; this->action_table++; } while(1);`——查找失败一次，`action_table` 指针永久后移；`bool get_action(char*,ACTION_T*)`（971-981）同样有该副作用。对照：`get_action(Action*,int,char*)`（934-942）不移动。
- 触发条件：任何调用 `get_action(char*)` 的代码（本仓库当前无调用者，属**潜伏**缺陷）。
- 影响：首次查不到动作后，后续 `get_action(char*)`/`is_action` 等依赖 `action_table` 的函数从错误位置开始，状态不可恢复；与 `set_action`（852-856）设置的表格指针语义冲突。
- 修复方向：改用局部索引/副本遍历，绝不修改成员；或直接删除这两个 `char*` 重载，统一用 `(Action*,count,name)` 版本。
- 关联：brief 种子 14；§02 §4.4。

### F-15 [S1] 析构非虚 + 无拷贝控制 → double free / 基类指针 delete UB
- 目标：`Cfile` / `CmyMemory` / `Object` 生命周期 — `src/file/file.h:26-28`、`src/memory/myMemory.h:25-27`、`src/object/object.h:249-250`
- 证据：`~Object();`（`object.h:250`）、`~CmyMemory();`（`myMemory.h:27`）、`~Cfile();`（`file.h:28`）均无 `virtual`，而 `Object` 含 61 个虚函数（`object.h:298-299,369-428`）；`CmyMemory::allot` 用 `new char[size]`（`myMemory.cpp:55`）、`delete_me` 用 `delete[]`（`myMemory.cpp:76`）；`Cfile` 未声明/删除拷贝构造与赋值（`file.h:26-28`）。
- 触发条件：①`Object* o = new Cfile(...); delete o;`（或放入 `std::list<Object*>` 等容器）→ 只跑 `~Object`，`addr` 泄漏且 `Object` 部分析构（UB）；②`Cfile a; a.f_read("x"); Cfile b=a;` → `a.addr==b.addr` → 两个 `delete[]`（double free）。
- 影响：堆破坏/崩溃/数据损坏，且是"沉默的"（往往在别处崩）。
- 修复方向：`Object` 加 `virtual ~Object()`（至少 `CmyMemory` 加）；`Cfile`/`CmyMemory` 显式 `= delete` 拷贝与移动（或实现深拷贝）；缓冲区改 `std::vector<char>`/`std::unique_ptr<char[]>`。
- 关联：brief 种子 15；§02 §4.4。

### F-16 [S4] 动作值顺序整数非 BITn、`FileAtcionClass` 死字段、双派发
- 目标：`src/file/file_action.h:6-28,30-75`、`src/file/file_action.i:69-131`、`src/file/file.cpp:639-667`
- 证据：`FileAtcion` 从 `none`（0）顺序递增到 `sw`（43），不是 `BITn`（`file_action.h:30-75`）；`FileAtcionClass`（6-28）只在动作表第 1 列出现；`Action.action_class` 的唯一消费者是 `is_action_end`（`object.cpp:915-919`，判锚点），派发完全走 `Cfile::do_action` 的 43 条 `if`（639-665），`Object::deal_action`（`object.cpp:886-905`）在 file 包内是死代码。
- 触发条件：新增/重排动作时（顺序值一旦插入就整体漂移，且数字动作回退 `atoll` 依赖数值）；或期望用 `action & MASK` 做组合动作时。
- 影响：`file 3 ...` 这类数字动作可用但脆弱；动作表与派发代码两处维护、易漂移；与 `ai/skills/iwant-package/SKILL.md` 的"动作值必须 = BITn"包级规范冲突（包级技术债）。
- 修复方向：动作值改 `BITn`（43 个动作需要 64 位范围，`ACTION_T` 是 `unsigned long long`，可用）；或保留顺序枚举但明确"仅作 ID"，补 `static_assert` 防止漂移；`do_action` 改表驱动（`{t, handler}` 数组）。
- 关联：brief 种子 16；§02 §1/§4。

### F-17 [S2] `deal_cmd` 恒返回 0，退出码语义丢失
- 目标：`Cfile::deal_cmd` — `src/file/file.cpp:790-820`（关键行 795-819）
- 证据：`return 0;`（819）在成功路径恒真；失败路径只有参数不足/无动作的 `-1`（798/811）；`main` 用 `return f.main_return_value;`（832），完全不看 `deal_cmd` 返回值；`main_return_value` 初值 `-1`（`object.cpp:123`），只由 `set_main_ret`（`object.h:290`）改动。
- 触发条件：任何依赖进程退出码的脚本调用；尤其 `file exist f && ...`（存在时退出码 1）。
- 影响：`deal_cmd` 的状态（参数错误等）与 `main_return_value`（动作结果）两条状态通道并存且互不一致；错误码在 8 位截断下丢失细节。
- 修复方向：`deal_cmd` 返回统一状态码，`do_action` 返回状态码，`main` 返回 `deal_cmd` 的返回值；结果值另走 stdout/JSON（P5 区话题）。
- 关联：brief 种子 17；§02 §3.M。

### F-18 [S2] `find`/`list` 缺参不校验，空指针进打印与列目录
- 目标：`Cfile::find`/`list` 与 `set_action_parameter` — `src/file/file.cpp:662,664,315-327,742-759`
- 证据：`do_action` 直接 `this->find(this->cmd.argv[2], this->cmd.argv[3])`（662）、`this->list(this->cmd.argv[2], this->cmd.argv[3])`（664）；`set_action_parameter` 对 find/list 没有任何校验分支（742-759 的两段都只判 `fr`）；`find` 内 `printf("dir=%s\\%s\n", dir, term)`（318）对 `term==nullptr` 是 UB；`Cpath::list` 对空 term 返回 -1（`path.cpp:215` Windows / `path.cpp:45` Linux）但返回值被忽略（319）。
- 触发条件：`file find <dir>`（缺 term，`argc==3` 时 `argv[3]` 是标准保证的 `argv[argc]==nullptr`），`file list <dir>` 同理；`file fd <dir>`。
- 影响：`printf("%s",nullptr)` 未定义（glibc 打印 `(null)`，部分 CRT 崩溃）；`p.display()` 因空列表返回 -1 无输出；命令以退出码 0 "成功"结束，用户得不到任何提示。
- 修复方向：`set_action_parameter` 补 find/list 分支：`argc<=3` → `action_help` + `return -1`；`find` 内再兜底判空；`Cpath::list` 返回值上报。
- 关联：brief 种子 18；§02 §3.G。

### F-19 [S2] `size_t` 返回 `-1` 哨兵
- 目标：`Cfile::f_size` / `Cfile::f_write` — `src/file/file.cpp:96-112,513-535`
- 证据：`if (!is) return -1;`（99，返回类型 `size_t`）；`if(this->f_name.empty()) return -1;`（110）；`return -1;`（519、528，返回类型 `size_t`）。调用侧 `compare` 用 `size_t left_size` 接收（437-438）后只做相等比较（439）。
- 触发条件：文件不存在/无权限（f_size）、`fopen` 失败（f_write）、`end<=start`（f_write #2）。
- 影响：`SIZE_MAX` 参与算术/比较 → `compare` 把"两个都打不开"当成大小相等（F-22）；若调用方用它分配内存，会尝试分配 `SIZE_MAX` 字节。
- 修复方向：返回 `int` 状态 + `size_t* out`；或 `std::optional<size_t>`；调用点 `if (v == (size_t)-1)` 显式换算只是过渡。
- 关联：brief 种子 19；§02 §2.5/§3.J。

### F-20 [S1] `s_output_fname` 默认值静默覆盖同名文件
- 目标：输出名默认值 — `src/file/file.cpp:24`（`"out_file"`）、`file.h:8`（`"cfile.out"`）、`file.h:75`（`swap` 形参 `"out"`）
- 证据：`my_init` 设 `this->s_output_fname = (char*)"out_file"`（24）；`cut()` 用它作输出（273）；`copy()` 用它（278）；`rn()` 在 `newname==nullptr` 时用它覆盖目标（425）；`swap()` 用它（636）；`cut` 动作缺 `argv[5]` 时设 `CFILE_FILE_OUT="cfile.out"`（693）；`copy/rename` 动作缺 `argv[3]` 时同样（723）；`swap` 形参默认 `"out"`（`file.h:75`）。
- 触发条件：`file cp a`、`file copy a`、`file cut a`（无 out）、`file rn a`（无 newname）、`file swap a b 0 -1`（无 out）——只要当前目录已有 `out_file`/`cfile.out`/`out`，就被 `fopen("wb")`/`rename` 直接覆盖，无提示、无备份。
- 影响：**数据丢失**（同名文件被清空/替换）；用户原文件可能恰好叫 `out_file`；不同命令写到不同默认名导致"输出到底在哪"不可预期。
- 修复方向：默认输出改为"必填参数"或 `-o` 选项；缺省时拒绝执行并打印用法；写前检查目标存在（`is_exist`）并要求 `--force`；三处默认未统一前先统一常量。
- 关联：brief 种子 20；§02 §2.5。

### F-21 [S1] `cat` 在 `start>size` 时无符号下溢 → 越界读
- 目标：`Cfile::cat` — `src/file/file.cpp:235-243`（关键行 238-239）
- 证据：`if (size == -1 || size > this->size) size = this->size;`（238）→ `if (start + size > this->size) size = this->size - start;`（239）。`size` 与 `this->size` 都是 `size_t`；当 `start > this->size` 时 `this->size - start` 下溢成接近 `SIZE_MAX` 的值。
- 触发条件：`file cat <file> <一个大于文件大小的 start>`（`set_action_parameter` 用 `strtoll` 解析任意 long，`file.cpp:699`），如 10 字节文件执行 `file cat f 999999`；或 API `cat(999999)`。
- 影响：`Cdisplay::display(addr+start, addr+size_huge, t)`：`start` 已越界 → 对 `string` 类型 `std::cout << (char*)(addr+start)` 从堆外开始找 NUL（越界读、信息泄漏、偶发崩溃）；对 hex/ascii 类型按巨量长度循环 → 必然崩溃/长时间输出垃圾。
- 修复方向：先 `if (start > this->size) return -1;`，再做 `size_t n = min(size, this->size-start)`；所有 `start+size` 用 64 位或先判定避免溢出；`Cdisplay` 侧再加长度上限。
- 关联：新缺陷（与 F-01 同函数不同根因：F-01 是 end 公式，F-21 是下溢）。

### F-22 [S2] `compare` 对两个不存在的文件返回 0（假相等）
- 目标：`Cfile::compare` — `src/file/file.cpp:435-454`（关键行 437-449）
- 证据：两文件都打不开时 `f_size` 各返回 `SIZE_MAX`（99，F-19）→ `left_size != right_size` 为假 → 继续；`Cfile left/right` 构造时 `f_read` 失败 → `addr=nullptr,size=0`（`f_read:117-128`）→ `left.size != right.size` 为假（0==0）→ 循环 0 次 → `return 0`。
- 触发条件：`file compare no_such_1 no_such_2`。
- 影响：把"两个文件都无法读取"报告为"文件相同"（退出码 0）——脚本据此做同步/去重会丢数据；一个存在一个缺失时反而返回 1（"不同"），错误分类。
- 修复方向：`f_size` 失败（或 `f_read` 失败）立即 `-1`；用三态返回值 `{EQUAL,DIFFER,ERROR}` 或 `enum class CompareResult`。
- 关联：新缺陷（F-19 的下游后果，独立成条以便分别验收）。

### F-23 [S2] `different` 对两个不存在的文件返回 0
- 目标：`Cfile::different` — `src/file/file.cpp:467-500`（关键行 470-489）
- 证据：`Cfile left(fname_left); Cfile right(fname_right);`（470-471）读失败后 `addr=nullptr,size=0`；`split_line(nullptr,...)` 直接返回 0（`text_line.cpp:93`），`left.size==right.size`（0==0）成立、逐字节循环 0 次 → `return 0`（489）。
- 触发条件：`file diff no_1 no_2`。
- 影响：同 F-22，"无法读取"被报成"无差异"；diff 日志不生成。
- 修复方向：读入失败即 `-1`；两文件相同判断前先确认 `f_read` 成功。
- 关联：新缺陷。

### F-24 [S2] `fr` 回调依赖 `cmd.argv[4]/[5]`，`find_relpace` 的 `find/target` 形参是装饰
- 目标：`Cfile::find_relpace` / `Cfile::func` — `src/file/file.cpp:329-337,366-383`；调用点 `file.cpp:663`
- 证据：`find_relpace(dir,term,find,target)`（329）函数体内 `find/target` 从未使用；真正的替换串来自 `this->cmd.argv[4]/[5]`（`func` 376/380）；`Ccmd` 的 `argv` 初值是 `nullptr`（`object.h:123-130` 的 `Ccmd` 构造函数）。
- 触发条件：①API 直接调用 `Cfile c; c.find_relpace("/tmp","*.txt","a","b")` → `cmd.argv` 为空 → `argv[4]` 解引用空指针崩溃；②非 CLI 路径下把 `Cfile` 交给 `Cpath::execute` 做其它回调。
- 影响：API 不可用（形参失效）；崩溃；CLI 与 API 行为不一致（CLI 能跑是因为 `deal_cmd` 先填了 `cmd`）。
- 修复方向：把 `find/target` 存进成员（如 `s_find/s_replace`）或在回调期通过 `Cpath` 的 user-data 传递；`func` 只读显式数据；在 `find_relpace` 内校验 `cmd.argv` 非空。
- 关联：新缺陷（种子清单未列）。

### F-25 [S2] `do_action` 把"结果值"直接当退出码
- 目标：`Cfile::do_action` — `src/file/file.cpp:641-665`
- 证据：`read→cat()` 返回 0；`exist→is_exist()` 返回 1=存在；`size→(int)f_size()` 返回文件大小；`compare→1` 表示"不同"；`cut→` 字节数；`checksum→` 校验和；`merge→system()` 返回码；`insert/replace→` 子组件返回码（含 -2）。全部经 `set_main_ret` 写入 `int main_return_value`（`object.h:186`）。CLI 示例：`file exist f` 在文件存在时 `main` 返回 1（shell 视为失败）；`file size f` 返回文件字节数（退出码 = size & 0xFF，如 256 字节 → 0，成功；257 → 1，失败）。
- 触发条件：任何脚本按退出码判断；`exist/size/compare/cut/checksum` 动作最典型。
- 影响：退出码语义完全不可靠；大文件 `size` 结果被 8 位截断；`checksum` 负数被当失败。
- 修复方向：`do_action` 返回统一状态码（0 成功/非 0 失败），`main` 返回它；结果值统一走 stdout 结构化输出。
- 关联：新缺陷（种子 17 只讲 `deal_cmd` 返回值，本条讲动作结果与退出码的混淆；两者互为因果但改动点不同）。

### F-26 [S4] `silent` 只覆盖一半输出路径
- 目标：`file.cpp` 全文件的诊断输出
- 证据：有门控：`53`（is_exist）、`103`（f_size）、`163`（checksum）、`193`（crc）、`247`（cut 首行，`if (!this->silent)`）。无门控：`135`（f_read 错误）、`253`（cut 越界）、`259`（fopen 失败）、`318`/`332`（find 的 `dir=`）、`320`（p.display）、`416`（rm 错误）、`429`（rn 错误）、`461-463`/`507-509`（compare/different 结论）、`493`（different 的 `vs`）、`518`（f_write 错误）、`548`/`567`（merge 打印命令）、`610`（swap 错误）。
- 触发条件：`file <任何动作> ... silent`。
- 影响：`silent` 语义不可依赖；机器可读输出（脚本解析）被污染；错误与正常输出混在 stdout。
- 修复方向：抽 `report()/error()` 两个出口，前者受 `silent` 门控、后者走 stderr；替换全部裸 `printf/cout`。
- 关联：新缺陷（种子清单未列，但 CS-23 已有规则）。

### F-27 [S2] `fr` 单文件替换失败被静默吞掉
- 目标：`Cfile::func` — `src/file/file.cpp:373-382`
- 证据：`r.replace((char*)p, (char*)p, ..., ...); return 0;`——`Creplace::replace` 返回 `-1`（大小不足/未找到/未替换，`replace.cpp:329-344`），`func` 不看，直接 `return 0`；`Cpath::execute` 以 `ret != 0` 才 `break`（`path.cpp:283`），于是继续处理后续文件。
- 触发条件：目录中某些文件内容不含 find 串/不可写/只读。
- 影响：批量替换部分成功但整体报成功；用户无法知道哪些文件失败（`p.display()` 在 `find_relpace` 里还被注释掉了，334）。
- 修复方向：累计失败数（`error++`）并在 `find_relpace` 汇总返回非 0；打印失败文件名（受 silent 门控）。
- 关联：新缺陷。

### F-28 [S1] `add` 动作被映射到 `create` → 截断已有文件
- 目标：`FileAtcion::add` 的动作表行与派发 — `src/file/file_action.i:76`、`src/file/file.cpp:645`
- 证据：动作表 `{ (int)FileAtcionClass::create,(ACTION_T)FileAtcion::add, ... (char *)"add", (char *)FILE_ADD_HELP}`（`file_action.i:76`）；`do_action:645` `if (action == create || action == add) set_main_ret(this->create());`；`create` 用 `in|out|trunc` 打开（`file.cpp:398/404`）。
- 触发条件：`file add existing.txt`。
- 影响：已有文件被立即截断为 0 字节（数据丢失），而动作名 `add` 通常被理解为"追加/新建"；`FILE_ADD_HELP` 文案 `"add   <FileName>"`（`file_action.i:13`）没有任何"会清空"的警告。
- 修复方向：`add` 改为 `f_append("")`-式"存在则追加、不存在则创建"；`create` 用 `O_CREAT|O_EXCL`（存在即失败）或要求 `--force`；帮助文案明确语义。
- 关联：新缺陷（brief 种子 9 只讲 create 的资源/失败检查，本条讲 `add` 的数据破坏，修复方式不同）。

### F-29 [S2] `f_write` 短写不报，调用方也不检查
- 目标：`Cfile::f_write` — `src/file/file.cpp:513-535`；调用方 `src/algorithm/insert.cpp:189,221,256`、`src/algorithm/replace.cpp:343`
- 证据：`ret=fwrite(addr,1,size,fp); fclose(fp); return ret;`（521-523）——无 `ferror`/无 `fflush`/无「写入字节数 == size」检查；`f_close` 失败也不看。调用方 `foutput.f_write(...)`、`f.f_write(...)` 均直接丢弃返回值（insert.cpp:189/221/256、replace.cpp:343）。
- 触发条件：磁盘满、配额用尽、输出到管道/网络盘、超大单次写。
- 影响：`replace`/`insert` 产出半截文件却报成功；后续使用该文件时才发现损坏。
- 修复方向：`f_write` 返回 `int` 状态；实现 `write_all` 循环并检查 `ferror`/`fclose`；调用方检查返回值。
- 关联：新缺陷（与种子 19 的 size_t 哨兵不同：真值是"短写/错误检测缺失"）。

### F-30 [S3] `is_exist` 的打开判存在语义：目录/特殊文件/TOCTOU
- 目标：`Cfile::is_exist` — `src/file/file.cpp:44-55`
- 证据：`std::fstream fs; fs.open(filename, std::fstream::in); if(fs.good()) ret=1;`（49-51）。目录在 libstdc++ 下可被 `ifstream` 成功打开（POSIX `open(O_RDONLY)` 对目录成功），在 MSVC CRT 下 `fopen` 目录失败——**平台差异需实测**；POSIX 下 FIFO/设备文件也可打开。
- 触发条件：`file exist <dir>`；检查后到实际使用之间的竞态（另一个进程删除/替换文件）。
- 影响：目录被报"存在"（Linux）或被报"不存在"（Windows）；`exist` 结果与随后 `cat/cut` 的真实可读性不一致；TOCTOU 窗口（安全 S2 风险）。
- 修复方向：改用 `stat/lstat`（Windows `GetFileAttributesW`）并区分文件类型；需要"可读"判断就再试读 1 字节；对安全敏感场景用句柄（`open` 后 `fstat`）而非路径。
- 关联：新缺陷。

### F-31 [S3] `create` 与 `f_append` 共用 `ap_fs`：语义耦合 + 状态泄漏
- 目标：`Cfile::create` / `Cfile::f_append` — `file.cpp:393-406` / `63-75`，成员 `ap_fs`（`file.h:16`）
- 证据：`f_append` 只在 `!ap_fs.is_open()` 时 open（67-70）；`create` 打开 `in|out|trunc` 后不关闭（398-405）。实际调用模式是 `file_h.create()` 后连续 `file_h.f_append(...)`（`code.cpp:115,120,122,...`）：第一次 `f_append` 复用 trunc 流（写位置 0，无 app 标志），之后每次 `f_append` 关闭再以 `app` 打开。
- 触发条件：`create` 后只写一次（正常路径）之外的情况：`create` 失败后 `f_append` 重开；`create` 后调用 `f_write`/`cut` 等其它写函数；`Cfile` 对象被复用。
- 影响：`create`+`f_append` 的"隐式协议"没有文档化，任何一步顺序变化都会从"覆盖写"变成"追加"或反之；`ap_fs` 的 failbit/eofbit 跨调用残留；句柄在 `create` 失败时也占用到析构。
- 修复方向：每次写操作独立 RAII（局部 `ofstream`/`FILE*`）；`create` 显式关闭；`f_append` 每次强制 `open`；或拆两个类（`CfileWriter`/`CfileAppender`）。
- 关联：新缺陷。

### F-32 [S4] `find`/`find_relpace` 硬编码反斜杠且强制输出
- 目标：`Cfile::find` / `find_relpace` — `file.cpp:318,332,320,334`
- 证据：`printf("dir=%s\\%s\n", dir, term);` 两处；Linux 下应为 `/`（`Cpath` 在 Linux 用 `/` 拼接，`path.cpp:36/66`）；`p.display()`（320）不受 `silent` 控制；`find_relpace` 里 `p.display()` 被注释（334）→ 两个命令的输出面不一致。
- 触发条件：Linux 上任何 `find/list/fr`。
- 影响：显示路径错误（误导用户）；输出污染；`find` 与 `fr` 一个打印命中列表、一个不打印。
- 修复方向：统一用 `Cpath`/`std::filesystem::path` 的分隔符；打印走 `report()`（受 silent 门控）；两个命令保持一致的输出策略。
- 关联：新缺陷。

### F-33 [S2] `CfileAllot::fsize` 的 `ftell` 32 位上限 + 错误码混用
- 目标：`CfileAllot::fsize` / `allot(char*,CfileMem*)` — `src/file/fileAllot.cpp:115-119` / `103-113`
- 证据：`fseek(fp,0L,SEEK_END); return ftell(fp);//fell()  should update of 64 bit operate system`（117-118，注释自认）→ `ftell` 返回 `long`：Windows 上 `long` 恒 32 位（含 Win64），>2GiB 文件长度必然截断/返回 `-1`；Linux 64 位 `long` 为 64 位可用，32 位构建才有同样问题（**需实测**交叉验证）；`allot(char*,p)` 打开失败 `return EOF`（-1，108），而 `allot(FILE*,p)` 用 `1/2/3` 表示错误（83/85/94）——两套错误码。
- 触发条件：>2GiB 文件（Windows 必现、Linux 32 位）、打开失败。
- 影响：文件长度截断 → `malloc` 偏小 → `fread` 只读一部分或 `*end='\0'` 写错位置（数据损坏）；调用方无法区分错误种类。
- 修复方向：Windows `_ftelli64`/`_fseeki64`、Linux `ftello`/`fseeko` 或 `stat`；统一错误枚举；返回 `int` + 出参。
- 关联：新缺陷。

### F-34 [S2] `CfileAllot::token` 破坏缓冲区且丢弃结果
- 目标：`CfileAllot::token` — `src/file/fileAllot.cpp:146-162`
- 证据：`char* token = strtok(this->file_m.start,delimit);`（149）——`strtok` 用 `'\0'` 改写原缓冲区；循环 `token = strtok(NULL,delimit); if(token>=file_m.end) token=NULL;`（150-155）——每个 token 都没有保存或返回；`return 0;`（156）恒成功。
- 触发条件：对缓冲区分词后还想使用原内容；期望 `token()` 返回 token 数量或列表。
- 影响：原文件内容被永久破坏（无法再 `display`/再次 token）；API 无产出（等于只做了破坏性遍历）；`strtok` 非线程安全。
- 修复方向：返回 `std::vector<std::string_view>`（C++11 下 `vector<pair<const char*,size_t>>`）或在副本上切分；不修改 `file_m`。
- 关联：新缺陷。

### F-35 [S1] `CfileAllot`/`CfileMem` 无拷贝控制 + 两套分配器
- 目标：`src/file/fileAllot.h:7-43`、`fileAllot.cpp:46-62`
- 证据：`~CfileAllot() { this->freeMe(); }`（46-49）释放 `file_m.start`（`malloc` 得来，85；`free` 释放，59）；未声明/删除拷贝构造与赋值 → 默认拷贝复制 `file_m.start` 指针；`CfileMem` 是 POD 值类型（`fileAllot.h:7-18`），按值传递/返回同样复制裸指针；`CmyMemory` 用 `new[]/delete[]`（`myMemory.cpp:55,76`），两套分配器并存。
- 触发条件：`CfileAllot a("f"); CfileAllot b=a;` → 两个析构各 `free` 同一指针（double free）；`CfileMem m = a.file_m;` 后 `freeMe(&m)` 与 `~CfileAllot` 双释放。
- 影响：堆破坏/崩溃；与 `Cfile` 同根因（F-15）但独立文件、独立修复点。
- 修复方向：`= delete` 拷贝/移动（或实现深拷贝）；`CfileMem` 改为 `unique_ptr` 持有；统一到 `new[]/delete[]` 或 `malloc/free` 之一。
- 关联：新缺陷（F-15 的姊妹缺陷，CfileAllot 侧）。

### F-36 [S2] `f_find`/`f_read` 缓存一致性：返回指针会悬空
- 目标：`Cfile::f_find` — `file.cpp:297-308`；`Cfile::f_read` — `114-144`
- 证据：`f_find` 的"是否需要重读"判据是 `this->size==0 || this->f_name != f_name`（299）——两个**内容相同但文件已变化**的文件不会重读（缓存陈旧）；返回值是指向 `this->addr` 内部的指针（307），而 `f_read` 会 `allot(...REALLOT)` 重分配（122）→ 任何后续 `f_read`/`cat`/`checksum` 都让该指针悬空。
- 触发条件：`is_exist_func` 的迭代之外再持有 `f_find` 返回值；文件在两次调用间被修改；同一对象交替读两个文件。
- 影响：使用悬空指针 → 读到新缓冲区内容或崩溃；匹配到陈旧数据。
- 修复方向：`f_find` 返回 `long offset`（-1 表示未找到）或 `struct {char* ptr; size_t remain;}`；缓存加版本号/失效函数；对外 API 不暴露内部指针。
- 关联：新缺陷。

### F-37 [S2] `argv` 槽语义与 `silent` 占位导致参数错位
- 目标：`do_action`（654-658）、`replace`/`insert`（573-595）、`set_action_parameter`（686-702）、`deal_cmd`（806）
- 证据：`do_action` 给 `merge/replace/insert` 传 `(cmd.argc-1, &cmd.argv[1])`（654-658）→ 被调方看到 `argv[0]=动作词`；而 `Cfile` 自己的注释是 `argv[0]=exe/命令词, argv[1]=动作`（669-670），两侧下标语义不同。`silent` 只置位不剔除（806）：`file cut f 5 silent` 的 `argv[4]` 是 `"silent"`，被 `strtoll` 解析成 0（689）；`file cat f 0 10 silent` 的 `argv[5]` 是 `"silent"`，`display_type` 解析不到任何枚举值。`Cfile::insert` 的 `argc<7`（588）与 `Cinsert` 的 `argc<6`（`insert.cpp:264`）阈值不同，且 `Cinsert` 在 `argc==6` 时会直接读 `argv[6][0]`（`insert.cpp:271`）——靠外层阈值侥幸挡住。
- 触发条件：`silent` 出现在参数中间/末尾且该位置有位置参数；`replace/insert` 缺参边界；第三方按 `Cfile` 的 `argv` 注释调用 `merge/replace/insert`。
- 影响：参数静默错位（size=0、type 不生效）；阈值不同步时 `argv[6]` 空指针崩溃；帮助文案与真实约束不符（swap 的 `[start] [size]` 文案可选，代码却要求必填，`file_action.i:66` vs `file.cpp:776`）。
- 修复方向：`silent` 解析后从 argv 数组中"逻辑删除"（标记）并让解析器跳过；把 `replace/insert/merge` 改为显式参数结构体；`Cfile` 与其子组件的 `argc` 阈值抽成同一个常量并加 `static_assert` 注释。
- 关联：新缺陷（种子 18 只讲 find/list 缺参）。

### F-38 [S2] `int` 截断：文件大小/字节数/校验和塞进 `int`
- 目标：`do_action` — `file.cpp:653`；`main_return_value` 类型 `object.h:186`
- 证据：`set_main_ret((int)this->f_size())`（653）——>2GiB 文件大小截断；`cut`/`checksum`/`crc`/`merge`/`insert`/`replace` 的返回值也都被压进 `int main_return_value`（654-665）；`main` 直接 `return f.main_return_value`（832）→ 退出码再被 OS 截成 8 位。
- 触发条件：任何 >2GiB 文件、>2^31 的校验和、>255 的字节数。
- 影响：结果值失真；退出码无意义（见 F-25）。
- 修复方向：`main_return_value` 改 `int64_t`；结果值不写 main_return_value；`main` 只返回 0/1/2 之类的状态。
- 关联：新缺陷。

### F-39 [S2] 空指针前置条件未校验（全包清单）
- 目标：`f_read`（114）、`f_size`（96）、`md5`（203）、`f_find`（297）、`f_write`（513）、`f_append`（292）、`find_relpace`（329）
- 证据：`std::ifstream is (f_name, binary)`（116）与 `std::fstream fs; fs.open(filename,...)`（50）不同——`f_read` 无 `if(!f_name)` 检查；`f_size` 直接 `std::ifstream is(f_name)`（98）；`md5` 直接 `fopen(filename,"rb")`（`md5.cpp:195`）；`f_find` 中 `this->f_name != f_name`（299）对 null 做字符串比较；`f_write` 中 `fopen(f_name,"wb")`（517）；`f_append(string*)` 直接 `ap_str->c_str()`（294）。对照：`is_exist` 有 `if(!filename) return -1;`（46），`is_exist()` 有 `if(f_name.empty())`（59）——同包两种风格。
- 触发条件：任何 API 调用传入 `nullptr`（CLI 下靠 C 标准"`argv[argc]==nullptr`"才没把缺参变成崩溃，见 brief 1.4）。
- 影响：UB/崩溃（`ifstream(nullptr)`、`fopen(nullptr)`、`string != nullptr`）；安全（外部输入控制路径时可被触发）。
- 修复方向：所有接收指针的公开函数统一 `if (!p) return -1;`；C++ 侧改用 `const std::string&`/`std::string_view`。
- 关联：新缺陷（种子 12 只涉及 f_find 的 null）。

### F-40 [S3] 构建/平台耦合：`merge` 只在平台分支定义、`.i` 定义无内联、测试块依赖反斜杠全量头
- 目标：`file.cpp:2,537-570,822-833`；`file_action.i:69`；`src/all/all_h_include.h:4`
- 证据：①`merge` 只在 `#if LINUX_OS`（537）与 `#if WINDOWS_OS`（555）里定义，`do_action:654` 无条件引用——两个宏都没定义时链接失败，都定义时重定义，`file.cpp` 无 `#error` 兜底；②`file_action.i` 在守卫内定义非 `static`/非 `inline` 的 `Action file_action[]`（69），第二个 TU include 即 `multiple definition`；③`#if FILE_TEST` 块 `#include "all/all_h_include.h"`（827），该文件 3072 行、include 全为反斜杠（`src/all/all_h_include.h:4` = `#include "action\action.h"`），Linux/GCC 下不可用（`ai/kb/10-pitfalls.md` P2）；④`FILE_TEST` 与 `src/file/Makefile:9` 的 `-D$(main)_TEST=1` 只有在 `main=FILE`（大写）时才对齐，`build.sh:10` 用 `${1^^}` 保证大写，但 `cd src/file && make main=file`（小写）会静默无 `main()` → 链接失败（`ai/kb/10-pitfalls.md` P4 同类）。
- 触发条件：Linux 构建 `main=FILE`；任一 `.cpp` 额外 include `file_action.i`；未定义平台宏的裸编译。
- 影响：构建失败/重复定义；新人复现困难；Windows 专有路径让 Linux 侧无法开启包测试。
- 修复方向：`.i` 内表加 `static`/`inline`；`merge` 给默认实现（返回 -1 + 错误信息）；`file.h` 顶部加 `#if !defined(WINDOWS_OS) && !defined(LINUX_OS) #error ...`；测试块改用最小 include 集（`file.h` + 必要依赖），删掉 `all_h_include.h` 依赖；Makefile 对 `main` 大小写做校验。
- 关联：新缺陷。

---

## C. 缺陷分布统计

### C.1 按严重度

| 严重度 | 条数 | 条目 |
| --- | --- | --- |
| **S1** 崩溃/数据损坏 | **7** | F-03、F-05、F-15、F-20、F-21、F-28、F-35 |
| **S2** 错误结果/安全 | **25** | F-01、F-02、F-04、F-06、F-07、F-08、F-10、F-12、F-13、F-14、F-17、F-18、F-19、F-22、F-23、F-24、F-25、F-27、F-29、F-33、F-34、F-36、F-37、F-38、F-39 |
| **S3** 资源/性能 | **5** | F-09、F-11、F-30、F-31、F-40 |
| **S4** 风格/可维护性 | **3** | F-16、F-26、F-32 |
| **合计** | **40** | |

### C.2 按函数/模块（按主目标计，跨函数条目重复计入，数量 > 40）

| 函数/模块 | 条目 | 计数 |
| --- | --- | --- |
| `cat` | F-01、F-21 | 2 |
| `f_size` | F-02、F-19 | 2 |
| `f_write` | F-19、F-29 | 2 |
| `swap` | F-03 | 1 |
| `different` | F-04、F-23 | 2 |
| `merge` | F-05 | 1 |
| `checksum` | F-06 | 1 |
| `f_read` | F-07、F-36 | 2 |
| `f_append` | F-08、F-31 | 2 |
| `create` | F-09、F-28、F-31 | 3 |
| `is_exist_func` | F-10 | 1 |
| `compare` | F-11、F-22 | 2 |
| `f_find` | F-12、F-36 | 2 |
| `cut` | F-13 | 1 |
| `find`/`list` | F-18、F-32 | 2 |
| `find_relpace`/`func` | F-24、F-27 | 2 |
| `do_action` | F-25、F-38 | 2 |
| `is_exist` | F-30 | 1 |
| 输出名/默认值 | F-20 | 1 |
| 诊断输出体系 | F-26 | 1 |
| `CfileAllot`/`CfileMem` | F-33、F-34、F-35 | 3 |
| 生命周期/类设计 | F-15 | 1 |
| 动作表 | F-16 | 1 |
| `deal_cmd` | F-17 | 1 |
| argv/参数体系 | F-37 | 1 |
| `Object::get_action` | F-14 | 1 |
| 空指针前置条件 | F-39 | 1 |
| 构建/平台 | F-40 | 1 |
| **合计（目标槽位）** | | **43**（40 条目中 F-19/F-31/F-36 各命中 2 个函数） |

### C.3 按根因类别

| 根因类别 | 条数 | 条目 |
| --- | --- | --- |
| 缓冲区/指针越界、悬空、double free（含 UB） | 7 | F-03、F-10、F-15、F-21、F-35、F-36、F-39 |
| 返回值/流状态未检查（错误被吞、假成功） | 6 | F-07、F-08、F-09、F-13、F-27、F-29 |
| `size_t`/有符号-无符号/`int` 截断 | 5 | F-02、F-06、F-19、F-33、F-38 |
| 区间/偏移/相等判定/API 语义错误 | 9 | F-01、F-04、F-12、F-22、F-23、F-24、F-30、F-34、F-37 |
| 结果值当状态码 / 退出码 | 2 | F-17、F-25 |
| 数据被静默覆盖/删除 | 2 | F-20、F-28 |
| 资源占用/双倍 I/O/句柄 | 2 | F-11、F-31 |
| 命令注入（安全） | 1 | F-05 |
| 平台/构建耦合 | 1 | F-40 |
| 接口设计/输出体系/风格 | 5 | F-14、F-16、F-18、F-26、F-32 |
| **合计** | **40** | |

### C.4 brief 1.7 的 20 条种子覆盖对照

| 种子 | brief 描述（摘要） | 本文条目 | 覆盖 |
| --- | --- | --- | --- |
| 1 | `cat` 显示区间错误 | F-01 | ✔ |
| 2 | `f_size()` off-by-one | F-02 | ✔ |
| 3 | `swap` `size==-1` 越界 / `size>src.size` 未校验 | F-03 | ✔ |
| 4 | `different` 用成员指针打印 | F-04 | ✔ |
| 5 | `merge` 命令注入 / 空格失败 | F-05 | ✔ |
| 6 | `checksum` 返回 `int` 求和溢出 | F-06 | ✔ |
| 7 | `f_read` 读不满仍以 `len` 为有效长度 | F-07 | ✔ |
| 8 | `f_append` 忽略流状态、失败报成功 | F-08 | ✔ |
| 9 | `create` 不关闭流、不检查失败 | F-09 | ✔ |
| 10 | `is_exist_func` 的 `*(cp-1)` 越界 | F-10 | ✔ |
| 11 | `compare` 双倍 I/O | F-11 | ✔ |
| 12 | `f_find` `strstr` 二进制 + null 指针 UB | F-12 | ✔ |
| 13 | `cut` 忽略 `f_read` 失败、`start>size` 返回 0 | F-13 | ✔ |
| 14 | `Object::get_action(char*)` 副作用 | F-14 | ✔ |
| 15 | 析构非虚 + `Cfile` 无拷贝控制 | F-15 | ✔ |
| 16 | 动作值非 BITn / `FileAtcionClass` 死字段 / 双派发 | F-16 | ✔ |
| 17 | `deal_cmd` 恒返回 0、退出码丢失 | F-17 | ✔ |
| 18 | `find`/`list` 缺参不校验 | F-18 | ✔ |
| 19 | `f_write`/`f_size` 用 `size_t` 返回 `-1` | F-19 | ✔ |
| 20 | `s_output_fname` 默认 `"out_file"` 静默覆盖 | F-20 | ✔ |
| — | **新挖**（F-21…F-40） | F-21~F-40 | 20 条新缺陷，主题见 C.3 |

> 覆盖结论：brief 1.7 的 20 条种子 **100% 覆盖**，且每条都能落到"函数 + 行号 + 触发条件 + 修复方向"；新挖 20 条中有 3 条（F-21、F-22、F-23）是种子的"同函数/同链路的另一半根因"，已单独立项以免修复时只修一半。

### C.5 修复优先级建议（与严重度正交，按"触发概率 × 影响"排序）

| 优先级 | 条目 | 理由 |
| --- | --- | --- |
| **P0（先修）** | F-20、F-28、F-03、F-15、F-21、F-35 | 都是"用户正常操作就会数据丢失/崩溃"：默认输出名覆盖、`add` 截断、`swap` 越界、双重释放、`cat` 下溢 |
| **P1** | F-05、F-13、F-07、F-22、F-23、F-19、F-25、F-17、F-08 | 安全/假成功类：注入、假相等、假成功、退出码不可用；修复成本低、收益直接 |
| **P2** | F-01、F-02、F-04、F-06、F-10、F-12、F-24、F-27、F-29、F-30、F-33、F-34、F-36、F-37、F-38、F-39 | 语义/边界/API 契约，需要配套测试 |
| **P3** | F-09、F-11、F-14、F-16、F-18、F-26、F-31、F-32、F-40 | 资源/风格/构建，随重构批次处理 |

> 注意：P0 中的 F-20/F-28 修复会改变 CLI 行为（默认输出变必填、`add` 语义变追加），需要同步更新 `file_action.i` 的帮助文案与 `ai/kb` 文档。

---

## D. 需实测确认项

| 项 | 涉及条目 | 验证方式 |
| --- | --- | --- |
| `printf("%s", nullptr)` 在 MSVC/glibc 的实际行为 | F-04、F-18 | 双平台最小程序 |
| `is_exist` 对目录/设备/FIFO 的返回 | F-30 | 双平台跑 `file exist <dir>` |
| `remove()` 对空目录 | F-13、F-18 附近 | POSIX `remove`=rmdir vs Windows |
| `system()` 返回码编码（POSIX wait status / Windows 子进程码） | F-05、F-25 | 双平台 `merge` 一个不存在文件，看退出码 |
| `swap` 的 `size_t`↔`long` 往返在 32 位的失真 | F-03 | `-m32` 构建 |
| `f_append("a","b")` 字面量转换在不同编译器/标准下的可编译性 | F-08 | `-std=c++11/17 -pedantic-errors` |
| `f_write(name, addr, 0)` 是否二义 | F-19 | 编译试错 |
| `create()` 的 `in|out|trunc` 在文件不存在时是否创建 | F-09、F-28 | 双平台：libstdc++ 与 MSVC 的 `fstream::open` 组合行为 |
| `Cmd5::file(char*)` 内层失败被吞（`md5.cpp:199-201`）的实际表现 | F-39 | 只读文件场景 |
| `Cpath::list` 在 Linux 走 `DIR_T*`（=`char*`）版本、Windows 走 `char*` 重载 | F-18、F-32 | 双平台编译 + 运行 `find` |
| `file_action.i` 被第二个 TU include 后的链接错误 | F-40 | 复制一个空 .cpp include 它，编译链接 |
| 43 个动作的 `int` 动作值回退（`atoll`）范围 | F-16 | `file 3 x`、`file 43 ...` |

---

## E. 与 brief 的不一致汇总（本文发现）

| 项 | brief 说法 | 实读 |
| --- | --- | --- |
| `Object::~Object` 行号 | `object.h:249`（brief 1.1） | `object.h:250`（249 是构造函数声明） |
| `Object` 虚函数区间 | 369-428（60 行） | 61 个虚函数（含 298-299 两个 `execute`；369-428 中 371 是注释行） |
| `Cfile` 覆盖的虚函数 | 隐含 3 个（my_init/do_action/set_action_parameter） | 6 个（+ `func`、`create`、`deal_cmd`）——task-2 说 func/create 是隐藏，实为覆盖 |
| `CfileAllot::allot` 重载 | ×5（brief 1.5） | ×4（`fileAllot.h:31-34`） |
| `Cfile` 公有数据成员 | task-2 说 14 | 12（`file.h:14-24`） |
| `file.h` 声明数 | 44（brief 1.2） | 54（3 构造/析构 + 51 成员函数） |
| `file.cpp` 成员函数定义 | 39（brief 1.2/task-2） | 51 个逻辑成员函数 / 52 个定义点 / 含 `main` 共 56 个定义点 |
| `doc/file/file.txt` 函数数 | 约 80（brief §7） | 81（行 2-82） |
| `cat` 重载数 | task-2 表述"2 个 cat/cut/copy" | `cat` 1 个、`cut` 2 个、`copy` 2 个 |
| `md5()` 未判空文件名（brief 1.2 备注） | 说"未判空文件名" | `md5()` 用 `f_name.c_str()`（恒非 null），真正缺的是 `f_name.empty()` 检查与入参 `nullptr` 检查；`fopen(nullptr)` 只在 API 直传 null 时发生（F-39） |

---

## F. 版本记录

- 2026-11-28：首版草稿。逐段精读覆盖 `file.cpp` 全部 834 行（A.0-A.27 共 28 段）；缺陷 40 条（20 条种子 + 20 条新挖）；行号基于 `src/` 2024-06-22 快照实读。所有"需实测"项见 §D，未在双平台验证前不应把对应条目当定论。



