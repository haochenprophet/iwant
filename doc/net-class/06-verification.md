# 06：net-class 验证与实测记录

> 环境：Windows 11 x64；Zig 0.17.1（`python -m ziglang`，clang 前端 + MinGW 头）；
> Python 3.12；OpenSSL CLI（只用于生成测试证书）。不是 MSVC、不是 Linux 实机。
>
> 结论：**Windows 构建 0 warning；36/36 本地端到端断言通过；Linux-musl 19 个 .o +
> OpenSSL 语法检查通过**。Linux 运行时未验证，标"需实测确认"。

## 1. 门禁命令

```powershell
# 1) 编译真实 src/{socket,uri,http,ftp,smtp} + 最小 Object stub
powershell -File ai/net-class/validation/build.ps1

# 2) 端到端（HTTP/HTTPS/FTP/SMTP/URI）
python ai/net-class/validation/smoke.py

# 3) Linux 目标编译（不链接）
powershell -File ai/net-class/validation/linux.ps1

# 4) 真实 src/object/object.h 编译（不用 stub）
powershell -File ai/net-class/validation/real-object.ps1

# 5) 动作表静态检查（BITn/锚点/命令词唯一/HELP）
python ai/net-class/validation/actions_check.py
```

实测输出：

```text
[build] ok: ai/net-class/validation/net_class_test.exe
SMOKE pass=36 fail=0
linux compile ok: 19 files + OpenSSL syntax check
real-object compile ok: 19 files, 0 warning
actions_check=ok packages=4
```

## 2. 断言清单（36）

### URI（12）

`parse` scheme/host/port/query/fragment；`normalize` 大小写/默认端口/dot/`%7E`；
`encode` query；`decode`；`query` 取值；`build` 六组件；`valid` 非法空格；RFC 3986 §5.4
40 条 normal/abnormal 向量。

### HTTP（10）

GET root；include header 无 `\r\r\n`；chunked；POST echo；`--fail 404` 退出 1；HEAD；
302 跟随；`--output`；静态文件；`/../` 穿越拒绝；header/body 二进制输出。

### HTTPS（2）

自签名 + `--insecure` 成功；默认 verify 拒绝。

### FTP（6）

`list`、`get`、`put`、`pwd`、`mkdir`、`AUTH TLS` 后 list。

### SMTP（6）

send（两个 RCPT + 点填充）、AUTH PLAIN、STARTTLS、SMTPS 隐式 TLS、VRFY。

## 3. 测试夹具

`ai/net-class/validation/servers.py` 提供三个本地服务器：

| 模式 | 能力 | 用途 |
| --- | --- | --- |
| `ftp` | USER/PASS/TYPE/PWD/CWD/EPSV/PASV/LIST/NLST/RETR/STOR/DELE/MKD/RMD/SIZE/QUIT；可选 AUTH TLS | FTP 客户端 |
| `smtp` | EHLO/HELO/AUTH PLAIN/LOGIN/STARTTLS/MAIL/RCPT/DATA/RSET/VRFY/QUIT；可选隐式 TLS | SMTP 客户端 |
| `https` | Python `SimpleHTTPRequestHandler` + `ssl` | HTTPS 客户端 |

`servers.py` 是测试夹具，**不是生产服务器**：无并发/权限/沙箱/完整 RFC 覆盖；不要暴露到
公网。HTTP 服务端用 C++ 的 `http serve`（`src/http/http_server.cpp:307`）。

## 4. 缺陷记录（本轮实际踩到并修掉）

| 现象 | 根因 | 修复 | 证据 |
| --- | --- | --- | --- |
| HTTP 输出每行 `\r\r\n` | Windows stdout 文本模式把 `\n` 翻成 `\r\n`，而代码已经写了 `\r\n` | `deal_cmd` 里 `_setmode(stdout, O_BINARY)` | `src/http/http.cpp:474-477` |
| chunked 读 body 报 `short chunk` | `recv_line` 把多读字节留在 `pending_`，`recv_exact` 没消费它 | `recv_some` 优先消费 `pending_`；`fill_pending` 只给 `recv_line` 用 | `src/socket/socket_stream.cpp:350`、`:429` |
| SChannel 解密返回 `0x80090308` | `DecryptMessage` 只给 2 个 `SecBuffer` | 改为 4 个（1 DATA + 3 EMPTY） | `src/socket/socket_tls.cpp:419` |
| TLS 握手后首个响应解密失败 | 握手 `InitializeSecurityContext` 的 `SECBUFFER_EXTRA` 被丢弃 | 保存到 `raw_pending`，后续 record 先消费 | `src/socket/socket_tls.cpp:194-200` |
| TLS 收发无限递归/栈溢出 | TLS 层用 `send_all/recv_exact`，它们又走 TLS | TLS 记录层改用 `raw_send/raw_recv` | `src/socket/socket_tls.cpp:280`、`:352` |
| FTP/SMTP 所有命令误判失败 | `read_reply` 返回 3 位 code，调用方用 `0 !=` 判断 | `read_reply/command` 统一 0/-1，code 放 out 参数 | `src/ftp/ftp_client.cpp:86`、`src/smtp/smtp_client.cpp:74` |
| URI 空引用无法测试 | CLI 用 `empty()` 判"是否提供参数" | 用 `text_seen/ref_seen` 区分缺参与空串 | `src/uri/uri.cpp:816` |

这些是"静态读代码看不出、跑端到端才暴露"的问题；修复后都已纳入 smoke 断言。

## 5. 仍未验证 / 已知限制

- **Linux 运行时**：OpenSSL 后端只做 `-c` 语法编译（stub 头）；没有 Linux 机器验证
  `SSL_connect`/证书/`SSL_read`。需实测确认。
- **MSVC**：本机无 MSVC；Zig 用 MinGW 头。`socklen_t` 在 MSVC 下的定义已加保护，但未编译。
- **服务端 TLS**：`ChttpServer` 只有明文 HTTP；`AcceptSecurityContext`/`SSL_accept` 未实现。
- **HTTP 高级特性**：HTTP/2/3、WebSocket、代理 CONNECT、gzip/br、cookie jar、Range 未实现。
- **FTP 数据 TLS**：`PROT P` 未实现；AUTH TLS 只保护控制通道。
- **SMTP**：MIME multipart/附件、DKIM、DSN、SMTPUTF8、BDAT 未实现。
- **URI**：IRI/IDNA 未实现；`%2E` 保持编码是有意安全偏差。
- 测试服务器不校验真实账号/权限；FTP `PASV` 默认不使用服务器返回 IP，但真实服务器若
  只接受其返回 IP 可能需要 `--trust-pasv-ip`（安全权衡）。

## 6. 复跑与排障

1. 先跑 `build.ps1`；若 `ziglang` 未装，脚本会尝试 pip 安装到
   `ai/file-class/tools/deps`（该目录被 `.gitignore` 忽略）。
2. smoke 失败先看 stderr；服务器日志在 `%TEMP%\iwant-*`。
3. 端口冲突：所有本地服务器绑定 `127.0.0.1:0`，由 OS 选端口；不需要固定端口。
4. HTTPS 证书：smoke 用本机 `openssl` 生成 1 天自签名证书；没有 openssl 时 HTTPS 组会
   显式失败（不会静默跳过）。
5. Linux 编译只验证语法/头文件；真正链接需要 `-lssl -lcrypto` 与 Linux 上的 OpenSSL 开发包。

## 7. 与仓库门禁的关系

本套件是**新包自己的门禁**，不替代 `file` 包的
`ai/file-class/validation/*.ps1`、`python ai/file-class/tools/kb_check.py check` 或
`doc/file/file-class/demo/test_file.bat`。改动 `src/file` 时仍按 AGENTS.md §5 跑原门禁。
