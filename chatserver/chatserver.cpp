#include "chatserver.h"

#include "clientsession.h"
#include "constants.h"
#include "protocol.h"

#include <QHostAddress>
#include <QTcpSocket>

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent)
{
    // 线程池线程数 = 同时能服务的连接数：每条连接占一个线程（阻塞式收发），
    // 超出部分在池里排队，因此这里直接把它设成允许的最大客户端数。
    m_pool.setMaxThreadCount(Const::kMaxClients);
    m_pool.setExpiryTimeout(30000);
}

ChatServer::~ChatServer()
{
    stop();
}

bool ChatServer::start(quint16 port, QString *err)
{
    if (isListening())
        return true;

    QHostAddress address = QHostAddress::AnyIPv4;
    if (!listen(address, port)) {
        if (err)
            *err = errorString();
        return false;
    }
    return true;
}

void ChatServer::stop()
{
    if (!isListening())
        return;

    close();   // 先停止 accept，新连接立刻被拒绝

    const QVector<SessionInfo> snapshot = m_registry.all();
    for (const SessionInfo &info : snapshot)
        info.box->requestStop();   // 通知每个会话线程把队列写完后退出

    // 等待线程池把在跑的会话收尾，避免主窗口析构后仍有工作线程 emit 信号
    m_pool.waitForDone(3000);
}

bool ChatServer::sendTo(quint64 id, const QJsonObject &obj)
{
    SessionInfo *info = m_registry.find(id);
    if (!info || !info->box)
        return false;
    return info->box->push(Proto::pack(obj));
}

int ChatServer::broadcast(const QJsonObject &obj, quint64 excludeId)
{
    const QByteArray frame = Proto::pack(obj);
    int sent = 0;
    // 先取快照再逐个投递：投递过程中不会有新会话插进来，保证「不多不少」
    const QVector<SessionInfo> snapshot = m_registry.all();
    for (const SessionInfo &info : snapshot) {
        if (info.id == excludeId)
            continue;
        if (info.box && info.box->push(frame))
            ++sent;
    }
    return sent;
}

void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    if (m_registry.connectionCount() >= Const::kMaxClients) {
        rejectConnection(socketDescriptor, QStringLiteral("服务器连接数已满"));
        return;
    }

    auto box = MailboxPtr::create(Const::kQueueSlots);
    const quint64 id = m_registry.add(QString(), QString(), box);

    auto *session = new ClientSession(id, socketDescriptor, box);
    connect(session, &ClientSession::socketReady, this,
            [this, id](quint64, const QString &peer, const QString &threadInfo) {
                m_registry.setConnectInfo(id, peer, threadInfo);
                emit sessionConnected(id, peer, threadInfo);
            });
    connect(session, &ClientSession::loginRequested, this, &ChatServer::loginRequested);
    connect(session, &ClientSession::chatReceived, this, &ChatServer::chatReceived);
    connect(session, &ClientSession::privateReceived, this, &ChatServer::privateReceived);
    connect(session, &ClientSession::sessionClosed, this, &ChatServer::sessionDisconnected);
    connect(session, &ClientSession::logLine, this, [this, id](quint64, const QString &text) {
        emit logMessage(QStringLiteral("会话 #%1 %2").arg(id).arg(text));
    });

    m_pool.start(session);
}

void ChatServer::rejectConnection(qintptr socketDescriptor, const QString &reason)
{
    // 服务端主动拒绝：用一个临时 socket 把原因发出去再关闭
    QTcpSocket socket;
    if (socket.setSocketDescriptor(socketDescriptor)) {
        socket.write(Proto::pack(Proto::makeError(reason)));
        socket.waitForBytesWritten(300);
        socket.disconnectFromHost();
        socket.waitForDisconnected(300);
        socket.close();
    }
    emit logMessage(QStringLiteral("拒绝连接：%1").arg(reason));
}
