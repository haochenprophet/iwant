# 04 系统编程（Vol.3：分段、分页、保护、中断、多核、APIC、缓存、SMM）

> 对应 Vol.3 第 2-23 章与第 32 章（p.2995-3932、p.4133-4162）。本章按"系统程序员必须实现的顺序"组织：
> 系统寄存器 → 分段 → 分页 → 保护 → 中断/异常 → 任务 → 多处理器 → 初始化 → APIC → 缓存/内存类型 → SMM → 兼容性。
> 页码规则：`p.<PDF 页>（Vol.3x <章>-<页>，§<节>）`。

## 1 系统级寄存器总表

| 寄存器 | 作用 | 出处 |
| --- | --- | --- |
| GDTR | GDT 线性基址 + 16-bit 限 | p.3060-3062（Vol.3A 2-4/2-6，§2.1.3/2.4.1） |
| IDTR | IDT 基址 + 限（256 个门） | p.3062（§2.4.2）；p.3200-3201（§6.10） |
| LDTR | 当前 LDT 选择子 + 缓存描述符 | p.3060-3062（§2.4.3） |
| TR | 当前 TSS 选择子 + 缓存描述符 | p.3069（§2.4.4） |
| CR0 | PE/PG/WP/CD/NW/AM/NE/TS/EM/MP/ET 等 | p.3069-3076（§2.5） |
| CR2 | 最近一次 #PF 的线性地址；64 位可写全部位 | p.3069（§2.5） |
| CR3 | 一级页表物理基址 + PCD/PWT（PCID 模式下还有 PCID） | p.3069；p.3112-3114（§4.5） |
| CR4 | PAE/PSE/PGE/LA57/PCIDE/SMEP/SMAP/PKE/CET/PKS/OSXSAVE 等 | p.3069-3078（§2.5） |
| CR8 | 64 位模式下的 TPR（任务优先级寄存器） | p.3070（§2.5） |
| IA32_EFER（MSR C0000080H） | SCE(0)/LME(8)/LMA(10,RO)/NXE(11) | p.3064-3065（§2.2）；分页控制位见 p.3101（§4.1） |
| XCR0 | XSAVE 状态组件使能（x87/SSE/AVX/opmask/ZMM_Hi256/Hi16_ZMM/AMX…） | p.3077-3078（§2.6，图 2-8） |
| PKRU | 用户态保护键权限（AD/WD，16 个键） | p.3078（§2.5，图 2-9） |
| IA32_PKRS | 内核态保护键权限 | p.3078（§2.5） |

关键约束（p.3069-3070，§2.5）：
- CR0/CR4 的保留位：CR0[31:0] 保留位写 1 被忽略；CR0[63:32] 与 CR4 保留位写 1 → #GP(0)。
- CR3[63:MAXPHYADDR] 保留位必须为 0；CR2 写入不检查 canonical。
- MOV CR 是特权指令；64 位能力处理器在非 64 位模式执行 MOV CR 会清零高 32 位。
- CR8 只在 64 位模式可见；CR1 保留。

## 2 分段（Protected-Mode Memory Management，Vol.3 第 3 章 p.3085-3100）

### 2.1 描述符表

- GDT/LDT 是 **8 字节描述符数组**，最多 **8,192 项**（2^13）（p.3097，§3.5.1）。
- 选择子：`索引(15:3) | TI(2) | RPL(1:0)`；TI=0 查 GDT、1 查 LDT（Vol.3 p.3060，§2.1.1；p.3097，§3.4.2）。
- 每个段寄存器加载时读描述符并缓存 base/limit/access；之后访问不再读表（p.3060，§2.1.1/2.1.2）。
- 系统段/门描述符类型（表 3-2，p.3098）：LDT=2、32-bit TSS Available=9/Busy=11、Call Gate=12、Interrupt Gate=14、Trap Gate=15；
  64 位模式下 16-bit TSS/任务门/16-bit 门类型保留，9/11 变成 64-bit TSS，12/14/15 变成 64-bit gate。
- 64 位模式：CS/DS/ES/SS 基址按 0 处理，限检查被禁用；FS/GS 仍提供基址（p.3089，§3.2.4）。

### 2.2 三种分段模型（Vol.3 §3.2，p.3085-3089）

- 平坦模型：基址 0、限 4 GiB（或实际内存），代码/数据同段；OS 通常用 FS/GS 线程本地存储（p.3086-3087，§3.2.1）。
- 保护平坦模型：限设成实际内存大小，访问超过限 → #GP（p.3087-3088，§3.2.2）。
- 多段模型：每段独立 base/limit/权限，用于隔离模块/栈（p.3088-3089，§3.2.3）。
- 分页与分段正交：线性地址空间再分页（p.3089，§3.2.5）。

## 3 分页（Vol.3 第 4 章 p.3101-3156）

### 3.1 四种分页模式与选择

| CR0.PG | CR4.PAE | IA32_EFER.LME | CR4.LA57 | 模式 | 线性地址宽度 | 物理地址宽度 |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | X | X | X | 无分页（线性=物理） | — | MAXPHYADDR |
| 1 | 0 | X | X | 32-bit paging | 32 | ≤ 32（PSE-36 可到 36） |
| 1 | 1 | 0 | X | PAE paging | 32 | ≤ 52 |
| 1 | 1 | 1 | 0 | 4-level paging（IA-32e） | 48 | ≤ 52 |
| 1 | 1 | 1 | 1 | 5-level paging | 57 | ≤ 52 |

选择逻辑见 p.3101-3102（§4.1.1）：PG=1 才能开分页；PG 只能在 CR0.PE=1 时设置；PAE=0 → 32-bit；PAE=1 且 LME=0 → PAE；
PAE=1、LME=1、LA57=0 → 4-level；再加 LA57=1 → 5-level。MAXPHYADDR 由 CPUID.80000008H:EAX[7:0] 给出（p.3106，§4.1.4）。

### 3.2 4-level 与 5-level 翻译

- 4-level：CR3 → PML4E → PDPTE → PDE → PTE → 4 KiB 页；或 PDPTE.PS=1 的 1 GiB 页、PDE.PS=1 的 2 MiB 页（p.3102-3111，§4.5）。
- 5-level：在 CR3 与 PML4 之间多一级 PML5（p.3102 表 4-2；p.3120，§4.5）。
- 页表基址都对 4 KiB 对齐；CR3 低 12 位在普通模式是标志位（PCD/PWT，PCID 时低 12 位是 PCID）（p.3112-3114，§4.5）。
- 页表项位（4/5-level，表 4-19/4-20，p.3130-3131）：P/PS 决定是页还是下一级；地址位从 12 或 21/30 开始；bit 63 是 XD（需 NXE=1）；62:59 是 protection key（PKE/PKS 时）。
  常用位速查见 `07-tables-and-formats.md`。
- 大页：PDE.PS=1 → 2 MiB；PDPTE.PS=1 → 1 GiB；PAT 位位置随层级不同（p.3128-3131，§4.5.4）。
- 转换缓存：TLB + paging-structure caches；PCID 允许跨 CR3 保留翻译，INVPCID 可按 PCID 失效（p.3135-3140，§4.10/§4.10.1；INVPCID 指令页 p.1131-1133）。
- 全局页（PTE.G=1）在 CR4.PGE=1 时不被普通 CR3 写刷新（p.3449，§12.5.1；§4.10）。
- 页错误：#PF 使用 CR2 保存线性地址，错误码位见 §4.7（p.3145-3149）；错误码区分 P/W/U/S/RSVD/I/D 与 PK/SGX（以原文表为准）。
- 分页与内存类型：PCD/PWT/PAT 决定页的 effective memory type（§4.9，p.3149-3153）；详见本章第 9 节。
- HLAT：VMX 非根模式下可启用 hypervisor-managed linear-address translation，使用独立 HLAT 页表（p.4057，§29.2；p.3102 控制位）。

### 3.3 开启分页的正确顺序（实践要点）

1. 建好页表并把 CR3 指向一级页表（p.3101）。
2. 设置 CR4.PAE/LA57、IA32_EFER.LME（注意 LME 只能在 PG=0 时改，见 Vol.3 §4.1.2）。
3. 设置 CR0.PG=1；此时 IA32_EFER.LMA 由硬件变 1（p.3101；p.3064）。
4. 用 MOV CR3 / INVPCID / INVLPG 刷新翻译；改页表后按需失效（p.3135-3140）。
5. 分页与分段同时生效时，先过段检查再过页检查；两层的权限都必须允许（§4.6，p.3141-3145）。

## 4 保护（Vol.3 第 5 章 p.3157-3190）

- 四级段特权环（0 最特权..3 最不特权）；页级只有两级：supervisor（U/S=0，CPL<3）与 user（U/S=1）（p.3157，§5）。
- 所有检查在内存周期开始前完成；违规产生异常；与地址翻译并行，无性能损失（p.3157，§5）。
- 检查类别：限检查、类型检查、特权级检查、可寻址域限制、入口点限制、指令集限制（p.3157，§5）。
- 段级访问检查：`max(CPL,RPL) <= DPL` 才能访问数据段；代码段必须 `CPL == DPL` 且 RPL <= CPL（非一致段）；一致段允许 CPL >= DPL（§5.5-5.7，p.3160-3166）。
- 页级：R/W=0 时 supervisor 也不能写（除非 CR0.WP=0）；U/S=0 时 CPL=3 不可访问（p.3141-3145，§4.6）。
- SMEP：CPL<3 不能执行 user 页；SMAP：CPL<3 访问 user 页受 EFLAGS.AC 控制；PKE/PKS：protection key 校验（p.3157 起 §5；p.3141-3145，§4.6；p.3078，§2.5）。
- 特权指令（如 LGDT/LIDT/LLDT/LTR/ MOV CR/MSR/HLT/CLI/STI/INVLPG/INVPCID/WBINVD）在 CPL>0 或 IOPL 不足时 #GP（Vol.3 §2.8，p.3079-3084；具体页见指令页）。

## 5 中断与异常（Vol.3 第 6 章 p.3191-3248）

### 5.1 向量与 IDT

- 向量 0-255；0-31 架构保留，32-255 用户/外部（p.3191，§6.2）。完整向量表见 `07-tables-and-formats.md`（表 6-1，p.3192-3193）。
- IDT 最多 256 个门；IDTR 给基址/限；门类型：中断门（IF 清 0）、陷阱门（IF 不变）、任务门（64 位模式不可用）（p.3200-3201，§6.10；p.3098 表 3-2）。
- 门描述符含目标 CS:EIP（RIP）、DPL、IST 索引（64 位）、P 位；64 位 IDT 门是 16 字节（p.3200-3201，§6.10 图 6-4/6-5；§6.14.5）。
- 中断/异常优先级：见 p.3198-3199 表 6-2；NMI 最高、然后外部中断、然后 fault/trap；同时多个异常时取优先级最高者（§6.9）。
- 异常分类：fault（返回地址=出错指令）/trap（返回地址=下一条）/abort（不可重启），见 p.3195 表 6-5（§6.5）。

### 5.2 压栈与返回

- 同特权级（无栈切换）：压 EFLAGS、CS、EIP（64 位：RFLAGS、CS、RIP；如压错误码则在其前）（p.3196-3197，§6.12）。
- 特权级变化：从 TSS 读新 SS:RSP，压旧 SS:RSP、EFLAGS、CS、RIP（+错误码），清 TF/NT/RF/VM（按门类型/模式）（p.3197，§6.12.1）。
- IST（Interrupt Stack Table）：64 位门可指定 IST 1-7，从 TSS 的 IST 字段取栈；即使不切环也能换栈（p.3197，§6.14.5；p.3258，§8.2.1）。
- IRET/IRETQ：恢复 CS:RIP、RFLAGS、SS:RSP（切环时）；CET 下校验影子栈（p.1134-1147 指令页；Vol.1 第 17 章）。
- 错误码：异常可压错误码（#DF/#TS/#NP/#SS/#GP/#PF/#AC/#CP 等）。错误码含 EXT/IDT/TI 与索引；`#DF` 错误码恒 0（p.3201，§6.13；p.3196 表 6-6）。
- 软件 INT n 不压错误码；用硬件异常处理器处理 INT n 会错位（p.3194，§6.4.2）。

### 5.3 中断门/陷阱门与栈切换

- 中断门清 IF，屏蔽可屏蔽中断；陷阱门保持 IF（p.3200-3201，§6.10）。
- 任务门（legacy）触发任务切换；64 位模式不支持（第 8 章，p.3257 起）。
- 中断到达时若 CPL 变化，必须切到 TSS 指定的新栈；新栈来自 TSS.RSP0（或 IST）；RSP0 必须有效，否则 #TS/#DF（p.3197，§6.12.1；p.3258，§8.2.1）。
- 双故障（#DF）是"处理异常时又出错"的保护；#DF 本身不可恢复时进入 shutdown（p.3210 起，§6.15）。

## 6 任务管理（Vol.3 第 8 章 p.3257-3276）

- TSS 保存任务状态（legacy 上下文：GPR/段寄存器/EFLAGS/EIP/CR3/栈指针/IST/I/O map base 等）；TSS 类型 9/11（available/busy）（p.3098 表 3-2；p.3257-3261）。
- 硬件任务切换由 CALL/JMP/INT 到任务门或 TSS 选择子触发；保存旧任务、加载新任务、置 busy 位（p.3261-3268，§8.3-8.5）。
- **64 位模式不支持硬件任务切换、任务门、16-bit TSS**；TSS 只用于提供 RSP0-2/IST/I/O bitmap（p.3262；p.3275，§8.7；p.3201；Vol.1 p.66）。
  现代 OS 用软件任务切换（保存到内核栈/PCB）。
- LTR 加载 TR；STR 读选择子；TR 不自动保存（p.3069，§2.4.4；p.3260，§8.2.4）。
- TSS 的 I/O map base 指向 64 KiB I/O 权限位图；位图缺省 0 表示允许（Vol.1 p.431-433，§19.5）。

## 7 多处理器（Vol.3 第 9 章 p.3277-3334）

### 7.1 原子性与 LOCK

- 自动原子：XCHG 内存；任务切换时 busy 位测试/置位；段描述符访问位设置（p.3279-3280，§9.1.2.1）。
- LOCK 前缀合法指令：BTS/BTR/BTC、XADD/CMPXCHG/CMPXCHG8B/CMPXCHG16B、XCHG（隐含 LOCK）、
  INC/DEC/NOT/NEG、ADD/ADC/SUB/SBB/AND/OR/XOR（`LOCK` 用于其它指令/无写内存 → #UD）（p.3280，§9.1.2.2）。
- 锁定只保证目标操作数范围的原子；P6 起若被锁地址完全在一行 WB 缓存内，可用 cache locking 而不拉 LOCK#（p.3282，§9.1.4）。
- 对齐建议：8/16/32/64 位自然边界；跨页/跨缓存行的 locked 访问性能差（p.3280）。
- 信号量必须用一致地址/长度访问；不要用 WC 内存做信号量；不要在含信号量的缓存行做非临时写（p.3280）。

### 7.2 Intel-64 内存序模型（p.3282-3289，§9.2）

单逻辑处理器（WB 内存）原则：
- 读不重排读；写不重排更早的读；写不重排写（例外：非临时流写 MOVNTI/MOVNTQ/MOVNTDQ/MOVNTPS/MOVNTPD 与快串操作）；
- 读可与不同地址的更早写重排，但不能与同地址更早写重排；
- 读/写都不能与 I/O、locked、序列化指令重排；
- LFENCE/MFENCE/SFENCE 的先后约束见原文（读不能越过更早 LFENCE/MFENCE；写/CLFLUSH 不能越过更早 LFENCE/SFENCE/MFENCE）。

多处理器附加原则：
- 写由单个处理器发出，所有处理器看到同一顺序；不同处理器的写之间无顺序保证；
- 内存序满足因果（transitive visibility）；任意两个 store 对所有第三方处理器顺序一致；locked 指令有全序（p.3283-3289，§9.2.2/9.2.3.5-9.2.3.9）。
- 字符串快操作（fast-string）允许乱序 store；依赖顺序的代码应在字符串操作后用独立的信号量变量（p.3289，§9.2.4）。
- 实现"自旋锁"时用 `LOCK CMPXCHG`/`XCHG` + `PAUSE`；释放用普通 store 前需保证编译器/CPU 顺序（见 Vol.3 §9.2.5 强化/弱化序的指令）。

### 7.3 缓存一致性与 MESI

- L1D 与 L2/L3 用 MESI（Modified/Exclusive/Shared/Invalid）维护一致性；指令缓存只实现 SI（P6）（p.3445，§12.4）。
- 缓存行状态转换表见 p.3445 表 12-4；自修改/跨修改代码有专门规则（p.3281-3282，§9.1.3；p.3455+，§12.6）。
- 序列化指令（CPUID/IRET/RSM/WBINVD/INVD/INVLPG/INVPCID/LGDT/LIDT/LLDT/LTR/MOV CR/MOV DR/WRMSR/RDMSR/RDTSC 等）会刷新流水线；
  具体清单见 Vol.3 §8.3（串行化指令）与 §2.8（p.3079-3084）。

### 7.4 MP 初始化

- 复位后硬件选一个逻辑处理器为 BSP，其余为 AP；BSP 置 `IA32_APIC_BASE.BSP`（bit 8）=1（p.3392，§11.4.4；p.3277 起 §9.4）。
- BSP 执行 BIOS 初始化，向 AP 发 INIT-SIPI-SIPI（或 INIT + SIPI）；AP 在收到 SIPI 后从 `(SIPI 向量<<12)` 开始执行（p.3277-3281，§9.4；p.3392）。
- AP 的启动代码必须建立自己的页表/栈/APIC，然后进入 OS 调度；BSP 用 ACPI/MADT 或 MP 表描述 APIC ID/拓扑（§9.4.5/9.4.6）。
- 初始化顺序：BIOS 设置 MTRR/APIC/ACPI → BSP 启动 AP → OS 枚举 CPUID/拓扑 → 启动调度。

## 8 处理器初始化（Vol.3 第 10 章 p.3335-3384）

- 复位（RESET）后：CS 选择子 `F000H`、基址 `FFFF0000H`，EIP=`0000FFF0H` → 第一条指令在物理地址 `FFFFFFF0H`；
  CR0 复位值 `60000010H`（CD=1、NW=1、ET=1、PE/PG=0）；EFLAGS=`00000002H`（Vol.3 §10.2.1，p.3339；Vol.1 p.65/79）。
- 实模式初始化：设 GDT/IDT → CR0.PE=1 → 远跳转进入保护模式 → 设 CR4/EFER → 开分页（Vol.3 §10.8，p.3341-3346）。
- 模式切换规则：PE/PG 的修改有严格顺序（先建表后置位）；LME 只能在 PG=0 时改，否则 #GP（Vol.3 §4.1.2；p.3101）。
- INIT 与 RESET 的区别：INIT 不清 cache/FPU 状态、不重置部分 MSR；SIPI 用于 AP 启动（§10.9-10.11，p.3346-3352）。
- 处理器的 MMIO/APIC 区域必须映射为 UC；cache 控制与 MTRR 初始化见第 9 节。

## 9 缓存、内存类型与 MTRR/PAT（Vol.3 第 12 章 p.3437-3472）

### 9.1 内存类型

| 类型 | 语义 | 典型用途 |
| --- | --- | --- |
| UC（Strong Uncacheable） | 不缓存、强序、不合并；每次访问直达内存 | MMIO 有副作用寄存器 |
| UC- | 同 UC，但可被 MTRR 改写为 WC | 兼容/特定平台 |
| WC（Write Combining） | 弱序、可合并写、不缓存读 | 帧缓冲、一次性大块写 |
| WT（Write Through） | 写直达并更新缓存 | 旧式设备共享内存 |
| WP（Write Protected） | 读缓存，写直达并失效 | 只读代码/数据 |
| WB（Write Back） | 默认、最高性能 | 普通内存 |

- 类型由 MTRR（物理区间）与 PAT（页级）共同决定；页级 UC 不能被 MTRR 改为 cacheable；WT 与 WB 冲突时 WT 优先；WC 优先于 WT/WB（p.3450，§12.5.2）。
- PAT 与 MTRR 组合表见 p.3451 表 12-7（PAT entry 由 PTE.PAT/PCD/PWT 选择）；Pentium Pro/II 无 PAT 时用表 12-6（p.3450）。
- CR0.CD/NW 组合：00 正常、01 非法（#GP）、10 no-fill、11 不维持一致性；Pentium 4 起 CD=1 用 no-fill，NW 无关（p.3448-3449，表 12-5）。
- 关闭缓存三步：CD=1、NW=0 → WBINVD → 禁用 MTRR 或全设 UC；否则缓存命中仍然发生（p.3452，§12.5.3）。

### 9.2 缓存控制机制

- 页级：PTE/PDE 的 PCD/PWT/PAT（p.3449，§12.5.1）。
- 全局页：PTE.G + CR4.PGE，CR3 写不刷新（p.3449）。
- MTRR：`IA32_MTRR_CAP`/`IA32_MTRR_DEF_TYPE`/`IA32_MTRRCAP` 等，可变/固定范围；默认类型由 DEF_TYPE 决定（§12.11，p.3455-3466）。
- PAT：`IA32_PAT` MSR（地址 277H，8 个 8-bit entry）；由 PTE.PAT+PCD+PWT 选 entry（§12.12，p.3466-3470）。
- 指令：INVD（不写回，危险）、WBINVD（写回+失效）、CLFLUSH/CLFLUSHOPT/CLWB（按行失效/写回）、
  PREFETCHh、MOVNT*（流写）、SFENCE/LFENCE/MFENCE（§12.5.4/12.5.5，p.3452-3455）。
- 自修改代码：写代码→序列化指令（如 CPUID）→执行；跨修改代码需处理器间同步（§12.6，p.3455+；§9.1.3，p.3281）。

### 9.3 页表与缓存的交互

- 页表访问本身的 memory type 由 CR3.PCD/PWT 与 PTE 的 PCD/PWT/PAT 决定（§4.9，p.3149-3153）。
- A/D 位由硬件更新，可能写回页表；多处理器下页表项更新需要 TLB shootdown（§4.8，p.3145；§4.10，p.3135）。
- 页表项修改后必须 INVLPG/INVPCID/重载 CR3，否则旧翻译可能继续命中（p.3135-3140）。

## 10 APIC（Vol.3 第 11 章 p.3385-3436）

- 本地 APIC 两个职责：接收中断（引脚/内部源/I/O APIC/IPI），发送/接收 IPI（p.3385，§11.1）。
- APIC 寄存器是 **内存映射的 4 KiB 区域**，默认基址 `FEE00000H`，必须映射为 UC（p.3388，§11.4.1）。
- `IA32_APIC_BASE`（MSR 1BH）：bit 8 = BSP、bit 11 = 全局使能、bits 12-35 = APIC 基址；复位值基址 FEE00000H（p.3391-3392，§11.4.3/11.4.4）。
- 存在性：CPUID.01H:EDX[9]；x2APIC：CPUID.01H:ECX[21]（p.3391，§11.4.2；p.3388，§11.3）。
- 寄存器映射（表 11-1，p.3390-3391）：ID(020H)/Version(030H)/TPR(080H)/APR(090H)/PPR(0A0H)/EOI(0B0H)/
  LDR(0D0H)/DFR(0E0H)/SVR(0F0H)/ISR(100-170H)/TMR(180-1F0H)/IRR(200-270H)/ESR(280H)/CMCI(2F0H)/
  ICR(300-310H)/LVT Timer(320H)/Thermal(330H)/PMI(340H)/LINT0(350H)/LINT1(360H)/Error(370H)/
  Timer Initial(380H)/Current(390H)/Divide(3E0H)。
- 关键规则：APIC 寄存器不是 MSR（除 IA32_APIC_BASE）；必须 128 位对齐的 32 位访问；不得用 FP/SIMD 访问 APIC；
  宽寄存器用多次 32 位访问（p.3389，§11.4.1）。
- LVT：每个本地中断源一个表项（向量、投递模式、触发模式、mask 等）；LINT1 可配为 NMI（p.3386，§11.1；§11.5.1）。
- ICR：写 ICR 触发 IPI；目标模式（物理/逻辑）、投递模式（Fixed/NMI/INIT/SIPI/SMI/ExtINT）、目标 APIC ID/逻辑目的（§11.6，p.3400-3410）。
- EOI：中断处理完写 EOI；优先级/ISR/IRR/TMR 决定是否还有 pending（§11.8，p.3410-3415）。
- TPR/PPR：任务优先级；CR8 映射 TPR（64 位模式）（§11.5.2；§2.5）。
- x2APIC：MSR 访问（0x800-0x8FF 区间），32 位 APIC ID，支持更大拓扑；xAPIC→x2APIC 切换不可逆（§11.12，p.3420-3436）。
- APIC 定时器：初始计数/当前计数/分频；周期性/一次性（§11.5.4，p.3395-3400）。
- APIC 虚拟化（VMX APICv）见 `05-virtualization-and-security.md`（Vol.3 第 30 章，p.4083-4100）。

## 11 SMM（Vol.3 第 32 章 p.4133-4162）

- 进入 SMM 唯一途径是 SMI（外部 SMI# 或 APIC SMI）；SMI 保存处理器上下文，切换到 SMRAM 的独立地址空间（p.4133，§32.1）。
- SMM 初始环境：实模式、CR0.PE=CR0.PG=0，可访问 4 GiB；SMI handler 可再切到其它模式（p.4133，§32.1）。
- SMRAM 受芯片组保护（SMRAMC.D_OPEN、TSEG 等）；SMI handler 代码/数据在 SMRAM（§32.2-32.5，p.4134-4145）。
- 保存状态在 SMRAM 的 state save area（含 GPR/段/CR/EFER/MSR），恢复用 RSM（§32.6-32.9，p.4145-4155）。
- SMBASE 决定 state save area 位置；复位默认 `30000H`，可重定位（§32.4，p.4136）。
- 双监视器（dual-monitor）允许 VMM 处理 SMI/SMM（§32.15，p.4155-4162）；与 VMX 交互见 p.4134/§32.1.1。
- RSM 只能在 SMM 执行；SMI 期间所有普通中断被屏蔽（p.4133，§32.1）。

## 12 兼容性（Vol.3 第 21-23 章 p.3865-3932）

- 8086 模拟：实模式/v8086 的地址计算、I/O、中断（第 21 章，p.3865-3884）。
- 16/32 位混合代码：段描述符 D/B 位、调用门/远跳转、栈宽（第 22 章，p.3885-3892）。
- 架构兼容性差异：不同处理器家族在指令/异常/边界行为上的差异（第 23 章，p.3893-3932）。
- 写 OS/模拟器时优先按"架构允许"实现，再用 CPUID/型号识别处理差异；不要依赖未定义行为。

## 13 系统指令速查（Vol.3 §2.8，p.3079-3084）

| 类别 | 指令 | 要点 |
| --- | --- | --- |
| 系统寄存器 | LGDT/LIDT/LLDT/LTR/SGDT/SIDT/SLDT/STR | 特权；加载即缓存描述符 |
| 控制寄存器 | MOV CRn / MOV DRn | CPL0；CR8 仅 64 位 |
| MSR | RDMSR/WRMSR | ECX 地址，EDX:EAX 数据；CPL0；MSR 表在 Vol.4 |
| TLB/缓存 | INVLPG/INVPCID/INVD/WBINVD/CLFLUSH/CLFLUSHOPT/CLWB | INVD 不写回，危险 |
| 序列化 | CPUID/IRET/RSM/RDTSC/RDTSCP/SERIALIZE（新） | 见 §8.3；RDTSC 需 CR4.TSD 检查 |
| 特权控制 | HLT/CLI/STI/CLTS/LMSW/SWAPGS/SYSCALL/SYSRET/SYSENTER/SYSEXIT | 特权/模式相关 |
| FPU/SIMD 状态 | XSAVE/XRSTOR/XSAVEOPT/XSAVEC/XSAVES/XGETBV/XSETBV | XCR0 配置；OS 必须启用 |
| 保护键 | RDPKRU/WRPKRU | 用户态可读 PKRU |

## 14 本章结论

- 系统编程的主线是：CR0/CR4/EFER 决定模式与地址翻译，GDT/IDT/TSS 决定保护与入口，页表决定物理映射与权限，APIC/中断门决定事件投递。
- 分段在 64 位模式基本关闭，但 GDT/IDT/TSS 仍是进入内核的必经结构；TSS 在 64 位只提供 RSP0-2/IST/I/O bitmap。
- 分页模式由 PG/PAE/LME/LA57 四个位组合决定；4-level 48 位、5-level 57 位线性地址，MAXPHYADDR 由 CPUID 报告。
- 保护 = 段级 4 环 + 页级 2 级 + SMEP/SMAP/PKE/PKS/CET；页级 UC 不能被 MTRR 覆盖，WT/WC 有明确优先级。
- 中断/异常入口依赖 IDT 门 + TSS/IST 栈；错误码、压栈顺序、IRET 语义、CET 影子栈是写内核/模拟器最易错的地方。
- 多核正确性依赖 LOCK/原子指令 + Intel-64 内存序 + MESI；写自旋锁、无锁队列、TLB shootdown 前先读 §9.2 的 11 条原则。
- APIC 是内存映射的 4 KiB UC 区域，`IA32_APIC_BASE` 控制使能与基址；IPI/EOI/LVT/TPR 是 SMP 调度与中断路由的核心。
- SMM 是透明的高特权环境，SMI 入口只信 SMRAM；VMM 与 SMM 的交互（dual-monitor）是虚拟化安全的关键。
