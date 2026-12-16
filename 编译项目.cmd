@echo off
cd /d "%~dp0"
cmake -S source -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
copy /y build\Release\dandelion.exe dandelion.exe
pause
