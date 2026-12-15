#pragma once

#include <QString>
#include <QtGlobal>

// 全局常量：协议、线程池、界面文案都从这里取，避免多处硬编码
namespace Const {

inline constexpr quint16 kDefaultPort = 8888;   // 默认监听端口
inline constexpr int kMaxClients = 32;          // 线程池线程数 = 并发连接上限
inline constexpr int kQueueSlots = 64;          // 每个会话出站队列的容量（信号量计数）
inline constexpr int kPollMs = 20;              // 会话线程单次等待读的毫秒数
inline constexpr int kMaxNickLen = 12;          // 昵称最大长度
inline constexpr int kMaxTextLen = 2000;        // 单条消息最大字符数
inline constexpr int kMaxBufferedBytes = 256 * 1024;  // 单连接未成帧数据的上限

inline const QString kStudentName = QStringLiteral("周勤希");
inline const QString kStudentNo = QStringLiteral("2024414300228");
inline const QString kAppVersion = QStringLiteral("1.0");

}  // namespace Const
