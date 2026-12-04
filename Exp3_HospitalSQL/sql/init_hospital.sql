-- MySQL 8.0 / Navicat 建表脚本
-- 库名 hospital，字符集 utf8mb4

CREATE DATABASE IF NOT EXISTS hospital
  DEFAULT CHARSET utf8mb4 COLLATE utf8mb4_general_ci;
USE hospital;

CREATE TABLE IF NOT EXISTS t_user (
  id       INT AUTO_INCREMENT PRIMARY KEY,
  username VARCHAR(30) NOT NULL UNIQUE,
  password VARCHAR(30) NOT NULL,
  role     VARCHAR(10) NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS t_patient (
  id         INT AUTO_INCREMENT PRIMARY KEY,
  name       VARCHAR(20) NOT NULL,
  gender     VARCHAR(4)  NOT NULL DEFAULT '男',
  age        INT         NULL,
  id_card    VARCHAR(18) NOT NULL,
  phone      VARCHAR(15) NULL,
  dept       VARCHAR(20) NULL,
  doctor     VARCHAR(20) NULL,
  visit_date DATE        NULL,
  UNIQUE KEY uk_id_card (id_card)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO t_user (username, password, role) VALUES
  ('admin',    '123456', 'admin'),
  ('doctor01', '888888', 'doctor'),
  ('doctor02', '666666', 'doctor');

INSERT INTO t_patient (name, gender, age, id_card, phone, dept, doctor, visit_date) VALUES
  ('张伟', '男', 34, '440301199001011234', '13800138001', '心内科',   '李敏', '2026-11-20'),
  ('李娜', '女', 28, '440301199803025647', '13800138002', '呼吸内科', '王强', '2026-11-21'),
  ('王芳', '女', 45, '440301198106073218', '13800138003', '消化内科', '陈静', '2026-11-22'),
  ('刘强', '男', 52, '440301197402149035', '13800138004', '心内科',   '李敏', '2026-11-23'),
  ('陈静', '女', 31, '440301199509204428', '13800138005', '神经内科', '赵明', '2026-11-24'),
  ('杨帆', '男', 26, '440301200003118217', '13800138006', '骨科',     '孙浩', '2026-11-25'),
  ('赵敏', '女', 39, '440301198712269846', '13800138007', '呼吸内科', '王强', '2026-11-26'),
  ('黄磊', '男', 61, '440301196503083615', '13800138008', '心内科',   '李敏', '2026-11-27'),
  ('周婷', '女', 23, '440301200308155029', '13800138009', '皮肤科',   '吴倩', '2026-11-28'),
  ('吴昊', '男', 47, '440301197908121793', '13800138010', '消化内科', '陈静', '2026-11-29');
