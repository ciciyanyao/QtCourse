#include "userdao.h"

#include "dbhelper.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QDebug>

bool UserDao::checkLogin(const QString &name, const QString &pwd, QString *role)
{
  QSqlQuery q(DbHelper::database());
  q.prepare(QStringLiteral(
      "SELECT role FROM t_user WHERE username = :u AND password = :p"));
  q.bindValue(QStringLiteral(":u"), name);
  q.bindValue(QStringLiteral(":p"), pwd);

  if (!q.exec()) {
    qWarning() << QStringLiteral("登录查询失败：") << q.lastError().text();
    return false;
  }
  if (!q.next()) {
    return false;
  }
  if (role) {
    *role = q.value(0).toString();
  }
  return true;
}

bool UserDao::idCardExists(const QString &idCard)
{
  QSqlQuery q(DbHelper::database());
  q.prepare(QStringLiteral("SELECT COUNT(*) FROM t_patient WHERE id_card = :c"));
  q.bindValue(QStringLiteral(":c"), idCard);
  if (!q.exec() || !q.next()) {
    return false;
  }
  return q.value(0).toInt() > 0;
}
