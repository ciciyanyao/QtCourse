#pragma once

#include <QString>

// 截图模式：用真实界面状态生成实验报告所需的结果截图
namespace Shots {
void generate(const QString &outDir);
void generateVideoFrames(const QString &outDir);
}
