# 02 指令编码：从字节到语义（Vol.2 第 2 章 + 附录 A/B）

> 对应 Vol.2A 第 2 章（p.525-596）与 Vol.2D 附录 A（操作码表，p.2835-2864）、附录 B（指令格式与编码，p.2865-2978）。
> 目标：能手工解码任意一条 x86 指令的字节序列，并知道 REX/VEX/EVEX 的每条约束会触发什么异常。
> 本节所有页码已核对；缩写：`Legacy` = 非 VEX/EVEX 前缀。

## 1 通用指令格式

```
[Legacy 前缀 0-4 组] [REX(可选)] [VEX/EVEX(可选)] [opcode 1-3 字节] [ModR/M] [SIB] [disp 1/2/4/8B] [imm 1/2/4/8B]
```

- 指令长度硬上限 **15 字节**；超过触发 #GP（Vol.2 p.544，§2.3.11；Vol.3 p.3199，§6.9 的 #GP 来源之一）。
- 前缀、opcode、ModR/M、SIB、displacement、immediate 的排列见 p.525 图 2-1；REX 必须紧跟 opcode（p.525 图 2-1 注 1）。
- 只有 MOV 的 moffset 形式有 8 字节位移/立即数特例（p.525 注 3）。

## 2 四组 Legacy 前缀（p.526，Vol.2A 2-2，§2.1.1）

| 组 | 前缀 | 含义 | 备注 |
| --- | --- | --- | --- |
| 1 | F0 | LOCK | 只对"读-改-写"内存指令合法；与 VEX/EVEX 同用会 #UD（p.537，§2.3.2） |
| 1 | F2 | REPNE/REPNZ；也是某些指令的 mandatory prefix | 只对串/IO 指令有意义（作为重复时）；mandatory 时改变 opcode 语义 |
| 1 | F3 | REP/REPE/REPZ；也是 mandatory prefix | 同上 |
| 2 | 2E/36/3E/26/64/65 | CS/SS/DS/ES/FS/GS 段覆盖 | 与分支指令同用保留 |
| 2 | 2E/3E | 分支提示（不跳/跳） | 旧微架构使用，现代保留 |
| 3 | 66 | 操作数大小覆盖；也是 mandatory prefix | 与 REX.W 同用时 66H 被忽略（p.532，§2.2.1.2） |
| 4 | 67 | 地址大小覆盖 | 不改变 RIP-relative 的启用（p.536，§2.2.1.6） |

规则：
- 同一组最多一个前缀；四组之间可任意顺序（p.525，§2.1.1）。
- 多个同组前缀、冗余前缀、无意义前缀属于"reserved/undefined"，不要依赖其行为（p.526）。
- F2/F3/66 作为 **mandatory prefix** 时不是重复/覆盖语义，而是 opcode 扩展：例如 `F3 0F E6` = CVTDQ2PD（p.527，§2.1.2）。
- Legacy 前缀必须在 REX 之前；mandatory prefix 也在 REX 之前（p.532，§2.2.1.2）。

## 3 Opcode

- 1 字节 opcode：256 个值，按高 4 位行、低 4 位列查表（附录 A.2.4.1，p.2837）。
- 2 字节 opcode：`0F xx`；可带 mandatory prefix（66/F2/F3）形成 3 字节序列（p.527，§2.1.2）。
- 3 字节 opcode：`0F 38 xx`（表 A-4）或 `0F 3A xx`（表 A-5）；带 mandatory prefix 时是 4 字节序列（p.527；p.2838-2839，§A.2.4.3）。
- opcode 内可有方向位 d、符号扩展位 s、条件码 tttn、寄存器编码 w 等（附录 B p.2866，表 B-1）。
- x87 用 ESC 形式：`D8-DF` + ModR/M；ModR/M 在 00H-BFH 时由 mod/reg/rm 决定 opcode，否则查另一组表（p.2835，§A.1/§A.5）。
- 空白 opcode 单元是 reserved，不得使用；标 "Reserved-NOP" 的也只可能在部分处理器上当 NOP（p.2835，§A.1）。

## 4 ModR/M 与 SIB

### 4.1 ModR/M 三字段（p.527，§2.1.3）

| 字段 | 位 | 作用 |
| --- | --- | --- |
| mod | 7:6 | 00 无位移 / 01 disp8 / 10 disp32 / 11 寄存器 |
| reg/opcode | 5:3 | 寄存器号，或 opcode 扩展（"digit"，写作 /0…/7） |
| r/m | 2:0 | 寄存器号或内存寻址形式 |

- 32 种 mod×r/m 组合：24 种内存 + 8 种寄存器（p.528，§2.1.5）。
- 需要 SIB 的形式：`mod!=11 且 r/m=100`（32/64 位）；16 位模式没有 SIB（p.527；p.529-531 表 2-1/2-2/2-3）。
- 16 位寻址只有 `[BX+SI]/[BX+DI]/[BP+SI]/[BP+DI]/[SI]/[DI]/[BP]/[BX]` + disp8/disp16（p.529 表 2-1）。

### 4.2 SIB（p.527；p.531 表 2-3）

| 字段 | 位 | 作用 |
| --- | --- | --- |
| scale | 7:6 | 变址比例 1/2/4/8 |
| index | 5:3 | 变址寄存器；index=100B 表示"无变址"（64 位模式下 REX.X 参与后，RSP 与 R12 可区分） |
| base | 2:0 | 基址寄存器；base=101B 且 mod=00 表示"无基址 + disp32"（32 位）或 RIP-relative（64 位） |

- 特殊组合：`mod=00,r/m=101` 在 32 位是 disp32 无基址，在 64 位变成 RIP+disp32（p.536，§2.2.1.6 表 2-7）。
- `SIB.base=101,mod=00` 是"无基址"；`SIB.index=100` 是"无变址"；REX 会改变这些特殊值的解释（p.535 表 2-5）。
- 64 位模式下 RBP/R13 作为基址且无位移时必须用 `mod=01,disp8=0`，否则 `mod=00,r/m=101` 被解释成 RIP-relative（p.535-536，§2.2.1.2/2.2.1.6）。

### 4.3 位移与立即数

- 位移紧跟在 ModR/M（或 SIB）之后，1/2/4 字节；64 位模式仍只有 8/32 位位移，但符号扩展到 64 位（p.527，§2.1.4；p.535，§2.2.1.3）。
- 立即数总在最后，1/2/4/8 字节；64 位操作数时普通立即数仍 32 位并符号扩展，只有 MOV r64, imm64（B8-BF + REX.W）是 64 位立即数（p.535，§2.2.1.5）。
- 指令长度受 15 字节限制，前缀过多会 #GP。

## 5 64 位模式：REX 前缀

- REX 是 40H-4F 单字节前缀，格式 `0100WRXB`（p.532-533，§2.2.1/2.2.1.2，表 2-4）。
- 位含义（p.533 表 2-4）：W=64 位操作数；R=扩展 ModR/M.reg；X=扩展 SIB.index；B=扩展 r/m/SIB.base/opcode reg。
- 只允许一个 REX，必须紧邻 opcode（或 escape 0F）之前；有 mandatory prefix 时顺序为 `66/F2/F3 → REX → opcode`（p.532，§2.2.1.2）。
- 64 位模式不再有单字节 INC/DEC（40H-4F 被 REX 占用），用 FF /0、FF /1（p.532，§2.2.1.2）。
- REX.W 与 66H 同用：66H 被忽略；REX.W=0 + 66H 表示 16 位操作数（p.532，§2.2.1.2）。
- 访问 CR8-CR15、DR8-DR15 用 REX.R；CR8 = TPR，且 CR9-CR15/DR8-DR15 在首代实现中未实现，访问会 #UD（p.536，§2.2.2）。
- 默认 64 位操作数的两类指令：near 分支；隐式引用 RSP 的指令（p.536，§2.2.1.7）。
- 高字节寄存器陷阱：有 REX 时 AH/BH/CH/DH 不可编码，改用 SPL/BPL/SIL/DIL（p.532-534，§2.2.1.2；附录 B p.2868 表 B-5 注 1）。

## 6 64 位模式：RIP-relative 与 moffset

- `mod=00,r/m=101` 的 Disp32 在 64 位模式重新定义为 RIP+Disp32，范围 ±2 GiB（p.536，§2.2.1.6）。
- 该编码与 REX.B 无关：REX.B=1 + r/m=101 + mod=00 仍是 RIP-relative；要表示 R13 无位移必须 `mod=01,disp8=0`（p.536）。
- 地址大小前缀（67H）不会关闭 RIP-relative，只把有效地址截断/零扩展到 32 位（p.536）。
- MOV 的 moffset 形式（A0-A3）在 64 位模式直接使用 64 位绝对地址，不需前缀（p.535，§2.2.1.4）。

## 7 VEX 编码（AVX/AVX2/FMA/BMI 等）

### 7.1 形式与约束

- 2 字节 VEX：首字节 C5H；3 字节 VEX：首字节 C4H（p.538，§2.3.5）。
- VEX 必须是最后一个前缀、紧邻 opcode；VEX 与 LOCK、66/F2/F3、REX 同用都会 **#UD**（p.537，§2.3.2-2.3.4）。
- VEX 与 MMX 寄存器源/目的同用 #UD（p.538）。
- 2 字节 VEX 只提供 REX.R 等价能力；3 字节 VEX 提供 R/X/B 与 W（p.538）。
- VEX 字段采用 **反码**（1's complement）：寄存器 0 编码为 1111B，寄存器 15 编码为 0000B（p.538-540）。

### 7.2 字段（p.539 图 2-9；p.541-543）

| 字段 | 位置 | 含义 |
| --- | --- | --- |
| R | VEX byte1[7] | 反转的 REX.R；非 64 位必须为 1 |
| X | 3 字节 VEX byte1[6] | 反转的 REX.X；非 64 位必须为 1（否则是 LES/LDS） |
| B | 3 字节 VEX byte1[5] | 反转的 REX.B；非 64 位忽略 |
| m-mmmm | 3 字节 VEX byte1[4:0] | 隐含 opcode 映射：00001=0F、00010=0F38、00011=0F3A；2 字节 VEX 隐含 0F（p.542 表 2-10） |
| W | 3 字节 VEX byte2[7] | 与 REX.W 类似的 opcode 特定/64 位提升；无定义时为 0，否则 #UD（p.540） |
| vvvv | 2 字节 byte1[6:3] / 3 字节 byte2[6:3] | 第一源寄存器（反码）；不用时必须 1111B，否则 #UD（p.540-541） |
| L | byte1[2] / byte2[2] | 0=128-bit/scalar，1=256-bit（p.542 表 2-11） |
| pp | byte1[1:0] / byte2[1:0] | 隐含前缀：00 无、01=66、10=F3、11=F2（p.543 表 2-12） |
| opcode | VEX 之后 1 字节 | 必须合法，否则 #UD（p.543，§2.3.7） |
| imm8[7:4] | 4 操作数指令 | 第三源寄存器（VBLENDVPD/VBLENDVPS/PBLENDVB）（p.543，§2.3.9） |

- VEX.128 写 XMM 目的时清零对应 YMM 的高 128 位；legacy SSE 不清零（p.543，§2.3.10）。这条对混合 SSE/AVX 代码的正确性至关重要。
- AVX 指令（含 VEX）长度不超过 11 字节，但架构上限仍是 15（p.544，§2.3.11）。
- VSIB：AVX2 gather 用 SIB 的 index 字段编码向量变址寄存器（XMM/YMM），scale/base 用法同普通 SIB；仅 32/64 位有效地址、仅 VEX（p.544-545，§2.3.12）。

## 8 EVEX 编码（AVX-512 / AVX10 基础）

- EVEX 是 **4 字节前缀**，首字节固定 62H，后接 P0/P1/P2（p.561，§2.7.1 图 2-10/2-11）。
- 相对 VEX 的能力：32 个向量寄存器、opmask（k0-k7）、disp8*N 压缩位移、嵌入广播、静态舍入、SAE（p.561，§2.7.1）。

### 8.1 位域（p.561-562，表 2-30）

| 字段 | 位置 | 含义 |
| --- | --- | --- |
| P[2:0] | mmm | 映射：1/2/3/5/6 合法（000/100/111 非法 #UD）；1/2/3 对应 0F/0F38/0F3A（p.562，§2.7.1） |
| P[3] | 保留 | 必须 0，否则 #UD |
| P[4] | R' | 扩展 ModR/M.reg 到 32 寄存器（反码） |
| P[7:5] | R/X/B | 扩展下 8 个寄存器（反码） |
| P[6] | X | 高位寄存器扩展（无 SIB/VSIB 时） |
| P[9:8] | pp | 同 VEX.pp |
| P[10] | 固定 | 必须 1，否则 #UD |
| P[14:11] | vvvv | 第二源/索引寄存器（反码） |
| P[15] | W | 操作数提升/opcode 扩展 |
| P[18:16] | aaa | opmask 寄存器 k0-k7 |
| P[19] | V' | vvvv/VIDX 的高位（反码） |
| P[20] | b | 广播/静态舍入/SAE 上下文 |
| P[22:21] | L'L | 向量长度（或舍入控制） |
| P[23] | z | 1=zeroing，0=merging（p.564，§2.7.4） |

### 8.2 关键约束

- 向量长度：L'L=00 128、01 256、10 512、11 保留（#UD）（p.567 表 2-36）。
- k0 **不能**作为谓词（aaa=000 表示无掩码）；只能作为普通源/目的（p.564，§2.7.4）。
- zeroing-masking 与 merging-masking：EVEX.z=0 保留目的旧值，z=1 把未选元素清 0；只写内存的指令通常不允许 zeroing（p.564）。
- 嵌入广播：仅 load+op 指令、32/64 位元素、源为内存时；纯 load/store 与 sub-dword 不支持（p.565-566，§2.7.5/2.7.7）。
- 静态舍入/SAE：仅 reg-reg 的 FP 指令，scalar 或 512-bit；启用时隐含 SAE，覆盖 MXCSR.RC/mask（p.566，§2.7.8/2.7.9）。
- disp8*N：EVEX 的 disp8 要乘以 tupletype 的 N（如 full vector 512-bit N=64；tuple1 scalar 按元素大小；广播按元素大小），
  具体 N 由指令页的 tupletype 行给出（p.565 表 2-34/2-35）。模拟器必须实现，否则地址算错。
- #UD 方程：状态相关（XCR0 未启用）、opcode 无关（P[3]=1/P[10]=0/mmm 非法）、opcode 相关（aaa/z/寄存器编码）三类（p.567-569，§2.7.11）。
  例如 512-bit EVEX 需要 XCR0[7:5]=111 且 XCR0[2:1]=11（p.567 表 2-37）。
- 标量 EVEX 仍可用 32 个寄存器，支持掩码（只用 k 的最低位），不支持广播（p.569，§2.7.13）。

## 9 AMX 与特殊 ModR/M 记法（p.545-546，§2.4）

- AMX 指令用 `sibmem` 表示"ModR/M+SIB 指向内存，index 可表示行步长（stride）"；SIB.scale 照常使用（p.545-546，§2.4）。
- 编码框里的非标准记法：
  - `11:rrr:bbb`：mod 固定 11，reg=r、r/m=b；
  - `!(11)`：mod 必须不是 11（0/1/2）；
  - `mm:101:bbb`：mod=mm、reg=101 固定、r/m=bbb；
  - `/digit`：reg 字段作为 opcode 扩展（p.546，§2.4 NOTE）。
- AMX 状态由 XCR0 位 17/18 控制（TILECFG/TILEDATA），见 `01-architecture.md` §2.5。

## 10 异常分类（为什么解码器/OS 必须读）

Vol.2 第 2.5/2.8/2.9/2.10 节把 SIMD 指令按"内存参数大小、是否对齐、是否可能产生 #XM、是否支持 fault suppression"
分成 AVX/SSE 的 Type 1-13 与 EVEX 的 E1-E12NP（p.546-594，§2.5/2.8/2.9/2.10）。用途：

- 判断一条指令是否可能对"按需分页"的内存访问产生 `#PF` 之外的 `#XM`（x87/SIMD 浮点异常）；
- 判断 AVX-512 的 load+op 是否支持 **memory fault suppression**（E## 支持，E##NF 不支持）；
- 决定 OS 的异常表与 VM exit 处理（例如 EPT violation 注入 #VE 的语义）。

具体类别表见 p.547 表 2-14（AVX/SSE）、p.569-572 表 2-42/2-43（EVEX）。

## 11 手工解码示例

1. `48 B8 88 77 66 55 44 33 22 11`：REX.W=1（48H）→ `B8+rd` 是 MOV r64, imm64 → `MOV RAX, 1122334455667788H`（p.535，§2.2.1.5）。
2. `F3 0F E6`：F3 是 mandatory prefix，0F E6 在 0F 映射 → `CVTDQ2PD`（p.527，§2.1.2）。
3. `66 0F 38 01 /r`：66 是 mandatory prefix，0F 38 是 3 字节 escape → `PHADDW`（p.527）。
4. `66 0F 3A 0F C1 08`：0F3A 表，opcode 0F，ModR/M=C1（mod=11,reg=000,r/m=001）→ `PALIGNR XMM0, XMM1, 8`（p.2839，例 A-3）。
5. `03 05 00 00 00 00`：1 字节 opcode 03 = ADD Gv,Ev；ModR/M=05 → mod=00,r/m=101 → disp32=0 → `ADD EAX, [0]`（p.2838，例 A-1）。

## 12 附录 A/B 使用法

- 附录 A（p.2835-2864）：1/2/3 字节操作码表、x87 ESC 表、ModR/M opcode 扩展表。查表步骤：
  跳过前缀（66/F2/F3、REX）→ 取 opcode 字节 → 用高 4 位/低 4 位定位行列 → 看条目是"助记符+操作数类型"还是"group"；
  group 表示 reg 字段是 opcode 扩展，再查 Table A-6（p.2837-2839，§A.1/§A.2.4）。
- 附录 B（p.2865-2978）：机器指令格式、reg/sreg/eee/w/s/d/tttn 字段编码、通用/MMX/SSE/x87/VMX 指令格式表。
  写解码器时优先用附录 B 的表格核对字段，不要凭 opcode 记忆（p.2865-2870，§B.1）。

## 13 本章结论

- x86 指令 = 前缀 + opcode + ModR/M(+SIB) + 位移 + 立即数；长度上限 15 字节，立即数永远在最后。
- Legacy 前缀分四组、可任意顺序；F2/F3/66 既可能是重复/覆盖，也可能是 mandatory prefix，必须结合 opcode 判断。
- REX 只存在于 64 位模式，格式 `0100WRXB`，必须紧邻 opcode；32 位写零扩展、64 位立即数仅 MOV r64,imm64。
- RIP-relative 是 64 位模式对 `mod=00,r/m=101` 的重新定义；RBP/R13 无位移必须用 disp8=0 形式。
- VEX/EVEX 用反码编码寄存器；与 legacy 前缀、REX、LOCK 混用通常 #UD；VEX.128 会清零 YMM 高位，legacy SSE 不会。
- EVEX 的 P[3]=0、P[10]=1、mmm 合法集、opmask k0 不能作谓词、disp8*N 的 tupletype、XCR0 状态要求，是模拟器和 JIT 最容易写错的五处。
- 遇到"这条指令为什么 #UD/#GP"的问题，按顺序查：前缀合法性 → opcode 合法性 → ModR/M/SIB 特殊编码 → REX/VEX/EVEX 约束 → XCR0/CR4 状态。
