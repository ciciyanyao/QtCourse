#include "demo.h"

#include "chatwindow.h"
#include "constants.h"
#include "serverwindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QTextStream>
#include <QTimer>

namespace {
constexpr int kServerW = 1000;
constexpr int kServerH = 620;
constexpr int kClientW = 540;
constexpr int kClientH = 700;
}  // namespace

ChatDemo::ChatDemo(const QString &shotDir, const QString &frameDir, QObject *parent)
    : QObject(parent)
    , m_shotDir(shotDir)
    , m_frameDir(frameDir)
{
    QDir().mkpath(m_shotDir);
    if (!m_frameDir.isEmpty())
        QDir().mkpath(m_frameDir);
}

ChatDemo::~ChatDemo() = default;

void ChatDemo::prepareWindows(int clientCount)
{
    m_server = new ServerWindow;
    m_server->setQuiet(true);
    m_server->resize(kServerW, kServerH);
    m_server->move(20, 20);
    if (!m_logDir.isEmpty())
        m_server->setLogDir(m_logDir);
    m_server->show();

    for (int i = 0; i < clientCount; ++i) {
        auto *client = new ChatWindow;
        client->resize(kClientW, kClientH);
        client->move(960 + i * 30, 40);
        client->show();
        m_clients.append(client);
    }
    QApplication::processEvents();
}

void ChatDemo::enqueue(int delayMs, std::function<void()> action)
{
    m_steps.append(Step{delayMs, std::move(action)});
}

void ChatDemo::runNext()
{
    if (m_index >= m_steps.size()) {
        finish(m_exitCode);
        return;
    }
    const Step step = m_steps.at(m_index++);
    QTimer::singleShot(step.delayMs, this, [this, step]() {
        if (step.action)
            step.action();
        runNext();
    });
}

void ChatDemo::startScenario()
{
    prepareWindows(3);

    if (!m_frameDir.isEmpty()) {
        m_frameTimer = new QTimer(this);
        m_frameTimer->setInterval(120);
        connect(m_frameTimer, &QTimer::timeout, this, &ChatDemo::tickFrame);
        m_frameTimer->start();
    }

    const QString host = QStringLiteral("127.0.0.1");

    // ---- 1. 启动服务器 ----
    enqueue(300, [this]() {
        if (!m_server->startServer(m_port))
            m_exitCode = 2;
    });
    enqueue(400, [this]() { capture(QStringLiteral("01_server_started"), {}, true); });

    // ---- 2. 端口被占用时的启动失败提示 ----
    enqueue(200, [this]() {
        auto *second = new ServerWindow;
        second->setQuiet(true);
        second->resize(kServerW, 460);
        second->move(60, 80);
        second->show();
        second->startServer(m_port);   // 必然失败，日志里会出现监听错误
        QApplication::processEvents();
        second->grab().save(m_shotDir + QStringLiteral("/02_server_port_busy.png"));
        QTimer::singleShot(200, second, [second]() { second->deleteLater(); });
    });

    // ---- 3. 三个客户端依次上线 ----
    enqueue(600, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(500, [this, host]() { m_clients[1]->connectToServer(host, m_port, QStringLiteral("阿May")); });
    enqueue(500, [this, host]() { m_clients[2]->connectToServer(host, m_port, QStringLiteral("老王")); });
    enqueue(1200, [this]() { capture(QStringLiteral("03_three_clients_online"), {0, 1, 2}, true); });

    // ---- 4. 广播：所有人各收一份 ----
    enqueue(300, [this]() { m_clients[0]->sendBroadcast(QStringLiteral("大家好，我是小希，三个客户端都进来了")); });
    enqueue(400, [this]() { m_clients[1]->sendBroadcast(QStringLiteral("收到，我是阿May，服务器广播没有延迟")); });
    enqueue(400, [this]() { m_clients[2]->sendBroadcast(QStringLiteral("老王报到，界面刷新很流畅")); });
    enqueue(1200, [this]() { capture(QStringLiteral("04_broadcast_fanout"), {0, 1, 2}, true); });

    // ---- 5. 私聊：服务器中转 ----
    enqueue(300, [this]() { m_clients[1]->sendPrivateTo(QStringLiteral("老王"), QStringLiteral("老王，等下我演示一下异常断开")); });
    enqueue(500, [this]() { m_clients[2]->sendPrivateTo(QStringLiteral("阿May"), QStringLiteral("行，我直接把客户端掐掉")); });
    enqueue(900, [this]() { capture(QStringLiteral("05_private_relay"), {0, 1, 2}, true); });

    // ---- 6. 连续快速发送 40 条 ----
    for (int i = 0; i < 40; ++i) {
        enqueue(30, [this, i]() {
            m_clients[0]->sendBroadcast(QStringLiteral("连续消息 %1/40").arg(i + 1));
        });
    }
    enqueue(1200, [this]() { capture(QStringLiteral("06_burst_messages"), {0, 1, 2}, true); });

    // ---- 7. 客户端异常断开（abort，模拟崩溃/断网）----
    enqueue(300, [this]() { m_clients[2]->abortNow(); });
    enqueue(1500, [this]() { capture(QStringLiteral("07_client_abnormal_exit"), {0, 1, 2}, true); });
    enqueue(200, [this]() { m_clients[1]->sendBroadcast(QStringLiteral("老王掉线了，服务器日志里能看到异常断开")); });
    enqueue(900, [this]() { capture(QStringLiteral("08_after_abnormal"), {0, 1}, true); });

    // ---- 8. 掉线后重连 ----
    enqueue(300, [this, host]() { m_clients[2]->connectToServer(host, m_port, QStringLiteral("老王")); });
    enqueue(1500, [this]() { capture(QStringLiteral("09_reconnect_ok"), {0, 1, 2}, true); });

    // ---- 9. 重名登录被拒绝 ----
    enqueue(300, [this, host]() {
        auto *dup = new ChatWindow;
        dup->resize(kClientW, kClientH);
        dup->move(980, 80);
        dup->show();
        m_clients.append(dup);
        dup->connectToServer(host, m_port, QStringLiteral("小希"));
    });
    enqueue(1500, [this]() { capture(QStringLiteral("10_login_rejected"), {3}, true); });

    // ---- 10. 停止服务器：所有客户端收到断开提示 ----
    enqueue(300, [this]() { m_server->stopServer(); });
    enqueue(1500, [this]() { capture(QStringLiteral("11_server_stopped"), {0, 1, 2}, true); });

    // ---- 11. 停服期间重连 → 失败提示 ----
    enqueue(200, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(1200, [this]() { capture(QStringLiteral("12_reconnect_failed"), {0, 1}, true); });

    // ---- 12. 服务器重启后重连成功 ----
    enqueue(200, [this]() { m_server->startServer(m_port); });
    enqueue(600, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(1500, [this]() { capture(QStringLiteral("13_server_restarted"), {0, 1}, true); });

    runNext();
}

void ChatDemo::startStress(int perClient)
{
    prepareWindows(3);
    for (ChatWindow *client : m_clients)
        client->hide();
    m_server->hide();

    m_server->startServer(m_port);

    const QString host = QStringLiteral("127.0.0.1");
    QTimer::singleShot(300, this, [this, host]() {
        m_clients[0]->connectToServer(host, m_port, QStringLiteral("压测A"));
        m_clients[1]->connectToServer(host, m_port, QStringLiteral("压测B"));
        m_clients[2]->connectToServer(host, m_port, QStringLiteral("压测C"));
    });

    QTimer::singleShot(1500, this, [this, perClient]() {
        auto *timer = new QTimer(this);
        timer->setInterval(10);
        connect(timer, &QTimer::timeout, this, [this, timer, perClient]() {
            const QString text = QStringLiteral("压测消息 %1").arg(m_sent);
            for (ChatWindow *client : m_clients)
                client->sendBroadcast(text);
            ++m_sent;
            if (m_sent < perClient)
                return;

            timer->stop();
            QTimer::singleShot(3000, this, [this, perClient]() {
                const int expected = perClient * 3;
                bool ok = true;
                QString report;
                QTextStream out(&report);
                out << QStringLiteral("压测模式：3 个客户端各发送 %1 条，总广播应为 %2 条\n")
                           .arg(perClient)
                           .arg(expected);
                for (ChatWindow *client : m_clients) {
                    out << QStringLiteral("  %1：收到 %2 条，重复 %3 条\n")
                               .arg(client->nick())
                               .arg(client->receivedChatCount())
                               .arg(client->duplicateCount());
                    if (client->receivedChatCount() != expected || client->duplicateCount() != 0)
                        ok = false;
                }
                out << QStringLiteral("服务器统计：%1\n").arg(m_server->statsSummary());
                out << (ok ? QStringLiteral("结果：通过（无丢失、无重复）\n")
                           : QStringLiteral("结果：失败\n"));
                out.flush();

                writeSummary(report);
                m_server->stopServer();
                finish(ok ? 0 : 1);
            });
        });
        timer->start();
    });
}

void ChatDemo::capture(const QString &name, const QVector<int> &clientIndexes, bool withServer)
{
    QApplication::processEvents();
    const QPixmap pixmap = compose(clientIndexes, withServer);
    pixmap.save(m_shotDir + QLatin1Char('/') + name + QStringLiteral(".png"));
}

QPixmap ChatDemo::compose(const QVector<int> &clientIndexes, bool withServer) const
{
    const int margin = 14;
    const int gap = 12;
    const int cols = clientIndexes.isEmpty() ? 0 : clientIndexes.size();
    const int clientRowWidth = cols > 0 ? cols * kClientW + (cols - 1) * gap : 0;
    const int width = margin * 2 + qMax(withServer ? kServerW : 0, clientRowWidth);
    const int height = margin * 2 + (withServer ? kServerH + (cols > 0 ? gap : 0) : 0)
                       + (cols > 0 ? kClientH : 0);

    QPixmap canvas(width, height);
    canvas.fill(QColor(QStringLiteral("#e7ebf2")));

    QPainter painter(&canvas);
    int y = margin;
    if (withServer) {
        const int x = margin + (width - margin * 2 - kServerW) / 2;
        painter.drawPixmap(x, y, m_server->grab());
        y += kServerH + gap;
    }
    if (clientRowWidth > 0) {
        int x = margin + (width - margin * 2 - clientRowWidth) / 2;
        for (int index : clientIndexes) {
            if (index >= 0 && index < m_clients.size())
                painter.drawPixmap(x, y, m_clients.at(index)->grab());
            x += kClientW + gap;
        }
    }
    painter.end();
    return canvas;
}

void ChatDemo::tickFrame()
{
    if (m_frameDir.isEmpty())
        return;
    const QPixmap pixmap = compose({0, 1, 2}, true);
    const QString path = QStringLiteral("%1/frame_%2.png")
                             .arg(m_frameDir)
                             .arg(m_frameIndex++, 5, 10, QLatin1Char('0'));
    pixmap.save(path);
}

void ChatDemo::finish(int exitCode)
{
    if (m_frameTimer)
        m_frameTimer->stop();
    emit finished(exitCode);
}

void ChatDemo::writeSummary(const QString &text)
{
    QFile file(m_shotDir + QStringLiteral("/stress_summary.txt"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        file.write(text.toUtf8());
}
