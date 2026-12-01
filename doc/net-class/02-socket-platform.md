# 02：Windows / Linux socket 与 TLS 技术栈

> 规范基准：Linux `socket(2)` <https://www.man7.org/linux/man-pages/man2/socket.2.html> [S67]；
> Winsock 2（MSDN）[S68]；SChannel [S69]；OpenSSL 1.1/3 [S70]；TLS 1.2/1.3 RFC 5246/8446 [S71]。
>
> 本机实测：Windows x64 + Zig clang + MinGW 头；SChannel 与真实 `https://example.com` 握手并
> 验证系统 CA；自签名证书默认拒绝。Linux 只做编译 + OpenSSL 头语法检查，运行时需实测确认。

## 1. 分层

```text
应用协议（HTTP / FTP / SMTP）
        ↓ 只用 CnetStream::send_all / recv_line / recv_exact / recv_some
CnetStream（阻塞 TCP + 超时 + 可选 TLS 升级）
        ↓
CtlsStream（SChannel 或 OpenSSL；不拥有 TCP socket）
        ↓
Csocket（Winsock / BSD socket 薄封装）
```

设计要点：**TCP 层与 TLS 层分离**。`CnetStream` 持有 `SOCKET fd_` 和 `CtlsStream *tls_`；
`start_tls()` 成功后，普通 `send/recv` 自动走 TLS，而 TLS 记录本身用 `raw_send/raw_recv`
绕过 TLS 层，避免递归（`src/socket/socket_stream.cpp:302`、`:350`、`:487`）。

## 2. Windows / Linux API 对照

| 语义 | Linux / POSIX | Windows Winsock 2 | 本库封装 |
| --- | --- | --- | --- |
| 初始化 | 无 | `WSAStartup(MAKEWORD(2,2))` | `Csocket::wsa_startup`（`src/socket/socket.cpp:37`） |
| 创建 | `socket(2)` | `socket()` | `Csocket::s_socket`（`:78`） |
| 连接 | `connect(2)` | `connect()` | `s_connect`（`:83`） |
| 绑定 | `bind(2)` | `bind()` | `s_bind`（`:88`） |
| 监听 | `listen(2)` | `listen()` | `s_listen`（`:106`） |
| 接受 | `accept(2)`，`socklen_t*` | `accept()`，`int*` | `s_accept`（`:111`） |
| 发送 | `send(2)`；`SIGPIPE` 风险 | `send()` | `s_send`（`:93`；Linux 默认 `MSG_NOSIGNAL`） |
| 接收 | `recv(2)` | `recv()` | `s_recv`（`:101`） |
| 关闭 | `close(2)` | `closesocket()` | `s_close`（`:125`） |
| 半关闭 | `shutdown(2)` | `shutdown()` | `s_shutdown`（`:120`） |
| 超时 | `setsockopt(SO_RCVTIMEO/SO_SNDTIMEO)` | 同左，`DWORD` 毫秒 | `set_timeout`（`:149`） |
| 非阻塞 | `fcntl(O_NONBLOCK)` | `ioctlsocket(FIONBIO)` | `set_nonblocking`（`:135`） |
| 地址解析 | `getaddrinfo(3)` | `getaddrinfo()` | `CnetStream::connect_tcp`（`src/socket/socket_stream.cpp:118`） |
| 就绪等待 | `select(2)` | `select()`（首参忽略） | `connect_tcp` / `accept_tcp` 内部 |
| 端口复用 | `SO_REUSEADDR` | `SO_EXCLUSIVEADDRUSE`（安全） | `set_reuseaddr`（`:172`） |

### 2.1 返回/错误模型

- `socket()` 失败：Linux `-1` + `errno`；Windows `INVALID_SOCKET` + `WSAGetLastError()`。
- `send/recv` 失败：Linux `-1` + `errno`；Windows `SOCKET_ERROR`。
- **EINTR**：Linux 信号中断必须重试（`src/socket/socket_stream.cpp:42`）。
- **EAGAIN/EWOULDBLOCK**：超时或非阻塞；`connect` 的非阻塞路径把它当"进行中"。
- **SIGPIPE**：Linux 对已关闭连接 `send` 会杀进程；`s_send` 默认加 `MSG_NOSIGNAL`
  （`src/socket/socket.cpp:96`）。Windows 无此信号。
- 错误文本：`Csocket::error_text`（`:65`）只做 `errno`/Winsock code 格式化，不抛异常。

### 2.2 连接生命周期（`CnetStream::connect_tcp`）

1. `getaddrinfo(host, port, AF_UNSPEC, SOCK_STREAM, IPPROTO_TCP)`，逐个 candidate 尝试。
2. `socket` → `set_nonblocking(true)` → `connect`。
3. 若返回"进行中"：`select` 可写 + 超时；再 `getsockopt(SO_ERROR)` 确认。
4. 恢复阻塞、设置 `SO_RCVTIMEO/SO_SNDTIMEO`、`TCP_NODELAY`、记录 peer（`getpeername` +
   `getnameinfo`）。
5. 全部 candidate 失败才返回 -1；`freeaddrinfo` 每条路径都调用。

实现：`src/socket/socket_stream.cpp:118-190`。这样 DNS 与 connect 都不会无限阻塞；但
`getaddrinfo` 本身没有超时（系统解析器行为，需实测确认）。

### 2.3 读取契约（协议层依赖）

| 方法 | 0 | 1 | -1 |
| --- | --- | --- | --- |
| `send_all` | 全部写完 | — | 失败/超时 |
| `recv_some` | 读到 `got>0` | 对端有序关闭（`got=0`） | 错误/超时 |
| `recv_exact` | 读满 | 对端关闭 | 短读/错误 |
| `recv_line` | 得到一行（去 CRLF） | 对端关闭且无残留 | 超长/未终止/错误 |
| `recv_until_close` | 读到 EOF | — | 超限/错误 |

`recv_line` 把多读的字节放在 `pending_`；`recv_some`/`recv_exact` 会先消费 `pending_`
（`src/socket/socket_stream.cpp:350`），避免"按行读 header 后 body 丢字节"——这是实测中
chunked 解析失败后修掉的关键缺陷。

## 3. TLS 后端

### 3.1 Windows：SChannel

入口 `CtlsStream::connect`（`src/socket/socket_tls.cpp:727`）→ `schannel_connect`（`:125`）：

1. `AcquireCredentialsHandleA(UNISP_NAME_A, SECPKG_CRED_OUTBOUND, SCHANNEL_CRED)`；启用
   TLS 1.2 client（`SP_PROT_TLS1_2_CLIENT`），`SCH_USE_STRONG_CRYPTO`。
2. `InitializeSecurityContextA` 循环：`SEC_I_CONTINUE_NEEDED` 时读一个 TLS record 作为
   token 继续；`SEC_E_OK` 结束；`SEC_I_INCOMPLETE_CREDENTIALS` 明确报"不支持客户端证书"。
3. `QueryContextAttributes(SECPKG_ATTR_STREAM_SIZES)` 取 header/trailer/max message。
4. 发送：`EncryptMessage` → header+data+trailer 一次 `raw_send`。
5. 接收：先读 5 字节 record header，再读 body；`DecryptMessage` 用 **4 个 `SecBuffer`**
   （1 个 DATA + 3 个 EMPTY）——实测 2 个 buffer 会返回 `0x80090308`，4 个才正常。
6. `SECBUFFER_EXTRA`（一个 record 里多出的下一段）存入 `raw_pending`；握手阶段的 extra
   也保存，防止丢 post-handshake 数据（`:194-200`）。
7. `SEC_I_CONTEXT_EXPIRED` 当 EOF；`SEC_I_RENEGOTIATE` 明确不支。

证书验证：`verify=true` 时不加 `SCH_CRED_MANUAL_CRED_VALIDATION`，由 SChannel 校验证书链与
target name；`verify=false`（CLI `--insecure`）才加 manual validation。实测自签名证书在
verify=true 下返回 `0x80090325`（不受信任根），verify=false 可完成握手。

### 3.2 Linux：OpenSSL

`openssl_connect`（`src/socket/socket_tls.cpp:525`）：

1. `SSL_CTX_new(TLS_client_method())`。
2. `verify=true`：`SSL_CTX_set_verify(SSL_VERIFY_PEER)` + `SSL_CTX_set_default_verify_paths`；
   `verify=false`：`SSL_VERIFY_NONE`。
3. `SSL_set_fd` + `SSL_set_tlsext_host_name`（SNI）+ `X509_VERIFY_PARAM_set1_host`（hostname）。
4. `SSL_connect`；`SSL_get_verify_result` 必须 `X509_V_OK`。
5. `SSL_write`/`SSL_read`；`SSL_ERROR_ZERO_RETURN` 当 EOF。

编译开关：`-DIWANT_TLS_OPENSSL=1`，链接 `-lssl -lcrypto`。Linux 无 OpenSSL 头时用
`-DIWANT_TLS_OPENSSL=0` 走 `tls_none_connect`（`:664`）；**不会**自动降级明文。

### 3.3 无 TLS 后端

返回 -1，错误文本明确："TLS backend is not compiled in (Windows: -DIWANT_TLS_SCHANNEL=1;
Linux: -DIWANT_TLS_OPENSSL=1)"。这是有意的 fail-closed 行为。

## 4. 安全规则

1. **默认验证证书**；`--insecure` 必须显式给出，且只用于本地测试。
2. **不信任 PASV 返回的 IP**（FTP）：默认用控制连接 peer IP，`--trust-pasv-ip` 才信任
   （`src/ftp/ftp_client.cpp:239-247`），防止 FTP bounce。
3. **所有 `send` 前拒绝 CR/LF 注入**：HTTP header、FTP command、SMTP command/address。
4. **长度上限**：HTTP line 8 KiB、header 64 KiB、body 64 MiB；FTP reply 4 KiB/100 行；
   SMTP reply 4 KiB/100 行；TLS record 18,432 字节。
5. **超时必设**：`CnetStream` 默认 30 s；连接、收发都受 `SO_RCVTIMEO/SO_SNDTIMEO` 约束。
6. **失败不静默**：短读、短写、TLS 失败、证书失败全部返回 -1 并带 `err`。

## 5. 代码地图

| 文件:行 | 内容 |
| --- | --- |
| `src/socket/socket.h:61-90` | `Csocket` 低层 API、平台宏、`SOCKET` 类型 |
| `src/socket/socket.cpp:37-180` | WSA、socket 调用、超时、非阻塞、复用地址 |
| `src/socket/socket_stream.h:17-66` | `CnetStream` 字段与返回契约 |
| `src/socket/socket_stream.cpp:118` | `connect_tcp` |
| `src/socket/socket_stream.cpp:191` | `listen_tcp` |
| `src/socket/socket_stream.cpp:302` | `send_all` |
| `src/socket/socket_stream.cpp:350` | `recv_some`（先消费 `pending_`） |
| `src/socket/socket_stream.cpp:429` | `recv_line` |
| `src/socket/socket_stream.cpp:487` | `start_tls` |
| `src/socket/socket_tls.cpp:125` | `schannel_connect` |
| `src/socket/socket_tls.cpp:280` | `schannel_send` |
| `src/socket/socket_tls.cpp:352` | `schannel_recv`（4 buffer） |
| `src/socket/socket_tls.cpp:525` | `openssl_connect` |
| `src/socket/socket_tls.cpp:664` | 无 TLS 后端 |
| `src/socket/socket_util.cpp:44` | base64/trim/split/parse_int 等 |

## 6. 待确认/未实现

- Linux OpenSSL **运行时**未实测（只语法编译）；需要一台 Linux 机器跑
  `smoke.py` 的 HTTPS/FTP TLS/SMTP TLS 用例。
- 证书 pinning、mTLS（客户端证书）、OCSP/CRL 主动检查未实现。
- SChannel 的 target name 校验依赖系统行为；已用真实站点验证，但不同 Windows 版本
  的 TLS 1.3/密码套件策略需实测确认。
- `getaddrinfo` 无超时；系统 DNS 卡住时进程仍可能长时间阻塞。
- 服务端 TLS（AcceptSecurityContext / SSL_accept）未实现；`ChttpServer` 只做明文 HTTP。

## 7. 文献

| 编号 | 文献 | 用途 |
| --- | --- | --- |
| S67 | Linux man-pages `socket(2)`, <https://www.man7.org/linux/man-pages/man2/socket.2.html> | POSIX socket 语义/错误 |
| S68 | Winsock 2 reference, <https://learn.microsoft.com/windows/win32/winsock/winsock-functions> | Windows API 对照 |
| S69 | SChannel / SSPI, <https://learn.microsoft.com/windows/win32/secauthn/schannel> | TLS 后端 |
| S70 | OpenSSL 3 docs, <https://docs.openssl.org/3.0/> | Linux TLS 后端 |
| S71 | RFC 8446 TLS 1.3, <https://www.rfc-editor.org/rfc/rfc8446.txt> | 版本/record 语义 |
| S72 | RFC 5246 TLS 1.2, <https://www.rfc-editor.org/rfc/rfc5246.txt> | SChannel 默认 1.2 |
| S73 | RFC 8305 Happy Eyeballs, <https://www.rfc-editor.org/rfc/rfc8305.txt> | 多地址连接（未实现） |
