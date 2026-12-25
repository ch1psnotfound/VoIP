PJSIP-Qt 语音客户端（Windows 免安装版）
======================================

本目录已包含 Qt 运行时与插件，无需安装 Qt、Visual Studio 或 CMake。

一、运行
1. 解压至任意目录。
2. 运行 run-demo.bat，将启动两个实例：
   - 被叫（UDP 5061）：3 秒后自动接听
   - 主叫（UDP 5060）：点击「拨打」，目标地址默认 sip:peer@127.0.0.1:5061
3. 首次启动需允许 Windows 防火墙放行 UDP 5060/5061。

预期现象：
  - 主叫状态依次为 CALLING -> EARLY(180 Ringing) -> CONFIRMED
  - 被叫自动接听，两侧日志出现 MEDIA|...|1
  - 主叫挂断后两侧变为 DISCONNECTED，被叫收到 BYE 并回复 200 OK
  - 被叫拒接时主叫收到 603 Decline

二、NAT 穿透（ICE / TURN）
- 若需演示内网穿透，用 run-nat.bat 启动并指向 TURN 服务器（IP:34780，账号 100/100）：
  run-nat.bat 192.168.1.10 5060 sip:me@192.168.1.11
- 界面「NAT 穿透」一栏右侧会显示链路，如 relay ↔ relay (已连通)。
- TURN 只中继媒体，SIP 信令仍为直连 UDP，两端需互相可达（同网段或端口映射/VPN）。

三、说明
- 程序启动时另附控制台窗口，输出 PJSIP 原始日志。
- 语音编码为 Speex/16000（PT=96），ptime 20 ms。
- 本包仅含语音功能；视频需 libvpx 与 SDL2，请按仓库说明自行构建。
- 命令行参数见 pjsuaqt.exe --help。

三、源码与文档
https://github.com/ch1psnotfound/VoIP
