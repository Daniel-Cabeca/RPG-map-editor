#include "sprite_window.h"

#include <QStandardItem>

namespace {
constexpr int STANDARD_SIZE = 64;
}

sprite_window::sprite_window(QWidget *parent)
    : QDockWidget("Choisissez une image", parent)
{
    listView = new QListView(this);
    model = new QStandardItemModel(this);

    listView->setViewMode(QListView::IconMode);
    listView->setIconSize(QSize(STANDARD_SIZE, STANDARD_SIZE));
    listView->setGridSize(QSize(76, 76));
    listView->setSpacing(6);
    listView->setResizeMode(QListView::Adjust);
    listView->setWrapping(true);
    listView->setModel(model);

    setWidget(listView);

    connect(listView, &QListView::clicked, this, [this](const QModelIndex &index) {
        emit spriteSelected(index.row());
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
    model->appendRow(item);
}

void sprite_window::clear_sprites()
{
    model->clear();
}
