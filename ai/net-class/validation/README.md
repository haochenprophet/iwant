# net-class validation

This directory builds and tests the real `src/uri`, `src/socket`, `src/http`,
`src/ftp` and `src/smtp` translation units against a minimal `Object` stub.  It
does not replace the full iwant build; it is the package-level gate for the
network class library.

## Layout

| Path | Purpose |
| --- | --- |
| `build.ps1` | Windows x64 build with Zig clang + MinGW headers + SChannel |
| `linux.ps1` | Linux-musl compile-only gate (19 objects + OpenSSL syntax stub) |
| `real-object.ps1` | compile against the real `src/object/object.h` (no stub) |
| `smoke.py` | 36 end-to-end assertions |
| `actions_check.py` | BITn/anchor/command-word/HELP static check |
| `servers.py` | local FTP / SMTP / HTTPS test fixtures |
| `stub/object/object.h` | minimal `Object` API needed by the five packages |
| `stub_impl.cpp` | stub implementations (`action_help`, `get_action`, `get_cmd`, ...) |
| `stub-linux/openssl/*` | declaration-only OpenSSL headers for syntax checking |
| `harness_main.cpp` | combined CLI: `net_class_test <uri|http|ftp|smtp> ...` |

## Run

```powershell
powershell -File build.ps1
python smoke.py
powershell -File linux.ps1
powershell -File real-object.ps1
python actions_check.py
```

Expected:

```text
[build] ok: ...\net_class_test.exe
SMOKE pass=36 fail=0
linux compile ok: 19 files + OpenSSL syntax check
```

## What is real vs stubbed

- **Real**: all source under `src/{uri,socket,http,ftp,smtp}`, Windows socket
  calls, SChannel TLS, file I/O, parser/state machines.
- **Stubbed**: `Object` methods that belong to the full framework
  (`action_help`/`get_action`/`get_cmd`/`set_main_ret`), so behavior is the
  same but the 3,000-class object universe is not linked.
- The test servers are fixtures, not production servers.

## Limitations

- Linux OpenSSL is compile-checked against declaration stubs only; no Linux
  runtime handshake has been executed here.
- MSVC is not available in this environment; the Windows build uses MinGW
  headers via Zig.
- HTTPS server-side, HTTP/2, FTP `PROT P`, SMTP MIME/DKIM are out of scope.
