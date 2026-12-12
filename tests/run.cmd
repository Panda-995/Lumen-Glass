@echo off
setlocal
cd /d "%~dp0"
set "PATH=%~dp0..\..\toolchain\w64devkit\bin;%PATH%"
g++ -std=c++17 -Os -municode -static -s test.cpp -o test.exe -limm32 -ldxva2 -lgdiplus -ldwmapi -lshell32 -luser32 -lgdi32 -ladvapi32 || exit /b 1
test.exe %*
