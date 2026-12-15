#include "serverwindow.h"

#include "constants.h"
#include "protocol.h"
#include "sessionregistry.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFont>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const QStringList kHeaders = {QStringLiteral("连接"), QStringLiteral("对端地址"),
                              QStringLiteral("昵称"), QStringLiteral("会话线程"),
                              QStringLiteral("收帧"), QStringLiteral("待发"),
                              QStringLiteral("状态")};
}

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_server(new ChatServer(this))
{
    setWindowTitle(QStringLiteral("多线程聊天室 · 服务器 v%1").arg(Const::kAppVersion));
    resize(980, 660);

    buildUi();

    connect(m_server, &ChatServer::sessionConnected, this, &ServerWindow::onSessionConnected);
    connect(m_server, &ChatServer::sessionDisconnected, this, &ServerWindow::onSessionDisconnected);
    connect(m_server, &ChatServer::loginRequested, this, &ServerWindow::onLoginRequested);
    connect(m_server, &ChatServer::chatReceived, this, &ServerWindow::onChatReceived);
    connect(m_server, &ChatServer::privateReceived, this, &ServerWindow::onPrivateReceived);
    connect(m_server, &ChatServer::logMessage, this, &ServerWindow::onLogMessage);

    // 每秒刷新一次会话表：连接数、待发帧、丢弃计数都是随流量变化的量
    auto *tick = new QTimer(this);
    connect(tick, &QTimer::timeout, this, &ServerWindow::refreshSessions);
    tick->start(1000);

    updateStateUi();
    appendLog(QStringLiteral("系统"), QStringLiteral("服务器界面就绪，等待启动监听"));
}

ServerWindow::~ServerWindow()
{
    if (m_server->running())
        m_server->stop();
    if (m_logFile.isOpen())
        m_logFile.close();
}

void ServerWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(12, 12, 12, 8);
    root->setSpacing(8);

    // ---- 顶部：端口 / 启停 / 状态 / 统计 ----
    auto *bar = new QHBoxLayout;
    auto *portText = new QLabel(QStringLiteral("监听端口"), this);
    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(Const::kDefaultPort);
    m_portSpin->setFixedWidth(128);

    m_startBtn = new QPushButton(QStringLiteral("启动服务器"), this);
    m_startBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_stopBtn = new QPushButton(QStringLiteral("停止服务器"), this);
    m_stopBtn->setObjectName(QStringLiteral("dangerBtn"));

    m_stateLabel = new QLabel(this);
    m_stateLabel->setObjectName(QStringLiteral("stateLabel"));
    m_onlineLabel = new QLabel(this);
    m_totalLabel = new QLabel(this);
    m_frameLabel = new QLabel(this);

    bar->addWidget(portText);
    bar->addWidget(m_portSpin);
    bar->addSpacing(10);
    bar->addWidget(m_startBtn);
    bar->addWidget(m_stopBtn);
    bar->addSpacing(18);
    bar->addWidget(m_stateLabel);
    bar->addStretch();
    bar->addWidget(m_onlineLabel);
    bar->addSpacing(12);
    bar->addWidget(m_totalLabel);
    bar->addSpacing(12);
    bar->addWidget(m_frameLabel);
    root->addLayout(bar);

    // ---- 中部：会话表 + 日志 ----
    auto *splitter = new QSplitter(Qt::Horizontal, this);

    auto *leftBox = new QGroupBox(QStringLiteral("连接与会话"), this);
    auto *leftLayout = new QVBoxLayout(leftBox);
    leftLayout->setContentsMargins(8, 8, 8, 8);
    m_table = new QTableWidget(0, kHeaders.size(), this);
    m_table->setHorizontalHeaderLabels(kHeaders);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 54);
    m_table->setColumnWidth(1, 172);
    m_table->setColumnWidth(2, 84);
    m_table->setColumnWidth(3, 84);
    m_table->setColumnWidth(4, 60);
    m_table->setColumnWidth(5, 56);
    leftLayout->addWidget(m_table);
    auto *hint = new QLabel(QStringLiteral("每条连接由线程池中的一条线程独占收发；主线程只做校验、广播扇出与日志。"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    leftLayout->addWidget(hint);

    auto *rightBox = new QGroupBox(QStringLiteral("服务器日志（线程 / 路由留痕）"), this);
    auto *rightLayout = new QVBoxLayout(rightBox);
    rightLayout->setContentsMargins(8, 8, 8, 8);
    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(3000);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(9);
    m_log->setFont(mono);
    rightLayout->addWidget(m_log);
    auto *clearBtn = new QPushButton(QStringLiteral("清空日志"), this);
    rightLayout->addWidget(clearBtn, 0, Qt::AlignRight);
    connect(clearBtn, &QPushButton::clicked, m_log, &QPlainTextEdit::clear);

    splitter->addWidget(leftBox);
    splitter->addWidget(rightBox);
    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 6);
    root->addWidget(splitter, 1);

    setCentralWidget(central);

    connect(m_startBtn, &QPushButton::clicked, this, &ServerWindow::onStartClicked);
    connect(m_stopBtn, &QPushButton::clicked, this, &ServerWindow::onStopClicked);

    auto *author = new QLabel(
        QStringLiteral("%1  %2").arg(Const::kStudentNo, Const::kStudentName), this);
    author->setObjectName(QStringLiteral("authorLabel"));
    statusBar()->addPermanentWidget(author);
    statusBar()->showMessage(QStringLiteral("就绪"));
}

bool ServerWindow::startServer(quint16 port)
{
    QString err;
    if (!m_server->start(port, &err)) {
        appendLog(QStringLiteral("错误"),
                  QStringLiteral("监听 %1 失败：%2").arg(port).arg(err));
        if (!m_quiet) {
            QMessageBox::critical(this, QStringLiteral("启动失败"),
                                  QStringLiteral("无法监听端口 %1：\n%2").arg(port).arg(err));
        }
        updateStateUi();
        return false;
    }

    appendLog(QStringLiteral("监听"),
              QStringLiteral("服务器已启动，监听 0.0.0.0:%1；线程池上限 %2 条连接")
                  .arg(port)
                  .arg(Const::kMaxClients));
    statusBar()->showMessage(QStringLiteral("服务器运行中"));
    updateStateUi();
    return true;
}

void ServerWindow::stopServer()
{
    if (!m_server->running())
        return;

    appendLog(QStringLiteral("监听"), QStringLiteral("收到停止指令，正在通知全部会话退出…"));
    m_server->broadcast(Proto::makeSystem(QStringLiteral("服务器即将关闭"), QStringList()));
    m_server->stop();   // 内部会 close() 监听套接字，并等待线程池收尾
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    appendLog(QStringLiteral("监听"), QStringLiteral("服务器已停止，监听端口已释放"));
    statusBar()->showMessage(QStringLiteral("服务器已停止"));
    updateStateUi();
    refreshSessions();
}

void ServerWindow::setLogDir(const QString &dir)
{
    if (m_logFile.isOpen())
        m_logFile.close();

    QDir().mkpath(dir);
    const QString name = QStringLiteral("server_%1.log")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    m_logFile.setFileName(dir + QLatin1Char('/') + name);
    if (m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        m_logFile.write(QStringLiteral("# 多线程聊天室服务器日志  %1\n")
                            .arg(Proto::nowStamp())
                            .toUtf8());
        m_logFile.flush();
        statusBar()->showMessage(QStringLiteral("日志文件：%1").arg(m_logFile.fileName()));
    }
}

bool ServerWindow::isRunning() const
{
    return m_server->running();
}

int ServerWindow::onlineCount() const
{
    return m_server->registry()->onlineCount();
}

QString ServerWindow::statsSummary() const
{
    const QVector<SessionInfo> all = m_server->registry()->all();
    qint64 delivered = 0;
    qint64 dropped = 0;
    for (const SessionInfo &info : all) {
        if (!info.box)
            continue;
        delivered += static_cast<qint64>(info.box->delivered());
        dropped += static_cast<qint64>(info.box->dropped());
    }
    return QStringLiteral("在线=%1 累计连接=%2 广播=%3 私聊=%4 投递帧=%5 丢弃帧=%6")
        .arg(m_server->registry()->onlineCount())
        .arg(m_server->registry()->totalConnections())
        .arg(m_chatCount)
        .arg(m_privateCount)
        .arg(delivered)
        .arg(dropped);
}

void ServerWindow::closeEvent(QCloseEvent *event)
{
    if (m_server->running())
        stopServer();
    event->accept();
}

void ServerWindow::onStartClicked()
{
    startServer(static_cast<quint16>(m_portSpin->value()));
}

void ServerWindow::onStopClicked()
{
    stopServer();
}

void ServerWindow::onSessionConnected(quint64 id, const QString &peer, const QString &threadInfo)
{
    appendLog(QStringLiteral("连接"),
              QStringLiteral("#%1 接入 %2，由会话线程 %3 接管").arg(id).arg(peer, threadInfo));
    refreshSessions();
}

void ServerWindow::onSessionDisconnected(quint64 id, const QString &reason)
{
    SessionInfo *info = m_server->registry()->find(id);
    const QString nick = info ? info->nick : QString();
    const quint64 rxFrames = info ? info->rxFrames : 0;

    m_server->registry()->remove(id);

    if (!nick.isEmpty()) {
        const QStringList users = m_server->registry()->nicks();
        m_server->broadcast(Proto::makeSystem(
            QStringLiteral("%1 离开了聊天室（%2）").arg(nick, reason), users));
        m_server->broadcast(Proto::makeUserList(users));
        appendLog(QStringLiteral("断开"),
                  QStringLiteral("#%1 %2 离开：%3；收帧 %4；剩余在线 %5 人")
                      .arg(id)
                      .arg(nick, reason)
                      .arg(rxFrames)
                      .arg(users.size()));
    } else {
        appendLog(QStringLiteral("断开"),
                  QStringLiteral("#%1 未登录连接结束：%2").arg(id).arg(reason));
    }

    refreshSessions();
}

void ServerWindow::onLoginRequested(quint64 id, const QString &nickRaw)
{
    SessionInfo *info = m_server->registry()->find(id);
    if (!info)
        return;
    if (info->loggedIn()) {
        rejectLogin(id, QStringLiteral("该连接已经登录"));
        return;
    }

    const QString nick = nickRaw.trimmed();
    QString err;
    if (!Proto::validNick(nick, &err)) {
        rejectLogin(id, err);
        return;
    }
    if (m_server->registry()->nickTaken(nick)) {
        rejectLogin(id, QStringLiteral("昵称「%1」已被占用").arg(nick));
        return;
    }

    m_server->registry()->setNick(id, nick);
    m_server->sendTo(id, Proto::makeLoginOk(nick, m_server->registry()->nicks()));

    const QStringList users = m_server->registry()->nicks();
    m_server->broadcast(Proto::makeSystem(QStringLiteral("%1 加入了聊天室").arg(nick), users), id);
    m_server->broadcast(Proto::makeUserList(users));

    appendLog(QStringLiteral("登录"),
              QStringLiteral("#%1 昵称「%2」登录成功，当前在线 %3 人：%4")
                  .arg(id)
                  .arg(nick)
                  .arg(users.size())
                  .arg(users.join(QStringLiteral("、"))));
    refreshSessions();
}

void ServerWindow::onChatReceived(quint64 id, const QString &textRaw, const QString &time)
{
    SessionInfo *info = m_server->registry()->find(id);
    if (!info || !info->loggedIn()) {
        appendLog(QStringLiteral("丢弃"), QStringLiteral("#%1 未登录，广播被忽略").arg(id));
        return;
    }

    QString text = textRaw.trimmed();
    if (text.isEmpty())
        return;
    if (text.size() > Const::kMaxTextLen)
        text = text.left(Const::kMaxTextLen) + QStringLiteral("…");

    m_server->registry()->countFrame(id);
    ++m_seq;

    const QJsonObject frame = Proto::makeChat(info->nick, text,
                                              time.isEmpty() ? Proto::nowTime() : time, m_seq);
    const int fanout = m_server->broadcast(frame);   // 含发送者本人，客户端不本地回显
    ++m_chatCount;

    appendLog(QStringLiteral("广播"),
              QStringLiteral("[收 %1] #%2 %3：%4 → 扇出 %5 个会话（seq=%6）")
                  .arg(info->threadInfo)
                  .arg(id)
                  .arg(info->nick, text.left(24))
                  .arg(fanout)
                  .arg(m_seq));
    refreshSessions();
}

void ServerWindow::onPrivateReceived(quint64 id, const QString &to, const QString &textRaw,
                                     const QString &time)
{
    SessionInfo *from = m_server->registry()->find(id);
    if (!from || !from->loggedIn())
        return;

    const QString text = textRaw.trimmed();
    if (text.isEmpty())
        return;

    SessionInfo *target = m_server->registry()->findByNick(to);
    if (!target) {
        m_server->sendTo(id, Proto::makeError(QStringLiteral("用户「%1」不在线").arg(to)));
        appendLog(QStringLiteral("私聊"),
                  QStringLiteral("#%1 %2 → %3：目标不在线，已回执").arg(id).arg(from->nick, to));
        return;
    }

    const QJsonObject frame = Proto::makePrivate(from->nick, to, text,
                                                 time.isEmpty() ? Proto::nowTime() : time);
    m_server->sendTo(target->id, frame);   // 收件人一份
    m_server->sendTo(id, frame);           // 发件人回显一份，两边各一次，不重复
    ++m_privateCount;

    appendLog(QStringLiteral("私聊"),
              QStringLiteral("[收 %1] #%2 %3 → #%4 %5：%6（中转完成）")
                  .arg(from->threadInfo)
                  .arg(id)
                  .arg(from->nick)
                  .arg(target->id)
                  .arg(to, text.left(24)));
    refreshSessions();
}

void ServerWindow::onLogMessage(const QString &text)
{
    appendLog(QStringLiteral("会话"), text);
}

void ServerWindow::rejectLogin(quint64 id, const QString &reason)
{
    m_server->sendTo(id, Proto::makeLoginFail(reason));
    appendLog(QStringLiteral("拒绝"), QStringLiteral("#%1 登录被拒：%2，连接将被关闭").arg(id).arg(reason));

    // 先把原因帧写出去，再请会话线程退出（会话线程会先冲刷队列再断开）
    SessionInfo *info = m_server->registry()->find(id);
    if (info && info->box)
        info->box->requestStop();
}

void ServerWindow::broadcastSystem(const QString &text)
{
    m_server->broadcast(Proto::makeSystem(text, m_server->registry()->nicks()));
}

void ServerWindow::refreshSessions()
{
    const QVector<SessionInfo> all = m_server->registry()->all();
    m_table->setRowCount(all.size());

    qint64 dropped = 0;
    qint64 delivered = 0;
    for (int row = 0; row < all.size(); ++row) {
        const SessionInfo &info = all.at(row);
        const QString state = info.box && info.box->stopRequested()
                                  ? QStringLiteral("关闭中")
                                  : (info.loggedIn() ? QStringLiteral("已登录")
                                                     : QStringLiteral("待登录"));
        const QStringList cells = {
            QStringLiteral("#%1").arg(info.id),
            info.peer.isEmpty() ? QStringLiteral("—") : info.peer,
            info.loggedIn() ? info.nick : QStringLiteral("—"),
            info.threadInfo.isEmpty() ? QStringLiteral("—") : info.threadInfo,
            QString::number(info.rxFrames),
            QString::number(info.box ? info.box->pending() : 0),
            state};
        for (int col = 0; col < cells.size(); ++col) {
            auto *item = m_table->item(row, col);
            if (!item) {
                item = new QTableWidgetItem;
                m_table->setItem(row, col, item);
            }
            item->setText(cells.at(col));
        }
        if (info.box) {
            dropped += static_cast<qint64>(info.box->dropped());
            delivered += static_cast<qint64>(info.box->delivered());
        }
    }

    const int online = m_server->registry()->onlineCount();
    m_onlineLabel->setText(QStringLiteral("在线 %1 人").arg(online));
    m_totalLabel->setText(QStringLiteral("累计连接 %1").arg(m_server->registry()->totalConnections()));
    m_frameLabel->setText(QStringLiteral("广播 %1 / 私聊 %2 / 投递 %3 帧 / 丢弃 %4")
                              .arg(m_chatCount)
                              .arg(m_privateCount)
                              .arg(delivered)
                              .arg(dropped));
    setWindowTitle(QStringLiteral("多线程聊天室 · 服务器 v%1　在线 %2")
                       .arg(Const::kAppVersion)
                       .arg(online));
}

void ServerWindow::updateStateUi()
{
    const bool running = m_server->running();
    if (running) {
        m_stateLabel->setText(QStringLiteral("● 监听中  0.0.0.0:%1").arg(m_portSpin->value()));
        m_stateLabel->setStyleSheet(QStringLiteral("color:#116d3a;font-weight:600;"));
    } else {
        m_stateLabel->setText(QStringLiteral("● 已停止"));
        m_stateLabel->setStyleSheet(QStringLiteral("color:#8a8f98;font-weight:600;"));
    }
    m_startBtn->setEnabled(!running);
    m_stopBtn->setEnabled(running);
    m_portSpin->setEnabled(!running);
}

void ServerWindow::appendLog(const QString &tag, const QString &text)
{
    const QString line = QStringLiteral("[%1] [%2] %3").arg(Proto::nowStamp(), tag, text);
    m_log->appendPlainText(line);

    if (m_logFile.isOpen()) {
        m_logFile.write(line.toUtf8());
        m_logFile.write("\n");
        m_logFile.flush();
    }
}
