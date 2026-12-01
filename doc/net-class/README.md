# net-class：URI / socket / HTTP(S) / FTP / SMTP 类库

> 研究对象：`src/uri`、`src/socket`、`src/http`、`src/ftp`、`src/smtp`。
> 目标：在 iwant 的五层建包规范内，把 RFC 3986、Windows/Linux socket、HTTP/1.1、
> FTP（RFC 959/1738/4217）、SMTP（RFC 5321/5322）落成**可编译、可命令行、可端到端测试**
> 的 C++11 类库，而不是只写宏和声明。
>
> 当前实测：5 个包 / 52 个源文件 / 7,849 行；Windows（Zig clang + MinGW 头 + SChannel）
> 编译 0 warning；36 项本地端到端 smoke 全部通过；Linux-musl 19 个目标文件 + OpenSSL
> 语法检查通过（运行时未在 Linux 实机验证，见 §7）。

## 0. 一句话结论

这套库把"网络协议"拆成四层：**URI 是纯语法层**（不碰 socket），**socket 是字节流层**
（TCP + 可选 TLS），**HTTP/FTP/SMTP 是协议层**（各自一个命令对象 + worker client），
**每个包的动作表只做 CLI 薄壳**。协议状态机全部在 worker 里，命令对象不解析报文、
不直接调用 `send/recv`；这样协议逻辑可以独立测试，CLI 只负责参数与输出。

## 1. 文档地图

| 文件 | 内容 | 适合谁 |
| --- | --- | --- |
| [`01-uri-rfc3986.md`](01-uri-rfc3986.md) | RFC 3986 完整知识库：ABNF、字符类、parse/normalize/resolve、百分号编码、安全、测试向量、`src/uri` 逐函数映射 | 要改 URI / 做 URL 安全评审 |
| [`02-socket-platform.md`](02-socket-platform.md) | Windows Winsock 与 Linux socket 的 API 对照、生命周期、超时、DNS、TLS（SChannel/OpenSSL）、错误模型 | 要改 socket/TLS / 排网络故障 |
| [`03-http.md`](03-http.md) | HTTP/1.1 消息模型、parser、chunked、redirect、client/server、CLI、限制与安全 | 要改 HTTP / 写抓取/服务 |
| [`04-ftp.md`](04-ftp.md) | RFC 959/1738/4217、控制/数据双连接、PASV/EPSV、RETR/STOR/LIST、TLS、安全 | 要改 FTP / 做文件传输 |
| [`05-smtp.md`](05-smtp.md) | RFC 5321/5322/2047/1870、EHLO、AUTH、STARTTLS、DATA 点填充、消息构造 | 要改 SMTP / 发信 |
| [`06-verification.md`](06-verification.md) | 构建/冒烟/Linux 编译门禁、36 个断言清单、实测记录、复现命令 | 要复跑或接手 |
| [`data/net-class.csv`](data/net-class.csv) | 机器可读清单：包/文件/类/动作/测试 | 工具化 |

## 2. 五层落点

| 层 | uri | socket | http | ftp | smtp |
| --- | --- | --- | --- | --- | --- |
| package | `src/uri` | `src/socket` | `src/http` | `src/ftp` | `src/smtp` |
| namespace | `n_uri` | `n_socket` | `n_http` | `n_ftp` | `n_smtp` |
| command | `Curi` | `Csocket` | `Chttp` | `Cftp` | `Csmtp` |
| worker | `CuriCodec`, `CuriQuery`, `Curl` | `CnetStream`, `CtlsStream`, `CnetUtil` | `ChttpMessage`, `ChttpParser`, `ChttpClient`, `ChttpServer` | `CftpReply`, `CftpClient` | `CsmtpMessage`, `CsmtpClient` |
| action | `parse build resolve normalize encode decode query valid help` | 低层 API（无命令动作） | `get head post put delete request serve parse help` | `list get put delete mkdir rmdir pwd cd quote help` | `send verify help` |

动作值全部是 `BITn`，表在 `.i` 且带全零锚点；命令对象只有 `deal_cmd` 一处派发。

## 3. 关键数字（实测口径）

| 指标 | 数值 | 证据 |
| --- | --- | --- |
| 包 / 源文件 | 5 / 52 | `src/{uri,socket,http,ftp,smtp}/*` |
| 物理行 | 7,849 | `Get-ChildItem ... | Get-Content | Measure-Object -Line` |
| URI 动作 | 9 | `src/uri/uri_action.i` |
| HTTP 动作 | 8 | `src/http/http_action.i` |
| FTP 动作 | 10 | `src/ftp/ftp_action.i` |
| SMTP 动作 | 3 | `src/smtp/smtp_action.i` |
| 本地 smoke | 36 项全通过 | `ai/net-class/validation/smoke.py`，见 `06-verification.md` |
| Linux 编译 | 19 个 .o + OpenSSL 语法检查通过 | `ai/net-class/validation/linux.ps1` |
| 真实 Object 头 | 19 文件 / 0 warning | `ai/net-class/validation/real-object.ps1` |

## 4. 构建与验证（当前环境）

```powershell
# Windows：Zig clang + MinGW 头 + SChannel；不是 MSVC 构建
powershell -File ai/net-class/validation/build.ps1

# 36 项端到端：HTTP / HTTPS / FTP / SMTP / URI 向量
python ai/net-class/validation/smoke.py

# Linux-musl：19 个源文件 + OpenSSL 后端语法检查（不链接、不运行）
powershell -File ai/net-class/validation/linux.ps1

# 用真实 src/object/object.h 编译（不用 stub；校验 override/虚函数/头文件兼容）
powershell -File ai/net-class/validation/real-object.ps1

# 动作表静态检查
python ai/net-class/validation/actions_check.py
```

产物是 `ai/net-class/validation/net_class_test.exe`，组合入口：

```text
net_class_test uri   parse|build|resolve|normalize|encode|decode|query|valid|help ...
net_class_test http  get|head|post|put|delete|request|serve|parse|help ...
net_class_test ftp   list|get|put|delete|mkdir|rmdir|pwd|cd|quote|help ...
net_class_test smtp  send|verify|help ...
```

## 5. 设计决策（为什么这样拆）

1. **URI 不依赖 socket**：`Curi` 只做 RFC 3986；HTTP/FTP/SMTP 用它解析 URL，URI 包可以单独
   作为纯语法库使用（`src/uri/uri.cpp:96`）。
2. **一个字节流类统一协议层**：`CnetStream` 负责 TCP、超时、按行/按量读取、TLS 升级；
   HTTP/FTP/SMTP 不直接碰 `socket(2)`（`src/socket/socket_stream.cpp:118`）。
3. **TLS 后端可替换**：Windows 走 SChannel（无第三方依赖），Linux 走 OpenSSL；未编译 TLS
   时明确报 "TLS backend is not compiled in"，绝不明文降级（`src/socket/socket_tls.cpp:664`）。
4. **协议 worker 不做 CLI 输出**：`ChttpClient` / `CftpClient` / `CsmtpClient` 返回 0/-1 与
   out 参数；命令对象决定打印/写文件/退出码。
5. **所有输入先过语法门**：header 名/值、URL 组件、FTP 命令、SMTP 地址都拒绝 CR/LF；
   防止 header/command injection（`src/http/http_message.cpp:85`、`src/ftp/ftp_client.cpp:13`）。
6. **限制是常量不是"无限"**：header 64 KiB、body 64 MiB、line 8 KiB、redirect 10；超限报错。

## 6. 与仓库既有资产的关系

- 五层规范来自 [`ai/skills/iwant-package/SKILL.md`](../../ai/skills/iwant-package/SKILL.md) 与
  [`doc/file/file-class/01-five-layer-framework.md`](../file/file-class/01-five-layer-framework.md)；
  本目录是它在网络域的落地，不是另起框架。
- 知识库入口：[`ai/kb/32-uri-rfc3986.md`](../../ai/kb/32-uri-rfc3986.md)、
  [`ai/kb/33-socket-net-stack.md`](../../ai/kb/33-socket-net-stack.md)。
- 可加载技能：[`ai/skills/iwant-uri/SKILL.md`](../../ai/skills/iwant-uri/SKILL.md)、
  [`ai/skills/iwant-net-stack/SKILL.md`](../../ai/skills/iwant-net-stack/SKILL.md)。

## 7. 范围与未验证项（必须先读）

**已实测**：Windows x64 / Zig clang / MinGW 头；SChannel 对真实 `https://example.com` 的
证书链验证与对自签名证书的拒绝；本地 HTTP/HTTPS/FTP/SMTP（含 STARTTLS、SMTPS、FTP AUTH TLS）
端到端；URI RFC 3986 §5.4 全部 normal/abnormal 向量；Linux-musl 编译。

**需实测确认 / 未实现**：
- Linux OpenSSL **只在 stub 头下做过语法编译**，没有 Linux 实机链接/握手；标"需实测确认"。
- MSVC / Windows SDK 构建未跑（本机无 MSVC；Zig 使用 MinGW 头）。
- 服务端 HTTPS 未实现；`ChttpServer` 只做 HTTP/1.1 明文，定位是测试/静态文件服务器。
- HTTP/2、HTTP/3、WebSocket、代理（CONNECT）、压缩、cookie jar 未实现。
- FTP 数据通道 TLS（`PROT P`）、FTPS 客户端证书、目录递归未实现；`LIST` 只返回文本。
- SMTP 附件/MIME multipart、DKIM、DSN、SMTPUTF8、CHUNKING/BDAT 未实现；AUTH 仅 PLAIN/LOGIN。
- URI 是严格 ASCII 的 RFC 3986；IRI/IDNA（RFC 3987/5890）未实现。
- 路径规范化的 `%2E` 策略是**安全优先**：路径里的 `%2E` 保持编码，避免把数据变成 `..` 段；
  这与"解码所有 unreserved"的纯 RFC 规范化有偏差，已写入 `01` §6。

## 8. 维护规则

- 改 `src/{uri,socket,http,ftp,smtp}` 前先读对应协议文档与 `ai/kb/33-socket-net-stack.md`。
- 每次改动作/参数/退出码，必须同步 `doc/net-class/03/04/05` 与 `06-verification.md`。
- 结论必须带 `src/...:行号`；不能确认的运行期行为写"需实测确认"。
- 不要把测试服务器（`ai/net-class/validation/servers.py`）当成生产服务器。
