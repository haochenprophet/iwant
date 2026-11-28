@echo off
rem 用本机 MSVC 2022 构建 file2.exe（参考实现验证用）
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 (
  echo [build] VsDevCmd.bat failed
  exit /b 1
)
cl /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /Fe:file2.exe fs_core.cpp fs_hash.cpp fs_text.cpp file2.cpp main.cpp
if errorlevel 1 (
  echo [build] cl failed
  exit /b 1
)
echo [build] ok: file2.exe
