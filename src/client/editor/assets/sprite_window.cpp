#include "sprite_window.h"

int STANDARD_SIZE = 64; //size for icons in a square
sprite_window::sprite_window(QWidget *parent) : QDockWidget("Choississez une image", parent) {
    listView = new QListView(this);
    model = new QStandardItemModel(this);

    listView->setViewMode(QListView::IconMode);
    listView->setIconSize(QSize(64, 64));
    listView->setGridSize(QSize(70, 70));
    listView->setSpacing(5);
    listView->setResizeMode(QListView::Adjust);
    listView->setWrapping(true);
    listView->setModel(model);

    setWidget(listView);

    connect(listView, &QListView::clicked, this, [this](const QModelIndex &index) { //sends back to mainwindow
        emit spriteSelected(index.row());
    });
}

void sprite_window::add_sprite(const QImage &image) {
    const QSize standardSize(STANDARD_SIZE, STANDARD_SIZE);

    //Scale the image
    QImage scaledImg = image.scaled(standardSize,
                                    Qt::KeepAspectRatio,
                                    Qt::FastTransformation);

    // Convert QImage to QPixmap
    QPixmap pix = QPixmap::fromImage(image);

    QStandardItem *item = new QStandardItem();
    item->setData(QIcon(pix), Qt::DecorationRole);

    model->appendRow(item);
}
