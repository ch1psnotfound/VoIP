#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>

#include "mainwindow.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("PJSIP-Qt VoIP Client");
    app.setOrganizationName("Lab");

    QCommandLineParser parser;
    parser.setApplicationDescription("基于 PJSIP(pjsua2) 与 Qt Widgets 的 SIP 语音/视频客户端");
    parser.addHelpOption();
    QCommandLineOption portOpt({"p", "port"}, "本地 UDP 监听端口", "port", "5060");
    QCommandLineOption idOpt({"i", "id"}, "本机 SIP 地址", "uri", "sip:me@127.0.0.1");
    QCommandLineOption autoStartOpt({"a", "auto-start"}, "启动后自动开启 SIP 引擎（测试用）");
    QCommandLineOption callOpt("call", "启动后自动呼叫该地址（测试用）", "uri");
    QCommandLineOption autoAnswerOpt("auto-answer", "自动接听来电（测试用）");
    QCommandLineOption nullAudioOpt("null-audio", "使用空音频设备（自动化测试用）");
    QCommandLineOption videoOpt("video", "自动呼叫时带上视频（测试用，配合 --call）");
    QCommandLineOption videoDevOpt("video-dev", "视频采集设备号（3=彩条源，免摄像头；缺省=默认相机）", "id");
    QCommandLineOption previewOpt("preview", "启动后自动打开本地预览窗口（测试用）");
    QCommandLineOption answerDelayOpt("answer-delay", "自动接听前等待的毫秒数（测试用，让 180 Ringing 出现在抓包中）", "ms", "0");
    QCommandLineOption hangupAfterOpt("hangup-after", "接通后自动挂断的毫秒数（测试用）", "ms", "0");
    QCommandLineOption autoRejectOpt("auto-reject", "收到来电自动拒接（测试用，产生 603）");
    QCommandLineOption posOpt("pos", "主窗口左上角坐标 x,y（测试用，避免双实例窗口重叠）", "x,y");
    parser.addOption(portOpt);
    parser.addOption(idOpt);
    parser.addOption(autoStartOpt);
    parser.addOption(callOpt);
    parser.addOption(autoAnswerOpt);
    parser.addOption(nullAudioOpt);
    parser.addOption(videoOpt);
    parser.addOption(videoDevOpt);
    parser.addOption(previewOpt);
    parser.addOption(answerDelayOpt);
    parser.addOption(hangupAfterOpt);
    parser.addOption(autoRejectOpt);
    parser.addOption(posOpt);
    parser.process(app);

    bool ok = false;
    unsigned port = parser.value(portOpt).toUInt(&ok);
    if (!ok || port == 0 || port > 65535) port = 5060;

    int answerDelay = parser.value(answerDelayOpt).toInt();
    if (answerDelay < 0) answerDelay = 0;
    int hangupAfter = parser.value(hangupAfterOpt).toInt();
    if (hangupAfter < 0) hangupAfter = 0;
    int posX = -1, posY = -1;
    if (parser.isSet(posOpt)) {
        const QStringList xy = parser.value(posOpt).split(',');
        if (xy.size() == 2) { posX = xy[0].toInt(); posY = xy[1].toInt(); }
    }

    int videoDev = -1;
    if (parser.isSet(videoDevOpt)) {
        bool vok = false;
        int v = parser.value(videoDevOpt).toInt(&vok);
        if (vok) videoDev = v;
    }

    MainWindow w(port, parser.value(idOpt),
                 parser.isSet(autoStartOpt),
                 parser.value(callOpt),
                 parser.isSet(autoAnswerOpt),
                 parser.isSet(nullAudioOpt),
                 parser.isSet(videoOpt),
                 videoDev,
                 parser.isSet(previewOpt),
                 answerDelay,
                 parser.isSet(autoRejectOpt),
                 hangupAfter,
                 posX, posY);
    w.show();
    return app.exec();
}
