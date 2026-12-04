#pragma once

#include <QDialog>
#include <QWidget>
#include <QStringList>

class QLabel;
class QLineEdit;
class QComboBox;
class QTableView;
class QToolBar;
class QAction;
class QSqlTableModel;
class QSqlQueryModel;
class QAbstractItemModel;

struct Patient
{
  QString name;
  QString gender;
  int age = 0;
  QString idCard;
  QString phone;
  QString dept;
  QString doctor;
  QString visitDate;
};

// 新增 / 修改患者信息用的表单
class AddPatientDialog : public QDialog
{
  Q_OBJECT
public:
  explicit AddPatientDialog(QWidget *parent = nullptr);

  Patient patient() const;
  QString validate() const;
  void showError(const QString &msg);
  void fillInvalidDemoData();
  void demoFill(const QString &name, const QString &idCard);

private:
  QLineEdit *m_name;
  QComboBox *m_gender;
  QLineEdit *m_age;
  QLineEdit *m_idCard;
  QLineEdit *m_phone;
  QComboBox *m_dept;
  QLineEdit *m_doctor;
  QLineEdit *m_visitDate;
  QLabel *m_error;
};

class PatientPage : public QWidget
{
  Q_OBJECT
public:
  explicit PatientPage(QWidget *parent = nullptr);

  void reload();
  void setCurrentUser(const QString &user, const QString &role);
  void showResultInfo(int rows);
  void setStatusText(const QString &text);
  bool addPatient(const Patient &p, QString *err);

  // 截图演示入口，调用的是和界面按钮完全相同的逻辑
  void demoSearch(const QString &key);
  void demoShowAll();
  void demoSelectRow(int row);
  void demoEditGender(int row);
  bool demoAddPatient();
  bool demoDeleteRow(int row);
  int demoRowCount() const;

signals:
  void logoutRequested();

public slots:
  void onSearch(const QString &key);
  void onAdd();
  void onDelete();
  void onSave();
  void onCancel();

private:
  void buildUi();
  void applyHeaders(QAbstractItemModel *model);

  QToolBar *m_toolBar;
  QLineEdit *m_searchEdit;
  QTableView *m_tableView;
  QLabel *m_resultInfo;
  QAction *m_actAdd;
  QAction *m_actDelete;
  QAction *m_actSave;
  QAction *m_actCancel;
  QAction *m_actLogout;
  QSqlTableModel *m_model;
  QSqlQueryModel *m_queryModel;
  QString m_currentUser;
  QString m_currentRole;
  bool m_queryMode = false;
};
