#include "patientpage.h"

#include "constants.h"
#include "dbhelper.h"
#include "delegates.h"
#include "userdao.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSizePolicy>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlTableModel>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>

static const QStringList kHeaders = {
    QStringLiteral("编号"), QStringLiteral("姓名"), QStringLiteral("性别"),
    QStringLiteral("年龄"), QStringLiteral("身份证号"), QStringLiteral("联系电话"),
    QStringLiteral("科室"), QStringLiteral("主诊医生"), QStringLiteral("就诊日期")};

AddPatientDialog::AddPatientDialog(QWidget *parent)
  : QDialog(parent), m_name(new QLineEdit(this)),
    m_gender(new QComboBox(this)), m_age(new QLineEdit(this)),
    m_idCard(new QLineEdit(this)), m_phone(new QLineEdit(this)),
    m_dept(new QComboBox(this)), m_doctor(new QLineEdit(this)),
    m_visitDate(new QLineEdit(this)), m_error(new QLabel(this))
{
  setWindowTitle(QStringLiteral("新增患者信息"));
  resize(460, 340);
  m_gender->addItems({QStringLiteral("男"), QStringLiteral("女")});
  m_dept->addItems({QStringLiteral("心内科"), QStringLiteral("呼吸内科"),
                    QStringLiteral("消化内科"), QStringLiteral("神经内科"),
                    QStringLiteral("骨科"), QStringLiteral("皮肤科")});
  m_visitDate->setText(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
  m_idCard->setPlaceholderText(QStringLiteral("18 位身份证号"));
  m_phone->setPlaceholderText(QStringLiteral("选填"));

  m_error->setStyleSheet(QStringLiteral("color:#c00000;"));
  m_error->setWordWrap(true);

  auto *form = new QFormLayout();
  form->addRow(QStringLiteral("姓名 *："), m_name);
  form->addRow(QStringLiteral("性别："), m_gender);
  form->addRow(QStringLiteral("年龄："), m_age);
  form->addRow(QStringLiteral("身份证号 *："), m_idCard);
  form->addRow(QStringLiteral("联系电话："), m_phone);
  form->addRow(QStringLiteral("科室："), m_dept);
  form->addRow(QStringLiteral("主诊医生："), m_doctor);
  form->addRow(QStringLiteral("就诊日期："), m_visitDate);

  auto *ok = new QPushButton(QStringLiteral("保存"), this);
  auto *cancel = new QPushButton(QStringLiteral("取消"), this);
  auto *buttons = new QHBoxLayout();
  buttons->addStretch(1);
  buttons->addWidget(ok);
  buttons->addWidget(cancel);

  auto *lay = new QVBoxLayout(this);
  lay->addWidget(new QLabel(QStringLiteral("带 * 的为必填项"), this));
  lay->addLayout(form);
  lay->addWidget(m_error);
  lay->addLayout(buttons);
  setLayout(lay);

  connect(ok, &QPushButton::clicked, this, &QDialog::accept);
  connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

Patient AddPatientDialog::patient() const
{
  Patient p;
  p.name = m_name->text().trimmed();
  p.gender = m_gender->currentText();
  p.age = m_age->text().trimmed().toInt();
  p.idCard = m_idCard->text().trimmed();
  p.phone = m_phone->text().trimmed();
  p.dept = m_dept->currentText();
  p.doctor = m_doctor->text().trimmed();
  p.visitDate = m_visitDate->text().trimmed();
  return p;
}

QString AddPatientDialog::validate() const
{
  static const QRegularExpression idRe(QStringLiteral("^\\d{17}[0-9Xx]$"));
  if (m_name->text().trimmed().isEmpty()) {
    return QStringLiteral("姓名不能为空");
  }
  if (!m_age->text().trimmed().isEmpty()
      && !QRegularExpression(QStringLiteral("^\\d{1,3}$"))
              .match(m_age->text().trimmed()).hasMatch()) {
    return QStringLiteral("年龄必须是数字");
  }
  if (!idRe.match(m_idCard->text().trimmed()).hasMatch()) {
    return QStringLiteral("身份证号格式不正确");
  }
  return QString();
}

void AddPatientDialog::showError(const QString &msg)
{
  m_error->setText(msg);
}

void AddPatientDialog::fillInvalidDemoData()
{
  m_name->clear();
  m_age->setText(QStringLiteral("abc"));
  m_idCard->setText(QStringLiteral("44030119900101123"));
}

void AddPatientDialog::demoFill(const QString &name, const QString &idCard)
{
  m_name->setText(name);
  m_idCard->setText(idCard);
  m_error->clear();
}

PatientPage::PatientPage(QWidget *parent)
  : QWidget(parent), m_toolBar(new QToolBar(this)),
    m_searchEdit(new QLineEdit(this)), m_tableView(new QTableView(this)),
    m_resultInfo(new QLabel(this)), m_actAdd(nullptr), m_actDelete(nullptr),
    m_actSave(nullptr), m_actCancel(nullptr), m_actLogout(nullptr),
    m_model(new QSqlTableModel(this, DbHelper::database())),
    m_queryModel(new QSqlQueryModel(this))
{
  buildUi();
  reload();
}

void PatientPage::buildUi()
{
  m_toolBar->setMovable(false);
  m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
  m_searchEdit->setPlaceholderText(QStringLiteral("按姓名 / 科室 / 手机号查询"));
  m_searchEdit->setFixedWidth(220);
  m_toolBar->addWidget(m_searchEdit);
  m_toolBar->addSeparator();

  m_actAdd = m_toolBar->addAction(QStringLiteral("新增"));
  m_actDelete = m_toolBar->addAction(QStringLiteral("删除"));
  m_actSave = m_toolBar->addAction(QStringLiteral("保存"));
  m_actCancel = m_toolBar->addAction(QStringLiteral("取消"));
  m_actSave->setEnabled(false);
  m_actCancel->setEnabled(false);
  m_toolBar->addSeparator();
  m_actLogout = m_toolBar->addAction(QStringLiteral("退出登录"));

  QWidget *spacer = new QWidget(this);
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  m_toolBar->addWidget(spacer);
  m_toolBar->addWidget(new QLabel(
      QStringLiteral("学号：%1　姓名：%2")
          .arg(hospital::kStudentNo, hospital::kStudentName), this));

  m_model->setTable(QStringLiteral("t_patient"));
  m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
  m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_tableView->setSelectionMode(QAbstractItemView::SingleSelection);
  m_tableView->setAlternatingRowColors(true);
  m_tableView->verticalHeader()->setVisible(false);
  m_tableView->setItemDelegateForColumn(2, new GenderDelegate(this));
  m_tableView->setItemDelegateForColumn(6, new DeptDelegate(this));
  m_tableView->setStyleSheet(QStringLiteral(
      "QTableView{gridline-color:#d9d9d9;}"
      "QHeaderView::section{background:#eaf1f8;padding:5px;border:0 1px solid #cfd8e3;}"));

  m_resultInfo->setStyleSheet(QStringLiteral("color:#555555; padding:4px;"));

  auto *lay = new QVBoxLayout(this);
  lay->setContentsMargins(0, 0, 0, 0);
  lay->addWidget(m_toolBar);
  lay->addWidget(m_tableView);
  lay->addWidget(m_resultInfo);
  setLayout(lay);

  connect(m_searchEdit, &QLineEdit::returnPressed, this,
          [this]() { onSearch(m_searchEdit->text()); });
  connect(m_actAdd, &QAction::triggered, this, &PatientPage::onAdd);
  connect(m_actDelete, &QAction::triggered, this, &PatientPage::onDelete);
  connect(m_actSave, &QAction::triggered, this, &PatientPage::onSave);
  connect(m_actCancel, &QAction::triggered, this, &PatientPage::onCancel);
  connect(m_actLogout, &QAction::triggered, this, &PatientPage::logoutRequested);
  connect(m_model, &QSqlTableModel::dataChanged, this, [this]() {
    m_actSave->setEnabled(true);
    m_actCancel->setEnabled(true);
  });
}

void PatientPage::applyHeaders(QAbstractItemModel *model)
{
  for (int i = 0; i < kHeaders.size(); ++i) {
    model->setHeaderData(i, Qt::Horizontal, kHeaders.at(i));
  }
}

void PatientPage::reload()
{
  m_queryMode = false;
  m_model->select();
  applyHeaders(m_model);
  m_tableView->setModel(m_model);
  m_tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  m_tableView->horizontalHeader()->setStretchLastSection(true);
  showResultInfo(m_model->rowCount());
  m_actSave->setEnabled(false);
  m_actCancel->setEnabled(false);
}

void PatientPage::showResultInfo(int rows)
{
  if (rows == 0) {
    m_resultInfo->setText(QStringLiteral("未找到匹配记录，共 0 条"));
    m_resultInfo->setStyleSheet(QStringLiteral("color:#c00000; padding:4px;"));
  } else {
    m_resultInfo->setText(QStringLiteral("共 %1 条记录").arg(rows));
    m_resultInfo->setStyleSheet(QStringLiteral("color:#555555; padding:4px;"));
  }
}

void PatientPage::setStatusText(const QString &text)
{
  m_resultInfo->setText(text);
}

void PatientPage::setCurrentUser(const QString &user, const QString &role)
{
  m_currentUser = user;
  m_currentRole = role;
  m_actDelete->setEnabled(role == QStringLiteral("admin"));
}

void PatientPage::onSearch(const QString &key)
{
  const QString kw = key.trimmed();
  if (kw.isEmpty()) {
    reload();
    return;
  }
  QSqlQuery q(DbHelper::database());
  q.prepare(QStringLiteral(
      "SELECT id, name, gender, age, id_card, phone, dept, doctor, visit_date "
      "FROM t_patient WHERE name LIKE :k OR dept LIKE :k OR phone LIKE :k "
      "ORDER BY id"));
  q.bindValue(QStringLiteral(":k"), QStringLiteral("%") + kw + QStringLiteral("%"));
  if (!q.exec()) {
    QMessageBox::warning(this, QStringLiteral("查询失败"), q.lastError().text());
    return;
  }
  m_queryModel->setQuery(std::move(q));
  applyHeaders(m_queryModel);
  m_tableView->setModel(m_queryModel);
  m_queryMode = true;
  showResultInfo(m_queryModel->rowCount());
}

bool PatientPage::addPatient(const Patient &p, QString *err)
{
  static const QRegularExpression idRe(QStringLiteral("^\\d{17}[0-9Xx]$"));
  if (p.name.trimmed().isEmpty()) {
    *err = QStringLiteral("姓名不能为空");
    return false;
  }
  if (!idRe.match(p.idCard.trimmed()).hasMatch()) {
    *err = QStringLiteral("身份证号格式不正确");
    return false;
  }
  if (UserDao::idCardExists(p.idCard.trimmed())) {
    *err = QStringLiteral("该身份证号已存在");
    return false;
  }

  const int row = m_model->rowCount();
  if (!m_model->insertRow(row)) {
    *err = m_model->lastError().text();
    return false;
  }
  m_model->setData(m_model->index(row, 1), p.name);
  m_model->setData(m_model->index(row, 2), p.gender);
  m_model->setData(m_model->index(row, 3), p.age);
  m_model->setData(m_model->index(row, 4), p.idCard);
  m_model->setData(m_model->index(row, 5), p.phone);
  m_model->setData(m_model->index(row, 6), p.dept);
  m_model->setData(m_model->index(row, 7), p.doctor);
  m_model->setData(m_model->index(row, 8), p.visitDate);

  if (!m_model->submitAll()) {
    m_model->revertAll();
    *err = m_model->lastError().text();
    return false;
  }
  reload();
  return true;
}

void PatientPage::onAdd()
{
  AddPatientDialog dlg(this);
  if (dlg.exec() != QDialog::Accepted) {
    return;
  }
  const Patient p = dlg.patient();
  const QString formError = dlg.validate();
  if (!formError.isEmpty()) {
    QMessageBox::warning(this, QStringLiteral("输入有误"), formError);
    return;
  }
  QString err;
  if (!addPatient(p, &err)) {
    QMessageBox::critical(this, QStringLiteral("新增失败"), err);
  }
}

void PatientPage::onDelete()
{
  if (m_queryMode) {
    reload();
  }
  const QModelIndex idx = m_tableView->currentIndex();
  if (!idx.isValid()) {
    QMessageBox::information(this, QStringLiteral("提示"),
                             QStringLiteral("请先选择要删除的记录"));
    return;
  }
  const QString name = idx.sibling(idx.row(), 1).data().toString();
  QMessageBox box(QMessageBox::Question, QStringLiteral("确认删除"),
                  QStringLiteral("确定删除患者「%1」的记录吗？此操作不可撤销。").arg(name),
                  QMessageBox::Yes | QMessageBox::No, this);
  box.setButtonText(QMessageBox::Yes, QStringLiteral("是"));
  box.setButtonText(QMessageBox::No, QStringLiteral("否"));
  box.setDefaultButton(QMessageBox::No);
  if (box.exec() != QMessageBox::Yes) {
    return;
  }
  m_model->removeRow(idx.row());
  if (!m_model->submitAll()) {
    m_model->revertAll();
    QMessageBox::critical(this, QStringLiteral("删除失败"),
                          m_model->lastError().text());
  }
  reload();
}

void PatientPage::onSave()
{
  if (m_queryMode) {
    reload();
    return;
  }
  // 记住当前行的主键，提交后重新查询也能把选中行找回来
  const QModelIndex idx = m_tableView->currentIndex();
  const QVariant keyId = idx.isValid() ? idx.sibling(idx.row(), 0).data()
                                       : QVariant();

  if (!m_model->submitAll()) {
    QMessageBox::critical(this, QStringLiteral("保存失败"),
                          m_model->lastError().text());
    return;
  }
  reload();
  if (keyId.isValid()) {
    for (int row = 0; row < m_model->rowCount(); ++row) {
      if (m_model->index(row, 0).data() == keyId) {
        m_tableView->selectRow(row);
        break;
      }
    }
  }
  // 提交后直接查库核对条数，确认视图与数据库确实一致，而不是只看模型自己
  QSqlQuery verify(DbHelper::database());
  if (verify.exec(QStringLiteral("SELECT COUNT(*) FROM t_patient"))
      && verify.next()) {
    const int dbCount = verify.value(0).toInt();
    const int viewCount = m_model->rowCount();
    m_resultInfo->setText(
        QStringLiteral("保存成功，已重新查询：库内 %1 条 / 表格 %2 条，%3")
            .arg(dbCount)
            .arg(viewCount)
            .arg(dbCount == viewCount ? QStringLiteral("数据一致")
                                      : QStringLiteral("数据不一致，请检查")));
  } else {
    m_resultInfo->setText(QStringLiteral("保存成功，已重新查询数据库，共 %1 条记录")
                              .arg(m_model->rowCount()));
  }
}

void PatientPage::onCancel()
{
  m_model->revertAll();
  reload();
  m_resultInfo->setText(QStringLiteral("已取消未提交的修改"));
}

void PatientPage::demoSearch(const QString &key)
{
  m_searchEdit->setText(key);
  onSearch(key);
}

void PatientPage::demoShowAll()
{
  m_searchEdit->clear();
  reload();
}

void PatientPage::demoSelectRow(int row)
{
  m_tableView->selectRow(row);
}

void PatientPage::demoEditGender(int row)
{
  m_tableView->setCurrentIndex(m_model->index(row, 2));
  m_tableView->edit(m_model->index(row, 2));
}

bool PatientPage::demoAddPatient()
{
  demoShowAll();
  Patient p;
  p.name = QStringLiteral("测试患者");
  p.gender = QStringLiteral("男");
  p.age = 30;
  // 每次用不同尾号，避免重复运行时撞上 id_card 的唯一约束
  p.idCard = QStringLiteral("44030119900101%1")
                 .arg(QDateTime::currentMSecsSinceEpoch() % 10000, 4, 10,
                      QChar('0'));
  p.phone = QStringLiteral("13800138999");
  p.dept = QStringLiteral("骨科");
  p.doctor = QStringLiteral("孙浩");
  p.visitDate = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
  QString err;
  return addPatient(p, &err);
}

int PatientPage::demoRowCount() const
{
  return m_model->rowCount();
}

bool PatientPage::demoDeleteRow(int row)
{
  demoShowAll();
  if (row < 0 || row >= m_model->rowCount()) {
    return false;
  }
  m_model->removeRow(row);
  if (!m_model->submitAll()) {
    m_model->revertAll();
    return false;
  }
  reload();
  return true;
}
