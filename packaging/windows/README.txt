PJSIP-Qt 语音客户端 · Windows 免安装版
========================================

本目录已带齐 Qt 运行时 DLL 和插件，不需要安装 Qt、Visual Studio 或 CMake。

一、跑起来
----------
1. 解压到任意目录（路径别太深、别含中文也行，但纯英文最稳）。
2. 双击 run-demo.bat：会打开两个窗口
   - 被叫（UDP 5061）：3 秒后自动接听
   - 主叫（UDP 5060）：在窗口里点「拨打」即可，目标地址默认 sip:peer@127.0.0.1:5061
3. 首次点「启动」时 Windows 可能弹防火墙提示，勾选「专用网络」并允许。

预期现象：
  - 主叫状态依次 CALLING -> EARLY(180 Ringing) -> CONFIRMED(通话中)
  - 被叫窗口出现来电提示，3 秒后自动接听，两边日志出现 MEDIA|...|1
  - 主叫点「挂断」，两边变 DISCONNECTED，被叫收到 BYE 并回 200 OK
  - 被叫窗口点「拒接」，主叫收到 603 Decline

二、说明
--------
- 双击后除了图形界面还会有一个黑色控制台窗口，那是 PJSIP 原始日志，调试用，别关。
- 语音编码是 Speex/16000（PT=96），ptime 20ms，每方向 50 包/秒。
- 视频（--video / --video-dev 3 彩条源 / --preview）需要 libvpx + SDL2，本免安装包未启用，
  只跑语音；要试视频请按仓库 README 用 vcpkg 自编。
- 命令行参数：pjsuaqt.exe --help 可查看（port / id / call / auto-answer / null-audio 等）。

三、源码与文档
--------------
https://github.com/ch1psnotfound/VoIP
