@echo off
chcp 65001 >nul
cd /d "%~dp0build\Release"

if not exist pjsuaqt.exe (
  echo 还没编译，请先双击 build-windows.bat
  pause
  exit /b 1
)

rem 被叫 5061：3 秒后自动接听（想手动点"接听"就去掉 --auto-answer）
start "PJSIP-Qt 被叫 (5061)" pjsuaqt.exe -a -p 5061 -i sip:peer@127.0.0.1 --auto-answer --answer-delay 3000 --pos 760,80
rem 主叫 5060：在窗口里点"拨打"即可（目标地址默认 sip:peer@127.0.0.1:5061）
start "PJSIP-Qt 主叫 (5060)" pjsuaqt.exe -a -p 5060 -i sip:me@127.0.0.1 --pos 60,80

exit /b 0
