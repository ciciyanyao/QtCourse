#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QStringList>

// 解析后的协议帧。用它而不是裸 QJsonObject 在信号里传递，有两个好处：
// 1) 自定义结构体显式 Q_DECLARE_METATYPE 后可以安全地走跨线程排队连接；
// 2) 界面层不再关心 JSON 字段名，协议改动只影响一处。
struct ChatFrame
{
    QString type;
    QString name;
    QString from;
    QString to;
    QString text;
    QString time;
    QString reason;
    QStringList users;
    qint64 seq = 0;
};
Q_DECLARE_METATYPE(ChatFrame)

// 聊天室应用层协议：一行一条紧凑 JSON，以 '\n' 结束。
// 服务器与客户端共用同一份实现，保证两边的字段名不会各写一套。
namespace Proto {

// 消息类型（type 字段取值）
inline const QString kTypeLogin = QStringLiteral("login");
inline const QString kTypeLoginOk = QStringLiteral("login_ok");
inline const QString kTypeLoginFail = QStringLiteral("login_fail");
inline const QString kTypeChat = QStringLiteral("chat");
inline const QString kTypePrivate = QStringLiteral("private");
inline const QString kTypeSystem = QStringLiteral("system");
inline const QString kTypeUserList = QStringLiteral("userlist");
inline const QString kTypeError = QStringLiteral("error");
inline const QString kTypeQuit = QStringLiteral("quit");
inline const QString kTypePing = QStringLiteral("ping");
inline const QString kTypePong = QStringLiteral("pong");

QString nowTime();    // 聊天显示用：HH:mm:ss
QString nowStamp();   // 日志用：yyyy-MM-dd HH:mm:ss.zzz

QByteArray pack(const QJsonObject &obj);                    // 紧凑 JSON + '\n'
bool unpack(const QByteArray &line, QJsonObject *obj);      // 解析一行，坏包返回 false
ChatFrame toFrame(const QJsonObject &obj);                  // JSON 对象 → 协议帧

QJsonObject makeLogin(const QString &nick);
QJsonObject makeLoginOk(const QString &nick, const QStringList &users);
QJsonObject makeLoginFail(const QString &reason);
QJsonObject makeChat(const QString &from, const QString &text, const QString &time, qint64 seq);
QJsonObject makePrivate(const QString &from, const QString &to, const QString &text, const QString &time);
QJsonObject makeSystem(const QString &text, const QStringList &users);
QJsonObject makeUserList(const QStringList &users);
QJsonObject makeError(const QString &text);
QJsonObject makeQuit();

// 昵称校验：非空、长度上限、不含空白与控制字符
bool validNick(const QString &nick, QString *err);

}  // namespace Proto
