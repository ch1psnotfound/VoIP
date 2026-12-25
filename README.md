# VoIP — 基于 PJSIP(pjsua2) 的 SIP 语音/视频客户端

计算机网络实验 3（VoIP）的版本 1：PJSIP 2.18 的 pjsua2 C++ API + Qt 6 Widgets 自写界面。
源码与平台无关，`CMakeLists.txt` 里只有链接 pjproject 的方式分两条：

| 平台 | 链接方式 |
|---|---|
| macOS | autoconf 构建的 `pjsip/*.a`（`build.sh`） |
| Windows | pjproject 自带 CMake 构建 → `install` → `find_package(Pj)` + `Pj::pjsua2`（`build-windows.bat`） |

## 给队友：直接下免安装版（不用装 Qt / Visual Studio）

👉 **https://github.com/ch1psnotfound/VoIP/releases/latest/download/pjsua-qt-windows-x64.zip**

解压后双击 `run-demo.bat`：被叫 5061 自动接听，主叫 5060 点「拨打」。
（首次会弹 Windows 防火墙，选「专用网络」允许即可。）

免安装包由 GitHub Actions 的 `windows-latest` 自动构建（pjproject 2.18 + Qt 6.8.3 MSVC 2022 x64 + `windeployqt`），
每次 push 到 `main` 都会更新 release 和 artifact。

## 仓库结构

```
.github/workflows/windows-build.yml   Windows 自动构建 + 发布 release
pjsua-qt/                             应用源码（CMakeLists.txt + src/ + 构建脚本）
packaging/windows/                    免安装包里的 run-demo.bat 和 README.txt
```

## 本地构建

- **Windows**：装 VS 2022（C++ 桌面开发）+ CMake ≥ 3.28 + Qt 6 MSVC 2022 64-bit，
  把 `pjsip` 2.18 源码放到仓库根的 `pjsip/`（CI 里是 `git clone --branch 2.18`），
  在 `pjsip/pjlib/include/pj/config_site.h` 写一行 `#define PJMEDIA_HAS_VIDEO 1`，然后跑
  `pjsua-qt\build-windows.bat`。详见 `pjsua-qt/README-Windows.md`。
- **macOS**：`pjsua-qt/build.sh`（pjproject 用 autoconf 构建，静态库带 tag 后缀）。

## 功能

- SIP：INVITE / 100 Trying / 180 Ringing / 200 OK / ACK / BYE / 603 Decline
- 媒体：Speex/16000（PT=96，ptime 20ms），RTP/RTCP，关闭 VAD 便于抓包观察
- 视频：VP8（PT=102）/ 彩条源（`--video-dev 3`）/ 本地预览
- 命令行参数见 `pjsuaqt --help`
