@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem ============================================================
rem  file-class CLI self test
rem  - file.exe is built from the real src/file code
rem    (old deps Cpath/replace/insert/crc/md5 are stubbed)
rem  usage:
rem    test_file.bat            run all checks
rem    test_file.bat nopause    run all checks without pause
rem    test_file.bat struct     print the 72-action command table
rem ============================================================
set "DIR=%~dp0"
set "EXE=%DIR%file.exe"
set "WORK=%DIR%work"

if /i "%~1"=="struct" goto :struct
if not exist "%EXE%" (echo [ERROR] file.exe not found: %EXE% & goto :end_fail)
if exist "%WORK%" rd /s /q "%WORK%"
mkdir "%WORK%" 2>nul
if not exist "%WORK%" (echo [ERROR] cannot create %WORK% & goto :end_fail)
pushd "%WORK%"

set /a PASS=0
set /a FAIL=0

echo === 1. write / append / cat ===
"%EXE%" write a.txt abc >nul 2>nul
if errorlevel 1 (call :fail "write exit" "0" "error") else (call :pass "write exit")
set "V=" & set /p V=<a.txt
call :eq "write content" "abc" "!V!"
"%EXE%" append a.txt def >nul 2>nul
set "V=" & set /p V=<a.txt
call :eq "append content" "abcdef" "!V!"
"%EXE%" cat a.txt 2 3 > out.txt 2>nul
set "V=" & set /p V=<out.txt
call :eq "cat range 2,3" "cde" "!V!"

echo === 2. head / tail / wc / od ===
(echo l1&echo l2&echo l3&echo l4&echo l5)>lines.txt
"%EXE%" head lines.txt 2 > h.txt 2>nul
findstr /C:"l1" h.txt >nul && findstr /C:"l2" h.txt >nul && (call :pass "head 2") || (call :fail "head 2" "l1,l2" "?")
findstr /C:"l3" h.txt >nul && (call :fail "head only 2" "no l3" "has l3") || (call :pass "head only 2")
"%EXE%" tail lines.txt 2 > t.txt 2>nul
findstr /C:"l4" t.txt >nul && findstr /C:"l5" t.txt >nul && (call :pass "tail 2") || (call :fail "tail 2" "l4,l5" "?")
"%EXE%" wc lines.txt > wc.txt 2>nul
findstr /R /C:"^5 5 20" wc.txt >nul && (call :pass "wc 5 5 20") || (call :fail "wc" "5 5 20" "?")
"%EXE%" od a.txt 0 4 > od.txt 2>nul
findstr /C:"61 62 63 64" od.txt >nul && (call :pass "od hex") || (call :fail "od hex" "61 62 63 64" "?")

echo === 3. grep ===
"%EXE%" grep lines.txt l3 > g.txt 2>nul
findstr /C:"3:l3" g.txt >nul && (call :pass "grep line") || (call :fail "grep line" "3:l3" "?")
"%EXE%" grep lines.txt zzz >nul 2>nul
if errorlevel 1 (call :pass "grep miss exit 1") else (call :fail "grep miss exit" "1" "0")

echo === 4. stat / type / chmod / truncate ===
"%EXE%" stat a.txt > s.txt 2>nul
findstr /C:"type=regular" s.txt >nul && (call :pass "stat type") || (call :fail "stat type" "regular" "?")
findstr /C:"size=6" s.txt >nul && (call :pass "stat size") || (call :fail "stat size" "6" "?")
"%EXE%" type a.txt > ty.txt 2>nul
set "V=" & set /p V=<ty.txt
call :eq "type regular" "regular" "!V!"
"%EXE%" chmod a.txt abc >nul 2>nul
if errorlevel 1 (call :pass "chmod invalid rejected") else (call :fail "chmod invalid" "error" "0")
"%EXE%" truncate a.txt -1 >nul 2>nul
if errorlevel 1 (call :pass "truncate negative rejected") else (call :fail "truncate negative" "error" "0")
"%EXE%" truncate a.txt 3 >nul 2>nul
set "V=" & set /p V=<a.txt
call :eq "truncate to 3" "abc" "!V!"

echo === 5. sha256 / verify / checksum / cmp ===
"%EXE%" write abc.txt abc >nul 2>nul
"%EXE%" sha256 abc.txt > sha.txt 2>nul
set "H="
for /f "tokens=1" %%A in (sha.txt) do set "H=%%A"
call :eq "sha256 abc vector" "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" "!H!"
"%EXE%" verify abc.txt ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad > v.txt 2>nul
findstr /C:"verify=OK" v.txt >nul && (call :pass "verify ok") || (call :fail "verify ok" "OK" "?")
"%EXE%" checksum abc.txt > c.txt 2>nul
findstr /C:"0000000000000126" c.txt >nul && (call :pass "checksum 0x126") || (call :fail "checksum" "0x126" "?")
echo same>s1.txt
echo same>s2.txt
"%EXE%" cmp s1.txt s2.txt > cmp1.txt 2>nul
findstr /C:"same" cmp1.txt >nul && (call :pass "cmp same") || (call :fail "cmp same" "same" "?")
echo diff2>d2.txt
"%EXE%" cmp s1.txt d2.txt > cmp2.txt 2>nul
if errorlevel 1 (findstr /C:"differ" cmp2.txt >nul && (call :pass "cmp differ") || (call :fail "cmp differ" "differ" "?")) else (call :fail "cmp differ exit" "1" "0")

echo === 6. mkdir / walk / glob / du ===
"%EXE%" mkdir d1\d2 -p >nul 2>nul
if exist "d1\d2" (call :pass "mkdir -p") else (call :fail "mkdir -p" "d1\d2" "missing")
<nul set /p "=x" > "d1\x.txt"
"%EXE%" walk d1 > walk.txt 2>nul
findstr /C:"d1\d2" walk.txt >nul && (call :pass "walk dir") || (call :fail "walk dir" "d1\d2" "?")
findstr /C:"x.txt" walk.txt >nul && (call :pass "walk file") || (call :fail "walk file" "x.txt" "?")
"%EXE%" glob d1 "*.txt" > glob.txt 2>nul
findstr /C:"x.txt" glob.txt >nul && (call :pass "glob *.txt") || (call :fail "glob *.txt" "x.txt" "?")
findstr /C:"d2" glob.txt >nul && (call :fail "glob excludes dir" "no d2" "has d2") || (call :pass "glob excludes dir")
"%EXE%" du d1 > du.txt 2>nul
findstr /C:"du=" du.txt >nul && (call :pass "du") || (call :fail "du" "du=" "?")

echo === 7. path commands ===
"%EXE%" normalize a\b\..\c\.\d > n.txt 2>nul
set "V=" & set /p V=<n.txt
call :eq "normalize" "a\c\d" "!V!"
"%EXE%" basename C:\x\y.txt > bn.txt 2>nul
set "V=" & set /p V=<bn.txt
call :eq "basename" "y.txt" "!V!"
"%EXE%" dirname C:\x\y.txt > dn.txt 2>nul
set "V=" & set /p V=<dn.txt
call :eq "dirname" "C:\x" "!V!"
"%EXE%" ext C:\x\y.txt > ex.txt 2>nul
set "V=" & set /p V=<ex.txt
call :eq "ext" "txt" "!V!"
"%EXE%" join C:\x y.txt > jn.txt 2>nul
set "V=" & set /p V=<jn.txt
call :eq "join" "C:\x\y.txt" "!V!"
"%EXE%" realpath a.txt > rp.txt 2>nul
for %%I in (a.txt) do set "ABS=%%~fI"
set "V=" & set /p V=<rp.txt
if /i "!V!"=="!ABS!" (call :pass "realpath") else (call :fail "realpath" "!ABS!" "!V!")
"%EXE%" temp a.txt > tp.txt 2>nul
findstr /C:".tmp." tp.txt >nul && (call :pass "temp name") || (call :fail "temp name" ".tmp." "?")

echo === 8. swap / merge / touch ===
<nul set /p "=0123456789" > target.txt
<nul set /p "=AB" > src.txt
"%EXE%" swap src.txt target.txt 3 -1 swapped.txt >nul 2>nul
set "V=" & set /p V=<swapped.txt
call :eq "swap negative size" "012AB56789" "!V!"
<nul set /p "=A" > "in one.txt"
<nul set /p "=B" > "in two.txt"
"%EXE%" merge "in one.txt" "in two.txt" merged.txt >nul 2>nul
set "V=" & set /p V=<merged.txt
call :eq "merge spaces" "AB" "!V!"
<nul set /p "=X" > "a&b.txt"
"%EXE%" merge "a&b.txt" amp.txt >nul 2>nul
set "V=" & set /p V=<amp.txt
call :eq "merge ampersand name" "X" "!V!"
"%EXE%" touch new.txt >nul 2>nul
if exist new.txt (call :pass "touch create") else (call :fail "touch create" "new.txt" "missing")

echo.
echo ============================================
echo  RESULT: PASS=!PASS!  FAIL=!FAIL!
echo ============================================
popd
rd /s /q "%WORK%" 2>nul
if !FAIL! GTR 0 goto :end_fail
if /i not "%~1"=="nopause" pause
endlocal & exit /b 0

:struct
echo === file.exe action table ===
"%EXE%"
if /i not "%~2"=="nopause" pause
endlocal & exit /b 0

:pass
set /a PASS+=1
echo PASS  %~1
exit /b 0

:fail
set /a FAIL+=1
echo FAIL  %~1   expected=[%~2] actual=[%~3]
exit /b 0

:eq
if "%~2"=="%~3" (call :pass "%~1") else (call :fail "%~1" "%~2" "%~3")
exit /b 0

:end_fail
echo.
echo TEST FAILED
if /i not "%~1"=="nopause" pause
endlocal & exit /b 1
