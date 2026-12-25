#include "mainwindow.h"

#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QTimer>
#include <cstdio>
#include <QTimer>

MainWindow::MainWindow(unsigned port, const QString &idUri, bool autoStart,
                       const QString &autoCall, bool autoAnswer, bool nullAudio,
                       bool videoCall, int videoDev, bool autoPreview,
                       int answerDelayMs, bool autoReject, int hangupAfterMs,
                       int posX, int posY, const NatOptions &nat, QWidget *parent)
    : QMainWindow(parent), autoAnswer_(autoAnswer), nullAudio_(nullAudio),
      autoVideo_(videoCall), autoPreview_(autoPreview), videoDev_(videoDev),
      answerDelayMs_(answerDelayMs), autoReject_(autoReject),
      hangupAfterMs_(hangupAfterMs), autoCallUri_(autoCall) {

    engine_.setNatOptions(nat);
    buildUi();
    if (posX >= 0 && posY >= 0) move(posX, posY);
    portSpin_->setValue(static_cast<int>(port));
    idEdit_->setText(idUri);
    videoCheck_->setChecked(autoVideo_);
    if (!autoCall.isEmpty()) targetEdit_->setText(autoCall);
    setWindowTitle(QString("PJSIP-Qt 语音/视频客户端  [UDP %1]").arg(port));

    // 引擎事件可能在 pj 线程触发 -> 统一转到 GUI 线程处理
    engine_.onEvent = [this](const std::string &s) {
        QString q = QString::fromStdString(s);
        QMetaObject::invokeMethod(this, [this, q]() { applyEvent(q); },
                                  Qt::QueuedConnection);
    };

    appendLog("就绪：填好本机 SIP 地址与端口后点「启动」；本程序是 pjsua2 API 的自写界面。");

    if (autoStart) {
        QTimer::singleShot(120, this, [this]() { startEngine(); });
        if (!autoCallUri_.isEmpty()) {
            QTimer::singleShot(700, this, [this]() { doCall(); });
        }
    }
}

MainWindow::~MainWindow() {
    engine_.onEvent = nullptr;
    engine_.shutdown();
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);

    // ---- 本地设置 ----
    auto *localBox = new QGroupBox("本地设置", this);
    auto *lh = new QHBoxLayout(localBox);
    lh->addWidget(new QLabel("SIP 地址:", this));
    idEdit_ = new QLineEdit("sip:me@127.0.0.1", this);
    idEdit_->setMinimumWidth(200);
    lh->addWidget(idEdit_);
    lh->addWidget(new QLabel("UDP 端口:", this));
    portSpin_ = new QSpinBox(this);
    portSpin_->setRange(1024, 65535);
    portSpin_->setValue(5060);
    lh->addWidget(portSpin_);
    lh->addWidget(new QLabel("注册服务器(可选):", this));
    regEdit_ = new QLineEdit(this);
    regEdit_->setPlaceholderText("留空 = 点对点拨号");
    lh->addWidget(regEdit_, 1);
    startBtn_ = new QPushButton("启动", this);
    lh->addWidget(startBtn_);
    root->addWidget(localBox);

    // ---- 呼叫 ----
    auto *callBox = new QGroupBox("发起呼叫", this);
    auto *ch = new QHBoxLayout(callBox);
    ch->addWidget(new QLabel("目标 SIP 地址:", this));
    targetEdit_ = new QLineEdit(this);
    targetEdit_->setPlaceholderText("sip:peer@127.0.0.1:5061");
    targetEdit_->setText("sip:peer@127.0.0.1:5061");
    ch->addWidget(targetEdit_, 1);
    videoCheck_ = new QCheckBox("视频呼叫", this);
    videoCheck_->setToolTip("勾选 = 本次呼叫带 m=video 视频流（VP8）；不勾 = 纯语音");
    ch->addWidget(videoCheck_);
    callBtn_ = new QPushButton("拨打", this);
    callBtn_->setEnabled(false);
    ch->addWidget(callBtn_);
    hangupBtn_ = new QPushButton("挂断 / 拒接", this);
    hangupBtn_->setEnabled(false);
    ch->addWidget(hangupBtn_);
    root->addWidget(callBox);

    // ---- 视频 ----
    auto *videoBox = new QGroupBox("视频（VP8 over RTP）", this);
    auto *vh = new QHBoxLayout(videoBox);
    previewBtn_ = new QPushButton("本地预览", this);
    previewBtn_->setCheckable(true);
    previewBtn_->setEnabled(false);
    previewBtn_->setToolTip("弹出一个独立小窗显示本机采集画面（需要摄像头权限）");
    vh->addWidget(previewBtn_);
    remoteBtn_ = new QPushButton("显示对方画面", this);
    remoteBtn_->setCheckable(true);
    remoteBtn_->setChecked(true);
    remoteBtn_->setEnabled(false);
    vh->addWidget(remoteBtn_);
    videoLabel_ = new QLabel("视频：未启动", this);
    vh->addWidget(videoLabel_, 1);
    root->addWidget(videoBox);

    // ---- NAT 穿透 / 媒体链路 ----
    auto *natBox = new QGroupBox("NAT 穿透（ICE / STUN / TURN）", this);
    auto *nh = new QHBoxLayout(natBox);
    natLabel_ = new QLabel("NAT：未启用（直连）", this);
    nh->addWidget(natLabel_, 1);
    iceLabel_ = new QLabel("链路：-", this);
    nh->addWidget(iceLabel_);
    root->addWidget(natBox);

    // ---- 来电 ----
    auto *inBox = new QGroupBox("来电", this);
    auto *ih = new QHBoxLayout(inBox);
    incomingLabel_ = new QLabel("（暂无来电）", this);
    ih->addWidget(incomingLabel_, 1);
    answerBtn_ = new QPushButton("接听", this);
    answerBtn_->setEnabled(false);
    ih->addWidget(answerBtn_);
    rejectBtn_ = new QPushButton("拒接", this);
    rejectBtn_->setEnabled(false);
    ih->addWidget(rejectBtn_);
    root->addWidget(inBox);

    // ---- 状态 ----
    auto *sh = new QHBoxLayout();
    stateLabel_ = new QLabel("状态：未启动", this);
    sh->addWidget(stateLabel_, 1);
    localLabel_ = new QLabel("本机：-", this);
    sh->addWidget(localLabel_);
    root->addLayout(sh);

    // ---- 日志 ----
    logView_ = new QPlainTextEdit(this);
    logView_->setReadOnly(true);
    logView_->setLineWrapMode(QPlainTextEdit::NoWrap);
    root->addWidget(logView_, 1);

    setCentralWidget(central);
    resize(860, 600);

    connect(startBtn_, &QPushButton::clicked, this, [this]() { startEngine(); });
    connect(callBtn_, &QPushButton::clicked, this, [this]() { doCall(); });
    connect(answerBtn_, &QPushButton::clicked, this, [this]() { doAnswer(); });
    connect(rejectBtn_, &QPushButton::clicked, this, [this]() { doReject(); });
    connect(hangupBtn_, &QPushButton::clicked, this, [this]() { doHangup(); });
    connect(previewBtn_, &QPushButton::toggled, this, [this](bool on) { doPreview(on); });
    connect(remoteBtn_, &QPushButton::toggled, this, [this](bool on) {
        engine_.setRemoteVisible(on);
    });

    // 通话中轮询 ICE 传输信息，显示实际选中的候选对（如 relay ↔ relay）
    auto *iceTimer = new QTimer(this);
    connect(iceTimer, &QTimer::timeout, this, [this]() {
        if (!started_) return;
        const QString info = QString::fromStdString(engine_.iceInfo());
        if (info.isEmpty()) return;
        const QString txt = QStringLiteral("链路：%1").arg(info);
        if (iceLabel_->text() != txt) iceLabel_->setText(txt);
    });
    iceTimer->start(500);
}

void MainWindow::appendLog(const QString &text) {
    const QString ts = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    const QString line = QString("[%1] %2").arg(ts, text);
    logView_->appendPlainText(line);
    fprintf(stderr, "%s\n", line.toUtf8().constData());   // 同步到终端，便于测试与留档
    fflush(stderr);
}

void MainWindow::startEngine() {
    if (started_) return;
    const QString id = idEdit_->text().trimmed();
    if (!id.startsWith("sip:")) {
        appendLog("SIP 地址需要以 sip: 开头，例如 sip:me@127.0.0.1");
        return;
    }
    try {
        engine_.start(static_cast<unsigned>(portSpin_->value()),
                      id.toStdString(),
                      regEdit_->text().trimmed().toStdString(),
                      nullAudio_, videoDev_);
    } catch (pj::Error &e) {
        appendLog(QString("启动失败: %1").arg(QString::fromStdString(e.info())));
    }
}

void MainWindow::doPreview(bool on) {
    if (on) {
        engine_.startPreview();
    } else {
        engine_.stopPreview();
    }
}

void MainWindow::doStopPreview() {
    // 进入通话前必须先停预览：预览与通话视频会争用同一采集设备
    if (previewBtn_->isChecked()) previewBtn_->setChecked(false);
    engine_.stopPreview();
}

void MainWindow::doCall() {
    if (!started_) return;
    QString dst = targetEdit_->text().trimmed();
    if (dst.isEmpty()) dst = autoCallUri_.trimmed();
    if (!dst.startsWith("sip:")) dst = "sip:" + dst;
    const bool withVideo = videoCheck_->isChecked();
    try {
        doStopPreview();
        int id = engine_.makeCall(dst.toStdString(), withVideo);
        activeCallId_ = id;
        incomingCallId_ = -1;
        stateLabel_->setText(QString("状态：%1呼叫中 -> %2")
                                 .arg(withVideo ? "视频" : "语音").arg(dst));
        setCallControls(true, false);
        appendLog(QString("发起%1呼叫 #%2 -> %3")
                      .arg(withVideo ? "视频" : "语音").arg(id).arg(dst));
    } catch (pj::Error &e) {
        appendLog(QString("呼叫失败: %1").arg(QString::fromStdString(e.info())));
    }
}

void MainWindow::doAnswer() {
    if (incomingCallId_ < 0) return;
    const bool withVideo = incomingHasVideo_;
    try {
        doStopPreview();
        engine_.answerCall(incomingCallId_, withVideo);
        activeCallId_ = incomingCallId_;
        incomingCallId_ = -1;
        incomingLabel_->setText(withVideo ? "（已接听，视频通话）" : "（已接听）");
        setCallControls(true, false);
        appendLog(QString("接听%1来电 #%2").arg(withVideo ? "视频" : "语音").arg(activeCallId_));
    } catch (pj::Error &e) {
        appendLog(QString("接听失败: %1").arg(QString::fromStdString(e.info())));
    }
}

void MainWindow::doReject() {
    if (incomingCallId_ < 0) return;
    try {
        engine_.hangupCall(incomingCallId_, true);   // 603 Decline
        appendLog(QString("拒接来电 #%1").arg(incomingCallId_));
    } catch (pj::Error &e) {
        appendLog(QString("拒接失败: %1").arg(QString::fromStdString(e.info())));
    }
    incomingCallId_ = -1;
    incomingLabel_->setText("（暂无来电）");
    setCallControls(activeCallId_ >= 0, false);
}

void MainWindow::doHangup() {
    int id = activeCallId_ >= 0 ? activeCallId_ : incomingCallId_;
    if (id < 0) return;
    try {
        engine_.hangupCall(id, activeCallId_ < 0);
    } catch (pj::Error &e) {
        appendLog(QString("挂断失败: %1").arg(QString::fromStdString(e.info())));
    }
}

void MainWindow::setCallControls(bool calling, bool incoming) {
    callBtn_->setEnabled(started_ && !calling && !incoming);
    hangupBtn_->setEnabled(calling || incoming);
    answerBtn_->setEnabled(incoming);
    rejectBtn_->setEnabled(incoming);
}

void MainWindow::applyEvent(const QString &line) {
    const QStringList f = line.split('|');
    if (f.isEmpty()) return;
    const QString kind = f[0];

    if (kind == "STARTED") {
        started_ = true;
        localLabel_->setText(QString("本机：%1  UDP %2").arg(f.value(1), f.value(2)));
        stateLabel_->setText("状态：已启动（空闲）");
        startBtn_->setEnabled(false);
        idEdit_->setEnabled(false);
        portSpin_->setEnabled(false);
        regEdit_->setEnabled(false);
        previewBtn_->setEnabled(true);
        remoteBtn_->setEnabled(true);
        videoLabel_->setText(QString("视频：未接通　采集设备：%1")
                                 .arg(QString::fromStdString(engine_.captureDevDesc())));
        appendLog(QString("SIP 引擎已启动：%1，UDP 端口 %2").arg(f.value(1), f.value(2)));
        appendLog(QString("视频采集设备：%1").arg(QString::fromStdString(engine_.captureDevDesc())));
        setCallControls(false, false);
        if (autoPreview_) previewBtn_->setChecked(true);   // 测试用：启动后自动开本地预览
        return;
    }

    if (kind == "REG") {
        appendLog(QString("注册状态: active=%1  code=%2  %3").arg(f.value(1), f.value(2), f.value(3)));
        return;
    }

    if (kind == "INCOMING") {
        incomingCallId_ = f.value(1).toInt();
        incomingHasVideo_ = f.value(3).toInt() == 1;
        incomingLabel_->setText(QString("%1来电：%2  (#%3)")
                                    .arg(incomingHasVideo_ ? "视频" : "语音")
                                    .arg(f.value(2)).arg(incomingCallId_));
        stateLabel_->setText("状态：有来电，等待接听");
        setCallControls(false, true);
        appendLog(QString("收到%1来电 #%2  来自 %3")
                      .arg(incomingHasVideo_ ? "视频" : "语音")
                      .arg(incomingCallId_).arg(f.value(2)));
        if (autoReject_) {             // 自动化测试：自动拒接（产生 603 Decline）
            QTimer::singleShot(350, this, [this, id = incomingCallId_]() {
                if (incomingCallId_ == id) doReject();
            });
        } else if (autoAnswer_) {      // 自动化测试：自动接听（可配置延迟以保留 180 Ringing）
            if (answerDelayMs_ > 0) {
                QTimer::singleShot(answerDelayMs_, this, [this, id = incomingCallId_]() {
                    if (incomingCallId_ == id) doAnswer();
                });
            } else {
                doAnswer();
            }
        }
        return;
    }

    if (kind == "STATE") {
        const int id = f.value(1).toInt();
        const int st = f.value(2).toInt();
        const QString name = f.value(3);
        const QString uri = f.value(4);
        const int code = f.value(5).toInt();
        const QString reason = f.value(6);
        appendLog(QString("呼叫 #%1 状态: %2  对端=%3  原因=%4 %5")
                      .arg(id).arg(name, uri).arg(code).arg(reason));

        if (st == PJSIP_INV_STATE_CONFIRMED) {
            stateLabel_->setText(QString("状态：通话中 #%1").arg(id));
            setCallControls(true, false);
            if (hangupAfterMs_ > 0 && hangupScheduledFor_ != id) {   // 自动化测试：接通后延时挂断
                hangupScheduledFor_ = id;
                QTimer::singleShot(hangupAfterMs_, this, [this, id]() {
                    if (activeCallId_ == id) doHangup();
                });
            }
        } else if (st == PJSIP_INV_STATE_DISCONNECTED) {
            if (id == activeCallId_) activeCallId_ = -1;
            if (id == incomingCallId_) {
                incomingCallId_ = -1;
                incomingHasVideo_ = false;
                incomingLabel_->setText("（来电已撤销）");
            }
            videoLabel_->setText("视频：未接通");
            remoteBtn_->setEnabled(false);
            iceLabel_->setText("链路：-");
            stateLabel_->setText(QString("状态：空闲  (上次结束: %1 %2)").arg(code).arg(reason));
            setCallControls(activeCallId_ >= 0, incomingCallId_ >= 0);
        } else if (st == PJSIP_INV_STATE_EARLY) {
            stateLabel_->setText(QString("状态：振铃中 #%1").arg(id));
        } else if (st == PJSIP_INV_STATE_CALLING || st == PJSIP_INV_STATE_CONNECTING) {
            stateLabel_->setText(QString("状态：呼叫中 #%1").arg(id));
        }
        return;
    }

    if (kind == "MEDIA") {
        const bool on = f.value(2).toInt() == 1;
        appendLog(on ? QString("呼叫 #%1 音频媒体流已接通（双向语音）").arg(f.value(1))
                     : QString("呼叫 #%1 音频媒体流停止").arg(f.value(1)));
        return;
    }

    if (kind == "VIDEO") {
        const bool on = f.value(2).toInt() == 1;
        if (on) {
            videoLabel_->setText(QString("视频：已接通（呼叫 #%1，对端画面见独立窗口）").arg(f.value(1)));
            remoteBtn_->setEnabled(true);
            appendLog(QString("呼叫 #%1 视频流已接通（VP8/RTP 双向）").arg(f.value(1)));
        } else {
            videoLabel_->setText("视频：未接通");
            remoteBtn_->setEnabled(false);
            appendLog(QString("呼叫 #%1 视频流停止").arg(f.value(1)));
        }
        return;
    }

    if (kind == "PREVIEW") {
        const bool on = f.value(1).toInt() == 1;
        if (previewBtn_->isChecked() != on) previewBtn_->setChecked(on);
        appendLog(on ? "本地预览已打开（独立小窗）" : "本地预览已关闭");
        return;
    }

    if (kind == "NAT") {
        // NAT|ICE=1|STUN=host:port|TURN=host:port|TURNUSER=u|HOSTCANDS=-1
        const QString ice = f.value(1).section('=', 1);
        const QString stun = f.value(2).section('=', 1);
        const QString turn = f.value(3).section('=', 1);
        const QString host = f.value(5).section('=', 1);
        QString desc = ice == "1" ? "ICE 启用" : "ICE 未启用";
        if (!stun.isEmpty()) desc += QString("，STUN %1").arg(stun);
        if (!turn.isEmpty()) desc += QString("，TURN %1").arg(turn);
        if (host == "0") desc += "，不发 host 候选（强制中继）";
        natLabel_->setText("NAT：" + desc);
        appendLog("NAT 配置：" + desc);
        return;
    }

    if (kind == "ERROR") {
        appendLog("错误：" + f.value(1));
        return;
    }

    appendLog(line);
}
