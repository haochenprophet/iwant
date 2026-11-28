# opt-p4 自检（P4 性能/算法/内存/测试 60 条）

- 交付文件：`ai/file-class/drafts/opt-04-performance-algo.md`（863 行）
- 任务：task-7（O-181…O-240，恰好 60 条）
- 自检时间：2026-11-28（本会话）

## 1. 机械校验结果（脚本逐项核过）

| 检查项 | 要求 | 实测 | 结论 |
| --- | --- | --- | --- |
| `### O-` 标题数 | 60 | 60 | 通过 |
| 编号区间/连续性 | O-181…O-240 连续无空号 | 首 181、末 240，步长恒 1 | 通过 |
| 8 字段齐全且顺序固定 | 目标/层次/现状/建议/方案/收益/风险/参考 | 60/60 条顺序完全一致 | 通过 |
| 标题长度 | ≤30 字 | 最长 29（O-220） | 通过 |
| 现状/建议字数 | ≤144 | 0 条超限 | 通过 |
| 方案行数 | 3–10 行 | 全部落在 3–10 | 通过 |
| 优先级分布 | P0≤10、P1≤22、其余 P2 | P0=9、P1=22、P2=29（合计 60） | 通过 |
| 文献引用条数 | ≥20 条 | 60/60 条 `参考` 均含 `[Sxx]` | 通过 |
| 不同文献 ID | ≥8 个 | 23 个 | 通过 |
| 导语 + P0 清单 | 文首导语、列出 P0 | 导语 9 行，P0 清单 9 条 | 通过 |
| 文末总结段 | 不写 | 文末即 O-240 的 `参考` 字段 | 通过 |
| 可度量指标 | ≥1/3 条 | 56 条 `收益` 含数值指标 | 通过 |
| 标题唯一 | 同函数多条可区分 | 无重复标题 | 通过 |
| 中文写作/无 emoji/不用"我们" | 是 | 0 处"我们"，无 emoji | 通过 |

## 2. 优先级清单

- P0（9 条）：O-181、O-182、O-190、O-191、O-192、O-206、O-210、O-216、O-220
- P1（22 条）：O-183、O-184、O-185、O-193、O-194、O-195、O-197、O-202、O-203、O-213、O-214、O-215、O-221、O-225、O-229、O-230、O-231、O-233、O-234、O-236、O-237、O-240
- P2（29 条）：其余

## 3. 引用文献（23 个不同 ID）

S02、S03、S09、S13、S14、S15、S16、S17、S19、S20、S21、S22、S23、S24、S25、S26、S27、S29、S35、S36、S37、S38、S40

未引用 S18（LSM 写放大与文件层稀疏/写放大归因不强，改用 S09/S16 更贴切）。

## 4. 任务要求覆盖对照

| 要求主题 | 落点条目 |
| --- | --- |
| `Ctext_line::diff` 复杂度与数据结构 | O-181（行表 list→偏移数组）、O-182（O(n×m)→哈希索引）、O-184（Myers 编辑脚本）、O-185（大文件块匹配）、O-186（二进制差分）、O-187（输出缓冲）、O-188（逐字符输出）、O-189（行切分 memchr）、O-219（预比较 memcmp） |
| `Creplace` 查找方式 | O-190（Cfind 逐字节）、O-191（O(k²) 主循环）、O-193（三层 list）、O-194（AC 多模式）、O-196/197/198/199/200（流水线/内存/参数表/二次查找/拷贝） |
| `Cinsert` 内存拷贝 | O-202（整份分配）、O-203（三次 Object::copy）、O-204（行定位）、O-205（find 插入匹配） |
| `strstr`→`memmem`/BM/KMP/多模式 AC | O-190（memmem/BM/KMP 分派）、O-194（AC 自动机）、O-195（f_find 的 strstr） |
| 滚动哈希分块（rsync 式） | O-185（弱/强校验块匹配） |
| 二进制差分（bsdiff） | O-186（COPY/RUN/ADD 指令流） |
| 校验吞吐（分块/SIMD/多线程/mmap/一次性 vs 流式） | O-206（分块流式）、O-207（向量化）、O-208（多线程）、O-209（mmap）、O-213（crc 流式）、O-210/O-211（CRC 查表/CLMUL）、O-214/O-215/O-226（MD5 缓冲/内核/所有权） |
| compare 块级与并行 | O-216（memcmp）、O-217（分块 pread）、O-218（并行块） |
| `copy_file_range`/`sendfile`/稀疏文件 | O-220（copy_file_range/sendfile）、O-221（CopyFileEx）、O-222（SEEK_HOLE）、O-223（swap 内核拷贝） |
| 预分配（`fallocate`/`SetFileValidData` 慎用） | O-224（posix_fallocate + SetFileValidData 安全警示） |
| readahead/`posix_fadvise` | O-228 |
| 内存分配策略（`new[]` vs `vector`/`span`/`unique_ptr`/对象池） | O-192、O-201、O-225、O-226、O-229 |
| 缓冲复用/大文件分块/syscall 批处理 | O-187、O-197、O-201、O-214、O-227 |
| 基准方法（fio/wall-clock/采样/显著性） | O-230、O-231、O-232 |
| 测试体系（单元/黄金文件/属性/fuzz/ASan/TSan/Valgrind/CI 双平台） | O-233、O-234、O-235、O-236、O-237、O-238、O-239、O-240 |

## 5. 行号核对方式

每条 `目标` 的行号均来自本会话对源码的完整阅读，未使用 `_brief.md` 之外的推测：

- `src/file/file.cpp`（全文 834 行）、`src/file/file.h`、`src/text/text_line.cpp`、`src/text/text_split.cpp`、`src/text/text_line.h`、`src/algorithm/replace.cpp`、`src/algorithm/replace.h`、`src/algorithm/insert.cpp`、`src/algorithm/insert.h`、`src/algorithm/find.cpp`、`src/math/crc.cpp`、`src/math/md5.cpp`、`src/memory/myMemory.cpp`、`src/memory/myMemory.h`、`src/output/display.cpp`、`src/output/display.h`、`src/locate/locate.cpp`、`src/object/object.cpp`（allot/copy 段）、`src/object/object.h`、`src/path/path.cpp`、`src/file/Makefile`、`src/Makefile`、`winIwant/file/file/file.vcxproj`。

## 6. 边界与相邻区避让

- 不写安全语义/持久性协议（原子写、fsync 顺序、TOCTOU、`system()` 注入、临时文件）——归 P3。条目中凡涉及 `fwrite` 返回值、`-1` 哨兵、checksum 返回值类型等，均显式注明"归 P3"。
- 不写逐函数 I/O 通路细节（短读/EINTR、open 次数、文本/二进制模式、io_uring 核心读路径）——归 P1；本区只在 O-228（页缓存提示）、O-227（批量提交）做算法/批处理视角的命题，并在条目内注明边界。
- 不写目录/路径（`Cpath` 枚举、`stat` 语义、路径规范化）与 CLI/类结构（动作表、`BITn`、退出码、帮助文本）——归 P2/P5。O-240 只谈构建矩阵与 CI，不改 CLI 契约；O-184 明确"hunk 文本格式属 P5"。
- `Cdisplay::display`（O-229）位于 `output/` 包，但唯一调用方是 `Cfile::cat`（`file.cpp:241`），属"算法复杂度"命题；`cat` 的整文件读入/流式化归 P1，未重复。

## 7. 不确定项（需实测/需主智能体裁决）

1. 所有"×倍"提速均为量级估计（如 memmem 2–10×、crc 查表 0.5–1 GB/s、MD5 1.5–2×），已在条目内标注"需实测"；最终文档建议用 O-230/O-231 的基准设施补数字。
2. `Ctext_line::diff` 的哈希索引语义（O-182）与 Myers 输出（O-184）取舍：当前 `diff` 输出"左文件独有行"，若改成 LCS 会改变 `diff.log` 内容语义，需主智能体与 P3/P5 确认是否允许行为变化（本区只给算法，格式与语义留给 P3/P5）。
3. O-186（bsdiff 路径）引入新的补丁编码格式，属产品级新能力，可能超出"优化"范围；已降级 P2 并注明"格式归 P3/P5"。
4. `Creplace::replace(void*, int64_t)` 的 O(k²) 论断基于 252-279 行嵌套循环（外层 `map_total_count` 次、内层全表扫描），若 `map_total_count` 与实际匹配数不一致（`find_count` 累加方式见 161 行），需以实际 k 值复核。
5. `Object::copy` 改为 `memmove` 后，`Cinsert::insert` 第三步调用（`insert.cpp:128`）源/目标不重叠，但若未来出现重叠调用，`memmove` 语义是安全的；`memcpy` 直用点需逐个确认不重叠。
6. `posix_fallocate` 在部分文件系统（如 tmpfs、NFS）返回 `EOPNOTSUPP`，O-224 已要求回退；`copy_file_range` 在 4.5–5.2 内核跨文件系统返回 `EXDEV`，O-220 已要求回退路径。
7. `SetFileValidData` 的安全风险（跳过零填充暴露残留数据）为 Windows 平台既有事实，O-224 只写警示与使用条件，不展开安全策略（P3 领域）。
8. 未运行任何构建或基准（本任务为写作任务，且 `windows` 环境下无 Linux 工具链）；行号事实均来自静态阅读，未做编译验证。
