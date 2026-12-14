#pragma once

#include "protocol.h"

#include <QByteArray>
#include <QObject>
#include <QString>

class QTcpSocket;

// 客户端的工作对象：不继承 QThread，而是 moveToThread 到一条 QThread 上，
// 用 Qt 的事件循环驱动 socket 的 readyRead / disconnected 等信号。
// 界面通过排队连接调用这里的槽，这里通过信号把结果送回界面线程，两边都不碰对方的对象。
class ChatClientWorker : public QObject
{
    Q_OBJECT

public:
    explicit ChatClientWorker(QObject *parent = nullptr);
    ~ChatClientWorker() override;

public slots:
    void startConnect(const QString &host, quint16 port, const QString &nick);
    void sendChat(const QString &text);
    void sendPrivate(const QString &to, const QString &text);
    void disconnectFromServer();   // 正常退出：发 quit 帧再断开
    void abortConnection();        // 异常断开：直接 abort，模拟客户端崩溃

signals:
    // state: connecting / connected / logged / closed / failed
    void stateChanged(const QString &state, const QString &detail);
    void frameReceived(const ChatFrame &frame);
    void logLine(const QString &text);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError();

private:
    void writeFrame(const QJsonObject &frame);

    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    QString m_nick;
};
