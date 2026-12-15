#include "chatwindow.h"

#include "chatclientworker.h"
#include "constants.h"
#include "protocol.h"

#include <QCheckBox>
#include <QColor>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTextBrowser>
#include <QTextCursor>
#include <QThread>
#include <QVBoxLayout>

ChatWindow::ChatWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("多线程聊天室 · 客户端"));
    resize(560, 640);

    buildUi();
    wireWorker();

    appendSystem(QStringLiteral("输入服务器地址与昵称后点击「连接」"));
    setConnectedUi(false);
}

ChatWindow::~ChatWindow()
{
    if (m_thread) {
        QMetaObject::invokeMethod(m_worker, "disconnectFromServer", Qt::QueuedConnection);
        m_thread->quit();
        m_thread->wait(1500);
    }
}

void ChatWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(10, 10, 10, 8);
    root->setSpacing(8);

    // ---- 顶部：地址 / 端口 / 昵称 / 连接 ----
    auto *top = new QHBoxLayout;
    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    m_hostEdit->setFixedWidth(108);
    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(Const::kDefaultPort);
    m_portSpin->setFixedWidth(92);
    m_portSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);   // 去掉上下箭头，四位数端口才不会被挤掉
    m_nickEdit = new QLineEdit(this);
    m_nickEdit->setPlaceholderText(QStringLiteral("昵称"));
    m_nickEdit->setMaxLength(Const::kMaxNickLen);
    m_nickEdit->setFixedWidth(78);
    m_connectBtn = new QPushButton(QStringLiteral("连接"), this);
    m_connectBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_disconnectBtn = new QPushButton(QStringLiteral("断开"), this);
    m_disconnectBtn->setObjectName(QStringLiteral("dangerBtn"));

    top->addWidget(new QLabel(QStringLiteral("服务器"), this));
    top->addWidget(m_hostEdit);
    top->addWidget(m_portSpin);
    top->addWidget(m_nickEdit);
    top->addWidget(m_connectBtn);
    top->addWidget(m_disconnectBtn);
    root->addLayout(top);

    m_banner = new QLabel(this);
    m_banner->setObjectName(QStringLiteral("banner"));
    m_banner->setWordWrap(true);
    m_banner->hide();
    root->addWidget(m_banner);

    // ---- 中部：在线用户 + 消息区 ----
    auto *splitter = new QSplitter(Qt::Horizontal, this);

    auto *leftBox = new QGroupBox(this);   // 标题交给下面的 m_usersTitle，避免两个「在线用户」叠在一起
    auto *leftLayout = new QVBoxLayout(leftBox);
    leftLayout->setContentsMargins(6, 6, 6, 6);
    m_usersTitle = new QLabel(QStringLiteral("在线用户 (0)"), this);
    m_usersTitle->setObjectName(QStringLiteral("usersTitle"));
    m_userList = new QListWidget(this);
    m_userList->setObjectName(QStringLiteral("userList"));
    leftLayout->addWidget(m_usersTitle);
    leftLayout->addWidget(m_userList);
    auto *tip = new QLabel(QStringLiteral("勾选「私聊」后可对选中用户私发"), this);
    tip->setObjectName(QStringLiteral("hintLabel"));
    tip->setWordWrap(true);
    leftLayout->addWidget(tip);

    auto *rightBox = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(rightBox);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(6);
    m_view = new QTextBrowser(this);
    m_view->setObjectName(QStringLiteral("chatView"));
    m_view->setOpenExternalLinks(false);
    rightLayout->addWidget(m_view, 1);

    auto *inputRow = new QHBoxLayout;
    m_input = new QPlainTextEdit(this);
    m_input->setObjectName(QStringLiteral("inputEdit"));
    m_input->setPlaceholderText(QStringLiteral("输入消息，Ctrl+Enter 发送"));
    m_input->setFixedHeight(72);
    inputRow->addWidget(m_input, 1);

    auto *sendCol = new QVBoxLayout;
    m_sendBtn = new QPushButton(QStringLiteral("发送"), this);
    m_sendBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_sendBtn->setMinimumHeight(30);
    m_privateCheck = new QCheckBox(QStringLiteral("私聊选中用户"), this);
    sendCol->addWidget(m_sendBtn);
    sendCol->addWidget(m_privateCheck);
    sendCol->addStretch();
    inputRow->addLayout(sendCol);
    rightLayout->addLayout(inputRow);

    splitter->addWidget(leftBox);
    splitter->addWidget(rightBox);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({150, 380});
    root->addWidget(splitter, 1);

    setCentralWidget(central);

    connect(m_connectBtn, &QPushButton::clicked, this, &ChatWindow::onConnectClicked);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &ChatWindow::onDisconnectClicked);
    connect(m_sendBtn, &QPushButton::clicked, this, &ChatWindow::onSendClicked);
    connect(m_userList, &QListWidget::itemClicked, this, &ChatWindow::onUserActivated);

    auto *sendShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Return")), this);
    connect(sendShortcut, &QShortcut::activated, this, &ChatWindow::onSendClicked);

    auto *author = new QLabel(
        QStringLiteral("%1  %2").arg(Const::kStudentNo, Const::kStudentName), this);
    author->setObjectName(QStringLiteral("authorLabel"));
    QFont authorFont = author->font();
    authorFont.setPointSizeF(8.5);   // 状态栏窄，字号收一点，别把「收 N 条」挤没了
    author->setFont(authorFont);
    statusBar()->addPermanentWidget(author);
    m_countLabel = new QLabel(QStringLiteral("收 0 条"), this);
    m_stateLabel = new QLabel(QStringLiteral("未连接"), this);
    statusBar()->addWidget(m_stateLabel);
    statusBar()->addPermanentWidget(m_countLabel);
}

void ChatWindow::wireWorker()
{
    m_thread = new QThread(this);
    m_worker = new ChatClientWorker;   // 无父对象，稍后 moveToThread
    m_worker->moveToThread(m_thread);

    connect(this, &ChatWindow::requestConnect, m_worker, &ChatClientWorker::startConnect);
    connect(this, &ChatWindow::requestChat, m_worker, &ChatClientWorker::sendChat);
    connect(this, &ChatWindow::requestPrivate, m_worker, &ChatClientWorker::sendPrivate);
    connect(this, &ChatWindow::requestDisconnect, m_worker, &ChatClientWorker::disconnectFromServer);
    connect(this, &ChatWindow::requestAbort, m_worker, &ChatClientWorker::abortConnection);

    connect(m_worker, &ChatClientWorker::stateChanged, this, &ChatWindow::onWorkerState);
    connect(m_worker, &ChatClientWorker::frameReceived, this, &ChatWindow::onFrame);
    connect(m_worker, &ChatClientWorker::logLine, this, [this](const QString &text) {
        appendError(text);
    });

    m_thread->start();
}

void ChatWindow::onConnectClicked()
{
    const QString host = m_hostEdit->text().trimmed();
    const QString nick = m_nickEdit->text().trimmed();
    if (host.isEmpty()) {
        showBanner(QStringLiteral("请填写服务器地址"), false);
        return;
    }
    if (nick.isEmpty()) {
        showBanner(QStringLiteral("请填写昵称"), false);
        return;
    }
    connectToServer(host, static_cast<quint16>(m_portSpin->value()), nick);
}

void ChatWindow::onDisconnectClicked()
{
    disconnectGraceful();
}

void ChatWindow::connectToServer(const QString &host, quint16 port, const QString &nick)
{
    m_nick = nick;
    m_loggedIn = false;
    m_nickEdit->setText(nick);
    m_portSpin->setValue(port);
    m_hostEdit->setText(host);
    m_countLabel->setText(QStringLiteral("收 0 条"));
    m_seenSeq.clear();
    m_receivedChat = 0;
    m_duplicates = 0;

    emit requestConnect(host, port, nick);
}

void ChatWindow::sendBroadcast(const QString &text)
{
    const QString body = text.trimmed();
    if (body.isEmpty())
        return;
    if (!m_loggedIn) {
        showBanner(QStringLiteral("尚未登录，消息未发送"), false);
        return;
    }
    emit requestChat(body);
}

void ChatWindow::sendPrivateTo(const QString &to, const QString &text)
{
    const QString body = text.trimmed();
    if (body.isEmpty() || !m_loggedIn)
        return;
    emit requestPrivate(to, body);
}

void ChatWindow::disconnectGraceful()
{
    if (!m_connected)
        return;
    emit requestDisconnect();
    appendSystem(QStringLiteral("已请求断开连接"));
}

void ChatWindow::setDraftText(const QString &text)
{
    m_input->setPlainText(text);
    m_input->moveCursor(QTextCursor::End);   // 光标跟着文字走，录像里像真在打字
}

void ChatWindow::submitDraft()
{
    onSendClicked();                          // 与点「发送」按钮同一条路径
}

// 录像用：在左侧名单里选中私聊对象并勾上「私聊」，之后发送就走服务器中转
void ChatWindow::setPrivateMode(bool on, const QString &target)
{
    if (!target.isEmpty()) {
        for (int i = 0; i < m_userList->count(); ++i) {
            QListWidgetItem *item = m_userList->item(i);
            if (item->data(Qt::UserRole).toString() == target) {
                m_userList->setCurrentItem(item);
                break;
            }
        }
    }
    m_privateCheck->setChecked(on);
}

void ChatWindow::abortNow()
{
    emit requestAbort();
}

void ChatWindow::onSendClicked()
{
    const QString body = m_input->toPlainText().trimmed();
    if (body.isEmpty())
        return;

    if (!m_loggedIn) {
        showBanner(QStringLiteral("尚未登录，消息未发送"), false);
        return;
    }

    const bool wantPrivate = m_privateCheck->isChecked();
    if (wantPrivate) {
        QListWidgetItem *item = m_userList->currentItem();
        if (!item) {
            showBanner(QStringLiteral("请先在左侧选择一个私聊对象"), false);
            return;
        }
        const QString target = item->data(Qt::UserRole).toString();
        emit requestPrivate(target, body);
    } else {
        emit requestChat(body);
    }
    m_input->clear();
    m_input->setFocus();
}

void ChatWindow::onUserActivated()
{
    QListWidgetItem *item = m_userList->currentItem();
    if (item)
        m_privateCheck->setChecked(true);
}

void ChatWindow::onWorkerState(const QString &state, const QString &detail)
{
    if (state == QStringLiteral("connecting")) {
        m_connected = false;
        setConnectedUi(false);
        showBanner(QStringLiteral("正在连接 %1 …").arg(detail), true);
        m_stateLabel->setText(QStringLiteral("连接中"));
    } else if (state == QStringLiteral("connected")) {
        m_connected = true;
        m_stateLabel->setText(QStringLiteral("已连接，登录中"));
        setConnectedUi(true);
    } else if (state == QStringLiteral("closed") || state == QStringLiteral("failed")) {
        const bool failed = (state == QStringLiteral("failed"));
        m_connected = false;
        m_loggedIn = false;
        setConnectedUi(false);
        showBanner(failed ? QStringLiteral("连接失败：%1").arg(detail)
                          : QStringLiteral("与服务端的连接已断开：%1").arg(detail),
                   false);
        m_stateLabel->setText(failed ? QStringLiteral("连接失败") : QStringLiteral("已断开"));
        appendSystem(failed ? QStringLiteral("连接服务器失败，请检查地址、端口与服务器状态")
                            : QStringLiteral("连接已断开，可重新点击「连接」"));
    }
}

void ChatWindow::onFrame(const ChatFrame &frame)
{
    const QString &type = frame.type;
    const QString &time = frame.time;

    if (type == Proto::kTypeLoginOk) {
        m_nick = frame.name;
        m_loggedIn = true;
        setConnectedUi(true);
        setUsers(frame.users);
        showBanner(QStringLiteral("已登录，昵称「%1」，当前在线 %2 人")
                       .arg(m_nick)
                       .arg(m_userList->count()),
                   true);
        m_stateLabel->setText(QStringLiteral("已连接 · %1").arg(m_nick));
        m_clearHintOnNext = true;
        appendSystem(QStringLiteral("欢迎，%1").arg(m_nick));
    } else if (type == Proto::kTypeLoginFail) {
        m_loggedIn = false;
        showBanner(QStringLiteral("登录被拒绝：%1").arg(frame.reason), false);
        appendError(QStringLiteral("登录被拒绝：%1").arg(frame.reason));
        emit requestDisconnect();
    } else if (type == Proto::kTypeChat) {
        if (frame.seq > 0 && m_seenSeq.contains(frame.seq)) {
            ++m_duplicates;
            appendError(QStringLiteral("检测到重复消息 seq=%1，已忽略").arg(frame.seq));
            updateCounters();
            return;
        }
        if (frame.seq > 0)
            m_seenSeq.insert(frame.seq);
        ++m_receivedChat;
        appendChat(frame.from, frame.text, time);
        updateCounters();
    } else if (type == Proto::kTypePrivate) {
        appendPrivate(frame.from, frame.to, frame.text, time);
    } else if (type == Proto::kTypeSystem) {
        appendSystem(QStringLiteral("%1 %2").arg(time, frame.text));
        if (!frame.users.isEmpty())
            setUsers(frame.users);
    } else if (type == Proto::kTypeUserList) {
        setUsers(frame.users);
    } else if (type == Proto::kTypeError) {
        appendError(frame.text);
    }
}

void ChatWindow::setUsers(const QStringList &users)
{
    const QString current = m_userList->currentItem()
                                ? m_userList->currentItem()->data(Qt::UserRole).toString()
                                : QString();

    m_userList->clear();
    QStringList sorted = users;
    sorted.removeDuplicates();
    sorted.sort(Qt::CaseInsensitive);
    for (const QString &name : sorted) {
        auto *item = new QListWidgetItem(name == m_nick
                                             ? QStringLiteral("%1（我）").arg(name)
                                             : name);
        item->setData(Qt::UserRole, name);
        m_userList->addItem(item);
        if (name == current)
            m_userList->setCurrentItem(item);
    }
    m_usersTitle->setText(QStringLiteral("在线用户 (%1)").arg(sorted.size()));
    setWindowTitle(QStringLiteral("%1 · 多线程聊天室").arg(m_nick));
}

void ChatWindow::setConnectedUi(bool connected)
{
    const bool ready = connected && m_loggedIn;
    m_connectBtn->setEnabled(!m_connected);
    m_disconnectBtn->setEnabled(m_connected);
    m_sendBtn->setEnabled(ready);
    m_input->setEnabled(ready);
    m_privateCheck->setEnabled(ready);
    m_nickEdit->setEnabled(!m_connected);
    m_hostEdit->setEnabled(!m_connected);
    m_portSpin->setEnabled(!m_connected);
    if (!ready)
        m_stateLabel->setText(m_connected ? QStringLiteral("已连接，等待登录")
                                          : QStringLiteral("未连接"));
}

void ChatWindow::showBanner(const QString &text, bool ok)
{
    m_banner->setText(text);
    m_banner->setStyleSheet(ok ? QStringLiteral("background:#e8f6ee;color:#116d3a;border:1px solid #b7e2c8;"
                                                "border-radius:6px;padding:6px 10px;")
                               : QStringLiteral("background:#fdecec;color:#a12727;border:1px solid #f3c1c1;"
                                                "border-radius:6px;padding:6px 10px;"));
    m_banner->show();
}

QString ChatWindow::nickColor(const QString &nick) const
{
    uint h = static_cast<uint>(qHash(nick));
    const int hue = static_cast<int>(h % 360);
    return QColor::fromHsv(hue, 150, 130).name();
}

void ChatWindow::appendHtml(const QString &html)
{
    if (m_clearHintOnNext) {
        m_view->clear();   // 开场那行「输入地址后点击连接」的提示，登录成功后就不该还挂着
        m_clearHintOnNext = false;
    }
    m_view->append(html);
    if (QScrollBar *bar = m_view->verticalScrollBar())
        bar->setValue(bar->maximum());
}

void ChatWindow::appendSystem(const QString &text)
{
    appendHtml(QStringLiteral("<div style='color:#8a8f98;font-style:italic;margin:3px 0'>· %1</div>")
                   .arg(text.toHtmlEscaped()));
}

void ChatWindow::appendError(const QString &text)
{
    appendHtml(QStringLiteral("<div style='color:#a12727;margin:3px 0'>⚠ %1</div>")
                   .arg(text.toHtmlEscaped()));
}

void ChatWindow::appendChat(const QString &from, const QString &text, const QString &time)
{
    QString body = text.toHtmlEscaped();
    body.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    appendHtml(QStringLiteral("<div style='margin:4px 0'>"
                              "<span style='color:#9aa0a6'>[%1]</span> "
                              "<b style='color:%2'>%3</b>：%4</div>")
                   .arg(time.toHtmlEscaped(), nickColor(from), from.toHtmlEscaped(), body));
}

void ChatWindow::appendPrivate(const QString &from, const QString &to, const QString &text,
                               const QString &time)
{
    QString body = text.toHtmlEscaped();
    body.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    const bool mine = (from == m_nick);
    appendHtml(QStringLiteral("<div style='margin:4px 0;background:#f5f0fb;border-left:3px solid #8b5cf6;"
                              "padding:3px 6px'>"
                              "<span style='color:#9aa0a6'>[%1]</span> "
                              "<b style='color:#6d28d9'>%2 → %3</b>：%4</div>")
                   .arg(time.toHtmlEscaped(),
                        mine ? QStringLiteral("我") : from.toHtmlEscaped(), to.toHtmlEscaped(), body));
}

void ChatWindow::updateCounters()
{
    m_countLabel->setText(QStringLiteral("收 %1 / 重复 %2")
                              .arg(m_receivedChat)
                              .arg(m_duplicates));
}
