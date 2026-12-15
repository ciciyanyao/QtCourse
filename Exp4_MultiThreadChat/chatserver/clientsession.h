#pragma once

#include "sessionmailbox.h"

#include <QAtomicInt>
#include <QObject>
#include <QRunnable>
#include <QString>

// 一个客户端连接 = 一个 QRunnable，交给 QThreadPool 执行。
// 这个类同时是 QObject（为了 emit 信号回主线程）和 QRunnable（为了进线程池）。
// 注意：对象在服务器主线程创建，但 run() 在线程池线程里执行，
// 所以 run() 里创建的 QTcpSocket 属于该工作线程，只能在该线程内读写。
class ClientSession : public QObject, public QRunnable
{
    Q_OBJECT

public:
    ClientSession(quint64 id, qintptr socketDescriptor, const MailboxPtr &box);
    ~ClientSession() override;

    void run() override;

    quint64 id() const { return m_id; }

signals:
    void socketReady(quint64 id, const QString &peer, const QString &threadInfo);
    void loginRequested(quint64 id, const QString &nick);
    void chatReceived(quint64 id, const QString &text, const QString &time);
    void privateReceived(quint64 id, const QString &to, const QString &text, const QString &time);
    void sessionClosed(quint64 id, const QString &reason);
    void logLine(quint64 id, const QString &text);

private:
    void handleFrame(const QByteArray &line);

    quint64 m_id = 0;
    qintptr m_socketDescriptor = -1;
    MailboxPtr m_box;
};
