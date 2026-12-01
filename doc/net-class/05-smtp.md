# 05：SMTP 客户端（RFC 5321 / 5322 / 2047 / 1870 / 4954 / 3207）

> 规范基准：RFC 5321 SMTP [S81]、RFC 5322 Internet Message [S82]、RFC 2047 encoded-word
> [S83]、RFC 1870 SIZE [S84]、RFC 4954 AUTH [S85]、RFC 3207 STARTTLS [S86]。
> 本机实测：本地 Python SMTP 测试服务器；明文、AUTH PLAIN、STARTTLS、SMTPS 隐式 TLS 全通过。
> 真实公网 SMTP、附件/MIME multipart、DKIM 需实测确认。

## 1. 会话状态机

```text
connect ── 220 greeting
   │
   ├─ EHLO host ── 250-... capabilities (SIZE/8BITMIME/AUTH/STARTTLS)
   │     └─ 失败 → HELO host ── 250
   ├─ [STARTTLS] ── 220 → TLS handshake → EHLO again
   ├─ [AUTH PLAIN/LOGIN] ── 235
   ├─ MAIL FROM:<from> [SIZE=n] ── 250
   ├─ RCPT TO:<rcpt> ── 250/251（可多个；至少一个成功）
   ├─ DATA ── 354
   │     ├─ message（CRLF，行首 "." 双写）
   │     └─ "." CRLF ── 250
   └─ QUIT ── 221
```

`CsmtpClient`（`src/smtp/smtp_client.h:12-46`）按上述顺序执行；`send()`（`:267`）负责
EHLO/HELO、SIZE 检查、MAIL/RCPT/DATA；`starttls()`（`:187`）与 `auth()`（`:194`）由命令层
在 `send()` 之前调用（因为 STARTTLS 后必须重新 EHLO）。

## 2. 消息构造（RFC 5322）

`CsmtpMessage`（`src/smtp/smtp_message.h:13-40`）字段：`from`、`to` 列表、`subject`、`body`、
自定义 headers。`build()`（`src/smtp/smtp_message.cpp:165`）输出：

```text
Date: Tue, 01 Dec 2026 15:31:53 +0000
From: <a@example.com>
To: <b@example.com>, <c@example.com>
Subject: hello
Message-ID: <token@iwant.local>
MIME-Version: 1.0
Content-Type: text/plain; charset=UTF-8
Content-Transfer-Encoding: 8bit | base64

body...
```

规则：

- **CRLF 归一**：`normalize_crlf`（`:94`）把裸 `\n`/`\r` 统一成 CRLF；SMTP DATA 必须是 CRLF。
- **8BITMIME**：服务器 EHLO 广告 8BITMIME 时用 `8bit`；否则 base64 编码并设
  `Content-Transfer-Encoding: base64`（`src/smtp/smtp_client.cpp:285-287`）。
- **行长度**：8bit 模式下任一行 >998 字节则自动退回 base64；base64 每 76 字符折行。
- **Subject**：全 ASCII 直接输出；含非 ASCII 用 RFC 2047 `=?UTF-8?B?...?=`（`:127`）。
- **地址**：`valid_address`（`:62`）拒绝 CR/LF/空格/尖括号/控制字符；必须有 `@`（或
  `postmaster`）；长度 ≤320。
- **header 注入**：自定义 header 名必须是 token，值不能含 CR/LF/NUL（`:14-59`、`:204-210`）。
- **Message-ID**：`<random@iwant.local>`；不是全局唯一邮件网关级 ID，生产可替换。

## 3. DATA 与点填充

`CsmtpClient::data`（`src/smtp/smtp_client.cpp:232`）：

1. 消息已 CRLF 归一；
2. 逐行扫描，行首 `.` 前加一个 `.`（点填充）；
3. 确保最后 CRLF；
4. 发送 `.\r\n` 结束；
5. 期待 250，否则报错并 `RSET`。

服务器端（测试用）会去掉一个前导点；smoke 断言保存的 `.eml` 中恢复为 `.dot`。

## 4. AUTH 与 TLS

- **AUTH PLAIN**：`AUTH PLAIN base64("\0user\0pass")`，期望 235。
- **AUTH LOGIN**：`AUTH LOGIN` → 334 → base64(user) → 334 → base64(pass) → 235。
- 优先 PLAIN；服务器只广告 LOGIN 时用 LOGIN；未广告 AUTH 且给了账号则报错。
- **STARTTLS**（RFC 3207）：EHLO 广告 STARTTLS 时，命令层可 `--starttls`；收到 220 后
  `CnetStream::start_tls`，成功后重新 EHLO。
- **SMTPS**：`smtps://` 约定隐式 TLS，连接后先握手再读 greeting（`src/smtp/smtp.cpp:104-110`）。
- 证书验证默认开启；`--insecure` 显式关闭。无 TLS 后端时 `start_tls` 返回明确错误，
  不会明文继续。

## 5. CLI

```text
smtp send <smtp-url> --from a@x --to b@y[,c@z] [--subject s] [--body b|--file f|--body -]
          [--header 'K: V'] [--user u --pass p] [--starttls] [--insecure] [--timeout ms]
smtp verify <smtp-url> <address> [...]
smtp help
```

- `<smtp-url>`：`smtp://host:port`（默认 25）或 `smtps://host:port`（默认 465）；
  URL userinfo 可作为账号（`--user/--pass` 覆盖）。
- `--to` 可重复，也可用逗号/分号分隔；每个地址单独 `RCPT TO`。
- `--body -` 从 stdin 读，最多 16 MiB；`--file` 读二进制。
- 成功打印 `smtp=OK server=... accepted=N bytes=N`；失败 stderr + 退出 1。

## 6. 安全清单

| 风险 | 措施 | 证据 |
| --- | --- | --- |
| header 注入 | 自定义 header token + 值禁 CR/LF | `smtp_message.cpp:238-247` |
| envelope 注入 | 地址/命令禁 CR/LF；`MAIL/RCPT` 用 `<>` | `smtp_client.cpp:121`、`:303-314` |
| 明文凭据 | STARTTLS/SMTPS 可选；默认证书验证 | `smtp_client.cpp:144-192` |
| 证书降级 | `--insecure` 显式；TLS 失败不回落 | `socket_tls.cpp:664` |
| 超大消息 | SIZE 广告时检查；body 16 MiB 上限 | `smtp_client.cpp:290-300`、`smtp.cpp:160` |
| 点填充 | DATA 行首 `.` 双写 | `smtp_client.cpp:232-260` |
| 开放中继 | 本库只有客户端，不提供服务器 | — |

**未实现**：MIME multipart/附件、DKIM/SPF/DMARC、DSN、SMTPUTF8（RFC 6531）、
CHUNKING/BDAT（RFC 3030）、PIPELINING 批量优化、8BITMIME 之外的 BINARYMIME、
S/MIME/PGP、退信解析。AUTH 仅 PLAIN/LOGIN，不支持 CRAM-MD5/OAUTH/XOAUTH2。

## 7. 实测

`ai/net-class/validation/smoke.py` 的 SMTP 组：

- 明文 send，两个 RCPT，`.dot` 点填充；
- AUTH PLAIN；
- STARTTLS（自签名 + `--insecure`）；
- SMTPS 隐式 TLS；
- VRFY。

## 8. 代码地图

| 文件:行 | 内容 |
| --- | --- |
| `src/smtp/smtp.h:14-62` | `Csmtp` 命令对象 |
| `src/smtp/smtp_action.i:6-13` | 3 动作 + 锚点 |
| `src/smtp/smtp_message.cpp:94` | CRLF 归一 |
| `src/smtp/smtp_message.cpp:127` | RFC 2047 subject |
| `src/smtp/smtp_message.cpp:165` | 消息组装 |
| `src/smtp/smtp_client.cpp:74` | 多行应答 |
| `src/smtp/smtp_client.cpp:144` | 连接/隐式 TLS |
| `src/smtp/smtp_client.cpp:164` | EHLO/capabilities |
| `src/smtp/smtp_client.cpp:187` | STARTTLS |
| `src/smtp/smtp_client.cpp:194` | AUTH |
| `src/smtp/smtp_client.cpp:267` | 会话 |
| `src/smtp/smtp_client.cpp:232` | DATA/点填充 |
| `src/smtp/smtp.cpp:78` | URL → session |
| `src/smtp/smtp.cpp:380` | 六步 `deal_cmd` |

## 9. 文献

| 编号 | 文献 | 用途 |
| --- | --- | --- |
| S81 | RFC 5321 SMTP, <https://www.rfc-editor.org/rfc/rfc5321.txt> | 命令/应答/DATA |
| S82 | RFC 5322 Internet Message, <https://www.rfc-editor.org/rfc/rfc5322.txt> | 消息头/日期/地址 |
| S83 | RFC 2047, <https://www.rfc-editor.org/rfc/rfc2047.txt> | Subject encoded-word |
| S84 | RFC 1870 SIZE, <https://www.rfc-editor.org/rfc/rfc1870.txt> | SIZE 扩展 |
| S85 | RFC 4954 AUTH, <https://www.rfc-editor.org/rfc/rfc4954.txt> | PLAIN/LOGIN |
| S86 | RFC 3207 STARTTLS, <https://www.rfc-editor.org/rfc/rfc3207.txt> | 升级 TLS |
| S87 | RFC 6531 SMTPUTF8, <https://www.rfc-editor.org/rfc/rfc6531.txt> | 未实现边界 |
