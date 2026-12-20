# smoke.ps1 - behavior gate for the interpret package (C++/Python subsets)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$exe = Join-Path $here 'keywords_cli.exe'
$samples = Join-Path $here 'samples'
$script:pass = 0
$script:fail = 0

function Run-Cli {
    param([string[]]$Arguments)
    $out = & $exe @Arguments 2>&1 | Out-String
    return @{ Out = $out; Code = $LASTEXITCODE }
}

function Assert-Match {
    param([string]$Name, [string]$Pattern, [string]$Text)
    if ($Text -match $Pattern) {
        $script:pass++
    } else {
        $script:fail++
        Write-Host ("FAIL {0}: pattern '{1}' not found" -f $Name, $Pattern)
        Write-Host $Text
    }
}

function Assert-Exit {
    param([string]$Name, [int]$Expected, [int]$Actual)
    if ($Actual -eq $Expected) {
        $script:pass++
    } else {
        $script:fail++
        Write-Host ("FAIL {0}: exit expected {1} got {2}" -f $Name, $Expected, $Actual)
    }
}

# 1-4: C++ subset
$r = Run-Cli @('run', (Join-Path $samples 'cpp\fib.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-fib' '(?m)^55\s*$' $r.Out
Assert-Match 'cpp-fib-result' 'result=pass' $r.Out
Assert-Exit 'cpp-fib-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\loop.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-loop-s' '(?m)^8\s*$' $r.Out
Assert-Match 'cpp-loop-j' '(?m)^2\s*$' $r.Out
Assert-Match 'cpp-loop-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'cpp\switch.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-switch' '(?m)^2\s*$' $r.Out
Assert-Match 'cpp-switch-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'cpp\scope.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-scope' '(?ms)^2\s*\r?\n1\s*$' $r.Out
Assert-Match 'cpp-scope-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'cpp\try.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-try' '(?m)^3\s*$' $r.Out
Assert-Match 'cpp-try-result' 'result=pass' $r.Out
Assert-Exit 'cpp-try-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\throw_bad.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-uncaught' 'result=fail' $r.Out
Assert-Exit 'cpp-uncaught-exit' 1 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\goto.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-goto' '(?m)^0\s*$' $r.Out
Assert-Match 'cpp-goto-result' 'result=pass' $r.Out
Assert-Exit 'cpp-goto-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\struct.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-struct-default' '(?m)^0\s*$' $r.Out
Assert-Match 'cpp-struct-fields' '(?m)^7\s*$' $r.Out
Assert-Match 'cpp-struct-result' 'result=pass' $r.Out
Assert-Exit 'cpp-struct-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\method.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-method-call' '(?m)^3\s*$' $r.Out
Assert-Match 'cpp-method-second' '(?m)^7\s*$' $r.Out
Assert-Match 'cpp-method-state' '(?ms)^0\s+3\s+7\s+7\s*$' $r.Out
Assert-Match 'cpp-method-result' 'result=pass' $r.Out
Assert-Exit 'cpp-method-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\inherit.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-inherit' '(?m)^7\s*$' $r.Out
Assert-Match 'cpp-inherit-result' 'result=pass' $r.Out
Assert-Exit 'cpp-inherit-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\new_delete.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-new-delete' '(?m)^3\s*$' $r.Out
Assert-Match 'cpp-new-delete-result' 'result=pass' $r.Out
Assert-Exit 'cpp-new-delete-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\multi_inherit.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-multi-inherit' '(?m)^6\s*$' $r.Out
Assert-Match 'cpp-multi-inherit-result' 'result=pass' $r.Out
Assert-Exit 'cpp-multi-inherit-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\virtual.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-virtual-base' '(?m)^1\s*$' $r.Out
Assert-Match 'cpp-virtual-override' '(?m)^2\s*$' $r.Out
Assert-Match 'cpp-virtual-result' 'result=pass' $r.Out
Assert-Exit 'cpp-virtual-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\pointer.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-pointer' '(?ms)^3\s+7\s*$' $r.Out
Assert-Match 'cpp-pointer-result' 'result=pass' $r.Out
Assert-Exit 'cpp-pointer-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'cpp\reference.cpp'), '--lang', 'cpp')
Assert-Match 'cpp-reference' '(?ms)^5\s+5\s*$' $r.Out
Assert-Match 'cpp-reference-result' 'result=pass' $r.Out
Assert-Exit 'cpp-reference-exit' 0 $r.Code

# 5-7: Python subset
$r = Run-Cli @('run', (Join-Path $samples 'py\fib.py'), '--lang', 'py')
Assert-Match 'py-fib' '(?m)^55\s*$' $r.Out
Assert-Match 'py-fib-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'py\loop.py'), '--lang', 'py')
Assert-Match 'py-loop' '(?m)^8\s*$' $r.Out
Assert-Match 'py-loop-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'py\bool.py'), '--lang', 'py')
Assert-Match 'py-bool-yes' '(?m)^yes\s*$' $r.Out
Assert-Match 'py-bool-in' '(?m)^in\s*$' $r.Out
Assert-Match 'py-bool-not' '(?m)^not\s*$' $r.Out
Assert-Match 'py-bool-result' 'result=pass' $r.Out

$r = Run-Cli @('run', (Join-Path $samples 'py\try.py'), '--lang', 'py')
Assert-Match 'py-try-done' '(?m)^done\s*$' $r.Out
Assert-Match 'py-try-catch' '(?m)^-1\s*$' $r.Out
Assert-Match 'py-try-else' '(?m)^30\s*$' $r.Out
Assert-Match 'py-try-assert' '(?m)^assert-ok\s*$' $r.Out
Assert-Match 'py-try-result' 'result=pass' $r.Out
Assert-Exit 'py-try-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'py\with.py'), '--lang', 'py')
Assert-Match 'py-with-bind' '(?m)^1\s*$' $r.Out
Assert-Match 'py-with-body' '(?m)^ok\s*$' $r.Out
Assert-Match 'py-with-result' 'result=pass' $r.Out
Assert-Exit 'py-with-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'py\class.py'), '--lang', 'py')
Assert-Match 'py-class-state' '(?ms)^3\s+5\s+5\s*$' $r.Out
Assert-Match 'py-class-result' 'result=pass' $r.Out
Assert-Exit 'py-class-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'py\lambda.py'), '--lang', 'py')
Assert-Match 'py-lambda-state' '(?ms)^3\s+7\s+15\s*$' $r.Out
Assert-Match 'py-lambda-result' 'result=pass' $r.Out
Assert-Exit 'py-lambda-exit' 0 $r.Code

# 7b-7c: C and Java profiles (C-like parser, per-language kdb)
$r = Run-Cli @('run', (Join-Path $samples 'c\hello.c'), '--lang', 'c')
Assert-Match 'c-hello' '(?m)^7\s*$' $r.Out
Assert-Match 'c-hello-result' 'result=pass' $r.Out
Assert-Exit 'c-hello-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'c\preprocess.c'), '--lang', 'c')
Assert-Match 'c-preprocess-ok' '(?m)^ok\s*$' $r.Out
Assert-Match 'c-preprocess-value' '(?m)^value\s*$' $r.Out
Assert-Match 'c-preprocess-defined' '(?m)^defined\s*$' $r.Out
Assert-Match 'c-preprocess-result' 'result=pass' $r.Out
Assert-Exit 'c-preprocess-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'java\Hello.java'), '--lang', 'java')
Assert-Match 'java-hello' '(?m)^6\s*$' $r.Out
Assert-Match 'java-hello-result' 'result=pass' $r.Out
Assert-Exit 'java-hello-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'java\InstanceOf.java'), '--lang', 'java')
Assert-Match 'java-instanceof' '(?m)^point\s*$' $r.Out
Assert-Match 'java-instanceof-field' '(?m)^3\s*$' $r.Out
Assert-Match 'java-instanceof-result' 'result=pass' $r.Out
Assert-Exit 'java-instanceof-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'php\hello.php'), '--lang', 'php')
Assert-Match 'php-hello' '(?m)^7\s*$' $r.Out
Assert-Match 'php-hello-result' 'result=pass' $r.Out
Assert-Exit 'php-hello-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'php\function.php'), '--lang', 'php')
Assert-Match 'php-function' '(?m)^5\s*$' $r.Out
Assert-Match 'php-function-result' 'result=pass' $r.Out
Assert-Exit 'php-function-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'php\class.php'), '--lang', 'php')
Assert-Match 'php-class-state' '(?ms)^3\s+5\s+5\s*$' $r.Out
Assert-Match 'php-class-result' 'result=pass' $r.Out
Assert-Exit 'php-class-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'php\foreach.php'), '--lang', 'php')
Assert-Match 'php-foreach' '(?m)^6\s*$' $r.Out
Assert-Match 'php-foreach-result' 'result=pass' $r.Out
Assert-Exit 'php-foreach-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'php\alt.php'), '--lang', 'php')
Assert-Match 'php-alt-if' '(?m)^big\s*$' $r.Out
Assert-Match 'php-alt-loop' '(?m)^0\s*$' $r.Out
Assert-Match 'php-alt-result' 'result=pass' $r.Out
Assert-Exit 'php-alt-exit' 0 $r.Code

# 7d: SQL profile (CREATE/INSERT/SELECT/WHERE/ORDER BY)
$r = Run-Cli @('run', (Join-Path $samples 'sql\demo.sql'), '--lang', 'sql')
Assert-Match 'sql-created' 'sql_created=t' $r.Out
Assert-Match 'sql-inserted' 'sql_inserted=3' $r.Out
Assert-Match 'sql-row-2' 'sql_row=2\|b' $r.Out
Assert-Match 'sql-row-3' 'sql_row=3\|c' $r.Out
Assert-Match 'sql-order' '(?s)sql_row=3\|c\s*\r?\n.*sql_row=2\|b' $r.Out
Assert-Match 'sql-rows' 'sql_rows=2' $r.Out
Assert-Match 'sql-result' 'result=pass' $r.Out
Assert-Exit 'sql-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'sql\update_delete.sql'), '--lang', 'sql')
Assert-Match 'sql-updated' 'sql_updated=2' $r.Out
Assert-Match 'sql-updated-row' 'sql_row=2\|21' $r.Out
Assert-Match 'sql-deleted' 'sql_deleted=1' $r.Out
Assert-Match 'sql-after-delete' 'sql_row=3\|31' $r.Out
Assert-Match 'sql-ud-result' 'result=pass' $r.Out
Assert-Exit 'sql-ud-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'sql\join.sql'), '--lang', 'sql')
Assert-Match 'sql-join-columns' 'sql_columns=u.name\|o.amount' $r.Out
Assert-Match 'sql-join-row' 'sql_row=a\|30' $r.Out
Assert-Match 'sql-join-left-null' 'sql_row=b\|NULL' $r.Out
Assert-Match 'sql-join-unqualified' 'sql_columns=name' $r.Out
Assert-Match 'sql-join-result' 'result=pass' $r.Out
Assert-Exit 'sql-join-exit' 0 $r.Code

$r = Run-Cli @('run', (Join-Path $samples 'sql\transaction.sql'), '--lang', 'sql')
Assert-Match 'sql-rollback' 'sql_rollback=t' $r.Out
Assert-Match 'sql-rollback-row' 'sql_row=1\|10' $r.Out
Assert-Match 'sql-commit' 'sql_commit=t' $r.Out
Assert-Match 'sql-commit-row' 'sql_row=3\|30' $r.Out
Assert-Match 'sql-transaction-result' 'result=pass' $r.Out
Assert-Exit 'sql-transaction-exit' 0 $r.Code

# 8-10: CLI eval/status/trace
$r = Run-Cli @('eval', 'print(1+2*3)', '--lang', 'cpp')
Assert-Match 'eval-cpp' '(?m)^7\s*$' $r.Out
Assert-Match 'eval-cpp-result' 'result=pass' $r.Out

$r = Run-Cli @('eval', 'print(1+2*3)', '--lang', 'py')
Assert-Match 'eval-py' '(?m)^7\s*$' $r.Out
Assert-Match 'eval-py-result' 'result=pass' $r.Out

$r = Run-Cli @('status')
Assert-Match 'status-keywords' 'keywords=662' $r.Out
Assert-Match 'status-final' 'status=ready' $r.Out
Assert-Match 'status-gap' 'gap=0' $r.Out
Assert-Match 'status-ready' 'status=ready' $r.Out
Assert-Match 'status-languages' 'languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql' $r.Out
Assert-Exit 'status-exit' 0 $r.Code

# 8b: multilingual keyword lexicon profiles (per-language kdb loaded by default_kdb)
foreach ($langCode in @('c', 'cpp', 'java', 'php', 'py', 'js', 'ts', 'cs', 'go', 'rs', 'objc', 'swift', 'kotlin', 'ruby', 'perl', 'lua', 'sh', 'scala', 'dart', 'r', 'matlab', 'groovy')) {
    $r = Run-Cli @('eval', '1+2', '--lang', $langCode)
    Assert-Match ("lang-" + $langCode + "-result") 'result=pass' $r.Out
    Assert-Exit ("lang-" + $langCode + "-exit") 0 $r.Code
}

$r = Run-Cli @('trace', (Join-Path $samples 'cpp\scope.cpp'), '--lang', 'cpp')
Assert-Match 'trace-lines' '\[trace\] depth=0' $r.Out
Assert-Match 'trace-keyword' 'keyword=int' $r.Out
Assert-Match 'trace-result' 'result=pass' $r.Out

# 11-12: negative cases
$r = Run-Cli @('run', (Join-Path $samples 'cpp\bad.cpp'), '--lang', 'cpp')
Assert-Match 'bad-parse' 'result=fail' $r.Out
Assert-Exit 'bad-exit' 1 $r.Code

$r = Run-Cli @('nosuchaction')
Assert-Match 'unknown-action' 'unknown_action' $r.Out
Assert-Exit 'unknown-exit' 1 $r.Code

Write-Host ("smoke: pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -ne 0) { exit 1 }
exit 0
