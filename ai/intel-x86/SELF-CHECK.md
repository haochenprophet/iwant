# Intel x86 知识库自检报告

> 任务：深度学习 Intel SDM 合订本 + `doc/codeOfAssembly/` 汇编教材，产出 intel-x86 skill 与知识库（含汇编开发专题）。
> 执行：kb-framework（子智能体）。日期：2026-11-30。
> 源文件实际路径：`doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf`
> （用户消息中的 `doc/intel-x86/325462-sdm-...pdf` 不存在；`doc/intel/` 下为同名合订本，已按此执行。）
> 版本：Intel SDM，Order **325462-080US**，**June 2023**，**5,066 PDF 页**，25,354,486 字节。

## 1 交付物

| 交付物 | 路径 | 规模 |
| --- | --- | --- |
| 技能卡 | `ai/skills/intel-x86/SKILL.md` | 231 行 / 11,507 字符 |
| 知识库入口 | `doc/intel/x86-kb/README.md` | 104 行 / 3,948 字符 |
| 知识库正文 | `doc/intel/x86-kb/00-index.md` … `11-assembly-to-x86-64.md` | 12 个文件，合计 2,415 行 / 127,191 字符 |
| 机器索引 | `doc/intel/x86-kb/data/` | 20 个文件（含汇编书索引/校验），1,477,438 字节 |
| 汇编教材 | `doc/codeOfAssembly/`（PDF + c05-c17 源码） | 257 页选摘 / 23 个 .asm；只读，未修改 |
| 汇编专题 | `10-assembly-language.md` / `11-assembly-to-x86-64.md` | 510 行 / 25,588 字符 |
| 项目级索引 | `ai/kb/28-intel-x86.md` | 117 行 / 5,999 字符 |
| 工具与提取 | `ai/intel-x86/` | 10 个脚本 + `work/pages.jsonl`（SDM，约 15 MB）+ `work/asm-book/pages.jsonl`（汇编书） |

知识库正文统计：

| 文件 | 行 | 字符 | 页引用 |
| --- | ---: | ---: | ---: |
| `00-index.md` | 207 | 14,281 | 25 |
| `01-architecture.md` | 146 | 7,474 | 100 |
| `02-instruction-encoding.md` | 205 | 9,470 | 95 |
| `03-instruction-reference.md` | 204 | 10,932 | 88 |
| `04-system-programming.md` | 272 | 13,963 | 163 |
| `05-virtualization-and-security.md` | 174 | 9,801 | 74 |
| `06-performance-and-monitoring.md` | 137 | 7,800 | 82 |
| `07-tables-and-formats.md` | 281 | 14,487 | 112 |
| `08-glossary.md` | 70 | 4,990 | 70 |
| `09-study-plan.md` | 187 | 7,008 | 82 |

## 2 提取与索引

- 全文提取：**5,066 / 5,066 页**（`work/pages.jsonl`，每页含 `pdf_page/vol/printed/text`）。
- 页标签恢复：**4,910 / 5,066** 页识别出印刷页标签（其余为封面/目录/索引页）。
- 索引计数（`data/manifest.json`）：
  - 卷 4 个（范围已核对：1=3-486，2=487-2994，3=2995-4506，4=4507-5066）
  - 章/附录 81
  - 小节 3,869
  - 指令块 815 / 助记符 1,148
  - 表 1,610 / 图 609
  - MSR 表行 4,090
  - CPUID 叶 31 / 异常向量 22 / 分页位 14 / EFLAGS 位 21
- 指令索引覆盖：Vol.2 A-Z 四章 + Vol.2 第 7 章 SMX + 第 8 章 Xeon Phi + Vol.3 第 31 章 VMX + 第 38 章 SGX。

## 3 校验结果

### 3.1 自动校验（`ai/intel-x86/tools/kb_check.py`）

```
pdf_pages: 5066
volume ranges: {'1': {'pdf_start': 3, 'pdf_end': 486}, '2': {'pdf_start': 487, 'pdf_end': 2994},
                '3': {'pdf_start': 2995, 'pdf_end': 4506}, '4': {'pdf_start': 4507, 'pdf_end': 5066}}
citations checked: 1025
data counts: {'sections': 3869, 'instructions': 815, 'mnemonics': 1148, 'tables': 1610,
              'figures': 609, 'msrs': 4090}
asm book: {'pages': 257, 'chapters': 17, 'sections': 187, 'asm_files': 23, 'verification': '38 OK'}
ALL CHECKS PASS
```

- 1025 处 `p.<N>` 页引用全部在 1..5066。
- 数据文件行数与 `manifest.json` 全部一致。
- 文档中引用的 `data/*`、`ai/intel-x86/tools/*` 路径全部存在。
- 技能卡 frontmatter 合法；`ai/kb/28-intel-x86.md` 存在。
- Markdown 表格完整性：全部 `.md` 逐块检查，**0 处列数不一致**。

### 3.2 内容抽查（20 页 + 10 条数值事实）

页/关键词抽查 20/20 通过（节选）：

| 检查 | 页 | 关键词 | 结果 |
| --- | ---: | --- | --- |
| 执行环境 | 65 | BASIC EXECUTION ENVIRONMENT | OK |
| 过程调用 | 155 | PROCEDURE CALLS | OK |
| 指令格式 | 525 | INSTRUCTION FORMAT | OK |
| EVEX | 561 | EVEX | OK |
| 操作码地图 | 2835 | OPCODE MAP | OK |
| MOV | 1255 | MOV | OK |
| CPUID | 813 | CPUID | OK |
| 分页 | 3101 | PAGING | OK |
| 中断 | 3191 | INTERRUPT AND EXCEPTION | OK |
| APIC | 3385 | ADVANCED PROGRAMMABLE INTERRUPT | OK |
| 缓存 | 3437 | MEMORY CACHE CONTROL | OK |
| VMX | 3933 | VIRTUAL MACHINE EXTENSIONS | OK |
| SGX | 4247 | SOFTWARE GUARD | OK |
| VMCALL | 4109 | VMCALL | OK |
| 性能监控 | 3709 | PERFORMANCE MONITORING | OK |
| 调试 | 3633 | DEBUG | OK |
| 异常表 | 3192 | Table 6-1 | OK |
| VMX 退出原因 | 4503 | BASIC EXIT REASONS | OK |
| MSR 章 | 4523 | MODEL-SPECIFIC REGISTERS | OK |
| 指令模板 | 615 | AAA / Op/En | OK（另 p.1500/2500 抽查） |

数值/地址抽查 10/10 通过：4-level 48 位（p.3102）、MAXPHYADDR（p.3106）、APIC base FEE00000H（p.3388）、
IA32_PERFEVTSELx 186H（p.3712）、IA32_PMCx 0C1H（p.3711）、VEX C5H（p.538）、EVEX 62H（p.561）、
EPT（p.4057）、ENCLS（p.4307）、SMRAM（p.4133）。

补充核对（本轮发现并修正）：

| 事实 | 原引用 | 修正后 |
| --- | --- | --- |
| 异常分类表 6-5 | p.3195 | §6.5 正文 p.3195 + 表 6-5 p.3223-3224 |
| 复位向量/CR0 复位值 | p.3335-3341 泛引 | §10.2.1 p.3339（CS=F000H、base=FFFF0000H、EIP=FFF0H、物理 FFFFFFF0H） |
| 5-level canonical 位 | 仅 p.74 | p.74 + p.3103（bits 63:56 vs 63:47） |
| IA32_PAT 页 | p.3466-3470 | §12.12 p.3469-3472；地址 277H 在 p.3470 |
| PEBS 设施页 | p.3780+ | §20.9 p.3850 起；IA32_DS_AREA p.3651-3655/p.3729 |
| LBR MSR 名 | `MSR_LASTBRANCH_*` 为主 | 新式 `IA32_LBR_x_*`/`IA32_LBR_CTL`/`IA32_LBR_DEPTH`（p.3706）；旧式为型号专用 |
| VMX 失败语义 | “置 ZF” | p.4102：VMfailInvalid CF=1/ZF=0；VMfailValid CF=0/ZF=1 + error |
| SMBASE 默认值 | 泛引 | p.4136（复位默认 30000H） |
| ENCLU 叶子 | 包含 EENTER/ERESUME | 改为已核对的 EEXIT/EGETKEY/EREPORT/EACCEPT/…（p.4309-4311） |
| CPUID 4H 参数叶 | 8000001DH（非 Intel） | 18H 确定性地址翻译（p.829） |

### 3.3 汇编教材学习与校验（第二来源）

- 对象：`doc/codeOfAssembly/`《x86汇编语言：从实模式到保护模式》（2012）。PDF 257 页为**选摘版**：
  正文 ch1-13，p.257 标注 ch14-17“内容从略”，但 `booktool/c14…c17` 源码完整。
- 全文提取 257/257 页；索引 17 章 / 187 小节 / 23 个 `.asm`（`data/asm_chapters.csv`、`asm_sections.csv`、`asm_code_files.csv`）。
- 逐页精读：ch3（NASM 工具链）、ch4-5（启动/MBR）、ch6-7（寻址/栈/循环）、ch8（ATA 加载器）、ch9（中断/PIC/RTC）、
  ch10-11（32 位/保护模式）、ch12（保护）、ch13（动态加载）；ch14-17 正文缺失但按源码精读（c14 门/LDT/TSS、c15 任务切换、
  c16 分页、c17 高半区内核/调度）。
- `verify_asm_samples.py`：**38/38 OK**——
  4 个 MBR 为 512B+`55AA`；7 个手写 GDT 常量的 base/limit/G/D/B/P/DPL/type 与 SDM 段描述符布局逐位一致；
  TSS/LDT 描述符类型=9/2；23 个 `.asm` 均有 `.lst`。
- 书/SDM 差异已列表核对（`10-assembly-language.md` §12）：8086 vs 386+ 复位状态、模式集合缺 SMM/IA-32e、
  64 位不支持硬件任务切换、A20 端口 0x92 是平台约定、8259A/RTC 非 SDM 等。
- 限制：PDF 是选摘版（印刷页码不连续、部分页缺失）；`booktool` 只有 `nasmide.exe`，没有命令行 nasm，
  因此未重新汇编，只用随书 `.bin`/`.lst` 做静态校验。

## 4 “逐行逐字”的完成度（如实说明）

用户要求“逐行、逐字、深度学习 5,066 页”。单会话上下文无法容纳全部正文，实际完成度为：

1. **100% 页面机器提取**（5,066/5,066），任意页可用 `show_pages.py` 打开原文文本；
2. **100% 章节/小节/指令/表/图索引**（3,869 小节等），任何术语可定位到页；
3. **核心章节逐页精读**（约 400-500 页，按批次阅读）：
   - Vol.1：第 3 章（p.65-82）、第 6 章（155-164）、第 7 章部分（179-190）、第 19-20 章（429-436）、附录 A/B（437-442）；
   - Vol.2：第 2 章（525-596）、指令页模板（615-616、1255 起、1500、2500）、CPUID 页（813-835）、附录 A/B 开头（2835-2870）、SMX（2753-2770）；
   - Vol.3：第 2-6 章（3057-3208）、第 9-12 章（3277-3452）、第 15 章（3491-3497）、第 18-20 章（3633-3639、3709-3718）、
     第 24-29 章（3933-4064）、第 31 章（4101-4112）、第 32 章（4133-4140）、第 33 章（4163-4170）、第 34/37/38 章（4247-4298 起）；
   - Vol.4：第 2 章开头与若干表格页（4523-4532、4588、4603、4917、4928）。
4. **其余章节**：以“节标题 + 表/图索引 + 要点导航”覆盖，具体位域/伪代码指回原页；不冒充已逐字读完。

知识库中未读章节不做细节断言；已写细节均来自上述精读/抽查页，并标注页码。

## 5 已知限制

1. 文本提取用 pypdf 7.2.0；少量 CFF Type1 符号字体有告警，特殊数学符号可能缺失/变形，遇到公式看原页。
2. 指令块用启发式（页首 `MNEMONIC—Description`），跨页合并/边界可能与出版结构有 1-2 页偏差；以 `instructions.csv` 页范围 + 原文页为准。
3. 表/图索引过滤了目录页点线，仍可能漏掉跨行标题或把正文引用误收。
4. MSR 表 4,090 行来自 Vol.4 行首模式；扩展地址 MSR（`0C000_xxxxH`、`4000_xxxxH`）在原文中跨行，可能缺行，需回原页确认。
5. 2023-06 之后的 ISA 扩展（APX/AVX10 等）不在本 PDF 内。
6. 本会话由 lead 分配的模型执行；子智能体无法自行切换"最大模型"，只保证在当前可用上下文内完成提取、精读与校验。
7. 运行期行为（性能、电源、VMX 具体 CPU 差异）需实测；知识库只给架构规则与型号相关项的枚举方法。
8. 汇编教材是 2012 年选摘版：ch14-17 正文从略（源码在）、印刷页码不连续；书/笔记的平台约定（A20 端口、8259A、MBR 0x7C00）不是 SDM 架构事实，已在 `10` 篇第 12 节标注。
9. 汇编样本未重新汇编（booktool 无命令行 nasm）：验证基于随书 `.bin`/`.lst` 与 SDM 位布局静态比对；要实际运行请用 VirtualBox/bochs/QEMU + 书配套 VHD 工具。

## 6 复现命令

```powershell
$py="C:\Users\PC\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe"
$env:PYTHONPATH="$env:TEMP\pdfdeps"     # pypdf 由 pip --target 安装
& $py ai/intel-x86/tools/extract_sdm.py        # ~100 秒
& $py ai/intel-x86/tools/build_index.py
& $py ai/intel-x86/tools/build_extra.py
& $py ai/intel-x86/tools/kb_check.py           # ALL CHECKS PASS
& $py ai/intel-x86/tools/x86_lookup.py MOV
& $py ai/intel-x86/tools/show_pages.py 3101 3112
& $py ai/intel-x86/tools/extract_asm_book.py     # 汇编书 257 页
& $py ai/intel-x86/tools/build_asm_index.py
& $py ai/intel-x86/tools/asm_lookup.py --chapter 11
& $py ai/intel-x86/tools/verify_asm_samples.py  # 38/38 OK
```

## 7 写入范围

- 新增：`ai/intel-x86/`、`ai/skills/intel-x86/`、`ai/kb/28-intel-x86.md`、`doc/intel/x86-kb/`。
- 未修改 `src/` 下任何文件；未修改 `doc/intel/*.pdf`。
- `work/pages.jsonl` 与 `data/` 为生成物，不要提交/手改（重建即可）。
- git status 中另见 `doc/codeOfAssembly/`、`doc/intel/url-x86-asm.txt`，非本任务产物。
