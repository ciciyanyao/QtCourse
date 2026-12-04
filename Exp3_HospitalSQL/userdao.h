#pragma once

#include <QString>

// 登录校验单独放在数据访问层，界面不写 SQL
namespace UserDao {

bool checkLogin(const QString &name, const QString &pwd, QString *role);
bool idCardExists(const QString &idCard);

}  // namespace UserDao
