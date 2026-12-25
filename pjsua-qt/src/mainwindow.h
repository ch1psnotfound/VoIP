#pragma once

#include <QMainWindow>
#include <QLineEdit>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QCheckBox>
#include <QTimer>

#include <string>

#include "sipclient.h"

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(unsigned port, const QString &idUri,
                        bool autoStart = false, const QString &autoCall = QString(),
                        bool autoAnswer = false, bool nullAudio = false,
                        bool videoCall = false, int videoDev = -1,
                        bool autoPreview = false,
                        int answerDelayMs = 0, bool autoReject = false,
                        int hangupAfterMs = 0, int posX = -1, int posY = -1,
                        const NatOptions &nat = NatOptions(),
                        QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void buildUi();
    void startEngine();
    void doCall();
    void doAnswer();
    void doReject();
    void doHangup();
    void doPreview(bool on);
    void doStopPreview();
    void applyEvent(const QString &line);
    void appendLog(const QString &text);
    void setCallControls(bool calling, bool incoming);

    SipEngine engine_;

    QLineEdit *idEdit_ = nullptr;
    QLineEdit *regEdit_ = nullptr;
    QLineEdit *targetEdit_ = nullptr;
    QSpinBox *portSpin_ = nullptr;
    QPushButton *startBtn_ = nullptr;
    QPushButton *callBtn_ = nullptr;
    QPushButton *hangupBtn_ = nullptr;
    QPushButton *answerBtn_ = nullptr;
    QPushButton *rejectBtn_ = nullptr;
    QLabel *localLabel_ = nullptr;
    QLabel *incomingLabel_ = nullptr;
    QLabel *stateLabel_ = nullptr;
    QLabel *videoLabel_ = nullptr;
    QLabel *natLabel_ = nullptr;
    QLabel *iceLabel_ = nullptr;
    QPlainTextEdit *logView_ = nullptr;

    // 视频相关控件
    QCheckBox *videoCheck_ = nullptr;
    QPushButton *previewBtn_ = nullptr;
    QPushButton *remoteBtn_ = nullptr;

    bool autoAnswer_ = false;
    bool autoCall_ = false;
    bool nullAudio_ = false;
    bool autoVideo_ = false;
    bool autoPreview_ = false;
    int videoDev_ = -1;
    int answerDelayMs_ = 0;
    bool autoReject_ = false;
    int hangupAfterMs_ = 0;
    int hangupScheduledFor_ = -1;
    bool incomingHasVideo_ = false;
    QString autoCallUri_;
    int activeCallId_ = -1;
    int incomingCallId_ = -1;
    bool started_ = false;
};
