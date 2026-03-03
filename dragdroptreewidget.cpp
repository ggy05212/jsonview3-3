#include "dragdroptreewidget.h"
#include <QMimeData>
#include <QDrag>
#include <QDataStream>
#include <QAbstractItemView>
#include <QDragMoveEvent>
#include <QDropEvent>

dragdroptreewidget::dragdroptreewidget(QWidget* parent)
    : QTreeWidget(parent)
{
    setDragEnabled(true);
    setDropIndicatorShown(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection); // 多选
    setDragDropMode(QAbstractItemView::DragOnly);
    initTestData();
}

void dragdroptreewidget::initTestData()
{
    setColumnCount(1);
    setHeaderLabel("可多选拖放的节点（保留层级）");

    QTreeWidgetItem *item1 = new QTreeWidgetItem(this, {"id"});
    QTreeWidgetItem *item2 = new QTreeWidgetItem(this, {"name"});
    QTreeWidgetItem *item3 = new QTreeWidgetItem(this, {"data"});

    expandAll();
}

// 递归复制节点结构
static void copyItemToStream(QDataStream &ds, QTreeWidgetItem *item)
{
    if (!item) return;
    ds << item->text(0);
    ds << item->childCount();
    for (int i = 0; i < item->childCount(); ++i) {
        copyItemToStream(ds, item->child(i));
    }
}

void dragdroptreewidget::startDrag(Qt::DropActions supportedActions)
{
    QList<QTreeWidgetItem*> items = selectedItems();
    if (items.isEmpty()) return;

    QMimeData *mimeData = new QMimeData;
    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);

    // 多选节点数量
    stream << items.size();

    // 每个节点完整复制（包含子节点）
    for (auto *item : items) {
        copyItemToStream(stream, item);
    }

    mimeData->setData("application/x-treewidget-items", data);

    QDrag *drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->exec(Qt::CopyAction);
}

void dragdroptreewidget::dragMoveEvent(QDragMoveEvent *e)
{
    e->accept();
}

void dragdroptreewidget::dropEvent(QDropEvent *e)
{
    e->ignore();
}
