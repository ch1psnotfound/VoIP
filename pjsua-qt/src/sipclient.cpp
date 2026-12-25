#include "sipclient.h"

#include <sstream>

namespace {

const char *stateName(pjsip_inv_state s) {
    switch (s) {
    case PJSIP_INV_STATE_NULL:         return "NULL";
    case PJSIP_INV_STATE_CALLING:      return "CALLING(INVITE已发出)";
    case PJSIP_INV_STATE_INCOMING:     return "INCOMING(收到INVITE)";
    case PJSIP_INV_STATE_EARLY:        return "EARLY(振铃/183)";
    case PJSIP_INV_STATE_CONNECTING:   return "CONNECTING(收到2xx)";
    case PJSIP_INV_STATE_CONFIRMED:    return "CONFIRMED(通话中)";
    case PJSIP_INV_STATE_DISCONNECTED: return "DISCONNECTED(已结束)";
    default:                           return "UNKNOWN";
    }
}

} // namespace

// ---------------------------------------------------------------------------
// SipCall
// ---------------------------------------------------------------------------

SipCall::SipCall(SipEngine &owner, pj::Account &acc, int callId)
    : pj::Call(acc, callId), owner_(owner) {}

void SipCall::onCallState(pj::OnCallStateParam &) {
    owner_.handleCallState(*this);
}

void SipCall::onCallMediaState(pj::OnCallMediaStateParam &) {
    owner_.handleMediaState(*this);
}

// ---------------------------------------------------------------------------
// SipAccount
// ---------------------------------------------------------------------------

void SipAccount::onRegState(pj::OnRegStateParam &prm) {
    try {
        pj::AccountInfo ai = getInfo();
        std::ostringstream os;
        os << "REG|" << (ai.regIsActive ? 1 : 0) << "|" << (int)prm.code << "|" << prm.reason;
        owner_.notify(os.str());
    } catch (pj::Error &e) {
        owner_.notify(std::string("ERROR|reg: ") + e.info());
    }
}

void SipAccount::onIncomingCall(pj::OnIncomingCallParam &prm) {
    owner_.handleIncoming(prm.callId);
}

// ---------------------------------------------------------------------------
// SipEngine
// ---------------------------------------------------------------------------

SipEngine::~SipEngine() {
    shutdown();
}

void SipEngine::start(unsigned port, const std::string &idUri, const std::string &registrar,
                      bool nullAudio, int videoCapDev) {
    if (started_) return;

    ep_.libCreate();

    pj::EpConfig cfg;
    cfg.logConfig.level = 4;          // 4=Info，需要报文全文可改 5（输出量很大）
    cfg.logConfig.consoleLevel = 4;
    cfg.uaConfig.maxCalls = 4;
    cfg.uaConfig.userAgent = "PJSIP-QT-Lab/1.0";
    // 关闭静音检测（VAD）：说话/静音期间都按 ptime=20ms 稳定发包，便于抓包观察 RTP 序号与时间戳
    cfg.medConfig.noVad = true;
    ep_.libInit(cfg);

    pj::TransportConfig tcfg;
    tcfg.port = port;
    pj::TransportId tid = ep_.transportCreate(PJSIP_TRANSPORT_UDP, tcfg);
    (void)tid;

    ep_.libStart();
    ep_.libRegisterThread("qt-main");   // 让 Qt 主线程可以合法调用 pjsua2 API

    if (nullAudio) {
        ep_.audDevManager().setNullDev();   // 空音频设备：无声卡环境/自动化测试用
    }

    captureDev_ = videoCapDev;

    pj::AccountConfig acfg;
    acfg.idUri = idUri;
    if (!registrar.empty()) {
        acfg.regConfig.registrarUri = registrar;
    }
    // 视频：有视频流接通时自动弹出对端画面窗口；自动把本端采集编码后发给对端
    acfg.videoConfig.autoShowIncoming = true;
    acfg.videoConfig.autoTransmitOutgoing = true;
    acfg.videoConfig.defaultRenderDevice = PJMEDIA_VID_DEFAULT_RENDER_DEV;
    if (captureDev_ >= 0) acfg.videoConfig.defaultCaptureDevice = captureDev_;
    acc_ = std::make_unique<SipAccount>(*this);
    acc_->create(acfg);

    started_ = true;

    std::ostringstream os;
    os << "STARTED|" << idUri << "|" << port;
    notify(os.str());
}

void SipEngine::shutdown() {
    if (!started_) return;
    started_ = false;
    try {
        ep_.libDestroy();
    } catch (pj::Error &) {
    }
}

SipCall *SipEngine::findCall(int callId) {
    std::lock_guard<std::mutex> g(mu_);
    auto it = calls_.find(callId);
    return it == calls_.end() ? nullptr : it->second;
}

void SipEngine::notify(const std::string &line) {
    if (onEvent) onEvent(line);
}

void SipEngine::handleIncoming(int callId) {
    // 用 pj 线程创建 Call 对象（构造时会接管该 callId 的事件分发）
    SipCall *call = new SipCall(*this, *acc_, callId);
    std::string remote;
    bool hasVideo = false;
    try {
        pj::CallInfo ci = call->getInfo();
        remote = ci.remoteUri;
        hasVideo = ci.remVideoCount > 0;          // 对端 offer 里带了视频
    } catch (pj::Error &) {
    }
    {
        std::lock_guard<std::mutex> g(mu_);
        calls_[callId] = call;   // 同 id 旧对象已断开；旧对象不 delete，避免与回调竞争
    }
    // 先回 180 Ringing 告知主叫"已收到、正在振铃"（pjsua2 不会自动发 180）
    try {
        pj::CallOpParam ring;
        ring.statusCode = PJSIP_SC_RINGING;
        call->answer(ring);
    } catch (pj::Error &) {
    }
    std::ostringstream os;
    os << "INCOMING|" << callId << "|" << remote << "|" << (hasVideo ? 1 : 0);
    notify(os.str());
}

void SipEngine::handleCallState(SipCall &call) {
    try {
        pj::CallInfo ci = call.getInfo();
        if (ci.state == PJSIP_INV_STATE_DISCONNECTED) remoteWinId_ = -1;
        std::ostringstream os;
        os << "STATE|" << ci.id << "|" << (int)ci.state << "|" << stateName(ci.state)
           << "|" << ci.remoteUri << "|" << (int)ci.lastStatusCode << "|" << ci.lastReason;
        notify(os.str());
    } catch (pj::Error &e) {
        notify(std::string("ERROR|state: ") + e.info());
    }
}

void SipEngine::handleMediaState(SipCall &call) {
    try {
        pj::CallInfo ci = call.getInfo();
        for (unsigned i = 0; i < ci.media.size(); ++i) {
            const pj::CallMediaInfo &m = ci.media[i];

            // ---- 视频流：只需告知 GUI，并保证对端画面窗口的显示状态 ----
            if (m.type == PJMEDIA_TYPE_VIDEO) {
                std::ostringstream vs;
                vs << "VIDEO|" << ci.id << "|";
                if (m.status != PJSUA_CALL_MEDIA_ACTIVE) {
                    remoteWinId_ = -1;
                    vs << 0;
                    notify(vs.str());
                    continue;
                }
                // 对端视频窗口：autoShowIncoming 已自动弹出，这里再按开关状态校正一次
                if (m.videoIncomingWindowId >= 0) {
                    remoteWinId_ = m.videoIncomingWindowId;
                    try {
                        pj::VideoWindow win(m.videoIncomingWindowId);
                        win.Show(remoteVisible_.load());
                    } catch (pj::Error &) {
                    }
                }
                vs << 1;
                notify(vs.str());
                continue;
            }

            if (m.type != PJMEDIA_TYPE_AUDIO) continue;

            std::ostringstream os;
            os << "MEDIA|" << ci.id << "|";
            if (m.status != PJSUA_CALL_MEDIA_ACTIVE) {
                os << 0;
                notify(os.str());
                continue;
            }
            pj::AudioMedia *am = dynamic_cast<pj::AudioMedia *>(call.getMedia(i));
            if (!am) continue;

            // 把这一路音频接到声卡：通话 <-> 扬声器 / 麦克风
            pj::AudDevManager &adm = ep_.audDevManager();
            am->startTransmit(adm.getPlaybackDevMedia());        // 对方 -> 我
            adm.getCaptureDevMedia().startTransmit(*am);         // 我 -> 对方

            os << 1;
            notify(os.str());
        }
    } catch (pj::Error &e) {
        notify(std::string("ERROR|media: ") + e.info());
    }
}

int SipEngine::makeCall(const std::string &dstUri, bool withVideo) {
    if (!started_ || !acc_) {
        notify("ERROR|引擎未启动");
        return -1;
    }

    SipCall *call = new SipCall(*this, *acc_);
    pj::CallOpParam prm(true);   // 使用默认呼叫设置
    prm.opt.audioCount = 1;
    prm.opt.videoCount = withVideo ? 1 : 0;
    call->makeCall(dstUri, prm);

    int id = call->getId();
    {
        std::lock_guard<std::mutex> g(mu_);
        calls_[id] = call;
    }
    return id;
}

void SipEngine::answerCall(int callId, bool withVideo) {
    SipCall *c = findCall(callId);
    if (!c) {
        notify("ERROR|找不到该来电");
        return;
    }
    pj::CallOpParam prm;
    prm.statusCode = PJSIP_SC_OK;
    prm.opt.audioCount = 1;
    prm.opt.videoCount = withVideo ? 1 : 0;   // 对端带了视频才接视频流
    c->answer(prm);
}

void SipEngine::hangupCall(int callId, bool reject) {
    SipCall *c = findCall(callId);
    if (!c) {
        notify("ERROR|找不到该呼叫");
        return;
    }
    if (preview_) stopPreview();               // 挂断时顺手关掉本地预览
    pj::CallOpParam prm;
    prm.statusCode = reject ? PJSIP_SC_DECLINE : PJSIP_SC_OK;
    c->hangup(prm);
}

// ---------------------------------------------------------------------------
// 视频：本地预览 / 对端窗口显隐 / 采集设备描述
// ---------------------------------------------------------------------------

void SipEngine::startPreview() {
    if (!started_) {
        notify("ERROR|引擎未启动，不能预览");
        return;
    }
    if (preview_) return;
    try {
        pj::VideoPreviewOpParam p;
        p.rendId = PJMEDIA_VID_DEFAULT_RENDER_DEV;
        p.show = true;
        preview_ = std::make_unique<pj::VideoPreview>(captureDev_);
        preview_->start(p);
        notify("PREVIEW|1");
    } catch (pj::Error &e) {
        preview_.reset();
        notify(std::string("ERROR|本地预览失败: ") + e.info());
        notify("PREVIEW|0");
    }
}

void SipEngine::stopPreview() {
    if (!preview_) return;
    try {
        preview_->stop();
    } catch (pj::Error &) {
    }
    preview_.reset();
    notify("PREVIEW|0");
}

void SipEngine::setRemoteVisible(bool show) {
    remoteVisible_ = show;
    int id = remoteWinId_.load();
    if (id < 0) return;
    try {
        pj::VideoWindow win(id);
        win.Show(show);
    } catch (pj::Error &e) {
        notify(std::string("ERROR|对端窗口: ") + e.info());
    }
}

std::string SipEngine::captureDevDesc() {
    if (!started_) return "（启动后生效）";
    if (captureDev_ < 0) {
        return "默认采集设备（首选摄像头；可加 --video-dev 3 用彩条源）";
    }
    try {
        pj::VideoDevInfo info = ep_.vidDevManager().getDevInfo(captureDev_);
        std::ostringstream os;
        os << info.name << " (#" << captureDev_ << ")";
        return os.str();
    } catch (pj::Error &) {
        std::ostringstream os;
        os << "设备 #" << captureDev_;
        return os.str();
    }
}
