# file-class 优化 P3：可靠性与系统安全（O-121…O-180）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/opt-03-reliability-safety.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

本区 60 条，覆盖写路径的原子性与崩溃一致性、校验语义与选型、锁与并发、TOCTOU/符号链接、临时文件、创建权限、`system()` 注入、`-1` 哨兵与整数溢出、`errno` 分类、异常安全与资源泄漏、安全擦除、备份回滚。行号基于当前工作树；`src/file/` 未做任何改动。口径：`argv[1]` 为动作词，返回码按仓库约定 `<0` 失败 / `==0` 成功 / `>0` 结果值（file 包内多处违反，见各条现状）。平台差异统一在"建议/方案"中标注 `POSIX` 与 `Windows`。

P0 共 8 条：O-121 `f_write` 原子替换协议缺失、O-124 `cut` 输出截断窗口、O-132 `merge` 重定向先截断、O-141 `checksum` 宽度溢出、O-147 `md5` 算法选型、O-152 `ap_fs` 共享流状态、O-162 `create` 跟随符号链接、O-171 `merge` 命令注入。P1 共 22 条，P2 共 30 条。

跨区边界：I/O 缓冲/短读/二进制安全归 P1；目录枚举/路径规范化归 P2；diff/匹配算法与哈希吞吐归 P4；CLI 参数设计、退出码与类结构归 P5。本区只讨论"何时持久、失败后状态如何、可信边界在哪"。

### O-121 f_write：覆盖写缺原子替换协议
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`
- 层次: 可靠性 / 原子写与持久化
- 现状: 对目标路径直接 `fopen(f_name,"wb")`（517）后 `fwrite`（521）、`fclose`（522），没有同目录临时文件、没有 `fsync`、没有 `rename`；`"wb"` 在写入前已清空原文件，断电或短写只会留下截断文件。
- 建议: 新增 `write_atomic(path,data,size,mode)` 统一入口，按"同目录 mkstemp → write_all → fsync → rename → fsync(dir)"执行，`f_write` 三个重载与 `cut/swap` 全改走它。
- 方案:
```cpp
int Cfile::write_atomic(const std::string& path, const void* data, size_t n, mode_t mode);
// 1. tmp = dirname(path) + "/.cfw-XXXXXX"；mkstemp(tmp)（同目录，rename 不跨设备）
// 2. fchmod(fd, mode & 07777)
// 3. write_all(fd, data, n)；fsync(fd)；close(fd)
// 4. rename(tmp, path)（POSIX 原子替换；Windows 见 O-123/O-170）
// 5. dfd = open(dirname(path), O_RDONLY|O_DIRECTORY)；fsync(dfd)；close(dfd)
// 任一失败：unlink(tmp)，返回 -errno，目标保持旧内容
```
- 收益: 崩溃后目标只可能是旧版或完整新版，无 0 字节/半截文件；可测：写 1000 次并随机 kill，文件长度与校验和不变量成立。
- 风险: 高 · 优先级 P0
- 参考: [S10] fsync/rename 顺序；[S32] 原子改名实践；[S02] rename(2) 原子性

### O-122 f_write：覆盖前备份与失败回滚
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`（写前备份）
- 层次: 可靠性 / 备份与回滚
- 现状: 覆盖前不保留旧版本；`Creplace::replace` 与 `Cinsert::insert` 的输出都经 `f_write`，一旦写失败或进程中断，旧输出已不可恢复；调用方又普遍忽略 `f_write` 返回值（replace.cpp:343、insert.cpp:189）。
- 建议: `write_atomic` 增加备份参数：rename 前用 `link(path,path+".bak")` 保留旧 inode（O(1)、不复制数据），成功提交后按策略保留或删除。
- 方案:
```
int write_atomic(path, data, n, mode, BackupPolicy bp);
// keep_one: 先 unlink(path+".bak") 再 link(path, path+".bak")（同目录同文件系统）
// rename(tmp,path) 成功 → .bak 保留为上一版
// rename 失败 → unlink(tmp)，path 与 .bak 都未被破坏
// Windows 无硬链接权限时退化为 CopyFileW，备份成本 O(size) 需在接口注释说明
```
- 收益: 误覆盖可一次元数据操作恢复；备份不复制数据（硬链接）；可测：覆盖后 `.bak` 内容等于旧版校验和。
- 风险: 低 · 优先级 P2
- 参考: [S32] 备份与原子改名；[S33] 回滚日志；[S03] 硬链接语义

### O-123 f_write：目录 fsync 与平台持久化差异
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`（建议新增的 `write_atomic`）
- 层次: 可靠性 / 持久化协议
- 现状: 全部写路径无 `fsync`/`FlushFileBuffers`；`fclose` 只把数据交给内核页缓存，断电可能丢数据；即使将来加了 temp+rename，rename 后的目录项也可能未落盘，重启后目录指回旧文件。
- 建议: 内容用 `fsync`（或 `fdatasync`）持久化，rename 后再 fsync 父目录；Windows 用 `FlushFileBuffers` 与 `MoveFileExW(REPLACE_EXISTING|WRITE_THROUGH)`。
- 方案:
```cpp
static int fsync_dir(const char* p) {                 // POSIX
  int dfd = open(dirname_of(p).c_str(), O_RDONLY | O_DIRECTORY);
  if (dfd < 0) return -errno;
  int r = fsync(dfd); close(dfd); return r;           // 目录 fsync 不可省
}
// Windows: h=CreateFileW(dir, GENERIC_READ, FILE_SHARE_*, 0, OPEN_EXISTING,
//          FILE_FLAG_BACKUP_SEMANTICS, 0); FlushFileBuffers(h)
//        或依赖 MoveFileExW 的 MOVEFILE_WRITE_THROUGH（需实测确认目录项语义）
```
- 收益: 掉电后"内容+目录项"同时可见；每条写路径最多增加 1 次目录 fsync，可批处理摊薄。
- 风险: 中 · 优先级 P2
- 参考: [S10] 崩溃一致性协议；[S02] fsync(2)；[S03] FlushFileBuffers/MoveFileEx

### O-124 cut：输出文件截断窗口
- 目标: `Cfile::cut` — `src/file/file.cpp:245`
- 层次: 可靠性 / 事务语义
- 现状: `f_read` 返回值被丢弃（249），随后 `fopen(out_file,"wb")`（258）立即截断输出；输入读失败、`fwrite` 短写（265）都不检查，异常后输出为 0 字节或半截。
- 建议: 改为"先读成功 → 计算切片 → `write_atomic` 替换"；读失败在碰输出之前返回负错误码；`fwrite` 换成检查返回值的 `write_all`。
- 方案:
```
1. if (0 != f_read(f_name)) return -errno;          // 先读，绝不先截断输出
2. 归一化 start/size 并 clamp 到 [0, size]
3. if (n == 0) return 0;                            // 不产生空文件副作用
4. return write_atomic(out_file, addr + start, n, 0666, BackupPolicy::none);
```
- 收益: 任何失败路径都不破坏已有输出；可测：只读输入/满盘注入后输出仍为旧内容。
- 风险: 高 · 优先级 P0
- 参考: [S10]；[S32]；[S34] 部分写的真实损坏案例

### O-125 swap：输出文件非原子写
- 目标: `Cfile::swap` — `src/file/file.cpp:597`
- 层次: 可靠性 / 事务语义
- 现状: 先 `fopen(out_file,"wb")`（609），再三次 `fwrite`（615/619/625）拼前缀、源文件、后缀，三次返回值全部丢弃；中途崩溃或磁盘满会留下"新前缀 + 旧后缀"的混合文件，最后仍 `return 0`（629）。
- 建议: `src/target` 此时都已在内存，先在内存拼出完整结果，再一次 `write_atomic` 落盘；长度计算与写入分离。
- 方案:
```
size_t n = start + (size < 0 ? src.size : (size_t)size) + tail;
std::unique_ptr<char[]> buf(new char[n]);
memcpy/copy: target[0,start) + src[0,src_n) + target[start+src_n, target.size)
return write_atomic(out_file, buf.get(), n, 0666);
```
- 收益: 输出"要么完整要么不变"；崩溃注入可判定；写入次数 3→1，无 `"wb"` 截断窗口。
- 风险: 高 · 优先级 P1
- 参考: [S10]；[S33]；[S34]

### O-126 create：原地 trunc 改为原子创建
- 目标: `Cfile::create` — `src/file/file.cpp:393`
- 层次: 可靠性 / 创建语义
- 现状: `fstream::in|out|trunc`（398、404）对已存在文件先截断再由 `return 0`（399/405）宣布成功；open 失败同样返回 0；没有"仅创建、已存在则失败"的排他语义，无法区分新建与覆盖。
- 建议: 用 `open(O_WRONLY|O_CREAT|O_EXCL, mode)`（Windows `CREATE_NEW`）实现排他创建；覆盖另立显式路径，由调用方决定。
- 方案:
```
int Cfile::create_exclusive(const char* path, mode_t mode) {
  int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, mode);
  if (fd < 0) return -errno;          // EEXIST 可预测、可分类
  close(fd);
  return 0;
}
// create() 保留覆盖语义时拆成 create/overwrite 两条路径并在帮助文本中写明
```
- 收益: 竞态下不会清空他人文件；`EEXIST` 可编程处理；失败不再假成功。
- 风险: 中 · 优先级 P1
- 参考: [S01] open(2) O_EXCL；[S39] CWE-377；[S03] CREATE_NEW

### O-127 rn：改名持久化与覆盖语义
- 目标: `Cfile::rn` — `src/file/file.cpp:422`
- 层次: 可靠性 / 持久化与平台语义
- 现状: `rename` 成功后（427）未 fsync 父目录，掉电后目录项可能回退到旧名；Windows 下 `rename` 不覆盖已存在目标、也不允许改名被打开的文件，失败只 `printf`（429）返回 -1，与 POSIX 覆盖语义不一致。
- 建议: 封装 `move_file(old,new)`：POSIX `rename` + 父目录 fsync；Windows `MoveFileExW(REPLACE_EXISTING|WRITE_THROUGH)`，需要保留 ACL/时间戳时用 `ReplaceFileW`。
- 方案:
```
POSIX:   rename(old,new); fsync_dir(dirname(new)); fsync_dir(dirname(old));
Windows: MoveFileExW(old, new, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
         失败按 ERROR_SHARING_VIOLATION / ERROR_ACCESS_DENIED 分类返回
```
- 收益: 改名在掉电后可持久；两平台覆盖语义一致；错误可分类。
- 风险: 中 · 优先级 P2
- 参考: [S01] rename(2)；[S03] MoveFileEx/ReplaceFileW；[S10]

### O-128 f_append：追加写持久化缺失
- 目标: `Cfile::f_append` — `src/file/file.cpp:63`
- 层次: 可靠性 / 持久化
- 现状: `in|out|app` 打开（69）→ `<<`（72）→ `close`（73）→ `return 0`（74），从不 `fsync`；`<<` 与 close 失败都不检查；返回 0 时调用方会认为记录已落盘，断电后尾部记录丢失而日志无缺口标记。
- 建议: 追加语义单独实现：POSIX `open(O_WRONLY|O_APPEND|O_CREAT,0666)` + 单次 `write_all` + `fdatasync`；以 fdatasync 返回作为提交点。
- 方案:
```
int append_durable(const char* p, const void* d, size_t n) {
  int fd = open(p, O_WRONLY | O_APPEND | O_CREAT, 0666);
  if (fd < 0) return -errno;
  int r = write_all(fd, d, n);
  if (r == 0) r = fdatasync(fd);        // 提交点
  close(fd); return r;
}
```
- 收益: 返回 0 即"已持久"；崩溃后不会出现"日志缺尾却报成功"；追加不引入随机写。
- 风险: 中 · 优先级 P2
- 参考: [S02] fdatasync(2)/O_APPEND；[S11] 同步语义权衡；[S17] 追加日志

### O-129 Creplace::replace：输出写入的崩溃窗口
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:324`
- 层次: 可靠性 / 事务语义
- 现状: 先 `f.f_read(inputfile)`（329，返回值未检查），再 `f.f_write(outputfile,...)`（343）直接覆盖；写半程崩溃留下半截输出，`f_write` 的返回值被丢弃，函数最后仍 `return 0`（344）。
- 建议: 读失败先返回；输出改走 `write_atomic`；用写入长度判断成功，失败返回负错误码而非 0。
- 方案:
```
if (f.f_read(inputfile) != 0) return -1;          // 329 行补检查
if (r.replace(...) != 0) return -1;
int rc = f.write_atomic(outputfile, r.result, (size_t)r.result_size, 0666);
return rc;                                        // 0 或 -errno
```
- 收益: replace 输出原子可见；输入不可读时不再清空旧输出；失败可上报。
- 风险: 高 · 优先级 P1
- 参考: [S10]；[S33]；[S38] ERR 系列

### O-130 Cinsert::insert：输出写失败被忽略
- 目标: `Cinsert::insert` — `src/algorithm/insert.cpp:160`
- 层次: 可靠性 / 事务语义
- 现状: 三个文件级 `insert` 重载都调用 `foutput.f_write(...)`（189/221/256）但不检查返回值，随后 `insert_parameter.clear()`（191 等）释放结果；满盘或权限不足被吞掉，函数返回 0。
- 建议: 写改 `write_atomic` 并保留返回值；`clear()` 用 RAII/scope guard 保证任何路径释放；失败返回负错误码。
- 方案:
```
int rc = foutput.write_atomic(output_file, result_start, size, 0666);
this->insert_parameter.clear();       // 或 ScopeGuard 保证异常路径释放
return rc;                            // 0 / -errno
```
- 收益: 满盘/权限错误不再假成功；输出文件无半截；内存与结果生命周期一致。
- 风险: 高 · 优先级 P1
- 参考: [S37] RAII；[S38] MEM51-CPP；[S34]

### O-131 Ctext_line::diff：diff.log 截断写入
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`
- 层次: 可靠性 / 日志写入
- 现状: `fopen(out_file,"wb+")`（123）先截断旧 diff 日志；循环内 `fwrite`（142）不查返回值、`fclose`（148）不查，失败仍返回 0/1；两个 `different` 并发时互相覆盖同一 `"diff.log"`。
- 建议: 先在内存累积差异行，结束后 `write_atomic` 替换；若必须流式，则写临时文件并逐步检查写入长度，最后 rename。
- 方案:
```
std::string out;                                  // 累积
... out.append(it->start, it->size);
int rc = write_atomic(out_file, out.data(), out.size(), 0644);
// 需流式时：tmp 文件 + 每步检查 fwrite == size，提交时 rename(tmp, out_file)
```
- 收益: diff.log 不会出现半截；旧日志在失败时保留；并发不同目标不再互毁（同一目标由锁串行化，见 O-155）。
- 风险: 中 · 优先级 P2
- 参考: [S10]；[S33]；[S37]

### O-132 merge：shell 重定向先截断输出
- 目标: `Cfile::merge` — `src/file/file.cpp:538`（Linux）/ `556`（Windows）
- 层次: 可靠性 / 事务语义
- 现状: Linux 拼出 `cat a b > out`（541-547）交给 `system`（549），shell 先截断 `out` 再读输入；`merge a a`、`merge a out` 时输入在被读前已清空，数据不可恢复；Windows `copy /B` 同理。
- 建议: 去掉 shell 重定向：进程内逐个读输入、写入同目录临时文件、最后 rename 替换 out；或在打开 out 之前检查 out 与任一输入的 `(dev,ino)` 相同并拒绝。
- 方案:
```
1. inputs = argv[1..n-2]，out = argv[n-1]（与 do_action:654 传参一致）
2. 对每个 input 与 out 取 stat/lstat；若 (dev,ino) 相同 → return -EEXIST，绝不先截断
3. 顺序读 inputs 写入同目录 tmp（O_EXCL），累计长度与字节数
4. fsync(tmp) → rename(tmp,out) → fsync(dirname(out))
```
- 收益: 消除"合并到自身"的不可恢复丢失；可测：`merge a a` 后 a 的校验和不变。
- 风险: 高 · 优先级 P0
- 参考: [S01] rename(2)；[S39] CWE-362；[S33]

### O-133 merge：多输入拼接缺事务
- 目标: `Cfile::merge` — `src/file/file.cpp:538`
- 层次: 可靠性 / 事务语义
- 现状: `cat a b > out` 中途失败（某输入不可读/磁盘满）时 out 已部分写入且无补偿；`system()` 返回原始 wait 状态，`do_action`（654）直接 `set_main_ret`，无法区分"输入缺失"与"部分成功"。
- 建议: 进程内实现并复用 `write_atomic`；任一输入打开失败时在碰 out 之前返回；成功后返回 0 或负 errno，不透传 shell 状态。
- 方案:
```
int merge_files(const std::vector<const char*>& in, const char* out);
// 1) 先 open 全部输入（失败立即返回 -ENOENT，out 不动）
// 2) 逐块 read→write 到同目录 tmp
// 3) fsync(tmp) + rename(tmp,out) + fsync(dir)
// 4) 返回 0 / -errno；调用方不再解释 system() 状态
```
- 收益: 合并原子化；错误可分类；Windows/POSIX 共用同一实现。
- 风险: 高 · 优先级 P1
- 参考: [S10]；[S33]；[S37]

### O-134 swap：start/size 边界未校验
- 目标: `Cfile::swap` — `src/file/file.cpp:597`
- 层次: 可靠性 / 参数边界
- 现状: 只检查 `start > target.size`（605）；`size > src.size` 时从 `src.addr` 越界读（619）；`size==-1` 时写长改成 `src.size`，但 622 行仍用 `start-1` 判尾部，1 字节错位。
- 建议: 入口一次性归一化：`size<0 → src.size`、`size>src.size → -EINVAL`、`start+size>target.size → -EINVAL`，后续只用一个已校验的 `n`。
- 方案:
```
long n = (size < 0) ? (long)src.size : size;
if (n < 0 || (size_t)n > src.size) return -EINVAL;
if (start < 0 || (size_t)start > target.size) return -EINVAL;
if ((size_t)n > target.size - (size_t)start) return -EINVAL;
if ((size_t)start + (size_t)n < target.size) tail = target.size - start - n;
```
- 收益: 越界读写消除；`-1` 语义单点定义；可对 size=-1/0/>src.size 三组写断言测试。
- 风险: 中 · 优先级 P1
- 参考: [S38] ARR30-C/INT30-C；[S01]

### O-135 cut：输入读失败仍截断输出
- 目标: `Cfile::cut` — `src/file/file.cpp:245`
- 层次: 可靠性 / 错误传播
- 现状: `f_read(f_name)`（249）返回值未检查，随后仍 `fopen(out_file,"wb")`（258）；输入不存在时用空 `addr` 计算 `addr+start`（265），可能段错误；`start>size` 时 `return 0`（254）把错误当成功。
- 建议: 读失败立即返回负 errno；`start` 越界返回负值而不是 0；在读取成功前不打开输出。
- 方案:
```
if (0 != this->f_read(f_name)) return -ENOENT;
if (start < 0 || (size_t)start > this->size) return -ERANGE;
// 之后再计算切片并 write_atomic
```
- 收益: 失败无副作用；空切片与错误可区分；崩溃/异常路径可判定。
- 风险: 中 · 优先级 P2
- 参考: [S38] ERR 系列；[S37]

### O-136 f_append：追加日志缺记录边界与崩溃截尾恢复
- 目标: `Cfile::f_append` — `src/file/file.cpp:63`
- 层次: 可靠性 / 崩溃恢复
- 现状: `f_append` 只把字符串原样写出（72），不写长度/校验/序号；断电后日志尾部可能是半条记录，重启时无法判断"最后一条是否完整"，也无法裁剪到一致前缀（对比 WAL 的帧头+校验）。
- 建议: 每条记录加帧头 `{magic,len,crc32,seq}`；恢复时逐帧校验，遇损坏从该偏移 truncate；写入侧"整帧单次 write + fdatasync"（配合 O-128/O-156）。
- 方案:
```
帧: [u32 magic][u32 len][u32 crc32(payload)][u64 seq][payload]
append_frame(fd, payload): 构造帧 → write_all(整帧) → fdatasync
recover(path): 顺序读帧；len 越界/CRC 错 → ftruncate(fd, last_good_offset)
```
- 收益: 崩溃后日志可恢复到最后一条完整记录；损坏可定位；与 O-128 持久化、O-156 原子追加组成完整日志协议。
- 风险: 中 · 优先级 P2
- 参考: [S33] WAL 帧格式与恢复；[S08] 日志文件系统；[S17] 追加日志
### O-137 write_atomic：崩溃遗留临时文件清理
- 目标: `Cfile::write_atomic`（建议新增）— `src/file/file.cpp:513` 调用点
- 层次: 可靠性 / 临时文件生命周期
- 现状: 引入临时文件后，进程被 SIGKILL、断电或 `abort` 会遗留 `*.tmp.XXXXXX`；当前 `f_write` 没有任何临时/清理机制，目录中会积累不可辨识的残留，长期运行的服务磁盘最终被占满。
- 建议: 临时名带固定前缀 + 目标 basename；失败路径 `unlink`；提供启动/按需清理，仅删除 mtime 超过阈值且前缀匹配的文件，避免误删并发进程的活临时文件。
- 方案:
```
前缀: ".cfw-" + basename(dst)
write_atomic 失败 → unlink(tmp)（finally/ScopeGuard）
Cfile::cleanup_stale_tmp(dir, age=24h):
  遍历目录，仅删除 basename 前缀 ".cfw-" 且 mtime < now-age 的项
  Windows: FindFirstFileW + FILETIME 比较，同样的前缀/年龄条件
```
- 收益: 崩溃后不无限积累临时文件；不误删活文件；目录可审计。
- 风险: 低 · 优先级 P2
- 参考: [S39] CWE-377；[S37]；[S34]

### O-138 rn：覆盖目标无备份
- 目标: `Cfile::rn` — `src/file/file.cpp:422`
- 层次: 可靠性 / 备份与回滚
- 现状: 默认 `newname = s_output_fname`（425），即 `"out_file"`（file.cpp:24）；`rename`（427）静默覆盖已存在目标，无提示、无备份；Windows 上同一调用却因不覆盖而失败，跨平台行为不可预期。
- 建议: 覆盖前按策略保留目标（`.bak`），跨平台统一"覆盖"语义（POSIX rename / Windows MoveFileEx(REPLACE_EXISTING)），并提供不覆盖模式。
- 方案:
```
if (!no_clobber) backup_if_exists(newname);   // link/copy → newname+".bak"
int r = move_file(oldname, newname);          // 平台封装（见 O-127）
if (r != 0) return r;                         // 目标未被替换，备份留着即可
```
- 收益: 误命名覆盖可恢复；两平台行为一致；可测：目标存在时 rn 后新名内容正确且 `.bak` 为旧内容。
- 风险: 中 · 优先级 P2
- 参考: [S32]；[S03] MoveFileEx；[S01] rename(2)

### O-139 cut/copy：默认输出名静默覆盖
- 目标: `Cfile::cut` — `src/file/file.cpp:245`；`Cfile::copy` — `281`
- 层次: 可靠性 / 覆盖决策
- 现状: 未指定输出时用 `s_output_fname`（初值 `"out_file"`，24）；而 `set_action_parameter` 的默认是 `CFILE_FILE_OUT="cfile.out"`（file.h:8、693、723），两来源不一致且都静默覆盖。
- 建议: 默认名收敛为单一常量；写前 `stat` 目标，存在则返回 `-EEXIST` 或要求显式覆盖标志，不静默写。
- 方案:
```
const char* kDefaultOut = CFILE_FILE_OUT;      // 单一来源，删除 my_init 里的 "out_file"
if (out_file == nullptr) out_file = kDefaultOut;
if (!overwrite && path_exists(out_file)) return -EEXIST;
// 覆盖走 write_atomic（O-121），仍保持原子性
```
- 收益: 消除"隐式覆盖 out_file"事故；默认名唯一；覆盖决策显式可审计。
- 风险: 高 · 优先级 P1
- 参考: [S38]；[S39] CWE-367；[S37]

### O-140 Creplace::replace：输入与输出同路径的自毁
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:324`
- 层次: 可靠性 / 事务语义
- 现状: 输出名取自 `argv[2]`，可与输入 `argv[1]` 相同；先 `f_read`（329）再 `f_write`（343），同路径写中途崩溃则源文件与结果一起丢失；`find_replace` 逐文件原地写（file.cpp:370-381），中断留下半改文件。
- 建议: 同路径时改写同目录临时文件再 rename 原子替换；不同路径走 `write_atomic`；`find_replace` 每个文件都按同一协议处理。
- 方案:
```
if (same_path(inputfile, outputfile)) {
  tmp = outputfile + ".cfw-tmp";           // 同目录
  write(tmp, result); fsync(tmp); rename(tmp, outputfile);
} else {
  write_atomic(outputfile, result, n, mode);
}
// find_replace 批量: 每文件一条事务，失败即停并报告剩余未处理列表
```
- 收益: 原地替换崩溃安全；批量替换中断不产生半改文件；可测：随机点杀进程后文件只能是旧版或新版。
- 风险: 高 · 优先级 P1
- 参考: [S10]；[S33]；[S34]

### O-141 checksum：int 溢出与结果宽度
- 目标: `Cfile::checksum` — `src/file/file.cpp:152`
- 层次: 完整性 / 校验语义
- 现状: `check_sum` 为 `unsigned int`（154），逐字节累加（158-161）约 16.8 MB 全 `0xFF` 时 32 位回绕；返回 `int`（152/164）约 8.4 MB 时变负，与 `0x%08X` 打印（163）语义不一致。
- 建议: 返回类型与累加器分离：接口返回 `uint32_t`，累加用 `uint64_t` 后按定义截断；或直接以 CRC/SHA-256 取代该弱校验和；溢出策略写进接口注释。
- 方案:
```cpp
uint32_t checksum(const char* f_name, size_t* n_bytes = nullptr);  // 不用 int
// 实现: uint64_t s=0; for(...) s += (uint8_t)addr[i];
//       return (uint32_t)(s & 0xFFFFFFFFu);   // 或按 BSD sum 16 位折叠，需显式定义
// 删除 Cfile::checksum() 的 int 返回重载，避免隐式收窄
```
- 收益: >8.4 MB 文件不再出现负值/符号错；结果宽度显式；跨平台可复算。
- 风险: 中 · 优先级 P0
- 参考: [S38] INT31-C；[S17] 校验和；[S19] 端到端校验

### O-142 checksum：整文件读入改流式校验
- 目标: `Cfile::checksum` — `src/file/file.cpp:156`
- 层次: 完整性 / 流式校验
- 现状: 先 `f_read(f_name)` 把整文件读入 `addr`（122 行 `allot(len+1,...)`），再逐字节求和；峰值内存等于文件大小，而校验本身只需 O(1) 状态，大文件下既浪费内存又放大分配失败风险。
- 建议: 改 64 KiB 分块读取，边读边累加；任何长度文件常数内存；读取用 `ferror` 区分 EOF 与错误。
- 方案:
```cpp
FILE* fp = fopen(f_name, "rb");
if (!fp) return -errno;
uint8_t buf[65536]; size_t n; uint64_t s = 0;
while ((n = fread(buf, 1, sizeof buf, fp)) > 0)
  for (size_t i = 0; i < n; ++i) s += buf[i];
if (ferror(fp)) { fclose(fp); return -errno; }
fclose(fp);
```
- 收益: 内存 O(1)（64 KiB）替代 O(file)；不再依赖 `allot` 成功；大文件 RSS 可测。
- 风险: 低 · 优先级 P2
- 参考: [S02] read(2) 短读；[S17]；[S16] I/O 尺寸分布

### O-143 checksum：结果输出格式不可复算
- 目标: `Cfile::checksum` — `src/file/file.cpp:163`
- 层次: 完整性 / 结果格式
- 现状: 只 `printf("check_sum=0x%08X\n")`，无文件名、无字节数、无算法标识；`silent=1` 时什么都不输出，库调用者拿不到可解析结果；多文件校验输出无法区分行与对象。
- 建议: 定型为单行字段 `<算法> <宽度> <hex> <字节数> <路径>`（字段顺序固定），库层以出参/返回值为准，打印由调用层统一格式化；机器可读的选项设计留给 P5。
- 方案:
```
输出行: "checksum 32 0x1A2B3C4D 1048576 /path/to/file"
// 库接口: int checksum(const char* f, uint32_t* out, size_t* nbytes);
// 打印集中在 CLI 层（silent 只影响打印，不影响返回值与出参）
```
- 收益: 多文件结果可管道/diff；输出可审计；silent 不再造成信息丢失。
- 风险: 低 · 优先级 P2
- 参考: [S17] 校验和；[S37]；[S38]

### O-144 crc：位宽与算法参数丢失
- 目标: `Cfile::crc` — `src/file/file.cpp:173`
- 层次: 完整性 / CRC 选型与语义
- 现状: `Ccrc::execute`（crc.cpp:19-44）把 4/5/6/7/8/16/32 位结果统一塞进 `uint32_t*`，再按 `0x%08X` 打印（193）；位宽、多项式、初值、反射与 xorout 均不可见，校验值无法跨工具复算。
- 建议: 结果结构体携带 `{value,width,name}`，元数据表单一来源，打印按规范宽度；CRC-32 保持标准 CRC-32/ISO-HDLC（crc.cpp:565-589 为 `0x04C11DB7` 反射、init/xorout `0xFFFFFFFF`，与 zlib 一致）。
- 方案:
```cpp
struct CrcResult { uint32_t value; uint8_t width; const char* name; };
int Ccrc::execute(const char* fn, const uint8_t* d, size_t n, CrcResult* out);
// 打印: printf("%s=0x%0*X\n", r.name, (r.width + 3) / 4, r.value);
// 新增算法只加元数据表项；README 记录每个名字对应的 poly/init/refin/refout/xorout
```
- 收益: 校验值可复算、可互操作；位宽显式；算法注册表化。
- 风险: 中 · 优先级 P1
- 参考: [S27] CRC 多项式选型与检错能力；[S01]；[S17]

### O-145 crc：算法名用子串匹配
- 目标: `Cfile::crc` — `src/file/file.cpp:679`（`set_action_parameter`）
- 层次: 完整性 / 参数校验
- 现状: 用 `strstr(argv[3],"crc")` 判断是否传算法名，任何含 `crc` 的参数（如 `crc_dir`、`notcrc32`）都被当作算法名，随后 `Ccrc::execute` 匹配失败返回 -1（crc.cpp:46-47），但错误信息与"算法名非法"不明确。
- 建议: 用白名单做全名精确匹配，失败立即返回 `-EINVAL` 并列出可用算法；禁止子串判断。
- 方案:
```
const CrcAlgo* a = crc_lookup(argv[3]);       // 表内 strcmp 全名匹配
if (!a) { fprintf(stderr, "unknown crc algorithm: %s\n", argv[3]);
          return -EINVAL; }
this->crc_func = a->name;
```
- 收益: 参数错误可定位；文件名不再被误当算法；错误信息含合法值列表。
- 风险: 低 · 优先级 P2
- 参考: [S38] STR 系列；[S27]

### O-146 Ccrc::execute：未知算法静默回退 crc32
- 目标: `Ccrc::execute` — `src/math/crc.cpp:19`
- 层次: 完整性 / 错误分类
- 现状: `func_name==nullptr` 或长度 <4 时静默按 `crc32` 计算（21-22），未知名字先 `printf` 再返回 -1（46-47）；`Cfile::crc` 把 -1 继续返回（190），用户看到的"算法名非法"混在 stdout 里，容易被忽略。
- 建议: 默认算法由 `Cfile` 层显式选择并打印算法名；`Ccrc::execute` 对空名/非法名一律返回 `-EINVAL`，不隐式回退；错误走 stderr 并给候选列表。
- 方案:
```
if (!func_name) return -EINVAL;               // 不猜 crc32
if (const CrcAlgo* a = crc_lookup(func_name)) return exec(a, data, len, out);
fprintf(stderr, "unknown crc: %s (try: crc32, crc16_ccitt, ...)\n", func_name);
return -EINVAL;
```
- 收益: 算法确定可记录；避免"以为 crc16 实为 crc32"的静默差异。
- 风险: 低 · 优先级 P2
- 参考: [S27]；[S38] ERR 系列

### O-147 md5：算法选型（MD5 → SHA-256）
- 目标: `Cfile::md5` — `src/file/file.cpp:203`
- 层次: 完整性 / 哈希选型
- 现状: 命令 `md5` 与 `Cmd5`（md5.cpp）只提供 MD5；RFC 1321 的 MD5 已有实用碰撞构造（S29），用于完整性比对、去重、审计可被伪造；`Cfile::md5` 失败时仍 `display(false)`（209）输出未初始化/残留结果。
- 建议: 新增 SHA-256（FIPS 180-4）作为默认摘要，`md5` 保留为兼容别名并输出弃用告警；摘要输出带算法前缀避免混用。
- 方案:
```cpp
int Cfile::sha256(const char* f_name, uint8_t out[32]);   // 流式，接口同 O-142
// 输出: "sha256=<64 hex>  <path>"
// md5 仅作为 legacy 别名，stderr 提示 "MD5 is not collision resistant"
// Cmd5 保留（兼容），新增 Csha256；完整性判定路径只接受 sha256 结果
```
- 收益: 完整性校验具备抗碰撞性；新旧摘要格式可区分；公开碰撞对用例可验证两者不同。
- 风险: 高 · 优先级 P0
- 参考: [S28] FIPS 180-4；[S29] RFC 1321；[S30] FIPS 202（备选）；[S19]

### O-148 Cmd5::file：缓冲区泄漏与返回码吞掉
- 目标: `Cmd5::file` — `src/math/md5.cpp:162`
- 层次: 完整性 / 资源泄漏与错误传播
- 现状: 先 `new char[1024]`（164）再 `if (len<16) return -1`（169），该路径泄漏缓冲区；`Cmd5::file(char*)`（190-202）不检查 `this->file` 返回值（199），打开/读失败都返回 0。
- 建议: 缓冲用 `std::array<uint8_t,1024>`（或 `unique_ptr`）管理；`len` 检查前置到分配前；fopen/fread 失败传播为负 errno。
- 方案:
```cpp
if (len < 16) return -EINVAL;                  // 检查先于任何分配
std::array<uint8_t, 1024> buf{};
while ((n = fread(buf.data(), 1, buf.size(), file)) > 0) update(&ctx, buf.data(), n);
if (ferror(file)) return -EIO;
// file(char*): int r = this->file(fp,...); fclose(fp); return r;
```
- 收益: 无泄漏；所有失败可上报；`md5` 不再对不存在文件输出伪摘要。
- 风险: 中 · 优先级 P1
- 参考: [S37] RAII；[S38] MEM51-CPP；[S28]

### O-149 md5：失败时输出未初始化结果
- 目标: `Cfile::md5` — `src/file/file.cpp:208`
- 层次: 安全 / 信息泄露
- 现状: `Cmd5::md5_result[16]`（md5.h:52）在构造（md5.cpp:9-12）中未初始化；`md5.file` 返回非 0 时仍 `display(false)`（209），把 16 字节未初始化内存按十六进制打印，可能泄露残留。
- 建议: `md5_result` 构造时清零；`Cfile::md5` 仅在 `ret==0` 时 display，失败输出错误并返回负码。
- 方案:
```cpp
Cmd5::Cmd5() { this->my_init(); memset(this->md5_result, 0, sizeof this->md5_result); }
int Cfile::md5(char* f) {
  int r = md5.file(f);
  if (r != 0) return r;             // 失败不打印伪摘要
  md5.display(false);
  ...
}
```
- 收益: 失败无伪摘要；无未初始化内存输出；摘要可判真伪。
- 风险: 中 · 优先级 P2
- 参考: [S38] EXP33-C；[S29]；[S37]

### O-150 md5：空文件名与重载一致性
- 目标: `Cfile::md5` — `src/file/file.cpp:214`
- 层次: 可靠性 / 输入校验
- 现状: `md5()` 直接用 `f_name.c_str()`（216），为空时把 `""` 交给 `fopen`，依赖库返回 -1；`md5(f_name)`（203）不判空指针，与 `checksum`（169）等重载的显式检查不一致。
- 建议: 所有重载入口统一检查空字符串/空指针并返回 `-EINVAL`；错误信息在库层用返回码表达，不依赖内部 `printf`。
- 方案:
```
// 在入口统一校验；错误信息由调用层打印
int Cfile::md5(char* f) { if (!f || !*f) return -EINVAL; ... }
int Cfile::md5() { if (this->f_name.empty()) return -EINVAL; return md5((char*)f_name.c_str()); }
```
- 收益: 空参数行为一致可测；错误不落在库内部 printf；与其它动作校验口径统一。
- 风险: 低 · 优先级 P2
- 参考: [S37]；[S38] EXP34-C

### O-151 校验期间文件可变：缺 fd 绑定与二次校验
- 目标: `Cfile::checksum` — `src/file/file.cpp:156`；`Cfile::crc` — `178`
- 层次: 完整性 / 并发与 TOCTOU
- 现状: 校验以路径为输入：先 `f_read` 全量（156/178），期间另一写者可 truncate/rename/追加，摘要对应某一时刻而非某个 inode；校验前后不比对 `dev/ino/size/mtime`，摘要无法证明"就是用户看到的那个文件"。
- 建议: 打开一次 fd，校验前后 `fstat` 比对 `(dev,ino,size,mtime,ctime)`；不一致返回 `-EAGAIN` 供重试；流式校验从同一 fd 读取。
- 方案:
```
int fd = open(path, O_RDONLY | O_NOFOLLOW);
fstat(fd, &before);
hash_stream(fd, &digest);
fstat(fd, &after);
if (before.st_dev != after.st_dev || before.st_ino != after.st_ino ||
    before.st_size != after.st_size || before.st_mtim != after.st_mtim)
  return -EAGAIN;          // 校验对象在计算期间被修改，结果不可信
```
- 收益: 摘要与被校验对象绑定；并发写可检测并重试；审计可解释。
- 风险: 中 · 优先级 P1
- 参考: [S39] CWE-367；[S19] 端到端校验；[S10]

### O-152 ap_fs：成员共享流状态与线程安全
- 目标: `Cfile::ap_fs` — `src/file/file.h:16`
- 层次: 并发 / 资源状态
- 现状: `ap_fs` 是成员（file.h:16），`f_append`（67-73）与 `create`（398/404）共用流对象；`create` 打开不关，`f_append` 见 `is_open()` 就不 reopen，残留 failbit 使后续静默失效。
- 建议: 删除成员 `ap_fs`，每次操作使用局部 `std::ofstream`/fd（RAII），或引入显式 `FileHandle` 所有权对象；命令对象不再持有 I/O 状态。
- 方案:
```cpp
// file.h: 删除 std::fstream ap_fs;
int Cfile::f_append(const char* filename, const char* s, size_t n) {
  std::ofstream os(filename, std::ios::app | std::ios::binary);
  if (!os) return -errno;
  os.write(s, n);
  return os.good() ? 0 : -EIO;      // 局部对象离开作用域自动关闭
}
```
- 收益: 消除跨调用状态污染与数据竞争；对象可安全复用（配合 rule of three 改造归 P5）。
- 风险: 高 · 优先级 P0
- 参考: [S37] RAII/资源所有权；[S38] CON51-CPP；[S39] CWE-362

### O-153 f_append：failbit 残留导致永久失败
- 目标: `Cfile::f_append` — `src/file/file.cpp:67`
- 层次: 可靠性 / 流状态
- 现状: 只在 `!is_open()` 时 open（67-70）；一旦某次打开失败，`std::fstream` 的 failbit 会保留，后续即使文件已出现也不会成功；函数仍 `return 0`（74），调用方看不出失败。
- 建议: 每次调用使用新流（或先 `clear()`）；检查 open 结果与写后状态，失败返回 `-errno`/`-EIO`。
- 方案:
```
// 过渡（保留成员流）：
this->ap_fs.clear();
this->ap_fs.open(filename, std::ios::out | std::ios::app);
if (!this->ap_fs) return -EACCES;
this->ap_fs << s;
if (!this->ap_fs) return -EIO;
// 最终方案见 O-152：局部流
```
- 收益: 临时性错误可恢复；失败有返回值；追加不会静默丢失。
- 风险: 中 · 优先级 P2
- 参考: [S37]；[S38] ERR 系列

### O-154 同一输出路径的并发写无串行化
- 目标: `Cfile::swap` — `src/file/file.cpp:597`；`Cfile::f_write` — `513`
- 层次: 并发 / 写冲突
- 现状: 写路径对同一 `out_file` 没有锁、没有"目标已存在则拒绝"约束；两个线程/进程同时 `swap` 同一个 `out_file` 时，`fopen("wb")` 截断与 `fwrite` 交错，产生任意混合内容，双方都返回 0。
- 建议: 目标级 advisory lock + 原子替换组合：先锁、再读、再写临时文件、最后 rename；竞争失败返回 `-EAGAIN` 而不是静默写坏。
- 方案:
```
FileLock lk(out_file + ".lock", /*exclusive=*/true);   // 见 O-155
if (!lk.acquired()) return -EAGAIN;
... 读输入、计算、write_atomic(out_file, ...);
// 锁文件与目标同目录；释放后 unlink（或保留空锁文件避免创建竞态）
```
- 收益: 并发写不产生混合文件；竞争可检测（`-EAGAIN`）而非静默损坏；可构造双进程测试。
- 风险: 高 · 优先级 P1
- 参考: [S39] CWE-362；[S02] fcntl(2)；[S03] LockFileEx

### O-155 跨进程锁缺失：flock/fcntl/LockFileEx
- 目标: `Cfile::merge` — `src/file/file.cpp:538`；`Cfile::replace` — `573`
- 层次: 并发 / 跨进程协作
- 现状: 全仓库无 `flock`/`fcntl`/`LockFileEx` 调用（grep 0 命中），读写流程也没有锁协议；两个进程可同时对同一路径 replace/merge，结果取决于调度顺序，事后无痕迹可审计。
- 建议: 提供 `FileLock` RAII（POSIX `fcntl` 记录锁；Windows `LockFileEx`），在"读-改-写"入口加排他锁；锁文件放目标同目录，避免 `/tmp` 跨用户/跨挂载语义问题。
- 方案:
```cpp
class FileLock {
  int fd_;
public:
  explicit FileLock(const std::string& p, bool exclusive = true);
  bool acquired() const { return fd_ >= 0; }
  ~FileLock() { if (fd_ >= 0) { flock/close } }
};
// POSIX:  fcntl(fd, F_SETLK, {F_WRLCK, SEEK_SET, 0, 0})，失败 -EAGAIN/-EACCES
// Windows: LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)
```
- 收益: 多进程写同一文件可串行化或明确失败；竞态可复现；事务边界清晰。
- 风险: 高 · 优先级 P1
- 参考: [S01] fcntl 记录锁；[S02] flock(2)；[S03] LockFileEx；[S39] CWE-362

### O-156 f_append：追加原子性依赖流实现
- 目标: `Cfile::f_append` — `src/file/file.cpp:69`
- 层次: 并发 / 追加语义
- 现状: `std::fstream::app` 在常见实现映射到 `O_APPEND`，但标准不保证；`<< ap_str` 可能拆成多次底层写（长字符串/缓冲边界），多写者时一条记录可能被另一次追加切开交错，事后无法重组。
- 建议: 追加接口改为 `open(O_APPEND)` + 一次 `write_all`（必要时先把记录拼成单缓冲），并在文档声明"单次 write 的原子追加"边界。
- 方案:
```
int append_record(const char* p, const void* d, size_t n) {
  int fd = open(p, O_WRONLY | O_APPEND | O_CREAT, 0666);
  if (fd < 0) return -errno;
  ssize_t r = write(fd, d, n);        // 单次调用，O_APPEND 下内核保证定位与写原子
  close(fd);
  return (r == (ssize_t)n) ? 0 : -EIO;
}
```
- 收益: 多进程追加不产生交错半行；失败可检测；与 O-128 的持久化组合成完整追加契约。
- 风险: 中 · 优先级 P2
- 参考: [S02] write(2)/O_APPEND；[S01]；[S17]

### O-157 CmyMemory::allot：重分配与共享状态线程安全
- 目标: `CmyMemory::allot` — `src/memory/myMemory.cpp:43`
- 层次: 并发 / 内存所有权
- 现状: `allot` 改 `addr/size/allot_flag`，`re_allot` 先 `delete_me()` 再 `new`（51-57）；多线程共享 `Cfile` 时 `f_read` 与 `checksum/crc` 交错，读者拿到刚 `delete[]` 的悬垂指针。
- 建议: I/O 缓冲按调用局部持有（`std::vector<uint8_t>`/`unique_ptr`）而非对象成员；必须共享时加 `std::mutex` 并在接口注释声明不可重入。
- 方案:
```
// 推荐：缓冲随调用局部持有；成员缓存逐步删除
std::vector<uint8_t> read_all(const std::string& p);   // 数据随返回值走，成员不持有
// 过渡: mutable std::mutex m_; std::lock_guard<std::mutex> g(m_);
```
- 收益: 消除悬垂指针竞态；TSan 可验证无数据竞争；接口可重入。
- 风险: 中 · 优先级 P2
- 参考: [S38] CON 系列；[S37]；[S39] CWE-362

### O-158 merge：命令构造到执行间的路径替换
- 目标: `Cfile::merge` — `src/file/file.cpp:545`、`549`
- 层次: 安全 / TOCTOU
- 现状: 拼进 `cmd` 的是路径字符串（545），`system`（549）执行时 shell 才按路径重新打开输入；构造与执行之间文件可被换成符号链接或挂载点，实际读到的 inode 与拼接时不同（CWE-367），正确加引号也防不住。
- 建议: 先 `open` 全部输入（`O_NOFOLLOW`）得到 fd，再基于 fd 读/拼接（进程内实现，见 O-171），执行前后 `fstat` 复核 `(dev,ino)`；禁止用"路径字符串 + system"完成读操作。
- 方案:
```
1. 对每个 input: fd = open(p, O_RDONLY|O_NOFOLLOW); fstat(fd, &st)
2. 记录 (dev,ino,size)；从 fd 分块读入并写入同目录 tmp（不经 shell）
3. 全部成功后 rename(tmp,out)；失败 unlink(tmp) 并返回 -errno
4. 若坚持用 cat: 只能经 /proc/self/fd 或自实现复制，且仍需 fstat 复核
```
- 收益: 读到的对象与检验对象一致；链接/挂载点替换可检测；与 O-171 共用进程内实现。
- 风险: 高 · 优先级 P1
- 参考: [S39] CWE-367/CWE-59；[S01] open(2) O_NOFOLLOW；[S02]
### O-159 compare：长度预检 + 重开读取的 TOCTOU
- 目标: `Cfile::compare` — `src/file/file.cpp:435`
- 层次: 可靠性 / 一致性
- 现状: 先各 `f_size` 一次（437-438），再各构造 `Cfile` 读一次（442-443），每文件开 2 次；两次间文件可被改写，导致版本混读或 `left.size != right.size`；文件被截短时读不满，`addr` 余下未初始化内容参与比较。
- 建议: 每个文件只打开一次，`fstat` + 流式分块比较；读完再 `fstat` 确认未变；错误与"内容不同"用不同返回通道。
- 方案:
```
fdL = open_regular_nofollow(a, O_RDONLY); fdR = ...;
fstat both; 若 st_size 不同 → 1；
逐块 read(fdL)/read(fdR) 比较；EOF 对齐；
读完 fstat 复核 (dev,ino,size,mtime) 未变，否则 -EAGAIN；
返回 0 相等 / 1 不等 / -errno 错误（严格三态）
```
- 收益: 每文件 1 次打开（I/O 减半）；无跨版本混读；错误可分类。
- 风险: 中 · 优先级 P1
- 参考: [S39] CWE-367；[S02] fstat(2)；[S10]

### O-160 create：创建与写入分离的 TOCTOU
- 目标: `Cfile::create` — `src/file/file.cpp:393`；`Cfile::f_write` — `513`
- 层次: 安全 / TOCTOU
- 现状: `create` 只打开句柄（398/404）就 `return 0`，不返回 fd；调用方之后按路径 `f_write(f_name)`（532-535）再打开一次写入。两次打开之间路径可被替换，写入落到别的对象；成员流又不关闭。
- 建议: `create` 返回句柄（`unique_ptr<FILE>`/fd/`ofstream`），后续写入复用同一句柄；或提供 `create_and_write(path,data,size,mode)` 一次完成并原子提交。
- 方案:
```
int create_fd(const char* p, mode_t mode);          // O_CREAT|O_EXCL，返回 fd
int write_all(int fd, const void* d, size_t n);     // fd 级写，不经路径
// 一步式：int create_and_write(const char* p, const void* d, size_t n, mode_t m)
//   内部 open(O_CREAT|O_EXCL) → write_all → fsync → close
```
- 收益: 创建与写入绑定同一 inode；消除第二次路径解析的替换窗口；句柄泄漏同时消失。
- 风险: 高 · 优先级 P1
- 参考: [S39] CWE-367；[S01] open(2)；[S37] RAII
### O-161 rn：rename 跨设备与错误折叠
- 目标: `Cfile::rn` — `src/file/file.cpp:427`
- 层次: 可靠性 / 平台语义
- 现状: POSIX `rename` 跨文件系统返回 `EXDEV`，此处只 printf 通用错误；目标为目录/非空目录、权限不足、跨挂载点等错误全部折叠为 -1；Windows 的 rename 不覆盖已存在目标、跨卷直接失败，与 POSIX 语义不同。
- 建议: 封装 `move_file`：`EXDEV` 时回退"复制到目标目录临时文件→fsync→rename→删源"，保持目标端原子；错误码分类透出。
- 方案:
```
if (rename(old, new) == 0) { fsync_dir(dirname(new)); return 0; }
if (errno == EXDEV) return move_by_copy(old, new);  // 目标端先 tmp 再 rename
return -errno;                                      // EACCES/ENOTDIR/EBUSY/EEXIST...
```
- 收益: 跨卷移动可用且目标端原子；错误可分类；跨平台行为对齐（配合 O-127）。
- 风险: 中 · 优先级 P2
- 参考: [S01] rename(2) EXDEV；[S02]；[S03] MoveFileEx

### O-162 create：trunc 跟随符号链接
- 目标: `Cfile::create` — `src/file/file.cpp:398`、`404`
- 层次: 安全 / 符号链接攻击
- 现状: `fstream::in|out|trunc` 等价 `fopen("w")`：目标存在时沿符号链接打开其指向文件并截断。可预测路径（`out_file` 等）或用户可控路径下，攻击者预置链接即可让 `create` 清空任意可写文件，属于典型符号链接攻击面（CWE-59）。
- 建议: 创建走 `O_CREAT|O_EXCL`（已存在即拒绝）；覆盖走"同目录临时文件 + `rename`"，rename 替换的是目录项（链接本身）而非链接目标，全程不接受符号链接目标。
- 方案:
```
int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);   // 排他创建
if (fd < 0 && errno == EEXIST) {
  // 覆盖路径：不 O_TRUNC 跟随链接，而是 write_atomic(path, data, n, 0666)
  return write_atomic(path, nullptr, 0, 0666);            // 空内容覆盖
}
close(fd); return 0;
```
- 收益: 不再通过链接截断他文件；预置 link 后目标 inode 内容不变，可写成回归用例。
- 风险: 高 · 优先级 P0
- 参考: [S39] CWE-59/CWE-377；[S01] O_NOFOLLOW/O_EXCL；[S02]

### O-163 write_atomic：rename 覆盖符号链接与权限
- 目标: `Cfile::write_atomic`（建议新增）— `src/file/file.cpp:513` 替代
- 层次: 安全 / 原子替换语义
- 现状: 引入 temp+rename 后 `rename(tmp,dst)` 替换目录项：`dst` 是符号链接时替换链接本身（不写目标），但可被预置链接使原目标"消失"；temp 的 0600 会覆盖原权限，属主也可能变化。
- 建议: rename 前 `lstat(dst)`，符号链接返回 `-ELOOP`；用 `fchmod(temp, 原 mode)`、必要时 `fchown`；硬链接语义（原子替换会断开其他硬链接）写入接口文档。
- 方案:
```
struct stat lst;
if (lstat(dst, &lst) == 0) {
  if (S_ISLNK(lst.st_mode)) return -ELOOP;
  fchmod(tmp_fd, lst.st_mode & 07777);          // 保持权限
  if (geteuid() == 0) fchown(tmp_fd, lst.st_uid, lst.st_gid);
}
rename(tmp, dst);
```
- 收益: 权限/属主不漂移；符号链接目标不被静默替换；行为可测可文档化。
- 风险: 中 · 优先级 P1
- 参考: [S39] CWE-59；[S01] lstat/fchmod/rename；[S37]

### O-164 cut：输出 fopen 跟随符号链接
- 目标: `Cfile::cut` — `src/file/file.cpp:258`
- 层次: 安全 / 符号链接攻击
- 现状: `fopen(out_file,"wb")` 跟随符号链接并截断目标；`out_file` 可由调用方指定（`set_action_parameter` 的 cut 分支 692），攻击者预置链接即可让 `cut` 清空链接指向的任意可写文件。
- 建议: 输出改 `write_atomic`（rename 替换链接本身）；必须直接写时用 `open(O_WRONLY|O_CREAT|O_NOFOLLOW|O_TRUNC,0666)` 并分类 `ELOOP`。
- 方案:
```
// 推荐：return write_atomic(out_file, addr + start, n, 0666);
int fd = open(out_file, O_WRONLY | O_CREAT | O_NOFOLLOW | O_TRUNC, 0666);
if (fd < 0) return (errno == ELOOP) ? -ELOOP : -errno;
// 写入用 write_all，失败 unlink 已创建的新文件
```
- 收益: 截断目标受限；链接攻击用例可验证（预置 link 后目标内容不变）。
- 风险: 高 · 优先级 P1
- 参考: [S39] CWE-59；[S01] O_NOFOLLOW；[S02]

### O-165 diff.log：可预测输出名与符号链接
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:123`
- 层次: 安全 / 临时输出
- 现状: `fopen(out_file,"wb+")` 跟随符号链接；`different` 的 `diff_file` 默认 `"diff.log"`（file.cpp:19）是当前目录可预测名，预置链接可让 diff 写入任意可写文件，且写入的是截断语义。
- 建议: diff 输出走 `write_atomic`；至少以 `O_NOFOLLOW|O_EXCL` 创建临时文件再 rename；默认名可配置但不得静默跟随链接。
- 方案:
```
std::string out;
... 累积差异行 ...
return write_atomic(out_file, out.data(), out.size(), 0644);
// 若必须流式：tmp = 同目录 O_CREAT|O_EXCL|O_NOFOLLOW；提交时 rename
```
- 收益: 日志写入不越界到链接目标；崩溃不产生半截日志；并发写不同目标互不影响。
- 风险: 中 · 优先级 P2
- 参考: [S39] CWE-377；[S01]；[S34]

### O-166 临时文件：可预测名与缺 O_EXCL
- 目标: `Cfile::write_atomic`（建议新增）— `src/file/file.cpp:513` 调用点
- 层次: 安全 / 临时文件
- 现状: 当前无临时文件；若按常见做法用 `tmpnam` 或 `path+".tmp"` 固定名，则存在可预测名抢占与竞态（仓库 `src/cstdio/tmpnam.cpp:19-21` 封装的 `tmpnam` 只生成名字、不预留文件），攻击者可预置链接/文件造成写穿或拒绝服务。
- 建议: 用 `mkstemp`（`O_CREAT|O_EXCL` 原子预留）或 Windows `CreateFileW(CREATE_NEW)`；禁止 `tmpnam` 与固定名；临时文件与目标同目录以保证 rename 原子。
- 方案:
```
std::string tmpl = dst_dir + "/.cfw-XXXXXX";
int fd = mkstemp(&tmpl[0]);            // 原子创建 + 不可预测名
if (fd < 0) return -errno;
// Windows: 自己拼 ".cfw-" + 随机后缀，循环 CreateFileW(CREATE_NEW)，最多 N 次
```
- 收益: 无抢占/链接注入；临时名不可预测；独占语义由内核保证。
- 风险: 高 · 优先级 P1
- 参考: [S39] CWE-377/CWE-367；[S01] mkstemp(3)/O_EXCL；[S03] CREATE_NEW

### O-167 临时文件：EXDEV 与平台路径约束
- 目标: `Cfile::write_atomic`（建议新增）— `src/file/file.cpp:513`
- 层次: 可靠性 / 平台差异
- 现状: 若临时文件放在系统临时目录，`rename` 到目标目录跨设备返回 `EXDEV`，只能退化为 copy 而失去原子性；Windows 下超过 260 字符的路径需 `\\?\` 前缀与宽字符 API，否则创建临时文件失败。
- 建议: 临时文件必须与目标同目录（`dirname(dst)`）；Windows 路径统一转 `\\?\`/`\\?\UNC\` 后调用宽字符 API；把"同目录临时文件"写成不变量并有断言。
- 方案:
```
const std::string dir = dirname_of(dst);
const std::string tmp = dir + "/.cfw-XXXXXX";   // 同目录，永不跨设备
#if WINDOWS_OS
  std::wstring w = to_long_path(dst);           // 超长路径加 \\?\ 前缀
#endif
// 断言: dirname(tmp) == dirname(dst)
```
- 收益: 永不跨设备导致退化；长路径可用；原子性不因目录选择而降级。
- 风险: 低 · 优先级 P2
- 参考: [S03] `\\?\` 长路径；[S01] rename(2)；[S02]

### O-168 create：权限参数与 umask
- 目标: `Cfile::create` — `src/file/file.cpp:398`
- 层次: 安全 / 创建权限
- 现状: `fstream::open` 无法指定权限，新文件按 `0666 & ~umask` 生成；服务进程 umask 常为 0，创建的文件对其他用户可读写；也没有接口让调用方要求 0600 等私有权限，敏感中间文件默认过宽。
- 建议: 创建接口接受 `mode_t mode`（默认 0666，敏感场景 0600），文档写明"最终权限 = mode & ~umask"；Windows 用安全描述符或继承 ACL。
- 方案:
```
int create_exclusive(const char* p, mode_t mode = 0666, mode_t* actual = nullptr) {
  int fd = open(p, O_WRONLY | O_CREAT | O_EXCL, mode);
  if (fd < 0) return -errno;
  if (actual) { struct stat st; fstat(fd, &st); *actual = st.st_mode & 0777; }
  close(fd); return 0;
}
```
- 收益: 敏感文件可 0600；权限可审计；可测：不同 umask 下 stat 的 mode 符合预期。
- 风险: 高 · 优先级 P1
- 参考: [S01] open(2) mode/umask；[S03] Windows ACL；[S39] CWE-732

### O-169 write_atomic：mkstemp 0600 权限漂移
- 目标: `Cfile::write_atomic`（建议新增）— `src/file/file.cpp:513`
- 层次: 安全 / 替换后权限
- 现状: `mkstemp` 默认 0600，直接 rename 覆盖目标会让目标权限从原值变为 0600，其他用户/服务可能丢失访问权限；而当前 `f_write` 用 `fopen("wb")` 保留原文件权限、只换内容，两者语义不同且都未声明。
- 建议: rename 前 `fchmod(temp, 原 mode)`，需要时 `fchown` 保持属主；无法恢复时返回 `-EPERM` 或按策略降级并告警。
- 方案:
```
struct stat st; bool has = (stat(dst, &st) == 0);
fchmod(tmp_fd, has ? (st.st_mode & 07777) : mode);
if (has && geteuid() == 0) fchown(tmp_fd, st.st_uid, st.st_gid);
fsync(tmp_fd); rename(tmp, dst);
```
- 收益: 替换后权限/属主不漂移；与 O-163 结合形成完整"替换语义"；权限回归测试可覆盖。
- 风险: 中 · 优先级 P2
- 参考: [S01] fchmod/fchown/stat；[S37]；[S03]

### O-170 Windows：只读属性、ACL 与 ADS 语义
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`（Windows 路径）
- 层次: 可靠性 / 平台差异
- 现状: Windows 下 `fopen("wb")` 继承目录 ACL；只读属性文件打开失败；`MoveFileEx` 覆盖只读目标失败；用临时文件替换后 ACL 变成父目录继承值、备用数据流（ADS）随旧文件消失，这些语义都没有文档或测试。
- 建议: 写路径统一封装：检测只读属性并按策略返回 `-EACCES`；需要保留 ACL/时间戳/ADS 时用 `ReplaceFileW`；明确声明"原子替换会丢弃旧 ADS"或实现复制。
- 方案:
```
DWORD a = GetFileAttributesW(dst);
if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY)) return -EACCES;
ReplaceFileW(dst, tmp, nullptr, REPLACEFILE_WRITE_THROUGH, nullptr, nullptr);
// 或 MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
```
- 收益: Windows 行为与 POSIX 对齐；只读/ACL/ADS 处理显式可测；出错码可分类（配合 O-179）。
- 风险: 中 · 优先级 P2
- 参考: [S03] ReplaceFileW/SetFileAttributes/File Attribute 常量；[S01]

### O-171 merge：system() 命令注入
- 目标: `Cfile::merge` — `src/file/file.cpp:538`（Linux）、`556`（Windows）
- 层次: 安全 / 命令注入
- 现状: 文件名直接拼进 shell 命令（`cmd += argv[n]`，545；Windows 560-566），Linux 交给 `system`（549）；文件名含 `;`、`&&`、`|`、`$()`、反引号或 `>` 即可执行任意命令（CWE-78）。
- 建议: 删除 `system()` 路径，改成进程内读文件+拼+写；确需外部命令时用 `execvp`（POSIX）或 `CreateProcessW`（Windows）+ 参数数组，不经过 shell。
- 方案:
```
// 推荐：merge_files(inputs, out) → write_atomic（见 O-132/O-133）
// POSIX 若必须用 cat: execlp("cat","cat",in1,in2,(char*)nullptr) + dup2(out_fd,1)
// Windows: CreateProcessW(cmdline, 参数由独立数组构造，不拼接 cmd.exe)
```
- 收益: 消除任意命令执行；文件名任意字符可用；不依赖 `PATH` 与 shell 存在性。
- 风险: 高 · 优先级 P0
- 参考: [S39] CWE-78；[S38] ENV 系列；[S03] CreateProcessW

### O-172 merge：空格与引号导致拼接失败
- 目标: `Cfile::merge` — `src/file/file.cpp:542`
- 层次: 安全 / 参数转义
- 现状: 拼接时无引号/转义，文件名含空格即被 shell 拆成多个参数（`cat "a b" > out` 变成 `cat a b > out`）；含 `*` 触发通配；输出名含空格同样失败；错误表现为 `cat: ...: No such file`，与真实原因不符。
- 建议: 进程内实现（O-171）后该问题自然消失；过渡期至少按平台规则加引号（POSIX 单引号 + `'\''` 转义，Windows 双引号规则），并拒绝含 NUL 的路径。
- 方案:
```
// 过渡（不推荐长期）：
std::string shell_quote_posix(const std::string& s);   // '...'，内部 ' → '\''
std::string shell_quote_win(const std::string& s);     // "..."，内部 " → \"
// 最终：参数数组直接给 execvp/CreateProcessW
```
- 收益: 特殊字符文件名可合并；错误信息真实；降低错误处理分支。
- 风险: 中 · 优先级 P1
- 参考: [S39] CWE-78；[S03] CreateProcessW 引号规则；[S38]

### O-173 merge：system() 返回状态跨平台不一致
- 目标: `Cfile::merge` — `src/file/file.cpp:549`
- 层次: 可靠性 / 错误码
- 现状: POSIX `system()` 返回 wait 状态（`exit 1` 得 256），Windows 返回退出码；原值直接给 `set_main_ret`（file.cpp:654），同一失败两平台返回值不同，`-1` 与"命令不存在"也无法区分。
- 建议: 进程内实现后返回 `0/-errno`；保留 `system` 时用 `WIFEXITED/WEXITSTATUS` 归一化为退出码，Windows 直接取退出码，并单独处理 `-1`。
- 方案:
```
#if LINUX_OS
  int st = system(cmd);
  if (st == -1) return -errno;
  return WIFEXITED(st) ? WEXITSTATUS(st) : -EIO;
#else
  int st = system(cmd);
  return st;                        // Windows: 命令退出码
#endif
```
- 收益: 返回码跨平台一致；失败原因可分类；退出码不再被放大 256 倍。
- 风险: 低 · 优先级 P2
- 参考: [S02] system(3)/waitpid(2)；[S03] system 返回值；[S38]

### O-174 f_write：size_t 返回 -1 哨兵
- 目标: `Cfile::f_write` — `src/file/file.cpp:528`；`Cfile::f_size` — `99`
- 层次: 可靠性 / 哨兵与错误语义
- 现状: `f_write(f_name,start,end)` 在 `end<=start` 时 `return -1`（528）但类型是 `size_t`，实际为 `SIZE_MAX`；fopen 失败同样返回 `SIZE_MAX`（519）。调用方按长度判断，无法区分"0 字节"与"失败"。
- 建议: 用出参+返回码或 `std::optional<size_t>`/`Result<size_t>` 替代 -1；过渡期至少让所有比较前判 `== SIZE_MAX` 并返回 `-errno`。
- 方案:
```
int f_write_ex(const char* p, const void* d, size_t n, size_t* written);  // 0/-errno
// C++17+: std::optional<size_t> f_size(const char* p);
// 调用点: if (f_write_ex(p, d, n, &w) != 0) return -errno;  // 不再用 w == -1
```
- 收益: 错误与 0 字节可区分；调用点可穷举错误；SIZE_MAX 不再当长度参与运算。
- 风险: 中 · 优先级 P2
- 参考: [S38] ERR 系列；[S37]；[S36] std::optional
### O-175 swap：有符号溢出与 size_t 往返转换
- 目标: `Cfile::swap` — `src/file/file.cpp:597`
- 层次: 可靠性 / 整数溢出
- 现状: `start+size` 两处有符号加法（622、625），入参 `strtoll`（782-783）可接近 `LONG_MAX`，溢出是 UB；`set_action_parameter` 强转 `size_t` 使 `-1` 变 `SIZE_MAX`，转回 `long` 属实现定义。
- 建议: 入参统一为 `int64_t`，先校验 `0 <= start <= target.size`、`0 <= size <= src.size`，再用减法形式算剩余长度避免加法溢出；`strtoll` 结果检查 `errno/endptr`。
- 方案:
```
int64_t s = start, n = size;
if (s < 0 || (uint64_t)s > target.size) return -EINVAL;
if (n < 0) n = (int64_t)src.size;
if ((uint64_t)n > src.size) return -EINVAL;
if ((uint64_t)n > target.size - (uint64_t)s) return -EINVAL;   // 无溢出
```
- 收益: 消除 UB 与越界；`-1` 路径单点定义；fuzz 输入可覆盖。
- 风险: 中 · 优先级 P1
- 参考: [S38] INT30-C/INT32-C；[S01]；[S36]

### O-176 cut：long 与 size_t 混用及负偏移
- 目标: `Cfile::cut` — `src/file/file.cpp:245`
- 层次: 可靠性 / 参数域
- 现状: 参数 `long start/size`（245），`start > this->size`（251）是 `long`/`size_t` 混比，负值变极大无符号数；`size==-1` 表示到文件尾（263）；`start<0` 时 `addr+start` 读 `addr` 之前内存。
- 建议: 与 O-134 共用归一化：`start>=0`、`size<0→剩余长度`、用 `size_t` 计算 `n = min((size_t)size, size - (size_t)start)`；负值返回 `-EINVAL`。
- 方案:
```
if (start < 0 || (size_t)start > this->size) return -EINVAL;
size_t s = (size_t)start;
size_t n = (size < 0) ? (this->size - s)
                      : std::min((size_t)size, this->size - s);
```
- 收益: 负偏移不再越界读；`-1` 语义明确；边界测试可覆盖。
- 风险: 中 · 优先级 P2
- 参考: [S38] INT 系列；[S01]；[S37]

### O-177 安全擦除：rm 与中间产物残留
- 目标: `Cfile::rm` — `src/file/file.cpp:408`；`Cfile::swap` — `597`
- 层次: 安全 / 数据残留
- 现状: `remove()` 只摘目录项、不覆写数据，块仍可从磁盘恢复；`swap/cut/replace` 的中间内容同样留在空闲块；在 SSD wear-leveling、CoW/日志文件系统与云快照下"覆写即擦除"并不可靠，当前无任何擦除选项或边界说明。
- 建议: 提供显式 `secure_delete` 尽力而为：覆写随机数据（可 1 遍）+`fsync`+`unlink`+目录 fsync；文档明确 SSD/CoW/快照场景应依赖全盘加密与密钥销毁，而非覆写。
- 方案:
```
int secure_delete(const char* p) {
  int fd = open(p, O_WRONLY | O_NOFOLLOW);
  if (fd < 0) return -errno;
  struct stat st; fstat(fd, &st);
  uint8_t buf[65536]; fill_random(buf, sizeof buf);
  for (off_t off = 0; off < st.st_size; off += (off_t)sizeof buf)
    pwrite(fd, buf, sizeof buf, off);
  fsync(fd); close(fd); unlink(p); fsync_dir(dirname(p));
}
```
- 收益: 机械盘上降低残留可恢复性；不夸大保证（文档写清边界）；可测：工具无法从已释放块恢复原内容（尽力而为验证）。
- 风险: 中 · 优先级 P2
- 参考: [S39] CWE-226/CWE-459；[S01] fsync/unlink；[S05] 块分配与残留

### O-178 备份与回滚：多步操作缺恢复点
- 目标: `Cfile::merge` — `src/file/file.cpp:538`；`Creplace::replace` — `src/algorithm/replace.cpp:324`；`Cinsert::insert` — `src/algorithm/insert.cpp:160`
- 层次: 可靠性 / 事务与恢复
- 现状: 读→变换→写的多步操作没有回滚点：中途失败只留下半成品，也没有记录说明"操作开始过"；对比 SQLite 的 rollback journal/WAL（先写日志再改主文件、提交后删日志）完全缺失。
- 建议: 采用最小事务协议：同目录写 `<out>.journal`（旧内容或旧长度+操作 id）→ fsync → `write_atomic(out)` → 删除 journal（提交点）；恢复流程据此判断回滚或前滚。
- 方案:
```
1. 写 <out>.journal: {op_id, 旧内容或旧长度, 期望新长度, 校验}
2. fsync(journal)
3. write_atomic(out, new)          // temp + fsync + rename
4. unlink(journal)                 // 提交点
恢复: 启动时发现 journal 且 out 校验不符 → 用旧内容回滚；out 已是新版 → 仅删 journal
```
- 收益: 崩溃后可自动恢复旧版本或确认新版；操作可审计；可注入各阶段崩溃点测试。
- 风险: 中 · 优先级 P2
- 参考: [S33] SQLite Atomic Commit（rollback journal/WAL）；[S34]；[S10]；[S08] 日志文件系统

### O-179 errno：失败路径无分类映射
- 目标: `Cfile::f_write` — `src/file/file.cpp:517`；`Cfile::cut` — `258`；`Cfile::rm` — `414`；`Cfile::rn` — `427`
- 层次: 可靠性 / 错误分类
- 现状: 失败统一 `printf("Error:...")` 后返回 -1（或 0），不保存 `errno`、不分类：`ENOENT`/`EACCES`/`ENOSPC`/`EEXIST`/`EBUSY`/`ELOOP` 全部同码；Windows 侧也无 `GetLastError` 映射。
- 建议: 定义 `enum class FileErrc` 与 `from_errno`/`from_win32` 映射；库接口返回负 errno 或 `Result`，打印集中在调用层，库内不再 printf。
- 方案:
```cpp
enum class FileErrc { ok, not_found, denied, exists, busy, no_space, io, invalid, loop };
FileErrc from_errno(int e);          // ENOENT→not_found, EACCES/EPERM→denied, ...
#if WINDOWS_OS
FileErrc from_win32(DWORD e);        // ERROR_ACCESS_DENIED→denied, ERROR_DISK_FULL→no_space
#endif
int write_all(int fd, const void* d, size_t n);   // 返回 -errno，不打印
```
- 收益: 上层可按错误恢复/重试；错误码稳定可测；库不再污染 stdout。
- 风险: 低 · 优先级 P2
- 参考: [S01] errno 语义；[S03] GetLastError；[S38] ERR 系列；[S37]

### O-180 CmyMemory::allot：异常后对象状态不一致
- 目标: `CmyMemory::allot` — `src/memory/myMemory.cpp:43`
- 层次: 可靠性 / 异常安全
- 现状: `new char[size]` 分配失败被 `catch (...)`（59-62）吞掉后返回 `addr`（可为空），`size` 保留旧值、`allot_flag` 为 0；对象处于"addr 空但 size 非 0"中间态，`f_size`（109）返回错误长度。
- 建议: 失败时把 `addr/size/allot_flag` 一次性置为一致的空状态并返回 nullptr，让"分配失败"显式；或直接不 catch，让 `bad_alloc` 传播由上层 RAII 处理。re_allot 先成功分配后释放旧块。
- 方案:
```cpp
char* fresh = nullptr;
try { fresh = new char[size]; }
catch (const std::bad_alloc&) { this->addr = nullptr; this->size = 0; this->allot_flag = 0; return nullptr; }
if (this->allot_flag) delete[] this->addr;   // 先分配成功再释放旧块，异常安全
this->addr = fresh; this->size = size; this->allot_flag = 1;
return fresh;
```
- 收益: OOM 后对象状态自洽；`f_size`/`f_read` 不再读陈旧长度；注入分配失败可测。
- 风险: 低 · 优先级 P2
- 参考: [S37] 异常安全保证；[S38] MEM 系列；[S36]
