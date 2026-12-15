# Qt 多线程聊天室（实验4 · 多线程程序设计）

Qt 6 多线程多用户聊天室，客户机/服务器结构。服务端用 `QTcpServer + QThreadPool`，
每条连接交给线程池里的一个 `ClientSession`（QRunnable）独占收发；主线程只负责校验、
路由和界面刷新。客户端用 `moveToThread` 把 socket 搬到工作线程，主线程只管界面。

## 一、目录结构

```
Exp4_MultiThreadChat.pro      subdirs 工程，CONFIG += ordered
common/                       协议层（两个子工程共用）
  constants.h                 端口、队列容量、字段长度、学号姓名等常量
  protocol.h/.cpp             一行一条紧凑 JSON 的打包/解包，ChatFrame 值类型
  common.pri
chatserver/                   服务端
  main.cpp                    入口，--port/--autostart/--logdir
  serverwindow.*              主窗口：监听控制、会话表、日志、路由分发
  chatserver.*                QTcpServer 子类：incomingConnection + 线程池投递 + 广播
  clientsession.*             QRunnable 会话：阻塞式收发循环 + 切帧 + 分发
  sessionmailbox.*            每会话出站有界队列（两个 QSemaphore + QMutex）
  sessionregistry.*           主线程独占的会话表（在线、昵称、收帧数）
chatclient/                   客户端
  main.cpp                    入口，--host/--port/--nick/--auto
  chatwindow.*                界面：连接栏、在线用户、聊天区、输入区
  chatclientworker.*          工作对象：socket 在子线程里创建与读写
chatdemo/                     演示程序（一进程内起 1 服务器 + 3 客户端跑剧本）
assets/                       style.qss 与图标（编进 qrc）
screenshots/                  演示截图 01~13
logs/                         服务端运行日志（真实运行产生）
video/                        测试视频
```

## 二、构建

```powershell
# 建议影子构建，构建目录放在工程外，别污染源码树
qmake ..\Exp4_MultiThreadChat\Exp4_MultiThreadChat.pro -spec win32-g++
mingw32-make -j8
```

本机环境：Qt 6.10.3 (mingw_64) + MinGW 13.1.0，构建目录 `..\build-exp4`，
产物落到源码树的 `bin/`。父目录带中文（`D:\Cici\QQ\Qt课程作业`）也能正常构建，
只有 moc 会打一条 `Failed to resolve include "...moc_predefs.h"` 的良性警告。

## 三、运行

```powershell
.\bin\ChatServer.exe --port 8888 --autostart --logdir .\logs
.\bin\ChatClient.exe --host 127.0.0.1 --port 8888 --nick 小希 --auto
```

`ChatServer` 不开 `--autostart` 时停在"未监听"状态，点「启动服务器」才开始 accept。
`ChatClient` 的 `--auto` 表示启动后立刻按参数连接并登录，方便演示与脚本化测试。

演示与自测：

```powershell
.\bin\ChatDemo.exe --shots .\screenshots --logdir .\logs      # 跑 13 步剧本并截图
.\bin\ChatDemo.exe --frames .\video\frames --logdir .\logs     # 顺带按 120ms 出帧
.\bin\ChatDemo.exe --video .\video\demo.mp4 --fps 25 --logdir .\logs   # 逐帧抓真实窗口，ffmpeg 直接编码
.\bin\ChatDemo.exe --stress 200 --logdir .\logs                # 3 客户端各发 200 条，核对收帧
```

`--video` 不是截图拼接：程序按剧本真实操作的同时，用 `QTimer` 每 40ms 把服务器与四个客户端窗口
逐个 `grab()`，按真实窗口尺寸合成一帧，经 `QProcess` 管道以 rawvideo(rgb24) 写进 ffmpeg，
由 libx264 编成 H.264/yuv420p。帧号按真实经过时间推算，抓帧慢一拍就补帧，所以成片时长与真实运行一致。
ffmpeg 不在 PATH 时用环境变量 `CHAT_FFMPEG` 指定 `ffmpeg.exe` 的绝对路径。

`--stress` 会核对每个客户端收到的条数是否等于 `每客户端条数 × 3`、重复是否为 0，
结果写进 `screenshots/stress_summary.txt`，退出码 0 通过、1 失败。

## 四、通信协议

一行一条 UTF-8 JSON，`\n` 结尾；不依赖任何二进制长度头，粘包靠缓冲区切行解决。

| type | 方向 | 字段 | 说明 |
| --- | --- | --- | --- |
| `login` | C→S | name、version | 登录请求 |
| `login_ok` | S→C | name、users[] | 登录通过，带回当前用户列表 |
| `login_fail` | S→C | reason | 昵称非法/重名/连接数已满 |
| `chat` | 双向 | from、text、time、seq | 广播消息，服务端补 from/seq |
| `private` | 双向 | from、to、text、time | 私聊，服务端中转并给发件人回显一份 |
| `system` | S→C | text、time、users[] | 加入/离开/服务器关闭提示 |
| `userlist` | S→C | users[] | 用户列表全量同步 |
| `error` | S→C | text | 单点错误提示（如私聊目标不在线） |
| `ping`/`pong` | 双向 | time | 心跳 |
| `quit` | C→S | — | 主动退出 |

`seq` 由服务端单调递增分配，客户端按 seq 去重，用来证明"广播不重不漏"。

## 五、线程模型（报告里也是这张表）

| 对象 | 所属线程 | 承担的任务 | 跨线程方式 |
| --- | --- | --- | --- |
| `ServerWindow` / `ChatServer` / `SessionRegistry` | 主线程 | 监听、校验、路由、刷新界面、写日志 | 接收会话线程的排队信号 |
| `ClientSession`（QRunnable） | 线程池线程 | 阻塞式读 socket、切帧、解析 JSON、写出站队列 | `emit` 排队信号回主线程；邮箱投递出站帧 |
| `SessionMailbox` | 无亲和性（纯数据） | 有界生产者-消费者队列 | `QSemaphore`（空槽/待发）+ `QMutex` |
| `ChatWindow` | 主线程 | 界面与用户交互 | 排队信号给 worker |
| `ChatClientWorker` | 客户端子线程 | 建 socket、连接、读写、解析帧 | `emit frameReceived(ChatFrame)` 排队回主线程 |

几条硬约束：

- 会话线程**没有事件循环**，`QTcpSocket` 在里面只能用阻塞式 API，
  `write()` 只是进 Qt 内部缓冲，必须 `flush()` 才会真正发到内核。
- socket 必须在使用它的那个线程里 `setSocketDescriptor`，不能拿主线程的 socket 跨线程读。
- 跨线程信号只传已注册的元类型。`QJsonObject` 没有注册，排队连接会**静默丢信号**，
  所以协议层导出 `ChatFrame` 值类型并 `qRegisterMetaType`。

## 六、踩过的三个坑

1. **排队信号传 `QJsonObject` 收不到**：客户端一直停在"已连接，等待登录"。
   改成 `ChatFrame` + `Q_DECLARE_METATYPE` + `qRegisterMetaType("ChatFrame")` 后正常。
2. **`SessionMailbox` 形参取名 `slots`**：`slots` 是 Qt 关键字宏，
   `m_freeSlots(slots)` 被预处理成 `m_freeSlots()`，信号量初值变成 0，
   于是每次 `push` 都抢不到槽位、`tryAcquire` 白等 60ms 后丢帧——表现是
   "服务器日志说登录成功，但客户端一条回包都收不到"。改名为 `capacity` 后修复。
3. **`write()` 后没有 `flush()`**：会话线程无事件循环，写进缓冲的帧永远发不出去。
   在出站 drain 循环里补 `socket.flush()`。

## 七、日志

服务端每次运行在 `--logdir` 下开一个 `server_yyyyMMdd_HHmmss.log`，
每行带毫秒时间戳与分类标签（监听/连接/登录/广播/私聊/拒绝/断开），
广播与私聊行还会带上处理该帧的会话线程号，方便对照"哪条连接由哪个线程服务"。
