# 28 Intel x86 体系结构知识库

> 来源：`doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf`
> （Intel® 64 and IA-32 Architectures Software Developer's Manual, Combined Volumes 1, 2A-D, 3A-D, 4；
> Order 325462-080US，June 2023，**5,066 PDF 页**，25.4 MB）。
> 交付位置：知识库 `doc/intel/x86-kb/`（10 个文档 + `data/` 机器索引），技能卡 `ai/skills/intel-x86/SKILL.md`，
> 提取/索引工具 `ai/intel-x86/tools/`。
> 规则：本知识库的事实以原 PDF 页为准；引用写成 `p.<PDF 页>（Vol.<卷> <章>-<页>，§<节>）`。

## 1 这是什么

一份"可检索、可引用、可落地"的 Intel x86 知识库，覆盖：

| 主题 | 文档 | 源卷/页 |
| --- | --- | --- |
| 执行环境、模式、寄存器、EFLAGS、内存模型、栈/调用、I/O、CPUID | `doc/intel/x86-kb/01-architecture.md` | Vol.1（p.3-486） |
| 指令编码：前缀/ModR/M/SIB/REX/VEX/EVEX、异常分类、操作码附录 | `doc/intel/x86-kb/02-instruction-encoding.md` | Vol.2A 第 2 章 + 2D 附录 A/B（p.525-596、2835-2978） |
| 指令参考：页面模板、查找方法、代表指令、附录 C | `doc/intel/x86-kb/03-instruction-reference.md` | Vol.2 第 3-8 章 + Vol.3 第 31/38 章（p.597-2834、4101-4454） |
| 分段、分页、保护、中断/异常、任务、多核/内存序、APIC、缓存/MTRR/PAT、SMM | `doc/intel/x86-kb/04-system-programming.md` | Vol.3 第 2-23、32 章（p.3057-3932、4133-4162） |
| VMX/VMCS/EPT/APICv、SMX、SGX、CET、MPX、Intel PT | `doc/intel/x86-kb/05-virtualization-and-security.md` | Vol.3 第 24-40 章 + Vol.1 第 17 章/附录 E + Vol.2 第 7 章 |
| 缓存/MESI、调试寄存器/LBR/PMU/PEBS/RDT、电源/HWP、MCE | `doc/intel/x86-kb/06-performance-and-monitoring.md` | Vol.3 第 12、15-20 章 + Vol.1 第 7 章 |
| 位/向量/寄存器/CPUID/MSR/VMX 退出原因速查 | `doc/intel/x86-kb/07-tables-and-formats.md` | 跨卷 |
| 术语 | `doc/intel/x86-kb/08-glossary.md` | 跨卷 |
| 学习路线/自查题/覆盖清单 | `doc/intel/x86-kb/09-study-plan.md` | — |
| 汇编开发：NASM/MBR/实模式/保护模式/门/TSS/分页/任务切换 | `doc/intel/x86-kb/10-assembly-language.md` | 《x86汇编语言：从实模式到保护模式》+ SDM 对照 |
| 64 位汇编/ABI/工具链 | `doc/intel/x86-kb/11-assembly-to-x86-64.md` | SDM + System V/Windows ABI（非 SDM 已标注） |
| 全书地图/检索/引用规则 | `doc/intel/x86-kb/00-index.md` | — |

## 2 机器索引（`doc/intel/x86-kb/data/`）

| 文件 | 内容 | 计数 |
| --- | --- | ---: |
| `manifest.json` / `chapters.csv` | 卷/章范围、标题 | 4 卷 / 81 章 |
| `sections.json` | PDF 书签小节（节号/标题/页/卷） | 3,869 |
| `instructions.csv` / `mnemonics.csv` | 指令块与助记符→页 | 815 / 1,148 |
| `tables.csv` / `figures.csv` | 表/图编号与页 | 1,610 / 609 |
| `msrs.csv` | Vol.4 MSR 表行 | 4,090 |
| `cpuid_leaves.csv` | CPUID 叶 | 31 |
| `exceptions.csv` | 异常/中断向量 | 22 |
| `eflags.csv` / `paging_bits.csv` | EFLAGS 位 / 页表项位 | 21 / 14 |
| `page_labels.csv` | PDF 页→卷/印刷页 | 5,066 行 |
| `chapter_stats.csv` | 每章页数/小节/表/指令/MSR 统计 | 81 行 |
| `asm_chapters.csv` / `asm_sections.csv` | 《x86汇编语言》章节/小节与 PDF 页 | 17 章 / 187 小节 |
| `asm_code_files.csv` / `asm_verification.csv` | 汇编书 23 个源码；38 项样本/SDM 校验 | 23 / 38（全 OK） |

## 3 怎么用

**技能卡**：在 x86/Intel 64 相关任务开始前加载 `ai/skills/intel-x86/SKILL.md`——它给出硬约束清单、查找工作流、常见错误与验证清单。

**三个高频动作**：

```powershell
# 查指令（返回 PDF 页范围与印刷页）
python ai/intel-x86/tools/x86_lookup.py MOV
# 看原文（PDF 页范围）
python ai/intel-x86/tools/show_pages.py 1255 1263
# 查节/表/MSR
python ai/intel-x86/tools/x86_lookup.py --section 4.5
python ai/intel-x86/tools/x86_lookup.py --table 4-5
python ai/intel-x86/tools/x86_lookup.py --msr IA32_APIC_BASE
```

工具依赖 `pypdf`（临时目录 `%TEMP%\pdfdeps`）与 `work/pages.jsonl`；复现步骤见 `ai/intel-x86/README.md`。

## 4 与 iwant 项目的关系

- iwant 的 `src/` 是 C++11、跨 Windows/Linux 的对象框架；x86 知识库用于：
  - 写/审 `code`、`class`、`file` 等包的**底层实现**时判断 ABI/整数宽度/内存序/对齐/原子性；
  - 实现或评审**解码器/代码生成器/性能工具**时的指令语义与编码；
  - 涉及**虚拟化/安全/固件**（VMX、SGX、SMM、CET）的长期规划时提供架构事实。
- 引用原则与 AGENTS.md 一致：代码结论要 `path/file.cpp:line`；外部架构结论要 `p.N` + 卷/节，未实测不写成已验证。
- 本知识库不替代 `ai/kb/00…27` 的项目知识；它是一份**外部标准**的检索层，与项目文档并列。
- 汇编开发路线：`doc/codeOfAssembly/`（2012 年教材，257 页选摘，正文 ch1-13、ch14-17 从略但源码在）→ `10-assembly-language.md`（NASM/MBR/实模式/保护模式/GDT/LDT/TSS/门/分页/任务切换）→ `11-assembly-to-x86-64.md`（64 位 ABI/工具链）。

## 5 关键结论（背下来最省时间）

1. 64 位模式：16 GPR、默认 32 位操作数、写 32 位零扩展、REX 扩展、RIP-relative、CS/DS/ES/SS 基址 0、canonical 检查。
2. 指令 = 前缀 + opcode + ModR/M(+SIB) + disp + imm；15 字节上限；REX 必须紧邻 opcode；VEX/EVEX 与 legacy 前缀混用 #UD。
3. 分页模式由 PG/PAE/LME/LA57 决定；4-level 48 位、5-level 57 位；MAXPHYADDR 由 CPUID 报告；页表项 P/RW/US/PS/PAT/XD/PK 语义按层级不同。
4. 保护 = 段级 4 环 + 页级 U/S + SMEP/SMAP/PKE/PKS；页级 UC 不能被 MTRR 覆盖，WT 优先 WB，WC 优先 WT/WB。
5. #PF 用 CR2；#DF 错误码 0；异常向量 0-31 保留；中断门清 IF、陷阱门不清；64 位模式 TSS 只供 RSP0-2/IST/I/O bitmap。
6. Intel-64 内存序：读不重排读、写不重排更早读、写不重排写（非临时/快串除外）；读可越过不同地址写；locked 指令有全序。
7. VMX = root/non-root + VMCS + entry/exit；VM entry 要过控制/guest 状态/MSR/事件注入四关；EPT 页项是 R/W/X 而非 U/S。
8. SGX 的信任边界是 enclave 内存与度量，不解决侧信道；CET 用影子栈 + IBT 把控制流完整性搬进硬件。
9. PMU 用 `IA32_PERFEVTSELx`/`IA32_PMCx` 配对；PEBS 低 skid；LBR 短历史；PT 全轨迹；RDT 做资源配额。
10. 所有型号相关项（MSR/cache/TLB/PMU 事件/CPUID 位）必须枚举，不能写死。
11. 16/32 位汇编入门以《x86汇编语言》为教材，但它是 2012 年选摘版：复位向量/模式集合/分页/任务切换等必须以 SDM 校核（差异见 `10-assembly-language.md` 第 12 节）。
12. 64 位汇编与 C 互操作先记 ABI：SysV 参数 RDI/RSI/RDX/RCX/R8/R9 + 16B 栈对齐 + 128B 红区；Windows 参数 RCX/RDX/R8/R9 + 32B shadow space + 16B 对齐。ABI 不是 SDM 内容。

## 6 覆盖与边界（诚实说明）

- **100% 页面已提取**（5,066/5,066）并建立章节/小节/指令/表/图/MSR 索引；任意页可用 `show_pages.py` 打开文本。
- **核心章节按页精读**：Vol.1 第 3/6/19-20 章、Vol.2 第 2 章与代表指令、Vol.3 第 2-6/9-12/24-29/32-34 章、Vol.4 第 2 章开头；
  其余章节以节标题+表/图索引+要点导航覆盖（见 `09-study-plan.md` 的"精读程度"表）。
- 本知识库不是原书的替代：具体位域、伪代码、异常条件最终以原 PDF 页为准；2023-06 之后的新扩展（如 APX/AVX10）不在本 PDF 内。
- 文本提取对少量符号字体有缺失；公式/上下标请对照原页。

## 7 校验

```powershell
# 数据计数（应与本文件第 2 节一致）
Get-Content doc/intel/x86-kb/data/manifest.json | Select-String 'sections|instructions|tables|figures|msrs'
# 工具自检
python ai/intel-x86/tools/x86_lookup.py MOV
python ai/intel-x86/tools/show_pages.py 3101 3102
# 全书页数/卷范围
python -c "import json;m=json.load(open('doc/intel/x86-kb/data/manifest.json'));print(m['pdf_pages'], m['volumes'])"
# 汇编教材索引/校验
python ai/intel-x86/tools/asm_lookup.py --chapter 11
python ai/intel-x86/tools/verify_asm_samples.py   # 38/38 OK
```

## 8 维护

- 源 PDF 更新后：替换 PDF → 跑 `extract_sdm.py` → `build_index.py` → `build_extra.py` → 抽查页标签与计数 → 更新 README/manifest。
- 不要手改 `doc/intel/x86-kb/data/` 与 `ai/intel-x86/work/`（均为生成物）。
- 新增分析文档放在 `doc/intel/x86-kb/`，并在本文件与 `00-index.md` 的导航里登记。
