@echo off
chcp 65001 >nul
if "%~3"=="" (
  echo 用法: run-nat.bat ^<TURN服务器IP^> ^<本地UDP端口^> ^<本机SIP地址^> [附加参数...]
  echo 示例: run-nat.bat 192.168.1.10 5060 sip:me@192.168.1.11
  echo 说明: 自动附加 --ice --turn IP:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0
  exit /b 1
)
set TURN_IP=%~1
set LOCAL_PORT=%~2
set SIP_ID=%~3
shift
shift
shift
pjsuaqt.exe -a -p %LOCAL_PORT% -i %SIP_ID% --ice --turn %TURN_IP%:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0 %1 %2 %3 %4 %5 %6
