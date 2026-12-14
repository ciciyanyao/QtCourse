#pragma once

#include "chatserver.h"

#include <QFile>
#include <QMainWindow>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

// 服务器主窗口：负责界面、路由决策（昵称校验、消息分发、用户列表同步）与日志留痕。
// 真正的 socket 读写全部在线程池线程里完成，这里只处理排队回主线程的事件。
class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

    bool startServer(quint16 port);
    void stopServer();
    void setLogDir(const QString &dir);
    void setQuiet(bool quiet) { m_quiet = quiet; }   // 演示模式：失败只写日志，不弹模态框
    bool isRunning() const;
    int onlineCount() const;
    QString statsSummary() const;   // 供演示/压测脚本读取的统计串

private slots:
    void onStartClicked();
    void onStopClicked();
    void refreshSessions();
    void onSessionConnected(quint64 id, const QString &peer, const QString &threadInfo);
    void onSessionDisconnected(quint64 id, const QString &reason);
    void onLoginRequested(quint64 id, const QString &nick);
    void onChatReceived(quint64 id, const QString &text, const QString &time);
    void onPrivateReceived(quint64 id, const QString &to, const QString &text, const QString &time);
    void onLogMessage(const QString &text);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void appendLog(const QString &tag, const QString &text);
    void updateStateUi();
    void rejectLogin(quint64 id, const QString &reason);
    void broadcastSystem(const QString &text);

    ChatServer *m_server = nullptr;

    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_stopBtn = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_onlineLabel = nullptr;
    QLabel *m_totalLabel = nullptr;
    QLabel *m_frameLabel = nullptr;
    QTableWidget *m_table = nullptr;
    QPlainTextEdit *m_log = nullptr;

    QFile m_logFile;
    quint64 m_seq = 0;
    qint64 m_chatCount = 0;
    qint64 m_privateCount = 0;
    bool m_quiet = false;
};
