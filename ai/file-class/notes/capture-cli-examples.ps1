# capture.ps1 —— 采集真实示例输出，用于 CLI 帮助文档
$ErrorActionPreference = 'Continue'
$exe = 'E:\github\iwant\doc\file\file-class\demo\file.exe'
$root = Join-Path $env:TEMP ('cli-doc-' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$lines = New-Object System.Collections.Generic.List[string]

function Cap([string]$cmdline) {
    $lines.Add('$ file ' + $cmdline)
    $out = cmd /c ("""$exe"" " + $cmdline + ' 2>&1')
    $code = $LASTEXITCODE
    if ($null -ne $out) { foreach ($l in ($out -split "`r?`n")) { if ($l -ne '') { $lines.Add('  ' + $l) } } }
    $lines.Add('  [exit=' + $code + ']')
    $lines.Add('')
}

Push-Location $root
try {
    [IO.File]::WriteAllText((Join-Path $root 'lines.txt'), "l1`nl2`nl3`nl4`nl5`n", (New-Object Text.UTF8Encoding($false)))
    [IO.File]::WriteAllText((Join-Path $root 'abc.txt'), 'abc', (New-Object Text.UTF8Encoding($false)))
    Cap 'write note.txt hello-cli'
    Cap 'read note.txt'
    Cap 'append note.txt -tail'
    Cap 'cat note.txt 2 5'
    Cap 'head lines.txt 2'
    Cap 'tail lines.txt 2'
    Cap 'wc lines.txt'
    Cap 'od abc.txt 0 4'
    Cap 'grep lines.txt l3'
    Cap 'grep lines.txt zzz'
    Cap 'stat note.txt'
    Cap 'type note.txt'
    Cap 'times note.txt'
    Cap 'truncate note.txt 5'
    Cap 'touch new.txt'
    Cap 'du .'
    Cap 'mkdir d1\d2 -p'
    Cap 'walk d1'
    Cap 'tree d1'
    Cap 'glob d1'
    Cap 'sha256 abc.txt'
    Cap 'verify abc.txt ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
    Cap 'verify abc.txt 00'
    Cap 'checksum abc.txt'
    Cap 'cmp abc.txt abc.txt'
    Cap 'compare abc.txt note.txt'
    Cap 'basename C:\x\y.txt'
    Cap 'dirname C:\x\y.txt'
    Cap 'ext C:\x\y.txt'
    Cap 'join C:\x y.txt'
    Cap 'normalize a\b\..\c\.\d'
    Cap 'realpath abc.txt'
    Cap 'temp abc.txt'
    Cap 'swap abc.txt abc.txt 1 -1 out.bin'
    Cap 'merge abc.txt abc.txt m.txt'
    Cap 'exist abc.txt'
    Cap 'exist abc.txt silent'
    Cap 'size abc.txt'
    Cap 'cut abc.txt 0 2 part.bin'
    Cap 'stat missing.txt'
    Cap 'chmod abc.txt abc'
    Cap 'head lines.txt'
    Cap 'unknowncmd'
}
finally {
    Pop-Location
    $log = 'E:\github\iwant\ai\file-class\notes\cli-examples.log'
    [IO.File]::WriteAllLines($log, $lines, (New-Object Text.UTF8Encoding($false)))
    Write-Host ('saved ' + $log + ' lines=' + $lines.Count)
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}
