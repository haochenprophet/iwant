# 06 性能、调试与监控（Vol.1 第 5/7 章 + Vol.3 第 12/15-20 章）

> 本文件汇总"让代码跑得快、测得到、调得动"的体系结构内容：缓存/TLB 与内存类型（Vol.3 第 12 章，p.3437-3472）、
> 调试寄存器与单步（第 18 章，p.3633-3700）、LBR（第 19 章，p.3701-3708）、性能监控（第 20 章，p.3709-3864）、
> 电源/热管理（第 15 章，p.3491-3546）、机器检查（第 16-17 章，p.3547-3632）、以及 Vol.1 第 7 章关于串操作/快串的规则。
> 与内存序相关的硬约束在 `04-system-programming.md` 第 7.2 节，这里不重复。

## 1 性能相关的架构事实（先记这 10 条）

1. MESI 维护数据/统一缓存一致性；P6 的 L1 指令缓存只实现 SI（p.3445，§12.4）。
2. `WB` 是默认内存类型；`WC` 是弱序、可合并写；`UC` 强序、不合并（p.3437-3444，§12.3）。
3. 页级缓存属性由 PTE/PDE 的 PCD/PWT/PAT 决定；MTRR 与 PAT 的优先级与冲突规则见 p.3450（§12.5.2）。
4. CR0.CD=1 进入 no-fill（P4+），NW 无关；关闭缓存必须 CD=1 → WBINVD → MTRR/UC 三步（p.3448-3452，§12.5.1/12.5.3）。
5. 非临时写（MOVNTI/MOVNTDQ/MOVNTPS 等）走 WC/流写，弱序；与普通写的顺序需 fence（p.3283，§9.2.2）。
6. 字符串快操作（fast-string）允许 store 乱序；依赖顺序的代码要加独立信号量（p.3289，§9.2.4；Vol.1 §7.3.9.3，p.197）。
7. `REP MOVSB/STOSB` 在支持 ERMS 的处理器上通常最快；小尺寸/非对齐时可用向量/展开，但以 CPUID 能力与实际测量为准（Vol.1 §7.3.9.2，p.197；ERMS 能力见 CPUID.07H:EBX[9]）。
8. 自修改代码：写代码后必须序列化（如 CPUID）再执行；跨修改需处理器间同步（p.3455+，§12.6；p.3281-3282，§9.1.3）。
9. `PAUSE` 用于自旋等待，减少流水线/功耗惩罚；具体延迟随微架构（Vol.2 PAUSE 页；技能建议：spin 循环必须含 PAUSE）。
10. 大页（2 MiB/1 GiB）减少 TLB 缺失；但页表项更新后要做更大范围失效（p.3109-3111，§4.5.4；p.3135，§4.10）。

## 2 缓存与 TLB 的实用模型

- 层级：L1 数据/指令 → L2 统一 → L3 统一（共享）；实际级数/大小/关联度用 CPUID 枚举（4H/8000001DH 等），不要写死。
- 缓存行大小、TLB 项数、关联度都是**型号相关**；CPUID 叶 04H 给确定型 cache 参数，叶 18H 给确定性地址翻译（TLB）参数（Vol.2 CPUID 页 p.814-833；`data/cpuid_leaves.csv`）。
- TLB 翻译缓存：普通 TLB + paging-structure caches；PCID 允许跨 CR3 保留，VPID 允许跨 VM（p.3135-3140，§4.10；p.4057，§29.1）。
- 全局页（PTE.G=1 + CR4.PGE=1）不随 CR3 写刷新；内核映射常用（p.3449，§12.5.1）。
- TLB shootdown：修改页表项后，对每个可能缓存该翻译的逻辑处理器执行 INVLPG/INVPCID 或重载 CR3；
  多核下要配合 IPI 与内存屏障（p.3135-3140，§4.10）。
- 内存别名（同一物理页映射到多个线性地址）会让缓存属性/一致性复杂化；Intel 不建议（p.3451 脚注）。
- 跨页操作数可能被写两次（页属性不同时）；MMIO 页边界的写要避免跨页（p.3452，§12.5.2.3）。

## 3 内存类型与性能取舍

| 场景 | 建议内存类型 | 理由 |
| --- | --- | --- |
| 普通代码/数据/栈/堆 | WB | 最高性能，缓存一致 |
| 一次性大块读、不再访问 | UC 或 WB+非临时读（视用途） | 避免污染缓存（p.3445，§12.3.2） |
| 只写不读、给设备/其它 agent 看 | UC 或 WC（配合 fence） | WC 合并写，UC 强序（p.3443-3445） |
| 帧缓冲 | WC | 合并写、避免 RFO（p.3445，§12.3.2） |
| MMIO 有读副作用寄存器 | UC（强不可缓存） | 不允许合并/缓存（p.3443-3444） |
| 与设备共享的普通内存 | WB/UC 按协议 | 需要 fence/CLFLUSH 保证可见性 |

- MTRR 是**物理地址区间**，PAT 是**页级**；组合表见 p.3450-3451 表 12-6/12-7。页级 UC 不能被 MTRR 提升为可缓存；WT 优先于 WB；WC 优先于 WT/WB。
- `IA32_PAT`（MSR 277H，p.3470）有 8 个 entry（PA0-PA7）；PTE 的 PAT/PCD/PWT 三位选择 entry（§12.12，p.3469-3472）。
- MTRR 默认类型由 `IA32_MTRR_DEF_TYPE`（2FFH）的 TYPE/E 位决定；固定范围 MTRR 覆盖 0-1MiB（p.3455-3466，§12.11）。
- 修改 MTRR 需要：关中断/停其它 CPU → 改 MSR → WBINVD → 恢复；MTRR 变更后的缓存一致性由软件负责（§12.11.8）。

## 4 调试寄存器与单步（Vol.3 第 18 章 p.3633-3700）

- 8 个调试寄存器：DR0-DR3 断点地址、DR4/DR5 保留（或别名）、DR6 状态、DR7 控制（p.3633-3638，§18.2）。
- DR7 关键字段：L0-L3/G0-G3（局部/全局断点使能）、LE/GE（精确断点，P6 起不实现）、
  GD（general detect：任何 MOV DR 前触发 #DB，供模拟器用）、R/Wn（00 执行/01 写/10 I/O/11 读写）、LENn（1/2/4/8 字节）（p.3636-3638）。
- 64 位模式：DR0-DR7 64 位；DR0-3 全 64 位可写；DR6/DR7 高 32 位保留，写 1 → #GP(0)；MOV DR 忽略操作数大小前缀（p.3639，§18.2.6）。
- 断点范围必须对齐：2 字节按字、4 字节按双字、8 字节按四字；未对齐结果无效；指令断点 LEN 必须 0 且指向首字节/首前缀（p.3638，§18.2.5）。
- 异常：#DB（向量 1）由调试条件触发；#BP（向量 3）由 INT3 触发；INT1 是 #DB（trap），硬件厂商可能占用，软件断点应用 INT3（p.3639-3640，§18.3.1）。
- 单步：EFLAGS.TF=1 在每条指令后 #DB；RF 用于抑制断点重复触发（p.3640+，§18.3.1.1/18.3.2）。
- 调试异常可能是 fault 或 trap：指令断点/一般检测是 fault，数据断点是 trap；#DB 可同时报告多个条件（p.3639）。
- 性能相关：`IA32_DEBUGCTL` 控制 LBR、BTF、TR、BTS 等（p.3633+ §18.4；第 19 章）。

## 5 LBR（Last Branch Records，Vol.3 第 19 章 p.3701-3708）

- LBR 记录最近若干条分支的 from/to（含预测信息），用于 profiling/调试；深度型号相关（CPUID.1CH、`IA32_PERF_CAPABILITIES.LBR_FMT`，p.3707）。
- 关键 MSR（新式 LBR，p.3706，§19.2）：`IA32_LBR_CTL`（LBREn/过滤）、`IA32_LBR_DEPTH`、`IA32_LBR_x_FROM_IP/TO_IP/INFO`、`IA32_LER_*`；
  旧型号专用实现使用 `MSR_LASTBRANCH_*`/`MSR_LBR_SELECT`（p.3706-3707，§19.2/19.4）。
- 使用流程：先按 CPUID.1CH / `IA32_PERF_CAPABILITIES.LBR_FMT` 判断 LBR 格式；新式按 `IA32_LBR_x_*` 逐项读，旧式按 TOS 栈顶回读；
  中断/上下文切换要保存/恢复 LBR（p.3701-3708）。
- LBR 与 PEBS/PT 互补：LBR 是短历史、低开销；PT 是全轨迹、高带宽。

## 6 性能监控（Vol.3 第 20 章 p.3709-3864）

### 6.1 两类事件

- **架构性能监控**（architectural）：行为跨实现一致，CPUID.0AH 枚举；版本 1-5（p.3710-3711，§20.2）。
- **非架构事件**（model-specific）：按微架构变化，不能靠 CPUID 枚举；事件列表在 Intel perfmon 网站（p.3709 注释；§20.6.3）。

### 6.2 架构 PMU 的寄存器

- `IA32_PERFEVTSELx`（从 186H 起）与 `IA32_PMCx`（从 0C1H 起）一一配对；每个逻辑处理器独立（p.3711-3712，§20.2.1）。
- `IA32_PERFEVTSELx` 位域（p.3712-3713，图 20-1）：Event Select[7:0]、UMASK[15:8]、USR[16]、OS[17]、E[18]（边沿）、
  PC[19]（pin control，Sandy Bridge 起保留）、INT[20]（溢出中断）、EN[22]（使能）、INV[23]、CMASK[31:24]。
- 固定计数器 `IA32_FIXED_CTR0-3`（309H-30BH，p.3717）与 `IA32_FIXED_CTR_CTRL`（38DH，p.3715）；固定事件：instructions retired、core cycles、
  reference cycles、top-down slots（p.3717-3718）。
- `IA32_PERF_GLOBAL_STATUS`/`IA32_PERF_GLOBAL_OVF_CTL`：溢出状态/清除（p.3718，图 20-4/20-5）。
- `IA32_PERF_CAPABILITIES`（345H）：PEBS 记录格式等能力（§20.8）。
- `CPUID.0AH` 给：版本 ID、PMC 数量、位宽、架构事件数、固定计数器数（p.3710-3711）。

### 6.3 采样与 PEBS

- 溢出中断采样：计数到 0 触发 PMI，在中断里读计数/事件；需要设置 INT、初始计数、APIC LVT PMI（§20.2.2；p.3714-3718）。
- PEBS（Precise Event-Based Sampling）：硬件在事件发生时把寄存器/状态写进 PEBS 缓冲区，减少 skid；
  `IA32_PEBS_ENABLE` 选择精确事件/计数器，`IA32_DS_AREA` 指向 DS 管理区（`IA32_DS_AREA` 见 p.3651-3655、p.3729；PEBS 设施 §20.9，p.3850 起；`--msr IA32_PEBS_ENABLE` 查页）。
- 使用约束：PEBS 需要对应事件支持（model-specific），缓冲区/DS 区域按记录格式配置；溢出处理要清 GLOBAL_OVF（p.3718）。
- AnyThread 计数（v3+）：同一物理核上的逻辑处理器共享事件计数（§20.2.3，p.3718）。

### 6.4 RDT（Resource Director Technology，第 18 章后半）

- RDT 分监控（RDT Monitoring：`IA32_QM_*`、RMID）与分配（RDT Allocation：CBM/MBA，`IA32_L3_*`/`IA32_L2_*`）（第 18 章，p.3633-3700）。
- `IA32_PQR_ASSOC` 绑定 RMID/CLOS；不同 COS 的缓存容量/带宽配额；需要 CPUID 枚举能力（§18.5-18.7）。
- 多租户/云场景用 RDT 做 QoS；与 VMX 结合时要保存/恢复 PQR_ASSOC（VMM 责任）。

## 7 电源与热管理（Vol.3 第 15 章 p.3491-3546）

- P-state：Enhanced SpeedStep；`IA32_PERF_CTL`（199H）写目标，`IA32_PERF_STATUS`（198H）读当前（p.3491-3493，§15.1）。
- 硬件协调反馈：`IA32_MPERF`（E7H）按固定频率计时、`IA32_APERF`（E8H）按实际性能计时；只有比值有架构意义（p.3492，§15.2）。
- Turbo/机会性加速：CPUID.06H:EAX[1] 表示 BIOS 已启用；`IA32_MISC_ENABLE[38]` 控制；`IA32_PERF_CTL[32]` 可临时禁止（p.3493-3495，§15.3）。
- 能耗偏好：`IA32_ENERGY_PERF_BIAS`（1B0H）低 4 位，0=性能、15=省电（CPUID.06H:ECX[3]）（p.3495，§15.3.4）。
- HWP：`IA32_PM_ENABLE`（770H，HWP_ENABLE bit0，写一次）、`IA32_HWP_CAPABILITIES`（771H）、`IA32_HWP_REQUEST`（774H）、
  `IA32_HWP_REQUEST_PKG`（772H）、`IA32_HWP_INTERRUPT`（773H）（p.3495-3497，§15.4；表 15-1）。
- 热监控：`IA32_THERM_STATUS`/`IA32_PACKAGE_THERM_STATUS`、`IA32_THERM_INTERRUPT`；数字温度传感器/阈值（§15.5-15.7）。
- 功耗墙/电源管理：`IA32_PACKAGE_POWER_LIMIT`、`MSR_RAPL_POWER_UNIT` 等（§15.8；`--msr IA32_RAPL` 查页）。
- OS 要点：P-state 切换需协调（硬件协调或 OS 驱动）；HWP 启用后忽略 legacy `IA32_PERF_CTL`；切换前保存/恢复相关 MSR（p.3495-3497）。

## 8 机器检查（Vol.3 第 16-17 章 p.3547-3632）

- MCA（Machine Check Architecture）：`IA32_MCG_CAP`/`IA32_MCG_STATUS`/`IA32_MCG_CTL` + 若干 `IA32_MC[i]_STATUS/ADDR/MISC/CTL` 银行（§16.1-16.3）。
- `IA32_MCG_CAP` 报告银行数/CMCI/LMCE 等能力；`IA32_MCG_STATUS` 的 RIPV/EIPV/MCIP 指示重启能力（§16.4）。
- 机器检查可经 #MC（向量 18）或 CMCI 处理；LMCE 可把 MCE 只投递给单逻辑处理器（§16.5；p.4528 的 MSR 描述）。
- 错误码解释与固件优先（Firmware First）/OS 接管流程见第 17 章（p.3583-3632）；与 SMM/VMX 交互要保存 MCA 状态。

## 9 快串、对齐与代码生成建议

- 串操作：DF 控制方向；REP 前先设 RCX/ECX 计数；fast-string 允许乱序 store（p.197；p.3289，§9.2.4）。
- 对齐：自然对齐的 1/2/4/8 字节访问是单次内存操作；locked 操作跨缓存行/页性能差且可能需要总线锁（p.3280；p.3284-3285，§9.2.3.1）。
- 大页：2 MiB/1 GiB 页减少 TLB miss，适合数据库/JVM/大堆；但分配/碎片/失效成本高（p.3110-3111，§4.5.4）。
- 非临时写：适合"写后很久不读"的大块；混用普通写时用 SFENCE 保证顺序（p.3283，§9.2.2；CLFLUSH 规则同页）。
- 分支/代码布局：CET 的 ENDBR 目标、对齐/填充、LBR/PT 观测；Intel 的性能事件（前端/后端/内存）见 perfmon 事件库（p.3709 注释）。
- 测什么：先建立基线（TSC/APERF/MPERF），再开 PMU/PEBS；避免在测量窗口内做 P-state/频率切换（p.3492，§15.2）。

## 10 本章结论

- 性能的正确性前提是内存序与缓存属性；先确认 WB/WC/UC、fence、TLB 失效，再谈优化。
- MESI + 页级 PAT + 物理区间 MTRR 共同决定实际内存类型；页级 UC 不可被 MTRR 覆盖，WT 优先于 WB，WC 优先于二者。
- 架构 PMU 用 `IA32_PERFEVTSELx`/`IA32_PMCx` 配对，固定计数器补足；PEBS 提供低 skid 采样，代价是 DS 区域与事件支持。
- LBR 记录短分支历史，PT 记录全控制流；RDT 做资源配额；三者与 PMU 组合使用，不能互相替代。
- 调试断点受 DR7 的 R/W/LEN/GD 与对齐规则约束；64 位模式 DR6/DR7 高位保留，写 1 会 #GP。
- P-state/HWP/Turbo 的状态跨逻辑处理器共享，OS 必须按 CPUID/MSR 能力协调；切换频率会影响所有性能测量。
- 机器检查是"最后一道硬件错误通道"；MCA 银行/CMCI/LMCE 的处理要与固件策略（Firmware First）对齐。
