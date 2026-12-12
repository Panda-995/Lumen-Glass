@echo off
setlocal
cd /d "%~dp0"
set "PATH=%~dp0..\toolchain\w64devkit\bin;%PATH%"
if not exist dist mkdir dist
windres lumen.rc -O coff -o tests\res.o || exit /b 1
g++ -std=c++17 -Oz -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -ffunction-sections -Wall -Wextra -static -s -mwindows -municode src\main.cpp tests\res.o -Wl,--gc-sections,--no-insert-timestamp -o dist\Lumen.exe -limm32 -ldxva2 -lgdiplus -ldwmapi -lshell32 -luser32 -lgdi32 -ladvapi32
exit /b %errorlevel%
