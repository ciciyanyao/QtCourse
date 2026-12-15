#include "chatwindow.h"
#include "constants.h"

#include <QApplication>
#include <QFile>
#include <QStringList>

static void applyStyleSheet(QApplication &app)
{
    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
}

// 客户端进程入口
//   --host <地址> --port <端口> --nick <昵称> --auto   启动后自动连接
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("多线程聊天室客户端"));
    applyStyleSheet(app);

    const QStringList args = app.arguments();
    ChatWindow window;

    const int hostPos = args.indexOf(QStringLiteral("--host"));
    const int portPos = args.indexOf(QStringLiteral("--port"));
    const int nickPos = args.indexOf(QStringLiteral("--nick"));

    QString host = QStringLiteral("127.0.0.1");
    quint16 port = Const::kDefaultPort;
    QString nick;
    if (hostPos >= 0 && hostPos + 1 < args.size())
        host = args.at(hostPos + 1);
    if (portPos >= 0 && portPos + 1 < args.size())
        port = static_cast<quint16>(args.at(portPos + 1).toUShort());
    if (nickPos >= 0 && nickPos + 1 < args.size())
        nick = args.at(nickPos + 1);

    window.show();
    if (args.contains(QStringLiteral("--auto")) && !nick.isEmpty())
        window.connectToServer(host, port, nick);

    return app.exec();
}
