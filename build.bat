@echo off
chcp 65001 >nul
cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo 未找到 Visual Studio 2022，请安装 MSVC 工具链。
  pause
  exit /b 1
)

echo [1/2] 编译 Release...
cmake -S native -B native\build-msvc -A x64
if errorlevel 1 goto :fail
cmake --build native\build-msvc --config Release
if errorlevel 1 goto :fail

echo [2/2] 复制到 dist...
if not exist dist mkdir dist
copy /Y "native\build-msvc\bin\Release\图片合成工具.exe" "dist\图片合成工具.exe" >nul

echo.
echo 完成。可执行文件: dist\图片合成工具.exe
for %%f in (dist\图片合成工具.exe) do echo 体积约 %%~zf 字节
explorer dist
pause
exit /b 0

:fail
echo 打包失败。
pause
exit /b 1
