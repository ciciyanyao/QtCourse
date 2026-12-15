#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QString>
#include <QVector>

#include <functional>

class ChatWindow;
class QProcess;
class QTimer;
class ServerWindow;

// 演示/取证工具：在一个进程里同时拉起真实服务器窗口和多个真实客户端窗口，
// 按剧本自动收发、断开、重连，并在关键节点抓图；需要视频时把每一帧真实界面
// 直接灌进 ffmpeg 的标准输入，由 ffmpeg 编码成 MP4。
// 它们走的仍是真实的 TCP 环回连接与线程池，因此画面反映的是程序的真实状态。
class ChatDemo : public QObject
{
    Q_OBJECT

public:
    ChatDemo(const QString &shotDir, const QString &frameDir, QObject *parent = nullptr);
    ~ChatDemo() override;

    void setLogDir(const QString &dir) { m_logDir = dir; }
    void setPort(quint16 port) { m_port = port; }
    void setVideoPath(const QString &path) { m_videoPath = path; }
    void setVideoFps(int fps) { m_fps = qBound(10, fps, 60); }

    void startScenario();          // 完整剧本：3 客户端、广播、私聊、连发、异常断开、重连、停服
    void startStress(int perClient);   // 压测：3 客户端各发 N 条，最后核对收帧数量

signals:
    void finished(int exitCode);

private:
    struct Step
    {
        int delayMs = 0;
        QString caption;               // 这一步执行时标题条上显示的文字
        std::function<void()> action;
    };

    void prepareWindows(int clientCount);
    void enqueue(int delayMs, std::function<void()> action);
    void runNext();
    void finish(int exitCode);

    void capture(const QString &name, const QVector<int> &clientIndexes, bool withServer);
    QPixmap compose(const QVector<int> &clientIndexes, bool withServer) const;
    void tickFrame();

    // ---- 视频：Qt 逐帧渲染 + ffmpeg 编码 ----
    void startVideo();
    void stopVideo();
    void tickVideo();
    QPixmap composeVideoFrame() const;                 // 固定版式：标题条 + 服务器 + 被拒客户端 / 三个客户端
    void say(int clientIndex, const QString &text);    // 逐字输入后点发送
    void caption(const QString &text) { m_pendingCaption = text; }

    void writeSummary(const QString &text);

    QString m_shotDir;
    QString m_frameDir;
    QString m_logDir;
    QString m_videoPath;
    QString m_caption;         // 当前帧标题条上的步骤文字
    QString m_pendingCaption;  // 下一步开始时要切换成的文字
    quint16 m_port = 8888;

    ServerWindow *m_server = nullptr;
    QVector<ChatWindow *> m_clients;
    QVector<Step> m_steps;
    int m_index = 0;
    int m_frameIndex = 0;
    QTimer *m_frameTimer = nullptr;
    int m_exitCode = 0;
    int m_sent = 0;   // 压测已发送条数

    QProcess *m_ffmpeg = nullptr;
    QTimer *m_videoTimer = nullptr;
    QElapsedTimer m_videoClock;
    QImage m_videoImage;
    qint64 m_framesWritten = 0;
    int m_fps = 20;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    int m_rawW = 0;         // 合成画布原始尺寸（按真实窗口像素排版，最后再整体缩到输出分辨率）
    int m_rawH = 0;
    int m_serverW = 0;      // 窗口 show 之后的真实尺寸（布局会把最小宽度撑大，不能写死常量）
    int m_serverH = 0;
    int m_clientW = 0;
    int m_clientH = 0;
};

