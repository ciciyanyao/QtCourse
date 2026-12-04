#pragma once

#include <QMainWindow>

class QStackedWidget;
class LoginPage;
class PatientPage;

class MainWindow : public QMainWindow
{
  Q_OBJECT
public:
  explicit MainWindow(QWidget *parent = nullptr);

  void showLoginPage();
  void showPatientPage(const QString &user, const QString &role);
  LoginPage *loginPage() const;
  PatientPage *patientPage() const;

private slots:
  void onLoginRequested(const QString &name, const QString &pwd);

private:
  QStackedWidget *m_stack;
  LoginPage *m_login;
  PatientPage *m_patient;
};
