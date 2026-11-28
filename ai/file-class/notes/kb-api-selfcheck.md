# kb-api 自检报告（02 / 04 / 05 草稿）

> 作者：kb-api（子智能体）；任务：task-2；日期：2026-11-28。
> 自检对象：`ai/file-class/drafts/02-cfile-api-reference.md`、`drafts/04-code-style.md`、`drafts/05-walkthrough-and-defects.md`。
> 方法：先通读 `src/file/`、其直接依赖与 `ai/kb/08/10`，再用 PowerShell 逐行打印断言行号核对；所有"实读内容"均为本机 2024-06-22 `src/` 快照的真实行文本（UTF-8）。

## 1. 行号抽查（25 处，全部逐行实读）

| # | 断言（出自哪篇） | 定位 | 实读内容（截断） | 结论 |
| --- | --- | --- | --- | --- |
| 1 | 02：`my_init` 定义行 | `src/file/file.cpp:11` | `int Cfile::my_init(void* p)` | ✔ |
| 2 | 02/05：输出名默认值 | `src/file/file.cpp:24` | `this->s_output_fname = (char*)"out_file";` | ✔ |
| 3 | 02/05：f_append 写后关闭 | `src/file/file.cpp:73` | `this->ap_fs.close();` | ✔ |
| 4 | 02/05：`f_size()` off-by-one 关键行 | `src/file/file.cpp:109` | `if(this->size>0) return this->size-1;` | ✔ |
| 5 | 02/05：`f_read` 覆盖 size | `src/file/file.cpp:140` | `this->size=len;` | ✔ |
| 6 | 02/05：cat 的 end 指针错误 | `src/file/file.cpp:241` | `Cdisplay::display((uint8_t*)(this->addr+ start), (uint8_t*)(this->addr + size), t);` | ✔ |
| 7 | 05：cut 越界检查 | `src/file/file.cpp:251` | `if(start >this->size)` | ✔ |
| 8 | 02/05：`*(cp-1)` 越界 | `src/file/file.cpp:351` | `if( *(cp-1)!=' '&&*(cp-1)!='\t' )` | ✔ |
| 9 | 05：Windows 分支 replace | `src/file/file.cpp:376` | `r.replace((wchar_t*) p, (wchar_t*) p, (char*)this->cmd.argv[4], (char*)this->cmd.argv[5]);` | ✔ |
| 10 | 02/05：different 打印成员 | `src/file/file.cpp:493` | `printf("%s vs %s\n", this->fname_left, this->fname_right);` | ✔ |
| 11 | 05：merge 用 system | `src/file/file.cpp:549` | `return system(cmd.c_str());//run copy command` | ✔ |
| 12 | 05：swap 第三段 fwrite | `src/file/file.cpp:625` | `ret = fwrite(&target.addr[start+ size], 1, write_size, fp);` | ✔ |
| 13 | 02/05：size 动作 int 截断 | `src/file/file.cpp:653` | `... this->set_main_ret((int)this->f_size());` | ✔ |
| 14 | 02：crc 算法白名单 | `src/file/file.cpp:679` | `if (argc > 3 && 0 != strstr(argv[3], (char*)"crc")) this->crc_func = argv[3];` | ✔ |
| 15 | 02/05：silent 位置相关 | `src/file/file.cpp:806` | `if (this->get_cmd(argc, argv, (char*)"silent") > 0) this->silent = 1;` | ✔ |
| 16 | 05：main 返回 main_return_value | `src/file/file.cpp:832` | `return 	f.main_return_value;//this->set_main_ret` | ✔ |
| 17 | 02/05：Object 析构非虚 | `src/object/object.h:250` | `~Object();//clears` | ✔（brief 写 249，实为 250） |
| 18 | 05：get_action(char*) 移动指针 | `src/object/object.cpp:951` | `this->action_table++;` | ✔ |
| 19 | 02：get_cmd 从尾扫 | `src/object/object.cpp:1654` | `if (0 == strcmp(argv[argc], cmd)) return argc;` | ✔ |
| 20 | 05：CfileAllot fsize 32 位缺陷 | `src/file/fileAllot.cpp:118` | `return ftell(fp);//fell()  should update of 64 bit operate system` | ✔ |
| 21 | 05：string 类型忽略 end | `src/output/display.cpp:113` | `if (t == DisplayType::string) std::cout << (char *)start << endl;` | ✔ |
| 22 | 02：md5 1KB 流式 | `src/math/md5.cpp:173` | `while ((input_size = fread(input_buffer, 1, 1024, file)) > 0) {` | ✔ |
| 23 | 05：f_write 调用不检查（insert） | `src/algorithm/insert.cpp:189` | `foutput.f_write(output_file, this->insert_parameter.result_start, this->insert_parameter.result_end);` | ✔ |
| 24 | 05：f_write 调用不检查（replace） | `src/algorithm/replace.cpp:343` | `f.f_write(outputfile, r.result, (size_t)r.result_size);` | ✔ |
| 25 | 05：Cmain 用 is_exist_func 查 main | `src/main/main.cpp:25` | `return this->is_exist_func(f_name,(char *)"main");` | ✔ |

补充抽查（写作中引用但未列上表）：

| 断言 | 定位 | 实读内容 | 结论 |
| --- | --- | --- | --- |
| 动作表起始 | `src/file/file_action.i:69` | `Action file_action[] = {` | ✔ |
| 动作表锚点 | `src/file/file_action.i:130` | `{ 0,0,EatcionRelation::none,nullptr },` | ✔ |
| COUNT 宏 | `src/file/file_action.i:133` | `#define  FILE_ACTION_COUNT (sizeof(file_action) / sizeof(Action))` | ✔ |
| `Cfile` 覆盖 func/create | `src/file/file.h:64,65` | `int func(void *p=nullptr);` / `int create(void *p = nullptr);` | ✔ |
| `CFILE_FILE_OUT` | `src/file/file.h:8` | `#define CFILE_FILE_OUT "cfile.out"` | ✔ |
| `Object::my_init` 是虚函数 | `src/object/object.h:380` | `virtual int my_init(void* p=nullptr);//object init` | ✔ |
| `Object::func/create` 是虚函数 | `src/object/object.h:378,379` | `virtual int func(void* p=nullptr);` / `virtual int create(...)` | ✔ |
| `ap_fs` 成员 | `src/file/file.h:16` | `std::fstream ap_fs;//for Cfile::f_append()` | ✔ |
| `CmyMemory::allot` new[] | `src/memory/myMemory.cpp:55` | `this->addr = new char[size];//` | ✔ |
| `CmyMemory::delete_me` delete[] | `src/memory/myMemory.cpp:76` | `delete[](char*) this->addr;` | ✔ |
| Linux 平台宏注入 | `src/file/Makefile:9` | `-DLINUX_OS -D$(main)_TEST=1 -D$(debug)_DEBUG=1 \` | ✔ |
| Windows 平台宏注入 | `winIwant/file/file/file.vcxproj:108` | `/D FILE_TEST=1 /D WINDOWS_OS=1 ...` | ✔ |
| build.sh 大写变量 | `build.sh:10` | `make main=${1^^} debug=${2^^}` | ✔ |
| all_h_include.h 反斜杠 | `src/all/all_h_include.h:4` | `#include "action\action.h"` | ✔ |
| Ccode 的 create+f_append 模式 | `src/code/code.cpp:115,120` | `this->file_h.create();` / `this->file_h.f_append(this->code_buf);` | ✔ |
| 日志 f_append 调用 | `src/stock/stock_question.cpp:179` | `file.f_append(log,this->q_buf);` | ✔ |
| `Cpath::list` term 子串匹配 | `src/path/path.cpp:77` | `if (term && !strstr(p_dirent->d_name, term)) continue;` | ✔ |
| `Cinsert` argv[6] 访问 | `src/algorithm/insert.cpp:271` | `if ( (argv[4][0] == 'F' \|\| ... ) && (argv[6][0] == 'L' ...) )` | ✔ |
| `Cmd5::file` 吞内层返回值 | `src/math/md5.cpp:199-201` | `this->file(fp, result,len); fclose(fp); return 0;` | ✔ |

## 2. 函数计数核对（脚本实测）

脚本：PowerShell 逐行正则 + 人工复核（见 §2.1 命令）。文件大小：`file.cpp` 24,347 B、`file.h` 3,139 B、`file_action.i` 9,951 B。

| 项 | 期望 | 实测 | 说明 |
| --- | --- | --- | --- |
| `file.cpp` 中 `Cfile::` 成员函数定义点 | 52（51 逻辑 + merge 平台双定义） | **52** | 行号：11,44,57,63,77,83,89,96,107,114,146,152,167,173,197,203,214,219,227,235,245,271,276,281,286,292,297,310,315,324,329,341,366,393,408,422,435,456,467,502,513,526,532,538,556,573,585,597,633,639,671,790 |
| 构造/析构定义 | 3（28,33,39） | **3** | `Cfile::Cfile()`/`Cfile(char*)`/`~Cfile` 不被上面的正则匹配（无返回类型）；合计成员定义点 55 |
| `main` 定义 | 1（828） | **1** | 仅 `#if FILE_TEST` 内 |
| **`file.cpp` 定义点合计** | **56** | **56** | 52 + 3 + 1 |
| **逻辑成员函数** | **51** | **51** | 52 个定义点中 `merge`（538/556）算 1 个 |
| `file.h` 函数声明 | 54（3 构造/析构 + 51） | **54** | 行号：26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79 |
| `f_append` 重载 | 6 | **6** | 定义 63,77,83,89,286,292 |
| `f_write` 重载 | 3 | **3** | 513,526,532 |
| `f_size`/`f_read`/`checksum`/`crc`/`md5`/`cut`/`copy`/`f_find`/`compare`/`different`/`is_exist`/`swap` 重载 | 均 2 | **均 2** | 逐一核对 `file.h`；`cat` 为 1 个定义（3 默认参） |
| `Object` 虚函数总数 | 61 | **61** | 298-299 的 2 个 `execute` + 369-428 的 59 个（371 是注释行，不计） |
| `Cfile` 覆盖的虚函数 | 6 | **6** | my_init、do_action、set_action_parameter、func、create、deal_cmd（签名逐条比对） |
| 动作表行数 | 43 动作 + 1 锚点 = 44 | **43 + 1** | FileAtcionClass 列非空行 43；锚点 130；`FILE_ACTION_COUNT=44` |
| `CfileAllot::allot` 重载 | 4 | **4** | `fileAllot.h:31-34` |
| `doc/file/file.txt` 函数数 | 81 | **81** | 总行 82，行 2-82 |
| 能力矩阵统计 | 6 + 9 + 66 = 81 | **81** | 02 §6 |
| 缺陷条数 | 40 | **40** | F-01…F-40；S1=7 / S2=25 / S3=5 / S4=3 |
| 种子覆盖 | 20/20 | **20/20** | 05 §C.4 对照表 |

### 2.1 复核命令（可重跑）

```powershell
# file.cpp 定义点
$fc = Get-Content 'src\file\file.cpp' -Encoding UTF8
for($i=0;$i -lt $fc.Count;$i++){ if($fc[$i] -match '^(int|size_t|char \*|Cfile::|void)\s*Cfile::'){ $i+1 } }
# file.h 声明行（含 ~Cfile）
$fh = Get-Content 'src\file\file.h' -Encoding UTF8
for($i=0;$i -lt $fh.Count;$i++){ if($fh[$i] -match '^\t\t(int|size_t|char \*|void|Cfile|~Cfile)\s'){ $i+1 } }
# object.h 虚函数
(Get-Content 'src\object\object.h' -Encoding UTF8 | Select-String '^\s*virtual').Count   # 61
# 动作表行
(Get-Content 'src\file\file_action.i' -Encoding UTF8 | Select-String '^\s*\{\s*\(int\)FileAtcionClass').Count  # 43
# PHP 函数数
(Get-Content 'doc\file\file.txt' -Encoding UTF8).Count - 1   # 81
```

### 2.2 三篇成品的自动化复核结果

| 检查项 | 脚本判据 | 结果 |
| --- | --- | --- |
| 02 §4.1 虚函数表 | `sed`/正则提取 `\| N \|` 行，比对 `object.h` 的 `virtual` 声明序列 | **61 行、编号 1-61 无缺号无重号、函数名顺序与 `object.h` 完全一致** |
| 02 §6 能力矩阵 | 统计 §6 表格的 `✅/◐/❌` | **80 行：6/9/65**；另 `is_writable`+`is_writeable` 合行、`disk_free_space` 与 `diskfreespace` 分列，函数名覆盖 **81/81** |
| 02 重载矩阵 | 人工 + 行号抽查 | `f_append` 6 行 / `f_write` 3 行 / `crc` 2 行齐全 |
| 04 规则 | `^### (CS-\d+)` | **28 条，编号 1-28 无缺号** |
| 05 缺陷 | `^### (F-\d\d) \[(S\d)\]` | **40 条，编号 1-40 无缺号**；严重度 **S1=7 / S2=25 / S3=5 / S4=3** |
| 05 每条字段 | 逐块检查 `目标/证据/触发条件/影响/修复方向` | **40/40 条字段齐全** |
| 05 逐段精读 | `^### A\.\d+` | **28 段（A.0-A.27）**，覆盖 `file.cpp` 834 行 |
| 05 种子对照 | 人工核对 brief 1.7 的 20 条 | **20/20 全覆盖**（F-01…F-20 与种子一一对应） |

### 2.3 额外发现：`doc/file/file.txt` 含 U+200B 零宽空格

能力矩阵的数据源 `doc/file/file.txt` 是从 PHP 手册粘贴的，**19 个函数名夹带 U+200B 零宽空格**（`disk_​free_​space`、`file_​exists`、`is_​dir`、`realpath_​cache_​get`、`set_​file_​buffer` 等，全部 19 行见下）。这会导致 `grep`/字符串比较"看起来一样却匹配不上"，也解释了 brief 里部分名字渲染异常。

- 检测方式：`(Get-Content doc\file\file.txt -Encoding UTF8) | Where-Object { $_.Contains([char]0x200B) }` → **19 行**（行号 10、11、20、21、22、47、48、49、50、51、52、53、54、61、62、63、69、70、75）。
- 影响：`doc/file/file.txt` 作为"能力矩阵基准"应先清洗；本稿 02 §6 已按可见字符书写并加注。
- 建议：定稿前在 `ai/file-class/tools/` 加一个清洗脚本（`-replace [char]0x200B,''`），并用清洗后清单跑一遍能力矩阵脚本。

## 3. 三篇之间的关系与边界

| 文档 | 回答的问题 | 与其它篇的边界 |
| --- | --- | --- |
| 02 API 参考 | "每个函数怎么调、返回什么、谁在用、有什么陷阱" | 不展开缺陷清单（F-xx 只交叉引用）；不写逐段精读 |
| 04 代码风格 | "什么样的代码是本仓库认可的写法" | 规则只取本包/依赖包实证；不重复 05 的缺陷分析，只把已有缺陷当反例引用 |
| 05 精读 + 缺陷 | "每段代码想干什么、实际错在哪、怎么修" | 覆盖 brief 1.7 全部种子 + 20 条新缺陷；不重复 02 的签名细节 |

## 4. 与 brief / task-2 不一致之处（已写入 02 §7 与 05 §E）

1. **`file.cpp` 成员函数定义数**：brief/task-2 写 39；实测 **51 个逻辑成员函数 / 52 个定义点 / 含构造析构与 main 共 56**。
2. **`file.h` 声明数**：brief 写 44；实测 **54**（3 构造/析构 + 51 成员函数）。
3. **`Cfile` 公有数据成员**：task-2 写 14；实测 **12**（`file.h:14-24`）。
4. **`Cfile` 覆盖的虚函数**：task-2 写 3 个（my_init/do_action/set_action_parameter）并称 func/create 是"隐藏"；实测 **6 个覆盖**（+ func、create、deal_cmd），`different`/`copy` 才是隐藏（参数表不同），`rm/rn/cat` 等为新名字。
5. **`Object` 虚函数**：brief 只给 369-428 区间；实测另有 298-299 两个 `execute`，共 **61** 个。
6. **`Object::~Object` 行号**：brief 写 `object.h:249`；实为 **250**（249 是构造声明）。
7. **`CfileAllot::allot` 重载数**：brief 写 ×5；实测 **×4**。
8. **`cat` 重载数**：task-2 写"2 个 cat/cut/copy"；实测 `cat` **1** 个、`cut` 2 个、`copy` 2 个。
9. **`doc/file/file.txt` 函数数**：brief 写"约 80 个"；实测 **81**。
10. **`md5()` 未判空文件名**（brief 1.2 备注）：`md5()` 用 `f_name.c_str()` 恒非 null，真实缺陷是"未判 `f_name.empty()`/入参 `nullptr`"，已改写在 F-39。

## 5. 不确定项 / 需实测（未在本文档树内验证）

| 项 | 影响条目 | 为什么不确定 |
| --- | --- | --- |
| `printf("%s", nullptr)` 在 MSVC/glibc 的实际行为 | F-04、F-18 | 标准 UB；glibc 打印 `(null)`，MSVC 部分版本崩溃/部分打印 |
| `is_exist` 对目录/设备/FIFO 的返回 | F-30 | `fstream` 对目录：libstdc++ 与 MSVC CRT 行为不同 |
| `remove()` 对空目录 | F-28/F-13 附近 | POSIX `remove`=rmdir，Windows 只删文件 |
| `system()` 返回码编码 | F-05、F-25 | POSIX 是 `wait(status)`、Windows 是子进程退出码；影响 `merge` 的退出码结论 |
| 32 位平台 `swap` 的 `size_t`↔`long` 往返 | F-03 | 只有 64 位环境实读；`-m32` 未验证 |
| `create()` 的 `in|out|trunc` 在文件不存在时是否创建 | F-09、F-28 | libstdc++/MSVC 的 `fstream::open` 组合行为有差异，未双平台实测 |
| `f_append("a","b")` 字面量→`char*` 的可用性 | 04 CS-19 相关、02 §2.2 | C++11 起标准 ill-formed，GCC/MSVC 以扩展接受；未用 `-pedantic-errors` 验证 |
| `f_write(name, addr, 0)` 是否二义 | F-19 | 依赖编译器对 `0 → uint8_t*` 空指针转换的候选排序 |
| `file_action.i` 第二 TU include 的链接错误 | F-40 | 未实际制造第二 TU；按 C++ ODR 推断 |
| `Cpath::list` 在 Linux 的 `char*` 路径 | F-18、F-32 | Windows 才有 `list(char*,...)` 重载；Linux 走 `DIR_T*`（`DIR_T=char`），未双平台运行验证 |
| `file 3 x` 数字动作回退 | F-16 | 依赖 `atoll("3")`，未实跑 |

## 6. 交付物清单

| 文件 | 规模（行） | 状态 |
| --- | --- | --- |
| `ai/file-class/drafts/02-cfile-api-reference.md` | 912 行 | 完成（51 成员函数 + 3 构造/析构 + main 全覆盖；重载矩阵、虚函数全表、CfileAllot、80 行能力矩阵覆盖 81 个 PHP 函数名） |
| `ai/file-class/drafts/04-code-style.md` | 300 行 | 完成（28 条可勾选规则，每条判据+正例+反例；附勾选清单与现状统计） |
| `ai/file-class/drafts/05-walkthrough-and-defects.md` | 622 行 | 完成（28 段精读 + F-01…F-40 + 统计/种子对照/优先级） |
| `ai/file-class/notes/kb-api-selfcheck.md` | 174 行 | 完成（25 处行号抽查 + 计数核对 + 自动化复核 + 不一致清单 + 不确定项） |

## 7. 未做/留给主智能体

- 未改 `src/`、`doc/`（遵守 brief 硬规则）。
- 未运行构建（本机无 Linux 工具链；Windows `winIwant` 工程未编译验证）。
- 缺陷修复代码未落地（属后续任务）；05 §C.5 已给优先级。
- 文献 ID（S01-S40）未在 02/04/05 中引用：本任务三篇是"事实/风格/缺陷"文档，不是优化条目；若定稿需要与 P1-P5 优化区对齐，可按 05 §C.5 的 P0/P1 清单补 `[Sxx]`。
