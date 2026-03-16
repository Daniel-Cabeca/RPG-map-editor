#include "sprite_window.h"

#include <QStandardItem>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <qapplication.h>
#include <qcoreevent.h>

namespace {
constexpr int STANDARD_SIZE = 64;
}

sprite_window::sprite_window(QWidget *parent)
    : QDockWidget("Choisissez une image", parent)
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(container);

    listView = new QListView(this);
    model = new QStandardItemModel(this);

    listView->setViewMode(QListView::IconMode);
    listView->setMovement(QListView::Static); // Bloque le mouvement
    listView->setDragEnabled(true);
    listView->setDragDropMode(QListView::DragOnly); // We only drag OUT of this widget
    listView->setDefaultDropAction(Qt::CopyAction);

    listView->viewport()->installEventFilter(this); //to stop wheel scroll

    listView->setIconSize(QSize(STANDARD_SIZE, STANDARD_SIZE));
    listView->setGridSize(QSize(76, 76));
    listView->setSpacing(6);
    listView->setResizeMode(QListView::Adjust);
    listView->setWrapping(true);
    listView->setModel(model);

    QPushButton *addButton = new QPushButton("Ajouter un Sprite", this);

    // Style CSS pour le bouton vert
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

    layout->addWidget(listView); // La liste en haut
    layout->addWidget(addButton); // Le bouton en bas

    setWidget(container);

    connect(listView, &QListView::clicked, this, [this](const QModelIndex &index) {
        emit spriteSelected(index.row());
    });

    connect(addButton, &QPushButton::clicked, this, [this]() {
        QString fileName = QFileDialog::getOpenFileName(this,
                                                        "Ouvrir une image", "", "Images (*.png)");

        if (!fileName.isEmpty()) {
            QImage image(fileName);
            this->add_sprite(image);
        }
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

    // Store the full image data so the canvas can receive the high-res version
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
