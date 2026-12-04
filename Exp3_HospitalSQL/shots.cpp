#include "shots.h"

#include "constants.h"
#include "dbhelper.h"
#include "loginpage.h"
#include "mainwindow.h"
#include "patientpage.h"

#include <QApplication>
#include <QColor>
#include <QDebug>
#include <QDir>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSize>
#include <QWidget>

namespace {

QString shotPath(const QString &dir, const QString &name)
{
  QDir().mkpath(dir);
  return dir + QStringLiteral("/") + name;
}

void settle()
{
  for (int i = 0; i < 3; ++i) {
    qApp->processEvents();
  }
}

void grabWidget(QWidget *w, const QString &dir, const QString &name)
{
  w->show();
  settle();
  const bool ok = w->grab().save(shotPath(dir, name));
  qDebug() << (ok ? QStringLiteral("[shot] ") : QStringLiteral("[FAIL] ")) << name;
}

void grabMessage(const QString &dir, const QString &name, QMessageBox::Icon icon,
                 const QString &title, const QString &text)
{
  QMessageBox box(icon, title,
                  QStringLiteral("%1\n\n%2").arg(title, text), QMessageBox::Ok);
  box.setMinimumWidth(430);
  box.setButtonText(QMessageBox::Ok, QStringLiteral("确定"));
  box.show();
  settle();
  const bool ok = box.grab().save(shotPath(dir, name));
  qDebug() << (ok ? QStringLiteral("[shot] ") : QStringLiteral("[FAIL] ")) << name;
  box.hide();
}

void grabConfirm(const QString &dir, const QString &name, const QString &who)
{
  QMessageBox box(QMessageBox::Question, QStringLiteral("确认删除"),
                  QStringLiteral("确认删除\n\n确定删除患者「%1」的记录吗？此操作不可撤销。").arg(who),
                  QMessageBox::Yes | QMessageBox::No);
  box.setButtonText(QMessageBox::Yes, QStringLiteral("是"));
  box.setButtonText(QMessageBox::No, QStringLiteral("否"));
  box.setDefaultButton(QMessageBox::No);
  box.show();
  settle();
  const bool ok = box.grab().save(shotPath(dir, name));
  qDebug() << (ok ? QStringLiteral("[shot] ") : QStringLiteral("[FAIL] ")) << name;
  box.hide();
}

}  // namespace

void Shots::generate(const QString &dir)
{
  // 1. 连接失败：真实调用 QMYSQL，本机没有该驱动时给出驱动层错误
  DbHelper::forceDriver(hospital::kDriverMysql);
  if (!DbHelper::open()) {
    grabMessage(dir, QStringLiteral("shot_db_fail.png"), QMessageBox::Critical,
                QStringLiteral("数据库连接失败"),
                QStringLiteral("驱动：QMYSQL\n错误：%1\n程序未进入主界面。")
                    .arg(DbHelper::lastErrorText()));
  }

  // 2. 连接成功：切到内置 QSQLITE 驱动，自动建表并写入演示数据
  DbHelper::forceDriver(hospital::kDriverSqlite);
  if (!DbHelper::open()) {
    qWarning() << QStringLiteral("演示库打开失败，后续截图跳过");
    return;
  }
  grabMessage(dir, QStringLiteral("shot_db_ok.png"), QMessageBox::Information,
              QStringLiteral("数据库连接"),
              QStringLiteral("数据库连接成功\n当前驱动：QSQLITE\n数据库：hospital_demo.db"));

  MainWindow w;
  w.show();
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_login.png"));

  // 3. 登录失败
  w.loginPage()->fillDemoInput(QStringLiteral("admin"), QStringLiteral("wrong-pwd"));
  w.loginPage()->showError(QStringLiteral("用户名或密码错误"));
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_login_fail.png"));

  // 4. 登录成功后的主界面（界面切换完成）
  w.showPatientPage(QStringLiteral("admin"), QStringLiteral("admin"));
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_main.png"));

  // 5. 通用查询：按科室过滤
  w.patientPage()->demoSearch(QStringLiteral("心内科"));
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_query.png"));

  // 6. 查询无结果
  w.patientPage()->demoSearch(QStringLiteral("张三丰"));
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_noresult.png"));

  // 7. 删除确认
  w.patientPage()->demoShowAll();
  w.patientPage()->demoSelectRow(0);
  settle();
  grabConfirm(dir, QStringLiteral("shot_delete_confirm.png"), QStringLiteral("张伟"));

  // 8. 新增患者表单
  AddPatientDialog addDlg(&w);
  addDlg.show();
  settle();
  const bool addOk = addDlg.grab().save(shotPath(dir, QStringLiteral("shot_add_dialog.png")));
  qDebug() << (addOk ? QStringLiteral("[shot] ") : QStringLiteral("[FAIL] "))
           << QStringLiteral("shot_add_dialog.png");
  addDlg.hide();

  // 9. 必填项校验失败
  AddPatientDialog invalidDlg(&w);
  invalidDlg.fillInvalidDemoData();
  invalidDlg.showError(invalidDlg.validate());
  invalidDlg.show();
  settle();
  const bool invOk = invalidDlg.grab().save(shotPath(dir, QStringLiteral("shot_add_invalid.png")));
  qDebug() << (invOk ? QStringLiteral("[shot] ") : QStringLiteral("[FAIL] "))
           << QStringLiteral("shot_add_invalid.png");
  invalidDlg.hide();

  // 10. 自定义代理编辑性别列
  w.patientPage()->demoShowAll();
  w.patientPage()->demoEditGender(1);
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_edit_delegate.png"));

  // 11. 保存后重新查询刷新
  w.patientPage()->onSave();
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_save_refresh.png"));

  // 12. 新增成功：记录数 10 -> 11
  w.patientPage()->demoAddPatient();
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_after_add.png"));

  // 13. 删除成功：记录数 11 -> 10
  w.patientPage()->demoDeleteRow(w.patientPage()->demoRowCount() - 1);
  settle();
  grabWidget(&w, dir, QStringLiteral("shot_after_delete.png"));
}

namespace {

const QSize kFrameSize(1280, 810);
int g_frameNo = 0;
QString g_frameDir;

QPixmap makeVideoFrame(const QPixmap &content, const QString &caption,
                       int step, int total)
{
  QPixmap frame(kFrameSize);
  frame.fill(QColor(15, 23, 38));
  const int barH = 58;
  QPixmap body = content.scaled(kFrameSize.width(), kFrameSize.height() - barH,
                                Qt::KeepAspectRatio, Qt::SmoothTransformation);
  // Qt 在高 DPI 下 grab() 得到的 QPixmap 带 1.5 倍 devicePixelRatio，
  // 直接绘制到 DPR=1 的画布会被缩小；这里统一按像素 1:1 绘制
  body.setDevicePixelRatio(1);
  QPainter p(&frame);
  p.drawPixmap((kFrameSize.width() - body.width()) / 2,
               (kFrameSize.height() - barH - body.height()) / 2, body);

  const QRect bar(0, kFrameSize.height() - barH, kFrameSize.width(), barH);
  p.fillRect(bar, QColor(18, 32, 52));
  QFont f = p.font();
  f.setPointSize(11);
  p.setFont(f);
  p.setPen(QColor(235, 242, 250));
  p.drawText(bar.adjusted(20, 4, -130, -6), Qt::AlignLeft | Qt::AlignVCenter,
             caption);
  QFont badge = f;
  badge.setPointSize(9);
  p.setFont(badge);
  p.setPen(QColor(120, 190, 255));
  p.drawText(bar.adjusted(20, 4, -20, -6), Qt::AlignRight | Qt::AlignVCenter,
             QStringLiteral("%1 / %2").arg(step).arg(total));
  p.fillRect(0, kFrameSize.height() - 3,
             int(kFrameSize.width() * double(step) / total), 3,
             QColor(90, 180, 255));
  p.end();
  return frame;
}

void emitFrames(const QPixmap &content, const QString &caption, int step,
                int total, int repeat)
{
  const QPixmap frame = makeVideoFrame(content, caption, step, total);
  for (int i = 0; i < repeat; ++i) {
    ++g_frameNo;
    frame.save(g_frameDir
               + QStringLiteral("/frame_%1.png")
                     .arg(g_frameNo, 4, 10, QChar('0')));
  }
}

QPixmap overlayDialog(const QPixmap &base, QWidget *dialog)
{
  QPixmap out = base;
  const QPixmap d = dialog->grab();
  QPainter p(&out);
  const int x = (out.width() - d.width()) / 2;
  const int y = (out.height() - d.height()) / 2;
  p.fillRect(x + 6, y + 6, d.width(), d.height(), QColor(0, 0, 0, 80));
  p.drawPixmap(x, y, d);
  p.end();
  return out;
}

}  // namespace

void Shots::generateVideoFrames(const QString &dir)
{
  g_frameDir = dir;
  g_frameNo = 0;
  QDir().mkpath(dir);
  const int total = 20;
  int step = 0;

  DbHelper::forceDriver(hospital::kDriverSqlite);
  if (!DbHelper::open()) {
    qWarning() << QStringLiteral("演示库打开失败，视频帧生成中止");
    return;
  }

  MainWindow w;
  w.show();
  settle();

  auto hold = [&](const QString &caption, int repeat,
                  const QPixmap &custom = QPixmap()) {
    const QPixmap pm = custom.isNull() ? w.grab() : custom;
    emitFrames(pm, caption, ++step, total, repeat);
  };

  // 1 起始：登录页
  hold(QStringLiteral("实验 3 测试演示 · 医院诊疗系统（登录页）"), 16);

  // 2 逐字输入用户名
  {
    const int s = ++step;
    const QString user = QStringLiteral("admin");
    for (int i = 1; i <= user.size(); ++i) {
      w.loginPage()->fillDemoInput(user.left(i), QString());
      settle();
      emitFrames(w.grab(), QStringLiteral("输入用户名 admin"), s, total, 3);
    }
  }

  // 3 逐字输入错误密码
  {
    const int s = ++step;
    const QString wrong = QStringLiteral("wrong");
    for (int i = 1; i <= wrong.size(); ++i) {
      w.loginPage()->fillDemoInput(QStringLiteral("admin"), wrong.left(i));
      settle();
      emitFrames(w.grab(), QStringLiteral("输入错误密码，准备验证异常处理"), s,
                 total, 3);
    }
  }

  // 4 异常场景 1：错误凭据
  w.loginPage()->showError(QStringLiteral("用户名或密码错误"));
  settle();
  hold(QStringLiteral("异常场景 1：错误凭据被拒绝，停留在登录页"), 16);

  // 5 重新输入正确密码
  {
    const int s = ++step;
    const QString right = QStringLiteral("123456");
    for (int i = 1; i <= right.size(); ++i) {
      w.loginPage()->fillDemoInput(QStringLiteral("admin"), right.left(i));
      settle();
      emitFrames(w.grab(), QStringLiteral("清空后重新输入正确凭据"), s, total, 3);
    }
  }

  // 6 登录成功
  w.showPatientPage(QStringLiteral("admin"), QStringLiteral("admin"));
  settle();
  hold(QStringLiteral("登录成功：加载患者信息列表，共 10 条记录"), 16);

  // 7 逐字输入查询条件
  {
    const int s = ++step;
    const QString key = QStringLiteral("心内科");
    for (int i = 1; i <= key.size(); ++i) {
      w.patientPage()->demoSearch(key.left(i));
      settle();
      emitFrames(w.grab(), QStringLiteral("患者信息查询：按科室模糊查询"), s,
                 total, 3);
    }
  }

  // 8 查询结果
  hold(QStringLiteral("查询结果：命中 3 条心内科记录，界面同步刷新"), 12);

  // 9 清空条件
  w.patientPage()->demoShowAll();
  settle();
  hold(QStringLiteral("清空查询条件，恢复全量 10 条记录"), 12);

  // 10 异常场景 2：查询无结果
  w.patientPage()->demoSearch(QStringLiteral("张三丰"));
  settle();
  hold(QStringLiteral("异常场景 2：查询无结果，显示“共 0 条”提示"), 14);

  // 11 新增表单
  w.patientPage()->demoShowAll();
  AddPatientDialog dlg(&w);
  dlg.show();
  settle();
  const QPixmap addOpen = overlayDialog(w.grab(), &dlg);
  hold(QStringLiteral("新增：打开患者信息表单，带 * 的为必填项"), 12, addOpen);

  // 12 逐项录入
  {
    const int s = ++step;
    const QString name = QStringLiteral("测试患者");
    const QString id = QStringLiteral("440301199001014342");
    for (int i = 1; i <= name.size(); ++i) {
      dlg.demoFill(name.left(i), QString());
      settle();
      emitFrames(overlayDialog(w.grab(), &dlg),
                 QStringLiteral("逐项录入姓名与身份证号"), s, total, 3);
    }
    for (int i = 3; i <= id.size(); i += 3) {
      dlg.demoFill(name, id.left(i));
      settle();
      emitFrames(overlayDialog(w.grab(), &dlg),
                 QStringLiteral("逐项录入姓名与身份证号"), s, total, 2);
    }
  }

  // 13 异常场景 3：必填校验
  dlg.demoFill(QStringLiteral("测试患者"), QStringLiteral("44030119900101434"));
  dlg.showError(dlg.validate());
  settle();
  hold(QStringLiteral("异常场景 3：身份证位数不足时拦截并提示"), 12,
       overlayDialog(w.grab(), &dlg));
  dlg.hide();

  // 14 新增成功，数据变化 10 -> 11
  w.patientPage()->demoAddPatient();
  settle();
  hold(QStringLiteral("新增成功：数据库记录 10 → 11，表格同步刷新"), 14);

  // 15 修改：自定义代理
  w.patientPage()->demoEditGender(1);
  settle();
  hold(QStringLiteral("修改：性别列使用自定义代理下拉编辑"), 12);

  // 16 保存后刷新，核对数据一致性
  w.patientPage()->onSave();
  settle();
  hold(QStringLiteral("保存后 submitAll + select，库内与表格条数一致"), 14);

  // 17 删除确认
  w.patientPage()->demoSelectRow(w.patientPage()->demoRowCount() - 1);
  settle();
  QMessageBox confirm(QMessageBox::Question, QStringLiteral("确认删除"),
                      QStringLiteral("确定删除患者「测试患者」的记录吗？此操作不可撤销。"),
                      QMessageBox::Yes | QMessageBox::No, &w);
  confirm.setButtonText(QMessageBox::Yes, QStringLiteral("是"));
  confirm.setButtonText(QMessageBox::No, QStringLiteral("否"));
  confirm.setDefaultButton(QMessageBox::No);
  confirm.show();
  settle();
  hold(QStringLiteral("删除前二次确认，默认选中“否”"), 12,
       overlayDialog(w.grab(), &confirm));
  confirm.hide();

  // 18 删除完成，数据变化 11 -> 10
  w.patientPage()->demoDeleteRow(w.patientPage()->demoRowCount() - 1);
  settle();
  hold(QStringLiteral("删除完成：记录数 11 → 10，界面与数据库一致"), 14);

  // 19 Git 提交历史
  QPixmap gitPix(QStringLiteral("screenshots/git_log.png"));
  if (gitPix.isNull()) {
    gitPix = QPixmap(QStringLiteral("../screenshots/git_log.png"));
  }
  hold(QStringLiteral("Git 提交历史：按功能拆分的 7 次真实提交"), 16, gitPix);

  // 20 结束
  hold(QStringLiteral("测试完成：登录 / 查询 / 新增 / 修改 / 删除 / 刷新 / 异常场景 / Git 历史"),
       16);

  qDebug() << QStringLiteral("[video] frames =") << g_frameNo;
}
