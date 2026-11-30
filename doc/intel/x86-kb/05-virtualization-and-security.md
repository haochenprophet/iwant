# 05 虚拟化与安全扩展（VMX / SMX / SGX / CET / MPX / Intel PT）

> 对应 Vol.3 第 24-31 章（VMX，p.3933-4132）、第 33 章（Intel PT，p.4163-4246）、第 34-40 章（SGX，p.4247-4480），
> Vol.3 附录 A/B/C（VMX capability/VMCS 字段/退出原因，p.4481-4506），Vol.2 第 7 章（SMX/GETSEC，p.2753-2794），
> Vol.1 第 17 章（CET，p.407-420）与附录 E（MPX，p.475-486）。
> 安全相关的 SMEP/SMAP/PKE/PKS 在 `04-system-programming.md` 第 4 节已述，本章不重复。

## 1 VMX 总览

### 1.1 两类软件、两种操作、两种转换

- VMM（virtual-machine monitor）运行在 **VMX root operation**，客户软件运行在 **VMX non-root operation**（p.3933，§24.3）。
- 进入 non-root = **VM entry**；从 non-root 回到 root = **VM exit**（p.3933，§24.3）。
- root 模式与普通模式行为基本相同，区别是多了 VMX 指令、且某些 CR 值受限（p.3933，§24.3；第 24.8 节）。
- non-root 下某些指令/事件被"截获"改为 VM exit（包括 VMCALL），因此 guest 能在 CPL0 运行而被 VMM 控制（p.3933，§24.3）。
- **没有软件可见位**指示当前是否在 non-root；VMM 可对 guest 隐藏虚拟化（p.3933，§24.3）。

### 1.2 生命周期与指令

1. `VMXON`：进入 VMX operation（需要 `IA32_FEATURE_CONTROL` 已允许 VMX，且 CR4.VMXE=1）（p.3934，§24.4；p.4490 起附录 A）。
2. `VMPTRLD` 加载 VMCS 指针；`VMCLEAR` 清 VMCS 的 launch 状态；`VMREAD/VMWRITE` 读写 VMCS 字段。
3. `VMLAUNCH`（首次）/`VMRESUME`（之后）进入 guest；`VMCALL` 主动请求 VMM 服务。
4. VM exit 后 VMM 读 VMCS 的 exit reason/qualification，处理后再 entry。
5. `VMXOFF` 退出 VMX operation。
- 指令参考：Vol.3 第 31 章（p.4101-4132）；`VMCALL` p.4109-4110、`VMLAUNCH/VMRESUME` p.4114-4116/p.4123、`INVEPT` p.4103-4105、`INVVPID` p.4106-4108。
- 能力报告：`IA32_VMX_BASIC` 等 MSR + CPUID.1:ECX[5]（VMX）与 `IA32_FEATURE_CONTROL`（p.4481-4490，附录 A；p.3392 附注）。

### 1.3 VMCS（Virtual Machine Control Structure）

- VMCS 是 4 KiB 对齐的内存区域，由 VMM 分配；`VMPTRLD` 装入当前 VMCS 的物理地址；**同一时刻一个逻辑处理器只有一个当前 VMCS**（p.3937-3940，§25.2）。
- VMCS 分六类字段：guest-state、host-state、VM-execution controls、VM-exit controls、VM-entry controls、VM-exit information（p.3937-3940，§25.3）。
- 字段编码是 32 位（access type/index）：附录 B 给出了字段编码表（p.4491-4502，附录 B "Field Encoding in VMCS"）；
  `VMREAD/VMWRITE` 使用这些编码（指令页 p.4125-4130 附近）。
- 控制字段分：pin-based、primary processor-based、secondary processor-based、tertiary processor-based、VM-exit、VM-entry；
  具体位定义见第 25 章（p.3937-3970）与第 26 章（p.3971-3994）。
- 控制位有两套：`IA32_VMX_*` 的 "allowed 0/allowed 1" 报告，以及 bit 55（default1 处理）决定是否用 `IA32_VMX_TRUE_*` 变体
  （p.4482-4485，附录 A.1/A.2）；设置非法组合 = VM entry 失败。
- VMCS 的 launch 状态：`VMLAUNCH` 要求 clear，成功后置 launched；`VMCLEAR` 清除；否则 `VMRESUME` 会 VMfail（p.3995-4000，§27.1-27.2）。

### 1.4 VM entry（p.3995-4022，第 27 章）

VM entry 必须依次通过：
1. **控制检查**：VM-execution/VM-entry 控制位的保留设置、组合合法性（如对 CR0/CR4 的 guest/host 掩码）。
2. **guest state 检查**：CS/SS/DS/ES/FS/GS/LDTR/TR/CR/EFER/活动状态（如必须处于保护模式、分页状态一致）等；
   非法状态导致 VM entry 失败，并在 VMCS 中记录错误（p.3995-4010，§27.2）。
3. **MSR 加载**：VM-entry MSR-load 区域；失败可能 VMfail 或 #GP（§27.4）。
4. **事件注入**：VM-entry interruption-information 字段可注入中断/异常；非法向量/类型导致失败（§27.3）。
5. **加载 guest 状态并开始执行**；若注入事件，先按架构投递。
- 失败语义（p.4102，§31.2）：`VMsucceed` 清 CF/PF/AF/ZF/SF/OF；`VMfailInvalid`（无有效 VMCS 指针）置 CF=1、ZF=0；
  `VMfailValid(ErrorNumber)`（有当前 VMCS）置 CF=0、ZF=1 并写 VM-instruction error。用 `VMLAUNCH/VMRESUME` 失败后的 CF/ZF 区分两类失败。
- 成功 entry 后，VMM 的 host 状态已保存到 VMCS host-state 区域（p.4023 起，§28.1）。

### 1.5 VM exit（p.4023-4056，第 28 章）

- 触发原因：指令截获（I/O、CPUID、CR 访问、MSR、INVPCID、VMCALL 等）、异常（按 exception bitmap）、
  外部中断（按 pin-based controls）、EPT violation、APIC access、任务切换等（第 26 章 p.3971-3994；附录 C p.4503-4506 的 basic exit reasons）。
- 退出时硬件保存 guest state 到 VMCS guest-state，加载 host state；写 exit reason、exit qualification、interruption info、
  guest-linear/physical address、IDT-vectoring info 等（p.4023-4035，§28.2）。
- **exit qualification** 的语义随 exit reason 变化（例如 I/O 端口号/大小、CR 号、EPT violation 的访问类型）；附录 C 给 basic reasons，
  各原因的 qualification 格式见第 28 章对应小节。
- VMM 处理完后用 VMRESUME 重新进入；VMM 可修改 guest state/控制位实现模拟。
- VM exit 不是异常：guest 看不到 exit 本身（除非 VMM 注入），向量/状态由 VMM 决定。

### 1.6 EPT / VPID / HLAT（第 29 章 p.4057-4082）

- VPID：16 位 virtual-processor ID；non-root 且 "enable VPID"=1 时用于标记 TLB 翻译，使 VM 切换不必全刷 TLB；
  root/非 VMX/未启用时为 0000H（p.4057，§29.1）。
- EPT：把 guest-physical 地址再翻译成 host-physical；EPT 页表由 EPTP（VMCS 字段）指向；缺 EPT 翻译 → EPT violation（p.4057-4064，§29.3）。
- EPT 页表项（p.4060-4064，§29.3.2）：bit 0 Read、bit 1 Write、bit 2 Execute（**注意：不是 x86 页表的 R/W/U/S 语义**）、
  bit 6 忽略/accessed、bit 7 必须 0（leaf 判定另有位）、bit 8 accessed、bit 10 user-mode execute、bits N-1:12 下一级表/页物理地址、bit 63 XD 等。
- 大页：PDPTE/PDE 的 PS 位与普通分页类似；EPT 的 "large page" 与 "leaf" 判定按第 29.3.2 节表。
- EPT violation 可被转换为 **#VE**（virtualization exception）：当 "EPT-violation #VE" 控制为 1 时，通过 VMCS 的 #VE 信息字段注入（第 26.5.7 节；附录 C 退出原因 48）。
- INVEPT/INVVPID 失效 EPT/VPID 翻译（p.4103-4108）；必须按类型/EPTP/VPID 精确失效，否则旧翻译残留。
- HLAT（hypervisor-managed linear-address translation）：在 4/5-level paging 下用 VMM 提供的页表替代普通分页，用于更细粒度翻译控制；
  由 "enable HLAT" 控制位启用（p.4057，§29.2；第 4 章 §4.5 的 HLAT 细节）。

### 1.7 APICv（第 30 章 p.4083-4100）

- APIC virtualization 让 guest 直接访问虚拟 APIC（virtual-APIC page），减少 APIC 访问导致的 VM exit；支持 virtual-interrupt delivery、
  APIC-register virtualization、posted-interrupt processing（第 30 章）。
- VMX controls 中的 "use TPR shadow"、"virtualize APIC accesses"、"virtual-interrupt delivery"、"process posted interrupts" 等位决定行为；
  非法组合会导致 VM entry 失败（第 25/26/30 章）。
- APIC-access VM exit 的 qualification 含访问类型（读/写/取指）与地址（第 28 章 §28.2.5；第 30 章）。

### 1.8 关键实践

- VMM 必须对 guest 的 CR0/CR4/EFER 做 guest/host 掩码，防止 guest 改掉 host 依赖的位（第 25 章 VM-execution controls）。
- MSR bitmap、I/O bitmap、exception bitmap、CR3 target count 等控制粒度决定性能与正确性（第 25 章）。
- VMCS 字段的 32 位编码必须用附录 B 核对；不同字段宽度（16/32/64/自然宽度）读写的低 32 位/高 32 位顺序不同（p.4491-4502）。
- VM entry 失败要用 `VM-instruction error` + exit reason 区分；不要把 "VMfailValid" 与 "VMfailInvalid" 混为一谈（第 27 章）。
- 调试 VMX 时先查 `IA32_VMX_BASIC`/`IA32_VMX_PINBASED_CTLS` 等 MSR 的 allowed 位，再查 VMCS 控制字段；两者不一致就 entry 失败。

## 2 SMX / GETSEC（Vol.2 第 7 章 p.2753-2794）

- SMX（Safer Mode Extensions）提供 `GETSEC` 指令与一组叶子（CAPABILITIES/ENTERACCS/EXITACCS/ENTERACCES/SENTER/SEXIT/WAKEUP 等，完整表见第 7 章 p.2759-2794）。
- 目标：在可信度量/启动（TXT）场景下建立受控执行环境；与 VMX 的交互（SMX 在 VMX root/non-root 的限制）见第 7 章与第 32 章。
- `GETSEC` 只能在特定处理器/芯片组支持时使用；叶编号与参数在 p.2759-2794。
- 现代服务器安全更多用 TDX/SGX，SMX 属于较老的可信启动路线；读本章时重点看 GETSEC 叶子表与错误码。

## 3 SGX（Vol.3 第 34-40 章 p.4247-4480）

### 3.1 概念

- Enclave：受保护的地址范围（ELRANGE）+ 受控内存（EPC, Enclave Page Cache）+ 度量；enclave 代码/数据在加载时被测量，
  运行中外部软件不可访问（p.4247-4248，§34.1-34.3）。
- 生命周期：地址空间分配（ELRANGE）→ 内存 commit（EPC 页）→ 加载/度量 → 初始化 → 进入/退出 → 销毁（§34.3；第 35-36 章）。
- 关键结构：SECS（enclave 控制结构）、TCS（线程控制结构）、VA slot、EPCM（EPC 元数据）、SIGSTRUCT、EINITTOKEN（第 35 章 p.4255-4274）。
- SGX1 vs SGX2：SGX2 允许运行时增删页/改权限/动态线程（第 34 章表 34-1/34-2，p.4247）。
- AEX（Asynchronous Enclave Exit）：中断/异常/VM exit 时保存 enclave 上下文并切到 enclave 外（第 37 章 p.4291-4298）。

### 3.2 指令与叶子

- `ENCLS`（系统软件，ring0）：ECREATE/EADD/EEXTEND/EINIT/EREMOVE/EDBGRD/EDBGWR/ELDB/ELDU/EBLOCK/EPA/EWB 等叶子（第 38 章，p.4307-4454）。
- `ENCLU`（用户态 enclave 内）：EEXIT/EGETKEY/EREPORT/EACCEPT/EACCEPTCOPY/EMODPE/EDECCSSA 等叶子（第 38 章；p.4309-4311，完整叶子表以原文为准）。
- `ENCLV`（VMM）：EINIT?/EDECVIRTCHILD 等虚拟化相关叶子（第 38 章 p.4312-4314 起）。
- 叶子编号放在 EAX，参数在 RBX/RCX/RDX；返回错误码在 EAX（第 38 章各页的 Operation/Exceptions 表）。
- 索引数据：`data/instructions.csv` 中 `ENCLS` p.4307-4308、`ENCLU` p.4309-4311、`ENCLV` p.4312-4314；叶子详情在同一章后续页。

### 3.3 安全要点

- enclave 内存访问控制由硬件实现；enclave 外的 ring0 也不能读 enclave 明文（但可做页级攻击/侧信道）。
- 侧信道（cache/page-fault/分支预测）不在 ISA 层解决；SGX 文档只保证内存机密性/完整性，不保证常数时间。
- EPC 有限：EPC 换页（EWB/ELDU）与 VMX 交互复杂，VMM 可观察换页模式。
- 生产 enclave 与 debug enclave 的行为不同（debug 允许 EDBGRD/EDBGWR）；Intel PT 在 production enclave 中受限（第 33.2.9.5 节）。

## 4 CET（Control-flow Enforcement Technology，Vol.1 第 17 章 p.407-420）

- 两个子特性：
  - **Shadow Stack（SHSTK）**：CALL 把返回地址同时写到影子栈；RET 比较普通栈与影子栈，不一致 #CP；
  - **Indirect Branch Tracking（IBT）**：间接跳转目标必须是 `ENDBR32/ENDBR64` 指令，否则 #CP。
- 相关指令：ENDBR32/ENDBR64、RDSSP、INCSSP、RSTORSSP、SAVEPREVSSP、CLRSSBSY、SETSSBSY、WRSS/WRUSS（第 17 章；指令页见 Vol.2）。
- 相关 MSR：`IA32_U_CET`/`IA32_S_CET`（用户/内核 CET 控制）、`IA32_PL0_SSP`/`IA32_PL1_SSP`/`IA32_PL2_SSP`/`IA32_PL3_SSP`、
  `IA32_INTERRUPT_SSP_TABLE` 等（Vol.4 MSR 章；`--msr IA32_S_CET` 可查页）。
- 系统编程：OS 在上下文切换/信号/异常入口保存/恢复 SSP；影子栈必须是只读映射（除 WRSS 外不可写）；#CP 错误码给出原因。
- 与中断/异常交互：异常入口/IRET 也要维护影子栈；VMX 下 CET 状态属于 guest state（第 25 章）。

## 5 MPX（Memory Protection Extensions，已弃用，Vol.1 附录 E p.475-486）

- 提供 BND0-BND3 边界寄存器、BNDCFGU/BNDSTATUS、边界目录（bound directory）与 BNDMK/BNDCL/BNDCU/BNDMOV/BNDLDX/BNDSTX 等指令。
- 目的：对指针做边界检查（#BR）；但 Intel 已在后续处理器移除 MPX（Vol.1 第 2.4/2.5 节"计划移除/已移除"列表，p.62-64 附近）。
- 新代码不要用 MPX；用软件边界检查/CHERI 类方案或语言级安全。读附录 E 主要为维护旧二进制/模拟器。

## 6 Intel Processor Trace（Vol.3 第 33 章 p.4163-4246）

- PT 记录**控制流**：TNT（分支结果）、TIP（目标 IP）、FUP（源 IP）、PSB（同步包）、PIP（周期计数）、MTC（时间）、CYC、TSC、OVF 等（第 33 章 §33.4 包类型表）。
- 输出到内存：ToPA（Table of Physical Addresses）多块环形缓冲；或单块输出；由 `IA32_RTIT_*` MSR 配置（§33.3/33.4）。
- 过滤：按 IP 范围（`IA32_RTIT_ADDR0/1_A/B`）、CR3、VMX、CET 等；`IA32_RTIT_CTL` 控制使能与模式（§33.4.2）。
- 与 VMX/SGX 交互：VMX 下可配置 guest/host 分别使能；production enclave 中 PT 受限（§33.2.9.5）。
- 解码：PT 包不是指令流，必须结合二进制/反汇编重建控制流；PSB+ 提供上下文（CR3/VMCS 等）。
- 性能监控/调试结合：LBR（第 19 章，p.3701-3708）给最近分支，PT 给完整轨迹。

## 7 安全扩展速查

| 扩展 | 目的 | 关键寄存器/指令 | 页 |
| --- | --- | --- | --- |
| SMEP | 禁止内核执行用户页 | CR4.SMEP | p.3101/§4.6 |
| SMAP | 禁止内核隐式访问用户页 | CR4.SMAP + EFLAGS.AC | p.3101/§4.6 |
| PKE/PKS | 页级保护键（用户/内核） | PKRU/IA32_PKRS、RDPKRU/WRPKRU | p.3078 |
| CET | 控制流完整性 | 影子栈 + IBT、#CP | p.407-420 |
| MPX | 指针边界（已移除） | BND0-3 | p.475-486 |
| SGX | enclave 机密性/完整性 | ENCLS/ENCLU/ENCLV | p.4247-4480 |
| VMX | 虚拟化 | VMXON/VMCS/EPT | p.3933-4132 |
| SMX | 可信启动（较老） | GETSEC | p.2753-2794 |
| Intel PT | 控制流跟踪 | IA32_RTIT_*、ToPA | p.4163-4246 |

## 8 本章结论

- VMX = root/non-root 两种操作 + VMCS 控制结构 + VM entry/exit 转换；VMCS 是"控制 + 状态 + 退出信息"的集合，字段编码必须查附录 B。
- 一次成功的 VM entry 要过控制检查、guest 状态检查、MSR 加载、事件注入四关；失败时用 VM-instruction error 定位。
- EPT 是第二层地址翻译，其页表项权限位（R/W/X）与普通 x86 页表不同；EPT violation 可转 #VE；VPID 让 TLB 跨 VM 复用。
- APICv 把虚拟 APIC 放进 guest 可直接访问的页面，减少 exit；控制位组合非法会导致 entry 失败。
- SGX 的信任边界是 enclave 内存与度量，不是侧信道；ENCLS/ENCLU/ENCLV 的叶子/参数/错误码必须逐页核对。
- CET 是"硬件影子栈 + 间接分支目标约束"，OS 必须管理 SSP/MSR/影子栈映射；与 VMX/SMM 交互时要保存/恢复状态。
- MPX 已弃用；PT 是控制流跟踪而非性能计数器，两者与 LBR/PMU 配合使用。
