# Compile every new package against the REAL src/object/object.h (not the
# validation stub).  This is a compile-only compatibility gate: it catches
# header/override/virtual/namespace mistakes that the minimal stub cannot see.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$out = Join-Path $PSScriptRoot 'real-obj'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:PYTHONPATH = $deps

$sources = @(
    'src\uri\uri.cpp', 'src\uri\uri_codec.cpp', 'src\uri\uri_query.cpp', 'src\uri\url.cpp',
    'src\socket\socket.cpp', 'src\socket\socket_stream.cpp', 'src\socket\socket_tls.cpp',
    'src\socket\socket_util.cpp', 'src\http\http_message.cpp', 'src\http\http_parser.cpp',
    'src\http\http_client.cpp', 'src\http\http_server.cpp', 'src\http\http.cpp',
    'src\ftp\ftp_reply.cpp', 'src\ftp\ftp_client.cpp', 'src\ftp\ftp.cpp',
    'src\smtp\smtp_message.cpp', 'src\smtp\smtp_client.cpp', 'src\smtp\smtp.cpp'
)
$fail = 0
$warn = 0
foreach ($rel in $sources) {
    $src = Join-Path $root $rel
    $obj = Join-Path $out ((Split-Path $src -Leaf) + '.o')
    $args = @('c++', '-std=c++11', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter',
        '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-I', (Join-Path $root 'src'),
        '-c', '-o', $obj, $src)
    $text = & python -m ziglang @args 2>&1
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FAIL $rel"
        $text | Select-Object -Last 8
        $fail++
    } elseif ($text -match 'warning:') {
        Write-Host "WARN $rel"
        $text | Select-Object -First 5
        $warn++
    }
}
if ($fail -ne 0 -or $warn -ne 0) {
    Write-Host "real-object compile FAILED fail=$fail warn=$warn"
    exit 1
}
Write-Host "real-object compile ok: $($sources.Count) files, 0 warning"
