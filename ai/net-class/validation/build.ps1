# Build the real src/uri, src/socket, src/http, src/ftp and src/smtp sources
# against a minimal Object stub.  Windows target uses SChannel for TLS.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$out = Join-Path $here 'net_class_test.exe'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$sources = @(
    (Join-Path $here 'stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\socket\socket.cpp'),
    (Join-Path $root 'src\socket\socket_stream.cpp'),
    (Join-Path $root 'src\socket\socket_tls.cpp'),
    (Join-Path $root 'src\socket\socket_util.cpp'),
    (Join-Path $root 'src\uri\uri.cpp'),
    (Join-Path $root 'src\uri\uri_codec.cpp'),
    (Join-Path $root 'src\uri\uri_query.cpp'),
    (Join-Path $root 'src\uri\url.cpp'),
    (Join-Path $root 'src\http\http_message.cpp'),
    (Join-Path $root 'src\http\http_parser.cpp'),
    (Join-Path $root 'src\http\http_client.cpp'),
    (Join-Path $root 'src\http\http_server.cpp'),
    (Join-Path $root 'src\http\http.cpp'),
    (Join-Path $root 'src\ftp\ftp_reply.cpp'),
    (Join-Path $root 'src\ftp\ftp_client.cpp'),
    (Join-Path $root 'src\ftp\ftp.cpp'),
    (Join-Path $root 'src\smtp\smtp_message.cpp'),
    (Join-Path $root 'src\smtp\smtp_client.cpp'),
    (Join-Path $root 'src\smtp\smtp.cpp')
)

$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-o', $out
) + $sources + @('-lws2_32', '-lsecur32', '-lcrypt32')

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + $out)
