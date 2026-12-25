# VoIP — 基于 PJSIP (pjsua2) 的 SIP 语音/视频客户端

计算机网络实验（VoIP）客户端程序。SIP 信令与媒体会话基于 PJSIP 2.18 的 pjsua2 C++ API 实现，
图形界面基于 Qt 6 Widgets。源码不含平台相关条件编译，macOS 与 Windows 共用同一套代码。

## 下载与运行

Windows 免安装包由 CI 构建，无需安装 Qt 或 Visual Studio：

<https://github.com/ch1psnotfound/VoIP/releases/latest/download/pjsua-qt-windows-x64.zip>

解压后运行 `run-demo.bat`，将启动两个实例：

- 被叫：UDP 5061，3 秒后自动接听；
- 主叫：UDP 5060，在窗口中点击「拨打」，目标地址默认为 `sip:peer@127.0.0.1:5061`。

首次启动需允许 Windows 防火墙放行 UDP 5060/5061。

## 功能

- SIP 信令：INVITE、100 Trying、180 Ringing、200 OK、ACK、BYE、603 Decline；
- 媒体传输：Speex/16000（PT=96，ptime=20 ms），RTP/RTCP；关闭 VAD，便于观察序号与时间戳；
- 视频：VP8（PT=102），支持彩条测试源与本地预览；
- NAT 穿透：ICE / STUN / TURN（`--ice`、`--stun`、`--turn` 等），界面实时显示选中的候选对；TURN 中继实测见报告 3.8；
- 命令行参数：`pjsuaqt --help`。

### NAT 穿透（ICE / TURN 中继）

以 pjproject 自带的 TURN 服务器为例（UDP/TCP 34780，账号 100/100）：

```bash
# 1) 在可达主机上启动 TURN 服务器（pjnath 已随 pjproject 构建）
tail -f /dev/null | ./pjsip/pjnath/bin/pjturn-srv-aarch64-apple-darwin27.0.0
# 2) 两端客户端启用 ICE 并强制中继（--ice-max-host-cands 0 表示不生成 host 候选）
pjsuaqt -a -p 5061 -i sip:peer@192.168.1.12 --null-audio --auto-answer --ice \
        --turn 192.168.1.10:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0
pjsuaqt -a -p 5060 -i sip:me@192.168.1.11 --null-audio --ice \
        --turn 192.168.1.10:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0 \
        --call sip:peer@192.168.1.12:5061
```

说明：TURN 只中继媒体（RTP/RTCP）；SIP 信令仍为直连 UDP，两端需互相可达（同一局域网，或先做端口映射/VPN）。

## 构建

| 平台 | 依赖 | 构建命令 |
|---|---|---|
| Windows | Visual Studio（C++ 桌面开发）、CMake ≥ 3.28、Qt 6 MSVC 64-bit、pjproject 2.18 源码 | `pjsua-qt\build-windows.bat` |
| macOS | Xcode Command Line Tools、CMake、Qt 6、libvpx / SDL2 / gnutls（Homebrew）、autoconf 构建的 pjproject | `pjsua-qt/build.sh` |

Windows 下由 pjproject 自带 CMake 安装的 `PjConfig.cmake` 链接 `Pj::pjsua2`；macOS 下链接 autoconf
构建的静态库。详细步骤见 `pjsua-qt/README-Windows.md`。

## 仓库结构

```
.github/workflows/windows-build.yml   Windows 自动构建与发布
pjsua-qt/                             应用源码、CMakeLists.txt、构建脚本
packaging/windows/                    免安装包附带的启动脚本与说明
```

## 持续集成

`.github/workflows/windows-build.yml` 在 `windows-latest` 上执行：检出 pjproject 2.18 源码，
安装 Qt 6.8.3（MSVC 2022 64-bit），运行 `build-windows.bat`，以 `windeployqt` 收集运行时，
压缩后发布至 Release（标签 `v1.0`）。每次推送至 `main` 均会重建并更新发布包。
