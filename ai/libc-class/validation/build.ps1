# Build the focused LibcSignature/thunk sample.
$ErrorActionPreference = 'Stop'
$root = 'E:\github\iwant'
$here = $PSScriptRoot
$deps = Join-Path $root 'ai\file-class\tools\deps'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$sources = @(
    (Join-Path $root 'src\object\object_expr.cpp'),
    (Join-Path $root 'src\libc\libc.cpp'),
    (Join-Path $root 'src\libc\libc_value.cpp'),
    (Join-Path $root 'src\libc\libc_registry.cpp'),
    (Join-Path $root 'src\libc\libc_handles.cpp'),
    (Join-Path $root 'src\libc\libc_native.cpp'),
    (Join-Path $root 'src\libc\libc_auto.cpp'),
    (Join-Path $root 'src\libc\libc_format.cpp'),
    (Join-Path $root 'src\libc\libc_scan.cpp'),
    (Join-Path $root 'src\libc\libc_policy.cpp'),
    (Join-Path $root 'src\libc\libc_scanner.cpp'),
    (Join-Path $root 'src\libc\libc_interp.cpp'),
    (Join-Path $root 'src\libc\libc_cli.cpp'),
    (Join-Path $root 'src\libc\libc_function.cpp'),
    (Join-Path $root 'src\libc\libc_runtime.cpp'),
    (Join-Path $root 'src\libc\libc_function.h'),
    (Join-Path $root 'src\libc\libc_action.h'),
    (Join-Path $root 'src\libc\libc_action.i'),
    (Join-Path $root 'src\cstdio\fwrite.cpp'),
    (Join-Path $root 'src\string\strlen.cpp'),
    (Join-Path $root 'src\string\memcpy.cpp'),
    (Join-Path $root 'src\math\abs.cpp'),
    (Join-Path $here 'harness.cpp'),
    (Join-Path $root 'ai\cstdio-class\validation\stub_impl.cpp')
)

$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-D_CRT_SECURE_NO_WARNINGS',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DUNICODE', '-D_UNICODE',
    '-I', (Join-Path $root 'ai\cstdio-class\validation\stub'),
    '-I', (Join-Path $root 'src')
)
$out = Join-Path $here 'libc_test.exe'
& python -m ziglang @flags @('-o', $out) @sources
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + $out)
