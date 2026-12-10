# 03 网络/协议层源码研究（uri / socket / http / ftp / smtp）

> 范围：`src/uri`、`src/socket`、`src/http`、`src/ftp`、`src/smtp`（`src/url`、`src/ssl` 不存在）；
> `src/net`、`src/openssl`、`src/security` 一并核对；验证侧读 `ai/net-class/validation`
> （smoke 36 / actions_check / servers.py / build.ps1 / linux.ps1 / real-object.ps1）与 `batch/`。
> 基线 `git HEAD f9eeae51`（2026-12-10）。未修改 `src/`，只写本文件。
> 计数口径：本表"全行"=物理行 `(Get-Content x).Count`；`doc/net-class`、`ai/kb/33` 用的是
> "非空行 + 含 Makefile"口径（7,849），不可直接比较，见 §12。
> 环境：Windows 11 x64、zig clang 0.17（`python -m ziglang`，MinGW 头）、有 `openssl` CLI、
> 无 MSVC、无 Linux 实机。`.ps1` 被执行策略拦截，门禁按其命令行等价方式重跑。

## 1. 一句话结论

网络能力分四层：**URI 是纯语法层**（不碰 socket）→ **socket 是字节流层**（TCP + 可选 TLS）→
**HTTP/FTP/SMTP 是协议层**（各自 1 个命令对象 + worker 状态机）→ **`.i` 动作表只是 CLI 薄壳**。
协议 worker 不打印、不退出、返回 0/-1 并把行号/字节数/状态码放 out 参数；命令对象独享
`deal_cmd`、负责参数/输出/退出码。TLS 未编译时**硬失败不降级**（`src/socket/socket_tls.cpp:664`）。

## 2. 实测统计

| 包 | 文件（含 Makefile） | 全行 | 类 | 动作值(不含 none) | 命令词 | 表行(含锚点) |
| --- | --- | --- | --- | --- | --- | --- |
| `src/uri` | 12（11 代码） | 1,824 | 4 | 9 | 15 | 16 |
| `src/socket` | 8（无 Makefile） | 2,109 | 4 | — | — | — |
| `src/http` | 14（13 代码） | 2,357 | 5 | 9 | 12 | 13 |
| `src/ftp` | 9（8 代码） | 1,204 | 3 | 10 | 13 | 14 |
| `src/smtp` | 9（8 代码） | 1,273 | 3 | 3 | 4 | 5 |
| **合计** | **52（48 代码）** | **8,767（代码 8,684）** | **19** | **31** | **44** | **48** |

同层占位包（生成空壳，无动作表、无网络逻辑）：`src/net` 1 类/23 行（`net.cpp:5-6` 只设
name/alias）；`src/openssl` 2 类/100 行（`openssl.cpp:4-5`）；`src/security` 181 类/9,050 行。
命令词含别名，故 44 > 动作值 31：`uri` 有 show/join/norm/escape/unescape/--help，
`http` 有 fetch/del/--help，`ftp` 有 ls/del/--help，`smtp` 有 --help。

## 3. 类职责表

| 类（声明处） | 层 | 职责 | 关键实现 |
| --- | --- | --- | --- |
| `Curi`（`uri.h:22`） | 语法/命令 | RFC 3986 七组件解析、build、resolve、normalize、9 个 CLI 动作 | `uri.cpp:96` parse、`:333` build、`:473` normalize、`:531` resolve、`:1006` deal_cmd |
| `CuriCodec`（`uri_codec.h:25`） | 语法 worker | 百分号编解码、按组件白名单校验、query 拆/合 | `uri_codec.cpp:115` encode、`:147` decode、`:178` normalize_percent、`:213` validate、`:243` split_query |
| `CuriQuery`（`uri_query.h:15`） | 语法 worker | query 键值 parse/get/set/remove | `uri_query.cpp:22`，全部委托 `CuriCodec::split_query`/`build_query` |
| `Curl`（`url.h:12`） | 兼容壳 | 旧 url 字段 prefix/domain/port 与 `Curi` 双向同步 | `url.cpp:25` `func()`；新代码应直接用 `Curi` |
| `Csocket`（`socket.h:64`） | 传输基类 | 跨平台 socket 原语：startup/connect/send/recv/超时/nodelay/reuseaddr | `socket.cpp:37` WSAStartup、`:78` `socket()`、`:83` `connect()`、`:101` `recv()`、`:149` SO_RCVTIMEO |
| `CnetStream`（`socket_stream.h:19`） | 传输 | 唯一协议入口：TCP 连接/监听/接受、全写、按行/按量读、TLS 升级 | `socket_stream.cpp:118` connect_tcp、`:429` recv_line、`:350` recv_some、`:487` start_tls |
| `CtlsStream`（`socket_tls.h:16`） | 传输 | TLS 客户端后端切换：Windows SChannel / Linux OpenSSL / 无后端报错 | `socket_tls.cpp:48/507/660` 三段实现，`:727` connect |
| `CnetUtil`（`socket_util.h:12`） | 通用 worker | lower/trim/split、Base64、url_decode_plus、严格整数解析 | `socket_util.cpp:136` base64_encode、`:223` parse_int、`:194` url_decode_plus |
| `Chttp`（`http.h:17`） | 协议命令 | 8 组请求动作 + serve/parse；参数校验、输出、退出码 | `http.cpp:271` set_action_parameter、`:455` do_action、`:474` deal_cmd |
| `ChttpClient`（`http_client.h:15`） | HTTP worker | 单次交易 + 301/302/303/307/308 跟随、跨源去 Authorization/Cookie | `http_client.cpp:64` fetch_once、`:195` fetch（重定向在 `:209-267`） |
| `ChttpMessage`（`http_message.h:21`） | HTTP worker | 消息模型、保序重复 header、大小写不敏感查找、chunked/CL/序列化 | `http_message.cpp:101` add_header、`:167` is_chunked、`:198` content_length、`:251` serialize_head |
| `ChttpParser`（`http_parser.h:14`） | HTTP worker | 报文边界与安全：拒 obs-fold、TE+CL、协议版本/状态码校验 | `http_parser.cpp:202` read_head、`:298` read_chunked、`:381` read_message |
| `ChttpServer`（`http_server.h:17`） | HTTP 服务端 | 单线程测试/静态文件服务器，内置 /echo /chunked /status /redirect | `http_server.cpp:159` handle、`:307` serve、`:100` send_response |
| `Cftp`（`ftp.h:15`） | 协议命令 | 10 个动作：list/get/put/delete/mkdir/rmdir/pwd/cd/quote | `ftp.cpp:51` open_session、`:314` set_action_parameter、`:428` deal_cmd |
| `CftpClient`（`ftp_client.h:14`） | FTP worker | 控制连接状态机 + EPSV/PASV 数据连接 | `ftp_client.cpp:149` connect、`:188` login、`:220` open_data、`:269` list、`:290` retr、`:332` stor |
| `CftpReply`（`ftp_reply.h:13`） | FTP worker | 三位码 + 多行继续（`-`/空格）解析 | `ftp_reply.cpp:33` parse_line、`:48` positive |
| `Csmtp`（`smtp.h:17`） | 协议命令 | send / verify / help；从 URL、stdin、文件取内容 | `smtp.cpp:78` open_session、`:258` set_action_parameter、`:385` deal_cmd |
| `CsmtpClient`（`smtp_client.h:15`） | SMTP worker | EHLO/HELO、STARTTLS、AUTH、MAIL/RCPT/DATA、VRFY | `smtp_client.cpp:164` ehlo、`:187` starttls、`:194` auth、`:267` send、`:232` data |
| `CsmtpMessage`（`smtp_message.h:14`） | SMTP worker | RFC 5322 组包：CRLF 归一、RFC 2047 主题、8bit/base64、地址校验 | `smtp_message.cpp:165` build、`:94` normalize_crlf、`:127` encode_subject、`:87` mailbox |

## 4. 协议分层与返回码契约

```text
Chttp/Cftp/Csmtp  ── deal_cmd：argv/help/输出/退出码（main_return_value）
  ChttpClient / CftpClient / CsmtpClient ── 协议状态机，0 成功 / -1 失败 + string* err
    ChttpParser / ChttpMessage / CftpReply / CsmtpMessage ── 报文模型，不做 I/O
      CnetStream ── 0 成功 / 1 对端有序关闭 / -1 错误或超时
        CtlsStream ── SChannel | OpenSSL | fail-closed（不回落明文）
          Csocket ── socket(2)/Winsock、connect、send、recv、setsockopt
```

- `send_all` 全写或 -1（`socket_stream.cpp:302`）；`recv_some` 0 读到/1 EOF/-1 错（`:350`）；
  `recv_line` 0 一行/1 EOF 无残片/-1 超长或未终止（`:429`）。
- 状态码一律 out 参数：`CftpReply::code`、SMTP `int& code`，**不把 3 位码当返回码**
  （`ftp_client.cpp:86`、`smtp_client.cpp:74`），与仓库三态返回约定一致。
- 上限是常量不是"无限"：`http_def.h:120-125`（行 8 KiB、头 64 KiB、头数 200、body 64 MiB、重定向 10、超时 30 s）。

## 5. CLI / action 机制

1. **顶层派发**（框架通用）：`Object::dispatch_cmd` 用 `argv[1]` 与 `name`/`alias` 匹配，
   命中则 `deal_cmd(argc-1, &argv[1])`，否则递归 `family`（`src/object/object.cpp:1551-1582`；
   `isMe` 调用点在 `:1557`）。框架六步骨架在 `object.cpp:1584-1618`（查输入/存 cmd/silent/
   get_action/set_action_parameter/do_action）。
2. **包内**：命令对象各自手写同构六步而非调用框架 helper，例如
   `http.cpp:474`（Windows 先 `_setmode(stdout,_O_BINARY)`，`:476-478`，修 `\r\r\n` 缺陷）、
   `uri.cpp:1006`、`ftp.cpp:428`、`smtp.cpp:385`。动作值由
   `get_action(<pkg>_action, <PKG>_ACTION_COUNT, argv[1])` 精确匹配（`http.cpp:487`）。
3. **动作表**：`<pkg>_action.i` 单翻译单元包含，动作值全为 `BITn`，别名共用同一位
   （如 `http_action.i:12-13` 的 `del` 与 `delete` 同为 `HttpAtcion::_delete` 位），末行全零锚点，
   `COUNT` 含锚点（`http_action.h`/`http_action.i` 尾部宏）。帮助文本为 `<PKG>_<X>_HELP` 宏。
4. **参数槽**：每包 `set_action_parameter` 手工解析 `--flag`，数值统一走
   `CnetUtil::parse_int` + 范围（`http.cpp:262-269`、`ftp.cpp:306-312`），防负数/溢出。
5. **验证组合入口**：`harness_main.cpp:18-50` 用 `argv[1]` 选包并 `deal_cmd(argc-1, argv+1)`，
   与框架派发口径一致；因此 `net_class_test http get ...` 等价于真实 `iwant http get ...`。

## 6. 真实命令端到端追踪（到 socket/OS 调用）

**A. `uri parse`（无 I/O）**：`harness_main.cpp:25` → `Curi::deal_cmd` `uri.cpp:1006` →
`:1019` get_action → `:1026` set_action_parameter `:816` → `:1027` do_action `:951` →
`:958-961` do_parse `:613` → `Curi::parse` `:96` → 逐组件 `CuriCodec::validate`
`uri_codec.cpp:213`。实测输出 `uri=/valid=/scheme=/.../has_fragment=` 全组件（`uri.cpp:617-633`）。

**B. `http get http://127.0.0.1:PORT/ --include --verbose`**（本次实测，服务器 `http serve --port 0`）：
`Chttp::deal_cmd` `http.cpp:474` → `_setmode` `:477` → do_get `:152` → run_method `:105` →
`ChttpClient::fetch` `http_client.cpp:195` → fetch_once `:64` → URL 解析/端口/Host `:84-110` →
`connect_tcp` `socket_stream.cpp:118` → `getaddrinfo` `:139` → `socket()` `:148` →
`connect()` `:154` → 非阻塞 + `select` 等待 `:163` → 恢复阻塞 + SO_RCVTIMEO + TCP_NODELAY
`:176-178` → （HTTPS 则 `start_tls` `:163`）→ 发请求头 `:169` → `ChttpParser::read_message`
`http_parser.cpp:381` → `read_head` `:202` → `recv_line` `socket_stream.cpp:429` →
`raw_recv` `:386` → `recv()` `socket.cpp:101-103` → `Chttp::print_response` `http.cpp:78`。
实测片段（stderr 为 verbose）：

```text
> GET / HTTP/1.1
HTTP/1.1 200 OK
Server: iwant-httpd/1.0
Connection: close
Content-Type: text/plain; charset=utf-8
Content-Length: 18

iwant http server
< 200 OK bytes=18
```

**C. `ftp list ftp://127.0.0.1:P/`**：`Cftp::deal_cmd` `ftp.cpp:428` → set_action_parameter `:314`
→ do_list `:119` → open_session `:51` → `uri.parse` `:61` → userinfo/path 解码 `:81/:91`、
`;type=` 解析 `:93-100` → `CftpClient::connect` `ftp_client.cpp:149` → 控制连接
`connect_tcp` `:159` → 220 问候 `:165-173` → `login` `:188`（USER/PASS/TYPE I `:201-217`）→
`open_data` `:220`：先 EPSV `:226`→229 解析 `:45`，失败再 PASV `:231`→227 解析 `:16` →
`data.connect_tcp` `:251` → `LIST` `:273` → `recv_until_close` `:279` → 最终 read_reply `:281`
→ `quit` `:421` → 输出 `ftp.cpp:139`。控制通道与数据通道是两条独立 TCP 连接。

**D. `smtp send smtp://127.0.0.1:P --from ... --to ... --body ...`**：`Csmtp::deal_cmd`
`smtp.cpp:385` → set_action_parameter `:258` → do_send `:147` → open_session `:78`（scheme/端口/
userinfo `:88-117`）→ `CsmtpClient::connect` `smtp_client.cpp:144`（220 `:155-160`）→ `ehlo`
`:164` → 可选 `starttls` `:187` → `auth` `:194`（PLAIN `:204-211` / LOGIN `:213-226`）→
`send` `:267`（MAIL FROM `:305`、RCPT TO `:309-324`、DATA `:331`）→ `data` `:232`（行首点双写
`:242`，末尾 `.\r\n` `:253`）→ `quit` `:372` → `smtp.cpp:204` 打印 `smtp=OK`。实测对话：

```text
> EHLO iwant.local
< 250 250-iwant-test-smtp | 250-SIZE 1000000 | 250-8BITMIME | 250-STARTTLS | 250-AUTH PLAIN LOGIN | 250 HELP
> MAIL FROM:<a@example.com> SIZE=250
< 250 250 Sender OK
> RCPT TO:<b@example.com>
< 250 250 Recipient OK
> DATA
< 354 354 End data with <CR><LF>.<CR><LF>
> QUIT
< 221 221 Bye
```

## 7. TLS / 认证现状

- **Windows SChannel**（`socket_tls.cpp:20-278`）：`grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT`
  （`:141`）→ **本实现只协商 TLS 1.2**；`SCH_USE_STRONG_CRYPTO`（`:143`）；
  `AcquireCredentialsHandleA(UNISP_NAME_A)` `:153` → `InitializeSecurityContextA`（host 作 target，`:189`）
  → `QueryContextAttributes(STREAM_SIZES)` `:267` → `EncryptMessage` `:314` / `DecryptMessage` `:419`。
  `verify=true` 由 OS 校验链；`--insecure` 走手动校验（`:147-151`）。客户端证书显式不支持（`:248`）。
- **Linux OpenSSL**（`socket_tls.cpp:509-658`）：`TLS_client_method` `:532`、
  `SSL_VERIFY_PEER` + 系统 CA `:541-542`、SNI `:563`、`X509_VERIFY_PARAM_set1_host`
  （禁部分通配）`:565-566`、`SSL_get_verify_result` `:575`。`-DIWANT_TLS_OPENSSL=0` 时走语法桩，
  无运行时验证。
- **无后端**：`:660-699` 五个 stub 全部返回错误文本，绝不静默明文。
- **认证**：HTTP 仅 Basic——`--user` 生成 `Authorization`（`http.cpp:117-129`），URL userinfo 生成
  （`http_client.cpp:128-139`）；无 Digest/Bearer/重试/cookie jar。FTP 为明文 USER/PASS
  （`ftp_client.cpp:201-210`），TLS 只保护控制通道：`ftps://` 隐式（`:161-164`）、`ftp:// --tls`
  走 `AUTH TLS`+234（`:175-184`），**数据通道永远明文（无 PROT P）**。SMTP 为 AUTH PLAIN/LOGIN
  （`smtp_client.cpp:204-227`），`--starttls`（`smtp_client.cpp:187` + `smtp.cpp:135-139`）、
  `smtps://` 隐式（`smtp.cpp:104`）；无 OAuth2/SCRAM/DKIM。证书固定、客户端证书、OCSP 均未实现。

## 8. 与 uri / path / code 的依赖

- `uri ← {http,ftp,smtp}`：三个命令对象头都 include `uri/uri.h`（`http.h:7`、`ftp.h:7`、`smtp.h:7`），
  统一用 `Curi::parse` + `default_port()` + `host_name()`（`uri.cpp:370/361`）；URL 里的
  userinfo/path 用 `CuriCodec::decode`（`ftp.cpp:81/91`、`smtp.cpp:109`、`http_client.cpp:133`）。
  **uri 不依赖 socket**，可单独当语法库用。
- `socket ← {http,ftp,smtp}`：client/parser/server 头 include `socket/socket.h` 与
  `socket_stream.h`（`http_client.h:4`、`ftp_client.h:4+8`、`smtp_client.h:4+7`、`http_parser.h:4+8`、
  `http_server.h:4+8`）。协议层从不直接 `socket()`/`send()`。
- `path ← uri`：`src/path/path_url.cpp:3-4` include `uri.h`/`uri_codec.h`，用 `Curi` 把 URL 路径
  映射到本地路径（`:80/:101/:195`）、`CuriCodec::encode/decode`（`:50/:101`）、
  URL 与路径互转（`:243-244`）。
- `code ← {http,ftp,socket}`：`src/code/code_vcs_transport.cpp:5-8` include `http_client.h`、
  `http_message.h`、`ftp_client.h`、`socket_util.h`；真实消费者是 vcs 传输：GET/PUT（`:291/:416`）、
  ftp `retr`/`stor`（`:343/:482`），即 `code vcs clone/fetch` 的 http(s)/ftp 通路。
- `socket`/`uri` 不反向依赖 `file`/`path`/`code`；`src/net` 无任何依赖（空壳）。

## 9. 验证证据

- **smoke 36 断言**：`smoke.py` 共 37 处 `check()`，有 `openssl` 时执行 36 条（`:230` 的
  `https certificate fixture` 只在缺 openssl 分支执行）。分组：URI 12（`:106`）、HTTP 10（`:159`）、
  HTTPS 2（`:209`）、FTP 6（`:232`）、SMTP 6（`:268`，含 `:296-309` 的 smtps 隐式 TLS）。
  本次实测 2026-12-10：**`SMOKE pass=36 fail=0`**。
- 覆盖内容：URI 组件/RFC 3986 §5.4 全 40 条解析向量/normalize/encode/decode/query/build/valid；
  HTTP 内置服务器 + 静态文件服务器 + chunked + 302 跟随 + `--fail 404` + `--output` + 头二进制无
  `\r\r\n` + `/../` 穿越拦截；HTTPS 自签名 `--insecure` 成功、默认 verify 拒绝；FTP
  list/get/put/pwd/mkdir + `AUTH TLS` list；SMTP 双收件人 + 点填充 + AUTH PLAIN + STARTTLS +
  VRFY + smtps。夹具在 `servers.py`：`FtpServer` `:28`、`SmtpServer` `:230`、https 用 Python ssl；
  **夹具不是生产服务器**。
- **actions_check**：实测输出 `OK uri rows=15 commands=14`、`OK http rows=12`、`OK ftp rows=13`、
  `OK smtp rows=4`、`actions_check=ok packages=4`。发现检查器缺陷：`actions_check.py:33`
  `for row in rows[:-1]` 每个包**漏检最后一行**（正是 `--help` 别名行），故打印 commands 比真实
  命令词少 1（真实 15/12/13/4），且末行重复/HELP/表内存在性未校验。
- **build.ps1**：编译 21 个 TU（19 个真实 src + `stub_impl.cpp` + `harness_main.cpp`），链接
  `-lws2_32 -lsecur32 -lcrypt32`（`:16-46`）。`real-object.ps1` 等价重跑：19 文件 **fail=0
  warning=0**（对照真实 `src/object/object.h`）。`linux.ps1` 等价重跑：19 个 musl 目标编译通过 +
  `-DIWANT_TLS_OPENSSL=1` 语法检查 rc=0（共 20 个 .o）——**只编译，未链接未运行**。
- **新鲜度**：`net_class_test.exe`（1,106,432 B，2026-12-03 23:28）新于全网络源码最新时间
  （2026-12-02 07:08），故 36/36 对应现源码。
- **交叉证据**：`ai/code-package/validation/transport_smoke.py` 复用同一套 `servers.py` 的
  ftp/https 夹具跑 vcs clone/fetch，说明 http(s)/ftp client 在 code 包亦被端到端使用。
- 本次另采集三条真实命令轨迹（§6 B/C/D 的 http、smtp 输出片段为实际捕获）。

## 10. 已知缺口

1. **UDP 完全缺失**：socket 包无 `SOCK_DGRAM`/`IPPROTO_UDP`（全文 grep 无匹配），`CnetStream`
   只封装 TCP；因此无 NTP、无 DNS-over-UDP、无 QUIC。
2. **NCSI 未实现**：仅作为规范知识记录在 `ai/kb/37-spec-library.md`（NCSI/DSP0222，122 页，
   "本项目网络包未实现 NCSI"）；代码侧无带外网卡报文/仲裁；`src/net` 只有 `Cnet` 构造。
3. **HTTP/2、HTTP/3、WebSocket、ALPN 全缺**：`socket_tls.cpp` 无 ALPN 调用，http 包无帧层；
   `default_port` 里的 ws/wss 只是端口映射（`uri.cpp:374-375`）。
4. **HTTP 客户端是无状态单发**：固定 `Connection: close`（`http_client.cpp:122`）、不发
   `Accept-Encoding`（无压缩）、无 cookie jar、无 Range/续传、无 `Expect: 100-continue`、
   请求体禁止 `Transfer-Encoding`（`:113-117`）；响应 1xx 会跳过（`:180-184`）。
5. **HTTP 服务端是单线程测试服务器**：`http_server.cpp:318-332` 一次一连接；无 HTTPS 服务端
   （`http_server.h:14-16` 注释明说"deliberately not implemented"）；`..`/`\`/NUL 直接 403
   （`:263-270`，保守拒绝而非路径规范化）；文件上限 16 MiB（`:280`）；无法并发/权限/限速。
6. **代理 / CONNECT 隧道未实现**：`http_def.h:34/68/77` 只有 ABNF 说明文字；`request` 动作能发
   任意 token（`http.cpp:177-185`）但没有隧道与代理配置。
7. **FTP 缺口**：无 `PROT P` 数据通道 TLS、无 PORT/EPRT 主动模式、无 MLSD/SIZE 语义解析、
   无目录递归，LIST 只回文本；EPSV 失败才 PASV（`ftp_client.cpp:226-245`），PASV 默认不信任
   返回 IP（`:239`）。
8. **SMTP 缺口**：无 MIME 附件/multipart、DKIM/SPF/DMARC、DSN、SMTPUTF8、CHUNKING(BDAT)、
   PIPELINING；AUTH 仅 PLAIN/LOGIN；无 8BITMIME 时整封 base64（`smtp_message.cpp:213-222`）；
   `encode_subject` 不折长行（长主题有 >998 风险，未确认真实服务器行为）。
9. **URI 缺口**：严格 ASCII RFC 3986；无 IRI/IDNA（无 punycode）、无 UTF-8 规范化；路径 `%2E`
   保持编码（安全优先，与严格 RFC 3986 §6.2.2.2 有偏差，`doc/net-class/01` §6 已记录）；
   IPv6 无 zone-id 语义。
10. **构建集成缺口**：`winIwant/winIwant/winIwant.vcxproj` 只收 6 个 .cpp（ftp.cpp:663、
    http.cpp:746、smtp.cpp:2914、socket.cpp:2915、uri.cpp:3213、url.cpp:3214），13 个 worker
    .cpp 未入工程 → MSVC 全量构建预计链接失败（**未实测**，本机无 MSVC）；Linux 每包 Makefile
    只覆盖本包 `*.cpp` + `../uri` + `../socket`（`src/http/Makefile:5`），顶层串行构建未验证。
11. **占位包易误读**：`src/openssl`（Copenssl/Copenssl_sha）与 `src/security`（181 类）是生成空壳
    （`security.cpp:4-5` 只设 name/alias，无动作表），**不是**加密/安全能力；`batch/openssl.bat`、
    `batch/security.bat` 仅用 `code class` 生成词表。
12. **凭据安全**：FTP 明文密码、SMTP/HTTP Basic 无 MFA、`--insecure` 关闭校验、无证书固定；
    未实现密钥/口令的内存擦除。

## 11. 未确认（未实测即不写成结论）

- `doc/net-class/README.md` §7 声称曾对真实 `https://example.com` 做过证书链验证；本次未联网复测。
- MSVC/WinSDK 下这 19 个 TU 的编译与链接（环境无 MSVC）。
- Linux OpenSSL 后端真实握手、证书校验、CA 路径行为（只有 stub 头语法检查）。
- SChannel 对 IPv6 字面量/通配符的 hostname 校验细节（代码未显式设 host 校验 flags）。
- HTTP 服务端并发/长连接下的行为（单线程，未压测）。
- `src/security`、`src/openssl` 空壳的最终用途（无网络逻辑，仅词表占位）。

## 12. 计数口径与文档一致性

- `doc/net-class/README.md` §3 与 `doc/net-class/data/net-class.csv` 记 **52 文件 / 7,849 行**，
  口径是 `Get-ChildItem | Get-Content | Measure-Object -Line`（非空行、含 4 个 Makefile）。
  本次同口径重算 **7,853**（差 4 行），物理行是 **8,767**（仅 48 个 .cpp/.h/.i 为 8,684）。
- `ai/kb/33` 的包行数（uri 1,633 / socket 1,875 / http 2,125 / ftp 1,066 / smtp 1,150）是同一旧口径
  快照，与本文物理行（1,824 / 2,109 / 2,357 / 1,204 / 1,273）不可直接比较。
- 文件数差异来源：kb/CSV 把每包 `Makefile` 计入（uri/http/ftp/smtp 各 1，socket 无）。
- `doc/net-class/README.md` §3 记 "HTTP 动作 8"，但 `http_action.h:18-28` 有 9 个非 none 值
  （get/head/post/put/delete/request/serve/parse/help），命令词 12 → 该计数漏 1；URI 9、FTP 10、
  SMTP 3 与枚举一致。

## 13. 复现命令（本次实际执行）

```powershell
python ai/net-class/validation/smoke.py            # SMOKE pass=36 fail=0
python ai/net-class/validation/actions_check.py    # actions_check=ok packages=4
# .ps1 被执行策略拦截；按其命令等价重跑（compile-only 门禁已验证）
python -m ziglang c++ -std=c++11 -Wall -Wextra -DWINDOWS_OS=1 -DLINUX_OS=0 -I src -c ...   # 19 TU, 0 fail 0 warn
python -m ziglang c++ -target x86_64-linux-musl -DWINDOWS_OS=0 -DLINUX_OS=1 -DIWANT_TLS_OPENSSL=1 ...  # 语法检查
```

主要引用：`src/socket/{socket,socket_stream,socket_tls,socket_util}.{h,cpp}`、
`src/uri/{uri,uri_codec,uri_query,url}.{h,cpp}`、`src/http/{http,http_client,http_message,http_parser,http_server,http_def}.{h,cpp}`、
`src/ftp/{ftp,ftp_client,ftp_reply}.*`、`src/smtp/{smtp,smtp_client,smtp_message}.*`、
`ai/net-class/validation/{smoke.py,actions_check.py,servers.py,build.ps1,linux.ps1,real-object.ps1,harness_main.cpp}`、
`src/object/object.cpp`、`src/path/path_url.cpp`、`src/code/code_vcs_transport.cpp`。
