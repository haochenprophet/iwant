# build_vcs.ps1 - standalone experiment CLI for the code package vcs (P171)
# usage: powershell -File ai/code-package/validation/build_vcs.ps1 [-Out code_vcs.exe]
# The source list, compiler flags and include dirs come from sources.ps1; only the harness
# main is replaced by vcs_main.cpp, so the binary runs "code_vcs <subcommand>" directly.
param(
    [string]$Out = 'code_vcs.exe'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'sources.ps1')
$deps = Join-Path $root 'ai\file-class\tools\deps'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build_vcs] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$vcsSources = @()
foreach ($source in $sources) {
    if ($source -like '*harness_main.cpp') { continue }
    $vcsSources += $source
}
$vcsSources += (Join-Path $here 'vcs_main.cpp')

$arguments = @($commonFlags)
foreach ($include in $commonIncludes) {
    $arguments += @('-I', $include)
}
$arguments += @('-o', (Join-Path $here $Out))
$arguments += $vcsSources
$arguments += @('-lws2_32', '-lsecur32', '-lcrypt32')

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build_vcs] FAILED'; exit 1 }
Write-Host ('[build_vcs] ok: ' + (Join-Path $here $Out))
