---
name: iwant-net-stack
description: 在 iwant 里处理 socket / HTTP(S) / FTP / SMTP 任务前加载。给出 CnetStream 字节流契约、Windows SChannel 与 Linux OpenSSL 两套 TLS 后端、Chttp/Cftp/Csmtp 动作与 CLI、HTTP/1.1 framing、FTP 双连接、SMTP 会话、36 项端到端验证、已知限制与排障顺序。
---

# iwant-net-stack：socket + HTTP(S)/FTP/SMTP 规程

## 何时用我

- 要读/改 `src/socket/`、`src/http/`、`src/ftp/`、`src/smtp/`
- 要加网络命令、改超时/TLS/重定向/传输逻辑
- 要排 "TLS 握手失败 / chunked 短读 / FTP PASV 连不上 / SMTP 点填充错" 一类问题
- 要判断某个协议能力是否已实现、是否有安全边界

## 30 秒事实

| 包 | 文件/行 | 命令对象 | 动作 |
| --- | --- | --- | --- |
| `src/socket` | 8 / 1,875 | `Csocket` | 低层 API + `CnetStream`/`CtlsStream` |
| `src/http` | 14 / 2,125 | `Chttp` | get/head/post/put/delete/request/serve/parse/help |
| `src/ftp` | 9 / 1,066 | `Cftp` | list/get/put/delete/mkdir/rmdir/pwd/cd/quote/help |
| `src/smtp` | 9 / 1,150 | `Csmtp` | send/verify/help |

合计 52 文件 / 7,849 行。

## 分层

```text
CLI (Chttp/Cftp/Csmtp, deal_cmd 六步)
  -> protocol client (ChttpClient/CftpClient/CsmtpClient)
    -> CnetStream (TCP + 超时 + TLS upgrade)
      -> CtlsStream (SChannel | OpenSSL | fail-closed)
        -> Csocket (Winsock/BSD)
```

## 返回契约（必须记）

| 方法 | 0 | 1 | -1 |
| --- | --- | --- | --- |
| `send_all` | 全写 | — | 错误/超时 |
| `recv_some` | got>0 | 对端关闭 | 错误 |
| `recv_exact` | 读满 | 对端关闭 | 短读 |
| `recv_line` | 一行 | EOF 无残留 | 超长/未终止 |
| `recv_until_close` | 读到 EOF | — | 超限/错误 |

FTP/SMTP 的 `read_reply/command` 返回 **0/-1**，3 位 code 放 out 参数；不要把 code 当
状态码（这是本轮修过的真实缺陷）。

## TLS 五条硬规则

1. Windows 用 SChannel：`AcquireCredentialsHandle` → `InitializeSecurityContext` 循环 →
   `QueryContextAttributes(STREAM_SIZES)` → `EncryptMessage`/`DecryptMessage`。
2. **`DecryptMessage` 必须 4 个 `SecBuffer`**（1 DATA + 3 EMPTY）；2 个返回 `0x80090308`。
3. 握手/解密的 `SECBUFFER_EXTRA` 必须保存（`raw_pending`），否则丢 post-handshake 数据。
4. TLS 记录读写走 `raw_send/raw_recv`；用 `send_all/recv_exact` 会递归/栈溢出。
5. 无 TLS 后端明确报错，**绝不**降级明文；`--insecure` 必须显式。

Linux OpenSSL 只做过语法编译，实机需 `-lssl -lcrypto` 并实测确认。

## 协议要点

### HTTP

- parser 拒绝 obs-fold、TE+CL、冲突 CL；body framing：HEAD/1xx/204/304 无 body，
  chunked / Content-Length / 读到关闭三选一。
- client 默认 `Connection: close`；redirect 301/302/303/307/308，跨 origin 去
  Authorization/Cookie，303/301/302 POST→GET。
- server 是测试/静态文件服务器，不是生产；无 keep-alive/服务端 TLS。
- 上限：line 8 KiB、header 64 KiB、body 64 MiB、redirect 10。

### FTP

- 控制 + PASV/EPSV 数据连接；EPSV 优先。
- **默认忽略 PASV 返回 IP**，用控制 peer IP 防 bounce；`--trust-pasv-ip` 才信任。
- `ftps://` 隐式 TLS；`ftp:// --tls` 发 `AUTH TLS`；数据通道仍明文（`PROT P` 未实现）。

### SMTP

- EHLO →（STARTTLS）→（AUTH）→ MAIL/RCPT → DATA → QUIT。
- AUTH 仅 PLAIN/LOGIN；8BITMIME 不可用时自动 base64；DATA 点填充。
- 无 MIME 附件/DKIM/DSN/SMTPUTF8/BDAT。

## CLI

```text
net_class_test http  get|head|post|put|delete|request|serve|parse
net_class_test ftp   list|get|put|delete|mkdir|rmdir|pwd|cd|quote
net_class_test smtp  send|verify
```

常用：`--timeout ms`、`--insecure`、`--header 'K: V'`、`--output f`、`--include`、
`--fail`、`--tls`、`--starttls`、`--user/--pass`、`--trust-pasv-ip`。

## 验证

```powershell
powershell -File ai/net-class/validation/build.ps1   # 0 warning
python ai/net-class/validation/smoke.py              # 36/36
powershell -File ai/net-class/validation/linux.ps1   # 19 .o + OpenSSL syntax
```

实测：Windows 0 warning、36/36、Linux 编译通过；Linux 运行时未验证。

## 排障顺序

1. 先确认 `build.ps1` 0 warning；`net_class_test.exe --help` 能跑。
2. 连接失败：看 `connect_tcp` 的 `getaddrinfo`/`SO_ERROR` 错误文本；超时单位 ms。
3. TLS：`--insecure` 只用于排除证书问题；如果仍失败，看 SChannel code / OpenSSL
   `ERR_error_string`；无后端会明确提示编译开关。
4. chunked/body 短读：检查 `recv_line` 的 `pending_` 是否被 `recv_some` 消费。
5. FTP 数据连不上：确认 EPSV/PASV 端口、防火墙、`--trust-pasv-ip` 是否必要；
   默认 peer IP 是安全选择。
6. SMTP：先看 EHLO capabilities；STARTTLS 后必须重新 EHLO；AUTH 只支持 PLAIN/LOGIN。

## 改代码前

- 影响面：哪些动作/参数/输出/退出码/协议状态机会变？
- 最小 diff + 回归：至少跑 `smoke.py` 36 项 + 相关协议的失败路径。
- 不把结果值当状态码；不在 worker 里 `printf`；不新增 `system()`。
- 结论附 `src/...:行号`；未实测写"需实测确认"。

## 参考

- `doc/net-class/02-socket-platform.md` … `05-smtp.md`、`06-verification.md`
- `ai/kb/33-socket-net-stack.md`
- Linux `socket(2)` <https://www.man7.org/linux/man-pages/man2/socket.2.html>
- RFC 9110/9112、RFC 959/1738/4217、RFC 5321/5322
