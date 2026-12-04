#pragma once

#include <QString>

namespace hospital {

inline const char *kConnName = "hospital_connection";

// 学号与姓名集中放在这里，界面上的开发者信息改这一处即可
inline const QString kStudentNo = QStringLiteral("2024414300228");
inline const QString kStudentName = QStringLiteral("周勤希");

inline const QString kDbName = QStringLiteral("hospital");
inline const QString kDemoDbFile = QStringLiteral("hospital_demo.db");
inline const QString kDriverMysql = QStringLiteral("QMYSQL");
inline const QString kDriverSqlite = QStringLiteral("QSQLITE");

}  // namespace hospital
