# 37 SPEC 知识库：red-arrows.cn/spec.php 抓取与学习笔记

> 来源页：<http://www.red-arrows.cn/spec.php>（46 个 spec 条目，编号 [0]–[45]）
> 抓取目录：`E:\spec`（**二进制不入 git**）；仓库内工具：`ai/tools/spec_fetch.py`、`ai/tools/spec_learn.py`；
> 机器目录：`E:\spec\catalog.json`、`E:\spec\learn.json`；抽取件：`E:\spec\_learn\NN-*.txt`。
> 配套技能：`ai/skills/iwant-spec-library/SKILL.md`。

## 0. 一句话结论

按"已学过的跳过、硬件/固件规格深抓"的原则：

- **已下载 11 个文件**（8 本 PDF + 3 个门户首页，约 36.6 MB）；
- **33 个条目跳过学习**（语言/工具链/已知标准/多页在线手册），只记录 URL；
- **2 个死链**（huawei NB-IoT 404、freescale 域名解析失败）；
- 对 8 本 PDF 做了**结构化学习**：页数/元数据/目录（最多 202 个标题）/首页正文已抽取到 `_learn/`，
  本文件给出"是什么 / 结构要点 / 与 iwant 的关系"三行摘要；**未逐页深读**（见 §7 限制）。

## 1. 抓取结果

| 类别 | 数量 | 内容 |
| --- | ---: | --- |
| 下载成功 | 11 | 8 PDF + USB/SMBIOS/I2C 三个门户首页 |
| 跳过学习 | 33 | C++/Python/make/bitbake/yocto/nginx/opencv/Linux 文档等已知资料；ACPI/USB/PCIe/SMBIOS/AHCI/SATA/EHCI/HDMI/HDA/PECI/TPM/SPD/DDR4/SMASH/eSPI 等外部门户（URL 已入 catalog） |
| 失败 | 2 | [35] huawei_nb_iot（跳转后 404）；[38] freescale user_guide（`cache.freescale.com` DNS 失效） |
| 已学习 PDF | 8 | IPMI、UEFI、LPC、ARM GIC、NCSI、BCM2835、PCIe4 Electrical、SMBus |

下载文件清单（`E:\spec\files\`）：

| # | 文件 | 类型 | 页数 | 大小 |
| ---: | --- | --- | ---: | ---: |
| 01 | `01-ipmi2-0.pdf` | PDF | 644 | 12.7 MB |
| 03 | `03-uefi2-6.pdf` | PDF | 2706 | 13.8 MB |
| 04 | `04-usb-spec.html` | 门户 | - | 144 KB |
| 06 | `06-smbios.html` | 门户 | - | 110 KB |
| 09 | `09-i2c-bus.html` | 门户 | - | 37 KB |
| 10 | `10-lpc.pdf` | PDF | 54 | 0.4 MB |
| 16 | `16-arm-gic.pdf` | PDF | 214 | 1.2 MB |
| 20 | `20-ncsi.pdf` | PDF | 122 | 0.9 MB |
| 36 | `36-bcm2835-arm-peripherals.pdf` | PDF | 205 | 1.5 MB |
| 37 | `37-pcie4-0-electrical-previews.pdf` | PDF | 46 | 5.2 MB |
| 39 | `39-smbus2-0.pdf` | PDF | 59 | 0.6 MB |

## 2. 学习笔记（8 本 PDF）

> 证据：`E:\spec\learn.json` / `_learn/*.txt`（目录+首页抽取）；下面"结构"来自抽取的章节标题，"关联"来自仓库包职责判断。

### [01] IPMI 2.0 rev1.1（644 页）

- **是什么**：智能平台管理接口规范（Intel/HP/NEC/Dell 联合），服务器带外管理的事实标准；
  BMC、IPMB、传感器/SDR/SEL/FRU、事件与告警、带外会话。
- **结构**：第 1 章总览；2 逻辑设备类型；3 BMC；4 卫星控制器；5 消息接口；6 消息接口总述；
  7 IPMB；8 ICMB；9 KCS；10 SMIC；11 BT；12 SSIF（SMBus）；13 LAN（RMCP+）；14 串口/Modem；
  后续含 SOL、PEF、用户/会话、看门狗等。
- **与 iwant 的关系**：`src/hardware`（register_hw/io/network）、`src/os`、`src/company`（服务器域）；x86 知识文档在 `ai/kb/28-intel-x86.md`；
  做带外管理/传感器模拟时优先查第 5/7/9/12/13 章与 SDR/SEL 格式。

### [03] UEFI 2.6（2706 页）

- **是什么**：统一可扩展固件接口规范（2016-01）；OS 与固件之间的接口、启动管理、运行时服务、协议栈。
- **结构**：1 Introduction；2 Overview；3 Boot Manager；4 EFI System Table；5 GPT 磁盘布局；
  6 Boot Services；7 Runtime Services；8 EFI Loaded Image 协议；9 Device Path 协议；10 Driver Model；
  之后是大量协议章节（约 30+ 章）+ 表/图索引。
- **与 iwant 的关系**：`src/os`、`src/main`、`src/hardware`；x86 文档在 `ai/kb/28-intel-x86.md`；
  涉及启动链/固件接口/设备路径时查第 3、5、6、7、9、10 章。

### [10] LPC 1.1（54 页）

- **是什么**：Intel 低引脚数总线规范（2002 rev1.1），ISA 的低引脚替代；固件、EC、SuperIO、TPM 常用。
- **结构**：LPC 信号/协议、I/O 周期、Memory 周期、DMA 周期、Firmware Memory 周期、即插即用配置。
- **与 iwant 的关系**：`src/hardware`（io/register_hw/bus，板级驱动）；x86 文档在 `ai/kb/28-intel-x86.md`；做 EC/BMC 侧 LPC 访问或端口模拟时参考。

### [16] ARM GIC v2（214 页）

- **是什么**：ARM 通用中断控制器架构 v2.0（ARM IHI 0048B.b）；Cortex-A 中断分发/虚拟化基础。
- **结构**：1 Introduction；2 GIC Partitioning（Distributor/CPU Interface）；3 中断处理与优先级；
  4 编程模型；5 虚拟化支持。
- **与 iwant 的关系**：`src/hardware`、ARM/BCM 相关实验代码；做中断模拟/虚拟化时查第 2–5 章；
  与 `src/engine`/`src/car` 等域包的"事件/中断"抽象可对照。

### [20] NCSI 1.0（DMTF DSP0222，122 页）

- **是什么**：Network Controller Sideband Interface，管理控制器（BMC）与网卡之间的带外接口。
- **结构**：1 Scope；2 引用；3 术语；4 缩写；5 总览（拓扑/传输栈/RMII）；6 运行行为（状态机/流量）；
  7 多网卡包仲裁；8 报文定义；9 定时；10 电气。
- **与 iwant 的关系**：`ai/net-class`（socket/URI 栈的带外扩展方向）、`src/hardware`；
  做 NCSI 报文/仲裁解析时查第 5–9 章；本项目网络包未实现 NCSI，可作为扩展知识。

### [36] BCM2835 ARM Peripherals（205 页）

- **是什么**：树莓派一代 SoC（BCM2835）外设手册（2012）。
- **结构**：GPIO、UART、I2C、SPI、DMA、定时器、中断、Mailbox、PWM 等；外设基址 0x3F000000 一带。
- **与 iwant 的关系**：嵌入式/GPIO 类实验（`src/hardware`、`src/car` 等域包的传感器/执行器抽象）；
  做 GPIO/I2C/SPI 时序模拟时的寄存器参考。

### [37] PCIe 4.0 Electrical Previews（46 页，PCI-SIG 2015）

- **是什么**：PCIe 4.0（16 GT/s）电气层预览材料，非完整规范。
- **结构**：16 GT/s 通道损耗、均衡、抖动/眼图、封装与信道影响（幻灯片）。
- **与 iwant 的关系**：`src/hardware/pcie.*`、`src/os`；x86 文档在 `ai/kb/28-intel-x86.md`；做高速串行链路/电气参数建模时参考；
  注意它只是 preview，不能当完整 PCIe 4.0 电气规范使用。

### [39] SMBus 2.0（59 页，2000）

- **是什么**：系统管理总线 2.0（SBS Implementers Forum），I2C 之上的系统管理子集/扩展。
- **结构**：总览/术语；Layer 1 电气（低功耗/高功耗 DC、AC）；Layer 2 数据链路（位传输、
  START/STOP、仲裁、时钟同步、传输格式）；Layer 3 网络层（协议：Quick/WD、Send/Receive Byte、
  Write/Read Byte/Word/Block、PEC）；ARP、超时。
- **与 iwant 的关系**：`src/hardware`（i2c/register_hw）、`src/sensor`（电压/温度监控）；
  做 SMBus/PMBus 访问或 PEC/ARP 实现时查第 1–3 层与协议章。

## 3. 跳过学习清单（33 项）

原则：通用知识已在模型内 + 多为多页在线手册/门户，值不值得下载再学；`catalog.json` 保留 URL 以便按需回抓。

| 组 | 条目 |
| --- | --- |
| 语言/工具链 | C++（isocpp）、Python（docs.python.org）、GNU make、bitbake、yocto、swift3、opencv、nginx-docs、linux doc、linux driver |
| 总线/外设门户 | USB Spec、PCIe（pcisig）、AHCI、SATA、EHCI、HDMI、AudioCodec、IntelPECI、TPM、bluetooth、IEEE、nvlink、RS-232、serial-uart、eSPI-Intel |
| 管理/固件门户 | ACPI（acpi.info）、ACPI 6.4 HTML（uefi.org）、SMBIOS（dmtf）、SMASH-DMTF、eSPI |
| 内存/其他 | spd DDR4、DDR4-CN、DDR4-detail（CSDN 博客） |

> 注：ACPI/USB/PCIe/SMBIOS 等虽跳过，不代表不重要——它们是本机最常见的外设/固件接口；
> 需要深读时用 `catalog.json` 的 URL 定向抓取，或从本机 Windows SDK/开源实现取证。

## 4. 与 iwant 仓库的映射

| spec | 主要相关包/目录 | 典型任务 |
| --- | --- | --- |
| IPMI 2.0 | `src/hardware`、`src/os`、`src/company`（x86 文档 `ai/kb/28`） | BMC/传感器/SEL/FRU 建模、带外命令 |
| UEFI 2.6 | `src/os`、`src/main`、`src/hardware` | 启动链、EFI 协议、设备路径 |
| LPC 1.1 | `src/hardware`（io/register_hw） | EC/SuperIO/TPM、端口周期 |
| ARM GIC v2 | `src/hardware`、ARM/BCM 实验 | 中断控制器、虚拟化 |
| NCSI | `ai/net-class`、`src/hardware` | 带外网卡报文/仲裁 |
| BCM2835 | `src/hardware`、`src/car` 等 | GPIO/I2C/SPI/DMA 时序 |
| PCIe4 Electrical | `src/hardware/pcie.*`、`src/os` | 高速链路电气/眼图 |
| SMBus 2.0 | `src/hardware`、`src/intel-x86` | SPD/PMBus、PEC、ARP |

## 5. 知识栈使用法

1. **先定位**：按 §4 映射找到 spec 与章节；再看 `E:\spec\learn.json` 的 `outline` 精确到节；
2. **检索文本**：`_learn/NN-*.txt` 有目录+首页；需要正文时用 pypdf 定向抽页：
   `python -c "from pypdf import PdfReader; r=PdfReader(r'E:\spec\files\03-uefi2-6.pdf'); print(r.pages[N].extract_text()[:2000])"`
3. **交叉验证**：规范条文 ↔ 本机行为（Windows API/驱动源码） ↔ iwant 包实现；不要只信 PDF 摘要；
4. **缺口标注**：每次引用写"spec 第 X 章 / 页 N"；未读部分写"未深读"，不推断。

## 6. 重新抓取/重新学习

```powershell
python ai/tools/spec_fetch.py            # 缺失文件补齐；已存在文件保留
python ai/tools/spec_fetch.py --force    # 重算（当前实现保留已有文件，按需手动删）
python ai/tools/spec_learn.py            # 抽取 PDF 目录/首页到 E:\spec\learn.json
python -m pip install pypdf cryptography --target E:\github\iwant_tmp\pydeps
```

`spec_fetch.py` 的 `FETCH_INDICES` / `SKIP_LEARNED` 决定抓取与跳过；`catalog.json` 是唯一事实源。


## 5b. E:\spec 既有本地规格书（另一批资产）

`E:\spec` 根目录原本就有一批规格书（非本页抓取）。本次用 pypdf 扫描生成 `E:\spec\inventory.json`：
**32 本 PDF，合计 14,375 页**。它们与 §2 的 8 本互为补充，知识栈应按主题合并使用：

| 主题 | 本地文件（`E:\spec\`） | 页数 | 说明 |
| --- | --- | ---: | --- |
| ACPI | `ACPI_Spec_6_5_Aug29.pdf`、`ACPI_Spec_6_3_A_Oct_6_2020.pdf` | 1126 / 1062 | 比跳过项更完整，优先用 6.5 |
| UEFI | `UEFI_Spec_2_9_2021_03_18.pdf`（+ §2 的 2.6） | 2540 | 2.9 更新，做固件接口首选 |
| PCIe | `PCI_Express_Base_4.0r1.0_September-27-2017-c.pdf`、`PCI_Express_Base_5.0r0.9-2018-10-18.pdf`、`PCI Express Base Specification Revision 3.0.pdf` | 1293 / 1745 / 860 | 基础规范；§2 的 37 只是 electrical previews |
| eSPI | `espi_base_specification R1-5.pdf` | 151 | 跳过项 eSPI 的完整本地替代 |
| SMBIOS | `SMBIOS-DSP0134_3.6.0.pdf` | 169 | DMTF DSP0134 3.6 |
| SMBus | `SMBus_3_1_20180319.pdf`（+ §2 的 2.0） | 85 | 优先 3.1 |
| HD Audio | `high-definition-audio-specification.pdf` | 225 | 跳过项 AudioCodec 的完整本地替代 |
| BMC/服务器 SoC | `AST2600v11.pdf`、`ast2500v16.pdf`、`ast2500dg14.pdf` | 1574 / 833 / 175 | ASPEED BMC datasheet/编程指南 |
| SuperIO/EC | `NCT6796D_Datasheet_V0_6.pdf`、`NCT3933U-TR-Nuvoton.pdf`、`W77E532_E532Aj.pdf` | 520 / 25 / 86 | 传感器/EC/串口芯片 |
| 其他 | `PCI Hot-Plug 1.1`、`SigningUefiImages v1.31`、`Intel Server BIOS setup guide`、`NCSI-DSP0222`、`IPMI 2.0`（两版）、`eSPI`、`nasm.pdf`、`gcc-内联汇编` 等 | — | 参考/工具书 |

使用建议：**本页抓取的 8 本只做目录级学习；E:\spec 根目录的完整 PDF 才是深读来源**。
两者用 `E:\spec\catalog.json`（本页 46 项）与 `E:\spec\inventory.json`（既有本地 32 本）区分。

## 7. 限制（如实）

- 8 本 PDF 只做了**目录级 + 首页 + 领域常识**的学习，没有逐章精读（UEFI 2706 页、IPMI 644 页尤甚）；
- 门户类（USB/SMBIOS/I2C）只保存了首页 HTML，未镜像多页规范；
- 33 个跳过项依赖通用知识，未做本地全文检索；
- 2 个死链未取得文件：[35] huawei NB-IoT（404）、[38] freescale user guide（DNS 失效）；
- PCIe4 材料是 electrical previews，不是完整规范；
- 本 KB 是"索引 + 学习入口"，不是规范替代品；关键设计必须回原文核对。

## 8. 仓库路径核实（2026-12-10）

`src/intel-x86` 与 `src/pcie` **不是**本仓库的包目录：x86 资料在 `ai/intel-x86/` 与 `ai/kb/28-intel-x86.md`；
PCIe 类实现在 `src/hardware/pcie.h`/`pcie.cpp`。§2/§4 的映射已按此修正；精读笔记在 `ai/kb/spec-notes/`（索引 `ai/kb/38-spec-deep-reading.md`）。
