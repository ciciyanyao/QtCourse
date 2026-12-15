#pragma once

#include "protocol.h"

#include <QMainWindow>
#include <QSet>
#include <QStringList>

class ChatClientWorker;
class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTextBrowser;
class QThread;

// 客户端主窗口：界面线程只做显示与输入，网络收发放到工作线程。
class ChatWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ChatWindow(QWidget *parent = nullptr);
    ~ChatWindow() override;

    // 供演示脚本调用
    void connectToServer(const QString &host, quint16 port, const QString &nick);
    void sendBroadcast(const QString &text);
    void sendPrivateTo(const QString &to, const QString &text);
    void disconnectGraceful();
    void abortNow();

    // 录像用：把草稿逐字写进输入框、再像点「发送」一样提交，录像里能看到真实的输入过程
    void setDraftText(const QString &text);
    void submitDraft();
    void setPrivateMode(bool on, const QString &target = QString());

    QString nick() const { return m_nick; }
    int receivedChatCount() const { return m_receivedChat; }
    int duplicateCount() const { return m_duplicates; }
    bool loggedIn() const { return m_loggedIn; }

signals:
    void requestConnect(const QString &host, quint16 port, const QString &nick);
    void requestChat(const QString &text);
    void requestPrivate(const QString &to, const QString &text);
    void requestDisconnect();
    void requestAbort();

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onSendClicked();
    void onUserActivated();
    void onWorkerState(const QString &state, const QString &detail);
    void onFrame(const ChatFrame &frame);

private:
    void buildUi();
    void wireWorker();
    void appendHtml(const QString &html);
    void appendSystem(const QString &text);
    void appendError(const QString &text);
    void appendChat(const QString &from, const QString &text, const QString &time);
    void appendPrivate(const QString &from, const QString &to, const QString &text, const QString &time);
    void setUsers(const QStringList &users);
    void setConnectedUi(bool connected);
    void showBanner(const QString &text, bool ok);
    void updateCounters();
    QString nickColor(const QString &nick) const;

    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QLineEdit *m_nickEdit = nullptr;
    QPushButton *m_connectBtn = nullptr;
    QPushButton *m_disconnectBtn = nullptr;
    QLabel *m_banner = nullptr;
    QLabel *m_usersTitle = nullptr;
    QListWidget *m_userList = nullptr;
    QTextBrowser *m_view = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QPushButton *m_sendBtn = nullptr;
    QCheckBox *m_privateCheck = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_countLabel = nullptr;

    QThread *m_thread = nullptr;
    ChatClientWorker *m_worker = nullptr;

    QString m_nick;
    bool m_loggedIn = false;
    bool m_connected = false;
    bool m_clearHintOnNext = false;   // 首条真实消息到来时先清掉开场的提示行
    int m_receivedChat = 0;
    int m_duplicates = 0;
    QSet<qint64> m_seenSeq;
};
