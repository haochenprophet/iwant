# 38 SPEC 精读笔记（逐章、逐页覆盖）

> 本文件是 SPEC 精读知识库的**索引与验收记录**；笔记正文在 `ai/kb/spec-notes/<spec>/<chapter-id>.md`。
> 抽取管线：`ai/tools/spec_deepread.py`；原始 PDF 在 `E:\spec`；概要 KB：`ai/kb/37-spec-library.md`。
> 目标：对抓取的 8 本 PDF 规格书逐章精读（每章覆盖全部页），完成后扩展到 E:\spec 既有本地规格书。

## 1. 方法与验收标准

```text
PDF → spec_deepread.py 按 PDF 大纲（顶层章节）抽取
    → E:\spec\_text\<spec>\chapters\<chapter-id>.txt（每页 "=== PAGE n ===" 标记）
    → 精读代理逐章读完文本 → ai/kb/spec-notes/<spec>/<chapter-id>.md（80–160 行，带页码引用）
    → spec_deepread.py --notes 校验：页覆盖无缺页/无重复 + 每章笔记存在且 ≥600 字节
```

笔记结构（每章统一）：

1. 章节定位；2. 关键内容（概念/字段与结构/流程与时序/寄存器或偏移/错误码/公式）；
3. 术语与缩写；4. 与 iwant 的映射；5. 未确认/抽取噪声（PDF 图不可读、错字、表缺失如实标注）。

**"精读"口径（如实）**：每章的 PDF 抽取文本被完整读取并逐节记录；图/扫描页无法 OCR 的部分
标注为噪声；笔记是读后的结构化摘要，不是规范逐字翻译，也不能替代原文。

## 2. 进度总表

| # | SPEC | 页数 | 章节 | 精读笔记 | 页覆盖 | 状态 |
| ---: | --- | ---: | ---: | ---: | --- | --- |
| 10 | LPC 1.1 | 54 | 3 | 3 | P1–P54 全 | ✅ 完成 |
| 20 | NCSI DSP0222 1.0 | 122 | 17 | 17 | P1–P122 全 | ✅ 完成 |
| 36 | BCM2835 ARM Peripherals | 205 | 11 | 11 | P1–P205 全 | ✅ 完成 |
| 37 | PCIe 4.0 Electrical Previews | 46 | 3 | 3 | P1–P46 全 | ✅ 完成 |
| 39 | SMBus 2.0 | 59 | 9 | 9 | P1–P59 全 | ✅ 完成 |
| 1 | IPMI 2.0 rev1.1 | 644 | 66 | 66 | P1–P644 全 | ✅ 完成 |
| 3 | UEFI 2.6 | 2706 | 136 | 85 | P1–P1700（part 1–2/3） | 🚧 进行中（85/136 章） |
| 16 | ARM GIC v2 | 214 | 14 | 14 | P1–P214 全 | ✅ 完成 |
| — | E:\spec 既有 32 本（ACPI/UEFI2.9/PCIe Base/eSPI/AST…） | 14,375 | — | 0 | 未开始 | 规划中（目标扩展项） |

**当前完成：7 本整本 + UEFI 2.6 前两部分（P1–P1700 / 85 章）/ 3,044 页 / 208 章 / 208 篇笔记**（Round 1: LPC/NCSI/BCM/PCIe4/SMBus；Round 2: IPMI 2.0；Round 3: ARM GIC v2；Round 4–5: UEFI 2.6 part 1–2）。

## 3. 本轮精读笔记入口

| SPEC | 笔记目录 | 关键内容（摘） |
| --- | --- | --- |
| UEFI 2.6（进行中） | [spec-notes/003-uefi2-6](spec-notes/003-uefi2-6/) | P1–P1700：启动管理、EFI System Table、GPT、Boot/Runtime Services、协议/句柄、Device Path、驱动模型、Block/Disk/ATA/NVMe/SD/RAM Disk、PCI Root Bridge/PCI 驱动模型、SCSI/iSCSI、USB 主机与 IO、Debug/压缩、ACPI/Unicode/EBC、FMP、PXE/HTTP Boot、TCP/IP/IPsec/FTP/TLS/ARP 网络栈 |
| ARM GIC v2 | [spec-notes/016-arm-gic](spec-notes/016-arm-gic/) | Distributor/CPU Interface、中断状态机与优先级、SGI/PPI/SPI、编程模型寄存器、虚拟化（GICH/GICV）、附录伪代码/寄存器名/修订/术语 |
| IPMI 2.0 | [spec-notes/001-ipmi2-0](spec-notes/001-ipmi2-0/) | BMC/传感器/SEL/SDR/FRU、IPMB/KCS/SMIC/BT/SSIF、LAN/RMCP+/RAKP、SOL/PEF、命令与子功能大全、ACPI/PCI 定位 |
| LPC | [spec-notes/010-lpc](spec-notes/010-lpc/) | LPC 协议与周期、LDRQ#、CLKRUN#/LPCPD#、复位、电气、I/O 解码表、FIFO 带宽估算 |
| NCSI | [spec-notes/020-ncsi](spec-notes/020-ncsi/) | 拓扑/状态机、多包仲裁与 di-bit 编码、28 条命令与包格式、校验和/错误码、电气与 RMII 差异 |
| BCM2835 | [spec-notes/036-bcm2835-arm-peripherals](spec-notes/036-bcm2835-arm-peripherals/) | GPIO/时钟、DMA、EMMC、PWM、SPI/BSC、系统定时器、PL011 UART、ARM Timer/USB |
| PCIe4 Electrical | [spec-notes/037-pcie4-0-electrical-previews](spec-notes/037-pcie4-0-electrical-previews/) | 16 GT/s 信道损耗、Tx preset、抖动/眼图、行为模型（0.5 草案胶片） |
| SMBus | [spec-notes/039-smbus2-0](spec-notes/039-smbus2-0/) | 物理层 AC/DC、数据链路仲裁/时钟拉伸、11 种协议、PEC/ARP、SMBus 与 I2C 差异、地址表 |

## 4. 关键收获（本轮已实证）

1. **只有逐章读才能发现的问题**：多个规范表存在原文/抽取矛盾（IPMI 表号、BCM DMA 通道 15、
   NCSI 表 17 命令描述与正文相反、SMBus 附录地址冲突等），笔记全部标注为"未确认/噪声"，不静默抹平。
2. **仓库映射需要核实**：`src/intel-x86`、`src/pcie` **不是**本仓库的包目录；x86 资料在
   `ai/intel-x86/`、`ai/kb/28-intel-x86.md`，PCIe 实现在 `src/hardware/pcie.*`。KB37 的映射表已按此修正。
3. **可复用落点**：`src/hardware`（register_hw/io/bus/i2c/gpio/network/pcie/block_dev/clock_tree）、
   `src/bit`、`src/math/crc`（SMBus PEC）、`src/uuid`（ARP UDID）、`src/os`、`src/main`；
   NCSI/PMBus/LPC 等能力目前仓库未实现，属可扩展方向。

## 5. 验收命令

```powershell
python ai/tools/spec_deepread.py --notes     # 页覆盖 + 笔记存在性/厚度校验
python ai/tools/spec_deepread.py --list      # 查看已抽取/待抽取的 spec
```

当前结果（见 §2）：已完成的 7 本整本 + UEFI 已写章节均通过覆盖/结构校验；总计 208 篇笔记（约 3.2 MB 文本）。

## 6. 后续轮次

1. **Round 3**：ARM GIC v2（214 页/14 章）→ `spec-notes/016-arm-gic/`；
2. **Round 5**：UEFI 2.6 剩余 part 3（P1701–P2706 / 51 章）→ `spec-notes/003-uefi2-6/`；
3. **Round 6–8**：按同标准扩展 E:\spec 既有规格书（ACPI 6.5、UEFI 2.9、PCIe Base 4.0/5.0、eSPI、
   SMBIOS 3.6、SMBus 3.1、HD Audio、AST2600/AST2500、NCT6796 等，优先与 iwant 相关的 8–10 本）。

## 7. 使用方式

```powershell
# 按关键词查全部精读笔记
rg -n "NC-SI|ARP|PEC|寄存器" ai/kb/spec-notes
# 读某一章
Get-Content ai/kb/spec-notes/020-ncsi/ch010-p0049-0088.md
```

笔记中的 `P42` 指 PDF 页号（1-based，与 `E:\spec\learn.json` 的章节页码一致）；打印页码可能另有偏移。
引用时写"spec + 章 + PDF 页"，关键设计再回原文核对。

## 8. 限制

- 图、位图表格、扫描页无法用 pypdf 抽取，只能保留标题/碎片并标注"未确认"；
- 笔记由阅读代理生成后仅做覆盖与厚度校验，未做人工逐条复核；
- "全部精读"包含目标页 → 当前 7/8 本整本 + UEFI 85/136 章；本地既有 32 本按 §6 排期继续；
- 不允许用摘要替代规范原文做合规/安全结论。
