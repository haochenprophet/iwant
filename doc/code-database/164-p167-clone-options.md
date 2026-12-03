# 164 — P167：clone 选项（--insecure / --user / --password）

> 轮次：P167（用户指示"执行推荐"：P166 限制项的第一条）｜写域：本文、`code_vcs_transport.cpp`（选项）、`code_vcs_remote.cpp`（URL 入口前移）、`code_vcs_help.cpp`、`transport_smoke.py`、README/状态计数｜状态：冻结于 smoke 638/638 + transport 29/29

## 1. 背景

P166 的 http(s)/ftp clone 已可用，但有两个明显缺口：

1. **https 自签名证书**：`ChttpClient` 默认校验证书，本地/内网自签名服务（包括本项目 net-class 的测试 "https" 服务器）必然失败，且没有覆盖手段；
2. **凭据**：只能把 `user:pass` 写进 URL；FTP 需要匿名以外账号时无法在命令行给出。

P167 给 `vcs clone` 增加选项，仍在 P166 的 bundle+MANIFEST 协议上：

```powershell
vcs clone [--insecure] [--user <u[:p]>] [--password <p>] <url> <dir>
```

- `--insecure`：https 关闭证书校验（只在 https 有意义，http/ftp 忽略）；TLS 失败时错误文本改为 `vcs_error: tls error: ... (use --insecure for a self-signed server)`；
- `--user u`（或 `u:pass` 形式）与 `--password p`：FTP 登录覆盖（默认 `anonymous`）；HTTP 增加 `Authorization: Basic base64(u:p)`（URL 自带 userinfo 时仍由 ChttpClient 处理，显式选项优先）；
- 参数顺序自由（选项可在 URL 前）；未知选项 / 缺值分别报 `unknown option: ...` / `missing value for option: ...`；
- **入口前移**：`Ccode_vcs_remote::cmd_clone` 改为在任何本地路径参数校验之前扫描到 URL scheme 或 transport 选项即委派给 transport，修复了"选项先于 URL 时被本地 usage 拦截"的问题。

## 2. 验证（实测）

- `transport_smoke.py`：**29/29**（P166 的 19 项 + 10 项新增）：
  - https（servers.py https + openssl 自签名证书）：无 `--insecure` 时失败且报 tls 错误；`--insecure` 克隆成功、`scheme=https`、文件内容与 HEAD 一致；
  - ftp：`--user tester:secret` 克隆成功；
  - 选项错误面：`--bogus` → `unknown option`；裸 `--user` → `missing value`。
- `build.ps1` 0 error / 0 warning（64 源）；`smoke.ps1` **638/638**；`help_consistency=ok commands=36`；`capability_commands=ok commands=35`；`tools_check=ok checkers=18`；`capability 35/35/0/0`
- `vcs help` 的 clone 行更新为 `clone [--insecure] [--user u[:p]] <path|url> <dir> ...`

## 3. 限制（如实）

- `--insecure` 只影响 https 的证书链/主机名校验；不做 SPKI pinning、不写调试日志；
- 凭据仍是命令行明文（会出现在进程列表/历史记录里，生产环境应改用环境变量或配置文件——未实现）；
- http Basic 仅对显式 `--user` 生效；URL userinfo 已由 ChttpClient 自动处理；
- FTP 每文件仍新建控制/数据连接（P166 限制不变）。

## 4. 后续

1. **网络 fetch**：下载 bundle 差异对象 + 更新 `refs/remotes/<remote>/*`（下一轮首选）。
2. 凭据来源抽象（`--user-env`、`~/.config` 风格配置）。
3. 递归 submodule、SHA-1 全链路。

## 5. 验证现状

- 64 源 0/0、smoke **638/638**、transport **29/29**、checkers=18、capability 35（35/0/0）、docs 01–164
- tag `code-package-p167`
