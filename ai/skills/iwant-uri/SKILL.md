---
name: iwant-uri
description: 在 iwant 里处理 URI/URL/RFC 3986 任务前加载。给出 src/uri 的 Curi 数据模型、parse/normalize/resolve 算法、百分号编码/解码、query 语义、9 条动作、已实测的 RFC 3986 §5.4 向量、安全偏差（%2E 保持编码）与验证命令。
---

# iwant-uri：RFC 3986 的落地规程

## 何时用我

- 要读/改 `src/uri/`（`Curi`、`CuriCodec`、`CuriQuery`、`Curl`）
- 要给 HTTP/FTP/SMTP 加 URL 解析、重定向、query 处理
- 要做 URL 规范化/比较/安全评审（开放重定向、编码绕过、userinfo 钓鱼）
- 要把 RFC 3986 的算法落到 C++11 而不是凭记忆切字符串

## 30 秒事实

| 事实 | 值 | 位置 |
| --- | --- | --- |
| 包 | 12 文件 / 1,633 行 | `src/uri/` |
| 命令对象 | `Curi`，9 动作 | `src/uri/uri.cpp`、`uri_action.i:9-27` |
| 数据模型 | 7 组件 + 6 个 `has_*` + valid/error | `src/uri/uri.h:25-41` |
| parse | `src/uri/uri.cpp:96` | 保留 undefined vs empty |
| normalize | `src/uri/uri.cpp:473` | case → dot → percent → default port |
| resolve | `src/uri/uri.cpp:531` | RFC §5.2.2 |
| codec | `src/uri/uri_codec.cpp:115` / `147` | 严格 `%HH` |
| 测试 | 40 条 §5.4 向量全过 | `ai/net-class/validation/smoke.py` |

## 五条铁律

1. **不要先 decode 整条 URI 再 parse**：`%2F` 会变 `/`，层级/签名全变。组件分治。
2. **不要先 decode 再删 dot**：`%2E%2E` 会变 `..`。先 `remove_dot_segments` 原始 path，
   再 percent normalize；path 的 `%2E` 保持编码（本库安全偏差）。
3. **保留 undefined vs empty**：`http://h`、`http://h/`、`http://h?`、`http://h#` 不同；
   用 `has_*`，不要用 `empty()`。
4. **scheme 只在合法前缀时切**：`./a:b` 是 path，不是 scheme `a`；IPv6 必须 `[...]`。
5. **query 不是 key=value**：RFC 3986 不规定；`CuriQuery` 才做 form 解析，`+` 默认不是空格。

## 常用 API

```cpp
Curi u;
u.parse("http://user:pass@example.com:8080/a/b?x=1#f");
u.valid; u.scheme; u.host; u.host_name(); u.port; u.path; u.query; u.fragment;
u.build();              // 按 has_* 重组
u.normalize();          // RFC §6.2
Curi out;
u.resolve(base, ref, out);   // RFC §5.2
CuriCodec::encode("a b/c", UriPart::query);
CuriCodec::decode("a%20b", out);
CuriQuery q; q.get("a=1&b=2", "b", values);
```

`host` 保留 `[::1]` 方括号；连接前用 `host_name()` 去掉（`src/uri/uri.cpp:361`）。

## CLI

```text
uri parse <uri>
uri build --scheme s --host h --path p [--query q] [--fragment f]
uri resolve <base> <ref>
uri normalize <uri>
uri encode <text> --component path|query|fragment|userinfo|host [--form]
uri decode <text> [--form]
uri query <uri> [key]
uri valid <uri>
```

验证：

```powershell
powershell -File ai/net-class/validation/build.ps1
python ai/net-class/validation/smoke.py
```

## 安全清单

- 拒绝控制字符/NUL/空格/坏 `%HH`；`valid=0` 时 CLI 退出 1。
- 不自动 decode reserved；`%2E` 保持；`%00` decode 可产出 NUL，调用方必须拒绝。
- userinfo 只用于 Basic auth；UI 不要把 `user@host` 当可信 host。
- 开放重定向：HTTP `fetch` 只跟随 http(s)，跨 origin 去 Authorization/Cookie
  （`src/http/http_client.cpp:245-249`）。
- IRI/IDNA 未实现；先转 UTF-8/IDNA 再 pct-encode。

## 改代码前

1. 先读 `doc/net-class/01-uri-rfc3986.md` 对应节。
2. 影响面：哪些动作/输出/退出码变？是否改变 `build()` 的往返？
3. 最小 diff + 回归：至少跑 40 条 §5.4 向量 + `uri build` + 非法字符用例。
4. 结论附 `src/uri/...:行号`；未实测写"需实测确认"。

## 参考

- [`doc/net-class/01-uri-rfc3986.md`](../../../doc/net-class/01-uri-rfc3986.md) 完整知识库
- [`ai/kb/32-uri-rfc3986.md`](../../kb/32-uri-rfc3986.md) 速查
- RFC 3986 <https://www.rfc-editor.org/rfc/rfc3986.txt>；IRI RFC 3987；IDNA RFC 5890
