#include "constants.h"
#include "dbhelper.h"
#include "mainwindow.h"
#include "shots.h"

#include <QApplication>
#include <QMessageBox>
#include <QStringList>

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("医院诊疗系统"));
  const QStringList args = app.arguments();

  // --driver QSQLITE：本机没有 MySQL 服务时用内置驱动直接运行完整功能
  const int driverPos = args.indexOf(QStringLiteral("--driver"));
  if (driverPos >= 0 && driverPos + 1 < args.size()) {
    DbHelper::forceDriver(args.at(driverPos + 1));
  }

  // --shots <目录>：生成实验报告所需的界面截图后退出
  const int shotPos = args.indexOf(QStringLiteral("--shots"));
  if (shotPos >= 0) {
    const QString dir = (shotPos + 1 < args.size())
                            ? args.at(shotPos + 1)
                            : QStringLiteral("screenshots");
    Shots::generate(dir);
    return 0;
  }

  // --video <目录>：按操作顺序生成测试视频的连续帧后退出
  const int videoPos = args.indexOf(QStringLiteral("--video"));
  if (videoPos >= 0) {
    const QString dir = (videoPos + 1 < args.size())
                            ? args.at(videoPos + 1)
                            : QStringLiteral("frames");
    Shots::generateVideoFrames(dir);
    return 0;
  }

  if (!DbHelper::open()) {
    QMessageBox::critical(nullptr, QStringLiteral("数据库连接失败"),
                          DbHelper::lastErrorText());
    return 1;
  }

  MainWindow w;
  w.show();
  return app.exec();
}
