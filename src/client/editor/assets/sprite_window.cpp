#include "sprite_window.h"

#include <QApplication>
#include <QDrag>
#include <QImage>
#include <QMimeData>
#include <QPixmap>
#include <QPushButton>
#include <QStandardItem>
#include <QVBoxLayout>

namespace {
constexpr int STANDARD_SIZE = 64;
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
    listView->setDragEnabled(true);
    listView->setDragDropMode(QListView::DragOnly);
    listView->setDefaultDropAction(Qt::CopyAction);

    listView->viewport()->installEventFilter(this);

    listView->setIconSize(QSize(STANDARD_SIZE, STANDARD_SIZE));
    listView->setGridSize(QSize(76, 76));
    listView->setSpacing(6);
    listView->setResizeMode(QListView::Adjust);
    listView->setWrapping(true);
    listView->setModel(model);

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

    connect(listView, &QListView::clicked, this, [this](const QModelIndex &index) {
        emit spriteSelected(index.row());
    });

    connect(listView, &QListView::doubleClicked, this, [this](const QModelIndex &index) {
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

    model->appendRow(item);
}

void sprite_window::clear_sprites()
{
    model->clear();
}

bool sprite_window::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::Wheel) {
        QApplication::sendEvent(listView, event);
        return true;
    }
    return QDockWidget::eventFilter(obj, event);
}
