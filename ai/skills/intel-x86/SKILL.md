---
name: intel-x86
description: 在 iwant 里处理 x86/Intel 64 相关任务前加载。基于 Intel SDM（325462-080US，2023-06，5066 页）与《x86汇编语言：从实模式到保护模式》的体系结构与汇编开发知识库：指令编码/语义、分页与保护、中断异常、多核与内存序、APIC、VMX/SGX/CET/PT、MSR/CPUID、NASM/MBR/保护模式/分页/64 位 ABI。给出查找路径、硬约束清单、常见错误与验证方法。
---

# Intel x86 体系结构技能卡

## 何时用我

- 要写/改 x86 解码器、模拟器、JIT、反汇编器、汇编器；
- 要写 OS 内核/驱动相关代码：页表、IDT/GDT/TSS、上下文切换、系统调用入口、MCE/SMM；
- 要写 VMM/hypervisor 或分析虚拟化行为：VMCS、EPT、VM exit；
- 要解释某条指令的 opcode、operand、flag、异常、模式合法性；
- 要查某个 CPUID 叶、MSR、控制寄存器/页表位、VMX 退出原因；
- 要判断"这个行为是架构保证还是型号相关"。

## 事实来源与引用规则

- 唯一权威：`doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf`
  （Intel SDM 合订本，Order **325462-080US**，**June 2023**，**5,066 PDF 页**；`data/manifest.json` 可核对）。
- 引用格式：`p.<PDF 页>（Vol.<卷> <章>-<页>，§<节>）`，例如 `p.3101（Vol.3A 4-1，§4.1）`。
  PDF 页就是阅读器页号；`data/page_labels.csv` 可查印刷页。
- 卷页范围：Vol.1 = p.3-486；Vol.2 = p.487-2994；Vol.3 = p.2995-4506；Vol.4 = p.4507-5066。
- 任何"必须/禁止/保留位/异常条件"的结论都要能指到页；查不到就写"需查原书页/需实测确认"，不要凭记忆编位号。
- 型号相关（cache/TLB 尺寸、PMU 事件、部分 MSR/CPUID）必须用 CPUID/MSR 枚举，不能当成架构常量。

## 知识库地图（`doc/intel/x86-kb/`）

| 需要 | 读 |
| --- | --- |
| 全书地图/引用/检索/阅读陷阱 | `00-index.md` |
| 模式、寄存器、EFLAGS、内存模型、栈/调用、I/O、CPUID | `01-architecture.md` |
| 指令格式、前缀、ModR/M+SIB、REX/VEX/EVEX、异常分类 | `02-instruction-encoding.md` |
| 指令页模板、助记符查找、代表指令、操作码附录 | `03-instruction-reference.md` |
| 分段、分页、保护、中断/异常、任务、多核/内存序、APIC、缓存/MTRR/PAT、SMM | `04-system-programming.md` |
| VMX/VMCS/EPT/APICv、SMX、SGX、CET、MPX、Intel PT | `05-virtualization-and-security.md` |
| 缓存/MESI、调试寄存器、LBR、PMU/PEBS、RDT、电源/HWP、MCE | `06-performance-and-monitoring.md` |
| EFLAGS/条件码/异常向量/CR/页表/CPUID/MSR/VMX 退出原因速查 | `07-tables-and-formats.md` |
| 术语 | `08-glossary.md` |
| 学习路线、自查题、覆盖清单 | `09-study-plan.md` |
| 汇编开发：NASM、MBR、实模式硬件、保护模式、门/TSS、分页、任务切换（书+SDM 对照） | `10-assembly-language.md` |
| 64 位汇编/ABI：调用约定、syscall、PIE、工具链、迁移 | `11-assembly-to-x86-64.md` |

数据与工具：`doc/intel/x86-kb/data/`（章节/小节/指令/表/图/MSR/CPUID/异常/EFLAGS/页表位），
`ai/intel-x86/tools/`（`extract_sdm.py`、`build_index.py`、`build_extra.py`、`show_pages.py`、`x86_lookup.py`）。

## 查找工作流

```powershell
# 0) 一次性准备（pypdf 装到临时目录；已有可跳过）
python -m pip install --target %TEMP%\pdfdeps pypdf
set PYTHONPATH=%TEMP%\pdfdeps

# 1) 指令：助记符 → PDF 页范围
python ai/intel-x86/tools/x86_lookup.py MOV
#    输出示例：MOV pages 1255-1263 vol 2B printed 4-35  Move

# 2) 看原文（页码来自上一步）
python ai/intel-x86/tools/show_pages.py 1255 1263

# 3) 节号 → 页
python ai/intel-x86/tools/x86_lookup.py --section 4.5       # 同名节多处时看 vol 区分
# 4) 表号 → 页（同名表在不同卷存在，先用 vol 确认）
python ai/intel-x86/tools/x86_lookup.py --table 4-5
# 5) MSR（Vol.4 表；含型号重复行）
python ai/intel-x86/tools/x86_lookup.py --msr IA32_APIC_BASE
```

手工路径（无工具时）：
1. **指令**：Vol.2 第 3-6 章按字母序（A-L p.597-1220、M-U p.1221-1962、V p.1963-2682、W-Z p.2683-2752）；
   VMX 指令在 Vol.3 第 31 章（p.4101-4132），SGX 在 Vol.3 第 38 章（p.4299-4454），SMX `GETSEC` 在 Vol.2 第 7 章（p.2753-2794）。
2. **编码**：Vol.2 第 2 章（p.525-596）+ 附录 A（p.2835-2864）+ 附录 B（p.2865-2978）。
3. **系统**：Vol.3 第 2-6 章（p.3057-3248）、第 9-12 章（p.3277-3472）。
4. **VMX**：Vol.3 第 24-31 章（p.3933-4132）+ 附录 A/B/C（p.4481-4506）。

## 汇编开发（16/32 位 → 保护模式 → 64 位）

### 教材与边界

- 教材：`doc/codeOfAssembly/`（《x86汇编语言：从实模式到保护模式》，2012）。**PDF 为选摘版**：257 页，正文 ch1-13；p.257 标注 ch14-17“内容从略”，但源码 `booktool/c14…c17` 完整，`10-assembly-language.md` 已据源码补讲。
- 书是 16/32 位入门，**不是 SDM**：复位向量/模式集合/分页/任务切换等必须以 SDM 校核；差异表在 `10-assembly-language.md` §12。
- 机器索引：`asm_lookup.py --chapter 11`、`asm_lookup.py 8.3`、`asm_lookup.py --code c16`；样本校验：`verify_asm_samples.py`（38/38 OK）。

### NASM/裸机速查（书实例）

1. `nasm -f bin` 输出纯二进制；MBR 必须 512 字节且最后两字节 `55 AA`（书 p.62；平台约定）。
2. `SECTION … align=16 vstart=0x7c00` 或 `org` 声明加载地址；`$`=当前汇编地址、`$$`=段起始；MBR 填充 `times 510-($-$$) db 0`（`c08_mbr.asm:9`、`c06_mbr.asm:55`）。
3. 标号是**汇编地址**（从 0 起），被加载到 0x7C00 后数据须用 `0x7c00+label`（`c05_mbr.asm:47`）或令 DS=0x7C0（`c06_mbr.asm:13`）。
4. `[bits 16]`/`[bits 32]` 决定默认操作数/地址大小；`loop` 在 32 位用 ECX（书 p.87）。
5. 显存 0xB8000：偶偏移字符、奇偏移属性（0x07=黑底白字）；光标端口 0x3D4/0x3D5（书 p.63-69；`c08.asm:51`）。
6. ATA PIO：0x1F2 扇区数、0x1F3-0x1F5 LBA[23:0]、0x1F6=0xE0|LBA[27:24]、0x1F7=0x20 读命令、状态 `and al,0x88; cmp al,0x08`、0x1F0 读 256 字（`c08_mbr.asm:79-131`；`c17_mbr.asm:142-196`）。
7. IVT 在 0x00000，向量 n 地址 = n*4；`iret` 返回；PIC EOI 写 0x20/0xA0；RTC 0x70/0x71（书第 9 章；`c09_1.asm`）。
8. 进保护模式固定顺序：建 GDT → `lgdt` → 开 A20（端口 0x92 bit1，平台约定）→ `cli` → CR0.PE=1 → **远跳转** `jmp dword 0x0008:flush` → 加载数据/栈选择子（`c11_mbr.asm:19-57`；SDM p.3069-3076、p.3101）。
9. 描述符/选择子：选择子 bits15:3=索引、bit2=TI、bits1:0=RPL；GDT 界限=字节数-1；0# 空描述符全 0（书 p.210-220；SDM p.3060、p.3093-3094）。
10. 32 位 TSS 偏移：4/8=ESP0/SS0、28=CR3、32=EIP、36=EFLAGS、96=LDT、100=T、102=I/O 位图（`c14_core.asm:690-715`；SDM p.3260-3261）。
11. 分页最小骨架：PDT 4KB 对齐 → 自映射最后 PDE → PDE/PTE 的 P|R/W=0x3 → `mov cr3` → CR0.PG=0x80000000 → 用 `0xFFFFF000` 自映射窗口改表 → 高端映射后调整 GDTR/ESP（`c16_core.asm:923-975`、`c17_mbr.asm:91-139`；SDM p.3101-3131）。
12. 64 位模式：硬件任务切换不可用（SDM p.3262/p.3275）；用平坦地址 + 4-level 页表 + 平台 ABI；System V 参数 RDI/RSI/RDX/RCX/R8/R9、16B 栈对齐、128B 红区；Windows 参数 RCX/RDX/R8/R9、32B shadow space、16B 对齐（`11-assembly-to-x86-64.md`，ABI 非 SDM）。

### 汇编开发硬约束

13. MBR 不是“操作系统文件”：没有 ELF/PE 头，BIOS 只按 512B+55AA 识别；不要写文件系统/重定位假设。
14. 段间调用/返回：`call far [mem]`、`retf`；跨特权级必须走门（调用门/中断门），不能直接 `retf` 到低特权（书第 14 章源码；SDM p.3157-3175）。
15. GDT/LDT/TSS/IDT 的每一项都要按 SDM 位布局手工拼装；书里的常量已逐项校验（`data/asm_verification.csv`）。
16. 打开分页前先建立 identity/低端映射，否则取指/栈会立即 #PF；CR3 是物理地址且 4KB 对齐（SDM p.3101-3114）。
17. 高半区内核要把 GDTR/栈/代码/数据全部映射到高端；只改 EIP 不改 GDTR/ESP 是最常见的 triple fault（`c17_mbr.asm:124-139`）。
18. 书/笔记里的“8086 复位 CS:IP=FFFF:0000”不等于 386+ 状态；现代复位是 CS=F000/base=FFFF0000/EIP=FFF0 → 0xFFFFFFF0（SDM p.3339）。
19. 8259A PIC/RTC/A20 端口是 PC 平台约定，不是 SDM 架构；现代系统用 APIC（SDM 第 11 章）与 ACPI。

## 写代码前的硬约束清单（x86 特有，逐条检查）

### 解码器/模拟器
1. 指令最大 **15 字节**；超过 #GP（p.544）。
2. 前缀 4 组；F2/F3/66 可能是 mandatory prefix；重复/冲突前缀行为保留（p.525-527）。
3. 64 位模式：REX 必须紧邻 opcode；`0100WRXB`；32 位写零扩展；8/16 位写不扩展；REX 下 AH/BH/CH/DH 不可编码（p.532-534）。
4. `mod=00,r/m=101` 在 64 位 = RIP+disp32；RBP/R13 无位移必须用 `mod=01,disp8=0`（p.536）。
5. VEX：C5/C4 开头；与 LOCK/66/F2/F3/REX 混用 #UD；VEX.vvvv 反码；VEX.128 清 YMM 高位（p.537-543）。
6. EVEX：62H 开头；P[3]=0、P[10]=1、mmm ∈ {1,2,3,5,6}；k0 不能作谓词；disp8 要乘 tupletype 的 N；
   XCR0 状态不满足会 #UD（p.561-569）。
7. 立即数在最后；64 位立即数只 MOV r64, imm64（p.535）。
8. 指令页 `Op/En` 决定操作数编码方式；`Operation` 是语义，`Exceptions` 才列异常（p.615、p.1500）。

### 分页/保护/中断
9. 分页模式由 CR0.PG、CR4.PAE、IA32_EFER.LME、CR4.LA57 共同决定（p.3101-3102）。
10. 4-level 线性地址 48 位、5-level 57 位；MAXPHYADDR = CPUID.80000008H:EAX[7:0]（p.3106）。
11. 页表项：P/RW/US/PWT/PCD/A/D/PS/PAT/G/XD/PK；4-level 的 PTE.PAT 在 bit7，大页时 PAT 在 bit12（p.3128-3131）。
12. canonical 违规：普通内存引用 #GP，隐式栈引用 #SS（p.74）。
13. #PF 错误码与 CR2；修改页表后必须 INVLPG/INVPCID/重载 CR3（p.3135-3140、§4.7）。
14. IDT 256 门；中断门清 IF、陷阱门不清；64 位模式 TSS 只用于 RSP0-2/IST/I/O bitmap（p.3200-3201、p.3257）。
15. 64 位模式**不支持**硬件任务切换/任务门（p.3262；p.3275，§8.7）。

### 多核/内存序
16. Intel-64 内存序：读不重排读；写不重排更早读；写不重排写（非临时流写/快串除外）；读可越过不同地址的写，不能越过同地址写；
    读/写不越过 I/O、locked、序列化指令；fence 的先后约束见 p.3283-3289。
17. LOCK 只对合法读-改-写内存指令；XCHG 隐含 LOCK；P6+ 若目标完全在一行 WB 缓存内可用 cache locking（p.3280-3282）。
18. 信号量必须同地址/同长度；不要用 WC 内存；不要在含信号量的行做非临时写（p.3280）。

### VMX
19. VM entry 必须通过控制检查 + guest state 检查 + MSR 加载 + 事件注入；失败查 VM-instruction error（第 27 章）。
20. VMCS 字段编码查附录 B；64 位字段分高低 32 位访问；VMCS 指针 4 KiB 对齐（p.3937-3940、p.4491-4502）。
21. EPT 页表项是 R/W/X（无 U/S）；EPT violation 可转 #VE；VPID 是 16 位 TLB 标记（p.4057-4064）。
22. VMX 基本退出原因：0 异常/NMI、10 CPUID、12 HLT、18 VMCALL、28 CR、30 I/O、31/32 MSR、48 EPT violation、49 EPT misconfig、
    33/34/41 是 VM-entry failure（p.4503-4506）。

### 安全/状态
23. SMEP/SMAP/PKE/PKS 是页级访问控制；SMAP 受 EFLAGS.AC 控制（p.3101、§4.6）。
24. CET：影子栈 + IBT，违规 #CP；OS 要保存/恢复 SSP 与 MSR（p.407-420）。
25. SGX：ENCLS/ENCLU/ENCLV 叶子；AEX；EPC 有限；生产/调试 enclave 行为不同（p.4247-4480）。
26. 系统指令（LGDT/LIDT/LLDT/LTR/MOV CR/DR/RDMSR/WRMSR/INVLPG/INVPCID/HLT/CLI/STI）的特权与 #GP 条件先查指令页再写代码（p.3079-3084）。

## 任务模板

### A. "这条指令怎么编码/做什么？"
1. `x86_lookup.py <MNEMONIC>` 得页范围；
2. `show_pages.py` 读 Opcode/Description/Operation/Flags/Exceptions；
3. 用 `07-tables-and-formats.md` 补 EFLAGS/异常向量；
4. 结论写 `p.N（Vol.X c-p，§s）`；多个助记符共用一页时说明各自 opcode。

### B. "实现一个页表/开分页"
1. 读 p.3101-3134（模式/项格式/大页）；
2. 按 `04-system-programming.md` §3.3 顺序：建表 → CR4 → EFER.LME → CR0.PG；
3. 用 `data/paging_bits.csv` 核对位；写完 INVLPG/重载 CR3；
4. 测试：4-level + 2 MiB 大页 + NX + WP 各一例；验证 #PF 错误码。

### C. "写一个 VMCS 字段/控制位"
1. 第 25 章查控制字段；附录 B 查字段编码；
2. 用 `IA32_VMX_*` MSR 的 allowed 位校验（附录 A）；
3. VM entry 前做 guest state 检查；失败读 VM-instruction error；
4. 最小 VM（VMCALL 退出）先跑通，再加 EPT/MSR bitmap/APICv。

### D. "为什么这条指令 #UD/#GP/#PF？"
按顺序查：模式/CPL → 前缀合法性 → opcode 合法性 → ModR/M/SIB 编码 → REX/VEX/EVEX 约束 → CR4/XCR0/EFER 状态 →
异常 bitmap/VMX 控制（VMM 场景）→ 最后才是内存/页表（#PF）。

### E. "性能问题"
先确认测量前提（P-state/HWP/频率、PEBS/PMU 配置），再查缓存类型/MTRR/PAT/大页/内存序，最后才看指令选择；
参考 `06-performance-and-monitoring.md` 与 Vol.3 第 20 章。

### F. "写一个 MBR/裸机程序"
1. 读 `10-assembly-language.md` §3-5；用 `c05`/`c08` 骨架；2. 512B+55AA；3. 用 HexView/bochs/QEMU 验证；4. 需要磁盘加载时复用 `read_hard_disk_0`（ATA PIO）。

### G. "进入保护模式/加载内核"
1. 按 `10-assembly-language.md` §6 顺序：GDT→A20→CLI→PE→far jump；2. 描述符常量用 SDM 位布局核对（`asm_verification.csv`）；3. 分页骨架按 §10；4. 内核头部/SALT/重定位按 `c13`。

### H. "写 64 位汇编与 C 互操作"
1. 读 `11-assembly-to-x86-64.md` §3；2. 对齐 System V/Windows 约定；3. 栈 16B 对齐（Windows +32B shadow）；4. `nasm -f elf64`/`gcc`/`gdb` 验证；5. 有 SIMD 时用未对齐指令或确保对齐。

### I. "从 32 位移植到 64 位"
1. 按 `11-assembly-to-x86-64.md` §6 迁移表；2. 先改 ABI/栈对齐；3. 段间调用改直接调用；4. 硬件任务切换改软件切换；5. 4-level 页表 + EFER.LME/NXE。

## 常见错误（本知识库踩过/易踩）

| 错误 | 后果 | 正确做法 |
| --- | --- | --- |
| 把印刷页 `3-19` 当 PDF 第 319 页 | 引错页/查错章 | 用 PDF 页；`page_labels.csv` 换算 |
| 用 `Table 4-5` 不指定卷 | Vol.1 与 Vol.3 各有一张同名表 | 先确认卷/章 |
| 64 位模式用单字节 INC/DEC | 40H-4F 是 REX，编码错 | 用 FF /0、FF /1（p.532） |
| 忘记 32 位写零扩展 | 64 位结果高位脏 | 写 EAX 即清高 32 位；需要保留用 8/16 位或 movzx（p.77） |
| REX 下用 AH/BH/CH/DH | #UD | 用 SPL/BPL/SIL/DIL（p.532-534） |
| 认为"页面 U/S=0 就绝对安全" | 忽略 SMEP/SMAP/PKE/VMX | 结合 CR4 位与页表属性（§4.6） |
| 把 EPT 权限当页表 U/S | EPT 无 U/S，行为错 | EPT 用 R/W/X + mode-based execute（p.4060-4064） |
| VMCS 字段编码凭记忆 | VM entry 失败/写坏 | 查附录 B，按 allowed 位校验 |
| 把"型号相关"当架构 | 换 CPU 行为变 | CPUID/MSR 枚举 + fallback |
| 只在 WB 内存上验证内存序 | 上真实系统行为不同 | 按 p.3283-3289 写 fence/原子，WC/UC 单独测 |
| 标号地址当实际加载地址用 | 数据访问错位/崩溃 | 用 `0x7c00+label` 或 DS=0x7C0 或 `vstart`/`org`（`c05_mbr.asm:47`） |
| MBR 超过 512B 或漏 55AA | BIOS 不认、直接跳走 | `times 510-($-$$) db 0` + `db 0x55,0xAA` |
| 进保护模式前不刷新 CS/IP | 仍按 16 位译码/triple fault | `jmp dword 0x0008:flush` 后 `[bits 32]`（`c11_mbr.asm:51-55`） |
| 忘记映射 GDTR/栈到高端 | 开分页后立刻 #PF/triple fault | 同步调整 GDT 描述符基址高位、GDTR 与 ESP（`c17_mbr.asm:124-139`） |
| 64 位下用 32 位 ABI 参数寄存器 | 参数错位/崩溃 | 按目标平台 ABI：SysV RDI… / Windows RCX…（非 SDM） |
| 64 位内核照搬硬件任务切换 | 64 位不支持，指令/描述符非法 | 软件上下文切换；TSS 仅 RSP0-2/IST/I/O bitmap（p.3262） |
| 依赖未定义 opcode/Reserved-NOP | 未来 CPU 行为变 | 空白/Reserved 一律不用（p.2835） |

## 验证清单（交付前）

- [ ] 每条指令/位/异常结论都有 `p.N` 页引用，且页码在 1-5066 内；
- [ ] 涉及 64 位模式的代码：REX/默认操作数/栈宽/canonical 全检查过；
- [ ] 涉及页表的代码：模式/项格式/大页/PCID/INVLPG 全检查过；
- [ ] 涉及中断：IDT 门类型/错误码/压栈顺序/IST/CET 全检查过；
- [ ] 涉及 VMX：VMCS 字段编码/allowed 位/entry 检查/exit reason 全检查过；
- [ ] 型号相关行为有 CPUID/MSR 检测与 fallback；
- [ ] 结论中未把"未实测"写成"已验证"；运行期行为无法验证时明确标"需实测确认"。
- [ ] 汇编/裸机：MBR 512B+55AA、保护模式顺序、描述符位布局、分页 identity map、64 位 ABI 栈对齐逐项检查；
- [ ] 汇编样例改动后跑 `verify_asm_samples.py`（38 项）与 `asm_lookup.py` 核对页。

## 参考

- `doc/intel/x86-kb/`（本技能的知识库，10 个文件 + data + 工具说明）
- `doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf`（原文，5,066 页）
- `doc/intel/` 下四卷单独 PDF（页码与合订本不同，引用时注明）
- `ai/intel-x86/tools/`（提取/索引/查询/校验工具）
- `doc/codeOfAssembly/`（《x86汇编语言：从实模式到保护模式》PDF + c05-c17 源码）
- `doc/intel/x86-kb/10-assembly-language.md`、`11-assembly-to-x86-64.md`（汇编开发专题）
