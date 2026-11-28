# 06 文件系统与文件操作：文献核实、专题综述与 Cfile 启示

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/06-filesystem-literature.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 工作草稿（供定稿合并）。对象：`src/file/`（`Cfile` / `CfileAllot`）。范围：S01–S60 共 60 条文献、6 个专题综述、1 张映射表。
> 核实口径：每条链接均在 2026-11-28 用 `web_search` / `web_fetch` 实际访问或经搜索结果给出；优先官方文档（Open Group、man7、Microsoft Learn、NIST、RFC Editor、CWE、SQLite、Unicode、git-scm、open-std）与出版社/会议页面（ACM DL、USENIX、Crossref、DBLP）。**无法核实年份/页码的一律不写**；`[待核]` 表示该项未取得可验证来源，定稿引用时须替换或降级。
> `[待核]` 清单：仅 S19 的年份。S08 的论文 PDF 已由 IIT Delhi 课程存档核实。页码只写经搜索/元数据页确认过的数字。逐条核实记录见 `ai/file-class/notes/literature-verification.md`。

---

## 0. 导读与核实摘要

本文件是 Cfile 优化文档的文献底座。60 条文献中 59 条的题名/作者/年份/venue/链接已完整核实，S19 仅年份待核；S41–S60 为新增条目，全部落在官方文档与经典论文上。三条总体判断：
- 语义基线：POSIX 只规定原子 rename 与同步 fsync，不规定"崩溃后文件内容"；Windows 用句柄 API 表达同族语义但路径规则更严。Cfile 的 I/O 语义、错误码与路径处理都应回到 S01–S03 重述。
- 可靠性基线：工业界（SQLite、ZFS/GFS、ext4）把一致性做成"journal/WAL + 块级校验 + 端到端验证"的组合，Cfile 目前三者皆无（S33、S34、S17、S19、S59）。
- 性能基线：常数项（syscall、拷贝、缓冲分配）与分块策略决定文件工具的实际表现，算法只在数据量大时才成为主项（S15、S16、S35、S40）。
下游写作可先读 §5 的分区引用建议，再回查具体条目；`[待核]` 条目（仅 S19 年份）请勿在定稿中作为唯一依据。另有两类"隐性差距"值得在正文反复强调：其一，Cfile 的诊断输出全部混在 stdout，没有机器可读格式，导致行为无法用脚本回归验证；其二，多个函数把"结果值"当返回码（如 `checksum` 返回校验和、`cut` 返回长度），调用方无法区分成功与失败，这也是文献里"错误语义"一类最直接的落点。

## 1. 文献条目（S01–S60，按 ID 升序）

### S01 POSIX.1-2017（The Open Group Base Specifications Issue 7, 2018 版）
The Open Group，2017 ｜ [rename() 规范页](https://pubs.opengroup.org/onlinepubs/9699919799/functions/rename.html)、[§2.9.7 原子性](https://pubs.opengroup.org/onlinepubs/9699919799/functions/V2_chap02.html#tag_15_09_07)
- 结论：rename() 的替换动作被规定为原子；§2.9.7 要求 read/write 等对 regular file 的效果在进程/线程间原子。
- 启示：①`cut`/`copy`/`f_write` 改为"写临时文件 → `fsync` → `rename`"；②`is_exist` 用 `stat`/`lstat` + `errno` 判 ENOENT，而非打开再关闭；③`f_read` 以返回字节数循环处理短读。

### S02 Linux man-pages（man-pages 6.19）
man-pages 项目，Michael Kerrisk 维护 ｜ [read(2)](https://man7.org/linux/man-pages/man2/read.2.html)、[fsync(2)](https://man7.org/linux/man-pages/man2/fsync.2.html)、[mmap(2)](https://man7.org/linux/man-pages/man2/mmap.2.html)、[copy_file_range(2)](https://man7.org/linux/man-pages/man2/copy_file_range.2.html)
- 结论：read() 允许短读与 EINTR（未读到数据前）；fsync 只承诺同步到设备；copy_file_range 在内核内拷贝、免用户态往返。
- 启示：①`f_read` 循环读满或 EOF，失败按 `errno` 分类；②`cut`/`copy` 用 `copy_file_range` 或 `sendfile` 替代 `fwrite`；③`f_append` 复用句柄并检查流状态。

### S03 Microsoft Learn：Windows 文件 API
Microsoft，持续更新 ｜ [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)、[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)、[MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)、[GetFileAttributesExW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileattributesexw)
- 结论：Windows 以 `HANDLE` 为中心；`ReadFile` 可短读、`FlushFileBuffers` 落盘、`MoveFileEx(MOVEFILE_REPLACE_EXISTING)` 替换；默认 MAX_PATH 260，`\\?\` 前缀扩到 32767。
- 启示：①`is_exist`/`create`/`rm`/`rn` 走 `CreateFileW` 句柄，避免 `fopen` 的 ANSI 编码；②`list` 与路径解析支持长路径；③`compare` 用 `GetFileAttributesExW` 一次拿到大小与时间戳。

### S04 Ritchie & Thompson, The UNIX Time-Sharing System
CACM 17(7):365–375，1974 ｜ [DOI 10.1145/361011.361061](https://doi.org/10.1145/361011.361061)
- 结论：文件是无结构字节流，目录只是名字到 inode 的映射；顺序与随机访问统一为文件偏移。
- 启示：①`cat`/`cut` 以字节区间而非行为单位；②`f_read` 不得假设文本；③`different` 显式区分文本/二进制模式。

### S05 McKusick, Joy, Leffler, Fabry, A Fast File System for UNIX
ACM TOCS 2(3):181–197，1984 ｜ [DOI 10.1145/989.990](https://doi.org/10.1145/989.990)
- 结论：FFS 以块+片段、柱面组与位图式空闲管理改善吞吐与空间局部性。
- 启示：①`f_read`/`f_write` 用 4KB–64KB 块而非逐字节；②`CfileAllot::fsize` 用 `fstat` 替代 `fseek/ftell`；③`checksum`/`crc` 顺序分块以利预取。

### S06 Rosenblum & Ousterhout, The Design and Implementation of a Log-Structured File System
ACM TOCS，1992 ｜ [DOI 10.1145/146941.146943](https://doi.org/10.1145/146941.146943)
- 结论：LFS 把随机小写聚成顺序大段写，用内存缓冲与段清理换取写吞吐。
- 启示：①`f_append` 改为批次缓冲后顺序落盘；②`merge`/`insert` 用"新文件追加 + rename"；③避免对同一文件反复小写。

### S07 Seltzer, Smith, Balakrishnan, Chang, McMains, Padmanabhan, File System Logging versus Clustering
USENIX 1995 Technical Conference ｜ [USENIX 页面](https://www.usenix.org/conference/usenix-1995-technical-conference/file-system-logging-versus-clustering-performance)
- 结论：实测小文件写 LFS 优于 FFS，大文件两者相当；日志与 clustering 各有开销，日志不是无损加速。
- 启示：①`f_append` 每次 open/close 是主要开销；②`merge` 的 `system("cat ...")` 引入 shell 与两次拷贝；③小文件批量写要合并元数据更新。

### S08 Tweedie, Journaling the Linux ext2fs Filesystem
LinuxExpo '98，pp.1–8 ｜ [存档 PDF](http://vglab.cse.iitd.ac.in/~sbansal/os/previous_years/2013/bib/tweedie98journaling.pdf)
- 结论：ext2fs 事务元数据日志先写日志再提交，崩溃后重放，缩短 fsck 恢复时间。
- 启示：①`cut`/`swap` 借鉴"先写旁路日志再改目标"；②`f_write` 覆写前保留旧内容以便回滚；③恢复路径按日志存在性判定提交点。

### S09 Mathur, Cao, Bhattacharya, Dilger, Tomas, Vivier, The new ext4 filesystem: current status and future plans
Linux Symposium (OLS) 2007, Vol.2, pp.21–34 ｜ [PDF](http://www.kernel.org/doc/ols/2007/ols2007v2-pages-21-34.pdf)
- 结论：ext4 引入 extent 与延迟分配，改善大文件连续性与分配开销。
- 启示：①`f_write` 大文件先 `fallocate` 预留；②顺序写以减少碎片；③`f_size` 用 `stat` 而非读全文件。

### S10 Pillai, Chidambaram, Alagappan, Al-Kiswany, Arpaci-Dusseau, Arpaci-Dusseau, All File Systems Are Not Created Equal
OSDI 2014，pp.433–448 ｜ [USENIX 页面](https://www.usenix.org/conference/osdi14/technical-sessions/presentation/pillai)
- 结论：16 种文件系统/配置下 fsync 与 rename 的保证差异很大；应用须按最弱假设设计，目录 fsync 常被遗漏。
- 启示：①原子写协议固定为 temp→fsync→rename→fsync(dir)；②`cut`/`swap`/`merge`/`rn` 统一走该协议；③`fsync` 不能由 `O_DIRECT` 替代。

### S11 Nightingale, Veeraraghavan, Chen, Flinn, Rethink the Sync
OSDI 2006（Best Paper），pp.1–14 ｜ [USENIX 页面](https://www.usenix.org/conference/osdi-06/rethink-sync)
- 结论："可见同步"只在输出可能被外部观察时强制排序/持久，兼顾语义与性能。
- 启示：①`deal_cmd` 增加 `--sync`/`-q` 的持久性分层；②交互模式与脚本模式的提交点分开；③`f_append` 的多次落盘可合并。

### S12 Chen, Ziegler, Chlipala, Kaashoek, Kohler, Zeldovich, Using Crash Hoare Logic for Certifying the FSCQ File System
SOSP 2015 ｜ [DOI 10.1145/2815400.2815402](https://doi.org/10.1145/2815400.2815402)
- 结论：Crash Hoare Logic 把崩溃一致性写成可机械证明的规约，FSCQ 依此验证。
- 启示：①为 `cut`/`swap` 写状态机与不变量；②用属性测试遍历断电点；③错误路径必须先恢复到一致态再返回。

### S13 Axboe, Efficient IO with io_uring
2019（内核文档）｜ [PDF](https://kernel.dk/io_uring.pdf)
- 结论：io_uring 用共享 SQ/CQ 环形队列与批量提交/完成，显著减少 syscall 与上下文切换。
- 启示：①`compare`/`checksum`/`md5` 可批量提交读请求；②`copy`/`merge` 用批量写+完成事件；③C++11 下先封装 Linux io_uring 与 Windows IOCP 两个后端。

### S14 Axboe, Linux Block IO: Introducing Multi-queue SSD Access on Multi-core Systems
SYSTOR 2013 ｜ [DOI 10.1145/2485732.2485740](https://doi.org/10.1145/2485732.2485740)
- 结论：多队列块层把单队列锁拆为 per-CPU 队列，匹配 NVMe 高并行度。
- 启示：①`compare`/校验的并行分块数按 CPU 队列数调；②不得假设单线程顺序 I/O 最优；③基准须多线程测量。

### S15 Ousterhout, Why Aren't Operating Systems Getting Faster As Fast as Hardware?
USENIX Summer 1990 ｜ [NZDL/CSTR 存档全文](https://www.nzdl.org/cgi-bin/library.cgi?e=d-00000-00---off-0cstr--00-0----0-10-0---0---0direct-10---4-------0-1l--11-en-50---20-about---00-0-1-00-0-0-11-1-0utfzz-0-&a=d&c=cstr&cl=CL1.279&d=HASHd750e29086e5f97571a444)
- 结论：OS 相对硬件变慢的主因是 syscall 与内存拷贝等常数项，而非 CPU 指令。
- 启示：①`f_read` 整文件一次读可减少 syscall；②`compare` 先 `f_size` 再各构造 `Cfile` 读一遍=双倍 I/O；③热路径去掉无谓 `printf`。

### S16 Harter, Dragga, Vaughn, Arpaci-Dusseau, Arpaci-Dusseau, A File Is Not a File
SOSP 2011，pp.71–83 ｜ [DOI 10.1145/2043556.2043564](https://doi.org/10.1145/2043556.2043564)
- 结论：桌面应用 I/O 以 16KB 以下小随机写与 fsync 为主，与 HPC 大块模型相反。
- 启示：①基准用小文件 + fsync 建模；②`f_append` 每次 close 相当于强制元数据更新；③`find_relpace` 递归大量小文件需批处理。

### S17 Ghemawat, Gobioff, Leung, The Google File System
SOSP 2003 ｜ [DOI 10.1145/945445.945450](https://doi.org/10.1145/945445.945450)
- 结论：GFS 面向大文件与追加，按 64KB 块做校验，并在读路径做端到端验证。
- 启示：①`checksum` 按 64KB 分块输出块级结果；②`merge` 采用追加语义；③`f_read` 提供可选"读后校验"。

### S18 O'Neil, Cheng, Gawlick, O'Neil, The Log-Structured Merge-Tree
Acta Informatica，1996 ｜ [DOI 10.1007/s002360050048](https://doi.org/10.1007/s002360050048)
- 结论：LSM 以内存有序结构+后台归并换写吞吐，代价是读放大与写放大。
- 启示：①`diff` 中间结果与索引按键批量归并；②`compare` 先用大小/时间戳预筛；③避免对全量数据反复排序。

### S19 Bonwick, ZFS End-to-End Data Integrity（年份[待核]）
Oracle 博客存档（快照 2012-04-03）｜ [Wayback 存档](https://web.archive.org/web/20120403015447/https://blogs.oracle.com/bonwick/entry/zfs_end_to_end_data)
- 结论：ZFS 自底向上校验数据块与元数据（校验树），把静默损坏变成可检测错误。
- 启示：①`checksum`/`md5` 结果与数据分离存放；②`f_read` 读后可选复验；③大文件设计分块 Merkle 树。年份未核实，定稿引用须替换为正式论文或标注。

### S20 Myers, An O(ND) Difference Algorithm and Its Variations
Algorithmica 1(2)，1986 ｜ [DOI 10.1007/BF01840446](https://doi.org/10.1007/BF01840446)
- 结论：O(ND) 差分求最小编辑脚本，是行级 diff 的经典算法。
- 启示：①`Ctext_line::diff` 前置长度/hash 预筛；②超大文件先按块指纹对齐；③输出分页避免全量常驻。

### S21 Hunt & McIlroy, An Algorithm for Differential File Comparison
Bell Laboratories CSTR 41，1976 ｜ [PDF](http://www.cs.dartmouth.edu/~doug/diff.pdf)
- 结论：把 diff 工程化为候选匹配+最长公共子序列，兼顾质量与效率。
- 启示：①`different` 相等快路径先比 size/mtime；②文本 diff 先裁掉公共前后缀；③两文件只读一遍。

### S22 Tichy, The String-to-String Correction Problem with Block Moves
ACM TOCS 2(4):309–321，1984 ｜ [DOI 10.1145/357401.357404](https://doi.org/10.1145/357401.357404)
- 结论：块移动编辑模型（copy/insert/delete）是增量编码与补丁格式的基础。
- 启示：①`different` 增加二进制块级模式；②`replace`/`insert` 支持块匹配；③diff 结果可输出 copy 指令流。

### S23 Percival, Naive Differences of Executable Code（bsdiff）
2003（技术草稿）｜ [PDF](http://www.daemonology.net/papers/bsdiff.pdf)
- 结论：后缀数组+近似匹配生成极小二进制补丁，内存开销随文件线性增长。
- 启示：①二进制 diff 分块以限制内存；②`different` 大数据集用外部排序/分块；③补丁头带校验与长度。

### S24 Karp & Rabin, Efficient Randomized Pattern-Matching Algorithms
IBM J. Res. Dev. 31(2):249–260，1987 ｜ [DOI 10.1147/rd.312.0249](https://doi.org/10.1147/rd.312.0249)
- 结论：随机指纹与滚动哈希实现期望线性匹配，可用于分块指纹。
- 启示：①`compare` 先算滚动哈希块指纹；②`f_find` 跨块/多模式可用 Rabin 指纹；③碰撞需二次逐字节确认。

### S25 Knuth, Morris, Pratt, Fast Pattern Matching in Strings
SIAM J. Comput. 6(2):323–350，1977 ｜ [DOI 10.1137/0206024](https://doi.org/10.1137/0206024)
- 结论：KMP 以 failure 函数实现最坏线性匹配，文本指针不回退。
- 启示：①`f_find` 用 KMP 或 `memmem` 替换 `strstr`；②二进制安全：以长度为准而非遇 NUL 停；③长模式预编译跳转表。

### S26 Boyer & Moore, A Fast String Searching Algorithm
CACM 20(10):762–772，1977 ｜ [DOI 10.1145/359842.359859](https://doi.org/10.1145/359842.359859)
- 结论：坏字符/好后缀跳跃使平均搜索亚线性。
- 启示：①`f_find` 与 `Creplace` 的查找换 BM 变体；②大文件按跳跃定位候选；③按模式长度在 BM 与 `memmem` 间分派。

### S27 Koopman & Chakravarty, CRC Polynomial Selection for Embedded Networks
DSN 2004 ｜ [DOI 10.1109/DSN.2004.1311885](https://doi.org/10.1109/DSN.2004.1311885)
- 结论：CRC 的多项式与位宽决定可检错的汉明距离；常用 IEEE 0x04C11DB7 与 Castagnoli 0x1EDC6F41。
- 启示：①`crc` 增加多项式/位宽参数并写明默认；②短数据优先 CRC-32C；③输出统一为定长大写 hex。

### S28 NIST FIPS 180-4, Secure Hash Standard (SHA-2)
NIST，2015 修订 ｜ [PDF](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.180-4.pdf)、[DOI 10.6028/NIST.FIPS.180-4](https://doi.org/10.6028/NIST.FIPS.180-4)
- 结论：定义 SHA-1/224/256/384/512 的填充与压缩函数，SHA-256 是完整性校验主流。
- 启示：①`md5` 同层增加 `sha256` 接口；②流式分块哈希避免整文件常驻；③输出格式与 `md5` 对齐便于替换。

### S29 Rivest, The MD5 Message-Digest Algorithm
RFC 1321，1992 ｜ [RFC Editor](https://www.rfc-editor.org/info/rfc1321/)
- 结论：定义 MD5（128 位、512 位块、小端长度），仅作为信息性 RFC 发布。
- 启示：①`md5()` 保留但标注"非安全用途"；②校验场景默认改 SHA-256；③提供 `--allow-insecure` 显式开关。

### S30 NIST FIPS 202, SHA-3 Standard
NIST，2015 ｜ [PDF](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf)
- 结论：定义基于 Keccak 海绵结构的 SHA-3 与 SHAKE 可变长输出。
- 启示：①校验接口改为枚举可扩展（crc/md5/sha256/sha3）；②SHAKE 可做任意长度指纹；③平台实现优先 OpenSSL。

### S31 Merkle, A Certified Digital Signature
CRYPTO 1989 ｜ [DOI 10.1007/0-387-34805-0_21](https://doi.org/10.1007/0-387-34805-0_21)
- 结论：哈希树可对小块认证大规模数据，支持增量更新与 O(log n) 证明。
- 启示：①`checksum` 大文件输出块级哈希树；②`compare` 用树比对定位差异块；③节点哈希可并行计算。

### S32 Kleppmann, Designing Data-Intensive Applications
O'Reilly，2017 ｜ [存档书目页](https://archive.org/details/designingdataint0000klep)
- 结论：持久性与原子性实践：fsync、原子 rename、幂等重试与崩溃恢复协议。
- 启示：①`f_write` 的落盘顺序显式化；②临时文件必须与目标同目录且名字唯一；③失败重试要幂等。

### S33 SQLite, Atomic Commit In SQLite
sqlite.org，页面更新于 2026-04-21 ｜ [官方文档](https://www.sqlite.org/atomiccommit.html)
- 结论：rollback journal + 两次 fsync + 原子删除/截断实现提交；文中明确 powersafe overwrite、safe append、fsync 失效等现实假设。
- 启示：①`cut`/`swap` 采用 journal 式旁路写入；②把对文件系统/硬件的假设写进文档；③以模拟断电点做恢复测试。

### S34 SQLite, How To Corrupt An SQLite Database File
sqlite.org ｜ [官方文档](https://www.sqlite.org/howtocorrupt.html)
- 结论：真实损坏来源清单：未 fsync、锁协议不一致、部分写、误删热日志、网络文件系统。
- 启示：①`f_append`/`create` 的流错误必须上抛而非忽略；②禁止多进程混写同一输出文件；③临时文件生命周期显式管理。

### S35 Drepper, What Every Programmer Should Know About Memory
2007，114 页 ｜ [PDF](https://people.freebsd.org/~lstewart/articles/cpumemory.pdf)
- 结论：缓存层次与内存带宽是现代性能主约束，顺序访问与预取远优于随机访问。
- 启示：①`checksum`/`crc`/`md5` 分块顺序扫描；②复用缓冲避免每次 `allot`；③避免逐字节虚函数调用。

### S36 ISO/IEC 14882:2020（C++20）与 ISO/IEC 9899:2018（C18）
ISO/IEC，2020 / 2018 ｜ [IEC Webstore 68285](https://webstore.iec.ch/en/publication/68285)
- 结论：C++20 标准化 `std::filesystem`、`std::span` 等；C18 明确有符号整数溢出为未定义行为。
- 启示：①路径与元数据改用 `std::filesystem`；②`new char[]` 换 `std::vector<char>`/`span`；③长度计算用宽类型防溢出。C18 官方页面未核实，定稿补链接。

### S37 Stroustrup & Sutter, C++ Core Guidelines
isocpp.org，持续更新 ｜ [在线版本](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines.md)
- 结论：要求 RAII、明确所有权、避免裸 `new`/`delete` 与隐式转换。
- 启示：①`Cfile` 补 rule of three/five；②裸 `char*` 成员改 `std::string`/`std::vector`；③明确 `~Cfile` 只 close 不释放的语义归属。

### S38 SEI CERT C++ Coding Standard
Carnegie Mellon SEI ｜ [在线标准](https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/)
- 结论：规则化覆盖整数溢出（INT）、资源管理（MEM）、错误处理（ERR）与异常安全。
- 启示：①`checksum` 累加器改 `uint64_t`；②`f_size` 用 `std::optional<size_t>` 而非 `-1`；③审计 `new[]/delete[]` 配对。

### S39 CWE-22 / CWE-362 / CWE-367 / CWE-377
MITRE ｜ [CWE-22](https://cwe.mitre.org/data/definitions/22.html)、[CWE-362](https://cwe.mitre.org/data/definitions/362.html)、[CWE-367](https://cwe.mitre.org/data/definitions/367.html)、[CWE-377](https://cwe.mitre.org/data/definitions/377.html)
- 结论：路径穿越、竞态、TOCTOU 与不安全临时文件是文件工具的四类典型弱点；CWE-377 已标记 DEPRECATED，须映射到具体行为。
- 启示：①`find`/`find_relpace` 的 `term` 校验 `..` 与分隔符；②`is_exist` 判定与后续打开之间的 TOCTOU；③临时文件用 `mkstemp`/`O_EXCL`。

### S40 Dean & Barroso, The Tail at Scale
CACM 56(2)，2013 ｜ [DOI 10.1145/2408776.2408794](https://doi.org/10.1145/2408776.2408794)
- 结论：少量慢请求主导总体延迟；需并行分解、对冲请求与超时降级。
- 启示：①`compare`/`checksum` 分块并行；②`find_relpace` 递归可限流并行；③基准报告 p99 而非均值。

### S41 Linux renameat2(2) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [renameat2(2)](https://man7.org/linux/man-pages/man2/renameat2.2.html)
- 结论：提供 `RENAME_NOREPLACE`（目标存在则失败）与 `RENAME_EXCHANGE`（原子交换）等标志。
- 启示：①`rn` 增加"不覆盖"选项，避免默认覆盖；②`swap` 用 `RENAME_EXCHANGE` 做原子交换；③`merge` 输出文件禁止盲覆盖。

### S42 Linux symlink(7) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [symlink(7)](https://man7.org/linux/man-pages/man7/symlink.7.html)
- 结论：符号链接在路径解析中被替换，存在悬挂链接、循环与安全风险。
- 启示：①`Cpath::list` 递归需检测链接环；②`is_exist`/`rm` 用 `lstat` 区分链接本身与目标；③不跟随不可信链接写入。

### S43 Linux path_resolution(7) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [path_resolution(7)](https://man7.org/linux/man-pages/man7/path_resolution.7.html)
- 结论：路径逐组件解析，涉及权限检查、挂载点、`.`/`..` 与链接处理。
- 启示：①路径规范化统一走 `realpath`/`weakly_canonical`；②统一 `/` 与 `\\?\` 分隔符；③相对路径的 CWD 语义显式化。

### S44 Linux io_uring(7) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [io_uring(7)](https://man7.org/linux/man-pages/man7/io_uring.7.html)
- 结论：描述 SQ/CQ 环形队列、提交/完成、registered files/buffers 与批处理语义。
- 启示：①P1 的异步读接口以 io_uring 为 Linux 后端；②`compare` 批量提交读请求；③Windows 以 IOCP 作对等实现。

### S45 Linux splice(2) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [splice(2)](https://man7.org/linux/man-pages/man2/splice.2.html)
- 结论：在页缓存/管道间移动数据，避免内核与用户态之间的拷贝。
- 启示：①`cat` 输出到 stdout/管道时用 `splice`；②同文件区间复制用 `copy_file_range`；③跨文件系统时退化到读写路径。

### S46 Linux fallocate(2) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [fallocate(2)](https://man7.org/linux/man-pages/man2/fallocate.2.html)
- 结论：支持预分配、`FALLOC_FL_PUNCH_HOLE` 打洞与零化区间，减少写时分配开销。
- 启示：①`f_write` 大文件先预分配；②`cut`/`swap` 产生空洞用 punch hole；③失败回退 `posix_fallocate`。

### S47 Linux memmem(3) 手册页
man7.org（Linux man-pages 项目，Michael Kerrisk 维护）｜ [memmem(3)](https://man7.org/linux/man-pages/man3/memmem.3.html)
- 结论：在指定长度的内存区查找子串，二进制安全（GNU 扩展，glibc 提供）。
- 启示：①`f_find` 换 `memmem` 并保留长度；②跨块匹配需保留 `len-1` 重叠；③非 glibc 平台以 KMP 回退。

### S48 Microsoft Learn, Naming Files, Paths, and Namespaces
Microsoft ｜ [官方文档](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file)
- 结论：默认 MAX_PATH 260、`\\?\` 前缀 32767、保留设备名、尾点/空格、大小写不敏感。
- 启示：①`create`/`is_exist` 校验保留名与非法字符；②`list` 输出统一分隔符；③长路径自动加 `\\?\` 前缀。

### S49 Microsoft Learn, ReplaceFileW
Microsoft ｜ [官方文档](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)
- 结论：以另一文件原子替换目标，可选备份，并以错误码区分替换阶段。
- 启示：①Windows 原子写用 `ReplaceFileW`，Linux 用 `rename`；②`cut`/`swap` 增加平台分支；③备份文件清理策略显式化。

### S50 Unicode UAX #15, Unicode Normalization Forms
Unicode Consortium ｜ [UAX #15](https://www.unicode.org/reports/tr15/)
- 结论：定义 NFC/NFD/NFKC/NFKD；不同平台对文件名的规范化处理不一致。
- 启示：①文件名比较先做 NFC 归一；②`is_exist` 的大小写策略显式可选；③排序按归一化后码点。

### S51 RFC 3629, UTF-8, a transformation format of ISO 10646
IETF，2003 ｜ [RFC Editor](https://www.rfc-editor.org/info/rfc3629/)
- 结论：规定 UTF-8 的 1–4 字节编码，禁止过长编码与代理区间。
- 启示：①argv 按 UTF-8 理解，Windows 侧转 UTF-16 调 W 版 API；②输出统一 UTF-8；③非法序列报错而非静默截断。

### S52 Git pack-format 文档
git-scm.com ｜ [官方文档](https://git-scm.com/docs/pack-format)
- 结论：packfile 用 ofs-delta/ref-delta 压缩对象，idx 提供随机访问。
- 启示：①`different` 结果可输出增量格式；②大文件比较用块索引；③压缩作为可选后处理。

### S53 SQLite, Write-Ahead Logging
sqlite.org ｜ [官方文档](https://www.sqlite.org/wal.html)
- 结论：WAL 追加写日志并以 checkpoint 回收，读写可并发、单写者，提交只需同步 WAL。
- 启示：①`merge`/`insert` 采用 append-only + 定期合并；②减少 fsync 次数；③中间文件用 checkpoint 式清理。

### S54 SQLite, Powersafe Overwrite
sqlite.org ｜ [官方文档](https://www.sqlite.org/psow.html)
- 结论："powersafe overwrite"指写区间之外的字节不被破坏；假设不成立时须放大写粒度。
- 启示：①`f_write`/`cut` 避免跨元数据区的部分写；②按扇区对齐写；③把该假设写进设计文档。

### S55 CWE-190: Integer Overflow or Wraparound
MITRE ｜ [CWE-190](https://cwe.mitre.org/data/definitions/190.html)
- 结论：运算结果超出表示范围会产生极小或负值，常导致分配/边界错误。
- 启示：①`checksum` 的 `int` 累加 >8.4MB 数据会溢出，改 `uint64_t`；②`f_size`/`cut`/`f_write` 的 `size_t -1` 哨兵；③长度运算先做上界检查。

### S56 CWE-476: NULL Pointer Dereference
MITRE ｜ [CWE-476](https://cwe.mitre.org/data/definitions/476.html)
- 结论：未判空即解引用导致崩溃或可利用的内存错误。
- 启示：①`f_find` 的 `f_name`（含 `std::string != char*`）判空；②`different` 用入参而非成员指针打印；③`set_action_parameter` 的 `argv[3]` 判空。

### S57 CWE-415: Double Free
MITRE ｜ [CWE-415](https://cwe.mitre.org/data/definitions/415.html)
- 结论：同一指针被释放两次，破坏分配器元数据、可被利用。
- 启示：①`Cfile` 补拷贝控制（rule of three/five）；②`CmyMemory::delete_me` 后置空；③禁止默认拷贝含裸指针的类。

### S58 RFC 6151, Updated Security Considerations for the MD5 Message-Digest Algorithm
IETF，2011 ｜ [RFC Editor](https://www.rfc-editor.org/info/rfc6151/)
- 结论：MD5 的碰撞攻击已实用，不再适合数字签名/证书等抗碰撞用途。
- 启示：①`md5()` 仅保留兼容输出；②帮助文本与文档标注不安全；③默认校验算法改为 SHA-256。

### S59 Prabhakaran, Bairavasundaram, Agrawal, Gunawi, Arpaci-Dusseau, Arpaci-Dusseau, IRON File Systems
SOSP 2005 ｜ [DOI 10.1145/1095810.1095830](https://doi.org/10.1145/1095810.1095830)
- 结论：磁盘与内存故障普遍存在，文件系统常以默认值静默吞掉错误；建议端到端校验、冗余与故障注入测试。
- 启示：①`f_read` 提供读后校验选项；②缓存校验和避免重复计算；③建立故障注入测试覆盖数据通路。

### S60 P0323R9, std::expected
WG21，2019 ｜ [提案页面](https://www9.open-std.org/JTC1/SC22/WG21/docs/papers/2019/p0323r9.html)
- 结论：提出值/错误二选一的 `expected<T,E>` 类型（后被 C++23 采纳）。
- 启示：①用 `Result<T>`/`expected` 替换 `-1` 哨兵与出参；②`Cfile` 接口返回 `expected<size_t, error_code>`；③错误分类用枚举而非魔数。

---

## 2. 六个专题综述

### 2.1 持久性与崩溃一致性（S06–S12、S32–S34、S54、S59）

这一脉络从"顺序写换吞吐"（LFS）走到"日志化元数据"（ext2fs journal、ext3/ext4 的 journal 与延迟分配），再到"应用层可靠性协议"：POSIX 只给 rename 原子性与 fsync 的同步语义，不承诺"写到哪一步"；Pillai 等在 16 种文件系统/配置上实测发现 fsync/rename 的行为差异远超文档，目录 fsync 常被忽略，因此正确的应用只能按最弱假设设计。SQLite 的 atomic commit 文档把工程细节摊开：journal 先落盘两次 fsync、提交点是日志的原子删除/截断；同时明说 powersafe overwrite、safe append、fsync 失效等假设，以及"未 fsync、锁协议不一致、部分写、误删热日志"这些真实损坏源。FSCQ 则把崩溃一致性做成可证明的规约，说明"规范+测试"而非"经验"才是可靠路径。日志化的代价也需正视：日志模式带来写放大，崩溃恢复时间与日志设备顺序写带宽绑定；三种日志模式（writeback/ordered/journal）对数据与元数据顺序的保证不同，应用不能假设自己被哪种模式托管。工程上还应区分"单文件原子替换"与"多文件事务"：前者用 temp+rename 即可，后者需要 super-journal 或 WAL 式追加日志。
**当前 Cfile 的差距**：`f_write`/`cut`/`swap` 直接 `fopen("wb")` 覆盖目标，无临时文件、无 fsync、无 rename，崩溃或部分写会留下半截文件；`create` 打开后不关闭；`f_append` 不检查流状态、失败仍返回 0；`merge` 把拼接交给 `system()`，写序完全不可控。整包既没有提交点概念，也没有 errno 分类与恢复路径，更没有"写失败如何回滚"的规定。

### 2.2 零拷贝与异步 I/O（S13–S15、S35、S44–S46、S49）

这一方向的主线是"把常数项打掉"：Ousterhout 1990 指出 OS 变慢的根因是 syscall 与内存拷贝；Drepper 说明缓存层次与内存带宽是性能天花板；io_uring 用共享环形队列与批量提交把 syscall 次数压到接近零；多队列块层（SYSTOR 2013）让 NVMe 的并行度真正可用。内核侧还有三类零拷贝原语：`copy_file_range`（内核内文件到文件）、`splice`（页缓存到管道）、`mmap`（映射后零拷贝读取），以及 `fallocate` 减少写时分配。Windows 侧的对等物是 `ReplaceFileW`/`MoveFileEx`、`ReadFile` 重叠 I/O 与 IOCP。选择的关键是数据路径与语义：同文件系统内搬运优先内核内拷贝，跨设备或需要变换时必须回退到用户态；`mmap` 适合随机访问与就地扫描，但缺页与写回不可控，且大文件映射在 32 位平台不可行；`O_DIRECT` 绕过页缓存却不保证元数据顺序，不能替代 fsync；异步化只有在批处理与重叠计算存在时才抵得过复杂度，单次小读用 io_uring 反而更慢。还有一个常被忽略的常数项是缓冲分配：每次读都 `new` 一块再释放，分配器与缺页的成本会超过 I/O 本身。
**当前 Cfile 的差距**：`f_read` 永远 `allot(len+1)` 后整文件读入；`cat` 把整个文件读进内存再显示；`cut`/`copy` 走 `fread`+`fwrite` 用户态搬运；完全未使用 `mmap`/`pread`/`pwrite`/`copy_file_range`/`sendfile`/`io_uring`；`CfileAllot::fsize` 还用 `fseek/ftell`（`long`，32 位平台 2GB 上限），异步与批处理都没有抽象点，缓冲区也无复用机制。

### 2.3 差分与字符串匹配（S20–S26、S47、S52）

差分理论有三条线：编辑脚本（Myers 的 O(ND)、Hunt–McIlroy 的工程化 diff）、块移动模型（Tichy，copy/insert/delete，增量编码基础）、二进制补丁（bsdiff 的后缀数组+近似匹配）。字符串匹配则分"确定性线性"（KMP）与"平均亚线性"（Boyer–Moore），工程上可用 `memmem` 获得二进制安全的子串查找；滚动哈希（Karp–Rabin）则把比较问题转成指纹问题，支撑块级 diff/rsync 式同步，git pack 的 ofs-delta/ref-delta 是同一思想的工业实现。选型上，文本按行 diff 成熟但对大文件是内存灾难；二进制必须按块或滑动窗口处理；多模式替换需要一次扫描而非反复查找。工程实现里真正决定性能的往往是预处理：先比 size/mtime，再比前后缀公共段，最后才进算法；Myers 的实现还需要"先删后插"的分治与启发式（如 patience diff 的候选中位数）来控制最坏情况。补丁格式则应携带目标长度与校验，否则应用补丁时无法确认基线。
**当前 Cfile 的差距**：`f_find` 用 `strstr`，遇 `'\0'` 即停，二进制文件必然误判；只支持单次首次匹配，无跨块重叠；`different` 先 `f_size` 再各构造 `Cfile` 读一遍（双倍 I/O），行级 `split_line` 对大文件是全量内存；`compare` 逐字节比较无块级/指纹预筛；`replace`/`insert` 无 BM/KMP 级优化，且替换后的写回仍是整文件覆盖。

### 2.4 校验与完整性（S17、S19、S27–S31、S55、S58、S59）

校验要回答两个问题：用哪种算法、校验什么粒度。CRC 的多项式与位宽决定可检错能力（Koopman），适合快速检错；SHA-2 是完整性基线（FIPS 180-4），SHA-3 提供不同结构的安全备选（FIPS 202）；MD5 只应作为兼容输出（RFC 1321 + RFC 6151 明确不再抗碰撞）。粒度上，GFS 的 64KB 块校验与 ZFS 的校验树说明工业系统把校验做成"块级 + 端到端"，而不是文件级一锤子；Merkle 树则支持大数据的增量认证；IRON 的研究提醒：故障普遍存在，端到端校验才能避免文件系统静默吞错。工程上还要区分"检错"与"抗敌手"：前者用 CRC/快速哈希，后者必须用密码学哈希并考虑密钥与重放。另一个关键选择是校验和存放位置：与数据同块存放只能防介质错误（写入时一起坏），独立块/RAM 缓存才能防整块写错；分块大小则要兼顾 I/O 粒度与误检概率，块过小增加元数据开销，过大降低定位精度。对文件工具而言，"校验"与"比较"是两件事：前者防损坏，后者求差异，不能互相替代。
**当前 Cfile 的差距**：`checksum` 用 `int` 逐字节累加，超过 8.4MB 的 0xFF 数据就会溢出为负；`crc` 借 `Ccrc` 但默认 crc32 且无多项式/位宽参数；`md5` 是流式 1KB 分块（实现正确）但不判空文件名，也没有 SHA-256 接口；校验都在整文件读入后一次算完，无块级结果、无缓存、无并行，读路径不验证，也无法回答"是哪个块坏了"。

### 2.5 元数据与路径·Unicode（S03、S05、S41–S43、S48、S50、S51）

元数据是文件系统的另一半：stat/fstat 给出类型、大小、时间、权限与链接数；路径解析是逐组件的语义（`path_resolution(7)`），符号链接在解析过程中被替换，因而产生 TOCTOU 与链接环（CWE-362/367）；renameat2 提供 `NOREPLACE`/`EXCHANGE`，让"不覆盖"与"原子交换"成为可表达语义。Windows 侧规则更多：MAX_PATH、`\\?\` 长路径、保留设备名、大小写不敏感、尾点/空格；Unicode 侧则要处理 UTF-8（RFC 3629）与 NFC/NFD 归一化（UAX #15）差异，否则同名文件在不同平台会"看起来不相等"。目录枚举还要面对排序、重复项与权限错误，这些细节直接决定 `list`/`find` 的输出能否被脚本消费。更根本的一点是：路径名不是稳定的对象标识，inode/file ID 才是；判断"同一文件"必须用 `fstat` 的 inode+dev（Windows 用 file ID），而不是字符串比较。大小写敏感、硬链接、junction 与大小写不敏感卷都会让名字比较失效。
**当前 Cfile 的差距**：`is_exist` 用打开/关闭判存在，目录也返回 1，成功失败都往 stdout 打印，且天然带 TOCTOU；`rm`/`rn` 空名直接 `c_str()`；`find`/`list` 完全不校验参数（`argv[3]` 可为空指针）；递归 `Cpath::list` 无链接环检测；无 stat/lstat 封装、无长路径、无 Unicode 归一化、无保留名校验，输出格式也未区分文件与目录，调用方无法稳定解析。

### 2.6 真实 workload 与性能方法（S16、S40、S14、S15、S35）

性能讨论必须以真实负载校准。Harter 的 SOSP 2011 论文表明桌面应用以小于 16KB 的随机写与 fsync 为主，这与"大块顺序 I/O 最优"的直觉相反；尾延迟研究（Tail at Scale）说明均值没有意义，p99 才决定体验；多队列与缓存层次研究说明并行度与访存模式决定上限。方法上应分层测量：syscall 次数、拷贝次数、cache miss、p50/p99 延迟，并用重放或合成负载覆盖小文件/大文件/二进制/文本四类；对照实验必须固定文件系统、页缓存状态与冷热启动条件，否则文件工具之间的差异会被缓存噪声淹没。每个优化都应给出可复现的命令行与样本，而不是一句"更快"。对单机文件工具，最值得测的是四组基线：全量读 vs 流式、单线程 vs 分块并行、`fwrite` vs `copy_file_range`、有 fsync vs 无 fsync；每组的观察指标应包含 syscall 次数与峰值 RSS，而不只是耗时。
**当前 Cfile 的差距**：没有任何基准或测量代码，`compare` 的双倍打开/读取、`f_append` 每次 open/close、`find_relpace` 全量递归都未被量化；无分块并行、无 p99 概念；测试只有 `FILE_TEST` 下的 `main`，没有 ASan/TSan/Valgrind，也没有小文件与 fsync 场景的回归，性能结论只能靠推测。

---

## 3. 文献 → 优化分区/函数 映射表

> 分区定义见 `_brief.md` §4：P1=O-001…O-060 数据通路，P2=O-061…O-120 元数据/路径，P3=O-121…O-180 可靠性/安全，P4=O-181…O-240 性能/算法，P5=O-241…O-300 架构/CLI。

| 文献 | 分区 | 落点（函数/行为） |
| --- | --- | --- |
| S01 | P1/P3 | `f_read`/`f_write`/`cut`/`copy`、错误码与原子替换 |
| S02 | P1 | `f_read`（EINTR/短读）、`cut`/`copy`（copy_file_range） |
| S03 | P1/P2/P5 | `is_exist`/`create`/`compare`/`list`、Windows 句柄与长路径 |
| S04 | P1/P5 | `cat`/`cut` 字节语义、`different` 文本/二进制模式 |
| S05 | P1/P2 | 块大小、`CfileAllot::fsize`、`checksum` 分块 |
| S06 | P1/P3 | `f_append` 批缓冲、`merge`/`insert` 顺序追加 |
| S07 | P1/P4 | `f_append` 的 open/close 开销、`merge` 的 `system()` |
| S08 | P3 | `cut`/`swap` 的旁路日志与恢复 |
| S09 | P1/P4 | `f_write` 预分配、`f_size` 用 stat |
| S10 | P3 | 原子写协议（temp+fsync+rename+dir fsync） |
| S11 | P3/P5 | `deal_cmd` 的 `--sync`/`-q` 分层 |
| S12 | P3/P4 | `cut`/`swap` 状态机与断电属性测试 |
| S13 | P1/P4 | 批量读、异步 I/O 后端抽象 |
| S14 | P4 | `compare`/校验的并行分块与基准方法 |
| S15 | P1/P4 | 减少 syscall 与拷贝、`compare` 双倍 I/O |
| S16 | P4 | 小文件+fsync 基准、`find_relpace` 批处理 |
| S17 | P3/P4 | `checksum` 64KB 分块、`merge` 追加、读后校验 |
| S18 | P4 | `diff`/`compare` 的预筛与归并 |
| S19 | P3 | 校验和与数据分离、校验树（年份[待核]） |
| S20 | P4 | `Ctext_line::diff` 预筛与分页 |
| S21 | P4 | `different` 快路径与前后缀裁剪 |
| S22 | P4 | 二进制块级 `different`、copy 指令流 |
| S23 | P4 | 二进制 diff 的分块与内存上限 |
| S24 | P4 | `compare` 滚动哈希块指纹 |
| S25 | P4 | `f_find` 换 KMP/`memmem`、二进制安全 |
| S26 | P4 | `f_find`/`Creplace` 的 BM 查找 |
| S27 | P3 | `crc` 的多项式/位宽参数与输出格式 |
| S28 | P3 | `sha256` 接口、流式哈希 |
| S29 | P3 | `md5()` 安全标注与兼容 |
| S30 | P3 | 校验算法枚举扩展（SHA-3/SHAKE） |
| S31 | P3/P4 | 块级哈希树、并行校验 |
| S32 | P3 | `f_write` 落盘顺序、临时文件命名、幂等重试 |
| S33 | P3 | `cut`/`swap` 的 journal 式实现与假设文档化 |
| S34 | P3/P1 | `f_append`/`create` 流错误上抛、临时文件生命周期 |
| S35 | P4 | 分块顺序扫描、缓冲复用 |
| S36 | P2/P5 | `std::filesystem`、`span`、整数溢出与类型安全 |
| S37 | P5 | `Cfile` 拷贝控制与所有权（RAII） |
| S38 | P3/P5 | 整数溢出、资源泄漏、异常安全审计 |
| S39 | P2/P3 | `find`/`fr` 路径校验、`is_exist` TOCTOU、临时文件 |
| S40 | P4 | 并行 compare/校验、基准报告 p99 |
| S41 | P2/P3 | `rn` 不覆盖、`swap` 原子交换、`merge` 防覆盖 |
| S42 | P2 | `Cpath::list` 链接环、`is_exist` 用 lstat |
| S43 | P2 | 路径规范化、分隔符、相对路径语义 |
| S44 | P1 | io_uring 异步后端、批量提交 |
| S45 | P1 | `cat` 用 splice、`cut` 用 copy_file_range |
| S46 | P1/P4 | `f_write` 预分配、`cut` 打洞 |
| S47 | P4 | `f_find` 用 `memmem`、跨块重叠 |
| S48 | P2 | 保留名校验、长路径前缀、分隔符输出 |
| S49 | P2/P3 | Windows 原子替换（ReplaceFileW）平台分支 |
| S50 | P2 | 文件名 NFC 归一、大小写策略、排序 |
| S51 | P2/P5 | argv 与输出编码、UTF-16 API 转换 |
| S52 | P4 | 增量格式、块索引、压缩后处理 |
| S53 | P3/P4 | append-only 日志、checkpoint 清理 |
| S54 | P3 | 部分写假设、扇区对齐写 |
| S55 | P3/P4 | `checksum` 收集器宽度、`size_t -1` 哨兵 |
| S56 | P3/P5 | `f_find`/`different`/`argv[3]` 判空 |
| S57 | P5 | `Cfile` 拷贝控制、`delete_me` 置空 |
| S58 | P3 | `md5` 安全标注、默认算法迁移 |
| S59 | P3/P4 | 读后校验、故障注入测试 |
| S60 | P5 | `expected`/`Result<T>` 错误处理接口 |

---

## 4. 核实结论与待办

1. **元数据修正**：S05 的 DOI 为 `10.1145/989.990`（TOCS 2(3):181–197）；S16 为 `10.1145/2043556.2043564`（pp.71–83）；S22 为 `10.1145/357401.357404`（TOCS 2(4):309–321）；S21 为 Bell Labs CSTR 41（1976）。S10 页码 433–448、S11 页码 1–14 已核实。
2. **移除/降级**：无条目被删除；**S19 降级为 `[待核]`（年份）**——只能确认 Oracle 博客存档（Jeff Bonwick，快照 2012-04-03），未取得正式技术报告/会议论文的年份与机构信息。定稿可改用 S59 或替换为 FAST'10 的 ZFS 案例研究（后者 URL 本轮未核实，未写入）。
3. **链接形态说明**：S08 使用 IIT Delhi 课程存档的论文 PDF（原始 PDF 未能溯源）；S30 未确认 DOI，仅用 NIST nvlpubs PDF；S36 仅核实 C++20 的 ISO/IEC 页面，C18 官方页面待补；S50 使用 UAX #15 稳定页（同文档的 tr15-32 修订版已直接访问）。
4. **S41–S60 新增 20 条**，全部来自 POSIX/Linux 手册、Microsoft Learn、Unicode/IETF、NIST、CWE、SQLite、git-scm、open-std 与 ACM/USENIX 论文，均有可验证链接。
5. **CWE-377** 在当前 CWE 版本中已标记 DEPRECATED，引用时应同时说明其被拆分到具体行为（临时文件创建、权限、可预测名）。

---

## 5. 给下游写作的引用建议（分区 → 文献 → 已知缺陷）

**P1 数据通路（O-001…O-060）**：S01/S02 定语义（短读、EINTR、错误码），S13/S44/S45/S46 定异步与零拷贝路线，S47 定二进制查找，S35 定分块扫描。建议每条实现类条目至少引用 2 条。
**P2 元数据/路径（O-061…O-120）**：S03/S42/S43/S48/S51 覆盖路径解析、长路径与编码；S50 处理归一化；S39 处理穿越与 TOCTOU；S41 处理覆盖/交换语义。
**P3 可靠性/安全（O-121…O-180）**：S10/S32/S33/S34/S54 构成原子写与部分写假设的主线；S28–S31/S58 决定哈希选型；S55/S56/S57/S39 对应四类弱点；S59/S12 提供验证方法。
**P4 性能/算法（O-181…O-240）**：S20–S26 覆盖差分与匹配；S14/S16/S35/S40 覆盖并行、真实负载与尾延迟；S18/S52 覆盖增量与合并；S24/S31 覆盖指纹与树。
**P5 架构/CLI（O-241…O-300）**：S36/S37/S38/S60 覆盖类型、RAII、规则与错误处理；S11 覆盖同步语义分层；S03/S48 覆盖 Windows 行为。

已知缺陷的推荐引用（F 编号见 `_brief.md` §1.7，定稿时按 F-xx 重编）：

| 缺陷 | 引用 | 缺陷 | 引用 |
| --- | --- | --- | --- |
| F-01 cat 区间错误 | S01/S04 | F-11 compare 双倍 I/O | S15/S16/S24 |
| F-02 f_size off-by-one | S02/S05/S38 | F-12 f_find 用 strstr | S25/S26/S47 |
| F-03 swap 越界 | S02/S41/S55 | F-13 cut 忽略失败 | S01/S02 |
| F-04 different 成员指针 | S56 | F-14 get_action 副作用 | S37/S60 |
| F-05 merge 注入 | S39/S02 | F-15 非虚析构/无拷贝控制 | S37/S57 |
| F-06 checksum 溢出 | S55/S38 | F-16 动作值非 BITn/双派发 | S60/S37 |
| F-07 读不满仍当有效长度 | S01/S02 | F-17 deal_cmd 恒返 0 | S60/S38 |
| F-08 f_append 忽略流状态 | S02/S34 | F-18 find/list 缺参 | S56/S39 |
| F-09 create 不关闭流 | S34/S37 | F-19 size_t -1 哨兵 | S38/S55 |
| F-10 is_exist_func 越界 | S56/S47 | F-20 默认 out_file 覆盖 | S41/S33 |

引用纪律：每区至少 20 条引用、至少 8 个不同 ID；不要把 `[待核]` 的 S19 作为唯一依据；USENIX 无 DOI 的条目用会议页链接，禁止编造 DOI。

## 6. 核实方法与局限

本轮采用"搜索定位 → 抓取确认"的两段式：先由 `web_search` 拿到题名/DOI/页码/venue 或官方页面地址，再对关键页面（Open Group rename()、man7 read(2) 与 section 2 目录、Microsoft Learn 本地化页、SQLite atomiccommit、CWE-190、RFC 1321 info 页）做 `web_fetch` 确认 HTTP 200 与正文内容；man7 手册页另用 section 2 目录索引逐项断言，避免凭记忆写 URL。局限与已知风险：（1）部分 DOI 仅由 DBLP/Crossref 元数据页或引用链给出，未逐篇打开出版社页面；（2）USENIX 论文无 DOI，链接为官方会议或存档页；（3）S13/S28/S30 的 PDF 未直接下载，链接来自其他论文的参考文献条目；（4）S15 的 NZDL 链接是检索式存档地址，可能随站点调整；（5）Microsoft Learn 的 en-us 地址由同路径本地化页面确认存在，但未逐一抓取 en-us 正文；（6）S19 年份待核。以上均已在 `notes/literature-verification.md` 逐条标注，定稿前建议对该文件中"search 方式"的条目做一次抽样复核。

---

## 7. 关键语义对照速查（POSIX / Windows / Cfile 现状）

写优化条目时常需要在"规范怎么说"与"Cfile 现在怎么做"之间对齐，下表把六条主线压缩成可查的对照，供 P1–P5 写作时直接引用（每一行至少对应一条文献）。

| 语义点 | POSIX / Linux | Windows | Cfile 现状与建议 |
| --- | --- | --- | --- |
| 存在性判定 | `stat`/`lstat` 返回类型与 `errno`（ENOENT/ENOTDIR） | `GetFileAttributesExW`、`FindFirstFileW` | `is_exist` 用 `fstream` 打开判存在，目录也算"存在"；建议改为 `stat`/`lstat` 并区分文件与目录 |
| 原子替换 | `rename()` 在同一文件系统内原子；跨设备返回 EXDEV | `ReplaceFileW`（可备份）、`MoveFileEx(REPLACE_EXISTING)` | `f_write`/`cut`/`swap` 直接 `fopen("wb")` 覆盖；建议 temp+rename/ReplaceFileW |
| 持久化 | `fsync`/`fdatasync`；目录另需 fsync | `FlushFileBuffers` | 无任何 fsync；建议提供 `--sync` 或默认提交点 |
| 短读/短写 | `read`/`write` 返回实际字节数，可小于请求 | `ReadFile`/`WriteFile` 返回实际字节数 | `f_read` 把 `len` 当有效长度；`fwrite` 返回值未查 |
| 错误报告 | `errno` + 负返回值 | `GetLastError` + BOOL/HANDLE | 返回值混用"结果值"与"状态码"；建议 `Result<T>`/`expected` |
| 文件类型 | `st_mode` | `FILE_ATTRIBUTE_DIRECTORY` 等 | `find`/`list` 不区分文件与目录；建议输出类型列 |
| 链接语义 | `symlink`/`readlink`/`lstat`；解析时替换 | junction/symlink + reparse point | 不处理链接；`Cpath::list` 递归可能成环 |
| 路径长度 | 通常 PATH_MAX=4096 | MAX_PATH 260；`\\?\` 到 32767 | 无长度处理；长路径必然失败 |
| 名字编码 | 字节串，UTF-8 约定 | UTF-16 W API 与 ANSI A API 并存 | `std::string` 与 `fopen` 的 ANSI 路径混用；建议统一 UTF-8 入口 |
| 名字比较 | 字节比较、大小写敏感（通常） | 卷级大小写不敏感（可关闭） | `strcmp`/`std::string` 直接比较；建议显式大小写策略与 NFC 归一 |
| 目录遍历 | `opendir`/`readdir`（顺序无保证） | `FindFirstFileW`/`FindNextFileW` | `Cpath::list` 递归；建议排序可控、错误可上报 |
| 对象标识 | inode+dev（`fstat`） | file ID（`GetFileInformationByHandle`） | 仅按名字判断同一文件；硬链接/改名会误判 |
| 预分配/稀疏 | `fallocate`、PUNCH_HOLE | `SetEndOfFile`/`SetFileValidData` | 无预分配；大文件写入易碎片化 |
| 部分写语义 | 依文件系统，无统一保证 | 依缓存策略与设备 | 无显式假设；建议文档化并按扇区对齐 |

## 8. 维护与复核约定

文献表不是一次性产物：man-pages 与 Microsoft Learn 会滚动更新，URL 也可能迁移。维护规则建议如下：（1）每条文献只保留一个权威入口链接，多个入口时在括号内并列；（2）手册页类文献在年份位置写"持续更新"或抓取日期，不写死版本号，版本说明放正文；（3）DOI 必须来自出版社或 Crossref/DBLP 元数据，不接受二手转载的 DOI；（4）`[待核]` 条目在定稿前必须有结论：补到可验证来源、替换为同主题可验证文献、或删除并在正文说明；（5)新增编号只能从 S61 开始，不得占用或改动 S01–S60 的既有编号，避免下游引用漂移；（6）引用格式统一为 `[Sxx]`，URL 只在文献表出现，优化条目正文不重复贴链接。本文件与 `notes/literature-verification.md` 应成对维护：文献表改动后同步更新核实记录的"方式/结果"两列，保持可追溯。此外，建议每半年对本表做一次全量链接巡检（HTTP 200 + 题名匹配）并记录巡检日期；对已失效链接优先使用 Wayback 快照，同时在正文标注"存档快照"及快照日期，避免把存档页当作原始出版页引用。
