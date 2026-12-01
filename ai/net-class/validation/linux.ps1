# Compile every new package for x86_64-linux-musl.  The plain build disables
# OpenSSL (no headers on this Windows host); the second step syntax-checks the
# OpenSSL backend against ai/net-class/validation/stub-linux/openssl.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$out = Join-Path $here 'linux-obj'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:PYTHONPATH = $deps

$sources = @(
    'src\socket\socket.cpp', 'src\socket\socket_stream.cpp', 'src\socket\socket_tls.cpp',
    'src\socket\socket_util.cpp', 'src\uri\uri.cpp', 'src\uri\uri_codec.cpp',
    'src\uri\uri_query.cpp', 'src\uri\url.cpp', 'src\http\http_message.cpp',
    'src\http\http_parser.cpp', 'src\http\http_client.cpp', 'src\http\http_server.cpp',
    'src\http\http.cpp', 'src\ftp\ftp_reply.cpp', 'src\ftp\ftp_client.cpp',
    'src\ftp\ftp.cpp', 'src\smtp\smtp_message.cpp', 'src\smtp\smtp_client.cpp',
    'src\smtp\smtp.cpp'
)
$fail = 0
foreach ($rel in $sources) {
    $src = Join-Path $root $rel
    $obj = Join-Path $out ((Split-Path $src -Leaf) + '.o')
    $args = @('c++', '-target', 'x86_64-linux-musl', '-std=c++11', '-O1', '-Wall', '-Wextra',
        '-Wno-unused-parameter', '-DWINDOWS_OS=0', '-DLINUX_OS=1', '-DIWANT_TLS_OPENSSL=0',
        '-I', (Join-Path $here 'stub'), '-I', (Join-Path $root 'src'), '-c', '-o', $obj, $src)
    & python -m ziglang @args
    if ($LASTEXITCODE -ne 0) { Write-Host "FAIL $rel"; $fail++ }
}
$args = @('c++', '-target', 'x86_64-linux-musl', '-std=c++11', '-O1', '-Wall', '-Wextra',
    '-Wno-unused-parameter', '-DWINDOWS_OS=0', '-DLINUX_OS=1', '-DIWANT_TLS_OPENSSL=1',
    '-I', (Join-Path $here 'stub'), '-I', (Join-Path $here 'stub-linux'),
    '-I', (Join-Path $root 'src'), '-c', '-o', (Join-Path $out 'tls_openssl.o'),
    (Join-Path $root 'src\socket\socket_tls.cpp'))
& python -m ziglang @args
if ($LASTEXITCODE -ne 0) { Write-Host 'FAIL OpenSSL syntax check'; $fail++ }

if ($fail -ne 0) { Write-Host "linux compile FAILED ($fail)"; exit 1 }
Write-Host "linux compile ok: $($sources.Count) files + OpenSSL syntax check"
