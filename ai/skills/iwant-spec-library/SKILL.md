---
name: iwant-spec-library
description: SPEC 知识栈使用技能：red-arrows.cn 规格书已抓取到 E:\spec（8 本已学习 PDF + 门户首页，其余 33 项跳过学习只留 URL），提供"主题→spec→章节→iwant 包"的查找表、PDF 定向检索命令、与仓库硬件事务的映射，以及学习深度/限制说明。做 BMC/UEFI/ACPI/PCIe/中断/总线/嵌入式外设相关任务前加载。
---

# iwant SPEC 知识栈

## 何时用我

- 任务涉及固件/硬件/带外管理/总线/中断/嵌入式外设（BMC、IPMI、UEFI/ACPI、LPC、SMBus、PCIe、GIC、NCSI、GPIO…）；
- 需要引用某个规范的章节/术语来设计或评审代码；
- 要判断某条"硬件知识"是否有本地依据（而不是凭记忆）；
- 需要重新抓取/扩展 SPEC 库。

## 资产坐标

| 资产 | 位置 | 说明 |
| --- | --- | --- |
| 下载目录 | `E:\spec\` | **二进制不入 git** |
| 文件 | `E:\spec\files\NN-*.pdf/.html` | 11 个成功抓取（8 PDF） |
| 机器目录 | `E:\spec\catalog.json` | 46 条目：状态/URL/大小/sha256/页数 |
| 学习结果 | `E:\spec\learn.json`、`E:\spec\_learn\NN-*.txt` | 目录（最多 202 项）+ 首页正文 |
| 既有本地书 | `E:\spec\inventory.json` | 根目录 32 本 PDF / 14,375 页（ACPI/UEFI/PCIe/eSPI/AST/NCT…） |
| 仓库 KB | `ai/kb/37-spec-library.md` | 摘要+映射+限制 |
| 工具 | `ai/tools/spec_fetch.py`、`ai/tools/spec_learn.py` | 抓取 / 抽取 |

## 主题 → SPEC → 章节 → iwant 包

| 主题 | SPEC（`E:\spec\files\`） | 先看章节 | 相关包/目录 |
| --- | --- | --- | --- |
| 服务器带外管理/传感器/SEL/FRU | `01-ipmi2-0.pdf`（644 页） | 1.7 总览、5 消息、7 IPMB、9 KCS、12 SSIF、13 LAN | `src/hardware`、`src/os`、`src/company`（x86 文档 `ai/kb/28`） |
| 固件/OS 接口/启动 | `03-uefi2-6.pdf`（2706 页） | 3 Boot Manager、4 System Table、6/7 Services、9 Device Path、10 Driver Model | `src/os`、`src/main`、`src/hardware` |
| 低引脚总线/EC/SuperIO/TPM | `10-lpc.pdf`（54 页） | I/O 周期、Firmware Memory 周期 | `src/hardware`（io/register_hw/i2c/gpio） |
| ARM 中断控制器 | `16-arm-gic.pdf`（214 页） | 2 Partitioning、3 优先级、4 编程模型、5 虚拟化 | `src/hardware`、ARM 实验 |
| 带外网卡（BMC↔NIC） | `20-ncsi.pdf`（122 页） | 5 总览、6 状态机、7 仲裁、8 报文、9 定时 | `ai/net-class`、`src/hardware` |
| 树莓派 BCM2835 外设 | `36-bcm2835-arm-peripherals.pdf`（205 页） | GPIO/UART/I2C/SPI/DMA/IRQ | `src/hardware`、`src/car` |
| PCIe 4.0 电气 | `37-pcie4-0-electrical-previews.pdf`（46 页） | 16 GT/s、均衡、抖动/眼图 | `src/hardware/pcie.*`、`src/os` |
| SMBus/PMBus/SPD | `39-smbus2-0.pdf`（59 页） | Layer 1/2/3、PEC、ARP | `src/hardware`（io/register_hw/i2c/gpio） |
| USB / SMBIOS / I2C（门户） | `04-usb-spec.html`、`06-smbios.html`、`09-i2c-bus.html` | 首页导航 | `src/hardware`（io/register_hw/i2c/gpio） |
| ACPI 完整规范（本地更好） | `E:\spec\ACPI_Spec_6_5_Aug29.pdf`（1126 页） | 全文章节 | `src/os`、`src/intel-x86` |
| UEFI 2.9（更新版） | `E:\spec\UEFI_Spec_2_9_2021_03_18.pdf`（2540 页） | Boot/Runtime/Protocols | `src/os`、`src/main` |
| PCIe Base 4.0/5.0 | `E:\spec\PCI_Express_Base_4.0r1.0_*.pdf` / `PCI_Express_Base_5.0r0.9-*.pdf` | 全文 | `src/hardware/pcie.*`、`src/os` |
| eSPI 完整规范 | `E:\spec\espi_base_specification R1-5.pdf`（151 页） | 全文 | `src/hardware` |
| SMBIOS 3.6 / SMBus 3.1 / HD Audio | `SMBIOS-DSP0134_3.6.0.pdf` / `SMBus_3_1_20180319.pdf` / `high-definition-audio-specification.pdf` | 全文 | `src/hardware` |
| ASPEED BMC / SuperIO | `AST2600v11.pdf`、`ast2500v16.pdf`、`NCT6796D_Datasheet_V0_6.pdf` | datasheet 章节 | `src/hardware`（i2c/register_hw） |

**跳过学习但保留 URL**：ACPI、PCIe（pcisig）、AHCI/SATA/EHCI/HDMI/HDA/PECI/TPM、SPD/DDR4、SMASH、eSPI、
C++/Python/GNU make/bitbake/yocto/nginx/opencv/Linux 文档等——见 `catalog.json`；
需要时用 URL 定向抓取，或从本机 SDK/开源实现取证。

## 使用流程

1. **定向**：按上表找 spec 与章节；在 `learn.json` 的 `outline` 里搜关键字精确定位；
2. **检索 PDF 正文**（pypdf）：

```powershell
python -c "from pypdf import PdfReader; r=PdfReader(r'E:\spec\files\03-uefi2-6.pdf'); print(r.pages[100].extract_text()[:2000])"
```

3. **引用**：结论写成 `spec 名 + 章节/页`；与代码/本机行为交叉验证；
4. **缺口**：未读章节明确标注"未深读"，不要用摘要冒充规范全文。

## 抓取/更新

```powershell
python ai/tools/spec_fetch.py          # 补齐缺失；已有文件保留（可跳过已学）
python ai/tools/spec_learn.py          # 重新抽取目录/首页（需要 pypdf+cryptography）
```

`FETCH_INDICES`：只抓硬件/固件 PDF 的索引（1,3,10,16,20,35,36,37,38,39）；
`SKIP_LEARNED`：跳过学习但保留 URL 的索引集合。

## 仓库路径核实

`src/intel-x86`、`src/pcie` **不是**仓库包目录；x86 资料在 `ai/intel-x86/`/`ai/kb/28-intel-x86.md`，
PCIe 实现在 `src/hardware/pcie.*`。精读笔记索引：`ai/kb/38-spec-deep-reading.md`。

## 限制（必须记住）

- 8 本 PDF 只学到"目录 + 首页 + 领域常识"，**不是全文精读**；
- 门户类只存首页，未镜像多页规范；
- 2 个死链（[35] huawei、[38] freescale）；PCIe4 材料是 electrical previews 而非完整规范；
- 关键设计必须回原文（或本机行为）核对，不能只凭本技能摘要。
