# 163 — P166：export-bundle + http(s)/ftp clone（复用 uri/http/ftp 包）

> 轮次：P166（用户指示：基于 uri-coding 的 http/uri/ftp 能力开发 init / http clone / ftp clone）｜写域：本文、`src/code/code_vcs_transport.h/.cpp`（新 worker）、构建清单/门禁、README/状态计数｜状态：冻结于 smoke 638/638 + transport 19/19

## 1. 目标与结论

在 code 版本库中补上 **网络 clone**：

| 功能 | 状态 |
| --- | --- |
| `vcs init` | 已存在（P106，`init [--bare] [dir]`）；transport clone 复用 `code_vcs_init_bare_repo` 创建目标仓库 |
| `vcs clone <url> <dir>`（http/https） | **完成**：静态 bundle + MANIFEST，19 项 e2e 检查全过 |
| `vcs clone <url> <dir>`（ftp） | **完成**：同一 bundle 协议，被动模式 FTP |
| `vcs export-bundle <dir>` | **完成**：把仓库导出为可静态托管的目录（MANIFEST 为唯一"目录列表"） |

## 2. 协议（复用现有本地 clone 协议）

```
远程仓库 --vcs export-bundle--> <dir>/MANIFEST + HEAD/config/packed-refs/refs/**/objects/**
                                  |
   http(s) GET 或 ftp RETR        v
        客户端 --下载到临时 .code--> 交给本地 clone 协议（对象/reference/HEAD/工作区）
                                  |
                        目标仓库 + remote.origin.url=<url>
```

- `MANIFEST`：每行一个仓库相对路径；客户端校验（禁绝对路径、盘符、反斜杠、`.`/`..` 组件），防目录穿越。
- 下载目录是 `<target>.vcsclone-tmp/.code`；成功后调用 `Ccode_vcs_remote::cmd_clone`（P118/P132 的本地协议）完成对象拷贝（含 pack 解码）、refs/HEAD、工作区物化与 index 重写，然后写入 `remote.origin.url` 并清理临时目录。
- 网络本体复用 `src/uri`、`src/http`、`src/ftp`、`src/socket`（真实 DNS/TCP/TLS）：`ChttpClient::fetch`（重定向/分块）、`CftpClient::connect/login/retr`（被动模式）。

## 3. 构建集成

- 验证构建从 47 源扩到 **64 源**（新增 `code_vcs_transport.cpp` + 16 个 uri/socket/http/ftp 单元）；`build.ps1`/`build_gen.ps1` 链接 `-lws2_32 -lsecur32 -lcrypt32`。
- 最小 Object stub 补 `my_size()/func()/get()`（net 包的 Object 接口），其余 stub 行为不变。
- `sources.ps1` 仍是一份源清单：数量断言 47 → 64。

## 4. 使用

```powershell
# 发布端（任意静态 http(s)/ftp 服务器目录）
vcs export-bundle E:\serve\repo          # vcs_export_bundle=ok dir=... files=N
python -m http.server 8000 --directory E:\serve     # http://127.0.0.1:8000/repo

# 克隆端
vcs clone http://127.0.0.1:8000/repo mycopy     # vcs_clone=ok ... + vcs_clone_transport=ok ... scheme=http
vcs clone ftp://127.0.0.1:2121/repo mycopy2      # scheme=ftp
```

错误面：缺 MANIFEST → `vcs_error: remote bundle manifest not found: <url> (...)` 并提示 `run vcs export-bundle <dir> on the served repository`；网络 scheme 不在 export-bundle 范围内时仍在 P164 的 `unsupported remote url scheme` 分支被明确拒绝。

## 5. 验证（实测）

- `build.ps1` **0 error / 0 warning**（64 源）；`build_gen.ps1` 0 warning（64 源，生成 action 表兼容）
- `smoke.ps1` **638/638 PASS**（新增 1 条 `vcs transport http ftp clone`，内部驱动 `transport_smoke.py`）
- `transport_smoke.py`：**19/19**；http/ftp 各自校验 clone 退出码、`vcs_clone_transport=ok scheme=...`、文件内容、HEAD 与原仓库一致、`remote.origin.url` 回写、缺失 MANIFEST 失败
- `tools_check=ok checkers=18`、`capability_commands=ok commands=35`（+`export-bundle`）、`help_consistency=ok commands=36`、`capability 35/35/0/0`、doc links 无 broken
- 反向验证：LF 化 `smoke.ps1` 曾导致 PowerShell 5.1 解析异常（P148 夹具变量失效），已恢复 CRLF；测试仍为真实 e2e，不是空转

## 6. 限制（如实）

- **只有 clone**：网络 fetch/push 未实现（P164 的 scheme 拒绝仍生效）；无断点续传/范围请求。
- `https` 复用系统根证书校验；自签名证书必然失败，无 `--insecure` 开关（net-class 测试用开关，本 worker 未暴露）。
- bundle 布局是自定义的（MANIFEST），不是 git dumb/smart HTTP 协议；对端必须是 `vcs export-bundle` 产物。
- FTP 每个文件新建一次控制/数据连接（小 bundle 可接受，大仓库慢）。
- `export-bundle` 拒绝非空目标目录，不做增量导出。

## 7. 后续

1. 网络 `fetch`（bundle 差异）与 `push`（PUT/STOR + 服务端校验）需要真实服务端支持。
2. `--insecure`/`--user`/`--password` 选项；FTP 复用单会话。
3. 递归 submodule（P2）、SHA-1 全链路（P2）。

## 8. 验证现状

- 64 源 0/0、smoke **638/638**、transport **19/19**、checkers=18、capability 35（35/0/0，commands=35）、docs 01–163
- tag `code-package-p166`
