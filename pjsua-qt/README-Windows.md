# Windows 构建与运行说明

本目录为 PJSIP-Qt 语音客户端（PJSIP 2.18 的 pjsua2 C++ API + Qt 6 Widgets）。

若仅需运行程序，可直接下载 CI 构建的免安装包，无需安装任何开发工具：

<https://github.com/ch1psnotfound/VoIP/releases/latest/download/pjsua-qt-windows-x64.zip>

解压后运行 `run-demo.bat`。以下第 2、3 节为从源码构建的步骤。

源码不含平台相关条件编译，仅 `CMakeLists.txt` 中链接 pjproject 的方式因平台而异：

| 平台 | 链接方式 |
|---|---|
| macOS | autoconf 构建的静态库（`pjsip/*.a`，带 tag 后缀）与显式库列表 |
| Windows | pjproject 自带 CMake 构建并安装的 `PjConfig.cmake`，通过 `find_package(Pj)` 链接 `Pj::pjsua2` |

## 1. 源码包内容

```
pjsua-qt-windows/
├── README-Windows.md          本文件
├── pjsua-qt/                  应用源码
│   ├── CMakeLists.txt         跨平台构建配置
│   ├── build-windows.bat      Windows 构建脚本
│   ├── run-demo.bat           启动主叫/被叫两个实例
│   ├── build.sh               macOS 构建脚本
│   ├── Info.plist.in
│   └── src/{main,sipclient,mainwindow}.{h,cpp}
└── pjsip/                     pjproject 2.18 官方源码
```

`pjsip/` 为 pjproject 官方 tag `2.18` 的原样导出。仅补充了被官方 `.gitignore` 排除但编译必需的
`pjlib/include/pj/config_site.h`，内容为 `#define PJMEDIA_HAS_VIDEO 1`。缺少该文件时，pjproject 的
CMake 会生成空文件，视频功能随之关闭（语音不受影响）。

## 2. 环境要求

| 软件 | 要求 | 说明 |
|---|---|---|
| Visual Studio（2019/2022/2026） | 安装「使用 C++ 的桌面开发」 | 可使用 Build Tools；生成器由 CMake 自动选择 |
| CMake | ≥ 3.28 | pjproject 2.18 的最低要求 |
| Qt 6 | `MSVC 2022 64-bit` 套件（如 `C:\Qt\6.8.0\msvc2022_64`） | 仅需 Qt Base（Widgets） |
| OpenSSL / FFmpeg / SDL2 / libvpx | 非必需 | 未安装 OpenSSL 则不启用 TLS；未安装 libvpx/SDL2 则无视频编解码与渲染 |

Qt 安装路径不同时，修改 `build-windows.bat` 中的 `QT_DIR`，或先执行 `set QT_DIR=...`。

## 3. 构建

运行 `pjsua-qt\build-windows.bat`（建议在「x64 Native Tools Command Prompt」中执行）。脚本依次完成：

1. 编译并安装 pjproject 2.18（静态库，Release）至 `..\pjsip-install\`，首次约 3–8 分钟；
2. 编译 `pjsuaqt.exe` 至 `pjsua-qt\build\Release\`；
3. 以 `windeployqt` 将 Qt 运行时 DLL 与插件复制到 exe 同级目录。

等价的命令行步骤：

```bat
:: pjproject
cmake -S pjsip -B pjsip-build ^
      -DCMAKE_INSTALL_PREFIX=pjsip-install ^
      -DPJ_BUILD_APPS=OFF -DPJ_BUILD_PJSUA2=ON -DPJMEDIA_WITH_FFMPEG=OFF
cmake --build pjsip-build --config Release --parallel
cmake --install pjsip-build --config Release

:: 应用
cmake -S pjsua-qt -B pjsua-qt\build ^
      -DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64 ^
      -DPJ_DIR=%CD%\pjsip-install\lib\cmake\Pj
cmake --build pjsua-qt\build --config Release --parallel
C:\Qt\6.8.0\msvc2022_64\bin\windeployqt.exe --release pjsua-qt\build\Release\pjsuaqt.exe
```

## 4. 运行

运行 `pjsua-qt\run-demo.bat`，将启动被叫（UDP 5061，3 秒后自动接听）与主叫（UDP 5060）两个实例。
在主叫窗口点击「拨打」，目标地址默认为 `sip:peer@127.0.0.1:5061`。

预期现象：

1. 被叫窗口提示来电，主叫状态依次为 `CALLING → EARLY(180 Ringing) → CONFIRMED`；
2. 被叫自动接听，两侧均显示通话中，日志出现 `MEDIA|…|1`；
3. 主叫点击「挂断」，两侧变为 `DISCONNECTED`，被叫收到 `BYE` 并回复 `200 OK`；
4. 被叫点击「拒接」，主叫收到 `603 Decline`。

命令行参数（`pjsuaqt.exe --help` 可查看）：

| 参数 | 作用 |
|---|---|
| `-p <port>` / `-i <uri>` | 本地 UDP 端口 / 本机 SIP 地址 |
| `-a` | 启动时即开启 SIP 引擎 |
| `--call <uri>` | 启动时自动呼叫 |
| `--auto-answer` `--answer-delay <ms>` | 自动接听 / 接听前等待毫秒数 |
| `--hangup-after <ms>` | 接通后自动挂断 |
| `--auto-reject` | 来电自动拒接（产生 603） |
| `--null-audio` | 使用空音频设备（无声卡或自动化测试） |
| `--video` `--video-dev <id>` `--preview` | 视频呼叫 / 采集设备号（3 为彩条源）/ 本地预览 |
| `--pos x,y` | 主窗口左上角坐标 |
| `--ice` | 启用 ICE 媒体传输（NAT 穿透） |
| `--stun <host:port>` | STUN 服务器（NAT 探测与 srflx 候选） |
| `--turn <host:port>` `--turn-user` `--turn-pass` | TURN 中继服务器（UDP）及凭据，需配合 `--ice` |
| `--ice-max-host-cands <n>` | ICE host 候选上限；`0` 表示不生成 host 候选（强制中继演示） |

程序启动时除图形界面外另有一个控制台窗口，输出 PJSIP 原始日志（`pjsua_core.c … TX/RX`）；
界面日志区为同一状态机的精简显示。

## 4.1 NAT 穿透（ICE / TURN）

媒体面的 NAT 穿透通过 pjsua2 的 ICE / TURN 配置实现：

- `UaConfig.stunServer`：STUN 服务器（获取 `srflx` 候选）；
- `AccountNatConfig.iceEnabled` / `iceMaxHostCands` / `turnEnabled` / `turnServer` / `turnUserName` / `turnPassword`；
- 界面新增「NAT 穿透（ICE / STUN / TURN）」分组：左侧显示配置，右侧显示实际选中的候选对（如 `relay ↔ relay (已连通)`）。

以 pjproject 自带的 TURN 服务器 `pjturn-srv` 为例（realm `pjsip.org`，账号 `100/100`，UDP/TCP 34780）：

```bat
:: 一台可达主机上运行 TURN 服务器（Windows 可从源码构建 pjnath 的 pjturn-srv，Linux/macOS 直接运行 pjturn-srv）
:: 两端客户端（示例：被叫 192.168.1.12:5061，主叫 192.168.1.11:5060，TURN 在 192.168.1.10）
pjsuaqt.exe -a -p 5061 -i sip:peer@192.168.1.12 --auto-answer ^
    --ice --turn 192.168.1.10:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0
pjsuaqt.exe -a -p 5060 -i sip:me@192.168.1.11 ^
    --ice --turn 192.168.1.10:34780 --turn-user 100 --turn-pass 100 --ice-max-host-cands 0 ^
    --call sip:peer@192.168.1.12:5061
```

预期现象：两端日志出现 `NAT 配置：ICE 启用，TURN …，不发 host 候选（强制中继）`，SDP 中出现 `a=candidate:… typ relay`，通话后界面右侧显示 `链路：relay ↔ relay (已连通)`；抓包可见 STUN Allocate / ChannelData 与经中继端口转发的 RTP。

注意：

1. `--ice-max-host-cands 0` 仅用于配合 TURN 强制中继；只开 STUN 时不要禁用 host 候选（pjnath 的 `srflx` 需要 host 基候选，否则回落 488）。
2. TURN 只中继媒体流；SIP 信令仍为直连 UDP，两端需互相可达（同网段，或端口映射/VPN）。
3. 免安装包内的 `run-nat.bat <TURN_IP> <本地端口> <本机SIP地址> [附加参数…]` 已带好上述参数。

## 5. 视频（可选）

Windows 下视频采集使用 DirectShow（编译期自动启用，依赖 Windows SDK），编码与渲染分别依赖 libvpx 与 SDL2。
两者缺失时视频流无法协商编解码器，`--video` 呼叫将失败，语音通话不受影响。

启用视频需以 vcpkg 安装依赖后重新构建 pjproject：

```bat
vcpkg install libvpx:x64-windows sdl2:x64-windows
cmake -S pjsip -B pjsip-build ^
      -DCMAKE_TOOLCHAIN_FILE=<vcpkg 根目录>\scripts\buildsystems\vcpkg.cmake ^
      -DCMAKE_INSTALL_PREFIX=pjsip-install -DPJ_BUILD_APPS=OFF -DPJ_BUILD_PJSUA2=ON -DPJMEDIA_WITH_FFMPEG=OFF
:: 随后按第 3 节重新构建 pjsuaqt（无需再传 toolchain，依赖路径已记录在 PjConfig 中）
```

完成后以 `--video-dev 3` 使用彩条源，`--video` 发起视频呼叫。

## 6. 常见问题

| 现象 | 处理 |
|---|---|
| `cmake` 不是内部或外部命令 | 在「x64 Native Tools Command Prompt」中运行，或安装 CMake 并加入 PATH |
| 配置 pjproject 提示 CMake 版本过低 | 升级至 CMake ≥ 3.28 |
| 找不到 `Qt6Config.cmake` | `QT_DIR` 应指向 `...\msvc2022_64` 一级目录 |
| 启动提示缺少 `Qt6Widgets.dll` | 未执行 `windeployqt`，按第 3 节重新构建 |
| 首次启动弹出防火墙提示 | 允许专用网络访问（需监听 UDP 5060/5061） |
| 报 `Address already in use` | 端口被占用，更换端口或结束占用进程 |
| 编译 pjproject 时出现 ffmpeg 相关错误 | 保留 `-DPJMEDIA_WITH_FFMPEG=OFF` 参数 |
| 麦克风或扬声器无声 | 确认系统默认录音与播放设备（pjsua2 使用 WASAPI） |

## 7. 抓包（可选）

安装 Wireshark 与 Npcap（需勾选 loopback 支持）后，捕获回环接口 `\Device\NPF_Loopback`，
过滤条件 `sip || rtp || rtcp`，可观察到 INVITE/100/180/200/ACK/BYE 与 Speex（PT=96）的 RTP 流。
