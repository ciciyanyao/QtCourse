#include "constants.h"
#include "serverwindow.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QStringList>

static void applyStyleSheet(QApplication &app)
{
    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
}

// 服务器进程入口
//   --port <n>       监听端口（默认 8888）
//   --autostart      启动后立即监听
//   --logdir <dir>   日志文件目录
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室服务器"));
    applyStyleSheet(app);

    const QStringList args = app.arguments();
    ServerWindow window;

    const int logPos = args.indexOf(QStringLiteral("--logdir"));
    if (logPos >= 0 && logPos + 1 < args.size())
        window.setLogDir(args.at(logPos + 1));

    quint16 port = Const::kDefaultPort;
    const int portPos = args.indexOf(QStringLiteral("--port"));
    if (portPos >= 0 && portPos + 1 < args.size())
        port = static_cast<quint16>(args.at(portPos + 1).toUShort());

    window.show();
    if (args.contains(QStringLiteral("--autostart")))
        window.startServer(port);

    return app.exec();
}
