# 167 — P170：网络 push --all/--tags 与网络功能收口判定

> 轮次：P170（循环目标第 2 轮，推荐项：网络 push 多 ref 收口 + 停止判定）｜写域：本文、`code_vcs_remote.h/.cpp`（push_tag_prepare、多 ref 选项）、`code_vcs_transport.h/.cpp`（cmd_push_all_url）、`transport_smoke.py`、README/状态计数｜状态：冻结于 smoke 638/638 + transport 66/66

## 1. 本轮实现

- **`Ccode_vcs_remote::push_tag_prepare`**：网络 `push --tags` 的单个 tag 准备——本地 tag 解析（轻量/附注都走对象收集）、远端 tag 冲突检查（不同值 → `tag conflict: ...`）、对象拷贝、远端 `refs/tags/*` 写入。
- **`Ccode_vcs_transport::cmd_push_all_url`**：一次下载 bundle，然后：
  - `--all`：遍历本地 `refs/heads/*`，逐 ref 调 `push_prepare`（非快进逐 ref 记为 `vcs_push_ref=fail branch=<b> reason=...`，其余照常）；
  - `--tags`：遍历本地 `refs/tags/*`，逐 ref 调 `push_tag_prepare`（冲突同样按 ref 拒绝）；
  - 至少一个 ref 被接受 → 一次 `write_bundle` + `upload_bundle`；最后汇总
    `vcs_push=ok remote=<n> refs=N objects=M packed=0`（有失败则 `vcs_push=fail ... failed=F` 且 exit 1），并附
    `vcs_push_transport=ok remote=<n> url=<u> scheme=... refs=N files=F uploaded=U`。
- **选项**：`push <remote> --all|--tags` 现在也接受 `--insecure/--user/--password`（此前多 ref 形式拒绝多余参数）；本地远端路径带这些选项会明确报 `--insecure/--user/--password apply to http(s)/ftp remotes only`。
- 修复：`list_refs` 的 prefix 不带结尾斜杠——初版传 `refs/heads/` 时枚举出 `refs/heads//dev` 被 ref 校验拒绝，测试红后修正。

## 2. 验证（实测）

- `transport_smoke.py` **66/66**（P169 的 56 项 + 10 项多 ref）：
  - http（Basic auth 可写服务器）：`push origin --all --user tester:secret` → `vcs_push=ok refs=N`；`--tags` 同理；新 clone 看到 `dev` 分支；`fetch --tags` 后 `vcs tag` 看到 `t1`；陈旧 clone `--all` 部分失败 → `vcs_push=fail` + `vcs_push_ref=fail` exit 1；
  - ftp STOR：`push origin --all` 成功，新 ftp clone 看到 `dev` 分支。
- `build.ps1` 0 error / 0 warning（64 源）；`smoke.ps1` **638/638**；`gate.ps1` → **`gate=ok tests=638`**
- `help_consistency=ok commands=36`、`tools_check=ok checkers=18`、`capability_commands=ok commands=35`、`capability 35/35/0/0`

## 3. 网络功能支持矩阵（收口判定依据）

| 能力 | clone | fetch | push |
| --- | --- | --- | --- |
| 本地路径 / `file://` | ✅ | ✅ | ✅ |
| `http://` | ✅ | ✅ | ✅（单分支/`--all`/`--tags`） |
| `https://` | ✅（系统证书；自签名需 `--insecure`） | ✅（同） | ✅（同，同一 TLS 栈） |
| `ftp://` | ✅ | ✅ | ✅（STOR，单分支/`--all`/`--tags`） |
| 认证 | `--user/--password`（Basic/ftp 登录） | 同 | 同 |
| 错误面 | manifest 缺失/TLS/401/403/405/501 | 同 + tag 冲突/prune | 同 + 非快进/tag 冲突/read-only/stale lease |
| 测试 | transport_smoke 66/66（http/https/ftp 各方向） | 同 | 同 |

**判定：**“clone/fetch/push 的 http(s):// 与 ftp:// 传输、认证与凭据选项、错误面与文档测试”全部落地。以下为**明确不支持项**（非本目标缺口）：FTPS/SFTP、git smart/dumb HTTP 协议互操作、证书 pinning、远端 ref 删除（本地 push 也不支持 `--delete`，保持协议对称）、增量/断点传输、并发写锁、凭据持久化（仅命令行选项）。

## 4. 限制（如实）

- 每次网络 push 全树重传（bundle 读-改-写），大数据仓库代价高；
- clone 不复制 tag（与本地 clone 一致，tags 用 `fetch --tags` 获得），已在测试中体现；
- 网络 push 失败时已上传对象为“无害残留”（MANIFEST 最后上传，读端不会看到半 update 的 ref）；
- 并发网络 push 无锁；FTP 每文件新建连接。

## 5. 验证现状

- 64 源 0/0、smoke **638/638**、transport **66/66**、checkers=18、capability 35（35/0/0）、docs 01–167
- tag `code-package-p170`
