#pragma once

#include <QAtomicInt>
#include <QByteArray>
#include <QMutex>
#include <QQueue>
#include <QSemaphore>
#include <QSharedPointer>

// 每个连接一个信箱：主线程（生产者）往里面放待发帧，会话线程（消费者）取出来写 socket。
// 两个 QSemaphore 分别表示「还空几个槽」和「有几帧待发」，配合 QMutex 构成典型的
// 有界缓冲生产者-消费者，队列满时丢弃并计数，避免慢客户端把服务器内存拖爆。
class SessionMailbox
{
public:
    explicit SessionMailbox(int capacity);

    bool push(const QByteArray &frame);              // 任意线程均可调用
    bool pop(QByteArray *frame, int timeoutMs);      // 只由拥有该连接的会话线程调用

    void requestStop();                              // 请求会话线程退出
    bool stopRequested() const;

    int pending() const;         // 队列中待发帧数（仅用于界面展示）
    quint64 delivered() const;   // 已成功交给 socket 的帧数
    quint64 dropped() const;     // 因队列满被丢弃的帧数

private:
    mutable QMutex m_lock;
    QQueue<QByteArray> m_frames;
    QSemaphore m_freeSlots;   // 初始 = slots，pop 后 release
    QSemaphore m_usedSlots;   // 初始 = 0，push 后 release
    QAtomicInt m_stop{0};
    QAtomicInteger<quint64> m_delivered{0};
    QAtomicInteger<quint64> m_dropped{0};
};

using MailboxPtr = QSharedPointer<SessionMailbox>;
