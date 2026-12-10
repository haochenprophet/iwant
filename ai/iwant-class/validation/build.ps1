# Build the generated src/iwant class library against the minimal Object stub.
param(
    [int]$Stage = 3
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
$sources = @(Get-ChildItem (Join-Path $root 'src\iwant') -Filter *.cpp | ForEach-Object { $_.FullName })
if ($sources.Count -eq 0) { Write-Host '[build] no generated sources'; exit 1 }
$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-D_CRT_SECURE_NO_WARNINGS',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DUNICODE', '-D_UNICODE',
    "-DIWANT_STAGE=$Stage",
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src')
)
$out = Join-Path $here 'iwant_test.exe'
$args = $flags + @('-o', $out, (Join-Path $here 'harness_main.cpp'), (Join-Path $here 'stub_impl.cpp')) + $sources
& python -m ziglang @args
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + $out + ' (stage ' + $Stage + ')')