#include "sprite_window.h"

#include <QApplication>
#include <QDrag>
#include <QImage>
#include <QItemSelectionModel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPixmap>
#include <QPainter>
#include <QPushButton>
#include <QSet>
#include <QStyledItemDelegate>
#include <QSignalBlocker>
#include <QStandardItem>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr int STANDARD_SIZE = 64;
constexpr int SPRITE_SELECTED_ROLE = Qt::UserRole + 2;
constexpr const char* SPRITE_MIME_TYPE = "application/x-rpg-sprite-index";

class SpriteListView final : public QListView
{
public:
    using QListView::QListView;

protected:
    void startDrag(Qt::DropActions supportedActions) override
    {
        Q_UNUSED(supportedActions);

        const QModelIndex index = currentIndex();
        if (!index.isValid() || model() == nullptr) {
            return;
        }

        auto* mimeData = new QMimeData();
        mimeData->setData(SPRITE_MIME_TYPE, QByteArray::number(index.row()));

        QPixmap dragPixmap;
        const QVariant imageData = model()->data(index, Qt::UserRole + 1);
        if (imageData.canConvert<QImage>()) {
            const QImage image = qvariant_cast<QImage>(imageData);
            dragPixmap = QPixmap::fromImage(
                image.scaled(QSize(96, 96), Qt::KeepAspectRatio, Qt::SmoothTransformation)
            );
        } else {
            const QVariant iconData = model()->data(index, Qt::DecorationRole);
            if (iconData.canConvert<QIcon>()) {
                dragPixmap = qvariant_cast<QIcon>(iconData).pixmap(96, 96);
            }
        }

        auto* drag = new QDrag(this);
        drag->setMimeData(mimeData);
        if (!dragPixmap.isNull()) {
            drag->setPixmap(dragPixmap);
            drag->setHotSpot(QPoint(dragPixmap.width() / 2, dragPixmap.height() / 2));
        }

        drag->exec(Qt::CopyAction);
    }
};

class SpriteItemDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool isSelected = index.data(SPRITE_SELECTED_ROLE).toBool();

        if (isSelected) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(77, 163, 255, 50));
            painter->drawRoundedRect(option.rect.adjusted(2, 2, -2, -2), 8, 8);
            painter->restore();
        }

        QStyledItemDelegate::paint(painter, option, index);

        if (isSelected) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(77, 163, 255), 2));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(option.rect.adjusted(2, 2, -2, -2), 8, 8);
            painter->restore();
        }
    }
};
}

sprite_window::sprite_window(QWidget *parent)
    : QDockWidget("Choisissez une image", parent)
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(container);

    listView = new SpriteListView(this);
    model = new QStandardItemModel(this);

    listView->setViewMode(QListView::IconMode);
    listView->setMovement(QListView::Static);
    listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    listView->setDragEnabled(true);
    listView->setDragDropMode(QListView::DragOnly);
    listView->setDefaultDropAction(Qt::CopyAction);

    listView->viewport()->installEventFilter(this);

    listView->setIconSize(QSize(STANDARD_SIZE, STANDARD_SIZE));
    listView->setGridSize(QSize(76, 76));
    listView->setSpacing(6);
    listView->setResizeMode(QListView::Adjust);
    listView->setWrapping(true);
    listView->setUniformItemSizes(true);
    listView->setModel(model);
    listView->setItemDelegate(new SpriteItemDelegate(listView));
    listView->setStyleSheet(
        QStringLiteral(
            "QListView { background-color: #23272e; padding: 6px; border: none; }"
            "QListView::item { border: 2px solid transparent; border-radius: 8px; padding: 4px; margin: 2px; }"
            "QListView::item:hover { background-color: rgba(255, 255, 255, 18); }"
            "QListView::item:selected { background-color: rgba(77, 163, 255, 50); border: 2px solid #4da3ff; }"
        )
    );

    QPushButton *addButton = new QPushButton("Ajouter un Sprite", this);
    addButton->setStyleSheet(
        "QPushButton {"
        "   background-color: #2ecc71;"
        "   color: white;"
        "   border-radius: 5px;"
        "   padding: 8px;"
        "   font-weight: bold;"
        "}"
        "QPushButton:hover {"
        "   background-color: #27ae60;"
        "}"
    );

    layout->addWidget(listView);
    layout->addWidget(addButton);
    setWidget(container);

    connect(listView, &QListView::doubleClicked, this, [this](const QModelIndex &index) {
        if (!index.isValid()) {
            return;
        }

        if (!isSpriteSelected(index.row())) {
            QVector<int> finalSelection = m_selectionBeforePress;
            if (!finalSelection.contains(index.row())) {
                finalSelection.append(index.row());
            }
            setSelectedSprites(finalSelection);
            emit spriteToggled(index.row(), true);
        }

        emit spriteDoubleClicked(index.row());
    });

    connect(addButton, &QPushButton::clicked, this, [this]() {
        emit addSpriteRequested();
    });
}

void sprite_window::add_sprite(const QImage &image)
{
    if (image.isNull()) {
        return;
    }

    QPixmap pix = QPixmap::fromImage(
        image.scaled(QSize(STANDARD_SIZE, STANDARD_SIZE),
                     Qt::KeepAspectRatio,
                     Qt::SmoothTransformation)
    );

    auto *item = new QStandardItem();
    item->setEditable(false);
    item->setData(QIcon(pix), Qt::DecorationRole);
    item->setData(image, Qt::UserRole + 1);
    item->setData(false, SPRITE_SELECTED_ROLE);

    model->appendRow(item);
}

void sprite_window::clear_sprites()
{
    model->clear();
}

void sprite_window::setSpriteSelected(int index, bool selected)
{
    if (!model || index < 0 || index >= model->rowCount()) {
        return;
    }

    QStandardItem* item = model->item(index);
    if (!item) {
        return;
    }

    item->setData(selected, SPRITE_SELECTED_ROLE);
    item->setData(selected ? QColor(77, 163, 255, 50) : QColor(Qt::transparent), Qt::BackgroundRole);

    if (QItemSelectionModel* selectionModel = listView->selectionModel()) {
        const QSignalBlocker blocker(selectionModel);
        const QModelIndex modelIndex = model->index(index, 0);
        selectionModel->select(
            modelIndex,
            (selected ? QItemSelectionModel::Select : QItemSelectionModel::Deselect)
                | QItemSelectionModel::Rows
        );

        if (selected) {
            listView->setCurrentIndex(modelIndex);
        } else if (listView->currentIndex() == modelIndex) {
            listView->setCurrentIndex(QModelIndex());
        }
    }
}

void sprite_window::setSelectedSprites(const QVector<int>& indices)
{
    QSet<int> selectedSet(indices.begin(), indices.end());

    if (QItemSelectionModel* selectionModel = listView->selectionModel()) {
        const QSignalBlocker blocker(selectionModel);
        selectionModel->clearSelection();
    }

    for (int row = 0; row < model->rowCount(); ++row) {
        setSpriteSelected(row, selectedSet.contains(row));
    }
}

bool sprite_window::isSpriteSelected(int index) const
{
    if (!model || index < 0 || index >= model->rowCount()) {
        return false;
    }

    const QStandardItem* item = model->item(index);
    return item && item->data(SPRITE_SELECTED_ROLE).toBool();
}

bool sprite_window::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == listView->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                m_pressedIndex = listView->indexAt(mouseEvent->pos());
                m_selectionBeforePress.clear();
                for (int row = 0; row < model->rowCount(); ++row) {
                    if (isSpriteSelected(row)) {
                        m_selectionBeforePress.append(row);
                    }
                }
            }
        }

        if (event->type() == QEvent::MouseButtonRelease) {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton && m_pressedIndex.isValid()) {
                const QModelIndex releasedIndex = listView->indexAt(mouseEvent->pos());
                if (releasedIndex == m_pressedIndex) {
                    const int row = releasedIndex.row();
                    const QVector<int> selectionBeforePress = m_selectionBeforePress;

                    QTimer::singleShot(0, this, [this, row, selectionBeforePress]() {
                        QVector<int> finalSelection = selectionBeforePress;
                        const bool wasSelected = finalSelection.contains(row);

                        if (wasSelected) {
                            finalSelection.removeAll(row);
                        } else {
                            finalSelection.append(row);
                        }

                        setSelectedSprites(finalSelection);
                        emit spriteToggled(row, !wasSelected);
                    });
                }

                m_pressedIndex = QModelIndex();
            }
        }

        if (event->type() == QEvent::Wheel) {
            QApplication::sendEvent(listView, event);
            return true;
        }
    }

    return QDockWidget::eventFilter(obj, event);
}
