#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

class LoginPage : public QWidget
{
  Q_OBJECT
public:
  explicit LoginPage(QWidget *parent = nullptr);

  void clearInput();
  void showError(const QString &msg);
  void showHint(const QString &msg);
  void fillDemoInput(const QString &user, const QString &pwd);

signals:
  void loginRequested(const QString &name, const QString &pwd);

private:
  QLineEdit *m_userEdit;
  QLineEdit *m_pwdEdit;
  QLabel *m_hint;
};
