# Intel x86 知识库（基于 Intel SDM 325462-080US，2023 年 6 月）

本目录是从 `doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf` 提炼的 Intel 64 / IA-32 知识库。
原书为 **Intel® 64 and IA-32 Architectures Software Developer's Manual, Combined Volumes 1, 2A-D, 3A-D, 4**，
Order Number **325462-080US**，2023 年 6 月，共 **5066 个 PDF 页**。配套 skill 在 `ai/skills/intel-x86/SKILL.md`。

## 文件导航

| 文件 | 内容 |
| --- | --- |
| `00-index.md` | 全书地图、卷/章页码、引用约定、数据文件与工具、覆盖统计、如何检索 |
| `01-architecture.md` | 第 1 卷：执行环境、模式、寄存器、内存模型、寻址、栈与过程调用、I/O |
| `02-instruction-encoding.md` | 第 2 卷前半：指令格式、前缀、ModR/M/SIB、REX、VEX/EVEX、异常分类 |
| `03-instruction-reference.md` | 第 2 卷指令参考：页面模板、查找方法、指令族索引、操作码表使用 |
| `04-system-programming.md` | 第 3 卷：分段、分页、保护、中断异常、任务、多处理器、APIC、缓存与内存类型、SMM |
| `05-virtualization-and-security.md` | VMX（VMCS/EPT/VM entry/exit）、SMX、SGX、CET、MPX、Intel PT |
| `06-performance-and-monitoring.md` | 缓存/TLB、内存类型与序列化、性能监控、LBR、RDT、电源与热管理 |
| `07-tables-and-formats.md` | 速查表：EFLAGS、条件码、异常向量、控制寄存器、页表项位、CPUID 叶子、MSR、VMCS 区域 |
| `08-glossary.md` | 术语表（含首次出现位置） |
| `09-study-plan.md` | 5066 页学习路线、按目标的取舍、覆盖清单 |
| `10-assembly-language.md` | 汇编开发：NASM、MBR、实模式硬件、保护模式、GDT/LDT/TSS/门、分页、任务切换（《x86汇编语言：从实模式到保护模式》+ SDM 对照） |
| `11-assembly-to-x86-64.md` | 64 位汇编/ABI：NASM-64、System V/Windows 调用约定、syscall、PIE、工具链、迁移清单 |
| `data/` | 机器生成索引：章节、3,869 个小节、815 个指令块 / 1,148 个助记符、1,610 张表、609 张图、4,090 行 MSR、CPUID 叶子等 |
| `../notes` | 原 `doc/intel/notes` 的早期摘录仍保留，仅作历史参考 |

## 引用约定

所有事实标注 **PDF 页**（PDF 阅读器页码，1-based）、**印刷页**（书页眉/页脚，如 `Vol.2B 4-35`）和**节号**，例如：

> 64 位模式默认操作数大小是 32 位，可用 REX.W 提升为 64 位（p.66，Vol.1 3-2，§3.1.1）。

- PDF 页 = 源 PDF 的物理页，1..5066；用 `data/page_labels.csv` 换算印刷页。
- 卷页范围：Vol.1 = p.3-486，Vol.2 = p.487-2994，Vol.3 = p.2995-4506，Vol.4 = p.4507-5066。
- 原文的 "Volume 1/2A…/3A…/4" 与本知识库的 `01…06` 文件不是一一对应：第 2 卷拆到 `02`（格式）与 `03`（指令参考），
  第 3 卷拆到 `04`（系统）、`05`（虚拟化/安全）、`06`（性能）。

## 数据与工具

| 产物 | 说明 |
| --- | --- |
| `data/manifest.json` | 卷/章范围、各类计数 |
| `data/chapters.csv` | 81 个章/附录条目及页范围 |
| `data/sections.json` | 3,869 个 PDF 书签小节（节号、标题、页、卷） |
| `data/instructions.csv` | 815 个指令定义块（助记符组、描述、页范围） |
| `data/mnemonics.csv` | 1,148 个助记符 → 指令块/页 |
| `data/tables.csv` / `figures.csv` | 1,610 张表 / 609 张图的编号、标题、页 |
| `data/msrs.csv` | 4,090 行 Vol.4 MSR 表行（地址、名称、页） |
| `data/cpuid_leaves.csv` | CPUID 叶子索引（132 条，来自 Vol.2A CPUID 指令页） |
| `data/exceptions.csv` | 0-21 号异常/NMI 向量表 |
| `data/eflags.csv` | EFLAGS/RFLAGS 位表 |
| `data/paging_bits.csv` | 分页结构项常用位 |
| `data/chapter_stats.csv` | 每章页数/小节/表/指令/MSR 统计 |
| `ai/intel-x86/tools/` | `extract_sdm.py`（PDF→JSONL）、`build_index.py`、`build_extra.py`、`show_pages.py`、`x86_lookup.py`；汇编书：`extract_asm_book.py`、`build_asm_index.py`、`show_asm_pages.py`、`asm_lookup.py`、`verify_asm_samples.py` |
| `data/asm_*` | 汇编书章节/小节（187）/23 个源码文件/38 项样本验证 |

检索示例（在仓库根执行，需把 `%TEMP%\pdfdeps` 加入 `PYTHONPATH` 以加载 pypdf，见 `ai/intel-x86/README.md`）：

```powershell
python ai/intel-x86/tools/x86_lookup.py MOV
python ai/intel-x86/tools/x86_lookup.py --section 4.5
python ai/intel-x86/tools/x86_lookup.py --msr IA32_APIC_BASE
python ai/intel-x86/tools/show_pages.py 3101 3116
```

## 覆盖与边界

- **100% 页面已机器提取**（5,066 页，约 1,200 万字符）；全部 3,869 个 PDF 小节、815 个指令块、1,610 张表已建立页索引。
- 补充教材：`doc/codeOfAssembly/`（《x86汇编语言：从实模式到保护模式》，2012；选摘 257 页，正文 ch1-13，ch14-17 从略、源码在）用于汇编开发实战，见 `10/11` 篇。
- 本知识库是**结构化精读 + 索引**，不是逐字重写 5,066 页：核心章节（卷 1 第 3-7 章、卷 2 第 2 章、卷 3 第 2-6/11-12/24-33 章、卷 4 第 2 章）按页精读；
  其余章节以小节标题、表/图索引和要点导航覆盖（见 `09-study-plan.md` 的覆盖清单）。
- 原书是 2023 年 6 月版；更新的指令（如后续 APX/AVX10）不在本文档内。以 PDF 为准，不以本知识库替代原书。
- 文本提取对少量符号字体有缺失（pypdf 对 CFF Type1 字体的提示），遇到公式/特殊符号请看原 PDF 页。
