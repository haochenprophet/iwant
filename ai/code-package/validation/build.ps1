# build.ps1 — 用 Zig 自带 C++ 工具链编译 src/code 智能动作验证壳
# -Out names the produced binary (default code_cli.exe; code_test.ps1 asks for code-test.exe)
# P172: the 65 sources, the common flags and the include directories are dot-sourced from
# sources.ps1, so build.ps1 and build_gen.ps1 never maintain two divergent copies
param(
    [string]$Out = 'code_cli.exe'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'sources.ps1')
$deps = Join-Path $root 'ai\file-class\tools\deps'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$arguments = @($commonFlags)
foreach ($include in $commonIncludes) {
    $arguments += @('-I', $include)
}
$arguments += @('-o', (Join-Path $here $Out))
$arguments += $sources
$arguments += @('-lws2_32', '-lsecur32', '-lcrypt32')

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here $Out))
