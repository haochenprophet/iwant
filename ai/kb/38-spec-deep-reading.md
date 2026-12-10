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
| 3 | UEFI 2.6 | 2706 | 136 | 136 | P1–P2706 全 | ✅ 完成 |
| 16 | ARM GIC v2 | 214 | 14 | 14 | P1–P214 全 | ✅ 完成 |
| 102 | ACPI 6.5（本地） | 1126 | 48 | 48 | P1–P1126 全 | ✅ 完成 |
| 100 | eSPI Base R1.5（本地） | 151 | 11 | 11 | P1–P151 全 | ✅ 完成 |
| 126 | SMBIOS 3.6（本地） | 169 | 9 | 9 | P1–P169 全 | ✅ 完成 |
| 127 | SMBus 3.1（本地） | 85 | 5 | 5 | P1–P85 全 | ✅ 完成 |
| 110 | Intel HD Audio（本地） | 225 | 12 | 12 | P1–P225 全 | ✅ 完成 |
| 121 | PCIe Base 4.0（本地） | 1293 | 65 | 65 | P1–P1293 全 | ✅ 完成 |
| — | E:\spec 既有 32 本（ACPI/UEFI2.9/PCIe Base/eSPI/AST…） | 14,375 | — | 150 | 6/32 本完成 | 🚧 部分完成 |

**已完成：网页 8 本（4,050 页 / 259 篇）+ 本地 6 本（ACPI 6.5、eSPI、SMBIOS 3.6、SMBus 3.1、HD Audio、PCIe Base 4.0，3,049 页 / 150 篇）= 7,099 页 / 409 篇精读笔记**（Round 1–8）。本地 32 本中 26 本未覆盖，见 §9。

## 3. 本轮精读笔记入口

| SPEC | 笔记目录 | 关键内容（摘） |
| --- | --- | --- |
| ACPI 6.5（本地） | [spec-notes/102-acpi-spec-6-5-aug29-pdf](spec-notes/102-acpi-spec-6-5-aug29-pdf/) | 21 章 + 附录 A–C：ACPI 概念/硬件/软件编程模型、表与命名空间、设备配置、电源/性能/热管理、EC/SMBus/PCC/APEI、ASL/AML、数据表（DSDT/SSDT/FADT/MADT 等） |
| eSPI R1.5（本地） | [spec-notes/100-327432-espi-base-specification-r1-5-pdf](spec-notes/100-327432-espi-base-specification-r1-5-pdf/) | 架构/通道、事务层（POST/GET、Flash）、缓冲与排序、链路层、目标寄存器、运行规格 |
| SMBIOS 3.6（本地） | [spec-notes/126-smbios-dsp0134-3-6-0-pdf](spec-notes/126-smbios-dsp0134-3-6-0-pdf/) | Type 0–46 + 126/127 结构表、入口点/遍历、一致性准则、版本历史 |
| SMBus 3.1（本地） | [spec-notes/127-smbus-3-1-20180319-pdf](spec-notes/127-smbus-3-1-20180319-pdf/) | 物理/DC/AC、数据链路、协议、ARP、DSA、SMBus vs I2C、保留地址 |
| HD Audio（本地） | [spec-notes/110-high-definition-audio-specification-pdf](spec-notes/110-high-definition-audio-specification-pdf/) | 控制器/编解码器、verb 协议、widget/连接、电源、电气、引脚/jack 检测 |
| PCIe Base 4.0（本地） | [spec-notes/121-pci-express-base-4-0r1-0-september-27-20](spec-notes/121-pci-express-base-4-0r1-0-september-27-20/) | 三层协议、TLP/DLLP/物理层、LTSSM、流控/VC、电源管理/ASPM/L1、中断 MSI/MSI-X、错误/AER/DPC、配置空间/扩展能力、SR-IOV/ATS/PASID、电气与附录 |
| UEFI 2.6 | [spec-notes/003-uefi2-6](spec-notes/003-uefi2-6/) | 全部 36 章 + 附录 A–R：启动管理、System Table、GPT、Boot/Runtime Services、协议/句柄/驱动模型、Device Path、存储（Block/Disk/ATA/NVMe/SD/RAM Disk）、PCI/SCSI/iSCSI、USB、Debug/压缩、ACPI/Unicode/EBC、FMP、PXE/HTTP/DNS/UDP/TFTP/Secure Boot/HII/安全技术/指针设备/错误记录等 |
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

当前结果（见 §2）：网页 8 本 + 本地 6 本全部 `COVERAGE ... OK`；总计 409 篇笔记（约 8.0 MB 文本）。

## 6. 后续轮次

**8 轮目标内已完成**：网页 8/8 本 + 本地 6/32 本；本地其余 26 本未覆盖（清单见 §9）。

后续（如需继续）：UEFI 2.9、PCIe Base 5.0/3.0、AST2600、AST2500、NCT6796、ACPI 6.3 等按同样流程追加轮次。

> 本地 32 本共 14,375 页，按每轮约 1,000 页的精读能力，3 轮无法覆盖全部；优先完成与 iwant 直接相关的 8–10 本，其余如实列入未覆盖清单。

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
- "全部精读"包含目标页 → 网页 8/8 本 + 本地 5/32 本（ACPI/eSPI/SMBIOS/SMBus3.1/HD Audio）已完成；本地其余 27 本按 §6 排期继续（8 轮内无法全部覆盖，将如实报告）；
- 不允许用摘要替代规范原文做合规/安全结论。

## 9. 本地 32 本覆盖清单（Round 8 收口）

| 状态 | 文件 | 页数 |
| --- | --- | ---: |
| ✅ 已精读 | `ACPI_Spec_6_5_Aug29.pdf` | 1126 |
| ✅ 已精读 | `high-definition-audio-specification.pdf` | 225 |
| ✅ 已精读 | `PCI_Express_Base_4.0r1.0_September-27-2017-c.pdf` | 1293 |
| ✅ 已精读 | `SMBIOS-DSP0134_3.6.0.pdf` | 169 |
| ✅ 已精读 | `SMBus_3_1_20180319.pdf` | 85 |
| ⬜ 未覆盖 | `327432 espi_base_specification R1-5.pdf` | 151 |
| ⬜ 未覆盖 | `ACPI_Spec_6_3_A_Oct_6_2020.pdf` | 1062 |
| ⬜ 未覆盖 | `Aries_Application_Note-PCB_Layout_Guidance.pdf` | 13 |
| ⬜ 未覆盖 | `ast2500dg14.pdf` | 175 |
| ⬜ 未覆盖 | `ast2500v16.pdf` | 833 |
| ⬜ 未覆盖 | `AST2600v11.pdf` | 1574 |
| ⬜ 未覆盖 | `fpgas-for-dummies-ebook.pdf` | 53 |
| ⬜ 未覆盖 | `gcc-内联汇编.pdf` | 9 |
| ⬜ 未覆盖 | `gcc-内联汇编2.pdf` | 4 |
| ⬜ 未覆盖 | `intelserversystembiossetuputilityguide10_final.pdf` | 119 |
| ⬜ 未覆盖 | `ipmi-intelligent-platform-mgt-interface-spec-2nd-gen-v2-0-spec-update.pdf` | 650 |
| ⬜ 未覆盖 | `ipmi-second-gen-interface-spec-v2-rev1-1.pdf` | 644 |
| ⬜ 未覆盖 | `nasm.pdf` | 105 |
| ⬜ 未覆盖 | `NCSI-DSP0222_1.0.0.pdf` | 122 |
| ⬜ 未覆盖 | `NCT3933U-TR-Nuvoton.pdf` | 25 |
| ⬜ 未覆盖 | `NCT6796D_Datasheet_V0_6.pdf` | 520 |
| ⬜ 未覆盖 | `PCI Express Base Specification Revision 3.0.pdf` | 860 |
| ⬜ 未覆盖 | `pci-e.pdf` | 41 |
| ⬜ 未覆盖 | `PCI_Express_4_0_Electrical_Previews.pdf` | 39 |
| ⬜ 未覆盖 | `PCI_Express_Base_5.0r0.9-2018-10-18.pdf` | 1745 |
| ⬜ 未覆盖 | `pcie4layoutguide.pdf` | 9 |
| ⬜ 未覆盖 | `pcihp1_1.pdf` | 40 |
| ⬜ 未覆盖 | `SigningUefiImages -v1dot31.pdf` | 49 |
| ⬜ 未覆盖 | `Synology_HD6500_Data_Sheet_chs.pdf` | 8 |
| ⬜ 未覆盖 | `UEFI-BIOS.pdf` | 1 |
| ⬜ 未覆盖 | `UEFI_Spec_2_9_2021_03_18.pdf` | 2540 |
| ⬜ 未覆盖 | `W77E532_E532Aj.pdf` | 86 |

统计：已精读 **6/32 本**（2898 页），未覆盖 **27 本**（约 11477 页）；网页抓取的 8 本全部完成。
