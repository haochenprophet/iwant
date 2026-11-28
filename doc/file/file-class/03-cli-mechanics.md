# 03 命令行机理：从 main 到 do_action 的完整链路

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/03-cli-mechanics.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 导语：本篇只讲“一条 `file` 命令是怎样被解释并执行完的”。入口是 `main`（`FILE_TEST` 下的测试 main），随后依次经过 `deal_cmd` 的六步、`get_cmd` 取 `silent`、`get_action` 名称查表与数字回退、`set_action_parameter` 把 argv 落进字段、`do_action` 的 21 个分支，最后把业务返回值写进 `main_return_value` 并作为进程退出码返回。本篇同时给出 43 条命令的逐条参数表、8 个真实命令的完整走查、退出码语义与丢失链路、错误信息文本清单，以及 Windows/Linux 差异。行号统一写成 `src/file/file.cpp:114` 形式；标记“需实测确认”的地方表示源码可读但运行期行为未在当前源码构建物上验证。结论汇总见第 12 节“本章结论”。

## 1 完整调用链

### 1.1 独立入口（`file.exe`）

```
file.exe <action> [arg2 [arg3 ...]] [silent]            argv[0]=程序名
└─ main(int argc, char* argv[])                        src/file/file.cpp:828   （仅 #if FILE_TEST）
   ├─ Cfile f;                                         src/file/file.cpp:830
   │    └─ Object 构造：id=++object_id、silent=0、action=0、error=0、main_return_value=-1
   │                                                   src/object/object.cpp:90-134、:123
   └─ f.deal_cmd(argc, argv)                           src/file/file.cpp:831
      ├─ step1  argc < 3 → action_help(file_action,44) → return -1
      │                                                 src/file/file.cpp:795-799
      ├─ step2  cmd.argc = argc; cmd.argv = argv        src/file/file.cpp:802-803
      ├─ step3  get_cmd(argc,argv,"silent") > 0 → silent = 1
      │                                                 src/file/file.cpp:806；src/object/object.cpp:1649-1657
      ├─ step4  action = get_action(file_action,44,argv[1])
      │                                                 src/file/file.cpp:809；src/object/object.cpp:934-942
      │         未命中（0）→ action = atoll(argv[1])    src/file/file.cpp:810
      │         仍为 0 → return -1                      src/file/file.cpp:811
      ├─ step5  set_action_parameter(argc,argv) != 0 → return -1
      │                                                 src/file/file.cpp:814；定义 :671-788
      │         公共首步：f_name = argv[2]              src/file/file.cpp:674
      │         按动作分支：range/display/out/fname/crc_func/swap_* 等
      └─ step6  do_action()                             src/file/file.cpp:817；定义 :639-667
                21 个 if 分支 → set_main_ret(业务返回值) src/file/file.cpp:641-665；src/object/object.h:290
   └─ return f.main_return_value                        src/file/file.cpp:832   （deal_cmd 的返回值被丢弃）
```

`main` 只在 `#if FILE_TEST` 内编译（`src/file/file.cpp:826`）；`FILE_TEST` 在本文件里默认 0（`src/file/file.cpp:822-824`），构建时由外部宏打开：Linux 走 `-D$(main)_TEST=1`（`src/file/Makefile:9`，需以 `main=FILE` 调用），Windows 走 `/D FILE_TEST=1`（`winIwant/file/file/file.vcxproj:108`、`:124`）。

### 1.2 派发入口（父对象家族树）

```
parent.exe file <action> [args...] [silent]             argv[0]=父程序名
└─ Object::dispatch_cmd(argc, argv)                     src/object/object.cpp:1437
   ├─ isMe(argv[1])（比较 name="Cfile" 或 alias="file"） src/object/object.cpp:1443、:268-273
   └─ this->deal_cmd(argc - 1, &argv[1])                src/object/object.cpp:1448
        └─ 之后与 1.1 的 deal_cmd 完全同构：新 argv[0]=类名，新 argv[1]=动作词
```

argv 前移一位是 file 内部永远以 `argv[1]` 为动作词的原因（`src/file/file.cpp:670` 的注释、`:809` 的取词）。注意 `dispatch_cmd` 在命中后固定 `return 0`（`src/object/object.cpp:1448-1449`），把 `deal_cmd` 的返回值丢掉；家族遍历分支则无论子对象成败都 `return -1`（`src/object/object.cpp:1452-1467`）。

### 1.3 步骤—代码对照表

| 步骤 | 位置 | 做什么 | 失败时的可见行为 |
| ---: | --- | --- | --- |
| 对象构造 | `src/object/object.cpp:90-134` | 分配 `id`；`silent=0`、`action=0`、`error=0`、`main_return_value=-1` | — |
| 1 输入检查 | `src/file/file.cpp:795-799` | `argc < 3` 即打印 43 条动作帮助并返回 -1 | 帮助输出（`[action]:` 表头 + 43 条动作行，共 44 行）；退出码 -1 |
| 2 存命令行 | `src/file/file.cpp:802-803` | 原始 `argc/argv` 快照进 `cmd`（含 `argv[0]`、含 `silent`） | — |
| 3 silent | `src/file/file.cpp:806` | `get_cmd` 从尾部找精确词 `silent`，命中置位 | 不命中则继续 |
| 4 取动作 | `src/file/file.cpp:809-811` | 名称查表；未命中用 `atoll(argv[1])`；仍 0 返回 -1 | 无任何提示（除非此前 silent 已置位） |
| 5 设参数 | `src/file/file.cpp:814`、`:671-788` | `f_name=argv[2]`，再按动作解析其余槽位 | 依分支：43 条动作帮助 / 一行消息 / 静默通过 |
| 6 执行 | `src/file/file.cpp:817`、`:639-667` | 21 个 `if` 分支调业务方法并 `set_main_ret` | 分支恒返回 0，错误只体现在 `main_return_value` |
| 返回 | `src/file/file.cpp:819`、`:832` | `deal_cmd` 返回 0；`main` 返回 `main_return_value` | 早期错误路径返回 -1，`main_return_value` 保持 -1 |

## 2 argv 契约

### 2.1 两种 argv 布局

| 位置 | 独立运行 `file.exe find . txt` | 派发运行 `parent.exe file find . txt` | file 内部视角 |
| --- | --- | --- | --- |
| `argv[0]` | `file.exe`（程序名） | `file`（类名/别名） | 不使用（`get_cmd` 从尾部扫，动作从 `argv[1]` 取） |
| `argv[1]` | `find`（动作词） | `find`（动作词） | 动作词（`src/file/file.cpp:809`） |
| `argv[2]` | `.`（主参数） | `.`（主参数） | 无条件写入 `f_name`（`src/file/file.cpp:674`） |
| `argv[3]` | `txt` | `txt` | 动作专属参数 |
| `argv[argc]` | `nullptr` | `nullptr` | 可选参数缺省时的“哑值”，见 2.2 |
| `argc`（file 内） | 原始 argc | 原始 argc − 1 | 阈值判断用原始计数，`silent` 也计入 |

### 2.2 `argv[argc] == nullptr` 与“缺参不崩”

C++ 标准保证 `main` 的 `argv[argc]` 是空指针。`file` 把这一个“多出来”的元素当作缺参的哑值使用：

- `find`/`fd`/`list`/`ls`/`dir`/`ll` 在 `do_action` 里**不加 argc 校验**就读取 `argv[2]`、`argv[3]`（`src/file/file.cpp:662`、`:664`）。当执行 `file.exe find .` 时 `argc == 3`，`argv[3]` 恰好是空指针，指针读取本身合法。
- 空指针被传入 `Cfile::find(dir, term)`，先被 `printf("dir=%s\\%s\n", dir, term)`（`src/file/file.cpp:318`）打印，再传给 `Cpath::list`。`Cpath` 的 `char*` 入口会判空返回 -1：Linux 版在 `src/path/path.cpp:45`，Windows 版在 `src/path/path.cpp:215`。
- 把空指针交给 `printf("%s")` 属未定义行为；glibc 与 UCRT 实测都输出 `(null)`。在仓库根 2024-05-16 旧产物上执行 `file.exe find .` 得到 `dir=.\(null)` 与退出码 0（旧产物实测，见 notes）。
- 只有 `find`/`list` 会读到 `argv[argc]`；其余动作的槽位读取都有 `argc > N` 守卫（`src/file/file.cpp:679-785`），最远的读取是 `swap` 的 `argv[6]`（`:784`，先由 `argc < 6` 挡掉）与 `replace`/`insert` 切片后的内部 argv，未发现读过 `argv[argc]` 之外的元素。

### 2.3 `cmd` 快照与 argv 切片

`deal_cmd` 在步骤 2 把原始 `argc/argv` 存进 `Object::cmd`（`Ccmd` 定义 `src/object/object.h:122-130`；赋值见 `src/file/file.cpp:802-803`）。`merge`/`replace`/`insert` 三个动作把 `cmd.argv` 前移一位再交给内部函数：

| 动作 | 调用 | 内部 argv 布局 | 证据 |
| --- | --- | --- | --- |
| `merge` | `merge(cmd.argc-1, &cmd.argv[1])` | `argv[0]="merge"`、`argv[1..]`=文件与输出 | `src/file/file.cpp:654` |
| `replace` | `replace(cmd.argc-1, &cmd.argv[1])` | `argv[0]="replace"`、`argv[1]=in`、`argv[2]=out`、`argv[3]=find`、`argv[4]=replace`、`argv[5]=type`、`argv[6]=endfind`、`argv[7]=flag` | `src/file/file.cpp:655`、`:573-583` |
| `insert` | `insert(cmd.argc-1, &cmd.argv[1])` | `argv[0]="insert"`、`argv[1]=in` … `argv[6]=L/O/B/A` | `src/file/file.cpp:658`、`:585-595` |

因此这三个动作的“必填个数”是按 CLI 位置算的：`replace` 至少 `in/out/find/replace/type` 五个参数（原始 `argc >= 7`，因为 `Cfile::replace` 检查 `argc < 6`，`src/file/file.cpp:576`）；`insert` 至少六个参数（原始 `argc >= 8`，`src/file/file.cpp:588` 检查 `argc < 7`）。

## 3 silent：位置无关开关的真实语义

### 3.1 实现

```cpp
int Object::get_cmd(int argc, char *argv[], char *cmd)   // src/object/object.cpp:1649
{
    while (argc > 0) { argc--; if (0 == strcmp(argv[argc], cmd)) return argc; }
    return -1;
}
```

`get_cmd` **从尾部向头部扫**，返回命中下标（不是布尔值），未命中返回 -1。`file` 在步骤 3 只判断 `> 0`（`src/file/file.cpp:806`），所以：

- 开关词必须是精确的 `silent`（区分大小写，`SILENT` 无效）。
- 允许出现在动作词之后的任意位置，`silent` 不会被删除，仍占用一个 argv 槽。
- 若 `silent` 出现在 `argv[0]`（理论上不可能，除非把程序改名成 `silent`），下标为 0，`> 0` 不成立，开关不生效；在 `argv[1]` 则虽返回 1（置位成功），但随后 `get_action(argv[1])` 查不到 `silent` 且 `atoll("silent")==0`，最终以 -1 退出（`src/file/file.cpp:810-811`）。
- 多个 `silent` 时返回最靠后的下标，但仍只是一个布尔标志。

### 3.2 受 `silent` 抑制的 5 个打印点

| 打印 | 位置 | 影响动作 |
| --- | --- | --- |
| `is_exist=<0/1>` | `src/file/file.cpp:53` | `exist`/`ex` |
| `<file> size=<N>` | `src/file/file.cpp:103` | `size`/`sz`（另被 `compare`/`different` 的 `f_size` 调用间接触发） |
| `check_sum=0x%08X` | `src/file/file.cpp:163` | `checksum`/`chksum` |
| `check_crc=0x%08X` | `src/file/file.cpp:193` | `crc` |
| `cut file:... out=...` 横幅 | `src/file/file.cpp:247` | `cut`/`copy`/`cp` |

### 3.3 **不受** `silent` 抑制的输出

- 帮助（`action_help`，`src/object/object.cpp:921-932`）。
- `read`/`cat` 的文件内容（`Cdisplay::display`，`src/output/display.cpp:110-118`）。
- `md5` 的 32 个十六进制字符（16 字节摘要）与前后缀（`src/math/md5.cpp:209-220`）。
- `compare`/`different` 的结论行与差异行（`src/file/file.cpp:461-463`、`:493`、`:507-509`）。
- `find`/`list` 的 `dir=...` 横幅与路径列表（`src/file/file.cpp:318`、`:332`）。
- 错误信息：`f_read` 短读、`cut` 越界、`rm`/`rn` 失败、`merge` 的命令文本等（见第 10 节）。
- 结论：`silent` 只是“查询类结果行”的开关，不是全局静默；需要完全安静请结合退出码判断。

### 3.4 位置无关的代价：会吃掉一个参数槽

`silent` 不删除自身，而 `set_action_parameter` 与 `do_action` 都按位置取参，所以放在动作专属参数之前会被当成参数值。真实副作用如下（`†` 为旧产物实测）：

| 命令 | `silent` 被当成 | 实际后果 | 证据 |
| --- | --- | --- | --- |
| `file cut a.txt 0 2 silent†` | `argv[5]` = 输出文件名 | 输出写到名为 `silent` 的文件（不是 `cfile.out`），退出码 = 写入字节数 2 | `src/file/file.cpp:692-693`、`:643`、`:268` |
| `file cp a.txt silent†` | `argv[3]` = 输出文件名 | 复制到名为 `silent` 的文件，退出码 = 字节数 3 | `src/file/file.cpp:722-723`、`:644` |
| `file exist a.txt silent†` | 正确用法（尾部） | 结果行被抑制，退出码仍为“存在=1” | `src/file/file.cpp:53` |
| `file exist silent a.txt` | `argv[2]` = 目标文件 | 检查的是文件 `silent`，不是 `a.txt`，并置静默 | `src/file/file.cpp:674` |
| `file compare a silent` | `argv[3]` = 右文件 | 通过 `argc > 3` 校验，比较 `a` 与 `silent`，不报缺参 | `src/file/file.cpp:731-734` |
| `file fr . txt x silent` | `argv[5]` = 替换目标串 | 通过 `argc > 5` 校验，替换目标变成 `silent` | `src/file/file.cpp:752-759`、`:663` |
| `file replace in out find repl S silent` | 内层 `argv[6]` = `end_find` | 通过 `argc >= 7` 校验，`end_find="silent"` 参与替换语义 | `src/file/file.cpp:655`、`src/algorithm/replace.cpp:395-399` |
| `file merge a.txt b.txt silent` | `argv[3]` = 输出文件 | 输出文件变成 `silent`，`b.txt` 仍是输入 | `src/file/file.cpp:654`、`:544-546`（Linux）/`:560-566`（Windows） |

结论：**`silent` 应放在命令末尾，且不要用它去“补足”缺参**；它会让 `argc` 阈值校验误通过。

## 4 `get_action` 与数字动作回退

### 4.1 名称查表

```cpp
ACTION_T Object::get_action(Action * a, int count, char * name)   // src/object/object.cpp:934
{
    for (int i = 0; i < count; i++) {
        if (is_action_end(&a[i])) break;        // 遇到锚点停止
        if (0 == strcmp(a[i].name, name)) return a[i].t;
    }
    return (ACTION_T)0;
}
```

- 逐条 `strcmp` 动作表的第 5 列命令词（`src/file/file_action.i:70-128`），区分大小写；`file READ a.txt` 不会命中 `read`。
- 扫描到锚点（`src/file/file_action.i:130`）即停，因此 `FILE_ACTION_COUNT=44` 里实际比较 43 条。
- 未命中返回 `(ACTION_T)0`（即 `FileAtcion::none`）。
- 表序即帮助打印序，`action_help` 把 `(int)t` 一并打印（`src/object/object.cpp:927`），所以数字回退值在帮助里可见。

### 4.2 数字回退

步骤 4 在名称未命中时执行 `this->action = atoll(argv[1])`（`src/file/file.cpp:810`）。`atoll` 只取前缀数字，不校验整串，因此：

- 数字与 01 篇第 6.2 节的“序号值”一一对应：`1=read`、`2=cat`、`3=cut`、`4=copy`、`5=cp`、`6=create`、`7=add`、`8=remove`……`42=swap`、`43=sw`。
- 例：`file.exe 1 a.txt` 等价于 `file.exe read a.txt`（旧产物实测输出文件内容、退出码 0）；`file.exe 18 a.txt` 等价于 `size`。
- 前缀解析的副作用：`file.exe 12abc a.txt b2.txt` 中 `atoll("12abc")==12`，执行的是 `rename`（旧产物实测：`a.txt` 被改名为 `b2.txt`，退出码 0）。
- 数字 0：走 `return -1`（`src/file/file.cpp:811`），不执行任何动作。
- 数字 44 及以上、负数：`atoll` 返回非 0，步骤 4/5 都会通过，但 `do_action` 的 21 个分支一个都不命中（`src/file/file.cpp:641-665`），`main_return_value` 保持初值 -1 → 进程以 -1 退出；无任何提示。旧产物上 `file.exe 999 a.txt` 实测无输出、退出码 -1。
- 非数字非动作的词：`atoll` 返回 0 → `return -1`，同样无提示。旧产物上 `file.exe nope a.txt` 实测无输出、退出码 -1。

### 4.3 例外：`get_action(char*)` 不在这条链路上

`Object::get_action(char* name)`（`src/object/object.cpp:944-955`）虽然存在，但 file 不使用；它会自增 `this->action_table`（`:951`），属于内核缺陷，与本篇链路无关。

## 5 `set_action_parameter`：参数落槽

入口无条件执行 `this->f_name = argv[2]`（`src/file/file.cpp:674`）。由于步骤 1 已保证 `argc >= 3`，`argv[2]` 必然存在（可能是 `silent` 或空串，取决于用户输入）。之后按动作分 7 组解析：

| 动作组 | 行号 | 写入的字段 | 校验方式 | 缺参行为 |
| --- | --- | --- | --- | --- |
| `crc` | `src/file/file.cpp:677-681` | `crc_func = argv[3]`（仅当含子串 `crc`），否则 `nullptr` | `argc > 3` 且 `strstr(argv[3],"crc")` | 无参数则默认 `crc32`（`src/math/crc.cpp:21-22`） |
| `cut` | `src/file/file.cpp:683-694` | `range_start`（默认 0）、`range_amount`（默认 -1）、`s_output_fname`（默认 `CFILE_FILE_OUT`） | `argc > 3/4/5` 分别生效 | 全部有默认值，可直接 `file cut a.txt` |
| `cat` | `src/file/file.cpp:697-713` | `range_start`（0）、`range_amount`（-1）、`display_type`（string） | `argc > 3/4/5`；类型只认 `string`/`hex`/`hex_offset` | 未知类型不报错，保持默认 string |
| `copy`/`cp`/`rename`/`rn`/`move`/`mv` | `src/file/file.cpp:716-724` | `s_output_fname = argv[3]`，缺省 `CFILE_FILE_OUT` | `argc > 3` | 缺省目标名 `cfile.out`，不是“保持原名” |
| `compare`/`fc`/`different`/`diff` | `src/file/file.cpp:727-739` | `fname_left=argv[2]`、`fname_right=argv[3]`、`diff_file=argv[4]`（可选） | `argc > 3` 否则 43 条动作帮助 + -1 | 帮助 + -1；`argc > 4` 才设 diff 日志名 |
| `find_relpace`/`fr` | `src/file/file.cpp:742-759` | 不写字段，只做两段重复校验（第一段 `argc > 3` 空体，第二段 `argc > 5`） | 实际要求 `argc > 5` 否则 43 条动作帮助 + -1 | 帮助 + -1 |
| `md5` | `src/file/file.cpp:762-771` | `before=argv[3]`、`after=argv[4]`（均可选） | `argc > 3/4` | 前后缀为空 |
| `swap`/`sw` | `src/file/file.cpp:774-785` | `src_file`、`target_file`、`swap_start`、`swap_size`、`s_output_fname`（可选） | `argc < 6` 否则 43 条动作帮助 + -1；`argc > 6` 才设输出名 | 帮助 + -1；输出名缺省保持 `my_init` 的 `out_file`（`src/file/file.cpp:24`） |

其余动作（`read`/`create`/`add`/`remove` 组/`exist` 组/`size` 组/`merge` 组/`replace` 组/`insert` 组/`checksum` 组/`find` 组/`list` 组等）在本函数里**没有专属分支**，只落下 `f_name`：

- `replace`/`insert` 的“缺参”由被调函数自己检查并打印一行消息（`src/file/file.cpp:576-580`、`:588-592`），**不打印 43 条动作帮助**。
- `find`/`list` 完全没有检查；缺 `term` 时由 2.2 节的空指针路径“静默成功”。
- `merge` 也没有检查；至少要有“输入文件 + 输出文件”两个参数才有意义，少于两个时把唯一参数当输出文件（Linux 生成 `cat > out`，会等待 stdin，需实测确认是否会挂起；Windows 生成 `copy /B out`）。

## 6 `do_action`：21 个分支与恒定的 0

`Cfile::do_action(void* a)`（`src/file/file.cpp:639-667`）用 21 个 `if` 覆盖 43 个动作值（别名用 `||` 合并），每个分支只做一件事：把业务方法的返回值交给 `set_main_ret`（`src/object/object.h:290`），写进 `main_return_value`。函数末尾恒 `return 0`（`src/file/file.cpp:666`），参数 `a` 从未使用。

| 分支 | 动作值 | 调用的方法 | 返回值来源 |
| --- | --- | --- | --- |
| 1 | `read` | `cat()`（默认参数） | `cat` 的 0/-1 |
| 2 | `cat` | `cat(range_start, range_amount, display_type)` | 0/-1 |
| 3 | `cut` | `cut()` | 写入字节数 / 0 / -1 |
| 4 | `copy`、`cp` | `copy()` | 同 `cut` |
| 5 | `create`、`add` | `create()` | 0（打开失败也返回 0） |
| 6 | `remove`、`rm`、`_delete`、`del` | `rm()` | 0/-1 |
| 7 | `rename`、`rn`、`move`、`mv` | `rn()` | 0/-1 |
| 8 | `exist`、`ex` | `is_exist()` | 0（不存在）/1（存在）/-1 |
| 9 | `size`、`sz` | `(int)f_size()` | 文件字节数 / -1 |
| 10 | `merge`、`merge_op` | `merge(cmd.argc-1, &cmd.argv[1])` | `system()` 返回值 |
| 11 | `replace`、`rp` | `replace(cmd.argc-1, &cmd.argv[1])` | 0 / -1 / -2 |
| 12 | `compare`、`fc` | `compare()` | 0 相等 / 1 不等 / -1 错误 |
| 13 | `different`、`diff` | `different(diff_file)` | `Ctext_line::diff` 的 0/1/-1 |
| 14 | `insert`、`ins` | `insert(cmd.argc-1, &cmd.argv[1])` | 内层 `Cinsert::insert` 返回值 |
| 15 | `checksum`、`chksum` | `checksum()` | 校验和（`int`） |
| 16 | `crc` | `crc(crc_func)` | 0/-1 |
| 17 | `md5` | `md5()` | 0/-1 |
| 18 | `find`、`fd` | `find(cmd.argv[2], cmd.argv[3])` | 恒 0 |
| 19 | `fr`、`find_replace` | `find_relpace(argv[2], argv[3], argv[4], argv[5])` | 恒 0 |
| 20 | `list`、`dir`、`ll`、`ls` | `list(cmd.argv[2], cmd.argv[3])` | 恒 0 |
| 21 | `swap`、`sw` | `swap()` | 0/-1 |

## 7 43 条命令逐条参数表

说明：

- 语法以 `file` 为程序名，`<>` 必选、`[]` 可选；`argv[1]` 恒为动作词，`argv[2]` 恒为主语（文件或目录）。
- “必填”按“动作词之后的参数个数”计；全局只有“至少一个参数”的硬检查（`argc < 3`，`src/file/file.cpp:795`）。
- “退出码”列是 `main_return_value` 的值；POSIX 进程退出状态只保留低 8 位（-1→255、294→38），Windows 保留 32 位（见第 9 节）。
- 标 `†` 的行为在仓库根 2024-05-16 旧产物上抽到过一致返回路径；旧产物只含 1–35 号动作，`list`/`different`/`swap` 等 8 个动作无法用旧产物验证，标 `☆` 的为源码推导。

| 命令词 | 语法（argv 映射） | 必填 | 默认值 | 缺参/非法输入 | 示例 | 输出 | 退出码 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `read` | `read <file>` | 1 | — | 额外参数被忽略 | `file read a.txt` | stdout 全文（string 显示，遇 `\0` 截断） | `cat` 的 0/-1 † |
| `cat` | `cat <file> [start] [size] [type]` | 1 | start=0、size=-1（全部）、type=string | type 非三值则静默保持 string；start>size 时无输出退出 0 † | `file cat a.txt 0 16 hex` | stdout；hex/hex_offset 按 `src/output/display.cpp:115-116` 重复分块输出 | 0/-1 † |
| `cut` | `cut <file> [start] [size] [out]` | 1 | 0 / -1 / `cfile.out` | `start > size` 时打印消息并 **退出 0** †；输出打不开 → -1 | `file cut a.txt 1 2 part.bin` | 写 out 文件 + 非 silent 横幅 | 写入字节数（越界时 0）† |
| `copy` | `copy <file> [out]` | 1 | out=`cfile.out` | 同 `cut` | `file copy a.txt b.bin` | out 文件 + 横幅 | 写入字节数 † |
| `cp` | `cp <file> [out]` | 1 | out=`cfile.out` | 同 `copy` | `file cp a.txt b.bin` | 同上 | 写入字节数 |
| `create` | `create <file>` | 1 | — | 打开失败不检查、不打印 | `file create new.txt` | 无（创建/截断文件） | 0（打开失败也返回 0）† |
| `add` | `add <file>` | 1 | — | **不是追加**，与 `create` 同一分支 | `file add new.txt` | 无（创建/截断） | 0（打开失败也返回 0）† |
| `remove` | `remove <file>` | 1 | — | 失败打印文本 | `file remove a.txt` | 成功无输出 | 0/-1 |
| `rm` | `rm <file>` | 1 | — | 同 `remove` | `file rm a.txt` | 同上 | 0/-1 |
| `delete` | `delete <file>` | 1 | — | 同 `remove` | `file delete a.txt` | 同上 | 0/-1 |
| `del` | `del <file>` | 1 | — | 同 `remove` | `file del a.txt` | 同上 | 0/-1 |
| `rename` | `rename <old> [new]` | 1 | new=`cfile.out` | 缺 new 时改名为 `cfile.out` †；失败打印文本（无换行） | `file rename a.txt b.txt` | 成功无输出 | 0/-1 † |
| `rn` | `rn <old> [new]` | 1 | new=`cfile.out` | 同上 | `file rn a.txt b.txt` | 同上 | 0/-1 † |
| `move` | `move <old> [new]` | 1 | new=`cfile.out` | 同上 | `file move a.txt b.txt` | 同上 | 0/-1 |
| `mv` | `mv <old> [new]` | 1 | new=`cfile.out` | 同上 | `file mv a.txt b.txt` | 同上 | 0/-1 |
| `exist` | `exist <file>` | 1 | — | 空名返回 -1 | `file exist a.txt` | `is_exist=N`（silent 抑制） | 0 不存在 / 1 存在 / -1 † |
| `ex` | `ex <file>` | 1 | — | 同上 | `file ex a.txt` | 同上 | 同上 † |
| `size` | `size <file>` | 1 | — | 缺文件不打印 size 行 | `file size a.txt` | `<file> size=N`（silent 抑制） | 字节数 / -1 † |
| `sz` | `sz <file>` | 1 | — | 同上 | `file sz a.txt` | 同上 | 同上 |
| `merge` | `merge <file...> <out>` | 2（语义需要，代码不校验） | 输出=最后一个参数 | 只给 1 个参数时把该参数当输出：Linux 生成 `cat > out` 等 stdin、Windows 生成 `copy /B out`（需实测确认挂起行为） | `file merge a.txt b.txt out.bin` | out 文件 + 命令文本 + 系统命令自身输出 | `system()` 返回值 ☆ |
| `+` | `+ <file...> <out>` | 2（语义需要，代码不校验） | 同上 | 同上；命令词是符号 `+` | `file + a.txt b.txt out.bin` | 同上 | 同上 ☆ |
| `replace` | `replace <in> <out> <find> <replace> <S/F/L> [end_find] [1/0]` | 5 | 无 | 原 argc<7 → 一行消息 + -1（无帮助）；type 非 S/F/L → 一行消息 + -2 | `file replace in.txt out.txt foo bar S` | out 文件（无进度输出） | 0 / -1 / -2 ☆ |
| `rp` | `rp <in> <out> <find> <replace> <S/F/L> [end_find] [1/0]` | 5 | 无 | 同上 | `file rp in.txt out.txt foo bar S` | 同上 | 同上 ☆ |
| `compare` | `compare <f1> <f2>` | 2 | — | 原 argc≤3 → 43 条动作帮助 + -1 | `file compare a.txt b.txt` | `f_size` 行（silent 抑制）+ 结论行 | 0 相等 / 1 不等 / -1 错误 † |
| `fc` | `fc <f1> <f2>` | 2 | — | 同上 | `file fc a.txt b.txt` | 同上 | 同上 † |
| `insert` | `insert <in> <out> <data> <F/S> <offset/line/find> <L/O/B/A>` | 6 | 无 | 原 argc<8 → 一行消息 + -1；类型/标志组合不识别 → -1 无消息 | `file insert in.txt out.txt X S 0 L` | out 文件 | 0 / -1 ☆ |
| `ins` | `ins <in> <out> <data> <F/S> <offset/line/find> <L/O/B/A>` | 6 | 无 | 同上 | `file ins in.txt out.txt X S 0 L` | 同上 | 同上 ☆ |
| `checksum` | `checksum <file>` | 1 | — | 缺文件时 `f_read` 失败、无提示 | `file checksum a.txt` | `check_sum=0x%08X`（silent 抑制） | 校验和（int）† |
| `chksum` | `chksum <file>` | 1 | — | 同上 | `file chksum a.txt` | 同上 | 同上 † |
| `crc` | `crc <file> [func]` | 1 | func=`crc32` | `argv[3]` 不含子串 `crc` 时静默回落默认；含 `crc` 但未识别 → 一行消息 + -1 | `file crc a.txt crc16_modbus` | `check_crc=0x%08X`（silent 抑制） | 0/-1 |
| `md5` | `md5 <file> [before] [after]` | 1 | before/after 为空 | 缺文件：错误消息 + 32 个十六进制字符（摘要区未初始化，需实测确认当前值）+ -1 | `file md5 a.txt` | before 前缀 + 32 个十六进制字符 + after 后缀/换行 | 0/-1 † |
| `find` | `find <dir> <term>` | 1（名义 2） | 无 | **不校验**；缺 term 时 `argv[3]==nullptr`，打印 `dir=...(null)`，`Cpath::list` 返回 -1，最终退出 0 † | `file find . cpp` | `dir=...` 横幅 + 匹配路径（Linux `/`、Windows `\`） | 恒 0 † |
| `fd` | `fd <dir> <term>` | 1（名义 2） | 无 | 同上 | `file fd . cpp` | 同上 | 恒 0 |
| `find_relpace` | `find_relpace <dir> <term> <find> <target>` | 4 | 无 | 原 argc≤5 → 43 条动作帮助 + -1 | `file find_relpace . cpp foo bar` | 横幅 + 逐文件替换的副作用 | 恒 0 ☆ |
| `fr` | `fr <dir> <term> <find> <target>` | 4 | 无 | 同上 | `file fr . cpp foo bar` | 同上 | 恒 0 ☆ |
| `list` | `list <dir> <term>` | 1（名义 2） | 无 | 同 `find`，缺 term 静默成功 | `file list . cpp` | 横幅 + 路径列表 | 恒 0 ☆ |
| `ls` | `ls <dir> <term>` | 1（名义 2） | 无 | 同上 | `file ls . cpp` | 同上 | 恒 0 ☆ |
| `dir` | `dir <dir> <term>` | 1（名义 2） | 无 | 同上 | `file dir . cpp` | 同上 | 恒 0 ☆ |
| `ll` | `ll <dir> <term>` | 1（名义 2） | 无 | 同上 | `file ll . cpp` | 同上 | 恒 0 ☆ |
| `different` | `different <f1> <f2> [log]` | 2 | log=`diff.log` | 原 argc≤3 → 43 条动作帮助 + -1；两文件相等 → 不生成 log | `file different a.txt b.txt diff.log` | 结论行；不等时 `f1 vs f2` + 差异行，并写 log | 0 相等 / 1 不等 / -1 错误 ☆ |
| `diff` | `diff <f1> <f2> [log]` | 2 | log=`diff.log` | 同上 | `file diff a.txt b.txt diff.log` | 同上 | 同上 ☆ |
| `swap` | `swap <src> <target> <start> <size> [out]` | 4 | out=`out_file`（`src/file/file.cpp:24`） | 原 argc<6 → 43 条动作帮助 + -1 | `file swap a.txt b.txt 0 2 out.bin` | out 文件 | 0/-1 ☆ |
| `sw` | `sw <src> <target> <start> <size> [out]` | 4 | out=`out_file` | 同上 | `file sw a.txt b.txt 0 2 out.bin` | 同上 | 同上 ☆ |

## 8 8 个真实命令走完全流程

以下示例的 argv 布局、字段落点、分支与退出码均按当前源码推导；标“旧产物实测”的观察来自仓库根 2024-05-16 的 `file.exe`（不含 `list`/`different`/`swap` 等 8 个动作）。旧产物只用于核对“返回码通路”，不代表当前源码构建物的全部行为。

### 8.1 `file.exe exist a.txt`（文件存在，退出码 1）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=exist, [2]=a.txt, argc=3` | — |
| step1 | `3 < 3` 不成立，通过 | `src/file/file.cpp:795` |
| step2 | `cmd = {argc=3, argv}` | `:802-803` |
| step3 | `get_cmd` 未命中 → 保持 `silent=0` | `:806`、`src/object/object.cpp:1649-1657` |
| step4 | `get_action(...,"exist")` → `FileAtcion::exist`（16） | `:809`、`src/object/object.cpp:934-942` |
| step5 | 无专属分支，仅 `f_name="a.txt"` | `:674` |
| step6 | 分支 8 → `set_main_ret(is_exist())` | `:652` |
| 执行 | `is_exist()` → `is_exist("a.txt")`：`fstream` 打开成功 → 1；打印 `is_exist=1` | `src/file/file.cpp:44-61` |
| 退出 | `main` 返回 1 | `src/file/file.cpp:832` |

旧产物实测：stdout `is_exist=1`，`$LASTEXITCODE=1`。**注意：存在性为真却返回 1，在 POSIX 语义里等于失败**；`silent` 只抑制打印，不改变这个值。

### 8.2 `file.exe exist missing.txt silent`（silent 放尾部，退出码 0）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=exist, [2]=missing.txt, [3]=silent, argc=4` | — |
| step3 | `get_cmd` 从尾部扫到下标 3，返回 3 > 0 → `silent=1` | `:806`、`src/object/object.cpp:1651-1655` |
| step4/5 | `exist`，`f_name="missing.txt"` | `:674` |
| step6 | `is_exist()` → 0；`silent==1` 时不打印 | `src/file/file.cpp:53`、`:652` |
| 退出 | `main_return_value=0` → 退出码 0 | `:832` |

旧产物实测：无输出，`$LASTEXITCODE=0`。这与 8.1 恰好相反：文件不存在返回 0，存在返回 1。

### 8.3 `file.exe cut a.txt 0 2 silent`（silent 被当作输出文件名，退出码 2）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=cut, [2]=a.txt, [3]=0, [4]=2, [5]=silent, argc=6` | — |
| step3 | 下标 5 命中 → `silent=1`（仍然占着 argv[5]） | `:806` |
| step4 | `get_action(...,"cut")` → 3 | `:809` |
| step5 | `f_name="a.txt"`；`range_start=0`；`range_amount=2`；`s_output_fname="silent"`（因为 `argc>5`） | `:674`、`:686-693` |
| step6 | 分支 3 → `cut()`：`f_read` → 从偏移 0 写 2 字节到名为 `silent` 的文件 | `:643`、`:271-274`、`:245-269` |
| 执行 | 非 silent 横幅被抑制；`fwrite` 成功；返回 2 | `:247`、`:268` |
| 退出 | `main_return_value=2` → 退出码 2 | `:832` |

旧产物实测：无输出；当前目录出现名为 `silent` 的文件；`$LASTEXITCODE=2`。要真正“静默地写到默认文件”，应写成 `file.exe cut a.txt 0 2`（输出 `cfile.out`，退出码仍为 2）。

### 8.4 `file.exe read missing.txt`（读取失败，无提示，退出码 -1）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=read, [2]=missing.txt, argc=3` | — |
| step4 | `get_action(...,"read")` → 1 | `src/object/object.cpp:934-942` |
| step5 | `f_name="missing.txt"` | `src/file/file.cpp:674` |
| step6 | 分支 1 → `cat()`（`read` 复用 `cat` 的默认参数） | `src/file/file.cpp:641` |
| 执行 | `cat()` → `f_read()` → `ifstream` 打开失败 → -1；`cat` 直接返回 -1，无任何打印 | `src/file/file.cpp:235-243`、`:114-117` |
| 退出 | `main_return_value=-1`；`main` 返回 -1 | `src/file/file.cpp:832` |

旧产物实测：无输出，`$LASTEXITCODE=-1`（POSIX 下为 255）。用户无法区分“文件不存在”“权限不足”“短读”等问题，只能看到退出码。

### 8.5 `file.exe find .`（缺 term，打印 `(null)`，退出码 0）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=find, [2]=., argc=3`；`argv[3]` 是标准保证的空指针 | — |
| step4 | `get_action(...,"find")` → 32 | `src/object/object.cpp:934-942` |
| step5 | 无专属分支；`f_name="."`（随后被 `find` 忽略） | `src/file/file.cpp:674` |
| step6 | 分支 18 → `find(cmd.argv[2], cmd.argv[3])`，第二个实参即空指针 | `src/file/file.cpp:662` |
| 执行 | `printf("dir=%s\\%s\n", ".", nullptr)` → 输出 `dir=.\(null)`（UB，glibc/UCRT 实际如此）；`Cpath::list` 判空返回 -1 | `src/file/file.cpp:318`、`src/path/path.cpp:45`（Linux）/`:215`（Windows） |
| 收尾 | `p.display()` 对空列表返回 -1，但 `find` 忽略并返回 0 | `src/file/file.cpp:320-321`、`src/path/path.cpp:248-258` |
| 退出 | `main_return_value=0` → 退出码 0 | `src/file/file.cpp:832` |

旧产物实测：stdout `dir=.\(null)`，`$LASTEXITCODE=0`。这是最典型的“缺参静默失败”：看起来执行成功，实际没有做任何检索。

### 8.6 `file.exe 1 a.txt` 与 `file.exe 12abc a.txt b2.txt`（数字回退与 atoll 前缀）

| 命令 | 过程 | 结果 |
| --- | --- | --- |
| `file.exe 1 a.txt` | 名称查表未命中 → `atoll("1")=1` → `FileAtcion::read` → `cat()` | 输出文件内容；退出码 0（旧产物实测） |
| `file.exe 12abc a.txt b2.txt` | `atoll("12abc")=12` → `FileAtcion::rename` → `rn()`；`s_output_fname="b2.txt"` | `a.txt` 被改名为 `b2.txt`；退出码 0（旧产物实测） |
| `file.exe 999 a.txt` | `atoll=999`，非 0 → 通过步骤 4/5；`do_action` 无分支命中 | 无输出；`main_return_value` 保持 -1 → 退出码 -1（旧产物实测） |

结论：数字回退（`src/file/file.cpp:810`）会把任何以数字开头的词当成数字动作，`atoll` 不校验整串；未知数字不报错，静默地什么也不做。

### 8.7 `file.exe compare m1.txt m2.txt`（两个不存在的文件被判“相等”，退出码 0）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=compare, [2]=m1.txt, [3]=m2.txt, argc=4` | — |
| step5 | `argc > 3` 通过；`fname_left="m1.txt"`、`fname_right="m2.txt"` | `src/file/file.cpp:731-734` |
| step6 | 分支 12 → `compare()` | `src/file/file.cpp:656` |
| 执行 | 两侧 `f_size` 都返回 `(size_t)-1`（相等）→ 跳过字节比较？不：进入 `Cfile left(fname_left)`、`Cfile right(fname_right)`，两次读盘都失败，`size` 均为 0 → `left.size == right.size` 且循环零次 → 返回 0 | `src/file/file.cpp:435-454`、`:437-438`、`:442-445`、`:447-450` |
| 退出 | 打印 `file : m1.txt == m2.txt`；`main_return_value=0` → 退出码 0 | `src/file/file.cpp:461`、`:832` |

旧产物实测：stdout `file : m1.txt == m2.txt`，`$LASTEXITCODE=0`。同类：`file.exe compare a.txt c.txt`（内容不同）→ 打印 `!=`，退出码 1（旧产物实测）；`file.exe compare a.txt b.txt`（内容相同）→ `==`，退出码 0。比较类命令把“0/1”当结果值，退出码语义与常规 0=成功相反。

### 8.8 `file.exe swap a.txt b.txt 0`（缺必填参数，打印 43 条动作帮助，退出码 -1）

| 步骤 | 过程 | 证据 |
| --- | --- | --- |
| argv | `[0]=file.exe, [1]=swap, [2]=a.txt, [3]=b.txt, [4]=0, argc=5` | — |
| step1 | `5 < 3` 不成立，通过 | `src/file/file.cpp:795` |
| step4 | `get_action(...,"swap")` → 42 | `src/object/object.cpp:934-942` |
| step5 | `swap` 分支先判 `argc < 6` → 打印 43 条动作帮助并返回 -1；`deal_cmd` 直接返回 -1，不再调用步骤 6 | `src/file/file.cpp:774-778`、`:814` |
| 退出 | `main_return_value` 未被 `set_main_ret` 改动，保持构造初值 -1 → 退出码 -1 | `src/object/object.cpp:123`、`src/file/file.cpp:832` |

源码推导（旧产物无 `swap` 动作，未能实测）：stdout 为帮助输出（`[action]:` 表头 + 43 条动作行，共 44 行）；退出码 -1。补齐为 `file.exe swap a.txt b.txt 0 2` 才会进入 `swap()`（`src/file/file.cpp:597-631`），输出默认写到 `out_file`（`src/file/file.cpp:24`、`:784`）。

## 9 退出码语义与丢失

### 9.1 退出码的来源

```
Object::main_return_value = -1          // 构造时 src/object/object.cpp:123
  ↑ set_main_ret(int)                   // src/object/object.h:290
do_action 的 21 个分支                   // src/file/file.cpp:641-665
  ↑ 业务方法返回值（语义各异，见 9.2）
main 返回 main_return_value             // src/file/file.cpp:832
```

`deal_cmd` 的返回值（成功 0、失败 -1，`src/file/file.cpp:819`）**不参与**退出码；`main` 在 `src/file/file.cpp:831` 调用后直接丢弃。

### 9.2 各动作的返回值语义

| 动作组 | `main_return_value` 含义 | 类型 |
| --- | --- | --- |
| `read`、`cat`、`create`、`add`、`remove` 组、`rename` 组、`crc`、`md5`、`swap` | 状态码：0 成功 / -1 失败 | 状态 |
| `replace`、`insert` | 状态码：0 成功 / -1 / -2 | 状态 |
| `cut`、`copy`、`cp` | 写入字节数（`start > size` 时 0） | 结果值 |
| `size`、`sz` | 文件字节数；缺失时 -1 | 结果值 |
| `checksum`、`chksum` | 字节和无符号累加后转 `int` | 结果值 |
| `exist`、`ex` | 0 = 不存在，1 = 存在，-1 = 空名 | 布尔 |
| `compare`、`fc`、`different`、`diff` | 0 相等 / 1 不等 / -1 错误 | 三态结果 |
| `find`、`fd`、`list`、`dir`、`ll`、`ls`、`fr`、`find_relpace` | 恒 0 | 恒成功（假） |
| `merge`、`+` | `system()` 返回值（平台相关） | 外部命令状态 |

### 9.3 旧产物实测值（2024-05-16 的 `file.exe`，仅用于核对返回码通路）

| 命令 | stdout | 退出码 |
| --- | --- | ---: |
| `file.exe`（无参数） | 帮助：当前源码为 `[action]:` + 43 条动作行（共 44 行）；旧产物只有 35 条（少 8 个动作） | -1 |
| `file.exe nope a.txt` | 无 | -1 |
| `file.exe 999 a.txt` | 无 | -1 |
| `file.exe exist a.txt`（存在） | `is_exist=1` | 1 |
| `file.exe exist missing.txt` | `is_exist=0` | 0 |
| `file.exe exist a.txt silent` | 无 | 1 |
| `file.exe size a.txt`（3 字节） | `a.txt size=3` | 3 |
| `file.exe checksum a.txt`（内容 `abc`，和 294） | `check_sum=0x00000126` | 294 |
| `file.exe cp a.txt`（3 字节） | 无 | 3 |
| `file.exe rn a.txt`（缺 new） | 无 | 0（`a.txt` 被改为 `cfile.out`） |
| `file.exe compare a.txt c.txt`（不同） | `file : a.txt != c.txt` | 1 |
| `file.exe compare m1.txt m2.txt`（都不存在） | `file : m1.txt == m2.txt` | 0 |
| `file.exe md5 missing.txt` | 错误消息 + 32 个 0 | -1 |
| `file.exe find .` | `dir=.\(null)` | 0 |
| `file.exe cut a.txt 99 2 out.bin`（start 越界） | `Cfile::cut start out of file size` | 0 |

### 9.4 退出码丢失/混淆的 6 条链路

1. **`main` 不采用 `deal_cmd` 返回值**：`src/file/file.cpp:831-832`。即使未来 `deal_cmd` 改进返回码，只要不改这里就无效。
2. **`deal_cmd` 成功路径恒返回 0**：`src/file/file.cpp:819`；早期错误路径返回 -1，但不会调用 `set_main_ret`，所以错误退出码是“构造初值 -1”而非显式的错误码。
3. **`dispatch_cmd` 吞掉返回值**：命中后固定 `return 0`（`src/object/object.cpp:1448-1449`）；家族遍历分支无论子对象成败都 `return -1`（`:1452-1467`），上层无法区分“成功执行”和“无人认领”。
4. **结果值当状态码**：`size`/`cut`/`copy`/`checksum`/`exist`/`compare`/`different` 的返回值是业务结果，不是 0/非 0 的成功失败；`exist` 的“存在=1”在 shell 里等于失败，`cut` 的“写入 255 字节”在 POSIX 里等于退出码 255。
5. **失败分支无错误码**：`find`/`list`/`fr` 恒返回 0；`create` 打开失败返回 0；`compare` 两个缺失文件返回 0；“失败”被吞掉。
6. **平台截断**：POSIX 进程退出状态只保留 8 位（`-1 → 255`、`294 → 38`、`256 → 0`），Windows 保留 32 位（本机 PowerShell 的 `$LASTEXITCODE` 实测可见 -1 与 294；`cmd` 下 `%ERRORLEVEL%` 的显示形式需实测确认）。源码层无法用退出码区分成组结果，跨平台脚本更不可依赖。POSIX 侧的 255/38 为按 POSIX wait 状态规则推导，未在 Linux 构建物上实测。

## 10 错误信息文本清单

### 10.1 帮助与结果行

`action_help` 的输出格式固定为 `[action]:` + 每行 `<序号> <命令词> :<HELP 宏文本>`（`src/object/object.cpp:921-932`）；一次完整帮助是 1 行表头 + 43 条动作行 = 44 行，下文把这一输出简称为“43 条动作帮助”：

```
[action]:
1 read :read <FileName>
2 cat :cat  <FileName> [start] [size] [DisplayType={string,hex,hex_offset}]
...
43 sw :sw     <source_file> <target_file> <start_offset> <size> [out_file]
```

（示例文本取自 `src/file/file_action.i:6-67`，示意用，行尾空格从略；实际顺序按表序，`list` 组会呈现 36→38→39→37 的错位。）

### 10.2 file 包内的消息

| 文本 | 位置 | 触发 | 受 silent 抑制 |
| --- | --- | --- | --- |
| `is_exist=<0/1>` | `src/file/file.cpp:53` | `exist`/`ex` | 是 |
| `<file> size=<N>` | `src/file/file.cpp:103` | `size`/`sz` 且文件存在 | 是 |
| `error: only <N> could be read`（无换行） | `src/file/file.cpp:135` | `f_read` 短读 | 否 |
| `check_sum=0x%08X` | `src/file/file.cpp:163` | `checksum`/`chksum` | 是 |
| `check_crc=0x%08X` | `src/file/file.cpp:193` | `crc` | 是 |
| `cut file:<f> from=0x<start> size=0x<size> out=<out>` | `src/file/file.cpp:247` | `cut`/`copy`/`cp` | 是 |
| `Cfile::cut start out of file size` | `src/file/file.cpp:253` | `cut` 且 `start > size` | 否 |
| `Error:can not create the <out> file.` | `src/file/file.cpp:259` | `cut` 输出打不开 | 否 |
| `dir=<dir>\<term>`（分隔符硬编码为 `\`） | `src/file/file.cpp:318`、`:332` | `find`/`list`/`fr` 入口 | 否 |
| `Error deleting file :<file>` | `src/file/file.cpp:416` | `remove` 组失败 | 否 |
| `Error renaming file :<old> `（尾随空格、无换行） | `src/file/file.cpp:429` | `rename` 组失败 | 否 |
| `file : <a> == <b>` | `src/file/file.cpp:461`、`:507` | `compare`/`different` 相等 | 否 |
| `file : <a> != <b>` | `src/file/file.cpp:462`、`:508` | `compare`/`different` 不等 | 否 |
| `Error occur when compare file : <a> and <b>` | `src/file/file.cpp:463`、`:509` | 比较/差分返回 -1 | 否 |
| `<a> vs <b>` | `src/file/file.cpp:493` | `different` 进入差异路径 | 否 |
| `The number of input parameters is less than the 'replace' or 'rp' command requirement.` | `src/file/file.cpp:578` | `file replace` 原始 argc < 7 | 否 |
| `The number of input parameters is less than the 'insert' or 'ins' command requirement.` | `src/file/file.cpp:590` | `file insert` 原始 argc < 8 | 否 |
| `Error:can not create the <out> file.` | `src/file/file.cpp:610` | `swap` 输出打不开 | 否 |
| `[action]:` + 43 条动作行（共 44 行） | `src/object/object.cpp:921-932` | 步骤 1 失败；`compare`/`different`/`fr`/`swap` 缺参 | 否 |

### 10.3 直接依赖包的消息（经 file 命令可达）

| 文本 | 位置 | 触发 |
| --- | --- | --- |
| `Error:can not open the <f> file.` | `src/math/md5.cpp:196` | `md5` 文件打不开（随后仍打印 32 个十六进制字符的未初始化摘要） |
| `Ccrc::execute() not found func_name : <name>` | `src/math/crc.cpp:46` | `crc` 指定了含 `crc` 但未实现的算法名 |
| `The number of input parameters is less than the replace command requirement.` | `src/algorithm/replace.cpp:381` | 内层 `Creplace::replace` 参数不足（一般先被 `Cfile::replace` 的检查挡住） |
| `Can not find ReplaceType F or S of command line input.` | `src/algorithm/replace.cpp:391` | `replace`/`rp` 的 type 参数不以 S/F/L 开头 |
| `The number of input parameters is less than the insert command requirement.` | `src/algorithm/insert.cpp:266` | 内层 `Cinsert::insert` 参数不足（一般先被 `Cfile::insert` 的检查挡住） |
| `Error:can not create the <out> file.` | `src/text/text_line.cpp:124` | `different`/`diff` 的日志文件打不开 |
| `Directory path is too long.`（仅 Windows 分支） | `src/path/path.cpp:126` | `find`/`list` 目录路径超过 `MAX_PATH` |
| `Error:can not open the <f> file.` | `src/file/fileAllot.cpp:107` | **不可达**：`Cfile` 不调用 `CfileAllot` |

### 10.4 完全没有错误输出的失败路径（“静默失败”）

| 场景 | 行为 | 证据 |
| --- | --- | --- |
| `read`/`cat`/`cut`/`copy` 源文件打不开 | `f_read` 返回 -1，不打印；由调用方决定退出码 | `src/file/file.cpp:114-117`、`:235-243`、`:249` |
| `find`/`list` 目录不存在或 term 为空 | `Cpath::list` 返回 -1，`find`/`list` 忽略并返回 0 | `src/file/file.cpp:315-327`、`src/path/path.cpp:45`/`:215` |
| `create`/`add` 打开失败 | 不检查返回值，直接返回 0 | `src/file/file.cpp:393-406` |
| `fr` 的逐文件替换失败 | `p.execute(this)` 的返回值被忽略，函数返回 0 | `src/file/file.cpp:329-337` |
| `merge` 外部命令失败 | 失败信息由 `cat`/`copy` 自己输出，file 只把 `system()` 返回值写进退出码 | `src/file/file.cpp:538-570` |
| 未知动作词（`atoll` 为 0） | 直接返回 -1，无提示 | `src/file/file.cpp:810-811` |
| 未知数字动作（44 及以上） | `do_action` 无分支，退出码 -1，无提示 | `src/file/file.cpp:641-665` |
| `insert` 类型/标志组合不识别 | 返回 -1，无提示 | `src/algorithm/insert.cpp:313` |

## 11 Windows 与 Linux 差异

| 维度 | Linux | Windows | 证据 | 影响 |
| --- | --- | --- | --- | --- |
| 平台宏定义方式 | `-DLINUX_OS` | `/D WINDOWS_OS=1` | `src/file/Makefile:9`；`winIwant/file/file/file.vcxproj:108`、`:124` | `file.cpp` 用 `#if LINUX_OS`/`#if WINDOWS_OS`（`src/file/file.cpp:537`、`:555`），宏必须恰好定义其中一个且值为 1 |
| 测试 main 宏 | `-D$(main)_TEST=1`（需 `make main=FILE`） | `/D FILE_TEST=1` | `src/file/Makefile:9`；`winIwant/file/file/file.vcxproj:108`、`:124`；`src/file/file.cpp:822-826` | 不传宏则没有 `main`，无法生成可执行文件 |
| `merge` 实现 | `cat a b > out`（shell 重定向） | `copy /B a + b out` | `src/file/file.cpp:537-553`、`:555-570` | 文件名含空格、`;`、`&` 时的行为不同；注入面在 Linux 更明显 |
| `merge` 退出码 | `system()` 返回 shell 的等待状态（编码方式需实测确认） | `system()` 返回命令处理器退出码 | `src/file/file.cpp:549`、`:568` | 跨平台脚本不能用同一个数值判断成功 |
| `merge` 输出 | `cat` 无输出（仅命令文本被 file 打印） | `copy` 自身通常会打印 `1 file(s) copied` 之类（随系统语言/版本变化，需实测确认） | `src/file/file.cpp:548`、`:567` | 管道场景 Windows 多出系统输出 |
| 路径分隔符 | `Cpath` 内部用 `/` | 内部用 `\` | `src/path/path.cpp:36`、`:66`（Linux）；`:103`、`:136`（Windows） | 输出的路径形态不同 |
| `find` 横幅 | 仍硬编码 `\`：`dir=<dir>\<term>` | 同样硬编码 `\` | `src/file/file.cpp:318`、`:332` | Linux 输出的分隔符与后续路径（`/`）不一致 |
| 字符类型 | `DIR_T = char` | `TCHAR`，项目 `CharacterSet=Unicode`（`winIwant/file/file/file.vcxproj:34`、`:41`、`:47`、`:54`，是否会注入 `UNICODE` 需实测确认） | `src/os/os.h:10-14`、`:25-29` | Windows 下 `find` 走 `path.h:22` 的 `char*` 兼容重载（`src/path/path.cpp:213-221`），再由 `list(string*)` 按字节“加宽”为宽字符（`src/path/path.cpp:183-196`、`src/object/object.cpp:1607-1611`），非 ASCII 路径可能失真 |
| `fr` 替换接口 | `Creplace::replace(char*, char*, char*, char*)` | `Creplace::replace(wchar_t*, wchar_t*, char*, char*)` | `src/file/file.cpp:375-381` | 同一动作两平台走不同重载；宽字符版本把路径当 `wchar_t*` 使用 |
| 文件打开模式 | `f_read` 用 `binary`，`f_write` 用 `"wb"` | 同 | `src/file/file.cpp:116`、`:517` | file 自身二进制安全；`merge` 走外部命令时由 `cat`/`copy /B` 决定 |
| 退出码宽度 | 8 位（wait status） | 32 位 | 见 9.4 第 6 条 | 同一结果值在两平台得到的退出码不同 |
| 大文件尺寸 | `CfileAllot::fsize` 用 `ftell`（`long`，32 位平台 2 GB 上限，源码注释已承认） | `long` 为 32 位，同样受限 | `src/file/fileAllot.cpp:115-119` | 只影响未接线的 worker；`Cfile::f_size` 用 `std::ifstream` + `size_t`（`src/file/file.cpp:96-105`） |
| 命令行编码 | 字节串（通常 UTF-8） | `main(char**)`，ANSI 代码页 | `src/file/file.cpp:828`（两平台均为窄 `main`） | 非 ASCII 文件名在两平台的可移植性不同，需实测确认 |

## 12 本章结论

- 完整链路固定为：`main`（`src/file/file.cpp:828`）→ `deal_cmd`（`:790`）→ `get_cmd` 取 `silent`（`:806`）→ `get_action` 名称查表与 `atoll` 数字回退（`:809-811`）→ `set_action_parameter`（`:814`、定义 `:671-788`）→ `do_action` 的 21 个分支（`:639-667`）→ `set_main_ret`（`src/object/object.h:290`）→ `main` 返回 `main_return_value`（`:832`）。
- 六步中真正影响用户可见行为的是 3 个失败点：`argc < 3` 打帮助、`get_action` 未命中且 `atoll` 为 0 静默返回 -1、`set_action_parameter` 失败时按动作分支给出不同反馈（帮助 / 一行消息 / 静默通过）。
- `silent` 是从尾向头的精确词扫描（`src/object/object.cpp:1649-1657`），位置无关，但**不删除自身**：放在参数中间会被当成参数值，典型后果是 `cut`/`cp` 的输出文件被命名为 `silent`、`compare` 的右文件变成 `silent`、`fr` 的替换目标变成 `silent`。
- `silent` 只抑制 5 个打印点（`src/file/file.cpp:53`、`:103`、`:163`、`:193`、`:247`）；文件内容、摘要、比较结论、查找横幅、错误信息都不受抑制。
- `argv[argc] == nullptr` 是 file 处理缺参的关键依赖：`find`/`list` 不校验 `argv[3]`，靠“读到空指针 → `Cpath::list` 判空返回 -1”避免崩溃，但会打印 `(null)` 并以退出码 0 结束，属于缺参静默失败。
- `dispatch_cmd` 命中后把 argv 前移一位（`src/object/object.cpp:1448`），使 file 内部始终以 `argv[1]` 为动作词；代价是 `dispatch_cmd` 固定 `return 0` 丢掉执行结果，家族遍历分支固定 `return -1`。
- 名称查表按表序 `strcmp`（`src/object/object.cpp:934-942`），`FILE_ACTION_COUNT=44` 因锚点实际只比 43 条；未命中后用 `atoll(argv[1])` 回退到 1…43 的序号值，`atoll` 只认前缀数字，`999`/负数会在 `do_action` 静默无操作并以 -1 退出。
- 43 条命令的参数语义集中在 8 个 `set_action_parameter` 分支组；`find`/`list` 完全没有校验，`replace`/`insert` 只有一行消息、没有帮助，`compare`/`different`/`fr`/`swap` 会打印 43 条动作帮助。
- `do_action` 恒返回 0，业务返回值进 `main_return_value`；`main` 不看 `deal_cmd` 的返回值。退出码因此混合了状态码（0/-1）、结果值（字节数、校验和）、布尔值（exist 的 0/1）与三态结果（compare/different 的 0/1/-1）。
- 旧产物实测的退出码样例：无参数 -1、未知动作 -1、`exist` 存在 1 / 不存在 0、`size` 3、`checksum("abc")` 294、`cp` 3、`compare` 相等 0 / 不等 1、`compare` 两个缺失文件 0、`find` 缺 term 0、`cut` 越界 0；这些数值在 POSIX 上还会被截断为低 8 位（-1→255、294→38）。
- 错误文本集中在 file 包的 `printf`/`cout` 与 `Cmd5`/`Ccrc`/`Creplace`/`Cinsert`/`Ctext_line`/`Cpath` 的少量消息；大量失败路径完全不打印（`f_read` 打开失败、`Cpath::list` 失败、`create` 打开失败、`fr` 逐文件失败、未知数字动作），只能靠退出码推断。
- Windows/Linux 差异的核心是：平台宏必须二选一、`merge` 两套实现与两套退出码、路径分隔符与 `find` 横幅不一致、`CharacterSet=Unicode` 下的窄/宽字符转换、以及退出码宽度；其余命令行为在源码层是同一份实现。
