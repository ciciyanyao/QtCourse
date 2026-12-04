#include "delegates.h"

#include <QComboBox>
#include <QStyleOptionViewItem>

ComboDelegate::ComboDelegate(const QStringList &options, QObject *parent)
  : QStyledItemDelegate(parent), m_options(options)
{
}

QWidget *ComboDelegate::createEditor(QWidget *parent,
                                    const QStyleOptionViewItem &,
                                    const QModelIndex &) const
{
  auto *box = new QComboBox(parent);
  box->addItems(m_options);
  box->setFrame(false);
  return box;
}

void ComboDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
  auto *box = qobject_cast<QComboBox *>(editor);
  if (!box) {
    return;
  }
  const QString value = index.model()->data(index, Qt::EditRole).toString();
  const int pos = box->findText(value);
  if (pos >= 0) {
    box->setCurrentIndex(pos);
  }
}

void ComboDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                 const QModelIndex &index) const
{
  auto *box = qobject_cast<QComboBox *>(editor);
  if (!box) {
    return;
  }
  model->setData(index, box->currentText(), Qt::EditRole);
}

void ComboDelegate::updateEditorGeometry(QWidget *editor,
                                         const QStyleOptionViewItem &option,
                                         const QModelIndex &) const
{
  editor->setGeometry(option.rect);
}
