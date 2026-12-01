# demo.ps1 —— 用真实 src/file 编译出的 file_class_test.exe 做一次可读的能力演示
$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path (Join-Path $PSScriptRoot 'file_class_test.exe')).Path
$root = Join-Path $env:TEMP ('file-class-demo-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$script:lines = New-Object System.Collections.Generic.List[string]

function Out-Line([string]$text) { $script:lines.Add($text); Write-Host $text }
function Step([string]$title, [string[]]$a) {
    Out-Line ('## ' + $title)
    Out-Line ('> file ' + ($a -join ' '))
    $out = & $exe @a 2>&1 | Out-String
    $code = $LASTEXITCODE
    foreach ($line in ($out -split "`r?`n")) { if ($line -ne '') { Out-Line ('  ' + $line) } }
    Out-Line ('  [exit=' + $code + ']')
    Out-Line ''
}
function WriteText([string]$name, [string]$text) {
    [IO.File]::WriteAllText((Join-Path $root $name), $text, (New-Object System.Text.UTF8Encoding($false)))
}

Push-Location $root
try {
    Out-Line ('# file-class 运行演示  exe=' + $exe)
    Out-Line ('# workdir=' + $root)
    Out-Line ''

    WriteText 'a.txt' 'hello file-class'
    Step '读取：写出后用 read 读回' @('read','a.txt')
    Step '写入：原子写（临时文件 + rename）' @('write','b.txt','abcdef')
    Step '区间：cat 从偏移 2 取 3 字节（修复前会显示到文件尾）' @('cat','b.txt','2','3')
    Step '追加' @('append','a.txt',' v2')
    Step '读回追加结果' @('read','a.txt')

    WriteText 'lines.txt' "l1`nl2`nl3`nl4`nl5`n"
    Step 'head 取前 2 行' @('head','lines.txt','2')
    Step 'tail 取后 2 行' @('tail','lines.txt','2')
    Step 'wc 统计行/词/字节' @('wc','lines.txt')
    Step 'od 十六进制查看' @('od','b.txt','0','8')
    Step 'grep 内容匹配（二进制安全）' @('grep','lines.txt','l3')
    Step 'grep 未命中' @('grep','lines.txt','zzz')

    Step 'stat 元数据' @('stat','a.txt')
    Step 'type 类型判定' @('type','a.txt')
    Step 'times 时间戳' @('times','a.txt')
    Step 'chmod 设只读（Windows 映射只读属性）' @('chmod','a.txt','0444')
    Step 'stat 复核属性' @('stat','a.txt')
    Step 'chmod 恢复可写' @('chmod','a.txt','0644')
    Step 'truncate 截断到 3 字节' @('truncate','b.txt','3')
    Step '读回截断结果' @('read','b.txt')
    Step 'touch 创建空文件' @('touch','empty.txt')
    Step 'exist 旧命令判断存在（存在=1）' @('exist','empty.txt')
    Step 'size 旧命令读取大小' @('size','a.txt')

    WriteText 'abc.txt' 'abc'
    Step 'sha256（标准向量：abc）' @('sha256','abc.txt')
    Step 'verify 用期望摘要校验' @('verify','abc.txt','ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad')
    Step 'checksum（修复前 int 溢出，现为 64 位）' @('checksum','abc.txt')
    WriteText 'c1.txt' 'hello'
    WriteText 'c2.txt' 'hellp'
    Step 'cmp 首个差异字节' @('cmp','c1.txt','c2.txt')

    Step 'mkdir -p 递归建目录' @('mkdir','d1\d2','-p')
    WriteText 'd1\x.txt' 'x'
    WriteText 'd1\y.log' 'y'
    Step 'walk 递归遍历' @('walk','d1')
    Step 'tree 树形展示' @('tree','d1')
    Step 'glob 通配' @('glob','d1','*.txt')
    Step 'du 目录占用' @('du','d1')

    Step 'basename' @('basename','C:\x\y.txt')
    Step 'dirname' @('dirname','C:\x\y.txt')
    Step 'ext' @('ext','C:\x\y.txt')
    Step 'join' @('join','C:\x','y.txt')
    Step 'normalize 归一化 . 与 ..' @('normalize','a\b\..\c\.\d')
    Step 'realpath 绝对路径' @('realpath','a.txt')
    Step 'temp 同目录临时名' @('temp','a.txt')

    WriteText 'target.txt' '0123456789'
    WriteText 'src.txt' 'AB'
    Step 'swap：把 src 覆盖到 target 偏移 3（size=-1 修复前越界）' @('swap','src.txt','target.txt','3','-1','swapped.txt')
    Step '读回 swap 结果' @('read','swapped.txt')

    WriteText 'in one.txt' 'A'
    WriteText 'in two.txt' 'B'
    Step 'merge：文件名含空格（修复前 system(cat) 会失败）' @('merge','in one.txt','in two.txt','merged.txt')
    Step '读回 merge 结果' @('read','merged.txt')
    WriteText 'a&b.txt' 'X'
    Step 'merge：文件名含 &（修复前有命令注入风险）' @('merge','a&b.txt','amp.txt')
    Step '读回 & 文件名结果' @('read','amp.txt')
}
finally {
    Pop-Location
    $logDir = Join-Path (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path 'ai\file-class\artifacts'
    New-Item -ItemType Directory -Path $logDir -Force | Out-Null
    $log = Join-Path $logDir 'file-class-demo.log'
    [IO.File]::WriteAllLines($log, $script:lines, (New-Object System.Text.UTF8Encoding($false)))
    Write-Host ''
    Write-Host ('# transcript saved: ' + $log)
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}
