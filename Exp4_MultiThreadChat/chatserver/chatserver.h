#pragma once

#include "sessionregistry.h"

#include <QJsonObject>
#include <QTcpServer>
#include <QThreadPool>

class ClientSession;

// 服务器：主线程只做「accept + 路由 + 扇出」，每条连接的收发都在线程池线程里完成。
// 继承 QTcpServer 并重写 incomingConnection，是为了拿到原始 socket 描述符，
// 直接交给工作线程接管，避免把 socket 建在主线程再跨线程读写。
class ChatServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool start(quint16 port, QString *err);
    void stop();
    bool running() const { return isListening(); }

    SessionRegistry *registry() { return &m_registry; }
    QThreadPool *pool() { return &m_pool; }

    // 向单个/全部在线会话投递一条消息，返回实际投递成功的会话数
    bool sendTo(quint64 id, const QJsonObject &obj);
    int broadcast(const QJsonObject &obj, quint64 excludeId = 0);

signals:
    void logMessage(const QString &text);
    void sessionConnected(quint64 id, const QString &peer, const QString &threadInfo);
    void sessionDisconnected(quint64 id, const QString &reason);
    void loginRequested(quint64 id, const QString &nick);
    void chatReceived(quint64 id, const QString &text, const QString &time);
    void privateReceived(quint64 id, const QString &to, const QString &text, const QString &time);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private:
    void rejectConnection(qintptr socketDescriptor, const QString &reason);

    QThreadPool m_pool;
    SessionRegistry m_registry;
};
