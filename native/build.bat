@echo off
chcp 65001 >nul
cd /d "%~dp0native"

call "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto :fail

cmake -S . -B build-msvc -A x64
if errorlevel 1 goto :fail

cmake --build build-msvc --config Release
if errorlevel 1 goto :fail

if not exist "..\dist" mkdir "..\dist"
copy /Y "build-msvc\bin\Release\图片合成工具.exe" "..\dist\图片合成工具.exe"
echo Build OK
exit /b 0

:fail
echo Build failed
exit /b 1
