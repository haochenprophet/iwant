# Build C standard wrapper packages (cstdio/cstdlib/ctime/ctype/string) against the minimal Object stub.
$ErrorActionPreference = 'Stop'
$root = 'E:\github\iwant'
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
$sources = @()
foreach ($pkg in @('cstdio', 'cstdlib', 'ctime', 'ctype', 'string', 'wchar')) {
    $sources += @(Get-ChildItem (Join-Path $root "src\$pkg") -Filter *.cpp | ForEach-Object { $_.FullName })
}
$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-D_CRT_SECURE_NO_WARNINGS',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DUNICODE', '-D_UNICODE',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src')
)
$out = Join-Path $here 'cstd_all_test.exe'
$args = $flags + @('-o', $out, (Join-Path $here 'harness_all.cpp'), (Join-Path $here 'stub_impl.cpp'),
    (Join-Path $root 'src\object\object_expr.cpp')) + $sources
& python -m ziglang @args
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + $out)
