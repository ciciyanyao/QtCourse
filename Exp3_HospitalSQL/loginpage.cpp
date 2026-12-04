#include "loginpage.h"

#include "constants.h"

#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LoginPage::LoginPage(QWidget *parent)
  : QWidget(parent), m_userEdit(new QLineEdit(this)),
    m_pwdEdit(new QLineEdit(this)), m_hint(new QLabel(this))
{
  setObjectName(QStringLiteral("loginPage"));
  m_userEdit->setPlaceholderText(QStringLiteral("请输入用户名"));
  m_userEdit->setFixedWidth(200);
  m_pwdEdit->setPlaceholderText(QStringLiteral("请输入密码"));
  m_pwdEdit->setEchoMode(QLineEdit::Password);
  m_pwdEdit->setFixedWidth(200);

  auto *title = new QLabel(QStringLiteral("医院诊疗系统 · 用户登录"), this);
  title->setAlignment(Qt::AlignCenter);
  title->setStyleSheet(QStringLiteral(
      "font-size:18px; font-weight:bold; color:#1f4e79; padding:0 0 6px 0;"));

  // 表单收进一张居中的固定宽度卡片里，输入框不再跟着窗口拉伸
  auto *card = new QWidget(this);
  card->setObjectName(QStringLiteral("loginCard"));
  card->setFixedWidth(360);
  card->setStyleSheet(QStringLiteral(
      "QWidget#loginCard{background:#ffffff;border:1px solid #dce4ed;border-radius:8px;}"));

  auto *form = new QFormLayout();
  form->setLabelAlignment(Qt::AlignRight);
  form->setFormAlignment(Qt::AlignHCenter);
  form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  form->setHorizontalSpacing(10);
  form->setVerticalSpacing(12);
  form->addRow(QStringLiteral("用户名："), m_userEdit);
  form->addRow(QStringLiteral("密　码："), m_pwdEdit);

  auto *loginBtn = new QPushButton(QStringLiteral("登　录"), this);
  loginBtn->setDefault(true);
  loginBtn->setFixedSize(200, 34);
  loginBtn->setStyleSheet(QStringLiteral(
      "QPushButton{background:#1f4e79;color:white;border-radius:4px;}"
      "QPushButton:hover{background:#2d6aa3;}"));

  m_hint->setAlignment(Qt::AlignCenter);
  m_hint->setStyleSheet(QStringLiteral("color:#666666;"));
  showHint(QStringLiteral("请输入账号与密码后登录"));

  auto *cardLay = new QVBoxLayout(card);
  cardLay->setContentsMargins(24, 22, 24, 20);
  cardLay->setSpacing(14);
  cardLay->addWidget(title);
  cardLay->addLayout(form);
  cardLay->addWidget(loginBtn, 0, Qt::AlignHCenter);
  cardLay->addWidget(m_hint, 0, Qt::AlignHCenter);

  auto *author = new QLabel(
      QStringLiteral("学号：%1　姓名：%2")
          .arg(hospital::kStudentNo, hospital::kStudentName), this);
  author->setAlignment(Qt::AlignCenter);
  author->setStyleSheet(QStringLiteral("color:#888888; font-size:11px;"));

  auto *lay = new QVBoxLayout(this);
  lay->addStretch(1);
  lay->addWidget(card, 0, Qt::AlignHCenter);
  lay->addStretch(1);
  lay->addWidget(author, 0, Qt::AlignHCenter);
  setLayout(lay);

  connect(loginBtn, &QPushButton::clicked, this, [this]() {
    emit loginRequested(m_userEdit->text().trimmed(), m_pwdEdit->text());
  });
  connect(m_pwdEdit, &QLineEdit::returnPressed, loginBtn, &QPushButton::click);
}

void LoginPage::clearInput()
{
  m_userEdit->clear();
  m_pwdEdit->clear();
  showHint(QStringLiteral("请输入账号与密码后登录"));
}

void LoginPage::fillDemoInput(const QString &user, const QString &pwd)
{
  m_userEdit->setText(user);
  m_pwdEdit->setText(pwd);
}

void LoginPage::showError(const QString &msg)
{
  m_hint->setStyleSheet(QStringLiteral("color:#c00000;"));
  m_hint->setText(msg);
}

void LoginPage::showHint(const QString &msg)
{
  m_hint->setStyleSheet(QStringLiteral("color:#666666;"));
  m_hint->setText(msg);
}
