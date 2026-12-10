@echo off
rem iwant.bat -- generate the src\iwant class library.
rem Reference: batch\tree.bat (legacy code.exe class/main generator).
rem Pipeline: legacy skeletons -> iwant_selfgen --extend -> compile + run validation.
setlocal
set ROOT=%~dp0..
set CODE=%~dp0code.exe
set OUT=%ROOT%\src\iwant
set STAGE=%TEMP%\iwant_codegen_stage

if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%"
if not exist "%OUT%" mkdir "%OUT%"

pushd "%STAGE%"
for %%c in (iwant_goal iwant_time iwant_space iwant_resource iwant_task iwant_action iwant_data iwant_algorithm iwant_function iwant_integral iwant_verify iwant_memory) do (
    "%CODE%" class %%c >nul
    "%CODE%" main create_main %%c >nul
)
copy /y "%STAGE%\*.h" "%OUT%" >nul
copy /y "%STAGE%\*.cpp" "%OUT%" >nul
popd

python "%ROOT%\ai\tools\iwant_selfgen.py" --extend "%OUT%"
if errorlevel 1 exit /b 1

powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\ai\iwant-class\validation\build.ps1" -Stage 3
if errorlevel 1 exit /b 1

"%ROOT%\ai\iwant-class\validation\iwant_test.exe"
exit /b %errorlevel%
