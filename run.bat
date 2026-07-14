@echo off
chcp 65001 >nul
cd /d "%~dp0"

if exist "dist\图片合成工具.exe" (
  start "" "dist\图片合成工具.exe"
  exit /b 0
)

call "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cmake --build native\build-msvc --config Release
if errorlevel 1 (
  echo 请先运行 build.bat 编译。
  pause
  exit /b 1
)
start "" "native\build-msvc\bin\Release\图片合成工具.exe"
