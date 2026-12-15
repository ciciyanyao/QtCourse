#pragma once

#include "sessionmailbox.h"

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

// 一条连接的基本信息。只在服务器主线程里读写，因此本身不加锁：
// 需要跨线程共享的只有 MailboxPtr 指向的信箱。
struct SessionInfo
{
    quint64 id = 0;
    QString peer;          // 127.0.0.1:51234
    QString threadInfo;    // 会话线程 id（十六进制）
    QString nick;          // 登录后的昵称，空表示未登录
    MailboxPtr box;
    quint64 rxFrames = 0;  // 该连接上行收到的帧数
    qint64 connectedAt = 0;

    bool loggedIn() const { return !nick.isEmpty(); }
};

// 在线会话注册表：主线程独占，所有增删查都在主线程完成，
// 所以不需要互斥量；广播时先复制一份快照再逐个投递。
class SessionRegistry
{
public:
    quint64 add(const QString &peer, const QString &threadInfo, const MailboxPtr &box);
    void setConnectInfo(quint64 id, const QString &peer, const QString &threadInfo);
    void countFrame(quint64 id);
    void remove(quint64 id);

    SessionInfo *find(quint64 id);
    SessionInfo *findByNick(const QString &nick);
    bool nickTaken(const QString &nick) const;
    void setNick(quint64 id, const QString &nick);

    QStringList nicks() const;
    QVector<SessionInfo> all() const;

    int connectionCount() const { return m_sessions.size(); }
    int onlineCount() const;
    qint64 totalConnections() const { return m_total; }

private:
    QMap<quint64, SessionInfo> m_sessions;
    quint64 m_nextId = 1;
    qint64 m_total = 0;
};
