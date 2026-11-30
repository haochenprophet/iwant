# 08 术语表

> 术语按英文排序；`p.` 为该概念在 Intel SDM 的主要出处（PDF 页）。中文释义尽量贴原书定义，不引入外部实现细节。

| 术语 | 释义 | 出处 |
| --- | --- | --- |
| A20M# | 兼容 8086 的地址回绕屏蔽（历史特性，现代处理器通过 CR4/IA32_MISC_ENABLE 兼容） | Vol.3 第 23 章 p.3893+ |
| AEX（Asynchronous Enclave Exit） | SGX enclave 在执行中被异步事件（中断/异常/VM exit）打断时的退出机制 | p.4291，§37 |
| APIC | Advanced Programmable Interrupt Controller：本地 APIC + I/O APIC；本地 APIC 内存映射 4 KiB，默认 FEE00000H | p.3385-3392，§11 |
| BSP / AP | Bootstrap Processor / Application Processor：多核启动时先选 BSP，其余 AP 等 SIPI | p.3277 起，§9.4；p.3392 |
| canonical address | 64 位线性地址高位必须全 0 或全 1；否则 #GP/#SS | p.74，Vol.1 §3.3.7.1 |
| CPL | Current Privilege Level：当前代码段特权级 0-3 | p.3158，§5.2 |
| CR0/CR2/CR3/CR4/CR8 | 控制寄存器：模式/页错误地址/页表基址/扩展控制/TPR | p.3069-3078，§2.5 |
| CET | Control-flow Enforcement Technology：影子栈 + IBT，违规 #CP | p.407-420，Vol.1 第 17 章 |
| DPL | Descriptor Privilege Level：描述符特权级 | p.3158，§5.2 |
| EPT | Extended Page Table：VMX 的第二层地址翻译（guest-physical → physical） | p.4057-4064，§29.3 |
| EPCM | Enclave Page Cache Map：EPC 页的元数据（owner/类型/权限） | p.4255 起，第 35 章 |
| EPC / ELRANGE | Enclave Page Cache（受保护物理页）/ enclave 线性地址范围 | p.4248，§34.3；第 35 章 |
| fault / trap / abort | 异常三类：fault 返回出错指令；trap 返回下一条；abort 不可可靠重启 | p.3195，§6.5 |
| GDT / LDT | Global/Local Descriptor Table：段描述符表，最多 8192 项 8 字节描述符 | p.3097，§3.5.1 |
| guest-physical address | VMX 非根模式下、经 EPT 再翻译的物理地址 | p.4057，§29.3 |
| HPA / GPA | Host Physical Address / Guest Physical Address | p.4057，§29.3 |
| HLAT | Hypervisor-managed Linear Address Translation：VMM 提供的线性地址翻译（4/5-level） | p.4057，§29.2 |
| IA-32e mode | 64 位模式 + 兼容模式的统称；由 IA32_EFER.LME/LMA、CR0.PG 决定 | p.65-66，§3.1.1；p.3064，§2.2 |
| IDT | Interrupt Descriptor Table：256 个门，IDTR 指向 | p.3191/3200，§6.2/6.10 |
| IOPL | I/O Privilege Level：EFLAGS 位 12-13，控制 I/O 敏感指令 | p.81，§3.4.3.3；p.431-433，§19.5 |
| IST | Interrupt Stack Table：TSS 中的 7 个备用栈，64 位 IDT 门可索引 | p.3197，§6.14.5；p.3258，§8.2.1 |
| LBR | Last Branch Record：最近分支的 from/to 记录 | p.3701-3708，第 19 章 |
| LVT | Local Vector Table：本地 APIC 各中断源的表项 | p.3386/3395，§11.1/11.5.1 |
| MAXPHYADDR | 最大物理地址宽度，CPUID.80000008H:EAX[7:0] 报告 | p.3106，§4.1.4 |
| MCE / MCA | Machine Check Exception / Architecture：机器检查异常与 MSR 银行 | p.3547-3632，第 16-17 章 |
| MESI | Modified/Exclusive/Shared/Invalid 缓存一致性协议 | p.3445，§12.4 |
| MPK / PKE / PKS | Memory Protection Keys：用户/内核页保护键，PKRU/IA32_PKRS | p.3078，§2.5；§4.6.2 |
| MSR | Model-Specific Register：RDMSR/WRMSR 访问，Vol.4 列表 | p.4523 起，Vol.4 第 2 章 |
| MTRR | Memory Type Range Register：物理区间内存类型 | p.3455-3466，§12.11 |
| NMI | Non-Maskable Interrupt：向量 2，IF 不能屏蔽 | p.3191-3192，§6.2 |
| NX / XD | No-eXecute / eXecute-Disable：页不可执行位，需 IA32_EFER.NXE | p.3130-3131，§4.5 |
| PAT | Page Attribute Table：页级内存类型选择（IA32_PAT） | p.3466-3470，§12.12 |
| PAE | Physical Address Extension：36 位物理地址分页 | p.3102-3103，§4.1；p.3118，§4.4 |
| PCID | Process-Context Identifier：CR3 低 12 位的地址空间标记，减少 TLB 刷新 | p.3112-3114，§4.5；p.3138，§4.10.1 |
| PEBS | Precise Event-Based Sampling：硬件精确采样到 DS 区 | p.3780 起，§20.9 |
| PML4/PML5 | 4-level/5-level 分页的顶层页表 | p.3102-3111，§4.5 |
| PMU | Performance Monitoring Unit：IA32_PERFEVTSELx/IA32_PMCx 等 | p.3709 起，第 20 章 |
| RDT | Resource Director Technology：QM（监控）/ CAT/MBA（分配） | p.3633-3700，第 18 章 |
| RFLAGS/EFLAGS | 标志寄存器；复位值 00000002H | p.79-82，§3.4.3 |
| RPL | Requested Privilege Level：选择子低 2 位 | p.3060，§2.1.1；p.3158，§5.2 |
| SMM / SMRAM | System Management Mode / SMRAM：SMI 进入的独立地址空间 | p.4133-4162，第 32 章 |
| SMEP/SMAP | Supervisor Mode Execution/Access Prevention | p.3101，§4.1；§4.6 |
| Shadow Stack | CET 的只读返回地址栈，RET 时与普通栈比对 | p.407-420，Vol.1 第 17 章 |
| SGX | Software Guard Extensions：enclave 机密性/完整性 | p.4247-4480，第 34-40 章 |
| TLB | Translation Lookaside Buffer：页面翻译缓存 | p.3135-3140，§4.10 |
| TPR | Task Priority Register：APIC 任务优先级（CR8 影子） | p.3070，§2.5；p.3399，§11.5.2 |
| TSC | Time-Stamp Counter：IA32_TSC，RDTSC/RDTSCP 读取 | p.3633-3700，§18.17；Vol.4 p.4526 |
| TSS | Task State Segment：任务状态段；64 位模式只用于 RSP0-2/IST/I/O bitmap | p.3257 起，第 8 章 |
| VEX/EVEX | AVX/AVX-512 指令前缀编码 | p.537-545 / p.560-572，§2.3/2.7 |
| VMCS | Virtual Machine Control Structure：VMX 的控制/状态结构 | p.3937-3970，第 25 章 |
| VMX root / non-root | VMM / guest 所在的两种操作模式 | p.3933，§24.3 |
| VPID | Virtual Processor Identifier：VMX 的 TLB 标记 | p.4057，§29.1 |
| WC / WB / WT / WP / UC | 五种内存类型：写合并/写回/写直达/写保护/强不可缓存 | p.3437-3448，§12.3 |
| XCR0 / XSAVE | 扩展状态组件使能 / 保存恢复指令集 | p.3077-3078，§2.6；p.319-346，第 13 章 |
| XD | 同 NX | p.3130-3131 |
| #AC #BP #CP #DB #DE #DF #GP #MC #MF #NM #NP #OF #PF #SS #TS #UD #VE #XM | 异常助记符，见 `07-tables-and-formats.md` 向量表 | p.3192-3193，表 6-1 |

## 补充：易混词

- **APIC ID vs x2APIC ID**：x2APIC 是 32 位，xAPIC 是 8 位；拓扑枚举用 0BH/1FH（p.822/832）。
- **P-state vs C-state**：P-state 是性能/频率状态（第 15 章），C-state 是睡眠状态（ACPI，SDM 只作背景）。
- **EPT R/W/X vs 页表 R/W/U/S**：EPT 没有 U/S 位；两者不能直接对照（p.4060-4064，§29.3.2）。
- **trap vs interrupt**：trap 是异常（同步），interrupt 是外部/软件中断（异步）；IDT 门也分 interrupt gate/trap gate，二者是不同概念（p.3200，§6.10）。
- **TLB shootdown vs INVLPG**：INVLPG 只失效当前处理器；多核需要 IPI 让其它处理器失效（§4.10）。
