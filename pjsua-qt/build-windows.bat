@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"

rem ===== 可按需修改：Qt 6 的安装路径（必须是 MSVC 2022 64-bit 套件）=====
if not defined QT_DIR set "QT_DIR=C:\Qt\6.8.0\msvc2022_64"
rem =====================================================================

if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
  echo [错误] 没找到 Qt6: "%QT_DIR%"
  echo        请用 Qt Online Installer 安装 Qt 6 的 "MSVC 2022 64-bit" 套件，
  echo        然后改本脚本第 6 行的 QT_DIR，或先执行: set QT_DIR=C:\Qt\6.x.x\msvc2022_64
  exit /b 1
)

where cmake >nul 2>nul
if errorlevel 1 (
  echo [错误] PATH 里没有 cmake。
  echo        请从开始菜单打开 "x64 Native Tools Command Prompt for VS 2022" 再运行本脚本，
  echo        或单独安装 CMake 并勾选加入 PATH。
  exit /b 1
)

set "PJ_SRC=%~dp0..\pjsip"
set "PJ_BUILD=%~dp0..\pjsip-build"
set "PJ_INSTALL=%~dp0..\pjsip-install"

echo.
cmake --version
echo ===== [1/3] 编译并安装 pjproject 2.18（静态库，首次约 3-8 分钟）=====
rem 不指定 -G/-A：CMake 在 Windows 上默认选本机最新装的 Visual Studio 生成器（VS 2019/2022/2026 都能用）
cmake -S "%PJ_SRC%" -B "%PJ_BUILD%" ^
      -DCMAKE_INSTALL_PREFIX="%PJ_INSTALL%" ^
      -DPJ_BUILD_APPS=OFF -DPJ_BUILD_PJSUA2=ON -DPJMEDIA_WITH_FFMPEG=OFF
if errorlevel 1 goto :fail
cmake --build "%PJ_BUILD%" --config Release --parallel
if errorlevel 1 goto :fail
cmake --install "%PJ_BUILD%" --config Release
if errorlevel 1 goto :fail

echo.
echo ===== [2/3] 编译 pjsuaqt =====
cmake -S "%~dp0." -B "%~dp0build" ^
      -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
      -DPJ_DIR="%PJ_INSTALL%\lib\cmake\Pj"
if errorlevel 1 goto :fail
cmake --build "%~dp0build" --config Release --parallel
if errorlevel 1 goto :fail

echo.
echo ===== [3/3] 收集 Qt 运行时 (windeployqt) =====
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations "%~dp0build\Release\pjsuaqt.exe"
if errorlevel 1 goto :fail

echo.
echo 构建完成: %~dp0build\Release\pjsuaqt.exe
echo 运行: 双击 run-demo.bat，会起两个实例（主叫 5060 / 被叫 5061）
exit /b 0

:fail
echo.
echo [失败] 上一步出错，请把上面的报错整段发回来。
exit /b 1
