# 07 速查表与格式（位、向量、寄存器、CPUID、MSR、VMX）

> 本文件把散落在各卷的高频"位/编号/地址"集中成表，全部标注原书页。表值以原书为准；
> 型号相关（MSR/事件/cache/TLB）只给架构字段，具体 CPU 用 CPUID/MSR 枚举。
> 缩写：`p.` = PDF 页；`Vol.` = 印刷卷/页。

## 1 EFLAGS/RFLAGS 位表

复位值 `00000002H`（bit1 恒 1）（p.79，Vol.1 3-15，§3.4.3）。状态位 0/2/4/6/7/11，控制位 10，系统位 8/9/12-14/16-21（p.79-81，§3.4.3）。

| 位 | 名称 | 类别 | 含义 | 出处 |
| ---: | --- | --- | --- | --- |
| 0 | CF | Status | Carry: unsigned carry/borrow out of MSB; also bit-test result | p.80-81（§3.4.3） |
| 1 | 1 | Reserved | always 1 | p.80-81（§3.4.3） |
| 2 | PF | Status | Parity: even parity in least-significant byte | p.80-81（§3.4.3） |
| 3 | 0 | Reserved | always 0 | p.80-81（§3.4.3） |
| 4 | AF | Status | Auxiliary Carry out of bit 3 (BCD) | p.80-81（§3.4.3） |
| 5 | 0 | Reserved | always 0 | p.80-81（§3.4.3） |
| 6 | ZF | Status | Zero result | p.80-81（§3.4.3） |
| 7 | SF | Status | Sign (copy of result MSB) | p.80-81（§3.4.3） |
| 8 | TF | System | Trap: single-step | p.80-81（§3.4.3） |
| 9 | IF | System | Interrupt enable for maskable interrupts | p.80-81（§3.4.3） |
| 10 | DF | Control | Direction for string instructions | p.80-81（§3.4.3） |
| 11 | OF | Status | Signed overflow | p.80-81（§3.4.3） |
| 12 | IOPL | System | I/O privilege level (bits 13:12) | p.80-81（§3.4.3） |
| 14 | NT | System | Nested task | p.80-81（§3.4.3） |
| 15 | 0 | Reserved | always 0 | p.80-81（§3.4.3） |
| 16 | RF | System | Resume flag (debug restart) | p.80-81（§3.4.3） |
| 17 | VM | System | Virtual-8086 mode | p.80-81（§3.4.3） |
| 18 | AC | System | Alignment check / SMAP access control | p.80-81（§3.4.3） |
| 19 | VIF | System | Virtual interrupt flag | p.80-81（§3.4.3） |
| 20 | VIP | System | Virtual interrupt pending | p.80-81（§3.4.3） |
| 21 | ID | System | CPUID identification support | p.80-81（§3.4.3） |

- 64 位 RFLAGS：低 32 位同 EFLAGS，高 32 位保留（p.82，§3.4.3.4）。
- 系统位不能由应用直接改；IF 受 CPL/IOPL 约束（p.81，§3.4.3.3）。
- EFLAGS 交叉引用（指令→flag）见 Vol.1 附录 A（p.437-440，表 A-1）；条件码见附录 B（p.441-442，表 B-1）。

## 2 条件码（Jcc/SETcc/CMOVcc/FCMOVcc）

| 码 | 助记符（同义） | 条件 | 测试的 flag | 含义 |
| ---: | --- | --- | --- | --- |
| 0 | O | OF=1 | OF | 溢出 |
| 1 | NO | OF=0 | OF | 未溢出 |
| 2 | B / NAE / C | CF=1 | CF | 低于（无符号） |
| 3 | NB / AE / NC | CF=0 | CF | 不低于 |
| 4 | E / Z | ZF=1 | ZF | 相等/零 |
| 5 | NE / NZ | ZF=0 | ZF | 不等/非零 |
| 6 | BE / NA | CF=1 或 ZF=1 | CF/ZF | 低于或等于 |
| 7 | A / NBE | CF=0 且 ZF=0 | CF/ZF | 高于 |
| 8 | S | SF=1 | SF | 符号 |
| 9 | NS | SF=0 | SF | 非符号 |
| 10 | P / PE | PF=1 | PF | 偶校验 |
| 11 | NP / PO | PF=0 | PF | 奇校验 |
| 12 | L / NGE | SF≠OF | SF/OF | 小于（有符号） |
| 13 | NL / GE | SF=OF | SF/OF | 不小于 |
| 14 | LE / NG | ZF=1 或 SF≠OF | ZF/SF/OF | 小于或等于 |
| 15 | NLE / G | ZF=0 且 SF=OF | ZF/SF/OF | 大于 |

（p.441-442，Vol.1 B-1/B-2，§B.1；"above/below" 用于无符号，CF；"greater/less" 用于有符号，SF/OF。）

## 3 异常/中断向量表

向量 0-31 架构保留；32-255 用户定义（p.3191-3193，Vol.3A 6-2/6-3，表 6-1）。

| 向量 | 助记符 | 描述 | 类型 | 错误码 | 来源 |
| ---: | --- | --- | --- | --- | --- |
| 向量 | 助记符 | 描述 | 类型 | 错误码 | 来源 |
| ---: | --- | --- | --- | --- | --- |
| 0 | #DE | Divide Error | Fault | No | DIV/IDIV |
| 1 | #DB | Debug Exception | Fault/Trap | No | instruction/data/I-O breakpoints, single-step |
| 2 | NMI | Nonmaskable Interrupt | Interrupt | No | external NMI pin / APIC NMI message |
| 3 | #BP | Breakpoint | Trap | No | INT3 |
| 4 | #OF | Overflow | Trap | No | INTO |
| 5 | #BR | BOUND Range Exceeded | Fault | No | BOUND |
| 6 | #UD | Invalid Opcode | Fault | No | UD / reserved opcode |
| 7 | #NM | Device Not Available | Fault | No | x87 or WAIT/FWAIT with CR0.TS/EM |
| 8 | #DF | Double Fault | Abort | Yes (0) | exception while delivering an exception |
| 9 | — | Coprocessor Segment Overrun (reserved) | Fault | No | not generated after Intel386 |
| 10 | #TS | Invalid TSS | Fault | Yes | task switch or TSS access |
| 11 | #NP | Segment Not Present | Fault | Yes | segment register load / system segment |
| 12 | #SS | Stack-Segment Fault | Fault | Yes | stack operations / SS load |
| 13 | #GP | General Protection | Fault | Yes | protection checks |
| 14 | #PF | Page Fault | Fault | Yes | any memory reference |
| 15 | — | Intel reserved | — | No | do not use |
| 16 | #MF | x87 FPU Floating-Point Error | Fault | No | x87 / WAIT/FWAIT |
| 17 | #AC | Alignment Check | Fault | Yes (0) | unaligned data reference at CPL3 with AM/AC |
| 18 | #MC | Machine Check | Abort | No | model-dependent machine-check |
| 19 | #XM | SIMD Floating-Point Exception | Fault | No | SSE/SSE2/SSE3 FP instruction |
| 20 | #VE | Virtualization Exception | Fault | No | EPT violation with EPT-violation #VE control |
| 21 | #CP | Control Protection Exception | Fault | Yes | CET RET/IRET/RSTORSSP/SETSSBSY/ENDBR |

注：`#DF` 错误码恒 0；`#AC` 错误码为 0；`#CP` 错误码给原因；`#MC` 无架构错误码（p.3192-3193 表 6-1 注）。
64 位模式还可用 #VE（20）注入 EPT violation；#CP（21）由 CET 产生。

## 4 控制寄存器常用位

| 寄存器 | 位 | 名称 | 作用 | 出处 |
| --- | ---: | --- | --- | --- |
| CR0 | 0 | PE | 保护模式使能 | p.3085（Vol.3A 3-1）；p.3101 |
| CR0 | 16 | WP | 写保护：为 0 时 supervisor 可写只读页 | p.3101（§4.1） |
| CR0 | 29 | NW | not write-through（与 CD 组合，见 12.5.1） | p.3449（§12.5.1） |
| CR0 | 30 | CD | cache disable：no-fill 模式 | p.3446/3448（§12.5.1） |
| CR0 | 31 | PG | 分页使能 | p.3101（§4.1） |
| CR2 | 全 | 页错误线性地址 | #PF 时由硬件写入 | p.3069（§2.5） |
| CR3 | 3:0/11:0 | PWT/PCD/PCID | 一级页表缓存属性；PCID 模式低 12 位是 PCID | p.3069；p.3112-3114（§4.5） |
| CR4 | 4 | PSE | 32 位分页 4 MiB 页 | p.3101（§4.1） |
| CR4 | 5 | PAE | 物理地址扩展 | p.3101 |
| CR4 | 7 | PGE | 全局页使能 | p.3101；p.3449 |
| CR4 | 12 | LA57 | 5-level paging | p.3101 |
| CR4 | 17 | PCIDE | PCID 使能 | p.3101；p.3112 |
| CR4 | 18 | OSXSAVE | 允许 XGETBV/XSETBV | p.3077（§2.6） |
| CR4 | 20 | SMEP | supervisor 不能执行 user 页 | p.3101；§4.6 |
| CR4 | 21 | SMAP | supervisor 显式访问 user 页受 AC 控制 | p.3101；§4.6 |
| CR4 | 22 | PKE | 用户 protection key 使能 | p.3101；§4.6 |
| CR4 | 23 | CET | CET 使能 | p.3101 |
| CR4 | 24 | PKS | supervisor protection key 使能 | p.3101 |
| CR8 | 7:0 | TPR | 64 位模式任务优先级（APIC TPR 影子） | p.3070（§2.5） |

## 5 分页模式与页表项位

四种模式的选择表见 `04-system-programming.md` §3.1（p.3101-3102）。页表项通用位（4/5-level 表 4-19/4-20，p.3130-3131；
PAE 表 4-10/4-11，p.3118-3119；32 位表 4-5/4-6）：

| 位 | 名称 | 含义 |
| ---: | --- | --- |
| 位 | 名称 | 含义 |
| ---: | --- | --- |
| 0 | P | Present: entry is usable; if 0 the walk stops with a page fault |
| 1 | R/W | 0 = read-only for supervisor (writes from CPL3 are always denied when 0) |
| 2 | U/S | 0 = supervisor-mode page; 1 = user-mode permitted |
| 3 | PWT | Page-level write-through (memory type / PAT interaction) |
| 4 | PCD | Page-level cache disable; PCD=1 forces UC |
| 5 | A | Accessed; set by hardware when the entry is used |
| 6 | D | Dirty; set by hardware on write (page-table entries and large-page entries) |
| 7 | PS/PAT | PS in PDE/PDPTE: 0=next level, 1=large page; PAT in PTE / large-page entries |
| 8 | G | Global translation (CR4.PGE=1); not flushed by MOV CR3 without PCID flush |
| 11 | R | HLAT restart bit (ordinary paging: ignored) |
| 12 | PAT | PAT selector in large-page entries |
| 52 | Ignored | bits 62:52 ignored in 4/5-level entries except protection key bits 62:59 |
| 59 | PK | Protection key (bits 62:59) used when CR4.PKE or CR4.PKS = 1 |
| 63 | XD | Execute-disable (needs IA32_EFER.NXE=1) |

补充：
- 4-level：PTE 的 PAT 在 bit 7；PDE/PDPTE 大页时 PAT 位置不同（p.3128-3131，§4.5.4）。
- EPT 页表项使用 R/W/X 而非 x86 的 R/W/U/S；见 `05-virtualization-and-security.md` §1.6（p.4060-4064，§29.3.2）。
- PK（protection key）在 4/5-level PTE 的 bits 62:59；CR4.PKE/PKS 使能（p.3130-3131；p.3141-3145，§4.6.2）。
- XD 位（bit 63）需 IA32_EFER.NXE=1，否则保留（p.3130-3131）。

## 6 CPUID 叶子索引（架构部分）

完整列表见 `data/cpuid_leaves.csv`（31 条含子叶，来自 Vol.2A CPUID 指令页 p.813-857）。
常用叶子：

| 叶 | 标题/描述 | PDF 页 | 印刷页 |
| --- | --- | ---: | --- |
| 0H | EAX Maximum Input Value for Basic CPUID Information. | 814 | 3-218 |
| 01H | EAX Version Information: Type, Family, Model, and Stepping ID (see Figure 3-6). | 814 | 3-218 |
| 02H | EAX Cache and TLB Information (see Table 3-12). | 814 | 3-218 |
| 03H | EAX Reserved. | 814 | 3-218 |
| 04H | Deterministic Cache Parameters Leaf | 814 | 3-218 |
| 05H | MONITOR/MWAIT Leaf | 815 | 3-219 |
| 06H | Thermal and Power Management Leaf | 816 | 3-220 |
| 07H | Structured Extended Feature Flags Enumeration Leaf | 817 | 3-221 |
| 09H | Direct Cache Access Information Leaf | 820 | 3-224 |
| 0AH | Architectural Performance Monitoring Leaf | 821 | 3-225 |
| 0BH | Extended Topology Enumeration Leaf | 821 | 3-225 |
| 0DH | Processor Extended State Enumeration Main Leaf | 822 | 3-226 |
| 0FH | Intel® Resource Director Technology (Intel® RDT) Monitoring Enumeration Sub-leaf | 824 | 3-228 |
| 10H | Intel® Resource Director Technology (Intel® RDT) Allocation Enumeration Sub-leaf | 824 | 3-228 |
| 12H | Intel® SGX Capability Enumeration Leaf, Sub-leaf 0 | 825 | 3-229 |
| 14H | Intel® Processor Trace Enumeration Main Leaf | 826 | 3-230 |
| 15H | Time Stamp Counter and Nominal Core Crystal Clock Information Leaf | 827 | 3-231 |
| 16H | Processor Frequency Information Leaf | 828 | 3-232 |
| 17H | System-On-Chip Vendor Attribute Enumeration Main Leaf | 828 | 3-232 |
| 18H | Deterministic Address Translation Parameters Main Leaf | 829 | 3-233 |
| 19H | Key Locker Leaf | 830 | 3-234 |
| 1AH | Native Model ID Enumeration Leaf | 831 | 3-235 |
| 1BH | For details on this sub-leaf, see “INPUT EAX = 1BH: Returns PCONFIG Information” on page 3-252. | 831 | 3-235 |
| 1CH | Last Branch Records Information Leaf | 831 | 3-235 |
| 1DH | Tile Information Main Leaf | 832 | 3-236 |
| 1EH | TMUL Information Main Leaf | 832 | 3-236 |
| 1FH | V2 Extended Topology Enumeration Leaf | 832 | 3-236 |
| 20H | Processor History Reset Sub-leaf | 833 | 3-237 |
| 80000000H | EAX Maximum Input Value for Extended Function CPUID Information. | 834 | 3-238 |
| 80000001H | EAX Extended Processor Signature and Feature Bits. | 834 | 3-238 |
| 80000008H | EAX Linear/Physical Address size. | 835 | 3-239 |

- CPUID 执行前先检查 EFLAGS.ID（p.435）；`EAX=0` 返回最大基本叶和 "GenuineIntel"（p.435，§20.1.1）。
- 扩展叶先查 `80000000H`；物理地址宽度用 `80000008H`（p.835；Vol.3 p.3106，§4.1.4）。
- 拓扑：优先叶 1FH（V2），其次 0BH（p.821-822/832-833）；x2APIC ID 在叶 0BH/1FH 的 EDX（p.822）。
- 性能监控：叶 0AH 版本/计数器/事件（p.821）；XSAVE：叶 0DH（p.822-823）；AMX：1DH/1EH（p.832）。
- 型号/家族：叶 01H EAX（p.814）；频率：15H/16H（p.827-828）；混合核：1AH（p.831）。

## 7 MSR 速查（架构常用）

完整 MSR 表见 `data/msrs.csv`（4,090 行，Vol.4 第 2 章 p.4523-5066）与 `x86_lookup.py --msr <name>`。
下表只列本知识库各章反复引用的 MSR；地址列为十六进制：

| 地址 | 名称 | 用途 | 出处 |
| --- | --- | --- | --- |
| C0000080H | IA32_EFER | SCE/LME/LMA/NXE 等（长模式使能） | Vol.3 p.3064-3065（§2.2）；Vol.4 索引 p.4928 |
| 10H | IA32_TIME_STAMP_COUNTER | TSC（R/W） | Vol.4 p.4526 |
| 1BH | IA32_APIC_BASE | APIC 基址/使能/BSP | Vol.4 p.4526；Vol.3 p.3391-3392 |
| 3AH | IA32_FEATURE_CONTROL | VMX/SMX 等特性锁定位 | Vol.4 p.4526 |
| 3BH | IA32_TSC_ADJUST | TSC 调整 | Vol.4 p.4528 |
| 48H | IA32_SPEC_CTRL | 推测执行控制 | Vol.4 p.4528 |
| 49H | IA32_PRED_CMD | 预测屏障命令 | Vol.4 p.4529 |
| 1B0H | IA32_ENERGY_PERF_BIAS | 能耗/性能偏好（0-15） | Vol.3 p.3495（§15.3.4） |
| 198H | IA32_PERF_STATUS | 当前 P-state 状态 | Vol.3 p.3491（§15.1） |
| 199H | IA32_PERF_CTL | P-state 目标/禁止 Turbo | Vol.3 p.3491/3494-3495 |
| E7H / E8H | IA32_MPERF / IA32_APERF | P-state 硬件协调反馈 | Vol.3 p.3492（§15.2） |
| 770H-775H | IA32_PM_ENABLE/HWP_* | HWP 使能/能力/请求/中断 | Vol.3 p.3496-3497（§15.4） |
| 186H | IA32_PERFEVTSELx | 性能事件选择（每计数器一个） | Vol.3 p.3711-3713（§20.2.1） |
| 0C1H | IA32_PMCx | 通用性能计数器 | Vol.3 p.3711-3712（§20.2.1） |
| 309H-30BH | IA32_FIXED_CTR0-3 | 固定性能计数器 | Vol.3 p.3717-3718（§20.2.2） |
| 277H | IA32_PAT | 页属性表（8 entry，PA0-PA7） | Vol.3 p.3469-3472（§12.12）；地址在 p.3470 |

- MSR 作用域（thread/core/module/die/package）见 Vol.4 p.4523（§2.1 前）；同一 MSR 在不同家族可能不同。
- 扩展地址 MSR（`0C000_xxxxH`、`4000_xxxxH`）在 Vol.4 表格中会跨行，`msrs.csv` 可能缺行；以原页为准。
- 写 MSR 前必须确认 CPUID/`IA32_VMX_*`/`IA32_ARCH_CAPABILITIES` 等能力位；不存在则 #GP（Vol.4 §2.1，p.4523）。

## 8 VMX 基本退出原因（Basic Exit Reasons）

`VM-exit` 原因低 16 位是 basic reason；完整表见 Vol.3D 附录 C（p.4503-4506，表 C-1）。常用值：

| 值 | 含义 | 值 | 含义 |
| ---: | --- | ---: | --- |
| 0 | 异常或 NMI（exception bitmap/NMI exiting） | 30 | I/O 指令 |
| 1 | 外部中断 | 31 | RDMSR |
| 2 | 三重故障 | 32 | WRMSR |
| 7 | 中断窗口 | 33 | VM-entry 失败：guest state 非法 |
| 8 | NMI 窗口 | 34 | VM-entry 失败：MSR 加载失败 |
| 9 | 任务切换 | 41 | VM-entry 失败：机器检查事件 |
| 10 | CPUID | 43 | TPR below threshold |
| 12 | HLT | 44 | APIC access |
| 14 | INVLPG | 45 | virtualized EOI |
| 16 | RDTSC | 46 | 访问 GDTR/IDTR |
| 17 | RSM | 47 | 访问 LDTR/TR |
| 18 | VMCALL | 48 | EPT violation |
| 19-27 | VMCLEAR/VMLAUNCH/VMPTRLD/VMPTRST/VMREAD/VMRESUME/VMWRITE/VMXOFF/VMXON | 49 | EPT misconfiguration |
| 28 | CR 访问 | 50 | INVEPT |
| 29 | MOV DR | 53 | INVVPID |

- 完整清单含 3-6（INIT/SIPI/SMI）、11 GETSEC、13 INVD、15 RDPMC、36 MWAIT、37 MTF、39 MONITOR、40 PAUSE、
  51 RDTSCP、52 preemption timer、54 WBINVD、55 XSETBV、56 APIC write、57 RDRAND、58 INVPCID、59 VMFUNC、60 ENCLS、
  61 RDSEED、62 PML full、63/64 XSAVES/XRSTORS、65 PCONFIG、66 SPP、67/68 UMWAIT/TPAUSE、69 LOADIWKEY、70 ENCLV、
  72/73 ENQCMD/S PASID failure、74 bus lock、75 instruction timeout（p.4503-4506）。
- 33/34/41 是 **VM-entry failure** 的"exit reason"，不是普通 VM exit；VM entry 失败还可能用 VM-instruction error 定位（第 27 章）。

## 9 VMCS 字段编码（附录 B，p.4491-4502）

- VMCS 字段用 32 位编码；附录 B 表给出 **字段名 → 编码 → 宽度/类型**。写 VMM 时应直接查表，不要记数字。
- 字段分六类：guest-state、host-state、VM-execution controls、VM-exit controls、VM-entry controls、VM-exit information（第 25 章 §25.3，p.3937-3940）。
- VMCS 区域分：VMCS revision identifier、launch state、指示器、字段区域（第 25 章 §25.2，p.3937-3940）。
- VMREAD/VMWRITE 对 64 位字段要分两次 32 位访问（高/低），顺序/宽度见附录 B；VMCS 指针必须 4 KiB 对齐（第 25 章）。
- VMCS 的 "VM-instruction error" 字段在 VM entry/VMX 指令失败后给出原因码（第 25/27 章；`VMREAD` 编码见附录 B）。

## 10 访问权限与模式速查

| 操作/指令 | 需要的条件 | 出处 |
| --- | --- | --- |
| MOV CRn/DRn | CPL0（CR8 仅 64 位） | p.3069-3070（§2.5） |
| LGDT/LIDT/LLDT/LTR | CPL0 | §2.8（p.3079-3084） |
| IN/OUT/INS/OUTS | CPL<=IOPL，或 I/O bitmap 允许 | p.431-433（Vol.1 §19.5） |
| CLI/STI | CPL<=IOPL | p.431-433（Vol.1 §19.5） |
| RDMSR/WRMSR | CPL0 + MSR 存在 | 指令页 p.1757-1758/2691-2692；Vol.4 |
| RDTSC | CR4.TSD=0 或 CPL0 | 指令页；第 18 章 §18.17 |
| HLT | CPL0 | 指令页 p.1084 |
| INVPG/INVPCID | CPL0 | 指令页 p.1129-1130/1131-1133 |
| XSAVE/XRSTOR | CR4.OSXSAVE=1 + XCR0 状态 | p.319/§13；p.3077-3078 |
| XGETBV/XSETBV | CPL0（XSETBV）；CR4.OSXSAVE=1 | p.3077（§2.6） |
| RDPKRU/WRPKRU | 用户态可读 PKRU（WRPKRU 需 CR4.PKE） | p.3078（§2.5） |

## 11 本章结论

- 写 OS/模拟器/VMM 时把本文件当"常量表"：EFLAGS 位、条件码、异常向量、CR/页表位、CPUID 叶、MSR、VMX 退出原因。
- 所有位表都以原书页为准；尤其页表项位在不同分页模式/EPT 下语义不同（P/RW/US vs R/W/X），不能混用。
- MSR 地址的权威来源是 Vol.4 表 2-2 与各家族表；本文件只列常用项，完整查询用 `data/msrs.csv`。
- VMX 的 exit reason 33/34/41 是 VM-entry failure，不是普通 exit；排查 VMM 问题时先区分这条。
- 型号相关字段（MSR、PMU 事件、cache/TLB 参数）必须用 CPUID/MSR 枚举，不能写死。
