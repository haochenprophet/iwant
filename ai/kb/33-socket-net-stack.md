# 33：socket / HTTP / FTP / SMTP 技术栈（`src/socket` + 三个协议包）

> 结论层。完整文档：`doc/net-class/02-socket-platform.md`、`03-http.md`、`04-ftp.md`、
> `05-smtp.md`；验证：`doc/net-class/06-verification.md`。

## 一句话

网络能力拆成 **URI（语法）→ socket（字节流 + TLS）→ 协议（HTTP/FTP/SMTP）→ CLI（薄壳）**。
协议 worker 不打印、不退出；命令对象只做参数/输出/退出码。TLS 失败**不回落明文**。

## 事实基线

| 包 | 文件/行 | 命令对象 | worker | 动作 |
| --- | --- | --- | --- | --- |
| `src/socket` | 8 / 1,875 | `Csocket`（低层，无动作表） | `CnetStream`、`CtlsStream`、`CnetUtil` | — |
| `src/http` | 14 / 2,125 | `Chttp` | `ChttpMessage/Parser/Client/Server` | 8 |
| `src/ftp` | 9 / 1,066 | `Cftp` | `CftpReply/Client` | 10 |
| `src/smtp` | 9 / 1,150 | `Csmtp` | `CsmtpMessage/Client` | 3 |

合计 52 文件 / 7,849 行（`doc/net-class/README.md` §3）。

## 分层与返回契约

```text
Chttp / Cftp / Csmtp          ← deal_cmd 六步，参数/输出/退出码
  ChttpClient / CftpClient / CsmtpClient
    CnetStream                ← 0 成功 / 1 EOF / -1 错误
      CtlsStream              ← SChannel | OpenSSL | fail-closed
        Csocket               ← socket(2)/Winsock
```

- `CnetStream::send_all`：0 全写 / -1。
- `CnetStream::recv_some`：0 读到 / 1 对端关闭 / -1 错误。
- `recv_line`：0 一行 / 1 EOF 无残留 / -1 超长/未终止。
- 协议 client 的 `read_reply/command` 返回 0/-1，**3 位 code 放 out 参数**，不把 code
  当状态码（`src/ftp/ftp_client.cpp:86`、`src/smtp/smtp_client.cpp:74`）。

## 平台对照（速查）

| 语义 | Linux | Windows |
| --- | --- | --- |
| 初始化 | 无 | `WSAStartup` |
| socket | `socket(2)` | `socket()` |
| 连接 | `connect(2)` | `connect()` |
| 接受 | `socklen_t*` | `int*` |
| 关闭 | `close` | `closesocket` |
| 超时 | `SO_RCVTIMEO/SO_SNDTIMEO` + `timeval` | 同左 + `DWORD` |
| 非阻塞 | `fcntl` | `ioctlsocket(FIONBIO)` |
| SIGPIPE | `MSG_NOSIGNAL` | 无 |
| 端口复用 | `SO_REUSEADDR` | `SO_EXCLUSIVEADDRUSE` |
| TLS | OpenSSL | SChannel |

实现：`src/socket/socket.cpp:37-180`；`CnetStream::connect_tcp` `src/socket/socket_stream.cpp:118`。

## TLS 关键点（已实测）

1. Windows SChannel：`AcquireCredentialsHandle` → `InitializeSecurityContext` 循环 →
   `QueryContextAttributes(STREAM_SIZES)` → `EncryptMessage`/`DecryptMessage`。
2. **`DecryptMessage` 必须 4 个 `SecBuffer`**（1 DATA + 3 EMPTY）；2 个会 `0x80090308`。
3. 握手/解密的 `SECBUFFER_EXTRA` 必须保存到 `raw_pending`，否则丢 post-handshake 数据。
4. TLS 记录读写必须用 `raw_send/raw_recv`，不能用会再次走 TLS 的 `send_all/recv_exact`
   （否则递归/栈溢出）。
5. Linux OpenSSL：`SSL_CTX_set_verify(SSL_VERIFY_PEER)` + `X509_VERIFY_PARAM_set1_host`；
   未实机运行，标"需实测确认"。
6. 无 TLS 后端：明确报错，不降级明文（`src/socket/socket_tls.cpp:664`）。

## 协议要点

### HTTP（RFC 9110/9112）

- `ChttpMessage` 保序重复 header；`add_header` 拒绝 CR/LF/NUL/token 违规。
- `ChttpParser` 拒绝 obs-fold、TE+CL、冲突 CL；body framing：HEAD/1xx/204/304 无 body，
  chunked/CL/读到关闭三选一。
- `ChttpClient::fetch` 跟随 301/302/303/307/308，跨 origin 去 Authorization/Cookie，
  303/301/302 POST→GET。
- `ChttpServer` 是测试/静态文件服务器，不是生产服务器；无 keep-alive/服务端 TLS。

### FTP（RFC 959/1738/4217）

- 控制连接 + `PASV/EPSV` 数据连接；EPSV 优先。
- **默认不信任 PASV 返回 IP**，用控制 peer IP 防 bounce；`--trust-pasv-ip` 才信任。
- `LIST/RETR/STOR` 都是 data 连接 EOF/关闭后读 226。
- `ftps://` 隐式 TLS；`ftp:// --tls` 发 `AUTH TLS`；数据通道仍明文（`PROT P` 未实现）。

### SMTP（RFC 5321/5322）

- EHLO →（STARTTLS）→（AUTH）→ MAIL/RCPT → DATA → QUIT。
- AUTH 仅 PLAIN/LOGIN；`8BITMIME` 不可用时自动 base64。
- DATA 行首 `.` 双写；CRLF 归一；header 注入防线；Subject RFC 2047。
- 无 MIME 附件/DKIM/DSN/SMTPUTF8/BDAT。

## CLI 速查

```text
net_class_test uri   parse|build|resolve|normalize|encode|decode|query|valid
net_class_test http  get|head|post|put|delete|request|serve|parse
net_class_test ftp   list|get|put|delete|mkdir|rmdir|pwd|cd|quote
net_class_test smtp  send|verify
```

常用选项：`--timeout ms`、`--insecure`、`--header 'K: V'`、`--output f`、
`--include`、`--fail`、`--tls`、`--starttls`、`--user/--pass`、`--trust-pasv-ip`。

## 验证门禁

```powershell
powershell -File ai/net-class/validation/build.ps1   # 0 warning
python ai/net-class/validation/smoke.py              # 36/36
powershell -File ai/net-class/validation/linux.ps1   # 19 .o + OpenSSL syntax
```

实测：Windows 0 warning、36/36、Linux 编译通过；Linux 运行时未验证。

## 常见坑（按踩坑顺序）

| 坑 | 症状 | 修复 |
| --- | --- | --- |
| Windows stdout 文本模式 | HTTP header 出现 `\r\r\n` | `_setmode(stdout,O_BINARY)` |
| `recv_line` 的 pending 未消费 | chunked/body 短读 | `recv_some` 先消费 `pending_` |
| TLS 层递归 | 栈溢出 | TLS 记录用 `raw_send/raw_recv` |
| SChannel 2 buffer | `0x80090308` | 4 个 `SecBuffer` |
| 握手 extra 丢弃 | 首个响应解密失败 | 保存 `SECBUFFER_EXTRA` |
| 3 位 code 当 0 判 | FTP/SMTP 全部失败 | 0/-1 与 code 分离 |
| 空参数用 `empty()` 判缺参 | 空 URI 引用无法测 | seen 标志 |

## 相关

- 深读：`doc/net-class/02…05`；验证：`doc/net-class/06`
- 技能卡：[`ai/skills/iwant-net-stack/SKILL.md`](../skills/iwant-net-stack/SKILL.md)
- URI 专门卡：[`ai/kb/32-uri-rfc3986.md`](32-uri-rfc3986.md)
