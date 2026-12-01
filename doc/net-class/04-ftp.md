# 04：FTP 客户端（RFC 959 / 1738 / 4217）

> 规范基准：RFC 959 FTP [S78]、RFC 1738 FTP URL [S64]、RFC 4217 FTP over TLS [S79]。
> 本机实测：本地 Python FTP 测试服务器；明文 + `AUTH TLS` 控制通道；数据通道明文。
> 真实公网 FTP、FTPS 数据通道、IPv6-only 服务器需实测确认。

## 1. 协议模型

FTP 是**双连接**协议：

```text
control: client ── TCP ── server:21     (命令/3 位数字应答，长连接)
data   : client ── TCP ── server:port   (LIST/RETR/STOR 的实际字节)
```

控制连接命令格式 `COMMAND [SP arg] CRLF`；应答是 `3DIGIT [SP text] CRLF`，多行以
`123-` 开头、以 `123 ` 结束。数据连接由 `PASV`（IPv4）或 `EPSV`（IPv4/IPv6）协商端口。

URL（RFC 1738 + 常见扩展）：

```text
ftp://[user[:pass]@]host[:port]/path[;type=a|i]
ftps://host[:port]/path          # 隐式 TLS（本库约定，端口 990）
```

## 2. 客户端实现

`CftpClient`（`src/ftp/ftp_client.h:14-54`）持有 `CnetStream ctrl`，不拥有全局状态。

### 2.1 连接与登录

`connect`（`src/ftp/ftp_client.cpp:149`）：

1. `CnetStream::connect_tcp(host, port, timeout)`；记录控制 peer IP。
2. `ftps` 隐式 TLS：先 `start_tls` 再读 220 greeting；`ftp` 明文直接读 greeting。
3. 若 `--tls`：发 `AUTH TLS`，期望 234，再 `start_tls`；之后不重新 greeting。
4. greeting 允许 120（稍后 220）或 220；其他报错。

`login`（`:188`）：默认 `anonymous` / `anonymous@`；`USER` 后若 331 再 `PASS`；接受
230/202；最后 `TYPE I`（二进制）。URL 里的 `;type=a` 会在 `Cftp::open_session` 里识别，
登录后补发 `TYPE A`（`src/ftp/ftp.cpp:111-115`）。

### 2.2 应答解析

`CftpReply::parse_line`（`src/ftp/ftp_reply.cpp:33`）要求前 3 位数字；`CftpClient::read_reply`
（`:86`）处理多行：

- 首行 `3DIGIT-` → 进入多行模式；
- 读到 `3DIGIT `（同 code + 空格）结束；
- 上限 100 行 / 64 KiB；
- 失败返回 -1（`command` 同样返回 0/-1，不把 code 当状态码）。

### 2.3 数据连接

`open_data`（`:220`）：

1. 先 `EPSV`，期望 229，解析 `(|||port|)`；host 用**控制连接 peer IP**。
2. EPSV 失败则 `PASV`，期望 227，解析 6 个逗号分隔数字；
   **默认忽略 PASV 返回的 host**（防 FTP bounce），`--trust-pasv-ip` 才使用
   （`:239-247`）。
3. `connect_tcp(host, port)`。

### 2.4 传输

- `list`（`:269`）：打开 data → 发 `LIST`/`NLST` → 读 150/125 → 读到 data EOF →
  读 226/250；返回文本。
- `retr`（`:290`）：打开 data → `RETR` → 150 → 数据流写本地文件 → 关闭 data →
  读 226；短读/本地写失败都返回 -1。
- `stor`（`:332`）：打开本地文件 → 打开 data → `STOR` → 150 → 流式发送 →
  `shutdown_write` → 读 226。
- `dele/mkd/rmd/cwd/pwd/quote`（`:367-427`）：单命令 + 2xx 检查；`pwd` 去掉 257 的引号。

所有命令在 `command` 里拒绝 CR/LF（`:137`），防止命令注入。

## 3. CLI

```text
ftp list <ftp-url> [--tls] [--timeout ms] [--trust-pasv-ip]
ftp get <ftp-url> [local_file] [--tls] ...
ftp put <ftp-url> <local_file> [--tls] ...
ftp delete <ftp-url> | mkdir | rmdir | pwd | cd
ftp quote <ftp-url> <command> [--tls]
ftp help
```

通用选项：`--user u`、`--pass p`（覆盖 URL userinfo）、`--insecure`（TLS 不验证证书）、
`--timeout ms`、`--tls`（仅 `ftp://`，发 `AUTH TLS`）。

输出：

- `list` 把服务器返回的文本原样写 stdout；
- `get` 默认本地文件名 = URL path 最后一段（空则 `download.bin`），打印 `saved=...`；
- `put` 打印 `stored=... remote=...`；
- `pwd/cd` 打印 `pwd=...`；
- 失败写 stderr、退出 1。

## 4. 安全清单

| 风险 | 措施 | 证据 |
| --- | --- | --- |
| FTP bounce | 默认不用 PASV 返回 IP；用控制 peer IP | `ftp_client.cpp:239-247` |
| 命令注入 | 所有命令拒绝 CR/LF | `ftp_client.cpp:137` |
| 恶意长应答 | 单行 4 KiB、多行 100 行/64 KiB | `ftp_client.cpp:86-130` |
| 无限传输 | socket 超时；body 上限 16 MiB（list） | `ftp_client.cpp:269`、`socket.cpp:149` |
| TLS 降级 | `ftps`/`--tls` 失败即报错，不回落明文 | `ftp_client.cpp:161-184` |
| 证书 | 默认验证；`--insecure` 显式关闭 | `ftp_client.cpp:149-184` |
| 路径 | URL path pct-decode；`;type=` 解析后移除 | `ftp.cpp:93-101` |

**未实现**：数据通道 TLS（`PBSZ 0` + `PROT P`）、客户端证书、目录递归、断点续传、
`MLSD/MLST`、`SIZE`/`REST` 的 CLI、代理、IPv6-only 的 PASV 回退（EPSV 已支持）。

## 5. 实测

`ai/net-class/validation/smoke.py` 的 FTP 组（本地 `servers.py ftp`）：

- `list` 看到 `hello.txt`；
- `get` 下载内容一致；
- `put` 上传后服务器文件存在；
- `pwd` 返回 `/`；
- `mkdir` 创建目录；
- `--tls --insecure` 下 `AUTH TLS` 后 `list` 成功（控制通道 TLS，数据通道明文）。

## 6. 代码地图

| 文件:行 | 内容 |
| --- | --- |
| `src/ftp/ftp.h:13-63` | `Cftp` 命令对象 |
| `src/ftp/ftp_action.i:6-22` | 10 动作 + 锚点 |
| `src/ftp/ftp_reply.cpp:33` | 3 位应答解析 |
| `src/ftp/ftp_client.cpp:86` | 多行应答 |
| `src/ftp/ftp_client.cpp:149` | 连接/隐式/显式 TLS |
| `src/ftp/ftp_client.cpp:188` | 登录 |
| `src/ftp/ftp_client.cpp:220` | PASV/EPSV |
| `src/ftp/ftp_client.cpp:269` | LIST |
| `src/ftp/ftp_client.cpp:290` | RETR |
| `src/ftp/ftp_client.cpp:332` | STOR |
| `src/ftp/ftp.cpp:51` | URL → session |
| `src/ftp/ftp.cpp:423` | 六步 `deal_cmd` |

## 7. 文献

| 编号 | 文献 | 用途 |
| --- | --- | --- |
| S78 | RFC 959 FTP, <https://www.rfc-editor.org/rfc/rfc959.txt> | 命令/应答/数据连接 |
| S64 | RFC 1738, <https://www.rfc-editor.org/rfc/rfc1738.txt> | FTP URL 语法 |
| S79 | RFC 4217 FTP over TLS, <https://www.rfc-editor.org/rfc/rfc4217.txt> | AUTH TLS/PBSZ/PROT |
| S80 | RFC 2428 EPSV/EPRT, <https://www.rfc-editor.org/rfc/rfc2428.txt> | IPv6/EPSV |
