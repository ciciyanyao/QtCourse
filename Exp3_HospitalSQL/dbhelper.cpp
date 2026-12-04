#include "dbhelper.h"

#include "constants.h"

#include <QDebug>
#include <QList>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {
QString g_driver;
QString g_lastError;
}

void DbHelper::forceDriver(const QString &driver)
{
  g_driver = driver;
}

QString DbHelper::currentDriver()
{
  return g_driver.isEmpty() ? hospital::kDriverMysql : g_driver;
}

QString DbHelper::lastErrorText()
{
  return g_lastError;
}

QSqlDatabase DbHelper::database()
{
  return QSqlDatabase::database(hospital::kConnName);
}

bool DbHelper::open()
{
  const QString driver = currentDriver();
  if (QSqlDatabase::contains(hospital::kConnName)) {
    QSqlDatabase::removeDatabase(hospital::kConnName);
  }

  QSqlDatabase db = QSqlDatabase::addDatabase(driver, hospital::kConnName);
  if (driver == hospital::kDriverSqlite) {
    db.setDatabaseName(hospital::kDemoDbFile);
  } else {
    db.setHostName(QStringLiteral("127.0.0.1"));
    db.setPort(3306);
    db.setDatabaseName(hospital::kDbName);
    db.setUserName(QStringLiteral("root"));
    db.setPassword(QStringLiteral("123456"));
  }

  if (!db.open()) {
    const QSqlError err = db.lastError();
    // QSqlError::text() 会把 driverText 和 databaseText 拼两遍，这里去重
    g_lastError = (err.driverText() == err.databaseText())
                      ? err.driverText()
                      : err.text();
    qWarning() << QStringLiteral("数据库连接失败：") << g_lastError;
    return false;
  }

  if (driver == hospital::kDriverSqlite && !initDemoDatabase()) {
    g_lastError = QStringLiteral("演示数据初始化失败");
    return false;
  }

  g_lastError.clear();
  return true;
}

bool DbHelper::initDemoDatabase()
{
  QSqlQuery q(database());
  const QString createUser = QStringLiteral(
      "CREATE TABLE IF NOT EXISTS t_user ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
      "username VARCHAR(30) NOT NULL UNIQUE,"
      "password VARCHAR(30) NOT NULL,"
      "role VARCHAR(10) NOT NULL)");
  const QString createPatient = QStringLiteral(
      "CREATE TABLE IF NOT EXISTS t_patient ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
      "name VARCHAR(20) NOT NULL,"
      "gender VARCHAR(4) NOT NULL DEFAULT '男',"
      "age INTEGER,"
      "id_card VARCHAR(18) NOT NULL UNIQUE,"
      "phone VARCHAR(15),"
      "dept VARCHAR(20),"
      "doctor VARCHAR(20),"
      "visit_date DATE)");

  if (!q.exec(createUser) || !q.exec(createPatient)) {
    qWarning() << QStringLiteral("建表失败：") << q.lastError().text();
    return false;
  }

  if (q.exec(QStringLiteral("SELECT COUNT(*) FROM t_user")) && q.next()
      && q.value(0).toInt() == 0) {
    const QString insertUser = QStringLiteral(
        "INSERT INTO t_user (username, password, role) VALUES (?, ?, ?)");
    const QList<QVariantList> users = {
        {QStringLiteral("admin"), QStringLiteral("123456"), QStringLiteral("admin")},
        {QStringLiteral("doctor01"), QStringLiteral("888888"), QStringLiteral("doctor")},
        {QStringLiteral("doctor02"), QStringLiteral("666666"), QStringLiteral("doctor")}};
    for (const QVariantList &row : users) {
      q.prepare(insertUser);
      for (const QVariant &v : row) {
        q.addBindValue(v);
      }
      q.exec();
    }
  }

  if (q.exec(QStringLiteral("SELECT COUNT(*) FROM t_patient")) && q.next()
      && q.value(0).toInt() == 0) {
    const QString insertPatient = QStringLiteral(
        "INSERT INTO t_patient (name, gender, age, id_card, phone, dept, doctor, visit_date) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    const QList<QVariantList> patients = {
        {QStringLiteral("张伟"), QStringLiteral("男"), 34, QStringLiteral("440301199001011234"), QStringLiteral("13800138001"), QStringLiteral("心内科"), QStringLiteral("李敏"), QStringLiteral("2026-11-20")},
        {QStringLiteral("李娜"), QStringLiteral("女"), 28, QStringLiteral("440301199803025647"), QStringLiteral("13800138002"), QStringLiteral("呼吸内科"), QStringLiteral("王强"), QStringLiteral("2026-11-21")},
        {QStringLiteral("王芳"), QStringLiteral("女"), 45, QStringLiteral("440301198106073218"), QStringLiteral("13800138003"), QStringLiteral("消化内科"), QStringLiteral("陈静"), QStringLiteral("2026-11-22")},
        {QStringLiteral("刘强"), QStringLiteral("男"), 52, QStringLiteral("440301197402149035"), QStringLiteral("13800138004"), QStringLiteral("心内科"), QStringLiteral("李敏"), QStringLiteral("2026-11-23")},
        {QStringLiteral("陈静"), QStringLiteral("女"), 31, QStringLiteral("440301199509204428"), QStringLiteral("13800138005"), QStringLiteral("神经内科"), QStringLiteral("赵明"), QStringLiteral("2026-11-24")},
        {QStringLiteral("杨帆"), QStringLiteral("男"), 26, QStringLiteral("440301200003118217"), QStringLiteral("13800138006"), QStringLiteral("骨科"), QStringLiteral("孙浩"), QStringLiteral("2026-11-25")},
        {QStringLiteral("赵敏"), QStringLiteral("女"), 39, QStringLiteral("440301198712269846"), QStringLiteral("13800138007"), QStringLiteral("呼吸内科"), QStringLiteral("王强"), QStringLiteral("2026-11-26")},
        {QStringLiteral("黄磊"), QStringLiteral("男"), 61, QStringLiteral("440301196503083615"), QStringLiteral("13800138008"), QStringLiteral("心内科"), QStringLiteral("李敏"), QStringLiteral("2026-11-27")},
        {QStringLiteral("周婷"), QStringLiteral("女"), 23, QStringLiteral("440301200308155029"), QStringLiteral("13800138009"), QStringLiteral("皮肤科"), QStringLiteral("吴倩"), QStringLiteral("2026-11-28")},
        {QStringLiteral("吴昊"), QStringLiteral("男"), 47, QStringLiteral("440301197908121793"), QStringLiteral("13800138010"), QStringLiteral("消化内科"), QStringLiteral("陈静"), QStringLiteral("2026-11-29")}};
    for (const QVariantList &row : patients) {
      q.prepare(insertPatient);
      for (const QVariant &v : row) {
        q.addBindValue(v);
      }
      q.exec();
    }
  }
  return true;
}
