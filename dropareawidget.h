#ifndef DROPAREAWIDGET_H
#define DROPAREAWIDGET_H

#include <QWidget>
#include <QTreeWidget>
#include <QMenu>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QVector>

enum UndoType { Drop, Delete, EditValue };
struct UndoAction {
    UndoType type;
    QStringList texts;
    QString parentPath;
    int index = -1;
    QString oldValue;
    QString newValue;
};

class DropAreaWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DropAreaWidget(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void saveNodeValue();
    void deleteSelectedNode();
    void undoLastAction();

private:
    void saveDropState(const QStringList &texts, QTreeWidgetItem *parent, int index);
    void saveDeleteState(QTreeWidgetItem *item);
    void saveEditState(QTreeWidgetItem *item, const QString &oldVal, const QString &newVal);

    QString getItemPath(QTreeWidgetItem *item);
    QTreeWidgetItem *getItemByPath(const QString &path);

private:
    QTreeWidget *m_tree = nullptr;
    QLabel *m_nodeNameLabel = nullptr;
    QLineEdit *m_valueEdit = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QMenu *m_menu = nullptr;
    QVector<UndoAction> m_undoStack;
};

#endif // DROPAREAWIDGET_H
