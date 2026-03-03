#include "dropareawidget.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QDataStream>
#include <QMessageBox>
#include <QKeyEvent>
#include <QFrame>
#include <QAbstractItemView>

//  ================= 内部工具函数 =================
static QTreeWidgetItem *readItemFromStream(QDataStream &ds)
{
    QString text;
    int childCount;
    ds >> text >> childCount;

    QTreeWidgetItem *item = new QTreeWidgetItem;
    item->setText(0, text);
    item->setText(1,"");

    for (int i = 0; i < childCount; ++i) {
        item->addChild(readItemFromStream(ds));
    }
    return item;
}

//  ================= 自定义接收拖放的 Tree =================
class DropTree : public QTreeWidget
{
public:
    DropTree(QWidget *parent = nullptr) : QTreeWidget(parent) {
        setAcceptDrops(true);
        setDropIndicatorShown(true);   // Qt 原生插入提示线
        setDragDropMode(QAbstractItemView::DropOnly);
    }

protected:
    bool dropMimeData(QTreeWidgetItem *parent, int index, const QMimeData *data,
                      Qt::DropAction action) override
    {
        if (!data->hasFormat("application/x-treewidget-items"))
            return false;

        QByteArray ba = data->data("application/x-treewidget-items");
        QDataStream ds(ba);
        int count = 0;
        ds >> count;

        for (int i = 0; i < count; ++i) {
            auto item = readItemFromStream(ds);
            if (parent) parent->insertChild(index++, item);
            else insertTopLevelItem(index++, item);
        }
        return true;
    }

    QStringList mimeTypes() const override {
        return {"application/x-treewidget-items"};
    }
};

//  ================= 主界面 =================
DropAreaWidget::DropAreaWidget(QWidget *parent) : QWidget(parent)
{
    setStyleSheet(R"(
        DropAreaWidget {
            border: 2px dashed #666;
            background-color: #f8f8f8;
        }
    )");

    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(20,20,20,20);
    mainLayout->setSpacing(15);

    // 左侧树
    QVBoxLayout *dropLayout = new QVBoxLayout;
    QLabel *title = new QLabel("拖放区域（节点名 | 节点值）");
    title->setAlignment(Qt::AlignCenter);
    dropLayout->addWidget(title);

    m_tree = new DropTree;
    m_tree->setColumnCount(2); // ✅ 2列
    m_tree->setHeaderLabels({"节点", "值"}); // ✅列表头
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    dropLayout->addWidget(m_tree);
    mainLayout->addLayout(dropLayout, 7);

    // 右侧编辑
    QVBoxLayout *valueLayout = new QVBoxLayout;
    valueLayout->addWidget(new QLabel("<b>节点值设置</b>"));

    QFrame *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    valueLayout->addWidget(line);

    valueLayout->addWidget(new QLabel("当前节点："));
    m_nodeNameLabel = new QLabel("未选中节点");
    valueLayout->addWidget(m_nodeNameLabel);

    valueLayout->addWidget(new QLabel("设置值："));
    m_valueEdit = new QLineEdit;
    valueLayout->addWidget(m_valueEdit);

    m_saveBtn = new QPushButton("保存值");
    valueLayout->addWidget(m_saveBtn);
    valueLayout->addStretch();
    mainLayout->addLayout(valueLayout, 3);

    // 右键菜单
    m_menu = new QMenu(this);
    QAction *del = new QAction("删除节点", this);
    connect(del, &QAction::triggered, this, &DropAreaWidget::deleteSelectedNode);
    m_menu->addAction(del);

    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, [this](QPoint p) {
        if (auto *item = m_tree->itemAt(p)) {
            m_tree->setCurrentItem(item);
            m_nodeNameLabel->setText(item->text(0));
            m_valueEdit->setText(item->text(1)); // ✅ 加载第2列
            m_menu->exec(m_tree->mapToGlobal(p));
        }
    });

    connect(m_tree, &QTreeWidget::itemClicked, [this](QTreeWidgetItem *item) {
        if (item) {
            m_nodeNameLabel->setText(item->text(0));
            m_valueEdit->setText(item->text(1)); // ✅ 点击显示第2列值
        }
    });

    connect(m_saveBtn, &QPushButton::clicked, this, &DropAreaWidget::saveNodeValue);
}

// ===================== 保存值 =====================
void DropAreaWidget::saveNodeValue()
{
    auto *item = m_tree->currentItem();
    if (!item) {
        QMessageBox::warning(this, "提示", "请先选中节点！");
        return;
    }

    QString oldVal = item->text(1);
    QString newVal = m_valueEdit->text().trimmed();

    if (oldVal == newVal) return;

    saveEditState(item, oldVal, newVal);
    item->setText(1, newVal); // ✅ 保存到第2列
}

void DropAreaWidget::saveEditState(QTreeWidgetItem *item, const QString &oldVal, const QString &newVal)
{
    UndoAction act;
    act.type = EditValue;
    act.parentPath = getItemPath(item);
    act.oldValue = oldVal;
    act.newValue = newVal;
    m_undoStack.push_back(act);
}


// ===================== 删除 =====================
void DropAreaWidget::deleteSelectedNode()
{
    auto item = m_tree->currentItem();
    if (!item) return;

    if (QMessageBox::question(this,"","确认删除？") == QMessageBox::Yes) {
        saveDeleteState(item);
        delete item;
        m_nodeNameLabel->setText("未选中节点");
        m_valueEdit->clear();
    }
}

void DropAreaWidget::saveDeleteState(QTreeWidgetItem *item)
{
    UndoAction act;
    act.type = Delete;
    act.texts << item->text(0);
    act.parentPath = getItemPath(item->parent());
    act.index = item->parent() ? item->parent()->indexOfChild(item)
                               : m_tree->indexOfTopLevelItem(item);
    m_undoStack.push_back(act);
}

// ===================== 撤销 =====================
void DropAreaWidget::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Z && (e->modifiers() & Qt::ControlModifier)) {
        undoLastAction();
        return;
    }
    QWidget::keyPressEvent(e);
}

void DropAreaWidget::undoLastAction()
{
    if (m_undoStack.isEmpty()) return;
    auto act = m_undoStack.last();
    m_undoStack.pop_back();

    if (act.type == Drop) {
        auto parent = getItemByPath(act.parentPath);
        for (int i = 0; i < act.texts.size(); ++i) {
            if (parent) delete parent->takeChild(act.index);
            else delete m_tree->takeTopLevelItem(act.index);
        }
    } else if (act.type == Delete) {
        auto parent = getItemByPath(act.parentPath);
        auto item = new QTreeWidgetItem;
        item->setText(0, act.texts[0]);
        if (parent) parent->insertChild(act.index, item);
        else m_tree->insertTopLevelItem(act.index, item);
    } else if (act.type == EditValue) {
        auto item = getItemByPath(act.parentPath);
        if (item) item->setText(1, act.oldValue); // ✅ 撤销第2列
        m_valueEdit->setText(act.oldValue);
    }
}
// ===================== 路径工具 =====================
QString DropAreaWidget::getItemPath(QTreeWidgetItem *item)
{
    if (!item) return "";
    QString path = item->text(0);
    while (item->parent()) {
        item = item->parent();
        path = item->text(0) + "/" + path;
    }
    return path;
}

QTreeWidgetItem* DropAreaWidget::getItemByPath(const QString &path)
{
    if (path.isEmpty()) return nullptr;
    auto parts = path.split('/');
    QTreeWidgetItem *cur = nullptr;
    for(int i=0; i<m_tree->topLevelItemCount(); i++){
        if (m_tree->topLevelItem(i)->text(0) == parts[0]){
            cur = m_tree->topLevelItem(i);
            break;
        }
    }
    if (!cur) return nullptr;

    for(int i=1; i<parts.size(); i++){
        bool found = false;
        for(int k=0; k<cur->childCount(); k++){
            if (cur->child(k)->text(0) == parts[i]){
                cur = cur->child(k);
                found = true;
                break;
            }
        }
        if (!found) return nullptr;
    }
    return cur;
}

// 废弃空实现
void DropAreaWidget::saveDropState(const QStringList &, QTreeWidgetItem *, int) {}
