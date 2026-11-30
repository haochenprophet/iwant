# 00 全书地图与检索指南

> 对象：Intel SDM 合订本（Order 325462-080US，2023-06，5,066 PDF 页）。
> 本文件回答三个问题：这份手册怎么组织、一个问题该翻到哪、本知识库/数据/工具怎么配合。

## 1 手册的四卷结构

| 卷 | 标题 | PDF 页 | 页数 | 内容定位 |
| --- | --- | --- | ---: | --- |
| Vol.1 | Basic Architecture | 3-486 | 484 | 应用程序员视角：模式、寄存器、内存模型、数据类型、指令集总览、x87/MMX/SSE/AVX/AVX-512/TSX/CET/AMX、I/O、CPUID、EFLAGS 附录 |
| Vol.2 | Instruction Set Reference, A-Z（2A/2B/2C/2D） | 487-2994 | 2,508 | 指令格式（第 2 章）+ 全部指令的 Opcode/Description/Operation/Flags/Exceptions 参考（第 3-6 章）+ SMX 参考 + Xeon Phi 专有指令 + 操作码表（附录 A）+ 编码格式（附录 B）+ 编译器 intrinsics（附录 C） |
| Vol.3 | System Programming Guide（3A/3B/3C/3D） | 2995-4506 | 1,512 | 系统程序员视角：分段/分页/保护/中断/任务/多处理器/APIC/缓存与 MTRR/电源/机器检查/调试/性能监控/8086 模拟/VMX/SMM/Intel PT/SGX |
| Vol.4 | Model-Specific Registers | 4507-5066 | 560 | 按处理器家族列出的 MSR 地址、名称、位域、引入条件；架构 MSR 与型号专用 MSR |

配套教材（非 Intel 官方）：`doc/codeOfAssembly/`（《x86汇编语言：从实模式到保护模式》，2012；PDF 为选摘 257 页，正文 ch1-13，ch14-17 从略但源码在）。
汇编开发专题见 `10-assembly-language.md`，64 位/ABI 见 `11-assembly-to-x86-64.md`；数据/工具见 `data/asm_*`、`asm_lookup.py`。

页码不是连续的印刷页：每章重置为 `<章>-<页>`（如 `Vol.2B 4-35` = 第 4 章第 35 页）。本知识库同时给 PDF 页与印刷页，
查原始 PDF 时用 PDF 页最稳（见 `data/page_labels.csv`）。

## 2 卷内章节地图

下表由 `data/chapter_stats.csv` 生成；"小节/表/指令块/MSR 行"是机器索引计数，用来判断一章的体量。
每章的行号范围就是 PDF 页范围，可直接用 `show_pages.py` 打开。


### Volume 1

| # | 章/附录 | 标题 | PDF 页 | 页数 | 小节 | 表 | 指令块 | MSR 行 |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Chapter 1 | Chapter 1 | About This Manual | 27-36 | 10 | 12 | 0 | 0 | 0 |
| Chapter 2 | Chapter 2 | Intel® 64 and IA-32 Architectures | 37-64 | 28 | 45 | 11 | 0 | 0 |
| Chapter 3 | Chapter 3 | Basic Execution Environment | 65-88 | 24 | 40 | 6 | 0 | 0 |
| Chapter 4 | Chapter 4 | Data Types | 89-112 | 24 | 43 | 14 | 0 | 0 |
| Chapter 5 | Chapter 5 | Instruction Set Summary | 113-154 | 42 | 109 | 8 | 0 | 0 |
| Chapter 6 | Chapter 6 | Procedure Calls, Interrupts, and Exceptions | 155-178 | 24 | 32 | 2 | 0 | 0 |
| Chapter 7 | Chapter 7 | Programming With General-Purpose Instructions | 179-204 | 26 | 64 | 5 | 0 | 0 |
| Chapter 8 | Chapter 8 | Programming with the x87 FPU | 205-238 | 34 | 56 | 15 | 0 | 0 |
| Chapter 9 | Chapter 9 | Programming with Intel® MMX™ Technology | 239-250 | 12 | 30 | 4 | 0 | 0 |
| Chapter 10 | Chapter 10 | Programming with Intel® Streaming SIMD Extensions (Intel® SSE) | 251-268 | 18 | 35 | 4 | 0 | 0 |
| Chapter 11 | Chapter 11 | Programming with Intel® Streaming SIMD Extensions 2 (Intel® SSE2) | 269-294 | 26 | 56 | 5 | 0 | 0 |
| Chapter 12 | Chapter 12 | Programming with Intel® SSE3, SSSE3, Intel® SSE4, and Intel® AES-NI | 295-318 | 24 | 64 | 15 | 0 | 0 |
| Chapter 13 | Chapter 13 | Managing State Using the XSAVE Feature Set | 319-346 | 28 | 35 | 2 | 0 | 0 |
| Chapter 14 | Chapter 14 | Programming with Intel® AVX, FMA, and Intel® AVX2 | 347-382 | 36 | 28 | 34 | 0 | 0 |
| Chapter 15 | Chapter 15 | Programming with Intel® AVX-512 | 383-398 | 16 | 26 | 7 | 0 | 0 |
| Chapter 16 | Chapter 16 | Programming with Intel® Transactional Synchronization Extensions | 399-406 | 8 | 24 | 1 | 0 | 0 |
| Chapter 17 | Chapter 17 | Control-flow Enforcement Technology (CET) | 407-420 | 14 | 28 | 1 | 0 | 0 |
| Chapter 18 | Chapter 18 | Programming with Intel® Advanced Matrix Extensions | 421-428 | 8 | 9 | 0 | 0 | 0 |
| Chapter 19 | Chapter 19 | Input/Output | 429-434 | 6 | 10 | 1 | 0 | 0 |
| Chapter 20 | Chapter 20 | Processor Identification and Feature Determination | 435-436 | 2 | 4 | 0 | 0 | 0 |
| Appendix A | Appendix A | EFLAGS Cross-Reference | 437-440 | 4 | 2 | 0 | 0 | 0 |
| Appendix B | Appendix B | EFLAGS Condition Codes | 441-442 | 2 | 2 | 0 | 0 | 0 |
| Appendix C | Appendix C | Floating-Point Exceptions Summary | 443-450 | 8 | 8 | 0 | 0 | 0 |
| Appendix D | Appendix D | Guidelines for Writing SIMD Floating-Point Exception Handlers | 451-474 | 24 | 11 | 0 | 0 | 0 |
| Appendix E | Appendix E | Intel® Memory Protection Extensions | 475-486 | 12 | 23 | 0 | 0 | 0 |

### Volume 2

| # | 章/附录 | 标题 | PDF 页 | 页数 | 小节 | 表 | 指令块 | MSR 行 |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Chapter 1 | Chapter 1 | About This Manual | 515-524 | 10 | 12 | 0 | 0 | 0 |
| Chapter 2 | Chapter 2 | Instruction Format | 525-596 | 72 | 88 | 74 | 0 | 0 |
| Chapter 3 | Chapter 3 | Instruction Set Reference, A-L | 597-1220 | 624 | 303 | 106 | 229 | 0 |
| Chapter 4 | Chapter 4 | Instruction Set Reference, M-U | 1221-1962 | 742 | 256 | 24 | 238 | 0 |
| Chapter 5 | Chapter 5 | Instruction Set Reference, V | 1963-2682 | 720 | 259 | 43 | 247 | 0 |
| Chapter 6 | Chapter 6 | Instruction Set Reference, W-Z | 2683-2752 | 70 | 31 | 0 | 29 | 0 |
| Chapter 7 | Chapter 7 | Safer Mode Extensions Reference | 2753-2794 | 42 | 23 | 13 | 8 | 0 |
| Chapter 8 | Chapter 8 | Instruction Set Reference Unique to Intel® Xeon Phi™ Processors | 2795-2834 | 40 | 20 | 10 | 19 | 0 |
| Appendix A | Appendix A | Opcode Map | 2835-2864 | 30 | 27 | 0 | 0 | 0 |
| Appendix B | Appendix B | Instruction Formats and Encodings | 2865-2978 | 114 | 38 | 0 | 0 | 0 |
| Appendix C | Appendix C | Intel® C/C++ Compiler Intrinsics and Functional Equivalents | 2979-2994 | 16 | 3 | 0 | 0 | 0 |

### Volume 3

| # | 章/附录 | 标题 | PDF 页 | 页数 | 小节 | 表 | 指令块 | MSR 行 |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Chapter 1 | Chapter 1 | About This Manual | 3047-3056 | 10 | 12 | 0 | 0 | 0 |
| Chapter 2 | Chapter 2 | System Architecture Overview | 3057-3084 | 28 | 39 | 6 | 0 | 0 |
| Chapter 3 | Chapter 3 | Protected-Mode Memory Management | 3085-3100 | 16 | 20 | 2 | 0 | 0 |
| Chapter 4 | Chapter 4 | Paging | 3101-3156 | 56 | 48 | 31 | 0 | 0 |
| Chapter 5 | Chapter 5 | Protection | 3157-3190 | 34 | 46 | 10 | 0 | 0 |
| Chapter 6 | Chapter 6 | Interrupt and Exception Handling | 3191-3248 | 58 | 58 | 14 | 0 | 0 |
| Chapter 7 | Chapter 7 | User Interrupts | 3249-3256 | 8 | 14 | 1 | 0 | 0 |
| Chapter 8 | Chapter 8 | Task Management | 3257-3276 | 20 | 20 | 3 | 0 | 0 |
| Chapter 9 | Chapter 9 | Multiple-Processor Management | 3277-3334 | 58 | 90 | 6 | 0 | 0 |
| Chapter 10 | Chapter 10 | Processor Management and Initialization | 3335-3384 | 50 | 59 | 28 | 0 | 0 |
| Chapter 11 | Chapter 11 | Advanced Programmable Interrupt Controller (APIC) | 3385-3436 | 52 | 77 | 18 | 0 | 0 |
| Chapter 12 | Chapter 12 | Memory Cache Control | 3437-3472 | 36 | 49 | 17 | 0 | 0 |
| Chapter 13 | Chapter 13 | Intel® MMX™ Technology System Programming | 3473-3478 | 6 | 9 | 4 | 0 | 0 |
| Chapter 14 | Chapter 14 | System Programming for Instruction Set Extensions and Processor Extended States | 3479-3490 | 12 | 23 | 3 | 0 | 0 |
| Chapter 15 | Chapter 15 | Power and Thermal Management | 3491-3546 | 56 | 79 | 15 | 0 | 0 |
| Chapter 16 | Chapter 16 | Machine-Check Architecture | 3547-3582 | 36 | 53 | 24 | 0 | 0 |
| Chapter 17 | Chapter 17 | Interpreting Machine Check Error Codes | 3583-3632 | 50 | 61 | 72 | 0 | 0 |
| Chapter 18 | Chapter 18 | Debug, Branch Profile, TSC, and Intel® Resource Director Technology (Intel® RDT) Features | 3633-3700 | 68 | 106 | 24 | 0 | 0 |
| Chapter 19 | Chapter 19 | Last Branch Records | 3701-3708 | 8 | 31 | 4 | 0 | 0 |
| Chapter 20 | Chapter 20 | Performance Monitoring | 3709-3864 | 156 | 142 | 136 | 0 | 0 |
| Chapter 21 | Chapter 21 | 8086 Emulation | 3865-3884 | 20 | 31 | 3 | 0 | 0 |
| Chapter 22 | Chapter 22 | Mixing 16-Bit and 32-Bit Code | 3885-3892 | 8 | 12 | 1 | 0 | 0 |
| Chapter 23 | Chapter 23 | Architecture Compatibility | 3893-3932 | 40 | 130 | 14 | 0 | 0 |
| Chapter 24 | Chapter 24 | Introduction to Virtual Machine Extensions | 3933-3936 | 4 | 9 | 0 | 0 | 0 |
| Chapter 25 | Chapter 25 | Virtual Machine Control Structures | 3937-3970 | 34 | 55 | 29 | 0 | 0 |
| Chapter 26 | Chapter 26 | VMX Non-Root Operation | 3971-3994 | 24 | 29 | 2 | 0 | 0 |
| Chapter 27 | Chapter 27 | VM Entries | 3995-4022 | 28 | 46 | 1 | 0 | 0 |
| Chapter 28 | Chapter 28 | VM Exits | 4023-4056 | 34 | 25 | 24 | 0 | 0 |
| Chapter 29 | Chapter 29 | VMX Support for Address Translation | 4057-4082 | 26 | 26 | 6 | 0 | 0 |
| Chapter 30 | Chapter 30 | APIC Virtualization and Virtual Interrupts | 4083-4100 | 18 | 28 | 1 | 0 | 0 |
| Chapter 31 | Chapter 31 | VMX Instruction Reference | 4101-4132 | 32 | 18 | 1 | 13 | 0 |
| Chapter 32 | Chapter 32 | System Management Mode | 4133-4162 | 30 | 66 | 14 | 0 | 0 |
| Chapter 33 | Chapter 33 | Intel® Processor Trace | 4163-4246 | 84 | 138 | 78 | 0 | 0 |
| Chapter 34 | Chapter 34 | Introduction to Intel® Software Guard Extensions | 4247-4254 | 8 | 15 | 10 | 0 | 0 |
| Chapter 35 | Chapter 35 | Enclave Access Control and Data Structures | 4255-4274 | 20 | 47 | 37 | 0 | 0 |
| Chapter 36 | Chapter 36 | Enclave Operation | 4275-4290 | 16 | 48 | 2 | 0 | 0 |
| Chapter 37 | Chapter 37 | Enclave Exiting Events | 4291-4298 | 8 | 9 | 2 | 0 | 0 |
| Chapter 38 | Chapter 38 | Intel® SGX Instruction References | 4299-4454 | 156 | 45 | 86 | 32 | 0 |
| Chapter 39 | Chapter 39 | Intel® SGX Interactions with IA32 and Intel® 64 Architecture | 4455-4470 | 16 | 63 | 3 | 0 | 0 |
| Chapter 40 | Chapter 40 | Enclave Code Debug and Profiling | 4471-4480 | 10 | 37 | 0 | 0 | 0 |
| Appendix A | Appendix A | VMX Capability Reporting Facility | 4481-4490 | 10 | 18 | 0 | 0 | 0 |
| Appendix B | Appendix B | Field Encoding in VMCS | 4491-4502 | 12 | 20 | 0 | 0 | 0 |
| Appendix C | Appendix C | VMX Basic Exit Reasons | 4503-4506 | 4 | 1 | 0 | 0 | 0 |

### Volume 4

| # | 章/附录 | 标题 | PDF 页 | 页数 | 小节 | 表 | 指令块 | MSR 行 |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Chapter 1 | Chapter 1 | About This Manual | 4515-4522 | 8 | 12 | 0 | 0 | 0 |
| Chapter 2 | Chapter 2 | Model-Specific Registers (MSRs) | 4523-5066 | 544 | 49 | 473 | 0 | 4090 |

## 3 查一个问题的常规路径

| 问题 | 先看 | 再看 |
| --- | --- | --- |
| 某条指令做什么、影响哪些 flag、异常是什么 | Vol.2 指令页（`x86_lookup.py <MNEMONIC>`） | Vol.1 第 5 章分类总览 + 附录 A EFLAGS 交叉引用 |
| 指令字节怎么编码（前缀/ModR/M/SIB/REX/VEX/EVEX） | Vol.2 第 2 章（p.525-596） | Vol.2 附录 A 操作码表（p.2835+）、附录 B 编码格式（p.2865+） |
| 64 位模式和 32 位模式哪里不同 | Vol.1 第 3 章（p.65-88）、Vol.2 第 2.2 节（p.531-536） | Vol.2 各指令页的 "64-Bit Mode" 列 |
| 保护模式/分页/页表 | Vol.3 第 3-4 章（p.3085-3156） | 页表项格式表 4-14…4-20（p.3126-3131） |
| 中断/异常/IDT/异常向量 | Vol.3 第 6 章（p.3191-3248） | 异常向量表 6-1（p.3192-3193）、Vol.2 各指令的 Exceptions 节 |
| 多核/缓存一致性/原子操作 | Vol.3 第 9 章（p.3277-3334）、第 12 章（p.3437-3472） | `LOCK`/`XCHG`/`MFENCE` 指令页 |
| APIC/x2APIC/IPI | Vol.3 第 11 章（p.3385-3436） | `IA32_APIC_BASE` MSR、CPUID 叶 1FH/0BH |
| VMX/虚拟化 | Vol.3 第 24-31 章（p.3933-4132） | 附录 A VMX capability（p.4481-4490）、附录 B VMCS 字段编码（p.4491-4502）、附录 C 退出原因（p.4503-4506） |
| SGX | Vol.3 第 34-40 章（p.4247-4480） | `ENCLS/ENCLU/ENCLV` 叶子表（p.4249-4250） |
| 某个 MSR 的地址/位域 | Vol.4 第 2 章（p.4523+，`--msr` 查询） | Vol.3 对应功能章（如 `IA32_EFER` 在 p.3065） |
| CPUID 叶子 | Vol.2 CPUID 指令页（p.813-857，`data/cpuid_leaves.csv`） | Vol.3 第 20 章（型号/家族）、第 11 章（拓扑） |
| 性能事件/PEBS/LBR/PT | Vol.3 第 18-20/33 章 | Vol.4 的 `IA32_PERF_*`、`IA32_RTIT_*` MSR |
| 写/读 16/32 位汇编（MBR、保护模式、分页） | `10-assembly-language.md` + `doc/codeOfAssembly` | Intel SDM 对应页（复位/描述符/分页） |
| 写/读 64 位汇编、和 C 互操作 | `11-assembly-to-x86-64.md` | 平台 ABI 官方文档（非 SDM） |

## 4 引用约定与页码换算

- 本知识库格式：`p.<PDF 页>（Vol.<n> <章>-<页>，§<节号>）`；示例 `p.3107（Vol.3A 4-7，§4.2）`。
- PDF 页就是阅读器里输入的页码（1-based）；`data/page_labels.csv` 的列是 `pdf_page,vol,printed,first_line`。
- 章节起始页来自 PDF 书签（`data/chapters.csv` / `sections.json`），比目录页（TOC）可靠；TOC 的印刷页码有前导点线，不要直接当 PDF 页。
- 指令页的印刷页码在页眉第 1 行或第 3 行，例如 `4-280 Vol. 2B`；不同卷的页眉顺序会变（`Vol. 2A 2-1` vs `2-2 Vol. 2A`），
  自动抽取时两种都处理了（见 `ai/intel-x86/tools/build_index.py`）。

## 5 数据文件（`data/`）能回答什么

| 文件 | 能回答 | 不能回答 |
| --- | --- | --- |
| `chapters.csv` / `chapter_stats.csv` | 某章在 PDF 哪几页、体量多大 | 章内细节 |
| `sections.json` | 任一 PDF 书签小节（3,869 条）的节号/标题/页 | 正文句子 |
| `instructions.csv` / `mnemonics.csv` | 某个助记符的定义页范围（815 块、1,148 助记符） | 指令语义细节（需回原文页） |
| `tables.csv` / `figures.csv` | 表/图编号、标题、所在页（1,610 / 609） | 表格单元格数值 |
| `msrs.csv` | Vol.4 表格行（地址、名称、页；4,090 行，含型号重复行与拆行导致的缺行） | 完整位域定义（回原页） |
| `cpuid_leaves.csv` | 132 个 CPUID 叶子/子叶概览与其页 | 每个 bit 的完整定义 |
| `exceptions.csv` / `eflags.csv` / `paging_bits.csv` | 常用位/向量速查 | 各处理器差异 |
| `asm_chapters.csv` / `asm_sections.csv` | 汇编书 17 章 / 187 小节的 PDF 页 | 正文内容（需回原文页） |
| `asm_code_files.csv` | 汇编书 23 个 `.asm` 源码的章/行数/位数标记 | 代码语义 |
| `asm_verification.csv` | 汇编样本 MBR 签名/GDT 常量/SDM 布局校验（38 项全 OK） | 运行行为 |

> 数据是"索引"，不是"内容"：任何影响设计/安全的结论都要回原文页确认。`msrs.csv` 对跨行的扩展地址 MSR（`0C000_xxxxH`、`4000_xxxxH`）
> 有拆行丢失，不要用它断言"某 MSR 不存在"。

## 6 工具链

| 工具 | 用法 | 说明 |
| --- | --- | --- |
| `extract_sdm.py` | `python extract_sdm.py [--start N] [--end N]` | PDF→`work/pages.jsonl`（每页 vol/printed/text） |
| `build_index.py` | `python build_index.py` | 生成章节/小节/指令/表/图/MSR 索引 |
| `build_extra.py` | `python build_extra.py` | 生成章节统计、CPUID、异常、EFLAGS、分页位 |
| `show_pages.py` | `python show_pages.py 3101 3116` | 打印提取文本（带页标签） |
| `x86_lookup.py` | `python x86_lookup.py MOV` / `--section 4.5` / `--table 4-5` / `--msr IA32_APIC_BASE` | 查 SDM 索引 |
| `extract_asm_book.py` | `python extract_asm_book.py` | 汇编书 PDF→JSONL（257 页） |
| `build_asm_index.py` | `python build_asm_index.py` | 生成汇编书章节/小节/源码索引 |
| `asm_lookup.py` | `python asm_lookup.py 11.2` / `--chapter 11` / `--code c16` | 查汇编书 |
| `verify_asm_samples.py` | `python verify_asm_samples.py` | MBR 签名/GDT 常量/SDM 布局校验（38 项） |
| `kb_check.py`（可选） | `python kb_check.py` | 校验数据计数与索引一致性 |

运行前提：`pypdf` 装在临时目录（本机为 `%TEMP%\pdfdeps`），见 `ai/intel-x86/README.md`。
`data/` 与 `work/` 均由脚本生成，不要手改；hand-edit 会在下一次重建时丢失。

## 7 阅读这本手册的 7 个陷阱

1. **页码每章重置**：`3-19` 不是 PDF 第 319 页；同一条指令在 Vol.2A/2B/2C 的页眉格式还不一样。
2. **编号作用域是"章"**：`Table 4-5` 在 Vol.1 和 Vol.3 都存在且内容不同（Vol.1 是浮点格式，Vol.3 是页表项）。
3. **指令按字母序而非功能分组**：找"所有字符串指令"应查 Vol.1 第 5 章分类表，再回 Vol.2 各指令页。
4. **同一名字在多个卷出现**：`CPUID` 既是 Vol.2 指令页（p.813-857），又在 Vol.3 第 20 章讲用法；`IA32_EFER` 在 Vol.3 p.3065 有位图、Vol.4 有 MSR 条目。
5. **"Reserved" 不等于"可忽略"**：操作码表空白单元、EVEX 的 P[3]/P[10]、VMCS 保留位、CR/页表保留位都可能触发 #UD/#GP；
   写模拟器/解码器时按原表逐位检查。
6. **模型相关（model-specific）到处存在**：MSR、缓存/TLB 尺寸、性能事件、CPUID 部分叶子；手册给的是架构允许范围，具体 CPU 用 CPUID/MSR 枚举。
7. **版本会移除特性**：Vol.1 第 2.4/2.5 节专门列"计划移除/已移除"的 ISA 特性（p.62-64 附近），写兼容层时要读。

## 8 本知识库的边界

- 不是替代原书：`01…11` 是精读笔记 + 导航；具体位域/伪代码/异常条件以原 PDF 指令页和表格为准。
- 汇编书是 2012 年 16/32 位教材，且本 PDF 为选摘版（ch14-17 正文从略）；架构结论一律以 SDM 校核（`10` 篇第 12 节列出差异）。
- 2023-06 版之后新增的指令/扩展不在范围内；若 CPUID 报出本手册没有的位，查更新的 SDM 或 Intel ISA 扩展文档。
- 文本提取可能丢失特殊符号（数学符号/上标）；遇到 `:=`、`IF…FI` 伪代码请对照原页。
