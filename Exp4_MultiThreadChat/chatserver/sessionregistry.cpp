#include "sessionregistry.h"

#include <QDateTime>

quint64 SessionRegistry::add(const QString &peer, const QString &threadInfo, const MailboxPtr &box)
{
    SessionInfo info;
    info.id = m_nextId++;
    info.peer = peer;
    info.threadInfo = threadInfo;
    info.box = box;
    info.connectedAt = QDateTime::currentMSecsSinceEpoch();
    m_sessions.insert(info.id, info);
    ++m_total;
    return info.id;
}

void SessionRegistry::setConnectInfo(quint64 id, const QString &peer, const QString &threadInfo)
{
    if (SessionInfo *info = find(id)) {
        info->peer = peer;
        info->threadInfo = threadInfo;
    }
}

void SessionRegistry::countFrame(quint64 id)
{
    if (SessionInfo *info = find(id))
        ++info->rxFrames;
}

void SessionRegistry::remove(quint64 id)
{
    m_sessions.remove(id);
}

SessionInfo *SessionRegistry::find(quint64 id)
{
    auto it = m_sessions.find(id);
    return it == m_sessions.end() ? nullptr : &it.value();
}

SessionInfo *SessionRegistry::findByNick(const QString &nick)
{
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it.value().nick == nick)
            return &it.value();
    }
    return nullptr;
}

bool SessionRegistry::nickTaken(const QString &nick) const
{
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it) {
        if (it.value().nick == nick)
            return true;
    }
    return false;
}

void SessionRegistry::setNick(quint64 id, const QString &nick)
{
    if (SessionInfo *info = find(id))
        info->nick = nick;
}

QStringList SessionRegistry::nicks() const
{
    QStringList list;
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it) {
        if (it.value().loggedIn())
            list.append(it.value().nick);
    }
    list.sort(Qt::CaseInsensitive);
    return list;
}

QVector<SessionInfo> SessionRegistry::all() const
{
    QVector<SessionInfo> list;
    list.reserve(m_sessions.size());
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it)
        list.append(it.value());
    return list;
}

int SessionRegistry::onlineCount() const
{
    int n = 0;
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it) {
        if (it.value().loggedIn())
            ++n;
    }
    return n;
}
