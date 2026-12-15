#include "demo.h"

#include "constants.h"

#include <QApplication>
#include <QFile>
#include <QHostAddress>
#include <QStringList>
#include <QTcpServer>
#include <QTimer>

static void applyStyleSheet(QApplication &app)
{
    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
}

// 演示程序：一个进程里同时开服务器窗口与多个客户端窗口，用真实 TCP 环回通信跑剧本。
//   --shots <dir>   关键节点截图目录
//   --frames <dir>  视频帧目录（逐张 PNG，不传则只截图）
//   --video <file>  边跑边把每帧真实界面喂给 ffmpeg，直接产出 MP4
//   --fps <n>       --video 的帧率（默认 20）
//   --logdir <dir>  服务器日志目录
//   --port <n>      使用端口（默认 8888）
//   --stress <n>    压测模式：3 个客户端各发 n 条，核对收帧数量
int main(int argc, char *argv[])
{
    qputenv("QT_ENABLE_HIGHDPI_SCALING", "0");   // 截图按 1:1 像素抓取，避免缩放糊掉
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室演示"));
    applyStyleSheet(app);

    const QStringList args = app.arguments();
    auto argValue = [&args](const QString &key, const QString &fallback = QString()) {
        const int pos = args.indexOf(key);
        if (pos >= 0 && pos + 1 < args.size())
            return args.at(pos + 1);
        return fallback;
    };

    const QString shotDir = argValue(QStringLiteral("--shots"), QStringLiteral("screenshots"));
    const QString frameDir = argValue(QStringLiteral("--frames"));
    const QString videoPath = argValue(QStringLiteral("--video"));
    const int fps = argValue(QStringLiteral("--fps"), QStringLiteral("20")).toInt();
    const QString logDir = argValue(QStringLiteral("--logdir"));
    const quint16 port = static_cast<quint16>(argValue(QStringLiteral("--port"),
                                                       QString::number(Const::kDefaultPort))
                                                  .toUShort());

    if (args.contains(QStringLiteral("--stress"))) {
        const int perClient = argValue(QStringLiteral("--stress"), QStringLiteral("200")).toInt();
        ChatDemo demo(shotDir, QString(), nullptr);
        demo.setLogDir(logDir);
        demo.setPort(port);
        QObject::connect(&demo, &ChatDemo::finished, &app, [&app](int code) {
            QTimer::singleShot(100, &app, [&app, code]() { app.exit(code); });
        });
        demo.startStress(perClient);
        return app.exec();
    }

    // 端口预检：被占用时直接退出，避免演示被模态错误框卡住
    QTcpServer probe;
    if (!probe.listen(QHostAddress::AnyIPv4, port)) {
        fprintf(stderr, "端口 %u 已被占用，演示取消\n", static_cast<unsigned>(port));
        return 3;
    }
    probe.close();

    ChatDemo demo(shotDir, frameDir, nullptr);
    demo.setLogDir(logDir);
    demo.setPort(port);
    demo.setVideoPath(videoPath);
    demo.setVideoFps(fps);
    QObject::connect(&demo, &ChatDemo::finished, &app, [&app](int code) {
        QTimer::singleShot(300, &app, [&app, code]() { app.exit(code); });
    });
    demo.startScenario();
    return app.exec();
}
