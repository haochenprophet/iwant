# file-class 优化方案 P1：I/O 数据通路与 I/O 核心（O-001…O-060）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/opt-01-io-core.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

本区覆盖 `src/file/file.cpp` 中真正搬运字节的入口：`f_read`、`f_write`、`f_append`、`f_size`、`cat`、`cut`、`copy`、`f_find`，以及与之共用数据通路的 `compare`、`swap`、`CfileAllot::allot/fsize`。
事实基线取自 `ai/file-class/_brief.md` 第 1 节并逐行复核：`file.cpp` 共 834 行、`fileAllot.cpp` 共 172 行、`display.cpp` 共 146 行，文中 `:NNN` 均为当前源码行号。
写路径的核心事实：全包只有"整文件读入到 `Cfile::addr`"与"单次 `fwrite` 覆写"两种数据通路，没有分块、定位写、零拷贝或异步路径。
读路径的核心事实：长度来自一次 `tellg` 采样，短读后仍把采样长度当有效长度；`CfileAllot` 另有一套 `malloc + 单次 fread` 实现，长度语义与失败返回都与 `Cfile` 不同。
跨包调用点：`src/algorithm/insert.cpp`（:169/:176/:189/:204/:208/:221/:237/:241/:256）与 `src/algorithm/replace.cpp`（:329/:343/:364-365）直接调用 `f_read`/`f_write`；`src/main/main.cpp:53`、`src/class/class.cpp:65`、`src/code/code.cpp` 多处调用 `f_append`。接口迁移必须同步这些调用点。
边界：目录/路径与元数据（`is_exist/list/find/P2`）、持久性协议（原子写/fsync/P3）、算法选型（匹配/diff/校验吞吐/P4）、CLI 与类结构（P5）不在本区；本区只回答"字节怎么进出、谁拥有缓冲、失败在哪一层暴露"。
优先级口径：P0 = 数据损坏/越界/静默失败；P1 = 可消除的重复 I/O 与可测的内存/常数改进；P2 = 需平台分支或基准数据支撑的增强。

**P0 清单（10 条）**

- O-001 `f_read`：整文件常驻改为流式读取
- O-002 `f_read`：短读仍按 `len` 记账
- O-012 `f_append`：忽略流状态失败报成功
- O-018 `f_size()`：`size-1` off-by-one
- O-021 `cat`：区间 `end` 错用 `addr+size`
- O-025 `cut`：忽略 `f_read` 失败与符号比较
- O-028 `copy`：整文件读入内存再写
- O-030 `f_find`：`strstr` 二进制截断与空指针比较
- O-034 `f_write`：单次 `fwrite` 不处理短写
- O-041 `swap`：负 `size` 使 `write_size` 下溢越界读

---

### O-001 f_read：整文件常驻改为流式读取
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 流式读取
- 现状: `f_read` 按 `tellg` 长度一次性 `is.read(addr,len)`（:119-131），整个文件常驻成员 `addr`；`cat`（:237）、`checksum`（:156）、`compare`（:442）都消费这条全量路径。
- 建议: 新增只读 `ChunkReader`（固定 1 MiB 缓冲顺序读）作为数据通路基元；全量读退化为带 `max_bytes` 上限的特例；`cat/cut/copy/f_find` 只保留"区间/流"用法。
- 方案: 在 `file.h` 增加分块读取类（见片段）；迁移分三步：先加类并写单测，再把 `cat`、`cut` 改为流式（O-021/O-026），最后删除 `f_read` 的整读实现。`algorithm/insert.cpp`、`algorithm/replace.cpp` 的 `f_read` 调用点改用"读入 vector"的重载（O-005）。
```cpp
class ChunkReader {                    // C++11；析构关闭句柄
public:
    ChunkReader(const char* path, size_t chunk = 1u << 20);
    ~ChunkReader();
    // 取下一块只读视图；返回 false = EOF 或错误（错误时 err 有效）
    bool next(const uint8_t** data, size_t* len);
private:
    FILE* fp_;
    std::vector<uint8_t> buf_;
};
```
- 收益: 峰值内存 O(file) → O(1 MiB)；100 MiB 文件常驻堆降 100×；`cat` 首字节延迟从"读完整个文件"降为"读一块"。
- 风险: 中 · 优先级 P0
- 参考: [S02] read(2)；[S15] 系统调用与内存拷贝开销

### O-002 f_read：短读仍按 len 记账
- 目标: `Cfile::f_read` — `src/file/file.cpp:133`
- 层次: I/O 核心 / 短读与 EINTR
- 现状: `is.read(addr,len)` 只调用一次，`if(!is)` 仅打印 `gcount()` 并 `error++`（:133-137），随后仍执行 `addr[len]='\0'; size=len`（:139-140）；短读区间是未初始化堆内存，却被后续消费。
- 建议: 用"读满或遇到 EOF/错误为止"的循环，以累计实际字节数作为唯一长度来源；`size` 只写实际值，真错误返回负码，禁止把未初始化区间当数据。
- 方案: 改写 `f_read` 的读入段（见片段）；`addr[total]='\0'` 只写到实际末尾；`is.bad()` 才视为错误，`eof` 视为正常短读。后续 fd 直读路径（O-007/O-059）统一用 `EINTR` 重试。
```cpp
size_t total = 0;
while (total < len) {
    is.read(this->addr + total, (std::streamsize)(len - total));
    std::streamsize n = is.gcount();
    if (n <= 0) break;                 // EOF 或错误
    total += (size_t)n;
}
this->addr[total] = '\0';
this->size = total;                    // 以实际读到的字节数为准
if (total != len && is.bad()) return -1;
```
- 收益: 消除"短读当全读"的脏数据；错误可返回负码；1 GiB 文件在 100 次信号打断下不再产生随机错判。
- 风险: 中 · 优先级 P0
- 参考: [S02] read(2) 短读/EINTR；[S01] read 返回值语义

### O-003 f_read：逻辑长度与分配容量混用
- 目标: `Cfile::f_read` — `src/file/file.cpp:122`
- 层次: I/O 核心 / 缓冲区记账
- 现状: `allot(len+1)`（:122）把 `CmyMemory::size` 置 `len+1`，随后 `size=len`（:140）改写它；复用判据因此永不成立，重复 `f_read` 每次 `delete_me`+`new[]`（`myMemory.cpp:51,55`）。
- 建议: 把"分配容量"与"有效长度"拆为两个字段（`cap`/`len`），复用时只比较 `cap`，`end()` 基于 `len`；或直接由 `std::vector<uint8_t>` 负责容量。
- 方案: `Cfile` 内新增 `size_t cap`，`f_read` 只写 `cap=len+1; size=len`；`CmyMemory::allot` 判据改 `size==cap`；`end()`（`myMemory.cpp:38`）改用 `size`。迁移先加字段保持旧 `size` 兼容，再替换读路径。
```cpp
struct FileData {          // 容量与长度分离
    std::unique_ptr<uint8_t[]> buf;
    size_t cap{0};         // 分配字节数
    size_t len{0};         // 有效字节数
};
```
- 收益: 同文件重复读的堆分配次数 1→0（复用缓冲）；`end()` 与 `size` 语义一致；内存不变量可断言。
- 风险: 低 · 优先级 P1
- 参考: [S37] 资源所有权与不变量；[S36] C++ 容器

### O-004 f_read：32 位长度截断与回绕
- 目标: `Cfile::f_read` — `src/file/file.cpp:120`
- 层次: I/O 核心 / 大文件与整数边界
- 现状: `size_t len=is.tellg()`（:120）把 64 位 `streamoff` 收进 `size_t`；Win32 `size_t` 为 32 位，>4 GiB 长度被截断，`len+1`（:122）在 `len==SIZE_MAX` 时回绕使 `allot` 失败。
- 建议: 长度一律用 `uint64_t` 承载；入口处显式检查 `off<0` 与 `off>SIZE_MAX-1` 并返回 `too_large`；`allot` 之前先判回绕，禁止 `len+1` 直接相加。
- 方案: 新增 `Result<uint64_t> file_length(path)`；`f_read` 只接受 `len <= SIZE_MAX-1`；32 位构建显式拒绝超限文件并给出可读错误，而不是静默读半截。
```cpp
std::streamoff off = is.tellg();
if (off < 0) return -1;                               // tellg 失败
if ((uint64_t)off > (uint64_t)SIZE_MAX - 1) return -2; // 32 位构建拒绝
size_t len = (size_t)off;
```
- 收益: 大文件从"静默截断/莫名失败"变为确定失败；`len+1` 回绕点消除；长度上限可写单测。
- 风险: 中 · 优先级 P1
- 参考: [S38] 整数溢出；[S02] lseek/tell 语义

### O-005 f_read：裸 addr 所有权改为值类型
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 缓冲区所有权
- 现状: `f_read` 把结果写进继承的成员 `addr/size`（`myMemory.h:20-21`），调用方拿裸指针；`f_find`（:297）、`cat`（:241）、`checksum`（:158）直接索引 `addr`，下一次 `f_read` 即释放旧缓冲。
- 建议: 提供"返回值拥有数据"的接口（`read_file() -> std::vector<uint8_t>`/`unique_ptr`）；成员缓冲只保留给需要复用的兼容路径，调用方不再保存跨调用指针。
- 方案: 新增 `int f_read(const char* path, std::vector<uint8_t>* out)`；旧签名保留为 thin wrapper 并把数据拷入 `addr`（标 deprecated）。迁移顺序：先改 `cat`（:237）、`cut`（:249）、`compare`（:442-443）与 `algorithm/*` 的调用点，再删旧路径。
```cpp
// C++11；返回值明确"谁拥有数据"，无跨调用指针
int read_file(const char* path, std::vector<uint8_t>* out,
              uint64_t max_bytes = (uint64_t)1 << 34);
```
- 收益: 悬垂指针类缺陷归零；缓冲生命周期与文件一一对应；单测可直接断言内容与长度。
- 风险: 低 · 优先级 P1
- 参考: [S37] RAII 与所有权；[S36] C++ 容器

### O-006 f_read：来源路径与失败态未记账
- 目标: `Cfile::f_read` — `src/file/file.cpp:117`
- 层次: I/O 核心 / 状态记账
- 现状: `f_read` 打开失败直接 `return -1`（:117），不更新 `size`、不失效 `addr`，旧文件内容仍在缓冲；它也不记录来源路径，`f_find` 只能用 `this->f_name!=f_name`（:299）猜缓存归属。
- 建议: `f_read` 入口统一"失效旧状态 + 记录来源路径"，成功时原子更新 `source_path/size/buf`；失败时清空三者，禁止调用方读到上一文件的数据。
- 方案: 引入 `std::string source_path`（与 CLI 语义的 `f_name` 分开）；`f_read` 首行调 `invalidate()`；写入顺序 `buf → size → source_path`，失败路径调用同一 `invalidate()`；`f_find` 的命中判断改用它。
- 收益: 去掉"靠内容比较猜缓存"的分支；失败后行为可预测；空文件重复读（O-033）一并消失。
- 风险: 低 · 优先级 P2
- 参考: [S37] 类不变量；[S38] 使用未初始化/悬垂数据

### O-007 f_read：双 seek 改 pread
- 目标: `Cfile::f_read` — `src/file/file.cpp:130`
- 层次: I/O 核心 / 系统调用
- 现状: 取长度已 `seekg(0,end)`（:119），读前再 `seekg(0,beg)`（:130），一次全量读共 2 次定位 + 1 次读；`fstream` 每次定位都是一次 `lseek`，且读偏移只能随文件位置顺序推进，无法并发读同一句柄。
- 建议: 区间/绝对偏移读取改用 `pread`（POSIX）或 `ReadFile + OVERLAPPED.Offset`（Windows），一次调用携带绝对偏移，多个线程可共享同一 fd 而不争文件位置。
- 方案: 抽 `ssize_t read_at(int fd, void* buf, size_t len, uint64_t off)`；`f_read` 走 `read_at(fd,buf,len,0)`，`cat` 区间读走 `read_at(fd,buf,len,start)`（O-022）；Windows 用 `OVERLAPPED.Offset/OffsetHigh` 填 64 位偏移。
```cpp
ssize_t n;
do { n = pread(fd, buf, len, (off_t)off); } while (n < 0 && errno == EINTR);
if (n < 0) return -1;
// Windows: OVERLAPPED ov{}; ov.Offset/OffsetHigh = 64 位偏移；ReadFile(h, buf, len, NULL, &ov)
```
- 收益: 每次全量读少 2 次 `lseek`；区间读只读所需字节；并发读同一文件无需加锁。
- 风险: 低 · 优先级 P1
- 参考: [S02] pread(2)；[S15] 系统调用开销

### O-008 f_read：tellg 与 read 之间文件变化
- 目标: `Cfile::f_read` — `src/file/file.cpp:119`
- 层次: I/O 核心 / 长度一致性
- 现状: 长度由一次 `seekg(0,end)`/`tellg` 采样（:119-120），随后 `is.read(len)`（:131）；文件若在两次调用之间被追加或截断，追加部分被静默丢弃、截断部分得到短读（又落回 O-002 的记账缺陷），调用方无从得知。
- 建议: 读完以实际字节数为准，并返回"实际长度 vs 采样长度是否一致"；对长度敏感的命令（`cut`/`copy`/`compare`）以实际长度为准。
- 方案: `f_read` 返回 `{status, len_sampled, len_read}`；`len_read != len_sampled` 时记 `warn` 并让 `copy/cut` 按 `len_read` 输出；流式路径天然无此问题。
- 收益: 变化中的文件不再被误判为"读到完整内容"；日志可定位"读取期间文件被改动"。
- 风险: 低 · 优先级 P2
- 参考: [S02] read 与文件长度语义；[S01]

### O-009 f_read：读缓冲未按页对齐
- 目标: `Cfile::f_read` — `src/file/file.cpp:122`
- 层次: I/O 核心 / 内存对齐
- 现状: `allot` 用 `new char[size]`（`myMemory.cpp:55`），只保证 `alignof(max_align_t)`；接 `O_DIRECT`/`sendfile`/`mmap` 时要求缓冲地址按逻辑块（512/4096）对齐，当前不满足。
- 建议: 为直接 I/O/mmap 路径单独分配页对齐缓冲（`posix_memalign`/`_aligned_malloc`），普通路径维持 `new[]`；对齐要求写进接口契约而非隐含。
- 方案: 新增 `AlignedBuffer(size, align=4096)` RAII 类型；`f_read` 保持普通分配，新增 `read_direct()` 使用对齐缓冲；Windows 用 `_aligned_malloc/_aligned_free`，Linux 用 `posix_memalign/free`。
```cpp
#if WINDOWS_OS
void* p = _aligned_malloc(n, 4096);   // 释放必须用 _aligned_free
#else
void* p = nullptr;
if (posix_memalign(&p, 4096, n) != 0) return -1;
#endif
```
- 收益: 让零拷贝/直接 I/O 路径可行；对齐缓冲可被 `madvise`/`mmap` 复用；避免运行期一次整段拷贝。
- 风险: 低 · 优先级 P2
- 参考: [S02] O_DIRECT 对齐要求；[S35] 内存对齐与带宽

### O-010 f_read：error 计数无消费方且走 stdout
- 目标: `Cfile::f_read` — `src/file/file.cpp:136`
- 层次: I/O 核心 / 错误计数
- 现状: 失败只做 `this->error++`（:136）并向 stdout 打印无换行信息（:135）；`error` 字段（`object.h:187`）无消费方，`deal_cmd` 不检查，`f_read` 仍 `return 0`（:143）。
- 建议: 删除计数式错误处理，改为返回负码/`Result`；诊断走 stderr 并带 `path/offset/errno`；`checksum`（:156）/`crc`（:178）等调用方必须检查返回值。
- 方案: `f_read` 返回 `Status`（沿用参考实现 `fs_core.h` 的 `Err` 枚举）；`error` 字段仅保留兼容；迁移时把 `checksum`、`crc`、`cat` 的返回值透传改为 `Status`，并让 `do_action` 的 `set_main_ret` 使用真实状态（返回码语义归 P5 统一）。
- 收益: I/O 失败可被上层观测；错误日志可定位到偏移；`error` 死字段可清理。
- 风险: 低 · 优先级 P2
- 参考: [S37] 错误处理；[S01] errno 语义

### O-011 f_read：内部指针迫使调用方再拷贝
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 内存峰值
- 现状: 数据放在成员 `addr`，调用方若需要"自己的副本"必须再 `memcpy` 一次；`different`（:470-471）同时构造 `left/right` 两个 `Cfile`，两份整文件常驻；`checksum`（:158）在整读后逐字节访问成员缓冲，读取与消费无法重叠。
- 建议: 只读消费者用 `const` 视图（指针+长度）传递，不做快照；需要长期持有数据的调用方用 `std::vector` 移动语义接管，避免二次拷贝。
- 方案: 定义 `struct BytesView { const uint8_t* p; size_t n; };`，`f_read` 提供 `view()`；`Cdisplay::display`（`display.h:41`）改吃 `BytesView`；跨调用持有数据时显式调 `to_owned()`。
```cpp
struct BytesView { const uint8_t* p; size_t n; };
BytesView Cfile::view() const { return BytesView{ (const uint8_t*)addr, size }; }
```
- 收益: 只读路径拷贝 1→0 次；`f_read`→`display` 不再生成临时副本；大文件场景少一次 O(file) `memcpy`。
- 风险: 低 · 优先级 P2
- 参考: [S15] 内存拷贝开销；[S35] 内存带宽

### O-012 f_append：忽略流状态失败报成功
- 目标: `Cfile::f_append` — `src/file/file.cpp:63`
- 层次: I/O 核心 / 错误传播
- 现状: `f_append` 只检查入参非空（:65），`ap_fs << ap_str`（:72）后不判流状态、不看 `open` 是否成功、丢弃 `close` 返回值（:73），恒 `return 0`；`main.cpp:53`、`class.cpp:65` 依赖它成功。
- 建议: 逐层检查 `open`/`write`/`close`：任一步失败返回负码，并让调用方（`Cmain::create_main_cmd`，`src/main/main.cpp:53`）处理；`close` 失败视为写失败。
- 方案: 改用 `FILE*` + `fwrite` + `fclose` 三步检查；先修底层 `f_append`，再逐个调用点确认返回码（`main.cpp:53`、`class.cpp:65/72`、`code.cpp:72/79/88/120-203`）。
```cpp
int Cfile::f_append(const char* filename, const void* data, size_t len)
{
    FILE* fp = fopen(filename, "ab");
    if (!fp) return -1;                       // ENOENT/EACCES
    size_t n = fwrite(data, 1, len, fp);
    int rc = (n == len) ? 0 : -1;             // 短写即错误
    if (fclose(fp) != 0 && rc == 0) rc = -1;  // 刷盘失败在 close 暴露
    return rc;
}
```
- 收益: 追加失败从"静默 0"变为可观测负码；ENOSPC/只读盘/权限错误不再丢内容；调用方可重试或报错。
- 风险: 低 · 优先级 P0
- 参考: [S01] write/close 返回值；[S37] 错误传播

### O-013 f_append：文本模式 CRLF 转换
- 目标: `Cfile::f_append` — `src/file/file.cpp:69`
- 层次: I/O 核心 / 文本模式与编码
- 现状: `ap_fs.open(filename, in|out|app)`（:69）未带 `std::fstream::binary`，MSVC 按文本模式打开，`'\n'` 被写成 `"\r\n"`；Linux 无翻译，两平台字节不同，`checksum`（:152）也随之不同。
- 建议: 追加一律二进制模式打开；若确实需要平台换行，由调用方在数据里显式写 `"\r\n"`，I/O 层不做隐式转换。
- 方案: 模式串加 `std::fstream::binary`（见片段）；单测断言"写入 `"a\nb"`（3 字节）后 `f_size` == 3"，Windows/Linux 两平台一致。
```cpp
this->ap_fs.open(filename,
                 std::fstream::in | std::fstream::out |
                 std::fstream::app | std::fstream::binary);
// 断言：写 "a\nb" 后文件字节数为 3，Windows 与 Linux 一致
```
- 收益: 跨平台字节一致；`checksum`/`crc`/`md5` 结果不再随平台变化；追加文件可用 byte-diff 对拍。
- 风险: 低 · 优先级 P1
- 参考: [S03] Windows CRT 文本模式；[S04] 文件即字节流

### O-014 f_append：operator<< 遇 NUL 截断
- 目标: `Cfile::f_append` — `src/file/file.cpp:72`
- 层次: I/O 核心 / 二进制安全
- 现状: `this->ap_fs << ap_str`（:72）把 `char*` 当 C 字符串：遇 `'\0'` 截断且走格式化路径；6 个重载（:63/77/83/89/286/292）都只传 `char*/string`，没有"指针+长度"入口。
- 建议: 追加接口改为"指针+长度"（`const void* data, size_t len`），内部用 `write()`；原 `char*` 重载保留为 `strlen` 包装并注明"文本专用"。
- 方案: 新增 `int f_append(const char* path, const void* data, size_t len)`；旧重载转调新接口并标 deprecated；`main.cpp:53` 等文本调用点无需改动。
```cpp
int Cfile::f_append(char* filename, const void* data, size_t len); // 二进制安全
int Cfile::f_append(char* ap_str) {                                // 旧语义保留
    return this->f_append(this->f_name.c_str(), ap_str, strlen(ap_str));
}
```
- 收益: 支持二进制追加（日志头、CRC 块）；NUL 不再截断；追加接口与 `f_write` 对齐（O-035）。
- 风险: 低 · 优先级 P1
- 参考: [S04] 字节流含 NUL；[S37] 接口收敛

### O-015 f_append：6 个重载收敛与空指针
- 目标: `Cfile::f_append` — `src/file/file.cpp:79`
- 层次: I/O 核心 / 接口收敛
- 现状: 6 个重载（:63/77/83/89/286/292）各自复制校验且不一致：`f_append(string*,string*)`（:79）与 `f_append(string*)`（:292）直接解引用指针，传 `nullptr` 即崩。
- 建议: 收敛为一个实现 + 若干 `inline` 适配；所有重载先做空指针/空串检查，禁止解引用未校验指针。
- 方案: 私有 `append_impl(const char* path, const void* data, size_t len)`；公开重载全部转调并加 `if(!p) return -1;`；用长度表达内容，消除 6 份重复分支。调用点集中在 `main.cpp`/`class.cpp`/`code.cpp`，签名不变不影响它们。
```cpp
int Cfile::f_append(string* filename, string* ap_str)
{
    if (!filename || !ap_str) return -1;          // 先判空，再解引用
    return this->append_impl(filename->c_str(), ap_str->data(), ap_str->size());
}
```
- 收益: 6 个入口收敛为 1 个实现；空指针崩溃点清零；新增追加能力只改一处。
- 风险: 低 · 优先级 P1
- 参考: [S37] 接口最小化；[S38] 空指针解引用

### O-016 f_append：ap_fs 成员句柄生命周期
- 目标: `Cfile::f_append` — `src/file/file.cpp:67`
- 层次: I/O 核心 / 句柄生命周期
- 现状: `ap_fs` 是类成员（`file.h:16`），`f_append` 打开后立刻 `close`（:73），而 `create()`（:398/:404）也复用同一个 `ap_fs`；`fstream` 已打开时再 `open` 会失败，两处都不检查，`create` 静默失败。
- 建议: 每个操作使用独立 RAII 句柄，不共享成员流；若必须复用，`open` 前先 `close` 并检查 `is_open()`。
- 方案: 删除 `ap_fs` 的跨方法复用，`f_append`/`create` 各自局部句柄；析构中的 `close`（:41）随之简化。迁移前确认 `ap_fs` 只出现在 `file.cpp:41,67,69,72,73,398,404` 六处（已核）。
```cpp
class AppendSink {                 // 一个操作一个句柄
public:
    explicit AppendSink(const char* path);   // open 失败即 !ok()
    ~AppendSink();                            // 析构 close 并检查
    bool ok() const;
    bool write(const void* data, size_t len);
};
```
- 收益: 消除 `create`/`f_append` 互踩；句柄泄漏与关闭失败可检测；两方法并发调用不再共享可变状态。
- 风险: 低 · 优先级 P1
- 参考: [S37] RAII；[S03] 文件共享模式

### O-017 f_append：close 失败吞掉 ENOSPC
- 目标: `Cfile::f_append` — `src/file/file.cpp:73`
- 层次: I/O 核心 / 部分写
- 现状: `this->ap_fs.close()`（:73）返回值被丢弃；`fstream::close` 会刷新内部缓冲，磁盘满（ENOSPC）或配额超限时错误只在 `close` 暴露，当前代码已 `return 0`（:74），数据丢失且调用方无感。
- 建议: `close` 失败按写失败处理并返回负码；需要"已落盘"语义的调用方再显式刷盘（持久性协议归 P3，本区只保证不吞错）。
- 方案: `f_append` 返回 `rc = write_ok && close_ok ? 0 : -1`；`create`（:393-406）同样在返回前关闭流并检查；把"是否需要刷盘"做成显式参数，而非依赖 `close` 隐式完成。
- 收益: ENOSPC 类失败从静默变为可观测；追加文件结尾完整性可断言；避免"返回 0 但内容少一截"。
- 风险: 低 · 优先级 P2
- 参考: [S01] fclose/fflush 语义；[S38] 未检查返回值

### O-018 f_size()：size-1 off-by-one
- 目标: `Cfile::f_size` — `src/file/file.cpp:109`
- 层次: I/O 核心 / 长度语义
- 现状: `f_size()` 返回 `this->size-1`（:109），但 `f_read` 后 `size=len`（:140）已不含 NUL，`f_size(char*)`（:96）也返回 `len`——两个 API 同一文件差 1；空文件还重新 open（:110-111）。
- 建议: "文件字节数"只由一处给出：`f_size()` 返回有效长度 `size`，需要"缓冲容量"用独立访问器；空文件返回 0 而不是重新 open。
- 方案: 修正 `f_size()`（见片段）；配合 O-003 的 cap/len 拆分；`f_size(char*)` 改为调用 `file_length()`（O-019）；补 0 字节/1 字节/含 NUL 三种边界单测。`do_action` 的 `size` 分支（:653）同步改。
```cpp
size_t Cfile::f_size()                        // 与 f_read 的 size 语义一致
{
    if (this->addr != nullptr) return this->size;   // f_read 后 size == 有效字节数
    if (this->f_name.empty()) return 0;
    return file_length(this->f_name.c_str());
}
```
- 收益: 消除 off-by-one；`cut`/`copy`/`compare` 边界不再依赖"哪个 f_size"；空文件不触发多余 open。
- 风险: 低 · 优先级 P0
- 参考: [S38] off-by-one；[S37] 单一不变量

### O-019 f_size：按路径重复打开取长度
- 目标: `Cfile::f_size` — `src/file/file.cpp:96`
- 层次: I/O 核心 / 重复打开
- 现状: `f_size(char*)` 用 `std::ifstream` 打开文件再 `seekg(0,end)`/`tellg`（:98-102）；`compare` 先两侧各调一次（:437-438），又构造 `Cfile` 各读一遍（:442-443），同路径被打开 2–4 次。
- 建议: 长度与内容从同一句柄取：`open` 一次后取长度，后续读取复用该句柄；跨方法参数从"路径"改为"句柄"。
- 方案: 抽 `FileHandle`（`open_read`/`size`/`read_at`，参考实现 `doc/file/file-class/refsrc/fs_core.h:88-125`）；`f_size(path)` 变成 `open_read(path).size()` 的快捷方式；`compare` 改用两个 `FileHandle`（O-039）。
```cpp
Result<uint64_t> file_size(const std::string& path) {
    auto h = FileHandle::open_read(path);      // 一次 open
    if (!h.ok()) return h.status();
    return h.value().size();                   // 同一句柄取长度
}
```
- 收益: `compare` 每次少 2 次 open + 2 次 close；`f_size`↔`f_read` 的打开往返归零；长度与内容出自同一 fd，无中间态不一致。
- 风险: 低 · 优先级 P1
- 参考: [S02] fstat/GetFileSizeEx；[S15] 系统调用开销

### O-020 f_size：不可 seek 输入返回巨大值
- 目标: `Cfile::f_size` — `src/file/file.cpp:101`
- 层次: I/O 核心 / 非常规文件
- 现状: 管道/FIFO/字符设备上 `seekg(0,end)` 失败，`tellg()` 返回 `-1`，赋给 `size_t`（:101）变成 `SIZE_MAX` 并被当长度返回（:104）；`compare`（:439）两侧都失败时会得到"尺寸相等"的假象。
- 建议: 检查 `tellg()<0` 并区分"不可 seek"与"IO 错误"；`f_size` 返回 `Result<uint64_t>`，不可 seek 输入要求调用方走流式路径。
- 方案: 见片段；Windows 用 `GetFileSizeEx`（对管道失败）返回明确错误；`compare` 不再用 `f_size` 的哨兵值判断相等。
```cpp
std::streamoff off = is.tellg();
if (off < 0) return -1;                 // 不可 seek / 系统错误，不再转 SIZE_MAX
size_t len = (size_t)off;
```
- 收益: 管道/设备输入不再返回 `SIZE_MAX`；`compare` 不会把两个失败当相等；错误可分类。
- 风险: 低 · 优先级 P2
- 参考: [S02] lseek 失败语义；[S01]

### O-021 cat：区间 end 错用 addr+size
- 目标: `Cfile::cat` — `src/file/file.cpp:239`
- 层次: I/O 核心 / 区间语义
- 现状: `size = this->size - start`（:239）在 `start>size` 时下溢为巨大值；`display(addr+start, addr+size,t)`（:241）把 `size` 当结束偏移，越界读。
- 建议: 先把 `start/size` 规范化为 `[start, start+len)`（`len` 为长度），`start>size` 直接返回错误；`display` 接口改为 `(p, len, t)`，不再用结束指针表达长度。
- 方案: 重写区间裁剪（见片段）；`Cdisplay::display` 增加长度重载，旧 `(start,end)` 保留为 wrapper；同步改 `do_action` 的 `read`/`cat` 两处调用（:641-642）。
```cpp
if (start > this->size) return -1;                       // 不再下溢
uint64_t len = (size == (size_t)-1)
             ? (uint64_t)this->size - start
             : (uint64_t)size;
if (len > (uint64_t)this->size - start) len = (uint64_t)this->size - start;
return Cdisplay::display((const uint8_t*)(this->addr + start), (size_t)len, t);
```
- 收益: `cat f 1000 10`（文件 100 字节）从"越界读直到崩溃"变为明确报错；`start>0` 显示区间正确；长度参数不再与 `end` 混用。
- 风险: 低 · 优先级 P0
- 参考: [S01] 区间语义；[S38] 无符号下溢

### O-022 cat：整文件读入只为显示区间
- 目标: `Cfile::cat` — `src/file/file.cpp:237`
- 层次: I/O 核心 / 流式读取
- 现状: `cat` 第一步 `if(0!=this->f_read()) return -1;`（:237）把整个文件读入内存，只为显示 `[start,size)` 区间；`cat big.bin 0 64` 也要为 4 GiB 文件分配 4 GiB 堆，且显示前必须等整文件读完。
- 建议: 用 `pread` 只读请求区间（有长度时），或流式分块输出；`cat` 默认全文件行为改为边读边写，不再要求常驻。
- 方案: `cat(start,size,t)` 走 `read_at(fd, buf, chunk, start+off)` 循环，每块直接输出后复用缓冲；`size==-1` 时用 `file_length` 求终点；Windows 用 `OVERLAPPED.Offset`（复用 O-007 的 `read_at`）。
```cpp
uint64_t total = (size == (size_t)-1) ? file_length(path) - start : (uint64_t)size;
std::vector<uint8_t> buf(1u << 20);
for (uint64_t off = 0; off < total; ) {                 // 只驻留 1 MiB
    size_t n = (size_t)std::min<uint64_t>(buf.size(), total - off);
    if (read_at(fd, buf.data(), n, (uint64_t)start + off) != (ssize_t)n) return -1;
    show(buf.data(), n, t);                              // display 的输出适配器
    off += n;
}
```
- 收益: `cat big.bin 0 64` 峰值内存 4 GiB→1 MiB；首字节延迟 O(file)→O(1 块)；显示不再等待整读。
- 风险: 中 · 优先级 P1
- 参考: [S02] pread(2)；[S16] 真实 I/O 尺寸分布

### O-023 cat：string 模式忽略 end 与 NUL
- 目标: `Cfile::cat` — `src/file/file.cpp:241`
- 层次: I/O 核心 / 二进制输出与编码
- 现状: `DisplayType::string` 实现是 `std::cout << (char*)start`（`display.cpp:113`），忽略传入 `end`：第一个 `'\0'` 即输出终点，含 NUL 二进制被截断；Windows 控制台按本地代码页处理非 ASCII。
- 建议: string 模式按长度 `fwrite`，不依赖 NUL 终止；Windows 用 `_setmode(_fileno(stdout), _O_BINARY)` 切二进制模式，保证字节原样输出。
- 方案: `display(p,len,t)` 的 string 分支用 `std::cout.write((const char*)p, len)`；入口处把 stdout 置二进制（Windows）；非文本数据建议默认 `hex`（O-024），不猜编码。
```cpp
#if WINDOWS_OS
_setmode(_fileno(stdout), _O_BINARY);   // 禁止 CRLF 翻译与代码页转换
#endif
std::cout.write(reinterpret_cast<const char*>(p), (std::streamsize)len);
```
- 收益: 含 NUL 的 1 MiB 二进制 `cat` 输出字节数与文件一致（可 `cmp` 对拍）；Windows/Linux 输出相同；本地代码页不再改写字节。
- 风险: 低 · 优先级 P1
- 参考: [S03] 控制台模式与代码页；[S04] 字节流

### O-024 cat：hex 显示路径逐字节 O(n²)
- 目标: `Cfile::cat` — `src/file/file.cpp:241`
- 层次: I/O 核心 / 显示数据通路
- 现状: `display.cpp:115-116` 的 hex 分支对每字节调用一次 `display_hex(start, end-start)`：第 1 次印 n 字节、第 2 次 n-1…总输出 O(n²)，1 MiB 文件约 5.5×10¹¹ 字符。
- 建议: 每个区间只调用一次 `display_hex(p, len, ...)`，由它内部按行分块；`hex_offset` 同理，偏移以区间起点为基准累加。
- 方案: 修正 `display.cpp:115-116` 为单次调用；`display_hex` 已有 `size` 参数（`display.h:40`）无需改签名；补单测：16 字节输入应输出 1 行 16 列，而不是 16 行。
```cpp
// display.cpp:115-116 现在每个字节都重印剩余全部内容 -> O(n^2)
if (t == DisplayType::hex)
    Cdisplay::display_hex((char*)start, (size_t)(end - start), false);
```
- 收益: hex 显示输出量 O(n²)→O(n)；1 MiB 文件从"不可完成"变为 64 KiB 输出；CPU 时间与输出量同时线性化。
- 风险: 低 · 优先级 P1
- 参考: [S15] 拷贝/输出开销；[S35] 缓冲与带宽

### O-025 cut：忽略 f_read 失败与符号比较
- 目标: `Cfile::cut` — `src/file/file.cpp:249`
- 层次: I/O 核心 / 参数校验
- 现状: `f_read(f_name)` 返回值被忽略（:249）；`if(start > this->size)`（:251）`long` 与 `size_t` 混比，`start=-1` 变 `SIZE_MAX` 误入越界分支且 `return 0` 假成功（:254）。
- 建议: 检查 `f_read` 返回值；边界比较统一用 `int64_t`/`uint64_t`（负偏移先拒绝）；越界返回负码而不是 0。
- 方案: 见片段；同时删除 `printf(...); return 0;` 的假成功分支（:253-255）；`algorithm/*` 无 `cut` 调用点，改动只影响 `do_action`（:643）。
```cpp
if (0 != this->f_read(f_name)) return -1;       // 先传播读取失败
if (start < 0) return -1;                        // 负偏移显式拒绝
uint64_t total = (uint64_t)this->size;           // 与后续计算同宽度
if ((uint64_t)start > total) return -3;          // 不再 return 0
```
- 收益: 读失败不再产出空/垃圾输出文件；负偏移不再被误判；错误码可区分"参数越界"与"成功 0 字节"。
- 风险: 低 · 优先级 P0
- 参考: [S02] read 返回值；[S38] 有符号/无符号转换

### O-026 cut：整文件常驻改流式区间复制
- 目标: `Cfile::cut` — `src/file/file.cpp:265`
- 层次: I/O 核心 / 流式复制
- 现状: `f_read` 把整个源文件读进 `addr`（:249），`fwrite(this->addr+start,size)`（:265）再整体写出；`copy()`（:278）就是 `cut(f,0,-1,to)`，复制 4 GiB 文件需要 4 GiB 堆加一次整文件拷贝。
- 建议: 改为"读一块写一块"的区间复制，峰值内存固定为块大小；`copy` 与 `cut` 共用 `copy_range(from,offset,len,to)` 基元，读写两侧都用 `write_all`（O-034）。
- 方案: `cut` 只计算规范化的 `offset/len`（O-021 的裁剪逻辑），随后调用 `copy_range`；`copy` 变成 `copy_range(f,0,kAll,to)`（O-028）；`write_all` 见 O-034。
```cpp
int copy_range(const std::string& from, uint64_t off, uint64_t len,
               const std::string& to)
{
    FileHandle src, dst;
    if (!FileHandle::open_read(from, &src).ok()) return -1;
    if (!FileHandle::open_write(to, /*truncate=*/true, &dst).ok()) return -1;
    std::vector<uint8_t> buf(1u << 20);
    for (uint64_t done = 0; done < len; ) {
        size_t n = (size_t)std::min<uint64_t>(buf.size(), len - done);
        if (src.read_at(off + done, buf.data(), n) != (ssize_t)n) return -1;
        if (!dst.write_all(buf.data(), n).ok()) return -1;
        done += n;
    }
    return 0;
}
```
- 收益: `copy`/`cut` 峰值内存 O(file)→1 MiB；大文件复制不再因整文件 malloc 失败；可与零拷贝路径（O-029）共用入口。
- 风险: 低 · 优先级 P1
- 参考: [S02] read/write 循环；[S15] 内存拷贝

### O-027 cut：单次 fwrite 短写与返回截断
- 目标: `Cfile::cut` — `src/file/file.cpp:265`
- 层次: I/O 核心 / 部分写
- 现状: `fwrite`（:265）与 `fclose`（:266）返回值都未检查；`return size`（:268）把结果值当状态码，`long` 转 `int` 时 >2 GiB 区间截断成负数，`do_action`（:643）又把它当成功/失败。
- 建议: 用 `write_all`（循环处理短写）并检查 `fclose`：成功返回 0，失败返回负码；"已复制字节数"通过出参或 `Result<uint64_t>` 返回，不再与状态码混用。
- 方案: `copy_range` 出参加 `uint64_t* copied`；`cut`/`copy` 返回 `int` 状态；调用方（:643/:644）按状态判断。返回值语义统一归 P5，本区先不在新代码里复制旧习惯。
```cpp
uint64_t copied = 0;
if (!write_all(dst, this->addr + start, (size_t)size, &copied).ok()) return -1;
return 0;   // 结果值通过出参 copied 返回
```
- 收益: 短写/ENOSPC 不再静默截断；>2 GiB 复制不再返回负值；返回值与仓库约定（`<0` 失败）一致。
- 风险: 低 · 优先级 P1
- 参考: [S01] fwrite/fclose；[S38] 截断与符号

### O-028 copy：整文件读入内存再写
- 目标: `Cfile::copy` — `src/file/file.cpp:278`
- 层次: I/O 核心 / 内存峰值
- 现状: `copy()` 直接复用 `cut`（:278），`copy(from,to)` 亦然（:283），复制整文件走"整文件读入"路径：文件多大就分配多大堆，读失败时仍会先创建目标文件；复制 8 GiB 文件在 Win32 构建的 4 GiB 地址空间下必然失败。
- 建议: `copy` 单独实现为流式复制（O-026 的 `copy_range`），不经过 `f_read`；大文件复制再选零拷贝（O-029），两条路径共用同一接口。
- 方案: `copy()` → `copy_range(f_name, 0, kAll, s_output_fname)`；`copy(from,to)` 同；先确认源可读再创建目标（目标覆盖/原子性归 P3，本区只保证不整读）。
```cpp
int Cfile::copy(char* from, char* to)
{
    return copy_range(from, 0, kAll, to);   // 流式，不整文件读入
}
```
- 收益: 复制 N 字节文件的峰值内存从 N 降到 1 MiB；大文件复制成功率提升；与 `cut` 共用区间语义。
- 风险: 低 · 优先级 P0
- 参考: [S15] 内存拷贝；[S02] read/write 循环

### O-029 copy：零拷贝系统调用路径
- 目标: `Cfile::copy` — `src/file/file.cpp:281`
- 层次: I/O 核心 / 零拷贝
- 现状: 复制路径没有任何零拷贝原语：Linux 有 `copy_file_range(2)`（内核 4.5+，同文件系统时在内核内复制）可把数据留在内核；Windows 有 `CopyFileExW`/`CopyFile2`；当前实现是"读进用户缓冲再写出"，每块两次数据拷贝、两次系统调用。
- 建议: 先尝试内核复制原语，遇 `EXDEV`/`ENOSYS`/`EOPNOTSUPP`（跨文件系统、旧内核、特殊文件）回退到 O-026 的分块循环。
- 方案: 抽 `copy_fast(from,to)`：Linux `copy_file_range` 循环（带 `EINTR`/`EXDEV` 处理）；Windows `CopyFileExW(..., COPY_FILE_NO_BUFFERING)`；失败统一 fallback 到 `copy_range`；保留开关便于 A/B。
```cpp
#if defined(LINUX_OS)
for (;;) {
    ssize_t n = copy_file_range(sfd, NULL, dfd, NULL, 1u << 20, 0);
    if (n > 0) continue;                 // 继续搬
    if (n == 0) break;                   // EOF
    if (errno == EINTR) continue;
    goto fallback;                       // EXDEV/ENOSYS/EOPNOTSUPP
}
#endif
// Windows: CopyFileExW(from_w, to_w, NULL, NULL, NULL, COPY_FILE_NO_BUFFERING);
```
- 收益: 同文件系统复制省去用户态两次拷贝（约 2× 内存带宽）；1 GiB 复制系统调用次数约为分块方案的一半；跨卷自动回退不回归。
- 风险: 中 · 优先级 P1
- 参考: [S02] copy_file_range(2)；[S03] CopyFileEx/CopyFile2

### O-030 f_find：strstr 二进制截断与空指针比较
- 目标: `Cfile::f_find` — `src/file/file.cpp:299`
- 层次: I/O 核心 / 二进制安全
- 现状: `if(this->size==0||this->f_name!=f_name)`（:299）混用 `std::string` 与 `char*`，`f_name` 为空指针时比较即 UB；`strstr(start,str)`（:307）遇第一个 `'\0'` 停止，二进制搜索漏配。
- 建议: 缓存判断改为"来源路径 + 代次"字段比较（O-006），不再用字符串内容猜；匹配改为"长度受限的字节搜索"接口，`strstr` 只作文本特例。
- 方案: 见片段；搜索域用 `addr`/`size` 显式表达；匹配算法本体归 P4（`memmem`/KMP），本区只定契约：入参带界、结果带长度。
```cpp
char* Cfile::f_find(char* f_name, char* str, char* start)  // 契约修正
{
    if (!f_name || !str) return nullptr;                    // 先判空
    if (this->source_path != f_name) {
        if (0 != this->f_read(f_name)) return nullptr;
    }
    if (!start) start = this->addr;
    if (start < this->addr || start >= this->addr + this->size) return nullptr;
    return find_bytes(start, (size_t)(this->addr + this->size - start),
                      str, strlen(str));                    // 带长度上界
}
```
- 收益: 空指针 UB 消除；二进制文件可正确匹配（先补长度上界，不换算法）；缓存判断不再依赖内容比较。
- 风险: 中 · 优先级 P0
- 参考: [S04] 字节流含 NUL；[S38] 空指针 UB

### O-031 f_find：裸指针返回随 reallot 失效
- 目标: `Cfile::f_find` — `src/file/file.cpp:307`
- 层次: I/O 核心 / 指针生命周期
- 现状: `f_find` 返回 `addr` 内部的原生指针（:307），后续 `f_read` 会 `delete_me()`+`new[]` 使其悬空；`is_exist_func`（:348-353）把上次返回的 `cp` 作下次 `start`。
- 建议: 结果改为"偏移 + 长度"值类型，调用方用偏移重新定位；`start` 入参同样改偏移，杜绝跨缓冲指针。
- 方案: `struct FindResult { bool found; uint64_t offset; size_t len; };`；`f_find(pat, from_offset)` 返回它；`is_exist_func` 用 `offset+len` 递推，删除 `*(cp-1)` 反查（越界读见 O-030 同文件）。
```cpp
struct FindResult { bool found; uint64_t offset; size_t len; };
FindResult find_bytes(BytesView hay, BytesView needle, uint64_t from);
// 调用方：from = r.offset + r.len 继续，不保存任何裸指针
```
- 收益: 悬垂指针类 UB 清零；结果可序列化/跨调用保存；与流式搜索（O-032）天然兼容。
- 风险: 低 · 优先级 P1
- 参考: [S37] 生命周期；[S38] use-after-free

### O-032 f_find：无跨块匹配窗口
- 目标: `Cfile::f_find` — `src/file/file.cpp:297`
- 层次: I/O 核心 / 流式匹配
- 现状: `f_find` 以 `this->addr/this->size` 为搜索域（:299-307），隐含"整个文件已在内存"；一旦按 O-001 改成流式数据通路，跨块模式会被块边界切断——现有实现没有重叠窗口概念，无法直接移植。
- 建议: 流式搜索保留 `pattern_len-1` 字节重叠窗口再读下一块；命中结果用"绝对偏移"表达，保证与整文件搜索一致。
- 方案: `StreamFinder(path, pattern, chunk)`：维护 `buf[chunk+pat_len-1]`，每轮在 `[0,n+overlap)` 内搜索，然后 `memmove` 尾部 `pat_len-1` 字节到头部；大模式（`pat_len>chunk`）退化为整模式缓冲。算法本体归 P4。
```cpp
size_t overlap = pat_len - 1;                  // 跨块模式的最小重叠
memmove(buf, buf + n - overlap, overlap);       // 保留尾部，接下一块
// 下一轮从 overlap 处继续读入；绝对偏移 = base + 命中位置
```
- 收益: 流式搜索与整读结果 100% 一致；峰值内存 O(chunk+pat_len)；大文件搜索不再要求整文件常驻。
- 风险: 中 · 优先级 P1
- 参考: [S02] 分块 read；[S37] 不变量

### O-033 f_find：空文件误判为未读
- 目标: `Cfile::f_find` — `src/file/file.cpp:299`
- 层次: I/O 核心 / 边界状态
- 现状: 缓存判断第一个条件是 `this->size==0`（:299）：空文件读入后 `size` 也是 0，于是每次 `f_find` 都判定"未读"并重新 `f_read`；`is_exist_func` 的循环（:346-362）在空文件上反复 open/close。
- 建议: 用独立的"已读入"标志（或 `source_path` 非空 + `len` 可为 0）表达缓存有效，空文件只读一次；`f_find` 对空文件直接返回"未找到"。
- 方案: 随 O-006 引入 `bool loaded` 与 `source_path`；命中条件改为 `loaded && source_path==f_name`；空文件走 `if (size == 0) return nullptr;` 快速失败。
- 收益: 空文件上的重复 open 次数 N→1；`is_exist_func` 不再空转；"未读入"与"空文件"语义分开。
- 风险: 低 · 优先级 P2
- 参考: [S01] 空文件语义；[S38] 哨兵值误用

### O-034 f_write：单次 fwrite 不处理短写
- 目标: `Cfile::f_write` — `src/file/file.cpp:521`
- 层次: I/O 核心 / 部分写
- 现状: `ret=fwrite(addr,1,size,fp)`（:521）只调用一次，`ret` 直接返回（:523）；`fwrite` 可以短写（信号/ENOSPC/超大请求），短写意味着尾部字节没写盘，但函数把 `ret` 当"已写字节数"返回；`fclose`（:522）错误也丢弃。
- 建议: 用 `write_all` 循环直到写完或出现不可重试错误；成功返回 0、失败返回负码，"已写字节数"作为独立结果；`fclose` 返回值参与判定。
- 方案: 抽 `int write_all(FILE* fp, const void* data, size_t len)`（或直接 `write(2)` + `EINTR` 重试）；`f_write` 各重载统一转调；失败后的半成品清理归 P3 的原子写策略，本区只保证"不静默"。
```cpp
size_t done = 0;
while (done < size) {
    size_t n = fwrite((const char*)addr + done, 1, size - done, fp);
    if (n == 0) { fclose(fp); return -1; }     // 真错误
    done += n;
}
if (fclose(fp) != 0) return -1;                 // 刷盘失败
return 0;
```
- 收益: 短写不再静默；>1 GiB 单次写请求（部分 CRT 上限）不再丢尾；返回值语义与仓库约定一致。
- 风险: 低 · 优先级 P0
- 参考: [S01] fwrite 返回值；[S02] write(2)

### O-035 f_write：三重载收敛为 span+write_all
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`
- 层次: I/O 核心 / 接口收敛
- 现状: `f_write` 3 个重载（:513/:526/:532）接受 `(path,void*,size)`、`(path,start,end)`、`(path)`，均返回 `size_t`；`f_write(path)`（:534）隐式用成员 `addr/size`。
- 建议: 收敛为 `int write_file(const char* path, ByteSpan data)`（返回状态）；批量/区间写用 `ByteRange`（O-036）；隐式"写当前缓冲"功能删除或要求显式传入。
- 方案: 公开接口保留 1 个 + 2 个 thin wrapper（标 deprecated）；实现走 O-034 的 `write_all`；迁移时同步改 `insert.cpp`/`replace.cpp` 的 4 个调用点（已核）。`std::span` 需 C++20，C++11 构建用自建 `ByteSpan`。
```cpp
struct ByteSpan { const uint8_t* p; size_t n; };     // C++17 可用 std::span
int write_file(const char* path, ByteSpan data);      // 0 成功 / <0 失败
```
- 收益: 3 个入口 → 1 个实现；返回值语义统一；隐式"写当前缓冲"的跨文件误写风险消失。
- 风险: 低 · 优先级 P1
- 参考: [S36] std::span（C++20）/string_view；[S37] 接口最小化

### O-036 f_write：指针区间改为 offset/length
- 目标: `Cfile::f_write` — `src/file/file.cpp:526`
- 层次: I/O 核心 / 区间表达
- 现状: `f_write(char*,uint8_t*,uint8_t*)` 用两指针表达 `[start,end)`（:526），`if (end <= start) return -1;`（:528）空区间被拒；指针比较只在同数组内良好定义；`insert.cpp:189` 等三处依赖。
- 建议: 用 `{uint64_t offset, uint64_t length}` 值类型表达区间（`length` 到 EOF 用哨兵常量），与 `cut`/`cat` 的参数对齐；空区间返回成功 0 而不是失败。
- 方案: 定义 `ByteRange`（参考实现 `doc/file/file-class/refsrc/fs_core.h:74-84` 已有 `ByteRange::kAll`）；重载改为 `int f_write(const char* path, ByteSpan data, ByteRange range)`；旧指针版本保留一个周期并转调新接口，同步改 `insert.cpp` 三个调用点。
```cpp
struct ByteRange {
    uint64_t offset{0};
    uint64_t length{0};                    // UINT64_MAX = 到文件末尾
    static constexpr uint64_t kAll = ~(uint64_t)0;
};
```
- 收益: 空区间可表达（0 字节写成功）；跨对象指针比较的 UB 消除；区间参数与 `cut`/`cat` 共用一种类型。
- 风险: 低 · 优先级 P1
- 参考: [S01] 区间语义；[S36] C++ 值类型

### O-037 f_write：fopen 与 fstream 双栈
- 目标: `Cfile::f_write` — `src/file/file.cpp:517`
- 层次: I/O 核心 / I/O 栈一致性
- 现状: 模块内同时用三套 I/O：`std::fstream`（`ap_fs`，:69）、`std::ifstream`（:116）、C `FILE*`（`f_write`/`cut`/`swap`，:517/:258/:609）；缓冲策略、错误码与关闭语义各不相同。
- 建议: 内层统一到一套原语（建议 `open/read/write` 的 fd/handle 薄封装），`fstream` 只保留在需要格式化的文本场景；错误统一成 `Status`。
- 方案: 新建内部 `io::` 命名空间（`read_at/write_all/file_length` 三个函数 + `FileHandle`），`f_write`/`cut`/`copy` 先迁移，`f_read` 随后（O-001/O-007）；`ap_fs` 最后处理（O-016）。`checksum`/`crc` 的整读调用点随之简化。
- 收益: 错误处理与缓冲行为只有一套；跨函数调用不再受 `iostate`/`errno` 语义差异影响；零拷贝/异步特性只加在一个地方。
- 风险: 中 · 优先级 P2
- 参考: [S37] 单一职责；[S15] 缓冲与拷贝次数

### O-038 f_write：缺 pwrite 定位写
- 目标: `Cfile::f_write` — `src/file/file.cpp:532`
- 层次: I/O 核心 / 定位写
- 现状: `f_write` 只能"从 0 覆写"（`fopen("wb")`，:517）或"写当前整缓冲"（:534）；没有 `pwrite` 式的绝对偏移写，也没有"在既有文件中间写入 N 字节"的能力，`swap` 因此被迫用三次 `fwrite` 手工拼（:615-625）。
- 建议: 增加 `write_at(fd, offset, data, len)`（POSIX `pwrite`/Windows `WriteFile + OVERLAPPED`），区间拼接类操作（`swap`、未来的 replace）由它组合。
- 方案: `FileHandle::write_at`（参考实现 `fs_core.h:110`）；`swap` 改为 `write_at(0, 前缀)` + `write_at(start, src)` + `write_at(start+len, 后缀)`；`cut` 的区间复制也可复用（O-026）。
```cpp
ssize_t pw;
do { pw = pwrite(fd, data, len, (off_t)off); } while (pw < 0 && errno == EINTR);
if (pw != (ssize_t)len) return -1;    // 短写即失败
// Windows: OVERLAPPED ov{}; ov.Offset/OffsetHigh; WriteFile(h, data, len, NULL, &ov)
```
- 收益: 中间插入/覆盖写不再需要重写整个文件；`swap` 三次写可变成三次定位写；短写可精确检测。
- 风险: 低 · 优先级 P2
- 参考: [S02] pwrite(2)；[S01]

### O-039 compare：双倍打开与两次整文件读
- 目标: `Cfile::compare` — `src/file/file.cpp:437`
- 层次: I/O 核心 / 重复 I/O
- 现状: `compare` 先 `f_size` 两侧（:437-438）各打开一次，再构造 `Cfile left/right`（:442-443）各 `f_read` 一次——同文件打开 2 次、读 2 遍（尺寸+内容），两侧整文件常驻。
- 建议: 两个 `FileHandle` 各 open 一次：先比尺寸，再按块交替读两侧比较（块大小归 P4 调优，本区只消除重复打开与双份常驻）。
- 方案: 用 O-019 的 `FileHandle`；尺寸不等直接返回"不同"；相等则按 1 MiB 块循环 `read_at` 两侧 `memcmp`，命中差异提前返回；不再构造两个 `Cfile`（构造即 I/O，:33-37）。
```cpp
auto l = FileHandle::open_read(left), r = FileHandle::open_read(right);
if (!l.ok() || !r.ok()) return -1;
if (l.value().size() != r.value().size()) return 1;
std::vector<uint8_t> a(1u << 20), b(1u << 20);
for (uint64_t off = 0; ; off += a.size()) { /* 两块 read_at + memcmp */ }
```
- 收益: 打开次数 4→2；整文件读 2 遍→分块 1 遍；峰值内存 2×file→2 MiB。
- 风险: 低 · 优先级 P1
- 参考: [S15] 系统调用与拷贝；[S02] read

### O-040 compare：构造即读盘且无只读视图
- 目标: `Cfile::compare` — `src/file/file.cpp:442`
- 层次: I/O 核心 / 句柄复用
- 现状: `Cfile left(fname_left)`（:442）依赖构造函数里的 `f_read`（:33-37）：构造比较对象即产生一次完整 I/O + 堆分配，失败无返回值可查，只能构造后看 `left.size`（:445）；`different`（:470）同模式。
- 建议: 构造不做 I/O；改为显式 `open`/`read` 步骤返回状态，对象可移动、可复用句柄；比较/差分共用只读视图。
- 方案: `Cfile` 增加 `static Result<Cfile> open()`；`Cfile(char*)` 隐式读盘标 deprecated；`compare`/`different` 改用 `FileHandle`（O-039）。类构造语义变更属 P5，本区只改 `compare` 内部实现，不动头文件签名。
```cpp
FileHandle left;                      // 构造不 I/O
if (auto st = FileHandle::open_read(path, &left); !st.ok()) return -1;
```
- 收益: 比较路径不再有"构造即 I/O"的隐藏成本；失败在构造阶段可返回；`different` 可复用同一模式。
- 风险: 低 · 优先级 P2
- 参考: [S37] RAII 的反例；[S38] 构造失败处理

### O-041 swap：负 size 使 write_size 下溢越界读
- 目标: `Cfile::swap` — `src/file/file.cpp:617`
- 层次: I/O 核心 / 整数边界
- 现状: `write_size = size;`（:617）把 `long` 转 `size_t`：仅 `size==-1` 被特判，其它负值（如 `-5`）使 `write_size` 极大，`fwrite(src.addr,1,write_size,fp)`（:619）越界读。
- 建议: 入口校验 `size <= src.size`、`start+size <= target.size`，负值只允许 `-1`（表示"到 src 末尾"）；偏移统一 `uint64_t`，先把 `size` 规范化为 `src.size` 再参与后续计算。
- 方案: 签名改 `uint64_t start, uint64_t size`（`kAll` 表示到末尾）；规范化后 `src_len=min(size,src.size)`；三写用 `write_all`/`write_at`（O-038）；`set_action_parameter`（:776-785）里 `strtoll` 结果先判 `<0` 再转。
```cpp
uint64_t src_len = (size == kAll) ? src.size : size;
if (src_len > src.size) return -1;                       // 越界读前置拒绝
if (start > target.size || src_len > target.size - start) return -1;
```
- 收益: 负 size/超大 size 的越界读清零；`-1` 语义与 `kAll` 统一；写入长度可断言。
- 风险: 中 · 优先级 P0
- 参考: [S38] 整数转换；[S01] 写入长度语义

### O-042 swap：三写拼接改 writev
- 目标: `Cfile::swap` — `src/file/file.cpp:615`
- 层次: I/O 核心 / 分散写
- 现状: 拼接结果分三次 `fwrite`（:615/:619/:625），三次之间没有错误检查，也没有合并为一次系统调用；三次写共享同一 `FILE*` 缓冲，短写/`fclose` 错误都检测不到。
- 建议: 用 `writev`（POSIX）/分段 `WriteFile`（Windows）一次提交"前缀+替换段+后缀"，或至少三次都用 `write_all` 并逐步检查。
- 方案: POSIX `struct iovec iov[3]` + `writev`（三段远低于 `IOV_MAX`）；Windows 没有通用 `writev`（`WriteFileGather` 需页对齐），按 O-038 的 `write_at` 顺序写并逐段校验。
```cpp
struct iovec iov[3] = {
    { target.addr,                   (size_t)start },
    { src.addr,                      (size_t)src_len },
    { target.addr + start + src_len, (size_t)(target.size - start - src_len) },
};
ssize_t n = writev(fd, iov, 3);      // Windows: 三次 write_at 顺序写
```
- 收益: 三次写合并为 1 次提交（Linux）；前缀/中段/后缀顺序可读；短写可逐段定位。
- 风险: 中 · 优先级 P2
- 参考: [S02] writev(2)；[S01]

### O-043 swap：流式拼接避免两文件常驻
- 目标: `Cfile::swap` — `src/file/file.cpp:602`
- 层次: I/O 核心 / 流式拼接
- 现状: `swap` 在栈上构造 `Cfile src/target`（:599-600）并 `f_read` 两个完整文件（:602-603），写输出时再遍历缓冲；拼接只需"src 全段 + target 后缀"，当前却要两份文件同时常驻。
- 建议: 流式拼接：先写 `target[0,start)`（从 target 句柄分块读），再写 `src` 全段（分块），最后写 `target[start+src_len, )`；任何时刻只驻留 2 块。
- 方案: `swap_stream(src_handle, target_handle, start, src_len, out_handle)`：三段 `copy_range`（O-026）接续写同一输出句柄；无需把两个文件读入内存；尺寸校验沿用 O-041。
- 收益: 峰值内存 `src+target`→2 MiB；两份 1 GiB 文件的拼接可完成；输出首字节延迟降低。
- 风险: 低 · 优先级 P2
- 参考: [S02] 分块读写；[S15] 内存拷贝

### O-044 CfileAllot::fsize：long 宽度上限
- 目标: `CfileAllot::fsize` — `src/file/fileAllot.cpp:115`
- 层次: I/O 核心 / 大文件与 64 位定位
- 现状: `fsize` 用 `fseek(SEEK_END)+ftell`（:117-118），返回 `size_t` 但内部是 `long`；Windows 的 `long` 恒 32 位，>2 GiB 时 `ftell` 返回 `-1`，被 `allot` 当 `EOF` 报错（:83）。
- 建议: 用 64 位定位 API：`_fseeki64/_ftelli64`（MSVC）、`fseeko/ftello`（Linux）；返回 `Result<uint64_t>`，失败与"长度 0"可区分。
- 方案: 替换 `fsize` 实现并把返回值类型改为 `uint64_t`（或 `int64_t` + 出参）；`allot(FILE*)` 的 `==EOF` 判据改为检查 `Status`；Linux 32 位构建加 `-D_FILE_OFFSET_BITS=64`。
```cpp
#if WINDOWS_OS
if (_fseeki64(fp, 0, SEEK_END) != 0) return 1;
long long n = _ftelli64(fp);
#else
if (fseeko(fp, 0, SEEK_END) != 0) return 1;
off_t n = ftello(fp);
#endif
if (n < 0) return 1;                      // 失败不再伪装成长度
```
- 收益: Windows 上可处理 >2 GiB 文件；失败与 0 长度可区分；32/64 位构建行为一致。
- 风险: 低 · 优先级 P1
- 参考: [S03] 64 位文件定位 API；[S38] long 宽度

### O-045 CfileAllot::allot：fread 静默截断
- 目标: `CfileAllot::allot` — `src/file/fileAllot.cpp:89`
- 层次: I/O 核心 / 长度一致性
- 现状: `fread(p->start,1,p->file_size,fp)`（:89）只调一次，不比较 `read_size` 与 `file_size`：文件长度变化或读被打断时 `end` 只到 `read_size`（:90），却返回 0。
- 建议: 循环读满 `file_size` 或 EOF；读完比较 `read_size != file_size` 时返回明确错误；失败路径释放缓冲，避免"半读成功"。
- 方案: 见片段；`ferror` 与 `feof` 分开处理；这不是换算法，只是把"一次读"改成"读满 + 校验"。
```cpp
size_t total = 0, want = (size_t)p->file_size;
while (total < want) {
    size_t n = fread(p->start + total, 1, want - total, fp);
    if (n == 0) break;
    total += n;
}
p->read_size = total;
p->end = p->start + total;
if (total != want) { free(p->start); p->clear(); return 3; }   // 不留半读缓冲
```
- 收益: `allot` 成功后 `read_size==file_size` 成为不变量；变化中的文件不再"半读当成功"；`end` 语义可靠。
- 风险: 低 · 优先级 P1
- 参考: [S02] fread 短读；[S01] feof/ferror

### O-046 CfileAllot::allot：不可 seek 无回退
- 目标: `CfileAllot::allot` — `src/file/fileAllot.cpp:79`
- 层次: I/O 核心 / 非常规文件
- 现状: `allot(FILE*)` 先 `fsize`（内部 `fseek(SEEK_END)`，:117）再 `fseek(SEEK_SET)`（:88）；管道/FIFO/字符设备上 `fsize` 得到 `SIZE_MAX` 后被当 `EOF` 判错（:83），没有流式回退。
- 建议: 检测"不可 seek"输入，改用流式读入（读到 EOF，容量按倍增扩容）；返回明确 `unsupported` 或走流式路径，而不是一律判错。
- 方案: `allot(FILE*)` 先尝试 64 位定位；失败则 `while ((n=fread(...)))` 追加到 `std::vector`（2× 扩容），最后移交/保留 vector；`CfileMem` 增加 `bool seekable`。
- 收益: 管道/设备输入可用；无需先知道长度；与普通文件路径共用 `CfileMem`。
- 风险: 中 · 优先级 P2
- 参考: [S02] 非常规文件语义；[S01]

### O-047 CfileAllot：双分配器所有权
- 目标: `CfileAllot` — `src/file/fileAllot.cpp:85`
- 层次: I/O 核心 / 分配器所有权
- 现状: `CfileAllot` 用 `malloc/free`（:85、:59），同包 `CmyMemory` 用 `new char[]/delete[]`（`myMemory.cpp:55,76`）：两套分配器各自记账，移动/拷贝后易 double free 或泄漏。
- 建议: 全包统一到 RAII 容器（`std::vector<uint8_t>`/`std::unique_ptr<uint8_t[]>`）；`CfileMem` 只保留 `start/current/end` 视图语义，不再拥有内存。
- 方案: `CfileMem` 改持有 `std::vector<uint8_t>`，`allot` 用 `reserve/assign`；删除 `freeMe` 手工释放；`Cfile` 侧同样换容器（O-003/O-005）。迁移按"先加容器字段、再改释放、最后删 malloc"三步。
```cpp
struct CfileMem {
    std::vector<uint8_t> data;      // 唯一所有者
    size_t current{0}, read_size{0};
    // start/end 由 data.data()/size() 派生，不再裸存
};
```
- 收益: 两套分配器收敛为 1 套；泄漏/double free 类缺陷消失；异常安全由容器保证。
- 风险: 低 · 优先级 P2
- 参考: [S37] RAII 与所有权；[S38] 内存泄漏

### O-048 CfileAllot::token：strtok 破坏缓冲
- 目标: `CfileAllot::token` — `src/file/fileAllot.cpp:149`
- 层次: I/O 核心 / 二进制安全
- 现状: `token` 用 `strtok(this->file_m.start,delimit)`（:149）原地把分隔符写成 `'\0'`，且依赖 C 字符串：缓冲有 NUL 即在第一个 NUL 截断；`token(delimit)` 还丢弃所有 token（:150-156）。
- 建议: 改为"长度 + 区间"的 tokenizer，不修改输入缓冲；返回 `vector<pair<offset,len>>`，由调用方决定是否转字符串；明确分隔符与是否合并空 token 的规则。
- 方案: `std::vector<Token> tokenize(BytesView in, const char* delims)`；`CfileAllot::token` 保留为 wrapper 并注明"会改写缓冲"的 deprecated；`display`/`token` 的调用方按新返回结构适配。
- 收益: 二进制缓冲不被破坏；UTF-16/NUL 数据可处理；结果可重复使用（不依赖全局 `strtok` 状态）。
- 风险: 低 · 优先级 P2
- 参考: [S04] 字节流含 NUL；[S37] 无副作用接口

### O-049 CfileAllot 与 Cfile 两套全量读并存
- 目标: `CfileAllot::allot` — `src/file/fileAllot.cpp:79`
- 层次: I/O 核心 / 重复实现
- 现状: 包内有两套整文件读入：`Cfile::f_read`（`ifstream`+`new[]`+尾部 NUL，:114）与 `CfileAllot::allot`（`FILE*`+`malloc`+`fread`，`fileAllot.cpp:79`）；长度语义与失败返回都不同。
- 建议: 二者合并为一条数据通路（O-001 的 `read_all()`/`ChunkReader`），`CfileAllot` 只作为内存里的 token/游标视图，不再自己读文件。
- 方案: `CfileAllot` 构造函数改为接收 `BytesView`；文件读取统一走 `read_file()`；删除 `allot(FILE*)/allot(char*)` 中的读盘逻辑，保留一个版本的兼容 wrapper。
- 收益: 包内整读实现 2→1；长度/失败语义统一；后续 mmap/零拷贝只改一处即可同时受益。
- 风险: 低 · 优先级 P2
- 参考: [S37] 单一实现；[S15]

### O-050 mmap：只读大文件映射替代整读
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`（只读消费者 `cat`/`f_find`/`checksum`）
- 层次: I/O 核心 / 内存映射
- 现状: `cat`（:235）、`f_find`（:297）、`checksum`（:152）等只读消费者仍走"`malloc` + read"：内核页缓存中的页被拷到用户堆，峰值内存等于文件大小，且这次 `read` 拷贝按 `S15` 属于纯开销。
- 建议: 对大文件只读场景提供 `mmap`（Linux）/`CreateFileMapping + MapViewOfFile`（Windows）路径：无用户态拷贝、按页惰性加载；写路径仍用 read/write。
- 方案: `MappedFile(path)` RAII（见片段），对外给 `BytesView`；`cat`/`f_find` 等只读消费者优先使用，映射失败自动回退到 `f_read`；`checksum`/`crc` 的吞吐改造归 P4，本区只提供通路。
```cpp
#if WINDOWS_OS
HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
HANDLE m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL);
const uint8_t* p = (const uint8_t*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
#else
int fd = open(path, O_RDONLY);
const uint8_t* p = (const uint8_t*)mmap(NULL, (size_t)len, PROT_READ, MAP_PRIVATE, fd, 0);
#endif
```
- 收益: 大文件只读的峰值 RSS 从 O(file) 降到按页常驻；省去一次内核→用户拷贝；首字节延迟降低（不必读完）。
- 风险: 高 · 优先级 P2
- 参考: [S02] mmap(2)；[S35] 内存带宽；[S03] 文件映射

### O-051 mmap：SIGBUS 与 Windows 映射锁
- 目标: `Cfile::f_read` 的 mmap 替代路径（O-050）— `src/file/file.cpp:114`
- 层次: I/O 核心 / 映射安全
- 现状: 映射期间文件被截断时，访问缺失页触发 `SIGBUS`（Linux）/`EXCEPTION_IN_PAGE_ERROR`（Windows）；Windows 映射句柄未关时文件不可删，而 `rm`/`rn`（:408/:422）未与映射协调。
- 建议: 映射访问必须规避截断风险：映射前记录 `stat` 长度，访问前校验偏移 < 长度；Windows 侧用 `FILE_SHARE_READ|FILE_SHARE_DELETE` 打开并及时 `UnmapViewOfFile`；`rm/rn` 前强制解除所有映射。
- 方案: `MappedFile` 析构保证 `munmap`/`UnmapViewOfFile` + `CloseHandle` 顺序正确；提供 `bool still_valid()`（重新取长度比对）；只在"文件长度稳定"的场景启用映射（开关默认关）。
- 收益: 引入映射后不新增 `SIGBUS`/共享冲突类崩溃；删除/重命名与映射的竞态有明确约定；可安全回退。
- 风险: 高 · 优先级 P2
- 参考: [S02] mmap 与文件截断；[S03] 共享模式与映射

### O-052 mmap：阈值与小文件回退
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 阈值策略
- 现状: 当前只有"整文件读入"一种策略（:119-131），没有文件大小阈值：小文件用 mmap 反而增加 `mmap/munmap` 与缺页开销，大文件用 read 又浪费一次拷贝；切换策略的判据不存在。
- 建议: 以 `file_length` 为判据：`<1 MiB` 走 read，`>=1 MiB` 且只读走 mmap；阈值集中定义，实际值由 P4 基准校准。
- 方案: `BytesView load(path, LoadPolicy)`，策略 `{PreferRead, PreferMap, Auto}`；`Auto` 用阈值；阈值与 `kDefaultChunk`（O-057）放同一头文件，便于统一调整。
- 收益: 小文件不接受映射开销；大文件省一次拷贝；策略可 A/B 切换并测量。
- 风险: 中 · 优先级 P2
- 参考: [S16] 真实文件尺寸分布；[S15] 映射/拷贝开销

### O-053 页缓存提示：fadvise 与顺序扫描标志
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 页缓存提示
- 现状: 顺序整读（:119-131）不向内核声明访问模式：默认 readahead 对小文件可能不足、对一次性大文件读完就把页缓存占满；`checksum`/`cat` 这类一次性消费者之后页缓存无保留价值，却没有 `POSIX_FADV_DONTNEED` 提示。
- 建议: 顺序读前声明 `POSIX_FADV_SEQUENTIAL`（Linux）或 `FILE_FLAG_SEQUENTIAL_SCAN`（Windows `CreateFileW`）；一次性整读完成后 `POSIX_FADV_DONTNEED` 释放页缓存。
- 方案: 在 `FileHandle::open_read` 增加 `AccessPattern {Sequential, Random, Once}`；打开时下发提示；`read_all` 结束按 `Once` 调 `posix_fadvise`（见片段）。
```cpp
#if defined(LINUX_OS)
posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);   // 顺序读，增大预读
// ... 一次性读完成后
posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);     // 释放页缓存
#endif
// Windows: CreateFileW(..., FILE_FLAG_SEQUENTIAL_SCAN, ...)
```
- 收益: 顺序读预读更充分（吞吐可测）；一次性大文件读完后页缓存占用下降；顺序/随机模式可分别调优。
- 风险: 低 · 优先级 P2
- 参考: [S02] posix_fadvise(2)；[S03] FILE_FLAG_SEQUENTIAL_SCAN

### O-054 O_DIRECT：对齐约束与适用面
- 目标: `Cfile::cut`/`Cfile::copy` — `src/file/file.cpp:265`
- 层次: I/O 核心 / 直接 I/O
- 现状: 复制/截取走 `fwrite` 用户缓冲，数据两次经过内核页缓存；对"读一次就丢"的大文件复制（备份介质、跨盘搬运），页缓存没有复用价值却占用内存并增加一次拷贝。
- 建议: 为大顺序复制提供可选 `O_DIRECT`（Linux）/`FILE_FLAG_NO_BUFFERING`（Windows）路径，配合页对齐缓冲（O-009）；默认关闭，仅当 P4 基准证明收益时启用。
- 方案: `CopyOptions{bool direct_io=false;}`；启用时用 `O_DIRECT` 打开两侧、对齐缓冲、长度按 512/4096 对齐，尾块走普通 `write`；不满足对齐条件自动回退。
```cpp
// offset、length、缓冲地址均需按逻辑块（512/4096）对齐
void* buf = nullptr;
posix_memalign(&buf, 4096, 1u << 20);
int fd = open(path, O_RDONLY | O_DIRECT);
// Windows: CreateFileW(..., FILE_FLAG_NO_BUFFERING, ...)，ReadFile 长度需扇区对齐
```
- 收益: 大顺序复制的页缓存占用与一次拷贝可移除（带宽收益需实测）；尾块正确性由回退路径保证。
- 风险: 高 · 优先级 P2
- 参考: [S02] O_DIRECT 对齐；[S14] 块层并行度

### O-055 io_uring：批量提交读请求
- 目标: `Cfile::f_read`（多文件顺序读通路）— `src/file/file.cpp:114`
- 层次: I/O 核心 / 异步 I/O
- 现状: 所有读取都是同步阻塞（`ifstream::read`，:131）；`find_relpace`（:329-336）等场景逐个文件处理，每次 read 都等待完成；没有提交队列/批量能力，SSD 的并行度（`S14`）未被利用。
- 建议: 对"多文件/多块顺序读"场景引入 `io_uring`（Linux 5.1+）批量提交读请求；接口保持"取一块"语义，异步实现作为可选后端，不做全局改写。
- 方案: 抽象 `AsyncReader` 接口（`submit(path/offset/len)`、`wait(n)`）；Linux 用 liburing `IORING_OP_READ` 批量提交，`io_uring_submit` 一次下发 N 个；无 liburing 的构建走同步 fallback。仅用于明确的批量场景（列表遍历、多文件校验）。
```cpp
struct io_uring ring;
io_uring_queue_init(32, &ring, 0);
struct io_uring_sqe* sqe = io_uring_get_sqe(&ring);
io_uring_prep_read(sqe, fd, buf, len, offset);   // 绝对偏移，无 seek
io_uring_submit(&ring);                          // 批量下发
// 完成事件：io_uring_wait_cqe / io_uring_peek_batch_cqe
```
- 收益: 多文件场景的系统调用次数与等待时间可降（吞吐提升依赖队列深度，需实测）；与同步路径共用上层语义。
- 风险: 高 · 优先级 P2
- 参考: [S13] io_uring；[S14] 多队列块层

### O-056 IOCP：Windows overlapped 读
- 目标: `Cfile::f_read`（Windows 多文件读）— `src/file/file.cpp:114`
- 层次: I/O 核心 / Windows 异步 I/O
- 现状: Windows 构建（`file.vcxproj` 定义 `WINDOWS_OS`）下读取仍是同步 `ifstream::read`（:131），无 overlapped I/O；多文件遍历（`find_relpace`，:329）逐文件阻塞。
- 建议: 引入 IOCP 后端：`CreateFileW(..., FILE_FLAG_OVERLAPPED)` + `ReadFile` 投递 + `GetQueuedCompletionStatus` 取完成；实现 O-055 的 `AsyncReader` 接口；与同步路径共用缓冲池。
- 方案: 见片段；完成键携带目标缓冲与回调上下文；错误码 `GetLastError()` 映射到 `Status`（与 O-059 的重试策略统一）。
```cpp
OVERLAPPED ov{};
ov.Offset = (DWORD)(offset & 0xFFFFFFFFu);
ov.OffsetHigh = (DWORD)(offset >> 32);
ReadFile(h, buf, len, NULL, &ov);                 // 立即返回，完成入队 IOCP
GetQueuedCompletionStatus(iocp, &n, &key, &pov, INFINITE);
```
- 收益: Windows 上多文件读取可并行；不再逐文件阻塞等待；与 Linux 后端接口一致。
- 风险: 高 · 优先级 P2
- 参考: [S03] OVERLAPPED/IOCP；[S14]

### O-057 块大小：默认值与自适应
- 目标: `Cfile::f_read` 的块大小 — `src/file/file.cpp:131`（另见 `src/file/fileAllot.cpp:89`）
- 层次: I/O 核心 / 块大小
- 现状: `f_read` 用一次 `is.read(addr,len)` 读整个文件（:131），`fstream` 内部再按约 8 KiB 缓冲拷贝；`CfileAllot` 同样一次大请求（`fileAllot.cpp:89`）；块大小无常量也无 clamp 规则。
- 建议: 统一 `kDefaultChunk = 1 MiB`（与 O-052 阈值同头文件），小文件用 `min(size, kDefaultChunk)` 并 4 KiB 对齐；最优块由 P4 基准确定，本区只定契约与默认值。
- 方案: 见片段；流式读取/复制/校验共用 `chunk_for()`，避免每次调用重新计算；块大小可配置但不散落成魔法数。
```cpp
constexpr size_t kDefaultChunk = 1u << 20;          // 1 MiB
inline size_t chunk_for(uint64_t size) {
    return (size_t)((size < kDefaultChunk) ? size : kDefaultChunk);
}
```
- 收益: 流式路径块大小固定可测量；小文件不浪费缓冲；系统调用次数与内存占用可预测。
- 风险: 低 · 优先级 P2
- 参考: [S16] I/O 尺寸分布；[S02]

### O-058 拷贝次数：stdio 缓冲与用户缓冲
- 目标: `Cfile::f_read` — `src/file/file.cpp:131`
- 层次: I/O 核心 / 拷贝次数
- 现状: `f_read` 经 `std::ifstream` 读入：数据先从内核页缓存拷到 `basic_filebuf` 缓冲，再拷到成员 `addr`（:131）——每字节至少 2 次内存拷贝；若调用方再复制（O-011）则 3 次。`f_write` 侧同样有一次库缓冲再写回。
- 建议: 流式/大文件路径绕过 `iostream` 缓冲，直接用 `read(2)`/`ReadFile` 填充目标缓冲；只读消费者改用映射（O-050），把拷贝次数降到 0–1 次。
- 方案: `read_at()` 直接 `pread`/`ReadFile` 到调用方 `BytesView`；`fstream` 仅保留文本/格式化场景；`f_read` 增加 `read_path=Direct|Stream` 选择。
- 收益: 每字节 2 次拷贝→1 次（`memcpy` 带宽约省一半，按 `S15`）；大文件顺序读吞吐可测提升；每流少 8 KiB 缓冲。
- 风险: 中 · 优先级 P2
- 参考: [S15] 内存拷贝与系统调用；[S35] 带宽

### O-059 统一系统调用重试封装
- 目标: `Cfile::f_read`/`Cfile::f_write`/`Cfile::f_append` — `src/file/file.cpp:131`、`:521`、`:73`
- 层次: I/O 核心 / 系统调用重试
- 现状: `f_read`/`f_write`/`f_append` 各自直接调库函数（:131、:521、:73），没有统一的 `EINTR`/`ERROR_OPERATION_ABORTED` 重试策略；信号打断 `read`/`write` 得到短读或 `-1`。
- 建议: 实现单一重试封装 `retry_eintr(fn)`（POSIX）/等价 Windows 版本，所有系统调用经过它；对不可重试错误（`EBADF`/`ENOSPC`）立即上抛。
- 方案: 模板函数包装 `read/write/open/close`；Windows 把 `ERROR_OPERATION_ABORTED` 视为可重试；记录重试次数便于定位。仅在新的 fd 直通路径（O-007/O-034）使用，`iostream` 路径逐步替换。
```cpp
template <class F>
auto retry_eintr(F&& f) -> decltype(f()) {
    for (;;) {
        auto r = f();
        if (r >= 0) return r;
        if (errno != EINTR) return r;      // 非可重试错误直接返回
    }
}
// Windows: GetLastError() == ERROR_OPERATION_ABORTED 时重试
```
- 收益: 信号频繁环境（定时器/守护进程）下的偶发短读写消除；重试策略集中可测；错误分类一致。
- 风险: 低 · 优先级 P2
- 参考: [S02] EINTR；[S03] ERROR_OPERATION_ABORTED

### O-060 Win32 size_t 与大文件偏移
- 目标: `Cfile::f_read` / `CfileAllot::fsize` — `src/file/file.cpp:120`、`src/file/fileAllot.cpp:118`
- 层次: I/O 核心 / 整数宽度
- 现状: 长度混用 `size_t`（:120）、`long`（`ftell`，`fileAllot.cpp:118`）；Win32 下 `size_t` 与 `long` 均 32 位，`tellg()` 被截断、`ftell` 上限 2 GiB。
- 建议: 文件长度/偏移统一 `uint64_t`；平台层封装 `off_t`/`LARGE_INTEGER`；编译期 `static_assert` 校验假设，32 位构建显式限制或拒绝超限文件。
- 方案: 新增 `using file_size_t = uint64_t;`；所有长度参数替换；Windows 用 `_fseeki64/_ftelli64`、`SetFilePointerEx`；Linux 32 位构建加 `-D_FILE_OFFSET_BITS=64`；`static_assert` 只在 64 位配置成立。
```cpp
static_assert(sizeof(uint64_t) == 8, "");
#if defined(_WIN32) && !defined(_WIN64)
// Win32：所有长度改用 uint64_t，定位必须走 _fseeki64/_ftelli64
#endif
// Linux 32 位构建：-D_FILE_OFFSET_BITS=64
```
- 收益: 大文件长度/偏移不再依赖 `long` 宽度；Win32/x64/Linux 三套构建行为一致；溢出点可静态审计。
- 风险: 低 · 优先级 P2
- 参考: [S38] 整数宽度；[S03] 64 位文件 API；[S01]


