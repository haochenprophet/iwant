# 03 指令参考：怎么读、怎么查、怎么用（Vol.2 指令参考 + Vol.1 第 5 章）

> 对应 Vol.2 第 3-6 章（A-L/M-U/V/W-Z，p.597-2752）、第 7 章 SMX（p.2753-2794）、第 8 章 Xeon Phi 专有指令（p.2795-2834）、附录 C intrinsics（p.2979-2994），
> 以及 Vol.3 第 31 章 VMX 指令（p.4101-4132）与第 38 章 SGX 指令（p.4299-4454）；Vol.1 第 5 章是分类总览（p.113-154）。
> 本文件不复制每条指令的全部文字，而是给出"查到并正确理解"的方法 + 代表性指令索引 + 模板解读。

## 1 指令参考的排序与范围

| 范围 | 内容 | PDF 页 |
| --- | --- | --- |
| Vol.2 第 3 章 | 指令 A-L | 597-1220 |
| Vol.2 第 4 章 | 指令 M-U | 1221-1962 |
| Vol.2 第 5 章 | 指令 V | 1963-2682 |
| Vol.2 第 6 章 | 指令 W-Z | 2683-2752 |
| Vol.2 第 7 章 | SMX/GETSEC 参考 | 2753-2794 |
| Vol.2 第 8 章 | Intel Xeon Phi 专有指令 | 2795-2834 |
| Vol.3 第 31 章 | VMX 指令（VMCALL/VMLAUNCH/VMREAD/INVEPT…） | 4101-4132 |
| Vol.3 第 38 章 | SGX 指令（ENCLS/ENCLU/ENCLV 叶子） | 4299-4454 |
| Vol.2 附录 C | 编译器 intrinsic 与函数等价表 | 2979-2994 |

- 同一助记符的多个形式合并在一个"指令块"里：如 `MOV` 覆盖寄存器/内存/立即数/段/控制寄存器等多种 opcode；
  `MOVS/MOVSB/MOVSW/MOVSD/MOVSQ` 是一个块；`VPMOVB2M/VPMOVW2M/VPMOVD2M/VPMOVQ2M` 是一个块（p.2500）。
- 指令块按**助记符字母序**排列，不按功能；找"所有字符串指令"用 Vol.1 第 5.1.8 节（p.113-154）的分类表，再回 Vol.2 各页。
- 机器可读索引：`data/instructions.csv`（815 块）与 `data/mnemonics.csv`（1,148 个助记符，含别名/多形式）。

## 2 指令页的固定模板（以 AAA 为例，p.615-616，Vol.2A 3-19/3-20）

1. **标题**：`MNEMONIC—Short description`（如 `AAA—ASCII Adjust After Addition`）。
2. **Instruction Operand Encoding** 表：`Op/En` 代码 + Operand 1-4 的编码方式（如 `ZO N/A N/A N/A N/A`）。
3. **Description**：语义、隐含操作数、模式/特权限制（AAA：仅 legacy/compat，64 位模式无效）。
4. **Operation**：伪代码（`IF…FI`、`:=`、`AX := AX + 106H`），这是实现模拟器的直接依据。
5. **Flags Affected**：哪些 flag 被设置/清除/未定义（AAA：AF/CF 设置，OF/SF/ZF/PF 未定义）。
6. **Exceptions**：分 `Protected/Real-Address/Virtual-8086/Compatibility/64-Bit Mode Exceptions` 段落；
   每条 `#UD/#GP/#PF/...` 后给触发条件（如 "If the LOCK prefix is used"）。
7. **页脚 opcode 表**：`Opcode | Instruction | Op/En | 64-bit Mode | Compat/Leg Mode | Description`（AAA：`37 AAA ZO Invalid Valid`）。

较长的指令页（MOV p.1255-1263、CPUID p.813-857、CALL p.735-751）会重复模板并在多页里散布多张 opcode 表；
读的时候先看"Instruction Operand Encoding"确定 Operand 1-4 的角色，再看 Opcode 表的 64-bit/Compat 列判断模式合法性。

### 2.1 Op/En 代码

`Op/En` 是"操作数编码"键：它指向页内 Instruction Operand Encoding 表的一行，说明每个操作数是 ModR/M.reg、r/m、VEX.vvvv、imm8 等哪种编码。
常见值：`ZO`（无操作数）、`RM`/`MR`/`MI`/`M`（ModR/M + 寄存器/内存/立即数）、`RVM`/`RVMR`（VEX/EVEX 多源）、`A`/`O`（直接/绝对地址）、`NP`/`I` 等。
**不要**把 Op/En 当作指令语义；它只描述编码（p.615、p.1500、p.2500 的页首表）。

### 2.2 Flags 的读法

- 每页 `Flags Affected` 给出该指令对 OF/SF/ZF/AF/PF/CF 等的影响（"set/clear/undefined/unaffected/modified"）。
- Vol.1 附录 A（p.437-440，§A.1）给出**指令 → flag** 的交叉引用，代码：`T` 测试、`M` 修改、`0` 清、`1` 置、`—` 未定义、`R` 恢复、空白 不影响（表 A-1，p.437）。
- Vol.1 附录 B（p.441-442，§B.1）给出 `Jcc/SETcc/CMOVcc/FCMOVcc` 的 16 个条件码（O/NO/B/C/NAE/NB/NC/AE/E/Z/NE/NZ/BE/NA/NBE/A/S/NS/P/PE/NP/PO/L/NGE/NL/GE/LE/NG/NLE/G）
  及其 flag 组合（表 B-1）；"above/below" 用于无符号（CF），"greater/less" 用于有符号（SF/OF）（p.442）。
- 写条件分支/模拟器时，flag 的**未定义**状态不能假设为 0；要么按架构保留旧值，要么在文档里标明不可依赖。

### 2.3 Exceptions 的读法

- 页内 Exceptions 按模式分段；`#UD`、`#GP(0)`、`#SS(0)`、`#PF(fault-code)`、`#AC(0)`、`#CP` 等是常见项。
- 对 SIMD 指令，页内还会引用 "Other Exceptions: See Table 2-29, Type 13..." 这类"异常类"表；
  这些类型表在 Vol.2 §2.5/2.8（p.546-594）以及 §3.1（指令参考引言）里定义（见 `02-instruction-encoding.md` §10）。
- **不能**只看 `Operation` 实现异常：内存操作数可能产生 #PF/#SS/#GP，指令长度/前缀可能 #UD，FP 指令可能 #XM；以页内 Exceptions/Other Exceptions 为准。

## 3 查找流程（推荐）

```text
1. 手上有助记符：python ai/intel-x86/tools/x86_lookup.py MOV
   → 得到指令块页范围（PDF 页）与印刷页，再用 show_pages.py 打开。
2. 手上只有 opcode 字节：按 02 篇的方法解码，再查附录 A 操作码表（p.2835-2864）定位助记符。
3. 想知道 flag 影响：先看指令页 Flags Affected；再用附录 A（p.437-440）反查。
4. 想知道"哪些指令属于字符串/系统/AVX-512"：看 Vol.1 第 5 章（p.113-154）的分类清单。
5. 想知道 intrinsic：查指令页 "Intel C/C++ Compiler Intrinsic Equivalent" 段，或附录 C（p.2979-2994）。
```

多助记符块示例：
- `IRET/IRETD/IRETQ`（p.1134-1147）：一个块覆盖三种操作数大小；
- `FADD/FADDP/FIADD`（p.957-959）：x87 不同形式；
- `VPMOVB2M/VPMOVW2M/VPMOVD2M/VPMOVQ2M`（p.2500）：EVEX 掩码转换；
- `MOVS/MOVSB/MOVSW/MOVSD/MOVSQ`（p.1330-1333）：一个块覆盖字节/字/双字/四字串操作。

## 4 代表性指令索引

下表由 `data/instructions.csv` 抽取（页码为 PDF 页范围/印刷起始页），用于快速打开原文；不是全部指令清单。

| 助记符 | 简短语义 | 印刷起始页 | PDF 页范围 |
| --- | --- | --- | --- |
| `MOV` | Move | 4-35 | 1255-1263 |
| `ADD` | Add | 3-32 | 628-629 |
| `ADC` | Add With Carry | 3-27 | 623-625 |
| `AND` | Logical AND | 3-78 | 674-675 |
| `CMP` | Compare Two Operands | 3-179 | 775-776 |
| `TEST` | Logical Compare | 4-703 | 1923-1924 |
| `JMP` | Jump | 3-552 | 1148-1156 |
| `CALL` | Call Procedure | 3-139 | 735-751 |
| `RET` | Return From Procedure | 4-558 | 1778-1790 |
| `PUSH` | Push Word, Doubleword, or Quadword Onto the Stack | 4-516 | 1736-1738 |
| `POP` | Pop a Value From the Stack | 4-392 | 1612-1616 |
| `LEA` | Load Effective Address | 3-594 | 1190-1191 |
| `CPUID` | CPU Identification | 3-217 | 813-857 |
| `RDMSR` | Read From Model Specific Register | 4-537 | 1757-1758 |
| `WRMSR` | Write to Model Specific Register | 6-9 | 2691-2692 |
| `SYSCALL` | Fast System Call | 4-687 | 1907-1909 |
| `SYSRET` | Return From Fast System Call | 4-696 | 1916-1918 |
| `INVLPG` | Invalidate TLB Entries | 3-533 | 1129-1130 |
| `IN` | Input From Port | 3-504 | 1100-1101 |
| `OUT` | Output to Port | 4-176 | 1396-1397 |
| `HLT` | Halt | 3-488 | 1084-1084 |
| `CLI` | Clear Interrupt Flag | 3-166 | 762-763 |
| `STI` | Set Interrupt Flag | 4-662 | 1882-1883 |
| `LOCK` | Assert LOCK# Signal Prefix | 3-609 | 1205-1206 |
| `MFENCE` | Memory Fence | 4-22 | 1242-1242 |
| `LFENCE` | Load Fence | 3-598 | 1194-1194 |
| `SFENCE` | Store Fence | 4-616 | 1836-1836 |
| `XCHG` | Exchange Register/Memory With Register | 6-28 | 2710-2711 |
| `CMPXCHG` | Compare and Exchange | 3-208 | 804-805 |
| `RDRAND` | Read Random Number | 4-544 | 1764-1765 |
| `RDSEED` | Read Random SEED | 4-546 | 1766-1767 |
| `VMCALL` | Call to VM Monitor | 31-9 | 4109-4110 |
| `INVEPT` | Invalidate Translations Derived from EPT | 31-3 | 4103-4105 |
| `INVVPID` | Invalidate Translations Based on VPID | 31-6 | 4106-4108 |
| `ENCLS` | Execute an Enclave System Function of Specified Leaf Number | 38-9 | 4307-4308 |
| `ENCLU` | Execute an Enclave User Function of Specified Leaf Number | 38-11 | 4309-4311 |
| `ENCLV` | Execute an Enclave VMM Function of Specified Leaf Number | 38-14 | 4312-4314 |
| `XSAVE` | Save Processor Extended States | 6-54 | 2736-2738 |
| `XRSTOR` | Restore Processor Extended States | 6-45 | 2727-2731 |
| `WRPKRU` | Write Data to User Page Key Register | 6-11 | 2693-2694 |
| `RDPKRU` | Read Protection Key Rights for User Pages | 4-540 | 1760-1761 |
| `LDTILECFG` | Load Tile Configuration | 3-591 | 1187-1189 |

## 5 Vol.1 第 5 章：按功能找指令

Vol.1 第 5 章（p.113-154）先给指令集总览，再按功能分类列出助记符与简短说明（每类对应 1.x 小节）：

| 节 | 类别 | 页 |
| --- | --- | --- |
| §5.1.1 | 数据传送（MOV/MOVSX/MOVZX/PUSH/POP/XCHG/LEA/…） | p.113-154 |
| §5.1.2 | 二进制算术（ADD/ADC/SUB/SBB/INC/DEC/NEG/CMP/MUL/IMUL/DIV/IDIV） | 同上 |
| §5.1.3 | 十进制算术（DAA/DAS/AAA/AAS/AAM/AAD） | 同上 |
| §5.1.4 | 逻辑（AND/OR/XOR/NOT/TEST） | 同上 |
| §5.1.5 | 移位/循环（SAL/SAR/SHL/SHR/ROL/ROR/RCL/RCR/SHLD/SHRD） | 同上 |
| §5.1.6 | 位/字节（BT/BTS/BTR/BTC/BSF/BSR/SETcc/TZCNT/LZCNT/POPCNT） | 同上 |
| §5.1.7 | 控制转移（JMP/Jcc/CALL/RET/LOOP/INT/IRET） | 同上 |
| §5.1.8 | 字符串（MOVS/CMPS/SCAS/LODS/STOS/INS/OUTS + REP） | 同上 |
| §5.1.9 | I/O（IN/OUT/INS/OUTS） | 同上 |
| §5.1.10 | ENTER/LEAVE | 同上 |
| §5.1.11 | flag 控制（STC/CLC/CMC/STD/CLD/STI/CLI/LAHF/SAHF/PUSHF/POPF） | 同上 |
| §5.1.12 | 段寄存器（LDS/LES/LFS/LGS/LSS/MOV） | 同上 |
| §5.1.13 | 杂项（LEA/NOP/UD2/CPUID/XLAT/…） | 同上 |
| §5.1.14 | XSAVE/XRSTOR 等用户态状态保存 | 同上 |
| §5.1.15 | RDRAND/RDSEED | 同上 |
| §5.1.16 | BMI1/BMI2（ANDN/BEXTR/BLSI/BLSMSK/BLSR/BZHI/MULX/PDEP/PEXT/RORX/SARX/SHLX/SHRX） | 同上 |

后续各章按扩展分：x87（p.205-238）、MMX（p.239-250）、SSE（p.251-294）、SSE3/SSSE3/SSE4/AES-NI（p.295-318）、
XSAVE 状态管理（p.319-346）、AVX/FMA/AVX2（p.347-382）、AVX-512（p.383-398）、TSX（p.399-406）、CET（p.407-420）、AMX（p.421-428）。
这些章讲"编程模型 + 指令用法"，具体 opcode/Operation 仍在 Vol.2 各自指令页。

## 6 整数/系统指令的阅读要点（代表性）

| 指令 | 关键语义（回原文核对） | 页 |
| --- | --- | --- |
| MOV | 数据传送的"总入口"；覆盖 r/m、立即数、段寄存器、CR/DR、moffset；64 位立即数只有 `MOV r64, imm64` | p.1255-1263 |
| ADD/ADC | ADD 影响全部算术 flag；ADC 把 CF 作为输入；多精度运算靠 CF 链 | ADD p.628-629；ADC p.623-625 |
| CMP/TEST | 只改 flag 不写结果；CMP 做减法，TEST 做逻辑与 | CMP p.775-776；TEST p.1923-1924 |
| JMP/Jcc | JMP 有 rel8/rel32、r/m、far 形式；Jcc 用 16 个条件码；64 位模式 near 分支默认 64 位操作数 | JMP p.1148-1156；条件码 p.441-442 |
| CALL/RET | 近/远调用；特权级变化经调用门+ TSS 切栈；RET n 释放参数 | CALL p.735-751；RET p.1778-1790 |
| PUSH/POP | 栈向低地址；64 位模式栈宽 64 位；POP SS/MOV SS 有中断阻塞语义 | PUSH p.1736-1738；POP p.1612-1616 |
| LEA | 只算有效地址，不访问内存；常用于地址运算 | p.1190-1191 |
| CPUID | 叶/子叶枚举；序列化；`EAX=0` 厂商标识；叶定义横跨 p.814-857 | p.813-857 |
| RDMSR/WRMSR | 读/写 MSR；必须 CPL0；地址在 ECX；结果 EDX:EAX；MSR 地址与位域查 Vol.4 | RDMSR p.1757-1758；WRMSR p.2691-2692 |
| SYSCALL/SYSRET | 快速系统调用；使用 IA32_STAR/LSTAR/CSTAR/FMASK 等 MSR | p.1907-1909 / p.1916-1918 |
| IRET/IRETD/IRETQ | 从中断/异常返回；恢复 CS:EIP/RFLAGS（+SS:RSP）；CET 下还要校验影子栈 | p.1134-1147 |
| INVLPG | 使单个页的 TLB 项失效；特权指令 | p.1129-1130 |
| IN/OUT/INS/OUTS | I/O 端口访问；受 IOPL 与 I/O bitmap 限制 | p.1100-1101 / p.1396-1397 / p.1106-1108 / p.1398-1401 |
| 串指令 MOVS/CMPS/SCAS/LODS/STOS | 用 DS:ESI/ES:EDI，DF 控制方向，REP 重复，RCX/ECX 计数 | p.1330-1333 / 791-794 / 1824-1827 / 1207-1212 / 1885-1887 |
| 原子指令 LOCK/XCHG/CMPXCHG | LOCK 前缀只对读-改-写内存指令合法；XCHG 隐含 LOCK；CMPXCHG 用于 CAS | LOCK p.1205-1206；XCHG p.2710-2711；CMPXCHG p.804-805 |
| 屏障 MFENCE/LFENCE/SFENCE | 内存序；MFENCE 全序、LFENCE 读/指令序、SFENCE 写序 | p.1242 / p.1194 / p.1836 |
| RDRAND/RDSEED | 硬件随机数；CF 表示成功；RDSEED 用于种子 | p.1764-1765 / p.1766-1767 |
| XSAVE/XRSTOR | 按 XCR0 掩码保存/恢复扩展状态；OS 必须用 XSETBV 配好 XCR0 | p.2727-2738 |

VMX/SGX 指令不在 Vol.2 A-Z：`VMCALL` p.4109-4110、`VMLAUNCH/VMRESUME` p.4114-4116/4123、`INVEPT` p.4103-4105、`INVVPID` p.4106-4108，
`ENCLS` p.4307-4308、`ENCLU` p.4309-4311、`ENCLV` p.4312-4314；叶子语义见 `05-virtualization-and-security.md`。

## 7 附录 C：intrinsics

附录 C（p.2979-2994）把指令映射到 Intel C/C++ Compiler intrinsic 与函数等价物（如 `_mm_add_ps`、`_mm256_add_ps`、`_mm512_add_ps`），
是"想用编译器内建函数代替汇编写法"的第一查询点。注意：
- intrinsic 名字随编译器/头文件（immintrin.h 等）不同；Intel 编译器、GCC、Clang 的支持集不完全一致。
- 目标 CPU 是否支持某 intrinsic 由 CPUID 决定；编译期可用 `-mavx512f` 等开关，但运行期仍要检测。
- intrinsic 的语义以对应指令页为准，附录 C 只给名字映射。

## 8 常见误读

1. **把多个助记符当一个指令**：`MOV` 页里有很多 opcode 形式，每种的操作数/模式合法性不同（p.1255-1263）。
2. **忽略模式列**：页脚 opcode 表的 `64-bit Mode`/`Compat/Leg Mode` 列会写 Invalid/Valid；AAA 在 64 位无效（p.615）。
3. **只看 Operation，不看 Exceptions**：`Operation` 不含 #PF/#UD 的全部条件；以 Exceptions/Other Exceptions 为准。
4. **把 flags "undefined" 当 0**：未定义就是不可依赖（附录 A 的 `—`，p.437）。
5. **忽略 Op/En**：尤其 AVX-512 的 `ER`（嵌入式舍入）、`SAE`、`k` 掩码操作数，Op/En 表是解码依据（p.2500 等）。
6. **在 64 位模式用单字节 INC/DEC**：40H-4F 已是 REX，必须用 FF /0、FF /1（p.532）。

## 9 本章结论

- Vol.2 的指令参考是"模板化"的：每页固定给出 Opcode/Description/Operation/Flags/Exceptions/Intrinsic，读懂模板就能读所有指令。
- 指令按字母序排，功能分类在 Vol.1 第 5 章；两条路径配合使用：功能→分类→助记符→Vol.2 页。
- 815 个指令块 / 1,148 个助记符已建索引；多数"一个助记符一页"，复杂指令（MOV/CPUID/CALL）会跨多页并有多张 opcode 表。
- flags 以指令页 + 附录 A/B 为准；异常以页内 Exceptions/Other Exceptions + Vol.2 §2.5/2.8 异常类为准。
- VMX/SGX 指令不在 A-Z 卷里，而在 Vol.3 第 31/38 章；SMX 的 GETSEC 在 Vol.2 第 7 章；Xeon Phi 专有指令在 Vol.2 第 8 章。
- 写解码器/模拟器/JIT 时，最容易错的是模式列、Op/En、操作数大小与异常条件；按"前缀→opcode→ModR/M→REX/VEX/EVEX→模式→异常"逐层核对。
