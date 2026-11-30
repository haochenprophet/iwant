# ai/intel-x86：Intel SDM 提取与索引工作区

本目录是 `doc/intel/x86-kb/` 知识库的**数据生产工具与中间产物**，不直接面向读者。

## 来源

- `doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf`
- Intel® 64 and IA-32 Architectures Software Developer's Manual, Combined Volumes 1, 2A-D, 3A-D, 4
- Order Number **325462-080US**，**June 2023**，**5,066 PDF 页**，25.4 MB
- 另有单独四卷（253665 / 325383 / 325384 / 335592）在 `doc/intel/`；页码与合订本不同，本工作区统一用合订本页。

汇编教材（第二来源）：

- `doc/codeOfAssembly/x86汇编语言-从实模式到保护模式.pdf`（2012；选摘 257 页，正文 ch1-13，ch14-17 在 p.257 标注“内容从略”；配书源码 `booktool/c05…c17`）
- 用途：`doc/intel/x86-kb/10-assembly-language.md` 与 `11-assembly-to-x86-64.md`；机器索引 `data/asm_*`

## 目录

```
ai/intel-x86/
  README.md
  tools/
    extract_sdm.py     # PDF → work/pages.jsonl（每页 vol/printed/text）
    build_index.py     # → doc/intel/x86-kb/data/{chapters,sections,instructions,mnemonics,tables,figures,msrs,page_labels,manifest,stats}
    build_extra.py     # → chapter_stats / cpuid_leaves / exceptions / eflags / paging_bits
    show_pages.py      # 打印任意 PDF 页范围的提取文本
    x86_lookup.py      # 助记符/节号/表号/MSR 查询
    extract_asm_book.py  # 汇编书 PDF → work/asm-book/pages.jsonl
    build_asm_index.py   # → data/asm_chapters/sections/code_files/manifest
    show_asm_pages.py    # 打印汇编书任意页
    asm_lookup.py        # 汇编书章节/小节/源码查询
    verify_asm_samples.py # MBR 签名/GDT 常量/SDM 布局校验（38 项）
  work/
    pages.jsonl        # 提取全文（约 15 MB，生成物，不提交/不手改）
    asm-book/pages.jsonl  # 汇编书全文（257 页，生成物）
    outline.json       # PDF 书签（3,874 条）
    *.txt              # 研究过程中的抽样/统计文件（可删）
```

## 环境（本机实测）

- Python: `C:\Users\PC\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe`
- 依赖：`pypdf` 装在临时目录（不入库）：`%TEMP%\pdfdeps`
- 运行任何脚本前：`set PYTHONPATH=%TEMP%\pdfdeps`

首次准备：

```powershell
$py="C:\Users\PC\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe"
& $py -m pip install --target "$env:TEMP\pdfdeps" pypdf
$env:PYTHONPATH="$env:TEMP\pdfdeps"
```

## 流水线

```powershell
# 1) 提取（约 100 秒，5066 页）
& $py ai/intel-x86/tools/extract_sdm.py

# 2) 索引
& $py ai/intel-x86/tools/build_index.py
& $py ai/intel-x86/tools/build_extra.py

# 3) 查询
& $py ai/intel-x86/tools/x86_lookup.py MOV
& $py ai/intel-x86/tools/x86_lookup.py --section 4.5
& $py ai/intel-x86/tools/x86_lookup.py --table 4-5
& $py ai/intel-x86/tools/x86_lookup.py --msr IA32_APIC_BASE
& $py ai/intel-x86/tools/show_pages.py 3101 3116

# 4) 汇编书（第二来源）
& $py ai/intel-x86/tools/extract_asm_book.py
& $py ai/intel-x86/tools/build_asm_index.py
& $py ai/intel-x86/tools/asm_lookup.py --chapter 11
& $py ai/intel-x86/tools/show_asm_pages.py 199 210
& $py ai/intel-x86/tools/verify_asm_samples.py   # 38/38 OK
```

## 提取质量说明

- 全部 5,066 页成功提取；`pypdf` 对少量 CFF Type1 符号字体有告警，特殊数学符号可能缺失/变形。
- 页标签（`vol`/`printed`）从页眉/页脚正则恢复：支持 `2-4 Vol. 1`、`Vol. 2A 2-1`、`4-280 Vol. 2B`、
  `Vol. 3C 31-9`、`Vol. 2D A-1` 等格式；4,910/5,066 页识别到印刷页标签，其余为封面/目录/索引页。
- 指令块（815）来自"页首若干行出现 `MNEMONIC—Description`"的启发式；同一助记符跨页合并，范围到下一个指令头/章末。
- 表/图索引过滤了目录页的点线；仍可能漏掉跨行标题或把正文中的 "Table x-y" 引用误收。
- MSR 表（4,090 行）来自 Vol.4 行首 `ADDRH DEC NAME` 模式；扩展地址 MSR 在原文中会跨行（`0C000_xxxxH`），可能缺行——
  用 `show_pages.py` 回原页确认。
- 汇编书是**选摘版**：印刷页码不连续（p.47 页眉印 51），引用统一用 PDF 页 `book p.N`；章节/小节索引来自正文标题；
  `.asm` 均有 `.lst`，但 `booktool` 未附带 nasm 命令行程序（只有 `nasmide.exe`），本项目用 `.bin`/`.lst` 静态校验，未重新汇编。
- 汇编样本校验（`verify_asm_samples.py`）：4 个 MBR 均 512B+55AA；7 个手写 GDT 常量的 base/limit/G/D/B/P/DPL/type
  与 SDM 段描述符布局逐位一致；TSS/LDT 类型 9/2；38/38 OK（`data/asm_verification.csv`）。

## 安全/提交

- `work/pages.jsonl` 是生成物，不要提交、不要手改；`doc/intel/x86-kb/data/` 全部由脚本重建。
- 不要修改 `doc/intel/*.pdf`。
- 如果要从零复现：先确认 pypdf 可安装；断网时只能使用已生成的 `work/pages.jsonl` 与 `data/`。

## 现状

- 最后生成：2026-11-30
- 计数：sections 3,869 / instructions 815 / mnemonics 1,148 / tables 1,610 / figures 609 / MSR rows 4,090 /
  CPUID leaves 31 / exceptions 22 / chapters 81；汇编书 257 页 / 17 章 / 187 小节 / 23 个 .asm / 38 项校验 OK
- 知识库：`doc/intel/x86-kb/`；技能卡：`ai/skills/intel-x86/SKILL.md`；项目索引：`ai/kb/28-intel-x86.md`
