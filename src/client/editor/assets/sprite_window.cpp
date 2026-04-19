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

// ============================================================================
// Constantes locales utilisées par la fenêtre de sprites
// ============================================================================

constexpr int STANDARD_SIZE = 64;
constexpr int SPRITE_SELECTED_ROLE = Qt::UserRole + 2;
constexpr const char* SPRITE_MIME_TYPE = "application/x-rpg-sprite-index";

// ============================================================================
// Vue spécialisée pour démarrer un glisser-déposer depuis la liste de sprites
// ============================================================================

class SpriteListView final : public QListView
{
public:
    using QListView::QListView;

protected:
    void startDrag(Qt::DropActions supportedActions) override
    {
        Q_UNUSED(supportedActions);

        // Utilise l'élément courant comme source du glisser-déposer.
        const QModelIndex index = currentIndex();
        if (!index.isValid() || model() == nullptr) {
            return;
        }

        // Encode l'index du sprite dans le mime data afin qu'il puisse être
        // récupéré ailleurs lors du drop.
        auto* mimeData = new QMimeData();
        mimeData->setData(SPRITE_MIME_TYPE, QByteArray::number(index.row()));

        QPixmap dragPixmap;

        // Privilégie l'image originale si elle est disponible dans les données
        // du modèle, afin d'obtenir un aperçu de drag plus propre.
        const QVariant imageData = model()->data(index, Qt::UserRole + 1);
        if (imageData.canConvert<QImage>()) {
            const QImage image = qvariant_cast<QImage>(imageData);
            dragPixmap = QPixmap::fromImage(
                image.scaled(QSize(96, 96), Qt::KeepAspectRatio, Qt::SmoothTransformation)
            );
        } else {
            // Sinon, retombe sur l'icône d'affichage déjà présente dans la liste.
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

        // Les sprites sont glissés comme une copie, pas comme un déplacement.
        drag->exec(Qt::CopyAction);
    }
};

// ============================================================================
// Délégué d'affichage pour mettre visuellement en évidence les sprites sélectionnés
// ============================================================================

class SpriteItemDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool isSelected = index.data(SPRITE_SELECTED_ROLE).toBool();

        if (isSelected) {
            // Dessine un fond bleu léger avant le rendu standard de l'item.
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(77, 163, 255, 50));
            painter->drawRoundedRect(option.rect.adjusted(2, 2, -2, -2), 8, 8);
            painter->restore();
        }

        // Laisse ensuite Qt dessiner le contenu normal de la cellule.
        QStyledItemDelegate::paint(painter, option, index);

        if (isSelected) {
            // Ajoute enfin une bordure bleue pour rendre la sélection plus visible.
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(77, 163, 255), 2));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(option.rect.adjusted(2, 2, -2, -2), 8, 8);
            painter->restore();
        }
    }
};

} // namespace

// ============================================================================
// Construction de la fenêtre des sprites
// ============================================================================

sprite_window::sprite_window(QWidget *parent)
    : QDockWidget("Choisissez une image", parent)
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(container);

    listView = new SpriteListView(this);
    model = new QStandardItemModel(this);

    // Configure la liste pour un affichage sous forme de grille d'icônes.
    listView->setViewMode(QListView::IconMode);
    listView->setMovement(QListView::Static);
    listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    listView->setDragEnabled(true);
    listView->setDragDropMode(QListView::DragOnly);
    listView->setDefaultDropAction(Qt::CopyAction);

    // Intercepte certains événements de la vue afin de gérer finement la
    // sélection multiple et le clic sur un sprite.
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

    // Bouton permettant d'importer un nouveau sprite personnalisé.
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

    // Un double-clic garantit que le sprite ciblé fait partie de la sélection,
    // puis notifie l'application qu'il a été activé.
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

    // Relaye le clic sur le bouton d'ajout vers l'extérieur.
    connect(addButton, &QPushButton::clicked, this, [this]() {
        emit addSpriteRequested();
    });
}

// ============================================================================
// Gestion du contenu de la liste de sprites
// ============================================================================

void sprite_window::add_sprite(const QImage &image)
{
    if (image.isNull()) {
        return;
    }

    // Crée une vignette adaptée à l'affichage dans la liste.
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
    // Supprime tous les sprites actuellement affichés dans la liste.
    model->clear();
}

// ============================================================================
// Gestion de l'état de sélection des sprites
// ============================================================================

void sprite_window::setSpriteSelected(int index, bool selected)
{
    if (!model || index < 0 || index >= model->rowCount()) {
        return;
    }

    QStandardItem* item = model->item(index);
    if (!item) {
        return;
    }

    // Mémorise l'état sélectionné dans le modèle afin que le délégué puisse
    // adapter l'affichage de l'item.
    item->setData(selected, SPRITE_SELECTED_ROLE);
    item->setData(selected ? QColor(77, 163, 255, 50) : QColor(Qt::transparent), Qt::BackgroundRole);

    if (QItemSelectionModel* selectionModel = listView->selectionModel()) {
        // Bloque temporairement les signaux de sélection pour éviter des
        // notifications parasites pendant la synchronisation visuelle.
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
    // Convertit la liste en ensemble pour accélérer les tests d'appartenance.
    QSet<int> selectedSet(indices.begin(), indices.end());

    if (QItemSelectionModel* selectionModel = listView->selectionModel()) {
        const QSignalBlocker blocker(selectionModel);
        selectionModel->clearSelection();
    }

    // Réapplique explicitement l'état de sélection sur chaque sprite.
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

// ============================================================================
// Filtrage d'événements pour gérer clics, relâchement et molette
// ============================================================================

bool sprite_window::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == listView->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouseEvent = dynamic_cast<QMouseEvent*>(event);
            if (mouseEvent && mouseEvent->button() == Qt::LeftButton) {
                // Mémorise le sprite pressé ainsi que l'état de sélection juste
                // avant l'interaction pour pouvoir calculer le nouvel état.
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
            auto* mouseEvent = dynamic_cast<QMouseEvent*>(event);
            if (mouseEvent && mouseEvent->button() == Qt::LeftButton && m_pressedIndex.isValid()) {
                const QModelIndex releasedIndex = listView->indexAt(mouseEvent->pos());
                if (releasedIndex == m_pressedIndex) {
                    const int row = releasedIndex.row();
                    const QVector<int> selectionBeforePress = m_selectionBeforePress;

                    // Décale légèrement le traitement pour laisser Qt terminer
                    // sa gestion interne du clic avant d'imposer notre sélection.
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
            // Redirige explicitement la molette vers la liste pour garantir le
            // défilement même lorsque l'événement est intercepté ici.
            QApplication::sendEvent(listView, event);
            return true;
        }
    }

    return QDockWidget::eventFilter(obj, event);
}
