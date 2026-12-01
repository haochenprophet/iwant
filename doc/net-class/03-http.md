# 03：HTTP/1.1 客户端与服务端

> 规范基准：RFC 9110（HTTP Semantics）[S65]、RFC 9112（HTTP/1.1）[S74]、
> RFC 7231（重定向/方法语义）[S75]、RFC 7230（消息语法/分块）[S76]。
> 本机实测：Windows SChannel + 本地 HTTP/HTTPS；HTTP/2/3、代理、压缩未实现。

## 1. 消息模型

```text
HTTP-message = start-line CRLF *( field-line CRLF ) CRLF [ message-body ]
request-line = method SP request-target SP HTTP-version
status-line  = HTTP-version SP 3DIGIT SP reason-phrase
field-line   = field-name ":" OWS field-value OWS
```

`ChttpMessage`（`src/http/http_message.h:24-62`）用 `type` 区分 request/response，保留：
`method/target/version`、`status/reason`、有序且可重复的 `headers`、`body`、`chunked`。
header 查找大小写不敏感（`header()` `src/http/http_message.cpp:126`），但发送时保留原大小写。

关键规则：

- **undefined vs empty**：没有 header 与 header 值为空不同；用 `has_header` 判断。
- **重复 header**：`header_values()` 保序返回；`Content-Length` 重复但值不同判非法
  （`src/http/http_message.cpp:198`），防止 request smuggling。
- **禁止 CR/LF/NUL**：header 名必须是 token，值不能含 CR/LF/NUL/CTL（`:81-99`）；
  `add_header` 拒绝并返回 -1（`:101`）。
- **序列化**：`serialize_head()` 只输出 start-line + 合法 headers + 空行（`:251`）。

## 2. Parser

`ChttpParser`（`src/http/http_parser.cpp`）分四层：

1. `parse_start_line`（`:69`）：response 以 `HTTP/` 开头，status 必须 3 位数字；
   request 校验 method token、target 非空、version 形如 `HTTP/x.y`。
2. `read_head`（`:202`）：逐行 `recv_line`，限制单行 8 KiB、header 总量 64 KiB、header 数
   200；**拒绝 obs-fold**（以空格/tab 开头的续行）——这是防 smuggling 的硬规则。
3. `parse_chunked`/`read_chunked`（`:298`）：chunk-size 十六进制、可选 `;extension`；
   限制 body 64 MiB；chunk 后必须 CRLF；zero chunk 后读 trailer 到空行。
4. `read_message`（`:381`）：按 RFC 9112 §6 决定 body：
   - HEAD / 1xx / 204 / 304 → 无 body；
   - `Transfer-Encoding: chunked` → chunked 解码；若同时有 `Content-Length` → 直接报错；
   - 有 `Content-Length` → 精确读取；
   - 无长度 response → 读到连接关闭（客户端默认发 `Connection: close`）；
   - 无长度 request → 无 body。

`read_head` 用 `CnetStream::recv_line`，多读的字节留在 `pending_`，body 读取会先消费它
（`src/socket/socket_stream.cpp:350`）。这是 chunked 正确性的关键。

## 3. Client

`ChttpClient::fetch_once`（`src/http/http_client.cpp:64`）：

1. `Curi` 解析 URL；只接受 `http`/`https`（`:92`）；host 不能为空；端口默认 80/443。
2. 构造 request：`Host`（IPv6 保留方括号，非默认端口带 `:port`）、`User-Agent`、
   `Accept: */*`、`Connection: close`；body 非空或 POST/PUT/PATCH 时写 `Content-Length`；
   `Transfer-Encoding` 请求直接拒绝（不支持 chunked 上传）。
3. 若 URL 有 userinfo 且没有自定义 `Authorization`，生成 `Basic base64(userinfo)`。
4. `CnetStream::connect_tcp`；https 则 `start_tls(host, !insecure)`。
5. 发送 head + body；`read_message` 循环跳过 100/103 等 1xx。
6. 返回 0 表示"传输+解析成功"，HTTP status 不参与返回码；是否把 4xx/5xx 当失败由命令层
   `--fail` 决定。这是仓库"结果值不当状态码"的延伸。

`ChttpClient::fetch`（`:195`）处理 301/302/303/307/308：

- 最多 10 跳（可 `--max-redirects` 0..20）；
- `Location` 用 `Curi::resolve` 解析相对引用；
- 跨 origin 删除 `Authorization`/`Cookie`；
- 303、以及 301/302 的 POST → 改 GET 并清 body；
- 307/308 保留 method/body；
- 不跟随 `ftp:` 等非 http(s) Location（下一跳 `fetch_once` 会报错）。

## 4. Server

`ChttpServer`（`src/http/http_server.cpp`）是**测试/静态文件服务器**，不是生产服务器：

- `serve()`（`:307`）单线程 accept 循环，`--once` 只处理一个请求；
- `handle()`（`:159`）支持 GET/HEAD/POST；
- 内置测试端点：
  - `/` → `iwant http server\n`
  - `/echo` → 回显请求 body
  - `/status/<code>` → 指定 status
  - `/redirect?to=<loc>` → 302 + Location
  - `/chunked` → 分块响应
- 指定 `doc_root` 时提供静态文件：GET/HEAD，拒绝含 `..`/`\`/NUL 的路径，限制 16 MiB，
  MIME 表在 `mime_type()`（`:80`）；
- 响应统一 `Date`、`Server`、`Connection: close`、`Content-Length` 或
  `Transfer-Encoding: chunked`。

**限制**：没有 keep-alive、并发、TLS 服务端、Range、条件请求、目录列表、压缩；
路径只做字符串级 `..` 拒绝，未做 `realpath` 前缀校验，符号链接可能逃逸——生产环境不要用。

## 5. CLI

```text
http get <url> [--output f] [--header 'K: V'] [--timeout ms] [--insecure] [--include] [--fail]
http head <url> ...
http post <url> <body> [--content-type t] ...
http put <url> <body> ...
http delete <url> ...
http request <method> <url> [--data body] ...
http serve [doc_root] [--port n] [--bind host] [--once]
http parse <raw_file>
http help
```

通用选项：`--max-redirects n`、`--user user:pass`、`--verbose`、`--silent`（继承 `Object`）。

输出/退出码：

- 默认 body 写 stdout（Windows 下 `deal_cmd` 先把 stdout 设为 binary，避免 CRLF 翻译）；
- `--include` 先写 status line + headers；`head` 只写 headers；
- `--output` 写文件并打印 `saved=... status=... bytes=...`；
- `--fail` 时 status ≥400 返回 1；
- 传输/解析/TLS 失败返回 1，错误写 stderr；
- 成功恒 0。

## 6. 安全清单

| 风险 | 措施 | 证据 |
| --- | --- | --- |
| request smuggling | 拒绝 TE+CL、重复冲突 CL、obs-fold | `http_parser.cpp:381`、`http_message.cpp:198` |
| header/response splitting | header 名 token、值禁 CR/LF | `http_message.cpp:81-99` |
| 恶意大包 | line/header/body 上限 | `http_def.h`、`http_parser.cpp:202` |
| 重定向泄漏凭据 | 跨 origin 去 Authorization/Cookie | `http_client.cpp:245-249` |
| TLS 降级 | https 必须 `start_tls` 成功；无 TLS 后端报错 | `http_client.cpp:163`、`socket_tls.cpp:664` |
| 证书 | 默认验证；`--insecure` 显式关闭 | `http_client.cpp:151` |
| 静态文件穿越 | 拒 `..`/`\`/NUL；仅 GET/HEAD | `http_server.cpp:264-265` |
| 明文传输 | http 默认明文，敏感场景必须 https | CLI 语义 |

未做：CSP/同源策略、cookie jar、HSTS、代理认证、内容解压（gzip/br）、HTTP/2/3。

## 7. 实测

`ai/net-class/validation/smoke.py` 的 HTTP 组：

- GET root、header CRLF（无 `\r\r\n`）、chunked、POST echo、`--fail 404`、HEAD、
  302 跟随、`--output` 文件、静态文件、`/../` 穿越拒绝；
- HTTPS：自签名 `--insecure` 成功；默认 verify 拒绝；
- 真实站点 `https://example.com` 手工验证 SChannel 系统 CA 通过（需实测确认不同网络）。

## 8. 代码地图

| 文件:行 | 内容 |
| --- | --- |
| `src/http/http.h:21-67` | `Chttp` 命令对象字段/动作 |
| `src/http/http_action.i:6-21` | 8 动作 + 锚点 |
| `src/http/http_message.h:24-62` | 消息模型 |
| `src/http/http_message.cpp:101` | `add_header` 注入防线 |
| `src/http/http_parser.cpp:381` | body framing |
| `src/http/http_client.cpp:64` | 单次事务 |
| `src/http/http_client.cpp:195` | 重定向 |
| `src/http/http_server.cpp:159` | 请求处理 |
| `src/http/http_server.cpp:307` | accept 循环 |
| `src/http/http.cpp:105` | CLI → client |
| `src/http/http.cpp:469` | 六步 `deal_cmd` |

## 9. 文献

| 编号 | 文献 | 用途 |
| --- | --- | --- |
| S65 | RFC 9110 HTTP Semantics, <https://www.rfc-editor.org/rfc/rfc9110.txt> | 方法/状态/header 语义 |
| S74 | RFC 9112 HTTP/1.1, <https://www.rfc-editor.org/rfc/rfc9112.txt> | 消息 framing/chunked |
| S75 | RFC 7231, <https://www.rfc-editor.org/rfc/rfc7231.txt> | 重定向/方法 |
| S76 | RFC 7230, <https://www.rfc-editor.org/rfc/rfc7230.txt> | 旧版消息语法（兼容参考） |
| S77 | RFC 6265 Cookies, <https://www.rfc-editor.org/rfc/rfc6265.txt> | 未实现的 cookie 语义 |
