# build_gen.ps1 — B4 feasibility: compile the real Ccode with a GENERATED action table
# P172: the 65 sources, the common flags and the include directories are dot-sourced from
# sources.ps1, so build_gen.ps1 adds only the generated header dir and its define
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'sources.ps1')
$deps = Join-Path $root 'ai\file-class\tools\deps'
$env:PYTHONPATH = $deps

$genDir = Join-Path $here 'gen_table'
if (Test-Path $genDir) { Remove-Item $genDir -Recurse -Force }
New-Item -ItemType Directory -Path $genDir -Force | Out-Null

$cli = Join-Path $here 'code_cli.exe'
if (-not (Test-Path $cli)) { Write-Host '[build_gen] code_cli.exe missing, run build.ps1 first'; exit 1 }

& $cli actiongen (Join-Path $here 'actions.kdb') $genDir compat | Out-Host
if ($LASTEXITCODE -ne 0) { Write-Host '[build_gen] actiongen failed'; exit 1 }

$arguments = @($commonFlags) + @('-DCODE_ACTION_USE_GEN=1')
$arguments += @('-I', $genDir)
foreach ($include in $commonIncludes) {
    $arguments += @('-I', $include)
}
$arguments += @('-o', (Join-Path $here 'code_cli_gen.exe'))
$arguments += $sources
$arguments += @('-lws2_32', '-lsecur32', '-lcrypt32')

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build_gen] FAILED'; exit 1 }
Write-Host ('[build_gen] ok: ' + (Join-Path $here 'code_cli_gen.exe'))
