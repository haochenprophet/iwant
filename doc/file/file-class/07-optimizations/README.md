# 300 条优化总索引

由 `ai/file-class/tools/kb_check.py index` 生成。编号即契约：`O-001`–`O-300` 全局唯一、不可重排。

| 分区 | 编号 | 条目 | 文件 |
| --- | --- | --- | --- |
| P1 数据通路与 I/O 核心 | O-001–O-060 | 60 | [01-io-core.md](01-io-core.md) |
| P2 元数据 / 目录 / 路径 | O-061–O-120 | 60 | [02-metadata-path.md](02-metadata-path.md) |
| P3 可靠性 / 一致性 / 安全 | O-121–O-180 | 60 | [03-reliability-safety.md](03-reliability-safety.md) |
| P4 性能 / 算法 / 内存 / 测试 | O-181–O-240 | 60 | [04-performance-algo.md](04-performance-algo.md) |
| P5 架构 / CLI / API / 工程化 | O-241–O-300 | 60 | [05-architecture-cli.md](05-architecture-cli.md) |

## P0 清单（先做这些）

- **O-001** f_read：整文件常驻改为流式读取 — `Cfile::f_read` — `src/file/file.cpp:114`
- **O-002** f_read：短读仍按 len 记账 — `Cfile::f_read` — `src/file/file.cpp:133`
- **O-012** f_append：忽略流状态失败报成功 — `Cfile::f_append` — `src/file/file.cpp:63`
- **O-018** f_size()：size-1 off-by-one — `Cfile::f_size` — `src/file/file.cpp:109`
- **O-021** cat：区间 end 错用 addr+size — `Cfile::cat` — `src/file/file.cpp:239`
- **O-025** cut：忽略 f_read 失败与符号比较 — `Cfile::cut` — `src/file/file.cpp:249`
- **O-028** copy：整文件读入内存再写 — `Cfile::copy` — `src/file/file.cpp:278`
- **O-030** f_find：strstr 二进制截断与空指针比较 — `Cfile::f_find` — `src/file/file.cpp:299`
- **O-034** f_write：单次 fwrite 不处理短写 — `Cfile::f_write` — `src/file/file.cpp:521`
- **O-041** swap：负 size 使 write_size 下溢越界读 — `Cfile::swap` — `src/file/file.cpp:617`
- **O-061** is_exist：用 stat 判存在 — `Cfile::is_exist` — `src/file/file.cpp:44`
- **O-062** is_exist：特殊文件的打开副作用 — `Cfile::is_exist` — `src/file/file.cpp:50`
- **O-064** is_exist：判存在到操作的 TOCTOU — `Cfile::is_exist` — `src/file/file.cpp:44`
- **O-077** list：d_type 位测试误判 — `Cpath::list` — `src/path/path.cpp:59`
- **O-080** list(Win)：MAX_PATH 与栈缓冲 — `Cpath::list` — `src/path/path.cpp:122`
- **O-082** list(Win)：重解析点环 — `Cpath::list` — `src/path/path.cpp:147`
- **O-088** list：term 空指针入口防护 — `Cpath::list` — `src/path/path.cpp:215`
- **O-103** s_ws/ws_s：逐字节伪编码转换 — `Object::s_ws` — `src/object/object.cpp:1607`
- **O-121** f_write：覆盖写缺原子替换协议 — `Cfile::f_write` — `src/file/file.cpp:513`
- **O-124** cut：输出文件截断窗口 — `Cfile::cut` — `src/file/file.cpp:245`
- **O-132** merge：shell 重定向先截断输出 — `Cfile::merge` — `src/file/file.cpp:538`（Linux）/ `556`（Windows）
- **O-141** checksum：int 溢出与结果宽度 — `Cfile::checksum` — `src/file/file.cpp:152`
- **O-147** md5：算法选型（MD5 → SHA-256） — `Cfile::md5` — `src/file/file.cpp:203`
- **O-152** ap_fs：成员共享流状态与线程安全 — `Cfile::ap_fs` — `src/file/file.h:16`
- **O-162** create：trunc 跟随符号链接 — `Cfile::create` — `src/file/file.cpp:398`、`404`
- **O-171** merge：system() 命令注入 — `Cfile::merge` — `src/file/file.cpp:538`（Linux）、`556`（Windows）
- **O-181** split_line：行表 list 改偏移数组 — `Ctext_line::split_line` — `src/text/text_line.cpp:91`
- **O-182** diff：O(n×m) 双扫描改行哈希索引 — `Ctext_line::diff` — `src/text/text_line.cpp:116`
- **O-190** find：朴素匹配改 memmem/BM — `Cfind::find` — `src/algorithm/find.cpp:21`
- **O-191** replace：O(k²) 找最小地址 — `Creplace::replace` — `src/algorithm/replace.cpp:230`
- **O-192** copy：逐字节复制改 memcpy — `Object::copy` — `src/object/object.cpp:1289`
- **O-206** checksum：整文件驻留改分块流式 — `Cfile::checksum` — `src/file/file.cpp:152`
- **O-210** crc32：逐位计算改查表 — `Ccrc::crc32` — `src/math/crc.cpp:574`（调用点 `src/file/file.cpp:183`）
- **O-216** compare：逐字节比较改 memcmp — `Cfile::compare` — `src/file/file.cpp:435`
- **O-220** cut/copy：copy_file_range 替代读写 — `Cfile::cut` — `src/file/file.cpp:245`（`copy` 见 :276/:281）
- **O-241** deal_cmd 恒返回 0：退出码链路断裂 — `Cfile::deal_cmd` — `src/file/file.cpp:790`
- **O-242** 未知动作被 atoll 静默接受 — `Cfile::deal_cmd` 步骤 4 — `src/file/file.cpp:809-811`
- **O-243** 缺 --help/--version 全局入口 — `Cfile::deal_cmd` 步骤 1 — `src/file/file.cpp:795-799`
- **O-244** 帮助文本三处拼写错误 — `FILE_FIND_RELPACE_HELP` — `src/file/file_action.i:53`；`FILE_INSERT_HELP` — `src/file/file_action.i:40-41`
- **O-245** FILE_ACTION_COUNT 含锚点 — `FILE_ACTION_COUNT` — `src/file/file_action.i:133`
- **O-246** 缺参静默失败 — `Cfile::find` — `src/file/file.cpp:315`；`Cfile::list` — `src/file/file.cpp:324`
- **O-247** argv[1]/argv[2] 契约未固化 — `Cfile::deal_cmd` — `src/file/file.cpp:802-814`；`Object::dispatch_cmd` — `src/object/object.cpp:1448`
- **O-248** FileAtcion 顺序值非 BITn — `enum class FileAtcion` — `src/file/file_action.h:30-75`
- **O-255** 表 action 列全空致 deal_action 死代码 — `file_action[]` 第 4 字段 — `src/file/file_action.i:70-128`；`Object::deal_action` — `src/object/object.cpp:886-897`
- **O-256** do_action if 链与表派发并存 — `Cfile::do_action` — `src/file/file.cpp:639-667`

## 跨区关联（同一根因的两种视角，实施时只做一次）

| 关联条目 | 关系 | 建议实施归属 |
| --- | --- | --- |
| O-030 ↔ O-195 | `strstr` 处理二进制：P1 讲调用契约，P4 讲匹配算法 | 先按 O-030 改接口，再用 O-195 换实现 |
| O-024 ↔ O-229 | hex 输出 O(n²)：P1 讲缓冲，P4 讲算法 | O-229 一次修完 |
| O-029 ↔ O-220/O-221 | 零拷贝复制：P1 讲平台通路，P4 讲性能 | O-220 实现，O-029 只保留回退路径 |
| O-042 ↔ O-223 | `writev` 拼接：P1 讲接口，P4 讲内核拷贝 | O-223 实施 |
| O-053 ↔ O-228 | `posix_fadvise` 预取：P1 讲调用契约，P4 讲命中率 | O-228 实施 |
| O-025/O-041 ↔ O-134/O-176 | `cut`/`swap` 边界与符号：P1 讲语义，P3 讲溢出 | O-041+O-134 一起改 |
| O-003 ↔ O-225 | `allot` 重分配：P1 讲所有权，P4 讲分配策略 | O-225 实施，O-003 只留接口 |
| O-012/O-016 ↔ O-152/O-153 | `ap_fs` 流状态：P1 讲状态检查，P3 讲并发与恢复 | O-012 先修，O-152 再谈线程安全 |

## 全部条目

### P1 数据通路与 I/O 核心（O-001–O-060）

> 文件：[01-io-core.md](01-io-core.md)

- **O-001** f_read：整文件常驻改为流式读取 · P0
- **O-002** f_read：短读仍按 len 记账 · P0
- **O-003** f_read：逻辑长度与分配容量混用 · P1
- **O-004** f_read：32 位长度截断与回绕 · P1
- **O-005** f_read：裸 addr 所有权改为值类型 · P1
- **O-006** f_read：来源路径与失败态未记账 · P2
- **O-007** f_read：双 seek 改 pread · P1
- **O-008** f_read：tellg 与 read 之间文件变化 · P2
- **O-009** f_read：读缓冲未按页对齐 · P2
- **O-010** f_read：error 计数无消费方且走 stdout · P2
- **O-011** f_read：内部指针迫使调用方再拷贝 · P2
- **O-012** f_append：忽略流状态失败报成功 · P0
- **O-013** f_append：文本模式 CRLF 转换 · P1
- **O-014** f_append：operator<< 遇 NUL 截断 · P1
- **O-015** f_append：6 个重载收敛与空指针 · P1
- **O-016** f_append：ap_fs 成员句柄生命周期 · P1
- **O-017** f_append：close 失败吞掉 ENOSPC · P2
- **O-018** f_size()：size-1 off-by-one · P0
- **O-019** f_size：按路径重复打开取长度 · P1
- **O-020** f_size：不可 seek 输入返回巨大值 · P2
- **O-021** cat：区间 end 错用 addr+size · P0
- **O-022** cat：整文件读入只为显示区间 · P1
- **O-023** cat：string 模式忽略 end 与 NUL · P1
- **O-024** cat：hex 显示路径逐字节 O(n²) · P1
- **O-025** cut：忽略 f_read 失败与符号比较 · P0
- **O-026** cut：整文件常驻改流式区间复制 · P1
- **O-027** cut：单次 fwrite 短写与返回截断 · P1
- **O-028** copy：整文件读入内存再写 · P0
- **O-029** copy：零拷贝系统调用路径 · P1
- **O-030** f_find：strstr 二进制截断与空指针比较 · P0
- **O-031** f_find：裸指针返回随 reallot 失效 · P1
- **O-032** f_find：无跨块匹配窗口 · P1
- **O-033** f_find：空文件误判为未读 · P2
- **O-034** f_write：单次 fwrite 不处理短写 · P0
- **O-035** f_write：三重载收敛为 span+write_all · P1
- **O-036** f_write：指针区间改为 offset/length · P1
- **O-037** f_write：fopen 与 fstream 双栈 · P2
- **O-038** f_write：缺 pwrite 定位写 · P2
- **O-039** compare：双倍打开与两次整文件读 · P1
- **O-040** compare：构造即读盘且无只读视图 · P2
- **O-041** swap：负 size 使 write_size 下溢越界读 · P0
- **O-042** swap：三写拼接改 writev · P2
- **O-043** swap：流式拼接避免两文件常驻 · P2
- **O-044** CfileAllot::fsize：long 宽度上限 · P1
- **O-045** CfileAllot::allot：fread 静默截断 · P1
- **O-046** CfileAllot::allot：不可 seek 无回退 · P2
- **O-047** CfileAllot：双分配器所有权 · P2
- **O-048** CfileAllot::token：strtok 破坏缓冲 · P2
- **O-049** CfileAllot 与 Cfile 两套全量读并存 · P2
- **O-050** mmap：只读大文件映射替代整读 · P2
- **O-051** mmap：SIGBUS 与 Windows 映射锁 · P2
- **O-052** mmap：阈值与小文件回退 · P2
- **O-053** 页缓存提示：fadvise 与顺序扫描标志 · P2
- **O-054** O_DIRECT：对齐约束与适用面 · P2
- **O-055** io_uring：批量提交读请求 · P2
- **O-056** IOCP：Windows overlapped 读 · P2
- **O-057** 块大小：默认值与自适应 · P2
- **O-058** 拷贝次数：stdio 缓冲与用户缓冲 · P2
- **O-059** 统一系统调用重试封装 · P2
- **O-060** Win32 size_t 与大文件偏移 · P2

### P2 元数据 / 目录 / 路径（O-061–O-120）

> 文件：[02-metadata-path.md](02-metadata-path.md)

- **O-061** is_exist：用 stat 判存在 · P0
- **O-062** is_exist：特殊文件的打开副作用 · P0
- **O-063** is_exist：符号链接与断链 · P1
- **O-064** is_exist：判存在到操作的 TOCTOU · P0
- **O-065** is_exist：Windows 独占共享假阴性 · P1
- **O-066** is_exist：Windows 窄字符路径 · P2
- **O-067** rm：errno 分类与强制语义 · P1
- **O-068** rm：只读属性与目录删除 · P2
- **O-069** rm：递归删除与目录原语缺失 · P2
- **O-070** rn：跨设备 EXDEV 回退 · P1
- **O-071** rn：覆盖语义与默认目标名 · P1
- **O-072** rn：相对路径基准不一致 · P2
- **O-073** create：权限位、umask 与独占 · P1
- **O-074** create：失败不可见与句柄泄漏 · P1
- **O-075** create：父目录缺失与 mkdir 前置 · P2
- **O-076** create：Windows 保留设备名 · P2
- **O-077** list：d_type 位测试误判 · P0
- **O-078** list：opendir/readdir 错误丢弃 · P1
- **O-079** list：手写递归改 fts/nftw · P2
- **O-080** list(Win)：MAX_PATH 与栈缓冲 · P0
- **O-081** list(Win)：FindFirstFile 通配语义 · P1
- **O-082** list(Win)：重解析点环 · P0
- **O-083** list(Win)：权限拒绝致空目录 · P1
- **O-084** list(Win)：UTF-8 入参扩展 · P2
- **O-085** list：深度、条目上限与取消 · P2
- **O-086** list：排序与稳定输出 · P1
- **O-087** list：term 子串与通配混用 · P1
- **O-088** list：term 空指针入口防护 · P0
- **O-089** list：目录不入列表 · P2
- **O-090** list：display/filter 双语义 · P2
- **O-091** push_back：分隔符与根目录拼接 · P1
- **O-092** push_back：大小计算与分配失败 · P2
- **O-093** execute：首错即停无汇总 · P1
- **O-094** display：跨平台输出编码 · P2
- **O-095** set_action_parameter：路径规范化 · P1
- **O-096** is_path：路径分类缺失 · P2
- **O-097** find：硬编码反斜杠打印 · P2
- **O-098** list：分隔符混用 · P1
- **O-099** 盘符相对路径与 UNC 前缀 · P1
- **O-100** push_back：长路径统一策略 · P1
- **O-101** list(Win)：8.3 短名污染 · P2
- **O-102** list：大小写不敏感冲突 · P1
- **O-103** s_ws/ws_s：逐字节伪编码转换 · P0
- **O-104** deal_cmd：Windows argv 编码与 BOM · P2
- **O-105** push_back：Unicode 规范化 · P2
- **O-106** create：Windows 非法字符 · P1
- **O-107** create：NTFS 备选数据流 · P2
- **O-108** find_relpace：路径穿越防护 · P2
- **O-109** Cpath：元数据 API 缺口 · P1
- **O-110** push_back：类型判定缺载体 · P1
- **O-111** find：时间戳输出与筛选 · P2
- **O-112** display：权限位与 ACL · P2
- **O-113** list：属主与组 · P2
- **O-114** rm：硬链接计数与删除语义 · P2
- **O-115** list：junction 与符号链接目标 · P2
- **O-116** display：列对齐、单位与列头 · P2
- **O-117** display：树形与 JSON 输出 · P2
- **O-118** find：输出缓冲与逐行 flush · P2
- **O-119** list_s：成员态缓存与不可重入 · P2
- **O-120** compare：入口元数据前置校验 · P2

### P3 可靠性 / 一致性 / 安全（O-121–O-180）

> 文件：[03-reliability-safety.md](03-reliability-safety.md)

- **O-121** f_write：覆盖写缺原子替换协议 · P0
- **O-122** f_write：覆盖前备份与失败回滚 · P2
- **O-123** f_write：目录 fsync 与平台持久化差异 · P2
- **O-124** cut：输出文件截断窗口 · P0
- **O-125** swap：输出文件非原子写 · P1
- **O-126** create：原地 trunc 改为原子创建 · P1
- **O-127** rn：改名持久化与覆盖语义 · P2
- **O-128** f_append：追加写持久化缺失 · P2
- **O-129** Creplace::replace：输出写入的崩溃窗口 · P1
- **O-130** Cinsert::insert：输出写失败被忽略 · P1
- **O-131** Ctext_line::diff：diff.log 截断写入 · P2
- **O-132** merge：shell 重定向先截断输出 · P0
- **O-133** merge：多输入拼接缺事务 · P1
- **O-134** swap：start/size 边界未校验 · P1
- **O-135** cut：输入读失败仍截断输出 · P2
- **O-136** f_append：追加日志缺记录边界与崩溃截尾恢复 · P2
- **O-137** write_atomic：崩溃遗留临时文件清理 · P2
- **O-138** rn：覆盖目标无备份 · P2
- **O-139** cut/copy：默认输出名静默覆盖 · P1
- **O-140** Creplace::replace：输入与输出同路径的自毁 · P1
- **O-141** checksum：int 溢出与结果宽度 · P0
- **O-142** checksum：整文件读入改流式校验 · P2
- **O-143** checksum：结果输出格式不可复算 · P2
- **O-144** crc：位宽与算法参数丢失 · P1
- **O-145** crc：算法名用子串匹配 · P2
- **O-146** Ccrc::execute：未知算法静默回退 crc32 · P2
- **O-147** md5：算法选型（MD5 → SHA-256） · P0
- **O-148** Cmd5::file：缓冲区泄漏与返回码吞掉 · P1
- **O-149** md5：失败时输出未初始化结果 · P2
- **O-150** md5：空文件名与重载一致性 · P2
- **O-151** 校验期间文件可变：缺 fd 绑定与二次校验 · P1
- **O-152** ap_fs：成员共享流状态与线程安全 · P0
- **O-153** f_append：failbit 残留导致永久失败 · P2
- **O-154** 同一输出路径的并发写无串行化 · P1
- **O-155** 跨进程锁缺失：flock/fcntl/LockFileEx · P1
- **O-156** f_append：追加原子性依赖流实现 · P2
- **O-157** CmyMemory::allot：重分配与共享状态线程安全 · P2
- **O-158** merge：命令构造到执行间的路径替换 · P1
- **O-159** compare：长度预检 + 重开读取的 TOCTOU · P1
- **O-160** create：创建与写入分离的 TOCTOU · P1
- **O-161** rn：rename 跨设备与错误折叠 · P2
- **O-162** create：trunc 跟随符号链接 · P0
- **O-163** write_atomic：rename 覆盖符号链接与权限 · P1
- **O-164** cut：输出 fopen 跟随符号链接 · P1
- **O-165** diff.log：可预测输出名与符号链接 · P2
- **O-166** 临时文件：可预测名与缺 O_EXCL · P1
- **O-167** 临时文件：EXDEV 与平台路径约束 · P2
- **O-168** create：权限参数与 umask · P1
- **O-169** write_atomic：mkstemp 0600 权限漂移 · P2
- **O-170** Windows：只读属性、ACL 与 ADS 语义 · P2
- **O-171** merge：system() 命令注入 · P0
- **O-172** merge：空格与引号导致拼接失败 · P1
- **O-173** merge：system() 返回状态跨平台不一致 · P2
- **O-174** f_write：size_t 返回 -1 哨兵 · P2
- **O-175** swap：有符号溢出与 size_t 往返转换 · P1
- **O-176** cut：long 与 size_t 混用及负偏移 · P2
- **O-177** 安全擦除：rm 与中间产物残留 · P2
- **O-178** 备份与回滚：多步操作缺恢复点 · P2
- **O-179** errno：失败路径无分类映射 · P2
- **O-180** CmyMemory::allot：异常后对象状态不一致 · P2

### P4 性能 / 算法 / 内存 / 测试（O-181–O-240）

> 文件：[04-performance-algo.md](04-performance-algo.md)

- **O-181** split_line：行表 list 改偏移数组 · P0
- **O-182** diff：O(n×m) 双扫描改行哈希索引 · P0
- **O-183** diff：行比较逐字节改 memcmp · P1
- **O-184** diff：缺失行级最短编辑脚本 · P1
- **O-185** diff：大文件滚动哈希块匹配 · P1
- **O-186** diff：缺二进制差分路径 · P2
- **O-187** diff：差异日志逐行 fwrite · P2
- **O-188** display：逐字符流输出 · P2
- **O-189** line：逐字节扫描行尾 · P2
- **O-190** find：朴素匹配改 memmem/BM · P0
- **O-191** replace：O(k²) 找最小地址 · P0
- **O-192** copy：逐字节复制改 memcpy · P0
- **O-193** analyze：每匹配 3 次 list 分配 · P1
- **O-194** replace：多模式缺 AC 自动机 · P1
- **O-195** f_find：strstr 处理二进制 · P1
- **O-196** replace：两次全量遍历改单遍 · P2
- **O-197** replace：峰值内存两份改分块 · P1
- **O-198** 参数表：循环内重复 push_back · P2
- **O-199** analyze：to_memory 二次查找 · P2
- **O-200** replace：逐块虚函数拷贝 · P2
- **O-201** func：每文件重建替换器 · P2
- **O-202** allot_memory：整份结果一次分配 · P1
- **O-203** insert：三次分段拷贝改 memcpy · P1
- **O-204** insert：逐行扫描定位改索引 · P2
- **O-205** insert：find 插入复用朴素匹配 · P2
- **O-206** checksum：整文件驻留改分块流式 · P0
- **O-207** checksum：累加循环向量化 · P2
- **O-208** checksum：多线程分块校验 · P2
- **O-209** checksum：mmap 省一次拷贝 · P2
- **O-210** crc32：逐位计算改查表 · P0
- **O-211** crc32：硬件/CLMUL 加速 · P2
- **O-212** execute：21 次 strcmp 线性派发 · P2
- **O-213** crc：整文件读入后校验改流式 · P1
- **O-214** md5：1 KB 读缓冲改 1 MB · P1
- **O-215** update：逐字节拷入改整块 · P1
- **O-216** compare：逐字节比较改 memcmp · P0
- **O-217** compare：分块顺序比较 · P2
- **O-218** compare：并行分块比较 · P2
- **O-219** different：逐字节预比较改 memcmp · P2
- **O-220** cut/copy：copy_file_range 替代读写 · P0
- **O-221** copy：Windows 走 CopyFileEx · P1
- **O-222** cut：稀疏文件洞检测 · P2
- **O-223** swap：三段 fwrite 改内核拷贝 · P2
- **O-224** f_write：输出预分配 · P2
- **O-225** allot：re_allot 先释放再分配 · P1
- **O-226** md5：读缓冲所有权 · P2
- **O-227** func：逐文件串行 I/O 批处理 · P2
- **O-228** f_read：顺序读预取提示 · P2
- **O-229** display：hex 输出复杂度 O(n²) · P1
- **O-230** Cfile：缺少可重复的性能基准 · P1
- **O-231** 基准方法：I/O 与 CPU 分离 · P1
- **O-232** 基准统计：采样与显著性 · P2
- **O-233** 测试：核心算法无单元测试 · P1
- **O-234** 测试：黄金文件对比 · P1
- **O-235** 测试：属性测试（不变量） · P2
- **O-236** 测试：匹配与行切分模糊测试 · P1
- **O-237** 测试：ASan/UBSan 常开 · P1
- **O-238** 测试：TSan 覆盖并行路径 · P2
- **O-239** 测试：Valgrind 泄漏与峰值基线 · P2
- **O-240** 测试：CI 双平台与基准回归 · P1

### P5 架构 / CLI / API / 工程化（O-241–O-300）

> 文件：[05-architecture-cli.md](05-architecture-cli.md)

- **O-241** deal_cmd 恒返回 0：退出码链路断裂 · P0
- **O-242** 未知动作被 atoll 静默接受 · P0
- **O-243** 缺 --help/--version 全局入口 · P0
- **O-244** 帮助文本三处拼写错误 · P0
- **O-245** FILE_ACTION_COUNT 含锚点 · P0
- **O-246** 缺参静默失败 · P0
- **O-247** argv[1]/argv[2] 契约未固化 · P0
- **O-248** FileAtcion 顺序值非 BITn · P0
- **O-249** deal_cmd 重复实现通用六步 · P1
- **O-250** silent 位置无关扫描改 -q/--quiet · P1
- **O-251** set_action_parameter 三件套缺失 · P1
- **O-252** 诊断与结果共用 stdout · P1
- **O-253** 无 --json 机器可读输出 · P1
- **O-254** 无 --dry-run 预演入口 · P1
- **O-255** 表 action 列全空致 deal_action 死代码 · P0
- **O-256** do_action if 链与表派发并存 · P0
- **O-257** FileAtcionClass 只写不读 · P1
- **O-258** 别名语义 cp/copy、mv/rename、rm/del · P1
- **O-259** 动作表不可注册扩展 · P1
- **O-260** 关系列全 equal 组合语义缺失 · P2
- **O-261** 动作表 .i 单 TU 无守卫 · P2
- **O-262** + 作为命令词与 merge 重复 · P2
- **O-263** get_action(char*) 自增表指针的副作用 · P2
- **O-264** 单字母缩写命令词过密 · P2
- **O-265** 多余参数静默忽略 · P2
- **O-266** strtoll 尾指针未校验 · P2
- **O-267** 查询函数内打印污染管道 · P2
- **O-268** 无 --csv/--porcelain 稳定列 · P2
- **O-269** 大文件操作无进度与统计 · P2
- **O-270** action_help 无分级与 usage · P2
- **O-271** 析构非虚且缺 override · P1
- **O-272** 缺 rule of five 与裸指针成员 · P1
- **O-273** 返回码与结果值混淆 · P1
- **O-274** 错误未分类为 error_code · P1
- **O-275** 文件系统操作硬编码于 Cfile · P1
- **O-276** 裸 FILE* 与区间参数 · P1
- **O-277** 依赖自研 Cpath 而非 filesystem · P2
- **O-278** file.h 头文件依赖过重 · P2
- **O-279** 查询接口缺 const 与 noexcept · P2
- **O-280** 公有字段代替参数结构体 · P2
- **O-281** 命名拼写 FileAtcion/relpace · P2
- **O-282** language 字段未被 file 使用 · P2
- **O-283** C++11 到 C++20 升级路径 · P1
- **O-284** Makefile glob 与无依赖跟踪 · P1
- **O-285** 缺 -Wall -Wextra 与 -Werror · P1
- **O-286** Makefile 缺消毒器目标 · P2
- **O-287** 双平台构建清单各自维护 · P2
- **O-288** vcxproj 与 Makefile 源清单漂移 · P2
- **O-289** WINDOWS_OS/LINUX_OS 双定义风险 · P1
- **O-290** 头文件缺 Doxygen 契约注释 · P2
- **O-291** 缺 man page 与安装分发 · P2
- **O-292** 缺向后兼容与废弃通道 · P1
- **O-293** 日志分散且无级别 · P2
- **O-294** 动作表未接入 code 生成器 · P2
- **O-295** 无依赖注入与假文件系统 · P1
- **O-296** 全局对象与析构顺序未定 · P1
- **O-297** 五层框架缺 CI 自检 · P2
- **O-298** 三套 TEST 宏语义不一致 · P2
- **O-299** Cfile 未实现 my_size · P2
- **O-300** 缺 -v 级别递增 · P2

