-- SQLite 演示库脚本（QSQLITE 模式下 dbhelper.cpp 会自动执行等价语句）
-- 无需 MySQL 服务，Qt 自带 qsqlite.dll 即可运行完整增删改查

CREATE TABLE IF NOT EXISTS t_user (
  id       INTEGER PRIMARY KEY AUTOINCREMENT,
  username VARCHAR(30) NOT NULL UNIQUE,
  password VARCHAR(30) NOT NULL,
  role     VARCHAR(10) NOT NULL
);

CREATE TABLE IF NOT EXISTS t_patient (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  name       VARCHAR(20) NOT NULL,
  gender     VARCHAR(4)  NOT NULL DEFAULT '男',
  age        INTEGER,
  id_card    VARCHAR(18) NOT NULL UNIQUE,
  phone      VARCHAR(15),
  dept       VARCHAR(20),
  doctor     VARCHAR(20),
  visit_date DATE
);
