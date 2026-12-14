#include "clientsession.h"

#include "constants.h"
#include "protocol.h"

#include <QAbstractSocket>
#include <QJsonObject>
#include <QTcpSocket>
#include <QThread>

ClientSession::ClientSession(quint64 id, qintptr socketDescriptor, const MailboxPtr &box)
    : m_id(id)
    , m_socketDescriptor(socketDescriptor)
    , m_box(box)
{
    setAutoDelete(true);   // run() 结束后由线程池销毁本对象
}

ClientSession::~ClientSession() = default;

void ClientSession::run()
{
    const QString threadInfo =
        QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);

    // socket 在本线程（线程池线程）内创建，归属本线程，之后所有读写都在本线程完成
    QTcpSocket socket;
    if (!socket.setSocketDescriptor(m_socketDescriptor)) {
        emit sessionClosed(m_id, QStringLiteral("接管 socket 失败：%1").arg(socket.errorString()));
        return;
    }

    const QString peer = QStringLiteral("%1:%2")
                             .arg(socket.peerAddress().toString())
                             .arg(socket.peerPort());
    emit socketReady(m_id, peer, threadInfo);

    QByteArray buffer;
    QString reason = QStringLiteral("连接已关闭");
    bool stopAfterFlush = false;

    while (true) {
        // 1) 先把出站队列抽干（主线程投递的广播/系统消息都在这里写出）
        //    注意：本线程没有事件循环，write() 只是进缓冲，必须 flush() 才会真正发出去
        QByteArray out;
        while (m_box->pop(&out, 0)) {
            if (socket.write(out) < 0) {
                reason = QStringLiteral("写入失败：%1").arg(socket.errorString());
                stopAfterFlush = true;
                break;
            }
            socket.flush();
        }
        if (stopAfterFlush)
            break;

        if (m_box->stopRequested()) {
            // 关闭前把队列里剩下的帧（例如登录失败原因）尽量写完，避免对端只看到连接被重置
            QByteArray tail;
            int guard = 0;
            while (m_box->pop(&tail, 0) && ++guard < Const::kQueueSlots)
                socket.write(tail);
            socket.flush();
            reason = QStringLiteral("服务器主动断开");
            break;
        }

        // 2) 再等上行数据，最多等 kPollMs 毫秒，保证出站延迟不超过这个量级
        if (!socket.waitForReadyRead(Const::kPollMs)) {
            if (socket.state() != QAbstractSocket::ConnectedState) {
                reason = socket.errorString().isEmpty() ? QStringLiteral("对端关闭连接")
                                                        : socket.errorString();
                break;
            }
            continue;
        }

        buffer.append(socket.readAll());
        if (buffer.size() > Const::kMaxBufferedBytes) {
            reason = QStringLiteral("未成帧数据超过上限，强制断开");
            break;
        }

        int newline = -1;
        while ((newline = buffer.indexOf('\n')) >= 0) {
            const QByteArray line = buffer.left(newline);
            buffer.remove(0, newline + 1);
            if (line.trimmed().isEmpty())
                continue;
            handleFrame(line);
            if (m_box->stopRequested()) {   // 客户端发来 quit
                reason = QStringLiteral("客户端主动退出");
                stopAfterFlush = true;
                break;
            }
        }

        if (stopAfterFlush) {
            QByteArray tail;
            while (m_box->pop(&tail, 0))
                socket.write(tail);
            break;
        }
    }

    m_box->requestStop();
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForDisconnected(200);
    socket.close();

    emit sessionClosed(m_id, reason);
}

void ClientSession::handleFrame(const QByteArray &line)
{
    QJsonObject obj;
    if (!Proto::unpack(line, &obj)) {
        emit logLine(m_id, QStringLiteral("丢弃非法 JSON 帧（%1 字节）").arg(line.size()));
        return;
    }

    const QString type = obj.value(QStringLiteral("type")).toString();
    if (type == Proto::kTypeLogin) {
        emit loginRequested(m_id, obj.value(QStringLiteral("name")).toString());
    } else if (type == Proto::kTypeChat) {
        emit chatReceived(m_id,
                          obj.value(QStringLiteral("text")).toString(),
                          obj.value(QStringLiteral("time")).toString());
    } else if (type == Proto::kTypePrivate) {
        emit privateReceived(m_id,
                             obj.value(QStringLiteral("to")).toString(),
                             obj.value(QStringLiteral("text")).toString(),
                             obj.value(QStringLiteral("time")).toString());
    } else if (type == Proto::kTypePing) {
        m_box->push(Proto::pack(QJsonObject{{QStringLiteral("type"), Proto::kTypePong},
                                           {QStringLiteral("time"), Proto::nowTime()}}));
    } else if (type == Proto::kTypeQuit) {
        m_box->requestStop();
    } else {
        emit logLine(m_id, QStringLiteral("忽略未知消息类型：%1").arg(type));
    }
}
