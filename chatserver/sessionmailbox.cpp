#include "sessionmailbox.h"

#include <QMutexLocker>

SessionMailbox::SessionMailbox(int capacity)
    : m_freeSlots(capacity)
    , m_usedSlots(0)
{
    // 预分配两个信号量的计数：空闲槽位 = 队列容量，待发帧 = 0
    // 注意：形参不能叫 slots —— Qt 的 slots 是关键字宏，会把 m_freeSlots(slots) 替换成
    // m_freeSlots()，信号量初值变成 0，之后每次 push 都抢不到槽位，表现为「服务器一条消息都不回」。
}

bool SessionMailbox::push(const QByteArray &frame)
{
    if (m_stop.loadAcquire())
        return false;

    // 先抢一个空槽（最多等 60ms）：抢不到说明这个客户端积压太多，直接丢帧并记账
    if (!m_freeSlots.tryAcquire(1, 60)) {
        m_dropped.fetchAndAddRelaxed(1);
        return false;
    }
    if (m_stop.loadAcquire()) {   // 抢到槽之后连接可能刚好被关闭
        m_freeSlots.release(1);
        return false;
    }
    {
        QMutexLocker locker(&m_lock);
        m_frames.enqueue(frame);
    }
    m_usedSlots.release(1);
    return true;
}

bool SessionMailbox::pop(QByteArray *frame, int timeoutMs)
{
    if (!m_usedSlots.tryAcquire(1, timeoutMs))
        return false;

    QMutexLocker locker(&m_lock);
    if (m_frames.isEmpty()) {          // 理论上不会发生，防止计数错乱时崩溃
        locker.unlock();
        m_freeSlots.release(1);
        return false;
    }
    *frame = m_frames.dequeue();
    locker.unlock();

    m_freeSlots.release(1);            // 出队后归还槽位，生产者才能继续投递
    m_delivered.fetchAndAddRelaxed(1);
    return true;
}

void SessionMailbox::requestStop()
{
    m_stop.storeRelease(1);
}

bool SessionMailbox::stopRequested() const
{
    return m_stop.loadAcquire() != 0;
}

int SessionMailbox::pending() const
{
    QMutexLocker locker(&m_lock);
    return m_frames.size();
}

quint64 SessionMailbox::delivered() const
{
    return m_delivered.loadAcquire();
}

quint64 SessionMailbox::dropped() const
{
    return m_dropped.loadAcquire();
}
