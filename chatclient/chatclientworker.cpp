#include "chatclientworker.h"

#include "constants.h"
#include "protocol.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QJsonDocument>
#include <QTcpSocket>
#include <QThread>

ChatClientWorker::ChatClientWorker(QObject *parent)
    : QObject(parent)
{
    // 协议帧要经过跨线程排队连接送回界面线程，必须先把类型注册进元类型系统
    qRegisterMetaType<ChatFrame>("ChatFrame");
}

ChatClientWorker::~ChatClientWorker()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
        m_socket = nullptr;
    }
}

void ChatClientWorker::startConnect(const QString &host, quint16 port, const QString &nick)
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_buffer.clear();
    m_nick = nick;

    // 关键：socket 在这里（工作线程）创建，所以它的读写与事件都归工作线程，
    // 界面线程不会直接碰它，也就不存在跨线程操作 socket 的问题。
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &ChatClientWorker::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClientWorker::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClientWorker::onReadyRead);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ChatClientWorker::onSocketError);

    emit stateChanged(QStringLiteral("connecting"),
                      QStringLiteral("%1:%2（工作线程 0x%3）")
                          .arg(host)
                          .arg(port)
                          .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
    m_socket->connectToHost(host, port);
}

void ChatClientWorker::onConnected()
{
    emit stateChanged(QStringLiteral("connected"), m_socket->peerAddress().toString());
    writeFrame(Proto::makeLogin(m_nick));   // 连接成功先登录，等服务器回 login_ok
}

void ChatClientWorker::onDisconnected()
{
    QString detail = m_socket ? m_socket->errorString() : QString();
    if (detail.isEmpty() || detail == QStringLiteral("Unknown error"))
        detail = QStringLiteral("服务端关闭了连接");
    emit stateChanged(QStringLiteral("closed"), detail);
}

void ChatClientWorker::onSocketError()
{
    if (!m_socket)
        return;
    emit stateChanged(QStringLiteral("failed"), m_socket->errorString());
}

void ChatClientWorker::onReadyRead()
{
    if (!m_socket)
        return;

    m_buffer.append(m_socket->readAll());
    int newline = -1;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(newline);
        m_buffer.remove(0, newline + 1);
        if (line.trimmed().isEmpty())
            continue;

        QJsonObject frame;
        if (!Proto::unpack(line, &frame)) {
            emit logLine(QStringLiteral("丢弃非法 JSON 帧（%1 字节）").arg(line.size()));
            continue;
        }
        emit frameReceived(Proto::toFrame(frame));
    }
}

void ChatClientWorker::sendChat(const QString &text)
{
    writeFrame(Proto::makeChat(m_nick, text, Proto::nowTime(), 0));
}

void ChatClientWorker::sendPrivate(const QString &to, const QString &text)
{
    writeFrame(Proto::makePrivate(m_nick, to, text, Proto::nowTime()));
}

void ChatClientWorker::disconnectFromServer()
{
    if (!m_socket)
        return;
    writeFrame(Proto::makeQuit());
    m_socket->flush();
    m_socket->disconnectFromHost();
}

void ChatClientWorker::abortConnection()
{
    if (!m_socket)
        return;
    // abort() 直接丢包关闭（RST），服务器那边表现为异常断开
    m_socket->abort();
    emit stateChanged(QStringLiteral("closed"), QStringLiteral("本端主动中止（模拟异常退出）"));
}

void ChatClientWorker::writeFrame(const QJsonObject &frame)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(Proto::pack(frame));
    m_socket->flush();
}
