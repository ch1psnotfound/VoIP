#include "sipclient.h"

#include <pjmedia/transport_ice.h>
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

const char *candTypeName(pj_ice_cand_type t) {
    switch (t) {
    case PJ_ICE_CAND_TYPE_HOST:    return "host";
    case PJ_ICE_CAND_TYPE_SRFLX:   return "srflx";
    case PJ_ICE_CAND_TYPE_PRFLX:   return "prflx";
    case PJ_ICE_CAND_TYPE_RELAYED: return "relay";
    default:                       return "?";
    }
}

const char *iceStateName(pj_ice_strans_state s) {
    switch (s) {
    case PJ_ICE_STRANS_STATE_NULL:        return "未创建";
    case PJ_ICE_STRANS_STATE_INIT:        return "收集候选";
    case PJ_ICE_STRANS_STATE_READY:       return "候选就绪";
    case PJ_ICE_STRANS_STATE_SESS_READY:  return "会话就绪";
    case PJ_ICE_STRANS_STATE_NEGO:        return "协商中";
    case PJ_ICE_STRANS_STATE_RUNNING:     return "已连通";
    case PJ_ICE_STRANS_STATE_FAILED:      return "失败";
    default:                              return "?";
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
    // STUN：用于 NAT 探测及 ICE 的 srflx 候选；解析失败不阻止启动
    if (!nat_.stunServer.empty()) {
        cfg.uaConfig.stunServer.push_back(nat_.stunServer);
        cfg.uaConfig.stunIgnoreFailure = true;
    }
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

    // NAT 穿透：ICE / TURN（账号级）
    if (nat_.ice) {
        acfg.natConfig.iceEnabled = true;
        if (nat_.iceMaxHostCands >= 0) {
            acfg.natConfig.iceMaxHostCands = nat_.iceMaxHostCands;
        }
        if (!nat_.turnServer.empty()) {
            acfg.natConfig.turnEnabled = true;
            acfg.natConfig.turnServer = nat_.turnServer;
            acfg.natConfig.turnConnType = PJ_TURN_TP_UDP;
            acfg.natConfig.turnUserName = nat_.turnUser;
            acfg.natConfig.turnPassword = nat_.turnPass;
            acfg.natConfig.turnPasswordType = 0;   // 0 = 明文密码
        }
    }
    acc_ = std::make_unique<SipAccount>(*this);
    acc_->create(acfg);

    started_ = true;

    std::ostringstream os;
    os << "STARTED|" << idUri << "|" << port;
    notify(os.str());

    if (nat_.ice || !nat_.stunServer.empty() || !nat_.turnServer.empty()) {
        std::ostringstream ns;
        ns << "NAT|ICE=" << (nat_.ice ? 1 : 0)
           << "|STUN=" << nat_.stunServer
           << "|TURN=" << nat_.turnServer
           << "|TURNUSER=" << nat_.turnUser
           << "|HOSTCANDS=" << nat_.iceMaxHostCands;
        notify(ns.str());
    }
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

// 读取当前通话第一路媒体的 ICE 传输信息，返回如 "relay ↔ relay (已连通)"。
// 供界面在通话中轮询显示；未启用 ICE 或尚无媒体时返回空串。
std::string SipEngine::iceInfo() {
    if (!started_ || !nat_.ice) return std::string();
    std::lock_guard<std::mutex> g(mu_);
    for (const auto &kv : calls_) {
        if (!kv.second) continue;
        try {
            pj::CallInfo ci = kv.second->getInfo();
            if (ci.state == PJSIP_INV_STATE_DISCONNECTED) continue;
            for (unsigned i = 0; i < ci.media.size(); ++i) {
                if (ci.media[i].type != PJMEDIA_TYPE_AUDIO) continue;
                pjmedia_transport_info ti;
                pjmedia_transport_info_init(&ti);
                if (pjsua_call_get_med_transport_info(ci.id, i, &ti) != PJ_SUCCESS) continue;
                auto *ice = static_cast<pjmedia_ice_transport_info *>(
                    pjmedia_transport_info_get_spc_info(&ti, PJMEDIA_TRANSPORT_TYPE_ICE));
                if (!ice || !ice->active) continue;
                std::ostringstream os;
                os << candTypeName(ice->comp[0].lcand_type) << " ↔ "
                   << candTypeName(ice->comp[0].rcand_type)
                   << " (" << iceStateName(ice->sess_state) << ")";
                return os.str();
            }
        } catch (pj::Error &) {
        }
    }
    return std::string();
}
