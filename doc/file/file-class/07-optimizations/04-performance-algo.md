# file-class 优化 P4：性能 / 算法 / 内存 / 测试（O-181…O-240）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/opt-04-performance-algo.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

本区 60 条，覆盖算法选型与复杂度、数据结构与内存布局、缓冲与批处理、校验/比较吞吐、基准方法与测试体系；不涉及安全语义与持久性协议（P3）、逐函数 I/O 通路细节（P1）、目录/路径（P2）、CLI/类结构（P5）。
行号基于 `_brief.md` 核实基线：`Ctext_line::diff`（`src/text/text_line.cpp:116`）、`Cfind::find`（`src/algorithm/find.cpp:21`）、`Creplace::replace`（`src/algorithm/replace.cpp:230`）、`Cinsert::insert`（`src/algorithm/insert.cpp:116`）、`Ccrc::crc32`（`src/math/crc.cpp:574`）、`Cmd5::update`（`src/math/md5.cpp:29`）、`Cfile::compare`（`src/file/file.cpp:435`）。
P0 清单（9 条）：
- O-181 `split_line`：行表 std::list 每行一节点 → 偏移数组
- O-182 `Ctext_line::diff`：O(n×m) 双扫描 → 行哈希索引
- O-190 `Cfind::find`：逐字节朴素匹配 → memmem / BM
- O-191 `Creplace::replace`：O(k²) 找最小地址 → 排序 + 单遍
- O-192 `Object::copy`：逐字节复制 → memcpy / memmove
- O-206 `Cfile::checksum`：整文件驻留 + 逐字节累加 → 分块流式
- O-210 `Ccrc::crc32`：逐位 8 次分支 → 查表 / slicing-by-8
- O-216 `Cfile::compare`：逐字节比较 → 一次 memcmp
- O-220 `Cfile::cut/copy`：整文件读入 + fwrite → copy_file_range
优先级分布：P0 = 9、P1 = 22、P2 = 29；每条均给出可度量的对照口径（吞吐、调用次数、峰值内存或比较次数）。

### O-181 split_line：行表 list 改偏移数组
- 目标: `Ctext_line::split_line` — `src/text/text_line.cpp:91`
- 层次: 行容器 / 内存布局
- 现状: `line_range_list` 是 `std::list<Cline_range>`（`text_line.h:30`），每行一次节点分配；约 80 B/行（48 B 元素 + 16 B 节点 + 分配开销），1000 万行约 0.8 GB，遍历随机访存。
- 建议: 改 `std::vector<LineRef>{uint32_t off,len,number}` 平铺存储，一次 reserve 后顺序填充。
- 方案:
  1. 先用现有 `Ctext_split::line` 扫一遍计行数，`out.reserve(count)`；或按 `(end-start)/64` 预估后单遍 `push_back`。
  2. 接口改 `size_t split_line(char* base, size_t size, std::vector<LineRef>& out)`，`LineRef` 用 32 位偏移（单文件 <4 GB 足够）。
  3. `display`/`diff` 同步改为按 `base+off` 取行，旧 `line_range_list` 退化为兼容 shim。
```cpp
struct LineRef { uint32_t off, len, number; };
size_t split_line(char* base, size_t size, std::vector<LineRef>& out);
```
- 收益: 每行约 80 B → 12 B（约 6.7×），1000 万行 0.8 GB → 约 120 MB；顺序遍历替代链表跳转，diff 外层扫描常数可测下降。
- 风险: 中 · 优先级 P0
- 参考: [S35] 缓存与内存带宽；[S21] 行级 diff 工程实现

### O-182 diff：O(n×m) 双扫描改行哈希索引
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`
- 层次: diff 算法 / 复杂度
- 现状: 128-146 行外层遍历左文件行，131 行对每行完整遍历右文件行表，133 行整行比较；复杂度 O(n×m×L)，两个 10 万行文件最坏约 10^10 次字节比较，无索引与提前终止。
- 建议: 对右文件建 64 位行哈希开放寻址表（冲突再 memcmp），单遍扫左文件，期望 O(n+m)。
- 方案:
  1. `h = FNV-1a(line)`；表容量 `next_pow2(2*m)`，槽存 `{hash, line_index}`，线性探测。
  2. 命中槽位后 `memcmp` 确认；未命中记为差异。
  3. 行哈希可增量计算（去掉/追加行首字节），供后续 Myers 复用。
```cpp
auto table = make_table(2*m);                 // 开放寻址
for (size_t j = 0; j < m; ++j) table.insert(hash_r[j], j);
for (size_t i = 0; i < n; ++i)
    if (!table.contains(hash_l[i], lines_l[i])) report_diff(i);
```
- 收益: 10 万行×10 万行从约 10^10 次比较降到约 2×10^5 次哈希 + 少量 memcmp；判等路径从分钟级降到毫秒级。
- 风险: 低 · 优先级 P0
- 参考: [S21] Hunt–McIlroy；[S20]（哈希索引不等于 LCS）

### O-183 diff：行比较逐字节改 memcmp
- 目标: `Cline_range::compare` — `src/text/text_line.cpp:42`（diff 调用点 133 行）
- 层次: 行级比较
- 现状: 42-52 行先比 `size` 再 `for(i<size)` 逐字节比较，30-40 行另一重载同样逐字节；`diff` 内层每次候选命中都走它，两指针无长度别名信息，编译器难以向量化。
- 建议: 长度不等直接返回 1，相等后用一次 `memcmp` 判定。
- 方案:
  1. 两个重载合并到一个内部函数，先比 `size`，再 `memcmp(this->start, s, n)`。
  2. 保留 `size==0`/空指针返回 -1 的现有约定，语义改动留给 P3。
```cpp
int Cline_range::compare(char* s, char*, size_t n) {
    if (!this->start || !s) return -1;
    if (this->size != n)    return 1;
    return std::memcmp(this->start, s, n) ? 1 : 0;
}
```
- 收益: 单行比较从 L 次分支降到 1 次 memcmp（glibc 每周期 8–32 B）；diff 内层常数下降 3–10×（需目标机实测）。
- 风险: 低 · 优先级 P1
- 参考: [S35]；[S36] `std::span`/`string_view` 依据

### O-184 diff：缺失行级最短编辑脚本
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`
- 层次: diff 语义 / 算法
- 现状: 131-138 行只判"左行是否出现在右文件任意位置"，不算 LCS/编辑距离；无法表达增/删/改语义，重复行只能判存在，输出依赖左文件行序，diff.log 混入右文件也有的上下文。
- 建议: 实现 Myers O(ND) 或 Hunt–Szymanski LCS，输出 hunk（`-`/`+`/上下文）。
- 方案:
  1. 前后缀裁剪切掉公共首尾行（O(1) 起步，常见场景把规模砍到很小）。
  2. 中间段用行哈希索引（O-182）+ Myers 双向搜索求最短编辑脚本。
  3. 中间段过大（>1 MB 行）回退 O(N+M) 哈希近似，避免 O((N+M)D) 内存爆炸。
  4. hunk 文本格式属 P5，本条目只定算法与 `std::vector<EditOp>` 接口。
- 收益: 输出行数从"左文件全部不匹配行"（可到 n）降到编辑距离 D；10 万行改 10 行的场景输出约 20 行。
- 风险: 中 · 优先级 P1
- 参考: [S20] Myers O(ND)；[S21]

### O-185 diff：大文件滚动哈希块匹配
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`（输入由 `Cfile::different` 准备，`file.cpp:476`）
- 层次: 大文件差分 / 分块
- 现状: `different` 无条件 `split_line`（`file.cpp:476-477`）把两文件全文切行，再进 O(n×m) 行匹配；长行/二进制输入行数接近字节数，内存与时间随文件线性放大，未利用"大部分相同"的先验。
- 建议: 先做 rsync 式块匹配（滚动弱校验 + 强哈希表），命中块跳过，只对未命中区间做行级 diff。
- 方案:
  1. 对右文件按固定块（2 KB 起，按文件大小 64 B–16 KB 分档）建 `(weak, strong)` 哈希表。
  2. 弱校验用可滑动更新的 Adler-32/CRC，强校验用 64 位截断哈希。
  3. 左文件逐字节滑动窗口查表，弱命中再验强；未命中区间送 O-182 的行级 diff。
- 收益: 两个 1 GB 文件仅差 1 KB 时，从全文切行 + O(n×m) 降为 O(n) 滚动扫描（约 1–2 GB/s）+ 极少量块比较；内存 O(块数)。
- 风险: 中 · 优先级 P1
- 参考: [S24] Karp–Rabin 滚动哈希；[S22] 块移动/增量编码；[S23]

### O-186 diff：缺二进制差分路径
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`
- 层次: 二进制差分
- 现状: diff 只在行粒度工作（`text_split.cpp:31` 按 `\r`/`\n` 切分），对可执行文件、压缩包等无行结构输入退化为整段比较；没有"旧文件 + 补丁"的紧凑差分包能力。
- 建议: 增加二进制模式：哈希定位相同片段，输出 COPY/RUN/ADD 指令流（bsdiff 思路的简化实现）。
- 方案:
  1. 判定是否文本：采样 64 KB 中 `\0` 比例与平均行长。
  2. 二进制模式复用 O-185 的滚动哈希索引，新文件顺序匹配得 COPY（旧偏移,长度）/RUN/ADD（字面量）指令。
  3. 指令流编码输出到 `diff.log`；文件格式与语义归 P3/P5，本条目只给算法与接口。
```cpp
enum class Op { COPY, ADD, RUN };
struct PatchOp { Op k; uint64_t off, len; };
int diff_binary(const uint8_t* o, size_t on, const uint8_t* n, size_t nn,
                std::vector<PatchOp>& out);
```
- 收益: 旧/新 1 GB 镜像仅差 1 MB 时，补丁从约 1 GB 级降到约 1 MB 级；生成时间 O(n)。
- 风险: 中 · 优先级 P2
- 参考: [S23] bsdiff；[S22]

### O-187 diff：差异日志逐行 fwrite
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:142`
- 层次: 输出 / 缓冲复用
- 现状: 140-145 行每发现一个差异行就 `fwrite(it->start,1,it->size,fp)` 一次，123 行 `fopen(out_file,"wb+")` 未设缓冲；行小且调用密，stdio 函数调用与锁开销占比高。
- 建议: 聚合到 64 KB 用户缓冲后成块写，或 `setvbuf(fp,nullptr,_IOFBF,1<<16)`。
- 方案:
  1. `fopen` 后 `setvbuf`，失败则退回手工缓冲。
  2. 行先写入可复用的 64 KB `std::vector<char>`，满即 `fwrite` 一次，收尾 flush。
  3. 缓冲跨行、跨文件复用，避免每行 new。
- 收益: `fwrite` 调用次数从 O(差异行数) 降到 O(输出字节/64 KB)；10 万差异行约 10 万次 → 几十次。
- 风险: 低 · 优先级 P2
- 参考: [S02] write(2)；[S15]

### O-188 display：逐字符流输出
- 目标: `Ctext_line::display` — `src/text/text_line.cpp:107`（下游 `Cline_range::display` :16）
- 层次: 输出 / 格式化
- 现状: `Cline_range::display` 21-24 行对整行每个字符执行 `std::cout << this->start[n]`，diff 在 143 行对每个差异行调用；每字符一次流插入（状态检查、格式解析），比整块写出慢一个量级。
- 建议: 用 `fwrite(start,1,size,stdout)` 或 `std::cout.write(start,size)` 一次写出整行。
- 方案:
  1. `Cline_range::display()` 取已有 `this->size` 直接 `fwrite` 到 `stdout`。
  2. `Ctext_line::display()` 保留循环，不再逐字符输出。
  3. 统一 `stdout` 通道，避免 `printf` 与 `iostream` 混用造成顺序问题（输出通道规范属 P5）。
- 收益: 单行 N 次 `operator<<` → 1 次 `write`；10 万行 × 80 字符约 800 万次流插入降到 10 万次。
- 风险: 低 · 优先级 P2
- 参考: [S15]

### O-189 line：逐字节扫描行尾
- 目标: `Ctext_split::line` — `src/text/text_split.cpp:22`
- 层次: 行切分 / SIMD 友好
- 现状: 29-50 行 `for(;start<end;start++)` 每字节两个分支判 `'\r'`/`'\n'`；`split_line` 在 99 行逐行循环调用，每行都从行首线性走，纯文本 99% 字节是普通字符却逐字节分支。
- 建议: `memchr(start,'\n',len)` 找行尾，回看前 1 字节是否 `\r`；未命中再 `memchr` 找 `\r`（Mac 行尾）。
- 方案:
  1. `p = memchr(start,'\n',end-start)`；`p` 命中且 `p>start && p[-1]=='\r'` 则行尾含 `\r\n`。
  2. `\n` 未命中时 `memchr(start,'\r',...)` 处理 `\r` 单独行尾。
  3. `number++/end/set_size()` 与返回下一行首的契约保持不变。
- 收益: 行扫描从每字节 2 次比较降到 memchr（SIMD，约 16–32 B/cycle）+ 每行常数；文本切分吞吐 3–10×（需实测）。
- 风险: 低 · 优先级 P2
- 参考: [S35]；[S02] memchr(3)

### O-190 find：朴素匹配改 memmem/BM
- 目标: `Cfind::find` — `src/algorithm/find.cpp:21`
- 层次: 字符串匹配算法
- 现状: 28-43 行单字节循环，失配时 `n += t`（41 行）跳进并 `t=0`，无 memchr 跳过、无失配函数；41 行跳进还会越过重叠起点（source="aab"、target="ab" 时漏掉偏移 1 的匹配）。
- 建议: Linux 用 `memmem`；不可用时用 BM（坏字符 + 好后缀）或 KMP（最坏 O(n) 保证）；C++17 可 `std::boyer_moore_searcher`。
- 方案:
  1. 保持签名与返回语义（1 命中 / 0 未命中 / -1 参数错），只替换实现。
  2. 编译期分派：`memmem` → C++17 `std::search` + BM searcher → 手写 BM（256 项坏字符表）。
  3. 修正 `n += t` 的跳进逻辑，补重叠匹配用例（O-233）。
```cpp
#if LINUX_OS
  void* p = memmem(source, source_size, target, target_size);
  if (!p) return 0; *output = (uint8_t*)p; return 1;
#endif
```
- 收益: memmem 用 SIMD 前缀扫描，典型文本比逐字节循环快 2–10×（需实测）；BM 自然文本亚线性，KMP 保证最坏 O(n+m)。
- 风险: 低 · 优先级 P0
- 参考: [S25] KMP；[S26] BM；[S02] memmem(3)

### O-191 replace：O(k²) 找最小地址
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:230`
- 层次: 替换算法 / 复杂度
- 现状: 252-279 行外层 `for(i<map_total_count)`，内层 254 行重新遍历整张 `map`（256 行还把节点整体拷给局部变量）挑最小地址（259 行）；k 个匹配即 O(k²) 次比较 + 约 k²/2 次 24 B 赋值，而全表已在内存。
- 建议: `analyze` 后按 `address` 排序一次，`replace` 顺序推进 `start/dest`，O(k log k + k)。
- 方案:
  1. 三层容器合并为 `std::vector<CreplaceMap>`（见 O-193），`analyze` 末尾按 `map_total_count` reserve。
  2. `std::sort(map.begin(), map.end(), [](auto&a,auto&b){return a.address<b.address;});`
  3. 顺序遍历：`copy(start,dest,it->address)` → copy 替换数据 → `start = it->address + it->size`；尾部一次 copy。
  4. 断言 `it->address >= start` 检测重叠/重复匹配。
- 收益: 1 万匹配从 1 亿次比较降到 1 万次；100 万匹配从 10^12 降到约 2×10^7（排序），大文件 replace 从分钟级降到秒级。
- 风险: 低 · 优先级 P0
- 参考: [S22]；[S35]

### O-192 copy：逐字节复制改 memcpy
- 目标: `Object::copy` — `src/object/object.cpp:1289`
- 层次: 内存拷贝 / 基础件
- 现状: 1289-1294 行 `for(i<size) dest[i]=source[i];` 逐字节；`Creplace`（`replace.cpp:202`）与 `Cinsert`（`insert.cpp:126-128`）均走它，且为虚函数（`object.h:425`），无向量化保证。
- 建议: 实现改 `memmove`（保守处理重叠），`source_end` 重载换算长度后直传。
- 方案:
  1. `int64_t copy(uint8_t* s,uint8_t* d,int64_t n){ if(n>0) std::memmove(d,s,(size_t)n); return n; }`
  2. 返回值仍为复制字节数，现有调用点依赖该值。
  3. `Creplace`/`Cinsert` 热路径在证明不重叠后直接 `memcpy` 绕过虚调用。
  4. 用 O-233 覆盖 n=0、重叠、自拷贝。
- 收益: 复制吞吐从约 1 B/cycle 级到 memmove 的 16–32 B/cycle（AVX2），replace/insert 整体快 2–5×（复制占比高时）。
- 风险: 低 · 优先级 P0
- 参考: [S35]；[S36]；[S37]

### O-193 analyze：每匹配 3 次 list 分配
- 目标: `Creplace::analyze` — `src/algorithm/replace.cpp:78`
- 层次: 容器 / 内存分配
- 现状: 95、123 行两个 list `push_back`，`analyze` 在 170 行 `build_map` 再 `map.push_back`（140）；每个匹配 3 个 list 节点（约 3×80 B），`location_list`（`replace.h:41`）只写不读。
- 建议: 合并为单个 `std::vector<CreplaceMap>`，按 `find_count` 一次 reserve，删冗余 list。
- 方案:
  1. `analyze(source,size)` 先累加各参数 `find_count`，一次 `map.reserve(total)`。
  2. 匹配循环内直接 `map.push_back({ptr, size, p})`，删除 `location_list`/`location_range_list`（`replace.h:41-42`）。
  3. `build_map` 随之删除；排序见 O-191。
- 收益: 每匹配约 240 B → 24 B；100 万匹配 240 MB → 24 MB；顺序遍历取代链式跳转，后续排序可行。
- 风险: 低 · 优先级 P1
- 参考: [S35]

### O-194 replace：多模式缺 AC 自动机
- 目标: `Creplace::analyze` — `src/algorithm/replace.cpp:148`
- 层次: 多模式匹配
- 现状: 155-162 行对 `parameter_list` 每个参数各调一次 `analyze(source,size,p)`（158 行），每个参数都完整扫一遍 source；p 个模式即 p 遍全文件扫描，重复计算前缀比较。
- 建议: 构建 Aho–Corasick 自动机，一次扫描定位所有模式命中，按模式分组填 map。
- 方案:
  1. 节点含 256 转移、`fail` 指针、模式 id；BFS 建 fail，扫描 O(n + Σ命中)。
  2. 命中按模式 id 取 `CreplaceParameter*`，生成 `CreplaceMap`（结构已带 `p` 指针）。
  3. 单模式（p==1）走 memmem 快路径，避免 AC 常数开销。
```cpp
struct AcNode { int next[256]; int fail; int pat; };
int analyze_multi(const uint8_t* src, size_t n,
                  std::vector<CreplaceParameter*>& ps);
```
- 收益: p 遍全文件扫描降为 1 遍；10 个模式、1 GB 文件约 10 GB 扫描 → 1 GB，p 越大收益越线性。
- 风险: 中 · 优先级 P1
- 参考: [S25]（AC 是多模式 KMP 推广）；[S24]

### O-195 f_find：strstr 处理二进制
- 目标: `Cfile::f_find` — `src/file/file.cpp:297`
- 层次: 查找 / 二进制安全
- 现状: 307 行 `return strstr(start,str)`，遇 `'\0'` 即停（二进制被截断）；`is_exist_func`（341-364）在循环中反复调用，每次都按 C 串语义重新扫描；`strstr` 的 memchr 优化只在 C 串语义下成立。
- 建议: 改 `memmem(addr,size,str,strlen(str))`（Linux）或 `std::search`，调用方按剩余长度传参。
- 方案:
  1. 新增 `char* f_find(char* fname,const char* pat,size_t plen,size_t from)`，内部 `memmem((char*)addr+from, size-from, pat, plen)`。
  2. 旧 `strstr` 版本退化为薄封装（`strlen` 一次）。
  3. `is_exist_func` 改传 `from`，避免每次重算模式长度。
- 收益: 二进制 fixture 中 `\0` 之后的模式可命中（现实现必漏）；大输入下系统 memmem 的 SIMD 前缀扫描通常更快（需实测）。
- 风险: 低 · 优先级 P1
- 参考: [S02] memmem(3)；[S26]

### O-196 replace：两次全量遍历改单遍
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:184`
- 层次: 替换流水线
- 现状: 191 行先 `analyze` 扫一遍 source 收集位置，200-208 行再按位置逐段 `copy` 搬数据；同一 source 读两次（一次找匹配、一次搬字节），大文件两次完整内存流。
- 建议: 单遍替换：先算 `total_allot_size` 一次分配，扫描指针与写指针同步推进。
- 方案:
  1. 命中时 `memcpy(dst, src, hit-src)` → `memcpy(dst+n, replace, rs)`，推进两指针。
  2. 未命中区间随扫描直接并入输出，尾部一次性 `memcpy`。
  3. 与 O-197 的分块流式二选一实现；两者都要求 `total_change_size` 计算准确。
- 收益: source 遍历 2 次 → 1 次；1 GB 替换省一次全文件读（页缓存内约 0.1–0.3 s，冷缓存省一次 I/O）。
- 风险: 中 · 优先级 P2
- 参考: [S24]；[S22]

### O-197 replace：峰值内存两份改分块
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:195`
- 层次: 内存策略 / 分块
- 现状: 195 行在 source 仍驻留时再 `allot(total_allot_size)` 分配完整结果；文件路径下 source 来自 `Cfile::f_read`（`replace.cpp:329`），替换 1 GB 文件峰值约 2 GB+。
- 建议: 分块替换：1–8 MB 窗口扫描并顺序写目标文件，窗口间保留 `find_size-1` 字节重叠。
- 方案:
  1. 循环读 4 MB chunk，尾部保留上一窗口最后 `max_pattern-1` 字节作为 overlap。
  2. 在 `overlap+chunk` 上匹配，只输出不跨界部分，保留尾部待下一轮。
  3. 输出直接写 `FILE*`/fd，不构造整份 result；`fr` 场景峰值与目录规模无关。
- 收益: 峰值内存 O(chunk) 而非 O(file)：1 GB 文件从约 2 GB 降到约 8 MB；可测 RSS 峰值。
- 风险: 中 · 优先级 P1
- 参考: [S16]；[S02]

### O-198 参数表：循环内重复 push_back
- 目标: `Creplace::add_parameter_list` — `src/algorithm/replace.cpp:318`
- 层次: 参数表 / 复杂度
- 现状: 304-319 行遍历已有参数做冲突检测，318 行却在循环体内 `parameter_list.push_back(p)`：每比较一个已有参数就多插一份 p，p 个参数后表长约 O(p²)，`analyze`（155 行）再对重复项重复扫描。
- 建议: 循环只做冲突检测，结束后 push_back 一次；内容重复判定用哈希集合。
- 方案:
  1. 循环内只置 `conflict` 标志并保留原 1/2 返回语义。
  2. 循环后 `if (!conflict) parameter_list.push_back(p);`
  3. 重复判定用 `unordered_set<uint64_t>` 按 `find_memory` 内容哈希，避免 O(p²) 两两匹配。
- 收益: 参数表从 O(p²) 项降到 O(p)；p=20 时 210 → 20 项，多模式扫描量同步下降。
- 风险: 低 · 优先级 P2
- 参考: [S35]

### O-199 analyze：to_memory 二次查找
- 目标: `Creplace::analyze` — `src/algorithm/replace.cpp:106`
- 层次: 匹配 / 扫描次数
- 现状: 每命中一次 find 模式（92 行）后，104-121 行立刻在剩余区间再调一次 `Cfind::find`（106 行）找结束标记 `to_memory`；两模式两次独立扫描，行级替换（`replace_to_memory_end`）时扫描量翻倍。
- 建议: 用 AC 自动机（O-194）一次扫描同时匹配 find 与 to_memory，或把结束标记判定并入主循环状态机。
- 方案:
  1. AC 输出按模式类型区分：find 命中开区间，to_memory 命中闭区间。
  2. 两次命中之间生成一个 `CLocationRange`，`replace_to_memory_end` 的偏移语义保持不变。
  3. 保持 `location_range.size` 的现有计算方式，避免改变输出长度。
- 收益: 双模式场景扫描量约减半；1 GB 行级替换从约 2 GB 扫描降到 1 GB。
- 风险: 中 · 优先级 P2
- 参考: [S25]

### O-200 replace：逐块虚函数拷贝
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:268`
- 层次: 拷贝批处理
- 现状: 268/271/280 行三次 `this->copy(...)` 均为虚函数调用（`object.h:425`）且内部逐字节循环（O-192）；拷贝次数 = 2k+1，k 大时调用开销叠加。
- 建议: 在 O-192 修好后，热路径直接内联 `memcpy` 并合并相邻区间；k 极大时按批量区间写。
- 方案:
  1. 将 `copy` 调用替换为 `memcpy(dst,src,len)` + 指针算术。
  2. 若后续采用 O-197 的流式输出，按 64 KB 缓冲批量写。
  3. 用 O-233 用例校验 replace 输出逐字节不变。
- 收益: 100 万匹配时 200 万次虚调用 → 少量 memcpy 循环；配合 O-192 复制吞吐提升，replace 常数再降一档。
- 风险: 低 · 优先级 P2
- 参考: [S15]

### O-201 func：每文件重建替换器
- 目标: `Cfile::func` — `src/file/file.cpp:366`
- 层次: 批量处理 / 对象生命周期
- 现状: 373 行每次回调构造 `Creplace r`；`replace(inputfile,...)`（`replace.cpp:324-345`）内部再建 `Cfile f` 整读（329）并整写（343）；`find_relpace` 对每文件重复 alloc/read/write。
- 建议: 跨文件复用同一 `Creplace`、缓冲与文件句柄，按 O-197 分块流式处理。
- 方案:
  1. `Creplace` 实例提升到 `find_relpace` 层，`func` 只传路径。
  2. 缓冲用 `std::vector<char>` 跨文件复用（O-225）。
  3. 输出 `FILE*` 复用 + 64 KB 缓冲。
- 收益: N 个文件省 N 次大块 new/free 与 2N 次整文件驻留；峰值内存不随目录规模增长，可测 RSS。
- 风险: 中 · 优先级 P2
- 参考: [S15]

### O-202 allot_memory：整份结果一次分配
- 目标: `Cinsert::allot_memory` — `src/algorithm/insert.cpp:68`
- 层次: 插入算法 / 内存
- 现状: 73 行算出 `size = 源长 + 插入长`，77 行 `new char[size]` 分配整份结果（78 行设 `result_end`）；插入 1 字节也要全量缓冲，`insert()`（126-128）三次拷贝后再整体写盘（189 行）。
- 建议: 顺序流式写目标：先写 `[0,offset)`、再写插入数据、再写 `[offset,end)`，内存 O(1)。
- 方案:
  1. 新增 `int insert_to_file(const char* in,const char* out,size_t off,const void* ins,size_t ins_len)`。
  2. 用 `copy_file_range`/`read-write` 三次搬移，无中间整文件缓冲。
  3. 内存版 API 保留，内部改 `memmove` 单次搬移。
- 收益: 1 GB 文件插入 1 字节，峰值内存约 1 GB → 64 KB 缓冲；写盘路径 CPU 只剩 I/O 拷贝。
- 风险: 低 · 优先级 P1
- 参考: [S02]；[S16]

### O-203 insert：三次分段拷贝改 memcpy
- 目标: `Cinsert::insert` — `src/algorithm/insert.cpp:126`
- 层次: 内存拷贝
- 现状: 126-128 行三步 `this->copy`：源前段、插入数据、源后段；`Object::copy`（`object.cpp:1289`）逐字节循环，整文件复制时慢；目标区与源区在 result 缓冲中不重叠，却仍逐字节。
- 建议: `memcpy(result,source,offset)` + `memcpy(result+offset,ins,ins_size)` + `memcpy` 尾段，一次到位。
- 方案:
  1. 先校验 `offset<=source_size`、`ins_size` 相加不溢出（`size_t` 检查）。
  2. 三段直接 `memcpy`，不再走 `copy()` 虚函数。
  3. `result_start/result_end` 语义不变。
- 收益: 同 O-192 的吞吐提升；insert CPU 时间近似正比文件大小，1 GB 文件（页缓存命中）从秒级降到亚秒级（需实测）。
- 风险: 低 · 优先级 P1
- 参考: [S35]；[S36]

### O-204 insert：逐行扫描定位改索引
- 目标: `Cinsert::insert` — `src/algorithm/insert.cpp:139`（文件版 171 行）
- 层次: 定位 / 索引
- 现状: 139 行（及 171 行）调 `Clocate::line`（`locate.cpp:19-44`）从文件头逐字节走到目标行，O(offset)；与 `split_line`/`Ctext_line` 的行表不复用，同一文件多次按行插入重复扫描。
- 建议: 一次构建行偏移索引（复用 O-181 的 `vector<LineRef>`），按行号 O(1) 定位。
- 方案:
  1. `build_line_index(buf,size) -> std::vector<LineRef>`。
  2. `insert(line_number)` 用索引取偏移，删除逐行扫描。
  3. 批量按行插入时一次建索引，按行号逆序插入避免偏移失效。
- 收益: 单次定位 O(n) → O(1)（建索引一次 O(n)）；批量 m 次从 O(m·n) 降到 O(n+m)。
- 风险: 低 · 优先级 P2
- 参考: [S21]

### O-205 insert：find 插入复用朴素匹配
- 目标: `Cinsert::insert` — `src/algorithm/insert.cpp:151`
- 层次: 匹配算法
- 现状: 151 行 `Cfind::find(...)` 用朴素逐字节匹配（O-190）且只找第一个命中；多位置插入需重复调用，每次从源起点重新扫描。
- 建议: 统一换 memmem/BM（O-190）；多插入点一次扫描收集全部 offset，再逆序插入。
- 方案:
  1. `while (p = memmem(...)) hits.push_back(p);` 收集全部命中。
  2. 逆序执行插入，保证先前偏移不变（或一次性构造结果）。
  3. `InsertType::before/after` 语义不变。
- 收益: 单次查找同 O-190；m 次插入从 m 遍全文件扫描降到 1 遍。
- 风险: 低 · 优先级 P2
- 参考: [S26]

### O-206 checksum：整文件驻留改分块流式
- 目标: `Cfile::checksum` — `src/file/file.cpp:152`
- 层次: 校验吞吐 / 内存
- 现状: 156 行 `f_read` 把整文件读进 `addr`，158-161 行 `for(i<size) check_sum += (unsigned char)addr[i]` 逐字节累加，单条 32 位依赖链；1 GB 文件驻留 1 GB 且循环 10^9 次。
- 建议: 64 KB–1 MB 分块流式读 + 多个 `uint64_t` 累加器，末尾折叠；返回值语义改动归 P3。
- 方案:
  1. `open`+`fstat` 得长度（可用于进度），固定 64 KB 缓冲循环 `read` 处理短读。
  2. 主循环每 8 字节 `load_le64` 累加，尾部不足 8 字节标量处理。
  3. 4 个独立累加器轮流写，末尾相加折叠。
```cpp
uint64_t a = 0; size_t n; std::vector<uint8_t> buf(1u << 16);
while ((n = fread(buf.data(), 1, buf.size(), fp)) > 0)
    for (size_t i = 0; i + 8 <= n; i += 8) a += load_le64(buf.data() + i);
// 尾部不足 8 字节用标量累加；fp 由调用方 open/close 并检查失败
```
- 收益: 内存 O(1)（1 GB 文件从 1 GB 驻留降到 64 KB）；每 8 字节一次 64 位加法替代每字节一次，wall-clock 可测下降 3–8×。
- 风险: 低 · 优先级 P0
- 参考: [S17] GFS 校验和；[S35]

### O-207 checksum：累加循环向量化
- 目标: `Cfile::checksum` — `src/file/file.cpp:158`
- 层次: SIMD / 循环变换
- 现状: 158-161 行累加到单一 `check_sum`（unsigned int），形成 1 加法/字节的串行依赖；`unsigned char` 提升为 int 再截断，无 `restrict`/别名信息，`-O2` 下编译器不会自动向量化。
- 建议: 4–8 个宽累加器打破依赖，或用 SSE2/AVX2 `_mm_sad_epu8` 一次对 16/32 字节求字节和。
- 方案:
  1. 内循环 4 个累加器、按 32 字节展开。
  2. 或 `_mm256_sad_epu8` 求 32 字节字节和，周期性归约到标量。
  3. 尾部不足整块标量兜底；与 O-206 的分块流式叠加。
- 收益: 累加吞吐从约 1 B/cycle 提到 16–32 B/cycle；1 GB 校验在页缓存命中时从约 0.3–1 s 降到 0.05–0.1 s 级（内存带宽受限，需实测）。
- 风险: 低 · 优先级 P2
- 参考: [S35]

### O-208 checksum：多线程分块校验
- 目标: `Cfile::checksum` — `src/file/file.cpp:152`
- 层次: 并行
- 现状: 单线程读+算；校验收敛只依赖加法，可交换可结合，天然适合分块并行，当前完全未利用多核。
- 建议: 按 1–4 MB 分块、固定线程池各持独立累加器，主线程归约。
- 方案:
  1. `fstat` 得长度，按线程数切块并 4 KB 对齐。
  2. 每线程 `pread` 自己区间（不共享文件偏移），独立累加。
  3. `std::future`/`std::atomic` 归约；小文件（<8 MB）回退单线程。
- 收益: 4 核理论上限约 3–4×（受内存带宽约束）；1 GB 多线程 wall-clock 可望减半以上（需实测）。
- 风险: 低 · 优先级 P2
- 参考: [S40]；[S14]

### O-209 checksum：mmap 省一次拷贝
- 目标: `Cfile::checksum` — `src/file/file.cpp:156`
- 层次: 内存映射
- 现状: 156 行 `f_read` 经 ifstream 把数据拷进用户缓冲；校验只读一遍，多一次内核→用户全文件拷贝，冷缓存下页缓存再拷一次。
- 建议: Linux `mmap(PROT_READ,MAP_PRIVATE)` 后直接扫描映射区；Windows `CreateFileMapping`+`MapViewOfFile`；失败回退分块读。
- 方案:
  1. `open`+`fstat` 后映射，`madvise(MADV_SEQUENTIAL)` 后跑 O-207 的累加。
  2. 结束后 `munmap`；32 位进程对大文件映射失败必须回退。
  3. 大文件按 1 GB 窗口分段映射，避免一次性地址空间占用。
- 收益: 省一次全文件拷贝（1 GB 约 0.1–0.3 s，页缓存命中时接近纯内存带宽）。
- 风险: 中 · 优先级 P2
- 参考: [S02] mmap(2)；[S15]

### O-210 crc32：逐位计算改查表
- 目标: `Ccrc::crc32` — `src/math/crc.cpp:574`（调用点 `src/file/file.cpp:183`）
- 层次: 校验吞吐
- 现状: 578-588 行每字节执行 8 次 `if(crc&1)` 移位分支，无查找表；1 GB 文件约 8×10^9 次条件分支且完全串行，是 `crc` 命令的主要成本。
- 建议: 256 项查表（每字节一次表查），进一步可用 slicing-by-8 一次处理 8 字节。
- 方案:
  1. 表由反射多项式 0xEDB88320 静态生成，保持 init 0xFFFFFFFF、末尾取反的现有语义。
  2. 主循环 `crc = tab[(crc ^ b) & 0xFF] ^ (crc >> 8)`。
  3. slicing-by-8 用 8 张表一次 8 字节；用标准向量（"123456789" → 0xCBF43926）验证位级等价。
```cpp
static uint32_t s_tab[256]; static const bool s_init = build_crc32_table(s_tab);
uint32_t Ccrc::crc32(uint8_t* d, size_t n) { uint32_t c = ~0u;
    for (size_t i = 0; i < n; ++i) c = s_tab[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return ~c; }
```
- 收益: 从逐位约 1–2 bit/cycle 到查表约 0.5–1 GB/s、slicing-by-8 约 2–4 GB/s；1 GB 校验从数十秒降到秒级。
- 风险: 低 · 优先级 P0
- 参考: [S27] CRC 多项式与实现；[S19]

### O-211 crc32：硬件/CLMUL 加速
- 目标: `Ccrc::crc32` — `src/math/crc.cpp:574`
- 层次: SIMD / 硬件指令
- 现状: 纯软件位运算；x86 SSE4.2 的 `crc32` 指令实现的是 CRC32C（Castagnoli 0x82F63B78），与现有 IEEE 0xEDB88320 语义不同，不能直接替换。
- 建议: IEEE CRC32 用 PCLMULQDQ 折叠（AVX-512 用 VPCLMULQDQ），保留 O-210 查表实现作回退。
- 方案:
  1. 运行期 `__builtin_cpu_supports("pclmul")` 分派，CLMUL 实现隔离到独立 TU。
  2. 反射输入/输出处理，保证与 0xEDB88320 位级一致（测试向量校验）。
  3. 无该指令集时回退查表。
- 收益: 页缓存命中时 1 GB 校验进入 0.1 s 级；相对查表再快 3–10×（需实测）。
- 风险: 中 · 优先级 P2
- 参考: [S27]；[S35]

### O-212 execute：21 次 strcmp 线性派发
- 目标: `Ccrc::execute` — `src/math/crc.cpp:19`
- 层次: 派发 / 常数优化
- 现状: 24-44 行最多 21 条 `strcmp(func_name,"crcXX")` 顺序比较，未命中再走 46 行打印；每次 `crc` 命令或 `fr` 逐文件校验都重复一遍，函数名长度不一、平均比较多次。
- 建议: 静态名字→函数指针表，一次查找；或在解析命令行时缓存函数指针。
- 方案:
  1. 表项 `{name, fn}`，按使用频率排序（crc32 首位）。
  2. 未命中打印并返回 -1，保持 `nullptr`/长度<4 走 crc32 的默认行为。
```cpp
struct CrcEntry { const char* name; uint32_t (*fn)(uint8_t*, size_t); };
static const CrcEntry kCrc[] = {{"crc32", crc32_tbl}, /* ... */};
```
- 收益: 每次校验省最多 21 次 strcmp（微秒级；单文件不显著，`fr` 逐文件累计可测）。
- 风险: 低 · 优先级 P2
- 参考: [S35]

### O-213 crc：整文件读入后校验改流式
- 目标: `Cfile::crc` — `src/file/file.cpp:173`
- 层次: 校验吞吐 / 流式
- 现状: 178 行 `f_read(f_name)` 整文件读入，183/187 行一次性交给 `crc.execute`；`Ccrc::crc32` 接口本就接受任意 length，却被迫整文件驻留。
- 建议: 64 KB–1 MB 分块读并增量调用，给 `Ccrc` 增加 `init/update/final` 或带进位的分块入口。
- 方案:
  1. 新增 `uint32_t crc_update(uint32_t crc, uint8_t* data, size_t n)`（查表天然可增量）。
  2. `Cfile::crc` 按 64 KB 循环读并累计，末尾取反。
  3. 多项式/初值不变，用 O-233 向量验证。
- 收益: 峰值内存 O(1)（1 GB 文件从 1 GB 降到 64 KB）；与 O-210 叠加后接近顺序读带宽。
- 风险: 低 · 优先级 P1
- 参考: [S17]

### O-214 md5：1 KB 读缓冲改 1 MB
- 目标: `Cmd5::file` — `src/math/md5.cpp:162`（调用点 `src/file/file.cpp:208`）
- 层次: 校验吞吐 / 缓冲大小
- 现状: 164 行 `new char[1024]`，173 行 `while((input_size=fread(...,1024,...))>0)`；1 GB 文件约 10^6 次 fread 与 10^6 次 `update` 调用，固定开销累计可观。
- 建议: 缓冲提升到 64 KB–1 MB，fread 次数降两个数量级。
- 方案:
  1. `std::vector<uint8_t> buf(1u << 20);`（或 64 KB，按内存预算）。
  2. 循环 `fread` + `update`，补 `ferror` 检查短路。
  3. 与 O-226 一起替换裸 `new[]`。
- 收益: 1 GB 文件 fread 次数从约 10^6 降到约 10^3；每次调用固定开销按百纳秒估算，累计可省 0.1 s 级（需实测）。
- 风险: 低 · 优先级 P1
- 参考: [S29]；[S15]

### O-215 update：逐字节拷入改整块
- 目标: `Cmd5::update` — `src/math/md5.cpp:29`
- 层次: 哈希内核 / 数据搬运
- 现状: 36-52 行对每个输入字节执行 `ctx->input[offset++] = input_buffer[i]`，每满 64 字节再用 4 次移位 + 3 次或重组 16 个字（41-47 行）；即每块 64 次单字节写 + 64 次移位。
- 建议: 整块 `memcpy` 进 64 B 缓冲，块结束时按小端 `load_le32` 组装 16 个输入字。
- 方案:
  1. 维护 `uint8_t block[64]` 与 `used`；`memcpy(block+used,in,take)`。
  2. 满 64 字节时 16 次 `load_le32` 调 `step()`。
  3. 余量留在 `block` 中供 `finalize` 填充；非小端平台走回退路径。
- 收益: 每块由 64 次单字节写 + 移位重组降为 1 次 memcpy + 16 次加载；MD5 吞吐实测通常提升 1.5–2×（需实测）。
- 风险: 低 · 优先级 P1
- 参考: [S29]；[S35]

### O-216 compare：逐字节比较改 memcmp
- 目标: `Cfile::compare` — `src/file/file.cpp:435`
- 层次: 比较 / 向量化
- 现状: 447-450 行 `for(i<left.size) if(left.addr[i]!=right.addr[i]) return 1;` 逐字节比较；两文件已在 442-443 行整文件读入，比较只需一次 `memcmp`，逐字节循环阻止了 SIMD 实现。
- 建议: `return memcmp(left.addr, right.addr, left.size) ? 1 : 0;`
- 方案:
  1. 用 `memcmp` 替换 447-450 循环。
  2. 保留 439 行尺寸不等返回 1、445 行 `size` 不一致返回 -1 的既有语义。
  3. 二进制内容（含 `\0`）天然支持。
- 收益: N 次字节比较加分支 → 一次 memcmp（glibc AVX2 约 16–32 B/cycle），大文件比较快 5–15×（需实测）。
- 风险: 低 · 优先级 P0
- 参考: [S15]；[S36]

### O-217 compare：分块顺序比较
- 目标: `Cfile::compare` — `src/file/file.cpp:435`
- 层次: 比较 / 内存
- 现状: 437-450 行先 `f_size` 两次探测长度，再构造两个 `Cfile`（442-443）整文件读入；比较只需顺序流，峰值内存却是两文件大小之和。
- 建议: `open`+`fstat` 得长度，按 1 MB 块 `pread` 两侧后 `memcmp`，首个不等块立即返回。
- 方案:
  1. `compare_blocks(fd_a, fd_b, n)` 循环 `pread` 两个块（处理短读）。
  2. `memcmp(ba,bb,got)` 不等即返回 1。
  3. Windows 用 `ReadFile`+`OVERLAPPED` 偏移实现同一结构。
- 收益: 峰值内存 2×file → 2 MB；冷缓存下边读边比，首个差异块提前结束。
- 风险: 低 · 优先级 P2
- 参考: [S02] pread(2)；[S16]

### O-218 compare：并行分块比较
- 目标: `Cfile::compare` — `src/file/file.cpp:435`
- 层次: 并行比较
- 现状: 447-450 行单线程顺序比较；块级实现（O-217）后各块互不依赖，可在多核并行，任一差异即可取消，当前无并行结构。
- 建议: 按 4–16 MB 块分给线程池，每线程独立 `pread`+`memcmp`，`std::atomic<bool>` 提前退出。
- 方案:
  1. 块数取 `max(threads*4, file/16MB)`，避免尾延迟。
  2. 同一 fd 并发 `pread` 安全，各自偏移各自缓冲。
  3. 差异标志置位后其余线程尽快返回；相异文件常在前段即结束。
- 收益: 页缓存命中时 2–4×（4 核，需实测）；冷缓存受 I/O 带宽限制。
- 风险: 中 · 优先级 P2
- 参考: [S40]；[S14]

### O-219 different：逐字节预比较改 memcmp
- 目标: `Cfile::different` — `src/file/file.cpp:482`
- 层次: 比较 / diff 前置
- 现状: 482-490 行在尺寸相等时逐字节扫描判等；476-477 行却已先把两文件全文 `split_line` 成行表，相同文件场景做了两次 O(n) 遍历（字节比较 + 行切分）。
- 建议: 先 `memcmp` 判等，相等直接返回；把 `split_line` 移到判等之后，仅不等时执行。
- 方案:
  1. 476-477 行的 `split_line` 移动到 482 行判等之后。
  2. 判等用 `memcmp(left.addr,right.addr,left.size)`。
  3. 输出与日志格式不变。
- 收益: 相同文件从"整文件字节比较 + 行切分（每行一次 list 分配）"降为一次 memcmp；1 GB 相同文件省约 0.8 GB 行表分配（按 O-181 估算）。
- 风险: 低 · 优先级 P2
- 参考: [S15]

### O-220 cut/copy：copy_file_range 替代读写
- 目标: `Cfile::cut` — `src/file/file.cpp:245`（`copy` 见 :276/:281）
- 层次: 数据通路 / 零拷贝
- 现状: 249 行 `f_read(f_name)` 整文件读入，265 行 `fwrite(addr+start,...,fp)` 写出；数据两次穿越用户态，峰值内存等于文件大小，而 `copy()`（276-284）与 `cut` 共用此路径。
- 建议: Linux `copy_file_range(2)`（4.5+，跨文件系统 5.3+）或 `sendfile(2)`；Windows `CopyFileExW`；失败回退 64 KB read/write。
- 方案:
  1. `cut` 的 `start/size` 直接映射为 `off/len`，`size==-1` 用 `fstat` 补全。
  2. 循环 `copy_file_range` 直到长度耗尽；`EXDEV/EINVAL/ENOSYS` 走回退。
  3. `fwrite` 返回值语义归 P3，本条目不改。
```cpp
int copy_range(int in, off_t off, size_t len, int out, off_t ooff);
// while (len) { n = copy_file_range(in, &off, out, &ooff, len, 0);
//   if (n <= 0) return fallback_rw(in, off, len, out, ooff); len -= (size_t)n; }
```
- 收益: 数据不经过用户态，syscall 从 2×块数降到 1 次内核拷贝；1 GB 拷贝 CPU 时间可测下降，页缓存命中时接近内存带宽。
- 风险: 中 · 优先级 P0
- 参考: [S02] copy_file_range(2)；[S15]；[S16]

### O-221 copy：Windows 走 CopyFileEx
- 目标: `Cfile::copy` — `src/file/file.cpp:281`
- 层次: 平台数据通路
- 现状: 281-284 行 `copy(from,to)` 直接 `cut(from,0,-1,to)`，Windows 也走 ifstream+fwrite 的用户态拷贝；系统 API 可走缓存管理器并支持进度/取消。
- 建议: 整文件用 `CopyFileW`，需进度/可取消用 `CopyFileExW`，失败映射 `GetLastError`。
- 方案:
  1. `#if WINDOWS_OS` 分支直接 `CopyFileW(from,to,TRUE)`。
  2. `copy()` 是整文件语义，可整段分派；`cut()` 的区间语义保留跨平台实现。
  3. 与 O-220 的 Linux 分支并列，接口一致。
- 收益: Windows 大文件拷贝 CPU 占用显著下降（缓存管理器实现）；可测 1 GB 拷贝 wall-clock 与 CPU 时间。
- 风险: 中 · 优先级 P1
- 参考: [S03] Microsoft Learn File Management；[S15]

### O-222 cut：稀疏文件洞检测
- 目标: `Cfile::cut` — `src/file/file.cpp:249`
- 层次: 稀疏文件 / 写放大
- 现状: 249 行整文件读入把稀疏文件的洞按 0 读出，265 行再实写为数据块，目标文件失去稀疏性；逻辑大、实占小的文件拷贝后磁盘占用放大。
- 建议: Linux `lseek(fd,0,SEEK_DATA/SEEK_HOLE)` 只拷数据段并 `ftruncate` 补长度；Windows 用 `FSCTL_QUERY_ALLOCATED_RANGES`+`FSCTL_SET_SPARSE`。
- 方案:
  1. 循环交替 `SEEK_DATA`/`SEEK_HOLE` 得到数据区间，`copy_file_range` 只搬数据段。
  2. 结束时 `ftruncate(out_fd, size)` 恢复逻辑长度。
  3. 不支持 `SEEK_HOLE` 的文件系统回退整文件拷贝。
- 收益: 100 GB 逻辑/1 GB 实占的稀疏文件拷贝后磁盘占用保持约 1 GB 而非 100 GB。
- 风险: 中 · 优先级 P2
- 参考: [S02] lseek(2)；[S16]

### O-223 swap：三段 fwrite 改内核拷贝
- 目标: `Cfile::swap` — `src/file/file.cpp:597`
- 层次: 数据通路
- 现状: 599-603 行两个 `Cfile` 整文件读入（src+target），614-626 行三次 `fwrite` 写 target 前缀、src 全量（或前 size）、target 后缀；峰值内存为两文件之和，三次写。
- 建议: 输出先 `copy_file_range` 从 target 拷到 out，再在偏移处 `pwrite`/`copy_file_range` 写入 src 区间，不做全量读入。
- 方案:
  1. `copy_range(target_fd,0,target_size,out_fd,0)` 铺底。
  2. `copy_range(src_fd,&so,out_fd,&start,len)` 覆盖目标区间。
  3. `ftruncate` 保证输出长度；`size==-1` 语义与越界校验归 P3。
- 收益: 峰值内存 2×file → 0；1 GB target 的 swap 从两次整读 + 三次写降到内核拷贝，CPU 时间可测下降。
- 风险: 中 · 优先级 P2
- 参考: [S02] pwrite(2)；[S15]

### O-224 f_write：输出预分配
- 目标: `Cfile::f_write` — `src/file/file.cpp:513`
- 层次: 预分配 / 写放大
- 现状: 513-524 行 `fopen(f_name,"wb")` 后一次 `fwrite(addr,size)`；文件系统边写边扩展（ext4 延迟分配、元数据/日志更新），大文件顺序写产生额外元数据开销与潜在碎片；`cut`（265 行）同理。
- 建议: 已知输出长度时先 `posix_fallocate`（Linux）或 `SetFileInformationByHandle(FileAllocationInfo)`（Windows）预分配。
- 方案:
  1. `open` 后 `posix_fallocate(fd,0,len)`，失败不致命，回退普通写。
  2. Windows 用 `FileAllocationInfo` 预留空间 + `SetEndOfFile` 设长度。
  3. **不要用 `SetFileValidData`**：它跳过零填充，会把卷上残留数据暴露给未授权读者，仅在校验过权限且明确接受风险时使用。
- 收益: 顺序写 1 GB 在 ext4 上的元数据阻塞下降（用 fio 对比量化，常见 5–20% 波动）；预分配失败路径必须保留。
- 风险: 中 · 优先级 P2
- 参考: [S02] posix_fallocate(3)；[S03]；[S09] ext4 延迟分配

### O-225 allot：re_allot 先释放再分配
- 目标: `CmyMemory::allot` — `src/memory/myMemory.cpp:43`
- 层次: 分配器策略
- 现状: 47-52 行 `re_allot` 路径先 `delete_me()`（51 行）再 `new char[size]`（55 行），无 realloc、不保留旧数据；`f_read`（`file.cpp:122`）读不同大小文件都 free+malloc，`fr` 逐文件反复分配。
- 建议: 成员改 `std::vector<char>`/`std::unique_ptr<char[]>` + 记录 capacity，容量足够时原位复用。
- 方案:
  1. `addr` 是 public 裸指针（`myMemory.h:20`），迁移需同步改 `file.cpp` 的 `addr` 使用点。
  2. 新增 `size_t capacity`，只在 `n > capacity` 时扩容，`size` 随逻辑长度变化。
  3. `delete_me` 改为 `clear()`（保留容量），析构仍释放。
```cpp
bool CmyMemory::ensure(size_t n) {      // 替代 allot(n, type, MY_MEMORY_REALLOT)
    if (n <= capacity) { size = n; return true; }
    buf_.resize(n); capacity = n; size = n; return true;
}
```
- 收益: 逐文件处理场景分配次数从 N 降到 1（容量足够时）；1000 个 1 MB 文件省约 1000 次 malloc/free。
- 风险: 中 · 优先级 P1
- 参考: [S37] RAII 与所有权；[S36]

### O-226 md5：读缓冲所有权
- 目标: `Cmd5::file` — `src/math/md5.cpp:164`
- 层次: 内存分配 / 所有权
- 现状: 164 行裸 `new char[1024]` 未判空；169 行 `if(len<16) return -1` 发生在分配之后，直接泄漏该缓冲；179 行再手工 `delete[]`；每次 md5 调用都做一次堆分配。
- 建议: 改 `std::vector<uint8_t>`（按 O-214 提大），消除手工释放与泄漏路径。
- 方案:
  1. 长度检查前移到分配之前。
  2. `std::vector<uint8_t> buf(kBufSize);` 由作用域管理生命周期。
  3. 读循环改 `fread(buf.data(),1,buf.size(),file)`。
- 收益: 每次调用省一次堆分配/释放（百纳秒级），消除早期返回泄漏；配合 O-214 提升吞吐。
- 风险: 低 · 优先级 P2
- 参考: [S37]；[S29]

### O-227 func：逐文件串行 I/O 批处理
- 目标: `Cfile::func` — `src/file/file.cpp:366`
- 层次: 批处理 / syscall 次数
- 现状: `find_relpace`（329-337）列目录后 `p.execute(this)` 逐文件回调，每个文件至少 open/read/write/close 5 次以上系统调用且串行等待；目录含 N 个文件时 CPU 在两次 I/O 间空转。
- 建议: 批量提交（Linux io_uring / Windows IOCP）或读-处理-写三阶段线程流水线。
- 方案:
  1. 第一阶段批量 `open+fstat` 排队（io_uring link 或线程池）。
  2. 工作线程池处理，输出按序写。
  3. 无 liburing 时回退 `std::thread` + 有界队列，并发度默认 `min(4,hardware_concurrency())`。
- 收益: 小文件（<64 KB）密集场景 syscall 排队开销摊薄，吞吐可提升 2–4×（需实测）；CPU 与 I/O 重叠。
- 风险: 中 · 优先级 P2
- 参考: [S13] io_uring；[S14]；[S40]

### O-228 f_read：顺序读预取提示
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: 页缓存提示
- 现状: 114-144 行只用 ifstream 整读，无缓存提示；冷缓存下读 1 GB 依赖内核默认预读窗口，`checksum`/`md5`/`compare` 这类只读一遍的访问模式也没有"读完即弃"声明。
- 建议: 读前 `posix_fadvise(fd,0,0,POSIX_FADV_SEQUENTIAL|WILLNEED)`；一次性扫描结束后 `DONTNEED` 释放页缓存。
- 方案:
  1. `f_read` 内部切到 fd（或增加 fd 版本）后 `fadvise(SEQUENTIAL)`。
  2. 大文件跨命令重复读时 `WILLNEED` 预热前 16 MB。
  3. 校验类只读场景结束 `fadvise(DONTNEED)`，前提是调用方确认不再读；提示失败不影响正确性。
- 收益: 顺序读吞吐在大文件上通常提升 10–30%（预读窗口更激进，需实测）；DONTNEED 降低缓存污染抖动。
- 风险: 低 · 优先级 P2
- 参考: [S02] posix_fadvise(2)；[S15]

### O-229 display：hex 输出复杂度 O(n²)
- 目标: `Cdisplay::display` — `src/output/display.cpp:115`（唯一调用方 `Cfile::cat` — `src/file/file.cpp:241`）
- 层次: 输出算法 / 复杂度
- 现状: 115-116 行 `for(;start<end;start++) display_hex((char*)start, end-start, ...)`：每字节调一次，后者自身从 `buf` 循环 `size` 字节（85 行），每个字节被打印约 n-i 次，总输出 O(n²)。
- 建议: 只调用一次 `display_hex((char*)start, end-start, ...)`，复杂度回到 O(n)。
- 方案:
  1. `hex` 分支：`display_hex((char*)start,(size_t)(end-start),false);`
  2. `hex_offset` 分支同理传 `true`。
  3. `ascii` 分支（114 行）逐字节 `printf("%c")` 改 `fwrite`。
  4. 用 1 MB fixture 做前后计时（O-230 基准）。
- 收益: 1 MB 十六进制显示从约 5×10^11 次字节格式化降到约 10^6 次；`cat <file> 0 -1 hex` 从不可用变为可交互。
- 风险: 低 · 优先级 P1
- 参考: [S15]

### O-230 Cfile：缺少可重复的性能基准
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`（整包无基准入口）
- 层次: 基准设施
- 现状: 仓库只有 `#if FILE_TEST` 的 `main`（826-833 行），无任何计时、吞吐或内存测量代码；`f_read`/`compare`/`checksum`/`md5` 的性能结论无法量化，改动无回归保护。
- 建议: 新增 `bench/` 目标：固定 fixture（64 KB/1 MB/64 MB/1 GB；随机、全零、文本、稀疏）、`steady_clock` 计时、warmup 3 次 + 采样 ≥15 次，CSV 输出中位数/吞吐/峰值 RSS。
- 方案:
  1. `bench_main.cpp` 表驱动用例，每例 `run()` 返回耗时；同进程多例减少启动噪声。
  2. fixture 生成脚本（`dd`/`truncate`/`urandom`）并缓存。
  3. CSV 与上次基线 diff，仅明显回归告警。
  4. 先覆盖 O-181/190/192/206/210/216/220/229 对应路径。
- 收益: 每条优化都有前后数字；CI 可设吞吐下降 >15% 报红，性能回归可见。
- 风险: 低 · 优先级 P1
- 参考: [S15]；[S16]

### O-231 基准方法：I/O 与 CPU 分离
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`（测量口径）
- 层次: 基准方法
- 现状: 端到端测 `file.exe` 时页缓存命中/未命中可差一个数量级，测得的"优化"可能只是缓存效应；仓库无 I/O 层上限测量，无法判断优化是否已触及设备带宽。
- 建议: 用 `fio` 测设备上限（顺序读/写、4K/64K/1M、`--direct=1` 与缓存两种），用 `perf stat` 与 `callgrind` 定位 CPU 侧收益。
- 方案:
  1. 每轮前 `posix_fadvise(DONTNEED)`（本地可 drop_caches）。
  2. 记录 `time` 的 user/sys/real 三分量，区分 CPU 与 I/O。
  3. 大文件用例同时采 `perf stat -e task-clock,page-faults,cache-misses`。
- 收益: 把"内核/设备"与"用户态算法"收益分开归因，避免把 memcpy 优化记成磁盘变快。
- 风险: 低 · 优先级 P1
- 参考: [S15]；[S14]

### O-232 基准统计：采样与显著性
- 目标: `Cfile::checksum` — `src/file/file.cpp:152`（统计口径）
- 层次: 基准统计
- 现状: 单次 `time file.exe checksum x` 受调度、CPU 频率与缓存影响，噪声常达 ±10–20%，无法判定 5–10% 的改进；仓库无采样与统计分析流程。
- 建议: 每配置 ≥15 次采样，报中位数 + p95；A/B/A/B 交替做配对比较，用 Wilcoxon 符号秩或 bootstrap 置信区间，并绑核固定频率。
- 方案:
  1. 采样器：A/B 交替各 15 次，消除时间漂移。
  2. 统计：中位数比、p95 比、配对差 95% CI。
  3. 判定：CI 不含 0 且中位数改善 >3% 才记为有效。
- 收益: 结论可复现，5% 级改进可判定，避免噪声造成假阳性/假阴性。
- 风险: 低 · 优先级 P2
- 参考: [S15]；[S40]

### O-233 测试：核心算法无单元测试
- 目标: `Ctext_line::diff` — `src/text/text_line.cpp:116`
- 层次: 测试体系 / 单元测试
- 现状: 各包只有 `#if *_TEST` 的 `main`（`text_line.cpp:157-164`、`replace.cpp:446-509`、`insert.cpp:320-351`），`REPLACE_TEST`/`INSERT_TEST` 默认 0，无断言与期望值。
- 建议: 引入轻量表驱动测试（自带 `CHECK` 宏），覆盖空文件、单行、CRLF/LF/Mac 行尾、含 `\0` 二进制、重复行、pattern 长于输入等边界。
- 方案:
  1. `test_find.cpp`：`{"aab","ab"} → 偏移 1`（O-190 漏匹配回归）。
  2. `test_split.cpp`：三种行尾 + 末尾无换行。
  3. `test_replace.cpp`：单/多模式、空替换、行级模式；`test_insert.cpp`：头/尾/中间偏移。
  4. 新增 `make test` 目标，任一失败返回非 0。
- 收益: 为 O-182/184/190/195 等算法替换提供回归网；全量测试秒级，可每次提交执行。
- 风险: 低 · 优先级 P1
- 参考: [S37]；[S38]

### O-234 测试：黄金文件对比
- 目标: `Cfile::different` — `src/file/file.cpp:467`
- 层次: 测试体系 / 回归
- 现状: diff 直接写 `diff.log`（`text_line.cpp:123`），replace/insert 直接写输出文件（`replace.cpp:343`、`insert.cpp:189`）；没有"输入-期望输出"对，正确性只能人眼看终端。
- 建议: `tests/golden/` 存输入与期望输出，测试后逐字节比较；失败打印首个差异偏移与前后 16 字节十六进制。
- 方案:
  1. 用例目录：`in/`、`args.txt`、`expect/`。
  2. 驱动直接调类接口，避免与 CLI 参数耦合（CLI 属 P5）。
  3. 二进制安全比较（长度 + `memcmp`），失败给偏移。
  4. 期望文件入版本库，更新需显式 `--regen`。
- 收益: 覆盖二进制正确性（`\0`、CRLF、无尾换行、空文件）；算法改造后可直接断言输出不变。
- 风险: 低 · 优先级 P1
- 参考: [S36]

### O-235 测试：属性测试（不变量）
- 目标: `Creplace::replace` — `src/algorithm/replace.cpp:184`
- 层次: 测试体系 / 属性测试
- 现状: 无属性测试；replace 的关键不变量（输出长度 = 输入长度 + `total_change_size`、未命中区间字节保序、find==replace 时输出等于输入、count==0 时输出逐字节相等）没有自动检查。
- 建议: 随机生成 source/pattern/replacement（含重叠、空串、超长 pattern、二进制字节），断言上述不变量。
- 方案:
  1. `result_size == source_size + (rep_size-find_size)*find_count`。
  2. find==replace 时 `memcmp(result,source,n)==0`。
  3. 未命中时长度与内容不变。
  4. 固定随机种子便于复现，生成器与 O-236 fuzz 共用。
- 收益: 单个随机用例覆盖大量边界组合，互补手写用例，能捕获长度/重叠类算法错误。
- 风险: 低 · 优先级 P2
- 参考: [S22]

### O-236 测试：匹配与行切分模糊测试
- 目标: `Cfind::find` — `src/algorithm/find.cpp:21`
- 层次: 测试体系 / fuzz
- 现状: `Cfind::find`（28-43 行指针推进）与 `Ctext_split::line`（22-56 行）是手写指针算术，越界/漏匹配/死循环风险高，目前只靠人工输入暴露。
- 建议: libFuzzer（`-fsanitize=fuzzer,address`）对 `Cfind::find`、`Ctext_split::line`、`Cinsert::insert(find)` 做字节串 fuzz，种子含 `\0`、`\r\n`、超长行。
- 方案:
  1. `LLVMFuzzerTestOneInput`：输入前 2 字节切分为 source/target。
  2. 断言输出指针落在 `[source, source+size-target_size]` 内。
  3. 单输入 ≤1 MB，`-rss_limit_mb=2048 -timeout=5`。
  4. CI 每夜跑 10 分钟，崩溃样例入回归集。
- 收益: 分钟级跑数万输入，在合入前发现越界/死循环；与 ASan 组合可直接定位行号。
- 风险: 低 · 优先级 P1
- 参考: [S38]

### O-237 测试：ASan/UBSan 常开
- 目标: `Cfile::swap` — `src/file/file.cpp:597`
- 层次: 测试体系 / 消毒器
- 现状: 无消毒器构建；`cat` 的 `addr+start`（241）、`swap` 的 `&target.addr[start+size]`（625）、`is_exist_func` 的 `*(cp-1)`（351）均为越界高风险点，崩溃才暴露。
- 建议: 构建增加 `SAN=asan`：`-fsanitize=address,undefined -fno-omit-frame-pointer -g`；MSVC 用 `/fsanitize=address`。
- 方案:
  1. `Makefile` 增加 `ifeq ($(SAN),asan)` 追加 flags。
  2. CI 用 ASan 构建跑 O-233/O-234 全量用例。
  3. 已知缺陷先以 `expected-fail` 标注，修复后转正。
- 收益: 越界/未定义行为在测试中即时定位到源码行；单次测试成本约 2–3×，可接受。
- 风险: 低 · 优先级 P1
- 参考: [S38]

### O-238 测试：TSan 覆盖并行路径
- 目标: `Cfile::compare` — `src/file/file.cpp:435`
- 层次: 测试体系 / 并发
- 现状: 当前单线程，但 `Cfile` 的 `addr`/`size`/`ap_fs` 是可变共享状态（`file.h:14-24`，全部 public）；一旦按 O-208/O-218 引入线程池并共享实例就是数据竞争，且无 TSan 构建验证。
- 建议: 并行 API 只接收 `const` 输入与独立输出缓冲，禁止共享 `Cfile` 实例；CI 用 `-fsanitize=thread` 只跑并行子集用例。
- 方案:
  1. 共享计数器用 `std::atomic<size_t>`。
  2. `-fsanitize=thread -O1 -g` 单独构建，跑 `compare`/`checksum` 并行用例。
  3. 并行实现上线前该 job 必须绿。
- 收益: 并行化上线前发现竞争；TSan 单测成本约 5–15×，限定并行子集可控。
- 风险: 低 · 优先级 P2
- 参考: [S40]

### O-239 测试：Valgrind 泄漏与峰值基线
- 目标: `Cfile::~Cfile` — `src/file/file.cpp:39`
- 层次: 测试体系 / 内存
- 现状: 释放逻辑分散：`CmyMemory::~CmyMemory`（`myMemory.cpp:28`）与 `CinsertParameter::clear`（`insert.cpp:17`）各自手工 `delete[]`；`Cmd5::file` 另有提前返回泄漏（O-226），无泄漏基线。
- 建议: Linux CI 增加 `valgrind --leak-check=full --error-exitcode=1` 跑小 fixture 集，并用 massif 记录峰值作为回归基线。
- 方案:
  1. 用 64 KB–1 MB fixture 控制 Valgrind 10–30× 减速。
  2. 保存 massif 峰值并与上次比较。
  3. 对 compare/different 的 `Cfile` 临时对象路径单列用例。
- 收益: 修复新增泄漏；massif 峰值可验证 O-197/O-206/O-220 的内存收益（如 replace 1 GB 从约 2 GB 降到约 8 MB）。
- 风险: 低 · 优先级 P2
- 参考: [S37]

### O-240 测试：CI 双平台与基准回归
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`（构建矩阵）
- 层次: CI / 双平台
- 现状: 构建入口两套且互不校验：`src/file/Makefile`（`g++ -std=gnu++11`，7-17 行）与 `winIwant/file/file/file.vcxproj`（v143，`WarningLevel Level3`）；仓库无 CI 配置，只能本机手测。
- 建议: GitHub Actions 双 job：ubuntu（`-Wall -Wextra -Werror` + ASan）与 windows（MSVC `/W4 /permissive-` + ASan），第三个 job 只跑基准并贴对比表（不设硬阈值）。
- 方案:
  1. matrix 构建 + 跑 O-233/O-234 用例，任一失败即红。
  2. `-Werror` 先只对新测试与 `src/file`、`src/algorithm`、`src/text`、`src/math` 生效，避免存量告警阻塞。
  3. 基准 job 产出 O-230 的 CSV 并上传 artifact。
- 收益: 双平台编译错误在提交时暴露（含 `wchar_t` 分支、`WINDOWS_OS`/`LINUX_OS` 双定义风险）；基准表让每条优化有公开数字。
- 风险: 低 · 优先级 P1
- 参考: [S03]；[S37]
