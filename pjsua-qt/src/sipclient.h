#pragma once

#include <pjsua2.hpp>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

class SipEngine;

// 一路呼叫：把 pjsua2 的 Call 回调转给引擎。
// 注意：所有回调都发生在 pj 线程，不在 Qt GUI 线程。
class SipCall : public pj::Call {
public:
    SipCall(SipEngine &owner, pj::Account &acc, int callId = PJSUA_INVALID_ID);

    void onCallState(pj::OnCallStateParam &prm) override;
    void onCallMediaState(pj::OnCallMediaStateParam &prm) override;

private:
    SipEngine &owner_;
};

// SIP 账号：负责注册状态与来电通知。
class SipAccount : public pj::Account {
public:
    explicit SipAccount(SipEngine &owner) : owner_(owner) {}

    void onRegState(pj::OnRegStateParam &prm) override;
    void onIncomingCall(pj::OnIncomingCallParam &prm) override;

private:
    SipEngine &owner_;
};

// NAT 穿透配置（命令行/默认值传入）。
struct NatOptions {
    bool ice = false;              // 启用 ICE（pjsua2 AccountNatConfig.iceEnabled）
    std::string stunServer;        // 形如 host:port，用于 NAT 探测与 srflx 候选
    std::string turnServer;        // 形如 host:port，TURN 中继服务器（UDP）
    std::string turnUser;
    std::string turnPass;
    int iceMaxHostCands = -1;      // -1=库默认；0=不产生 host 候选（强制走 relay，用于演示中继）
};

// 引擎封装：初始化 pjsua2、创建 UDP 传输、建立账号、发起/接听/挂断呼叫。
// 除 onEvent 外，所有公开方法都应在 GUI 线程调用。
class SipEngine {
public:
    SipEngine() = default;
    ~SipEngine();

    // 启动前设置 NAT 穿透参数
    void setNatOptions(const NatOptions &n) { nat_ = n; }
    const NatOptions &natOptions() const { return nat_; }
    // 当前通话的 ICE 链路描述（"relay ↔ relay (已连通)" 之类），未启用/无通话返回空串
    std::string iceInfo();

    // 启动：libCreate -> libInit -> 建立 UDP 传输 -> libStart -> 创建账号
    // videoCapDev: 视频采集设备号，-1 表示用默认采集设备（摄像头）
    void start(unsigned port, const std::string &idUri, const std::string &registrar,
               bool nullAudio = false, int videoCapDev = -1);
    void shutdown();

    int makeCall(const std::string &dstUri, bool withVideo = false);
    void answerCall(int callId, bool withVideo = false);
    void hangupCall(int callId, bool reject);

    // 视频：本地预览（独立小窗显示本机采集画面）
    void startPreview();
    void stopPreview();
    // 显示/隐藏对方画面（对端视频窗口）
    void setRemoteVisible(bool show);
    // 当前采集设备描述，如 "Colorbar generator (#3)" 或 "默认相机"
    std::string captureDevDesc();

    // 事件出口（可能在 pj 线程被调用）。
    // 格式：KIND|field1|field2...
    //   STARTED|idUri|port
    //   REG|active|code|reason
    //   INCOMING|callId|remoteUri|hasVideo(0/1)
    //   STATE|callId|stateNum|stateName|remoteUri|lastStatus|lastReason
    //   MEDIA|callId|0or1            （音频媒体）
    //   VIDEO|callId|0or1            （视频媒体）
    //   PREVIEW|0or1                 （本地预览启停结果）
    //   ERROR|msg
    std::function<void(const std::string &)> onEvent;

    // -- 供回调使用 --
    void notify(const std::string &line);
    void handleIncoming(int callId);
    void handleCallState(SipCall &call);
    void handleMediaState(SipCall &call);

private:
    SipCall *findCall(int callId);

    pj::Endpoint ep_;
    std::unique_ptr<SipAccount> acc_;
    std::mutex mu_;
    std::map<int, SipCall *> calls_;
    bool started_ = false;

    int captureDev_ = -1;                     // 采集设备号（-1=默认）
    NatOptions nat_;                          // NAT 穿透参数
    std::unique_ptr<pj::VideoPreview> preview_;   // 本地预览
    std::atomic<int> remoteWinId_{-1};        // 对端视频窗口 id
    std::atomic<bool> remoteVisible_{true};   // 是否显示对端画面
};
