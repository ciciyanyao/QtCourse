#pragma once

#include <QObject>
#include <QPixmap>
#include <QString>
#include <QVector>

#include <functional>

class ChatWindow;
class QTimer;
class ServerWindow;

// 演示/取证工具：在一个进程里同时拉起真实服务器窗口和多个真实客户端窗口，
// 按剧本自动收发、断开、重连，并在关键节点抓图、按帧抓图供报告与视频使用。
// 它们走的仍是真实的 TCP 环回连接与线程池，因此截图反映的是程序的真实状态。
class ChatDemo : public QObject
{
    Q_OBJECT

public:
    ChatDemo(const QString &shotDir, const QString &frameDir, QObject *parent = nullptr);
    ~ChatDemo() override;

    void setLogDir(const QString &dir) { m_logDir = dir; }
    void setPort(quint16 port) { m_port = port; }

    void startScenario();          // 完整剧本：3 客户端、广播、私聊、连发、异常断开、重连、停服
    void startStress(int perClient);   // 压测：3 客户端各发 N 条，最后核对收帧数量

signals:
    void finished(int exitCode);

private:
    struct Step
    {
        int delayMs = 0;
        std::function<void()> action;
    };

    void prepareWindows(int clientCount);
    void enqueue(int delayMs, std::function<void()> action);
    void runNext();
    void finish(int exitCode);

    void capture(const QString &name, const QVector<int> &clientIndexes, bool withServer);
    QPixmap compose(const QVector<int> &clientIndexes, bool withServer) const;
    void tickFrame();

    void writeSummary(const QString &text);

    QString m_shotDir;
    QString m_frameDir;
    QString m_logDir;
    quint16 m_port = 8888;

    ServerWindow *m_server = nullptr;
    QVector<ChatWindow *> m_clients;
    QVector<Step> m_steps;
    int m_index = 0;
    int m_frameIndex = 0;
    QTimer *m_frameTimer = nullptr;
    int m_exitCode = 0;
    int m_sent = 0;   // 压测已发送条数
};
