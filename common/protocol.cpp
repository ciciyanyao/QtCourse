#include "protocol.h"
#include "constants.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>

namespace Proto {

QString nowTime()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

QString nowStamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
}

QByteArray pack(const QJsonObject &obj)
{
    QByteArray out = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    out.append('\n');
    return out;
}

bool unpack(const QByteArray &line, QJsonObject *obj)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    if (obj)
        *obj = doc.object();
    return true;
}

ChatFrame toFrame(const QJsonObject &obj)
{
    ChatFrame frame;
    frame.type = obj.value(QStringLiteral("type")).toString();
    frame.name = obj.value(QStringLiteral("name")).toString();
    frame.from = obj.value(QStringLiteral("from")).toString();
    frame.to = obj.value(QStringLiteral("to")).toString();
    frame.text = obj.value(QStringLiteral("text")).toString();
    frame.time = obj.value(QStringLiteral("time")).toString();
    frame.reason = obj.value(QStringLiteral("reason")).toString();
    frame.seq = static_cast<qint64>(obj.value(QStringLiteral("seq")).toDouble());
    const QJsonArray arr = obj.value(QStringLiteral("users")).toArray();
    for (const QJsonValue &value : arr)
        frame.users.append(value.toString());
    return frame;
}

QJsonObject makeLogin(const QString &nick)
{
    return QJsonObject{{QStringLiteral("type"), kTypeLogin},
                       {QStringLiteral("name"), nick},
                       {QStringLiteral("version"), Const::kAppVersion}};
}

QJsonObject makeLoginOk(const QString &nick, const QStringList &users)
{
    QJsonArray arr;
    for (const QString &u : users)
        arr.append(u);
    return QJsonObject{{QStringLiteral("type"), kTypeLoginOk},
                       {QStringLiteral("name"), nick},
                       {QStringLiteral("users"), arr},
                       {QStringLiteral("time"), nowTime()}};
}

QJsonObject makeLoginFail(const QString &reason)
{
    return QJsonObject{{QStringLiteral("type"), kTypeLoginFail},
                       {QStringLiteral("reason"), reason}};
}

QJsonObject makeChat(const QString &from, const QString &text, const QString &time, qint64 seq)
{
    return QJsonObject{{QStringLiteral("type"), kTypeChat},
                       {QStringLiteral("from"), from},
                       {QStringLiteral("text"), text},
                       {QStringLiteral("time"), time},
                       {QStringLiteral("seq"), static_cast<double>(seq)}};
}

QJsonObject makePrivate(const QString &from, const QString &to, const QString &text, const QString &time)
{
    return QJsonObject{{QStringLiteral("type"), kTypePrivate},
                       {QStringLiteral("from"), from},
                       {QStringLiteral("to"), to},
                       {QStringLiteral("text"), text},
                       {QStringLiteral("time"), time}};
}

QJsonObject makeSystem(const QString &text, const QStringList &users)
{
    QJsonArray arr;
    for (const QString &u : users)
        arr.append(u);
    return QJsonObject{{QStringLiteral("type"), kTypeSystem},
                       {QStringLiteral("text"), text},
                       {QStringLiteral("time"), nowTime()},
                       {QStringLiteral("users"), arr}};
}

QJsonObject makeUserList(const QStringList &users)
{
    QJsonArray arr;
    for (const QString &u : users)
        arr.append(u);
    return QJsonObject{{QStringLiteral("type"), kTypeUserList},
                       {QStringLiteral("users"), arr},
                       {QStringLiteral("time"), nowTime()}};
}

QJsonObject makeError(const QString &text)
{
    return QJsonObject{{QStringLiteral("type"), kTypeError},
                       {QStringLiteral("text"), text},
                       {QStringLiteral("time"), nowTime()}};
}

QJsonObject makeQuit()
{
    return QJsonObject{{QStringLiteral("type"), kTypeQuit}};
}

bool validNick(const QString &nick, QString *err)
{
    if (nick.isEmpty()) {
        if (err)
            *err = QStringLiteral("昵称不能为空");
        return false;
    }
    if (nick.size() > Const::kMaxNickLen) {
        if (err)
            *err = QStringLiteral("昵称最多 %1 个字符").arg(Const::kMaxNickLen);
        return false;
    }
    static const QRegularExpression kIllegal(QStringLiteral("[\\s\\p{Cntrl}]+"));
    if (nick.contains(kIllegal)) {
        if (err)
            *err = QStringLiteral("昵称不能包含空格或控制字符");
        return false;
    }
    if (nick.startsWith(QLatin1Char('/'))) {
        if (err)
            *err = QStringLiteral("昵称不能以 / 开头");
        return false;
    }
    return true;
}

}  // namespace Proto
