# 161 — P164：远程 URL 协议层起步（file:// 与网络协议拒绝）

> 轮次：P164（用户指示续作，第 61 轮外延）｜写域：本文、`code_vcs_remote.cpp`（URL 解析）、`code_vcs_help.cpp`（用法行）、smoke +2、README/状态计数｜状态：冻结于 smoke 635/635

## 1. 背景

既有 `remote`/`fetch`/`push`/`clone` 只把远端当本地路径：`remote add origin https://host/repo` 会被 `code_vcs_join` 拼成本地文件名，最终报 `remote repository not found`，错误面误导。P164 引入 URL 方案层：

- **新增 `code_vcs_remote_resolve_url(raw, base, path, scheme)`**：
  - 含 `://` 且 scheme 为 `file` → 取 `file://` 之后部分（兼容 `file:///E:/repo` 的 Windows 写法），要求绝对路径，`normalize` 后使用；
  - 含 `://` 且 scheme 为 `http`/`https`/`ssh`/`git` 等 → 返回 2（不支持），上层输出 `vcs_error: unsupported remote url scheme: <scheme> (only local paths and file:// urls are supported)` 并 exit 1；
  - 无 scheme → 按原有「相对路径基于 base」规则解析。
- 应用于 4 个入口：`remote add`、`fetch`、`push`、`clone`；`remote add` 落盘前即解析，配置里永远存已规范化的本地绝对路径（既有行为不变）。
- `vcs help` 的 `remote add` 用法更新为 `remote add <name> <path|file://url>`。
- 网络传输本体（HTTP(S) 客户端、认证、证书）**未实现**，本轮只是把「协议不可用」变成明确、可行动的错误，并打通 `file://` 正式写法。

## 2. 验证（实测）

- 手工：`vcs remote add origin file://<abs>` → `vcs_remote_add=ok name=origin path=<abs>` exit 0；`vcs remote add bad https://example.com/x.git` → 上述 `vcs_error` exit 1
- `build.ps1`：0 error / 0 warning（47 源）
- smoke 新增两条断言 → **633 → 635**：`vcs remote file url`、`vcs remote rejects network scheme`
- `vcs help` 行数不变（仅文本更新）；help_consistency 仍需 35 命令

## 3. 限制（如实）

- 只支持 `file://` 与本地路径；`http(s)://`、`ssh://`、`git://` 明确拒绝。
- `file://` 仅接受绝对路径；`file://localhost/...` 的主机名部分未解析（按路径处理会失败并报 invalid remote url）。
- 远端 `push`/`fetch` 仍走本地文件系统语义（无网络 I/O），与 P118–P133 的本地远端实现一致。

## 4. 后续

1. **HTTP(S) 传输**：需 socket/TLS 依赖（或外部 `git` 子进程策略），属跨会话大工程。
2. **ssh 传输**：需密钥/主机校验。
3. 递归 submodule（P2）、SHA-1 全链路（P2）、交互式 rebase（P3）。

## 5. 验证现状

- build 47 源 0/0、smoke **635/635**、checkers=18、capability 35（35/0/0）、docs 01–161
- tag `code-package-p164`
