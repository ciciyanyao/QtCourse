#include "mainwindow.h"

#include "loginpage.h"
#include "patientpage.h"
#include "userdao.h"

#include <QStackedWidget>
#include <QStatusBar>

MainWindow::MainWindow(QWidget *parent)
  : QMainWindow(parent), m_stack(new QStackedWidget(this)),
    m_login(new LoginPage(this)), m_patient(new PatientPage(this))
{
  setWindowTitle(QStringLiteral("医院诊疗系统 - 登录"));
  resize(980, 620);
  setMinimumSize(900, 600);
  m_stack->addWidget(m_login);
  m_stack->addWidget(m_patient);
  setCentralWidget(m_stack);
  statusBar()->showMessage(QStringLiteral("未登录"));

  connect(m_login, &LoginPage::loginRequested, this,
          &MainWindow::onLoginRequested);
  connect(m_patient, &PatientPage::logoutRequested, this,
          &MainWindow::showLoginPage);
  showLoginPage();
}

void MainWindow::showLoginPage()
{
  m_stack->setCurrentWidget(m_login);
  m_login->clearInput();
  statusBar()->showMessage(QStringLiteral("未登录"));
  setWindowTitle(QStringLiteral("医院诊疗系统 - 登录"));
}

void MainWindow::showPatientPage(const QString &user, const QString &role)
{
  m_stack->setCurrentWidget(m_patient);
  m_patient->setCurrentUser(user, role);
  m_patient->reload();
  statusBar()->showMessage(QStringLiteral("当前用户：%1　角色：%2").arg(user, role));
  setWindowTitle(QStringLiteral("医院诊疗系统 - 患者信息管理"));
}

LoginPage *MainWindow::loginPage() const
{
  return m_login;
}

PatientPage *MainWindow::patientPage() const
{
  return m_patient;
}

void MainWindow::onLoginRequested(const QString &name, const QString &pwd)
{
  if (name.isEmpty() || pwd.isEmpty()) {
    m_login->showError(QStringLiteral("用户名或密码不能为空"));
    return;
  }
  QString role;
  if (!UserDao::checkLogin(name, pwd, &role)) {
    m_login->showError(QStringLiteral("用户名或密码错误"));
    return;
  }
  showPatientPage(name, role);
}
