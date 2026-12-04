#pragma once

#include <QSqlDatabase>
#include <QString>

// 数据库连接的唯一入口：整个程序只维护一个具名连接
namespace DbHelper {

bool open();
QSqlDatabase database();
QString lastErrorText();
QString currentDriver();

// 指定驱动。默认 QMYSQL；本机没有 MySQL 驱动时可用 QSQLITE 运行演示数据
void forceDriver(const QString &driver);

// QSQLITE 模式下建表并写入演示数据（MySQL 模式请用 sql/init_hospital.sql）
bool initDemoDatabase();

}  // namespace DbHelper
