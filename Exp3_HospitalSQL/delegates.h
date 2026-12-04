#pragma once

#include <QStyledItemDelegate>
#include <QStringList>

// 下拉式编辑代理：性别、科室这类取值固定的列不用手打中文
class ComboDelegate : public QStyledItemDelegate
{
  Q_OBJECT
public:
  ComboDelegate(const QStringList &options, QObject *parent = nullptr);

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;
  void setEditorData(QWidget *editor, const QModelIndex &index) const override;
  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;
  void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                            const QModelIndex &index) const override;

protected:
  QStringList m_options;
};

class GenderDelegate : public ComboDelegate
{
  Q_OBJECT
public:
  explicit GenderDelegate(QObject *parent = nullptr)
    : ComboDelegate({QStringLiteral("男"), QStringLiteral("女")}, parent) {}
};

class DeptDelegate : public ComboDelegate
{
  Q_OBJECT
public:
  explicit DeptDelegate(QObject *parent = nullptr)
    : ComboDelegate({QStringLiteral("心内科"), QStringLiteral("呼吸内科"),
                     QStringLiteral("消化内科"), QStringLiteral("神经内科"),
                     QStringLiteral("骨科"), QStringLiteral("皮肤科")}, parent) {}
};
