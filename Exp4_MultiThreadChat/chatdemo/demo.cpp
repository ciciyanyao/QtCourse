#include "demo.h"

#include "chatwindow.h"
#include "constants.h"
#include "serverwindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QProcess>
#include <QSharedPointer>
#include <QTextStream>
#include <QTimer>

namespace {
constexpr int kServerW = 1000;
constexpr int kServerH = 620;
constexpr int kClientW = 540;
constexpr int kClientH = 700;

// 视频版式：顶部一条标题/步骤条，上面一行是服务器与「被拒客户端」，
// 下面一行是三个正常客户端。尺寸固定，ffmpeg 的 rawvideo 输入才能一路喂到底。
constexpr int kBarH = 46;
constexpr int kMargin = 14;
constexpr int kGap = 12;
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
        // 第 4 个客户端只在「重名登录」那一步出场，之前一直藏着，
        // 免得视频前半段右上角一直挂着一个空窗口。
        if (i < 3)
            client->show();
        m_clients.append(client);
    }
    QApplication::processEvents();

    // 布局会把窗口撑到它的最小尺寸，写死的常量并不等于真实宽度：一律以 show 之后的结果为准，
    // 否则合成画布会按错的宽度预留位置，窗口右侧被裁掉。
    m_serverW = m_server->width();
    m_serverH = m_server->height();
    if (!m_clients.isEmpty()) {
        m_clientW = m_clients.first()->width();
        m_clientH = m_clients.first()->height();
    }
}

void ChatDemo::enqueue(int delayMs, std::function<void()> action)
{
    // 步骤文字跟着这一步走，而不是在编排阶段就全部写进 m_caption：
    // 否则编排一遍下来 m_caption 只剩下最后一句，标题条全程都是结尾那句话。
    Step step;
    step.delayMs = delayMs;
    step.caption = m_pendingCaption;
    step.action = std::move(action);
    m_steps.append(step);
}

void ChatDemo::runNext()
{
    if (m_index >= m_steps.size()) {
        finish(m_exitCode);
        return;
    }
    const Step step = m_steps.at(m_index++);
    QTimer::singleShot(step.delayMs, this, [this, step]() {
        if (!step.caption.isEmpty())
            m_caption = step.caption;
        if (step.action)
            step.action();
        runNext();
    });
}

// 逐字把一句话写进输入框，写完稍等一下再点「发送」——录像里看到的是真实的输入过程，
// 走的也是 onSendClicked 那条路径（私聊勾选框、对象选择都按界面状态来）。
void ChatDemo::say(int clientIndex, const QString &text)
{
    if (clientIndex < 0 || clientIndex >= m_clients.size())
        return;
    ChatWindow *window = m_clients.at(clientIndex);
    window->setDraftText(QString());

    auto pos = QSharedPointer<int>::create(0);
    auto *timer = new QTimer(this);
    timer->setInterval(26);
    connect(timer, &QTimer::timeout, this, [this, window, text, pos, timer]() {
        ++(*pos);
        if (*pos < text.size()) {
            window->setDraftText(text.left(*pos));
            return;
        }
        timer->stop();
        timer->deleteLater();
        window->setDraftText(text);
        QTimer::singleShot(180, window, [window]() { window->submitDraft(); });
    });
    timer->start();
}

void ChatDemo::startScenario()
{
    prepareWindows(4);   // 3 个正常客户端 + 1 个专门用来演示重名登录的客户端
    caption(QStringLiteral("① 启动服务器：监听 0.0.0.0:8888"));
    startVideo();

    if (!m_frameDir.isEmpty()) {
        m_frameTimer = new QTimer(this);
        m_frameTimer->setInterval(120);
        connect(m_frameTimer, &QTimer::timeout, this, &ChatDemo::tickFrame);
        m_frameTimer->start();
    }

    const QString host = QStringLiteral("127.0.0.1");

    // ---- 1. 启动服务器 ----
    enqueue(1200, [this]() {
        if (!m_server->startServer(m_port))
            m_exitCode = 2;
    });
    enqueue(1500, [this]() { capture(QStringLiteral("01_server_started"), {}, true); });

    // ---- 2. 端口被占用时的启动失败提示（截图取证，视频里不占画面）----
    enqueue(500, [this]() {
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
    caption(QStringLiteral("② 三个客户端依次连接并登录"));
    enqueue(1000, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(1800, [this, host]() { m_clients[1]->connectToServer(host, m_port, QStringLiteral("阿May")); });
    enqueue(1800, [this, host]() { m_clients[2]->connectToServer(host, m_port, QStringLiteral("老王")); });
    enqueue(2200, [this]() { capture(QStringLiteral("03_three_clients_online"), {0, 1, 2}, true); });

    // ---- 4. 广播：所有人各收一份 ----
    caption(QStringLiteral("③ 广播：一条消息，服务器扇出给所有在线客户端"));
    enqueue(700, [this]() { say(0, QStringLiteral("大家好，我是小希，三个客户端都进来了")); });
    enqueue(2600, [this]() { say(1, QStringLiteral("收到，我是阿May，服务器广播没有延迟")); });
    enqueue(2600, [this]() { say(2, QStringLiteral("老王报到，界面刷新很流畅")); });
    enqueue(2600, [this]() { capture(QStringLiteral("04_broadcast_fanout"), {0, 1, 2}, true); });

    // ---- 5. 私聊：服务器中转 ----
    caption(QStringLiteral("④ 私聊：消息经服务器中转，只有收发双方看得到"));
    enqueue(600, [this]() {
        m_clients[1]->setPrivateMode(true, QStringLiteral("老王"));
        say(1, QStringLiteral("老王，等下我演示一下异常断开"));
    });
    enqueue(2800, [this]() {
        m_clients[2]->setPrivateMode(true, QStringLiteral("阿May"));
        say(2, QStringLiteral("行，我直接把客户端掐掉"));
    });
    enqueue(2800, [this]() {
        m_clients[1]->setPrivateMode(false);
        m_clients[2]->setPrivateMode(false);
        capture(QStringLiteral("05_private_relay"), {0, 1, 2}, true);
    });

    // ---- 6. 连续快速发送 40 条 ----
    caption(QStringLiteral("⑤ 连续快速发送 40 条：不丢、不重，界面不卡"));
    for (int i = 0; i < 40; ++i) {
        enqueue(140, [this, i]() {
            m_clients[0]->sendBroadcast(QStringLiteral("连续消息 %1/40").arg(i + 1));
        });
    }
    enqueue(2600, [this]() { capture(QStringLiteral("06_burst_messages"), {0, 1, 2}, true); });

    // ---- 7. 客户端异常断开（abort，模拟崩溃/断网）----
    caption(QStringLiteral("⑥ 第三个客户端被强杀：服务器记录异常断开，其余人照常收发"));
    enqueue(700, [this]() { m_clients[2]->abortNow(); });
    enqueue(2600, [this]() { capture(QStringLiteral("07_client_abnormal_exit"), {0, 1, 2}, true); });
    enqueue(300, [this]() { say(1, QStringLiteral("老王掉线了，服务器日志里能看到异常断开")); });
    enqueue(2600, [this]() { capture(QStringLiteral("08_after_abnormal"), {0, 1}, true); });

    // ---- 8. 掉线后重连 ----
    caption(QStringLiteral("⑦ 掉线后重连：重新登录成功，在线名单恢复"));
    enqueue(700, [this, host]() { m_clients[2]->connectToServer(host, m_port, QStringLiteral("老王")); });
    enqueue(2600, [this]() { capture(QStringLiteral("09_reconnect_ok"), {0, 1, 2}, true); });

    // ---- 9. 重名登录被拒绝 ----
    caption(QStringLiteral("⑧ 重名登录：昵称已被占用，服务器拒绝这条连接"));
    enqueue(700, [this, host]() {
        m_clients[3]->show();          // 第 4 个客户端此刻才出场
        m_clients[3]->connectToServer(host, m_port, QStringLiteral("小希"));
    });
    enqueue(3000, [this]() { capture(QStringLiteral("10_login_rejected"), {3}, true); });

    // ---- 10. 停止服务器：所有客户端收到断开提示 ----
    caption(QStringLiteral("⑨ 停止服务器：所有客户端收到「服务器即将关闭」"));
    enqueue(700, [this]() { m_server->stopServer(); });
    enqueue(2800, [this]() { capture(QStringLiteral("11_server_stopped"), {0, 1, 2}, true); });

    // ---- 11. 停服期间重连 → 失败提示 ----
    caption(QStringLiteral("⑩ 停服期间重连：失败提示立刻给出，界面不假死"));
    enqueue(600, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(2600, [this]() { capture(QStringLiteral("12_reconnect_failed"), {0, 1}, true); });

    // ---- 12. 服务器重启后重连成功 ----
    caption(QStringLiteral("⑪ 服务器重启后重连成功，会话表重新计数"));
    enqueue(800, [this]() { m_server->startServer(m_port); });
    enqueue(900, [this, host]() { m_clients[0]->connectToServer(host, m_port, QStringLiteral("小希")); });
    enqueue(2800, [this]() { capture(QStringLiteral("13_server_restarted"), {0, 1}, true); });

    caption(QStringLiteral("⑫ 演示结束：全程真实 TCP 环回 + 线程池，无脚本拼接"));
    enqueue(900, []() {});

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
    const int serverW = m_serverW > 0 ? m_serverW : kServerW;
    const int serverH = m_serverH > 0 ? m_serverH : kServerH;
    const int clientW = m_clientW > 0 ? m_clientW : kClientW;
    const int clientH = m_clientH > 0 ? m_clientH : kClientH;
    const int cols = clientIndexes.isEmpty() ? 0 : clientIndexes.size();
    const int clientRowWidth = cols > 0 ? cols * clientW + (cols - 1) * gap : 0;
    const int width = margin * 2 + qMax(withServer ? serverW : 0, clientRowWidth);
    const int height = margin * 2 + (withServer ? serverH + (cols > 0 ? gap : 0) : 0)
                       + (cols > 0 ? clientH : 0);

    QPixmap canvas(width, height);
    canvas.fill(QColor(QStringLiteral("#e7ebf2")));

    QPainter painter(&canvas);
    int y = margin;
    if (withServer) {
        const int x = margin + (width - margin * 2 - serverW) / 2;
        painter.drawPixmap(x, y,
                           m_server->grab().scaled(serverW, serverH, Qt::IgnoreAspectRatio,
                                                   Qt::SmoothTransformation));
        y += serverH + gap;
    }
    if (clientRowWidth > 0) {
        int x = margin + (width - margin * 2 - clientRowWidth) / 2;
        for (int index : clientIndexes) {
            if (index >= 0 && index < m_clients.size()) {
                painter.drawPixmap(x, y,
                                   m_clients.at(index)->grab().scaled(clientW, clientH,
                                                                     Qt::IgnoreAspectRatio,
                                                                     Qt::SmoothTransformation));
            }
            x += clientW + gap;
        }
    }
    painter.end();
    return canvas;
}

// ---------------------------------------------------------------- 视频录制

void ChatDemo::startVideo()
{
    if (m_videoPath.isEmpty())
        return;

    const int inner = qMax(m_serverW + kGap + m_clientW, 3 * m_clientW + 2 * kGap);
    m_rawW = kMargin * 2 + inner;
    m_rawH = kBarH + kGap + qMax(m_serverH, m_clientH) + kGap + m_clientH + kMargin;

    // 画布先按真实窗口像素排好，再整体缩到 1280 宽：编码压力小、视频文件小，
    // 画面内容仍然是每一帧当场 grab 的真实界面。
    m_videoWidth = m_rawW;
    m_videoHeight = m_rawH;
    if (m_rawW > 1280) {
        const double scale = 1280.0 / m_rawW;
        m_videoWidth = 1280;
        m_videoHeight = qRound(m_rawH * scale);
    }
    m_videoWidth &= ~1;      // H.264 的 yuv420p 要偶数宽高
    m_videoHeight &= ~1;

    QString exe = qEnvironmentVariable("CHAT_FFMPEG");
    if (exe.isEmpty())
        exe = QStringLiteral("ffmpeg");

    const QStringList args = {
        QStringLiteral("-y"), QStringLiteral("-hide_banner"),
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-f"), QStringLiteral("rawvideo"),
        QStringLiteral("-pix_fmt"), QStringLiteral("rgb24"),
        QStringLiteral("-s"), QStringLiteral("%1x%2").arg(m_videoWidth).arg(m_videoHeight),
        QStringLiteral("-r"), QString::number(m_fps),
        QStringLiteral("-i"), QStringLiteral("-"),
        QStringLiteral("-an"),
        QStringLiteral("-c:v"), QStringLiteral("libx264"),
        QStringLiteral("-preset"), QStringLiteral("veryfast"),
        QStringLiteral("-crf"), QStringLiteral("20"),
        QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
        QStringLiteral("-movflags"), QStringLiteral("+faststart"),
        m_videoPath};

    m_ffmpeg = new QProcess(this);
    m_ffmpeg->setStandardErrorFile(m_videoPath + QStringLiteral(".ffmpeg.log"));
    m_ffmpeg->start(exe, args);
    if (!m_ffmpeg->waitForStarted(8000)) {
        qWarning("ffmpeg 启动失败：%s", qPrintable(exe));
        m_ffmpeg->deleteLater();
        m_ffmpeg = nullptr;
        return;
    }

    m_videoClock.start();
    m_caption = m_pendingCaption;   // 第一帧就带上第一步的说明
    m_videoTimer = new QTimer(this);
    m_videoTimer->setInterval(1000 / m_fps);
    connect(m_videoTimer, &QTimer::timeout, this, &ChatDemo::tickVideo);
    m_videoTimer->start();
}

// 每一帧都是当场把四个真实窗口 grab 下来再合成，没有一张静止图片；
// 帧号按真实经过的时间推算，抓帧偶尔慢一拍就补帧，保证视频时长与真实时长一致。
void ChatDemo::tickVideo()
{
    if (!m_ffmpeg || m_ffmpeg->state() != QProcess::Running)
        return;

    const qint64 targetFrame = m_videoClock.elapsed() * m_fps / 1000;
    if (targetFrame <= m_framesWritten)
        return;

    const QPixmap frame = composeVideoFrame();
    if (!frame.isNull()) {
        const QImage image = frame.toImage().convertToFormat(QImage::Format_RGB888);
        if (!image.isNull())
            m_videoImage = image;
    }
    if (m_videoImage.isNull())
        return;

    const qsizetype bytes = m_videoImage.sizeInBytes();
    const char *data = reinterpret_cast<const char *>(m_videoImage.constBits());
    while (m_framesWritten < targetFrame) {
        m_ffmpeg->write(data, bytes);
        ++m_framesWritten;
    }
}

void ChatDemo::stopVideo()
{
    if (!m_ffmpeg)
        return;
    if (m_videoTimer)
        m_videoTimer->stop();
    m_ffmpeg->closeWriteChannel();
    m_ffmpeg->waitForFinished(30000);
    m_ffmpeg->deleteLater();
    m_ffmpeg = nullptr;
}

QPixmap ChatDemo::composeVideoFrame() const
{
    QPixmap canvas(m_rawW, m_rawH);
    canvas.fill(QColor(QStringLiteral("#e7ebf2")));

    QPainter painter(&canvas);

    // 顶部标题条：左边固定标题，右边是当前步骤
    painter.fillRect(QRect(0, 0, m_rawW, kBarH), QColor(QStringLiteral("#1f2329")));
    QFont titleFont(QStringLiteral("Microsoft YaHei"), 10);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(QColor(QStringLiteral("#f4f6fa")));
    painter.drawText(QRect(kMargin, 0, m_rawW / 2, kBarH),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("实验四 · Qt 多线程聊天室　服务器 + 3 客户端（真实 TCP 环回）"));

    QFont stepFont(QStringLiteral("Microsoft YaHei"), 10);
    painter.setFont(stepFont);
    painter.setPen(QColor(QStringLiteral("#8ec5ff")));
    painter.drawText(QRect(0, 0, m_rawW - kMargin, kBarH),
                     Qt::AlignRight | Qt::AlignVCenter, m_caption);

    const int inner = m_rawW - kMargin * 2;
    const int rowH = qMax(m_serverH, m_clientH);
    const int topY = kBarH + kGap;
    const int bottomY = topY + rowH + kGap;

    // 上排：服务器 +（出场后的）被拒客户端，按实际在场的窗口整体居中；
    // 服务器矮一点就竖直居中。这样第 4 个客户端没出场时画面不会一边空一大块。
    const bool fourth = (m_clients.size() > 3 && m_clients.at(3)->isVisible());
    const int topRowWidth = m_serverW + (fourth ? kGap + m_clientW : 0);
    int x = kMargin + (inner - topRowWidth) / 2;
    if (m_server)
        painter.drawPixmap(x, topY + (rowH - m_serverH) / 2,
                           m_server->grab().scaled(m_serverW, m_serverH, Qt::IgnoreAspectRatio,
                                                   Qt::SmoothTransformation));
    if (fourth)
        painter.drawPixmap(x + m_serverW + kGap, topY,
                           m_clients.at(3)->grab().scaled(m_clientW, m_clientH,
                                                          Qt::IgnoreAspectRatio,
                                                          Qt::SmoothTransformation));

    // 下排：三个正常客户端，整体居中
    const int count = qMin(3, m_clients.size());
    const int bottomRowWidth = count * m_clientW + (count - 1) * kGap;
    int cx = kMargin + (inner - bottomRowWidth) / 2;
    for (int i = 0; i < count; ++i) {
        painter.drawPixmap(cx, bottomY,
                           m_clients.at(i)->grab().scaled(m_clientW, m_clientH,
                                                          Qt::IgnoreAspectRatio,
                                                          Qt::SmoothTransformation));
        cx += m_clientW + kGap;
    }

    painter.end();

    if (m_rawW != m_videoWidth || m_rawH != m_videoHeight)
        return canvas.scaled(m_videoWidth, m_videoHeight, Qt::IgnoreAspectRatio,
                             Qt::SmoothTransformation);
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
    stopVideo();
    emit finished(exitCode);
}

void ChatDemo::writeSummary(const QString &text)
{
    QFile file(m_shotDir + QStringLiteral("/stress_summary.txt"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        file.write(text.toUtf8());
}
