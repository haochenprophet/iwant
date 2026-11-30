# 11 从 16/32 位汇编到 x86-64：工具链、ABI 与工程实践

> 本章是 `10-assembly-language.md`（2012 年 16/32 位教材）的**现代补充**：把书里的实模式/保护模式汇编知识接到 64 位开发。
> 架构规则仍以 Intel SDM（2023-06）为准；**调用约定/目标文件格式/系统调用号不是 Intel SDM 的内容**，属于平台 ABI，
> 文中用 `ABI` 标注，并给出官方文档链接。引用格式：`SDM p.N` / `book p.N` / 官方链接。
> 本章不是“速成 x86-64 汇编教程”：默认读者已读完 `10-assembly-language.md` 和第 3 篇指令参考。

## 1 64 位模式给汇编开发带来的变化（SDM 事实）

| 主题 | 16/32 位（书） | 64 位模式（SDM） | 出处 |
| --- | --- | --- | --- |
| 通用寄存器 | 8×32 位 + 16 位/8 位别名 | 16×64 位（RAX…R15），默认操作数仍 32 位 | SDM p.76-77（Vol.1 §3.4.1.1） |
| 写 32 位 | 只影响本寄存器 | **零扩展到 64 位**；写 8/16 位不清高位 | SDM p.77 |
| 高字节寄存器 | AH/BH/CH/DH 可用 | 有 REX 时不可用，改用 SPL/BPL/SIL/DIL | SDM p.532-534 |
| 段寄存器 | CS/DS/ES/SS 参与地址计算 | CS/DS/ES/SS 基址视为 0；FS/GS 基址仍可用 | SDM p.65-66、p.3093 |
| 代码寻址 | 16/32 位绝对/相对 | RIP-relative 成为默认便利方式（`mod=00,r/m=101`） | SDM p.536 |
| 栈 | SP/ESP，段可限制 | RSP 64 位，段限检查关闭；栈必须 16 字节对齐（ABI） | SDM p.69、p.3262；ABI |
| 调用/返回 | CALL/RET、far、任务切换 | 近调用为主；64 位模式不支持硬件任务切换/任务门 | SDM p.3262、p.3275 |
| 系统调用 | INT 0x80/门 | `SYSCALL/SYSRET`（AMD 引入、Intel 实现） | SDM p.1907-1909 / p.1916-1918 |
| 分页 | 32 位/PAE | 4-level（48 位线性）/5-level（57 位） | SDM p.3101-3156 |
| 指令编码 | 前缀 + 1/2/3 字节 opcode | 加 REX；VEX/EVEX 与 legacy 前缀互斥 | SDM p.525-596 |

- 64 位模式下 `push`/`pop` 默认 64 位；16 位 push/pop 用 66H，32 位 push/pop 不可编码（SDM p.185、p.532）。
- 64 位立即数只 `MOV r64, imm64`（B8+rd）；普通立即数 32 位并符号扩展（SDM p.535）。
- 64 位模式下指令长度上限仍是 15 字节，REX 必须紧邻 opcode（SDM p.532、p.544）。

## 2 64 位 NASM 速查

### 2.1 源文件骨架

```nasm
        bits 64
        default rel                 ; 让 [symbol] 变成 RIP-relative
        section .text
        global _start
_start:
        mov rax, 60                 ; Linux x86-64: sys_exit
        xor edi, edi                ; status = 0
        syscall
```

```powershell
nasm -f elf64 hello.asm -o hello.o
ld hello.o -o hello                 # 纯汇编、无 libc
# 或 gcc -no-pie hello.o -o hello
```

- `bits 64` 告诉 NASM 生成 64 位指令；`default rel` 只是 NASM 的寻址约定，对应 SDM 的 RIP-relative（SDM p.536）。
- `section .text`/`.data`/`.bss` 是 ELF 段；对应书里 `SECTION … vstart=…` 的“段内布局”概念，但 ELF 段由链接器决定地址。
- `global`/`extern` 控制符号导出；`wrt ..plt`、`wrt ..gotpc` 用于 PIE/动态链接，属工具链约定（NASM 手册）。
- NASM 手册：<https://www.nasm.us/xdoc/2.16.01/html/nasmdoc0.html>（版本会更新，选对应版）。
- GNU as 的 AT&T 语法（`movq %rax, %rbx`）与 NASM 的 Intel 语法不同；objdump 默认 AT&T，`objdump -M intel` 可切回。
  两者描述同一条指令，不能混写（工具链约定，非 SDM）。

### 2.2 64 位常见指令差异

| 场景 | 32 位写法 | 64 位写法/注意 |
| --- | --- | --- |
| 清 64 位寄存器 | `xor eax,eax`（只清 EAX） | `xor eax,eax` 实际零扩展 RAX；`mov rax,0` 也可但 10 字节 |
| 64 位常量 | 不支持 | `mov rax, 0x1122334455667788`（10 字节）；或 `mov eax, imm32`（零扩展） |
| 取地址 | `lea eax,[msg]` | `lea rax,[rel msg]`（PIE 下必须 rel/或重定位） |
| 栈操作 | `push eax` | `push rax`；`push eax` 在 64 位不可编码 |
| 远调用 | `call far [mem]` | 64 位下仍可 far call，但普通 C 代码只用近调用；跨特权级入口用 IDT/`SYSCALL` |
| 字符串 | `rep movsd`（ESI/EDI/ECX） | `rep movsq`（RSI/RDI/RCX）或 `rep movsb` |
| 系统调用 | `int 0x80` | `syscall`（Linux x86-64）；`sysenter` 是 32 位路径 |

## 3 调用约定（ABI，非 SDM）

> 下面两个表是**平台 ABI**，不是 Intel SDM；源码必须与链接到同一平台的库一致。官方文档：
> - System V AMD64 ABI（Linux/BSD/macOS 等）：<https://gitlab.com/x86-psABIs/x86-64-ABI>（PDF：仓库 README 给出的 abi.pdf 链接）
> - Microsoft x64 调用约定：<https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention>
> - x64 软件约定（寄存器用途/栈布局）：<https://learn.microsoft.com/en-us/cpp/build/x64-software-conventions>

| 项目 | System V AMD64（Linux 等） | Microsoft x64（Windows） |
| --- | --- | --- |
| 整数/指针参数 1-6 | RDI, RSI, RDX, RCX, R8, R9 | RCX, RDX, R8, R9 |
| 浮点参数 | XMM0-XMM7 | XMM0-XMM3 |
| 第 7 个起的参数 | 栈上（右侧到左侧压栈） | 栈上（右到左，需预留 32B shadow space） |
| 返回值 | RAX（整数/指针）；RDX 次返回值；XMM0/XMM1（浮点） | RAX；XMM0 |
| 调用者保存（易失） | RAX, RCX, RDX, RSI, RDI, R8-R11, XMM0-15 | RAX, RCX, RDX, R8-R11, XMM0-5 |
| 被调用者保存 | RBX, RBP, R12-R15, RSP | RBX, RBP, RDI, RSI, R12-R15, XMM6-15 |
| 栈对齐 | `call` 前 RSP 16 字节对齐；入口 RSP%16=8 | 同左；另需 32B shadow space |
| 红区 | RSP 下方 128 字节可被叶子函数使用，信号/中断会破坏 | 无红区 |
| 变参 | AL=使用的向量寄存器个数 | 浮点参数需在 GPR 中复制一份；不依赖 AL |
| 其它 | 无隐式 home space | 参数空间由调用者分配（含未用的 4 个寄存器槽） |

- 这些规则是 C/C++ 编译器与汇编互操作的契约；**违反栈对齐**会在 `movaps`/`vmovaps` 上 #GP（SIMD 对齐异常），
  而不是在调用点报错——这是汇编与 C 混编最常见的崩溃原因（ABI 规则，SDM 只规定对齐异常条件）。
- 用汇编写可被 C 调用的函数：入口保存 RBX/RBP/R12-R15（如果你用它们），返回前恢复；栈上临时空间用 `sub rsp,N` 并按 16B 对齐。
- 用 C 调汇编：`extern "C"` 防名字修饰；Windows 下 32 位还有 `__stdcall` 等，x64 只有一种默认约定。

### 3.1 Linux `syscall` 约定（ABI + SDM 指令）

- `syscall` 指令本身由 SDM 定义：保存 RIP→RCX、RFLAGS→R11，加载 CS/SS 与 RIP（由 STAR/LSTAR/FMASK MSR 配置），
  返回用 `sysret`（SDM p.1907-1909、p.1916-1918；MSR 见 `07-tables-and-formats.md`）。
- Linux x86-64 系统调用 ABI（内核约定，不是 SDM）：`rax`=调用号；参数依次 `rdi, rsi, rdx, r10, r8, r9`；
  返回 `rax`；`syscall` 破坏 `rcx, r11`；错误用负 errno（`-4095..-1`）。参见 `man 2 syscall`。
- Windows 的系统调用号随版本变化，**不要直接 `syscall`**；用 kernel32/ntdll 导出或 `syscall` 号表（不保证稳定）。
- 从 32 位 `int 0x80` 迁移：64 位 Linux 仍支持 `int 0x80`（32 位 ABI），但指针截断到 32 位且效率低；64 位程序用 `syscall`。

## 4 栈帧、对齐与安全（汇编工程要点）

```
; System V 函数模板
my_func:
        push rbp
        mov  rbp, rsp
        sub  rsp, 32          ; 16B 对齐；局部变量
        ; ... 使用 [rbp-8]、[rbp-16]
        leave                 ; mov rsp,rbp; pop rbp
        ret
```

- 入口 `RSP%16=8`；`push rbp` 后 RSP%16=0；再 `sub rsp,16*k` 保持对齐，调用其它函数前仍 16B 对齐（ABI）。
- 红区（128B）只对叶子函数有效；信号处理/中断/内核入口不允许依赖红区（ABI + 内核约定）。
- Windows 需要 32B shadow space：`sub rsp, 40`（32+8）等，调用前把参数放入 RCX/RDX/R8/R9（ABI）。
- 安全：开启 NX/W^X（页表 XD，SDM p.3131）；CET 的 `endbr64`/影子栈（SDM p.407-420）；栈 canary/ASLR 是编译器/OS 机制，不是 SDM。
- 返回地址/栈对齐检查、`swapgs` 在系统调用入口的用法见 Linux 内核约定；SDM 的 `SWAPGS` 语义见 p.3093。

## 5 位置无关代码（PIE/PIC）

- 64 位模式下 `mov rax, symbol` 是 64 位绝对地址（10 字节），PIE 需要重定位；推荐 `lea rax,[rel symbol]`（RIP-relative，SDM p.536）。
- 访问外部全局变量：`mov rax,[rel symbol wrt ..gotpc]`（NASM 语法）或通过 GOT；函数调用 `call symbol wrt ..plt`。
- 不写 `default rel` 时，NASM 默认绝对寻址；与 `-pie` 链接可能产生文本重定位错误（工具链行为）。
- 内核/裸机（如本书 c17 高半区内核）常用固定链接地址（vstart=0x80040000），这属于**非 PIE**模型；用户态 Linux 程序默认 PIE。

## 6 把书里的 16/32 位代码迁移到 64 位

| 书里的写法 | 64 位做法 | 说明 |
| --- | --- | --- |
| `mov ax,0xb800; mov es,ax` 显存段 | `mov rax,0xB8000` + 平坦段/直接线性地址 | 64 位不靠 ES 基址；需要内核映射该物理地址 |
| `SECTION … vstart=…` + `org` | ELF section + 链接脚本/链接器地址 | 用户态由 ELF/内核加载；内核由链接脚本决定 |
| `call far [fs:PrintString]`（SALT） | 直接 `call` 函数指针/PLT，或 syscall | 64 位平坦地址空间，不需要 SALT/段间调用 |
| 段描述符/GDT/LDT/TSS | 64 位内核仍需 GDT/IDT/TSS（TSS 仅 RSP0-2/IST/I/O bitmap） | 见 `04-system-programming.md` |
| 硬件任务切换 | 软件上下文切换（保存/恢复寄存器、切换 RSP/CR3） | 64 位不支持硬件任务切换（SDM p.3262） |
| 32 位分页（PDT/PTE） | 4-level（PML4/PDPT/PD/PT）或 5-level | 见 SDM p.3102-3134；EFER.LME/NXE、CR4.PAE/LA57 |
| `int 0x80` | `syscall`（64 位 ABI）或 `int 0x80` 仅 32 位兼容 | 见 §3.1 |
| `push/pop` 16/32 位 | 默认 64 位；16 位用 66H | 栈对齐按 ABI |
| 中断门/IDT 32 位 | 64 位 IDT 门 16 字节；TSS IST | SDM p.3200-3201；`04` 篇 §5 |
| 字符串 `rep movsd` | `rep movsq`/`rep movsb`（ERMS） | RSI/RDI/RCX |
| 调试 bochs | gdb/objdump/ndisasm/QEMU + 虚拟化 | 用户态与裸机不同 |

## 7 工具链与调试（实践）

| 工具 | 用途 | 示例 |
| --- | --- | --- |
| `nasm -f elf64` | 生成 ELF64 目标文件 | `nasm -f elf64 -g -F dwarf a.asm` |
| `ld`/`gcc`/`clang` | 链接（静态/PIE） | `ld a.o -o a`；`gcc -no-pie a.o -o a` |
| `ndisasm` | NASM 自带反汇编 | `ndisasm -b64 a.bin` |
| `objdump -d -M intel` | 反汇编/看指令字节 | `objdump -d -M intel a.o` |
| `gdb` | 断点/单步/寄存器/内存 | `gdb ./a`；`layout asm`；`info registers`；`x/8gx $rsp` |
| `qemu-system-x86_64 -d int,cpu_reset` | 裸机/OS 调试 | QEMU 日志看中断/复位 |
| bochs | 本书推荐的教学调试器 | 单步跟踪 MBR/内核 |

- 汇编调试顺序：先看 `.lst`/`objdump` 的指令字节是否与源码一致；再看寄存器/栈；最后看页表/段表。
- 与 C 混编时：`extern "C"`、ABI 对齐、clobber 列表（inline asm）；GCC 扩展内联汇编必须列 clobber 与 `memory`，
  MSVC x64 不支持 `__asm`，请用 intrinsics 或独立 `.asm` 文件。

## 8 安全检查清单（写 64 位汇编/内核时）

- [ ] 栈对齐：每次 `call` 前 RSP 16B 对齐；Windows 预留 32B shadow space（ABI）。
- [ ] 红区不被信号/中断/内核入口破坏；不使用 RSP 下方 128B 存放跨调用数据。
- [ ] 返回地址/跳转目标受 CET（`endbr64`/影子栈）或 CFI 保护（若启用）。
- [ ] 所有内存访问在合法映射内；用户指针先验证（内核）；启用 SMAP/SMEP/PKE（见 `04` 篇）。
- [ ] NX 位生效（XD=1）防止数据执行；W^X 分离。
- [ ] `syscall` 入口用 `swapgs`/内核栈切换，不信任用户 RSP（OS 约定）。
- [ ] 不用 `int 0x80` 做 64 位系统调用；不硬编码 Windows syscall 号。
- [ ] 与 C 库互操作时检查调用约定的寄存器保存/参数位置/返回值（ABI，本篇第 3 节）。
- [ ] 可变参数函数：SysV 设 AL=向量寄存器数；Windows 复制 FP 参数到 GPR（ABI）。
- [ ] 16 字节对齐的 SIMD 访问用对齐指令时确认地址对齐，否则用 `movups`（SDM 对齐异常）。

## 9 本章结论

- 64 位汇编的关键变化是：16 个 64 位 GPR、REX/默认 32 位操作数、RIP-relative、分段基本关闭、4/5 级分页、`syscall`。
- 架构规则以 SDM 为准；**调用约定/系统调用号/目标文件格式是平台 ABI**，必须按目标平台（System V / Windows）文档写。
- 与 C 互操作最常见的错误是栈对齐/红区/shadow space 与寄存器保存，按第 3 节表逐项检查。
- 掌握本书的 16/32 位实模式→保护模式路径后，迁移到 64 位主要是：去掉段间调用/硬件任务切换，改用平坦地址 + 4 级页表 + ABI。
- 工具链上，`nasm -f elf64` + `ld/gcc` + `gdb/objdump/ndisasm` 足够覆盖用户态；裸机/OS 用 QEMU/bochs + 本书的 MBR/内核骨架。
- 下一篇（`12-*`，如需）可继续扩展：ELF/重定位、动态链接、内核入口、KPTI/VMX 等；本篇只到“能正确写/调 64 位汇编并与 C 互操作”的边界。
