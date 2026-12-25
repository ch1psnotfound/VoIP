# PJSIP-Qt 语音客户端 · Windows 构建与运行说明

> **只想跑起来？不用装任何东西**：直接下载 CI 构建好的免安装包
> https://github.com/ch1psnotfound/VoIP/releases/latest/download/pjsua-qt-windows-x64.zip
> 解压后双击 `run-demo.bat`。下面第 2、3 节是从源码自己编译的步骤。

这是实验 3 的版本 1（`pjsua-qt`：PJSIP 2.18 的 pjsua2 C++ API + Qt 6 Widgets 自写界面）。
源码本身与平台无关（纯 Qt + pjsua2，没有 `#ifdef __APPLE__` 之类），**唯一需要改的只有构建配置**，
所以我把 `CMakeLists.txt` 拆成了两条链接路线：

| 平台 | 链接方式 |
|---|---|
| macOS（原环境） | autoconf 构建的 `pjsip/*.a`（带 tag 后缀）＋ 手写库列表 |
| **Windows（本包）** | pjproject **自带的 CMake** 构建并 `install` 出 `PjConfig.cmake`，本项目 `find_package(Pj)` 链接 `Pj::pjsua2` |

Windows 路线已在 macOS 上用同一套 `find_package(Pj)` 代码路径实测通过
（构建成功 + 双实例呼叫：Speex/16000、双向各 203 包、丢包 0、正常 BYE），
**Windows 机器上尚未实机跑过**——如果你那边报错，把报错整段发回来即可。

---

## 1. 包内容

```
pjsua-qt-windows/
├── README-Windows.md          ← 本文件
├── pjsua-qt/                  ← 应用源码
│   ├── CMakeLists.txt         ← 跨平台（macOS 路线 + Windows 路线）
│   ├── build-windows.bat      ← 一键构建（Windows）
│   ├── run-demo.bat           ← 一键起主叫/被叫两个实例
│   ├── build.sh               ← macOS 构建脚本（用不到）
│   ├── Info.plist.in
│   └── src/{main,sipclient,mainwindow}.{h,cpp}
└── pjsip/                     ← pjproject 2.18 官方源码（git archive，干净无构建产物）
```

`pjsip/` 是 pjproject 官方 tag `2.18` 的原样导出，未做任何修改；只补了一个被官方 `.gitignore` 排除、
但编译时必须存在的文件 `pjlib/include/pj/config_site.h`（内容一行 `#define PJMEDIA_HAS_VIDEO 1`，与 macOS 构建一致）。
不补的话 pjproject 的 CMake 会自动生成一个空文件，视频功能被关掉（语音仍正常）。

## 2. 需要安装的环境

| 软件 | 要求 | 备注 |
|---|---|---|
| Visual Studio（2019/2022/2026 均可） | 勾选「使用 C++ 的桌面开发」 | 用 Build Tools 也可以；不写死生成器，CMake 自动选最新装的 VS |
| CMake | **≥ 3.28** | pjproject 2.18 的 CMake 最低要求；VS 2022 自带的版本够（更新过的话），或单独装并加入 PATH |
| Qt 6 | `MSVC 2022 64-bit` 套件（如 `C:\Qt\6.8.0\msvc2022_64`） | 只需 Qt Base（Widgets），不需要其他模块 |
| OpenSSL / FFmpeg / SDL2 / libvpx | **都不需要** | 没装 OpenSSL 就不启用 TLS；没装 libvpx/SDL2 就没有视频编解码与视频渲染，语音不受影响 |

> Qt 安装路径若不同，改 `build-windows.bat` 第 6 行的 `QT_DIR`，或先 `set QT_DIR=...`。

## 3. 构建

**双击 `pjsua-qt\build-windows.bat`**（建议从「x64 Native Tools Command Prompt for VS 2022」里运行，避免 PATH 问题）。脚本做三件事：

1. 编译并安装 pjproject 2.18（静态库，`Release`）→ `..\pjsip-install\`，首次约 3–8 分钟；
2. 编译 `pjsuaqt.exe` → `pjsua-qt\build\Release\pjsuaqt.exe`；
3. `windeployqt` 把 Qt 运行时 DLL 和插件拷到 exe 旁边（不拷这一步双击会提示缺 `Qt6Widgets.dll`）。

等价的手工命令（想自己控制时）：

```bat
:: 1) pjproject
cmake -S pjsip -B pjsip-build ^
      -DCMAKE_INSTALL_PREFIX=pjsip-install ^
      -DPJ_BUILD_APPS=OFF -DPJ_BUILD_PJSUA2=ON -DPJMEDIA_WITH_FFMPEG=OFF
cmake --build pjsip-build --config Release --parallel
cmake --install pjsip-build --config Release

:: 2) 应用
cmake -S pjsua-qt -B pjsua-qt\build ^
      -DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64 ^
      -DPJ_DIR=%CD%\pjsip-install\lib\cmake\Pj
cmake --build pjsua-qt\build --config Release --parallel
C:\Qt\6.8.0\msvc2022_64\bin\windeployqt.exe --release pjsua-qt\build\Release\pjsuaqt.exe
```

## 4. 运行

双击 **`pjsua-qt\run-demo.bat`**：起两个窗口，被叫 5061（3 秒后自动接听）、主叫 5060（点「拨打」）。
主叫窗口的「目标 SIP 地址」默认就是 `sip:peer@127.0.0.1:5061`，直接点「拨打」。

预期现象（与报告 3.2 一致）：

1. 被叫窗口出现来电提示，主叫状态依次 `CALLING → EARLY(180 Ringing) → CONFIRMED`；
2. 被叫 3 秒后自动接听，两边都显示「通话中」，日志区出现 `MEDIA|…|1`；
3. 主叫点「挂断」，两边变 `DISCONNECTED`，被叫收到 `BYE` 并回 `200 OK`；
4. 被叫窗口里点「拒接」则主叫收到 `603 Decline`。

命令行参数（和 macOS 版完全一致，都可用 `pjsuaqt.exe --help` 查）：

| 参数 | 作用 |
|---|---|
| `-p <port>` / `-i <uri>` | 本地 UDP 端口 / 本机 SIP 地址 |
| `-a` | 启动即开启 SIP 引擎（省一次点「启动」） |
| `--call <uri>` | 启动即呼叫 |
| `--auto-answer` `--answer-delay <ms>` | 自动接听 / 接听前等待毫秒 |
| `--hangup-after <ms>` | 接通后自动挂断 |
| `--auto-reject` | 来电自动拒接（产生 603） |
| `--null-audio` | 空音频设备（无声卡/自动化测试） |
| `--video` `--video-dev <id>` `--preview` | 视频呼叫 / 采集设备号（3=彩条源）/ 本地预览 |
| `--pos x,y` | 主窗口左上角坐标 |

> 双击启动时除了 GUI 还会有一个黑色控制台窗口，那是 PJSIP 的原始日志（`pjsua_core.c … TX/RX`），
> 调试时有用，别关；GUI 里的日志区是同一份状态机的精简版。

## 5. 视频（可选，默认不工作）

Windows 上 pjproject 的视频采集用 DirectShow（编译期自动启用，Windows SDK 自带），但：

- **编码**要 libvpx（VP8），**渲染**要 SDL2；两个都没装时视频流协商不到编解码器，`--video` 呼叫会失败；
- 语音通话完全不受影响（默认就是纯语音）。

想连视频一起跑，用 vcpkg 装依赖后重编 pjproject：

```bat
vcpkg install libvpx:x64-windows sdl2:x64-windows
cmake -S pjsip -B pjsip-build ^
      -DCMAKE_TOOLCHAIN_FILE=<vcpkg根目录>\scripts\buildsystems\vcpkg.cmake ^
      -DCMAKE_INSTALL_PREFIX=pjsip-install -DPJ_BUILD_APPS=OFF -DPJ_BUILD_PJSUA2=ON -DPJMEDIA_WITH_FFMPEG=OFF
:: 然后照第 3 步重编 pjsuaqt（不用加 toolchain，PjConfig 里记了依赖路径）
```

装好后 `--video-dev 3` 用彩条源（免摄像头），`--video` 发起视频呼叫。

## 6. 常见问题

| 现象 | 处理 |
|---|---|
| `cmake` 不是内部或外部命令 | 用「x64 Native Tools Command Prompt for VS 2022」运行 bat，或装 CMake 加入 PATH |
| 配置 pjproject 报 CMake 版本低 | 升级 CMake 到 ≥ 3.28 |
| 找不到 `Qt6Config.cmake` | `QT_DIR` 指到 `...\msvc2022_64` 这一级（不是 `C:\Qt\6.8.0`） |
| 双击 exe 提示缺 `Qt6Widgets.dll` | 没跑 `windeployqt`，重新执行第 3 步或手动拷 DLL |
| 首次点「启动」Windows 弹防火墙 | 允许「专用网络」即可（要监听 UDP 5060/5061） |
| 报 `Address already in use` | 5060/5061 被占用（另一个实例还开着？），换端口或关掉旧进程 |
| 编译 pjproject 报 ffmpeg 相关错 | 脚本已带 `-DPJMEDIA_WITH_FFMPEG=OFF`，若手工构建请保留该参数 |
| 麦克风/扬声器无声 | 先确认系统默认录音/播放设备；pjsua2 用 WASAPI，默认设备即可 |

## 7. 复现报告里的抓包（可选）

装好 Wireshark 后，`tshark` 或 Wireshark 抓 `loopback`（Windows 上回环走 `\Device\NPF_Loopback`，需 Npcap 勾选 loopback 支持），
过滤 `sip || rtp || rtcp`，就能看到和报告里一样的 INVITE/100/180/200/ACK/BYE 与 Speex PT=96 的 RTP。
