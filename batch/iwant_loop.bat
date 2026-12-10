@echo off
rem iwant_loop.bat -- 3-stage self-generation / self-iteration demo.
rem Stage 1 skeleton -> stage 2 space-time integral API -> stage 3 registry,
rem each stage is generated, compiled and run before the next one.
setlocal
set ROOT=%~dp0..
python "%ROOT%\ai\tools\iwant_selfgen.py" --loop
exit /b %errorlevel%
