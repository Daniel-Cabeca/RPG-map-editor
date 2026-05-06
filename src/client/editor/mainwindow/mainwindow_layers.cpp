#include "editor/mainwindow.h"

#include "editor/layers/layer.h"
#include "editor/tools/outilremplissage.h"
#include "editor/tools/popup_remplissage.h"

#include "ui_mainwindow.h"

#include <QAction>
#include <QCheckBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMenu>
#include <QPushButton>
#include <QSizePolicy>
#include <QToolButton>
#include <QVBoxLayout>

void MainWindow::updateLayerDisplay()
// La liste est reconstruite entièrement pour refléter l'état courant
// des couches (ordre, visibilité, couche active et verrouillage).
{
    ui->layerList->blockSignals(true);
    ui->layerList->clear();

    Layer* activeLayer      = layer_manager.getActiveLayer();
    const auto& layers      = layer_manager.getLayers();
    const int   totalLayers = layers.size();

    static const QString rowStyleNormal = QStringLiteral(
        "QWidget#layerRow { background-color:#3a3d42; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#4a7fa5; }"
    );
    static const QString rowStyleActive = QStringLiteral(
        "QWidget#layerRow { background-color:#2e6b44; border-bottom:1px solid #1e2022; }"
    );
    static const QString rowStyleLocked = QStringLiteral(
        "QWidget#layerRow { background-color:#5a3a3a; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#6a4a4a; }"
    );
    static const QString rowStyleLockedByMe = QStringLiteral(
        "QWidget#layerRow { background-color:#3a4a2e; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#4a5a3a; }"
    );
    static const QString checkStyle = QStringLiteral(
        "QCheckBox { spacing:0px; background:transparent; }"
        "QCheckBox::indicator { width:13px; height:13px; border-radius:3px;"
        "  border:1px solid #666; background:#2b2d31; }"
        "QCheckBox::indicator:checked { background:#4aa3e8; border:1px solid #4aa3e8; }"
        "QCheckBox::indicator:hover   { border:1px solid #88bbdd; }"
    );
    static const QString arrowContainerStyle = QStringLiteral(
        "QWidget#arrowContainer { background-color:#1a1c1e;"
        "  border:1px solid #111315; border-radius:3px; }"
    );
    static const QString btnUpStyle = QStringLiteral(
        "QPushButton { background-color:#3d6a96; color:#dce8f5; border:none;"
        "  border-bottom:1px solid #111315; border-radius:0px;"
        "  font-size:9px; font-weight:bold; padding:0px; }"
        "QPushButton:hover   { background-color:#5288b8; }"
        "QPushButton:pressed { background-color:#2a4f72; }"
        "QPushButton:disabled{ background-color:#252830; color:#485060; }"
    );
    static const QString btnDownStyle = QStringLiteral(
        "QPushButton { background-color:#3d6a96; color:#dce8f5; border:none;"
        "  border-radius:0px; font-size:9px; font-weight:bold; padding:0px; }"
        "QPushButton:hover   { background-color:#5288b8; }"
        "QPushButton:pressed { background-color:#2a4f72; }"
        "QPushButton:disabled{ background-color:#252830; color:#485060; }"
    );
    static const QString nameLabelStyle = QStringLiteral(
        "QLabel { color:#cdd1d8; font-size:12px; background:transparent; border:none; }"
    );
    static const QString nameLabelActiveStyle = QStringLiteral(
        "QLabel { color:#ffffff; font-size:12px; font-weight:bold;"
        "  background:transparent; border:none; }"
    );
    static const QString nameLabelLockedStyle = QStringLiteral(
        "QLabel { color:#ffaaaa; font-size:12px; background:transparent; border:none; }"
    );
    // Style du bouton verrou quand déverrouillé (discret)
    static const QString btnLockUnlockedStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#888; font-size:13px; padding:0px; }"
        "QPushButton:hover { color:#cccccc; }"
    );
    // Style du bouton verrou quand verrouillé par moi
    static const QString btnLockLockedByMeStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#88cc44; font-size:13px; padding:0px; }"
        "QPushButton:hover { color:#aaee66; }"
    );
    // Style du bouton verrou quand verrouillé par quelqu'un d'autre (non cliquable)
    static const QString btnLockLockedByOtherStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#ff6666; font-size:13px; padding:0px; }"
    );

    for (int i = totalLayers - 1; i >= 0; --i) {
        Layer* layer = layers[i];
        if (!layer) continue;

        const bool isActive      = (layer == activeLayer);
        const bool isLocked      = layer->isLocked();
        const bool isLockedByMe  = isLocked && (layer->lockedByUserId() == m_myUserId);
        const bool isLockedByOther = isLocked && !isLockedByMe;
        const int  layerId       = layer->getId();

        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, layerId);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(layer->isVisible() ? Qt::Checked : Qt::Unchecked);
        ui->layerList->addItem(item);

        QWidget* row = new QWidget();
        row->setObjectName("layerRow");
        row->setAttribute(Qt::WA_StyledBackground, true);

        // Couleur de fond selon l'état
        if (isLockedByOther)
            row->setStyleSheet(rowStyleLocked);
        else if (isLockedByMe)
            row->setStyleSheet(rowStyleLockedByMe);
        else if (isActive)
            row->setStyleSheet(rowStyleActive);
        else
            row->setStyleSheet(rowStyleNormal);

        QHBoxLayout* hbox = new QHBoxLayout(row);
        hbox->setContentsMargins(6, 3, 4, 3);
        hbox->setSpacing(6);

        // ========== CHECKBOX VISIBILITÉ ==========
        QCheckBox* chkVisible = new QCheckBox(row);
        chkVisible->setChecked(layer->isVisible());
        chkVisible->setStyleSheet(checkStyle);
        chkVisible->setCursor(Qt::ArrowCursor);
        chkVisible->setToolTip("Visibilité");
        chkVisible->setFixedSize(15, 15);

        // ========== LABEL NOM (CLICKABLE) =========
        ClickableLayerLabel* nameLabel = new ClickableLayerLabel(layer->getName(), row);
        
        const bool canEdit = canEditCurrentProject();

        // modifier seulement le design du curseur quand on passe sur le label
        nameLabel->setEnabled(canEdit);
        nameLabel->setCursor(canEdit ? Qt::IBeamCursor : Qt::ArrowCursor);

        if (isLockedByOther) {
            nameLabel->setStyleSheet(nameLabelLockedStyle);
            nameLabel->setToolTip(QStringLiteral("Verrouillée par %1").arg(layer->lockedByUsername()));
        } else if (isActive) {
            nameLabel->setStyleSheet(nameLabelActiveStyle);
        } else {
            nameLabel->setStyleSheet(nameLabelStyle);
        }
        nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        nameLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

        // ========== BOUTON VERROU ==========
        QPushButton* btnLock = new QPushButton(row);
        btnLock->setFixedSize(20, 20);
        btnLock->setCursor(Qt::ArrowCursor);

        if (!isLocked) {
            btnLock->setText(QStringLiteral("🔓"));
            btnLock->setStyleSheet(btnLockUnlockedStyle);
            btnLock->setToolTip(QStringLiteral("Verrouiller cette couche"));
            btnLock->setEnabled(true);
        } else if (isLockedByMe) {
            btnLock->setText(QStringLiteral("🔒"));
            btnLock->setStyleSheet(btnLockLockedByMeStyle);
            btnLock->setToolTip(QStringLiteral("Déverrouiller (verrouillée par vous)"));
            btnLock->setEnabled(true);
        } else {
            btnLock->setText(QStringLiteral("🔒"));
            btnLock->setStyleSheet(btnLockLockedByOtherStyle);
            btnLock->setToolTip(QStringLiteral("Verrouillée par %1").arg(layer->lockedByUsername()));
            btnLock->setEnabled(false);
        }

        // ========== FLÈCHES DE PRIORITÉ ==========
        QWidget* arrowContainer = new QWidget(row);
        arrowContainer->setObjectName("arrowContainer");
        arrowContainer->setAttribute(Qt::WA_StyledBackground, true);
        arrowContainer->setStyleSheet(arrowContainerStyle);
        arrowContainer->setFixedSize(28, 30);

        QVBoxLayout* vbox = new QVBoxLayout(arrowContainer);
        vbox->setContentsMargins(1, 1, 1, 1);
        vbox->setSpacing(0);

        QPushButton* btnUp   = new QPushButton("▲", arrowContainer);
        QPushButton* btnDown = new QPushButton("▼", arrowContainer);
        btnUp->setFixedSize(26, 14);
        btnDown->setFixedSize(26, 14);
        btnUp->setStyleSheet(btnUpStyle);
        btnDown->setStyleSheet(btnDownStyle);
        btnUp->setCursor(Qt::ArrowCursor);
        btnDown->setCursor(Qt::ArrowCursor);
        btnUp->setEnabled(canEditCurrentProject() && i < totalLayers - 1);      //verifie roles !
        btnDown->setEnabled(canEditCurrentProject() && i > 0);
        vbox->addWidget(btnUp);
        vbox->addWidget(btnDown);

        // ========== AJOUT AU LAYOUT ==========
        hbox->addWidget(chkVisible);
        hbox->addWidget(nameLabel);
        hbox->addWidget(btnLock);
        hbox->addWidget(arrowContainer);

        item->setSizeHint(QSize(0, 34));
        ui->layerList->setItemWidget(item, row);

        if (isActive) ui->layerList->setCurrentItem(item);

        // ========== CONNEXIONS ==========

        // Checkbox visibilité
        connect(chkVisible, &QCheckBox::toggled, this, [this, layerId](bool checked) {
            Layer* l = layer_manager.getLayer(layerId);
            if (l && l->isVisible() != checked) {
                const bool oldVisible = l->isVisible();
                layer_manager.toggleLayerVisibility(layerId);
                sendLayerVisibility(layerId, checked, oldVisible ? 1 : 0);
                updateLayerDisplay();
                update();
            }
        });

        connect(nameLabel, &ClickableLayerLabel::doubleClicked, this, [this, layerId]() {

            if (!canEditCurrentProject()) return;

            Layer* l = layer_manager.getLayer(layerId);
            if (!l) return;

            QString currentName = l->getName();
            bool ok = false;
            QString newName = QInputDialog::getText(
                this,
                QStringLiteral("Renommer le calque"),
                QStringLiteral("Nouveau nom :"),
                QLineEdit::Normal,
                currentName,
                &ok
            );

            if (ok && !newName.trimmed().isEmpty() && newName.trimmed() != currentName) {
                newName = newName.trimmed();
                l->setName(newName);
                sendMsgLayerRename(layerId, newName);
                updateLayerDisplay();
                update();
            }
        });

        // Bouton verrou
        connect(btnLock, &QPushButton::clicked, this, [this, layerId]() {
            Layer* l = layer_manager.getLayer(layerId);
            if (!l) return;

            if (!l->isLocked()) {
                sendMsgLayerLock(layerId);
            } else if (l->lockedByUserId() == m_myUserId) {
                sendMsgLayerUnlock(layerId);
            }
        });

        // Flèches priorité
        connect(btnUp, &QPushButton::clicked, this, [this, layerId]() {
            const int oldIndex = layer_manager.getIdxLayer(layerId);
            layer_manager.priorityLayerUp(layerId);
            sendMsgLayerPriority(layerId, layer_manager.getIdxLayer(layerId), oldIndex);
            updateLayerDisplay();
            update();
        });

        connect(btnDown, &QPushButton::clicked, this, [this, layerId]() {
            const int oldIndex = layer_manager.getIdxLayer(layerId);
            layer_manager.priorityLayerDown(layerId);
            sendMsgLayerPriority(layerId, layer_manager.getIdxLayer(layerId), oldIndex);
            updateLayerDisplay();
            update();
        });
    }

    ui->layerList->blockSignals(false);
}

// ================================================================
// LAYERS — CREATION
// ================================================================

// ============================================================================
// Bouton Ajouter Layer avec menu de sélection
// ============================================================================

void MainWindow::setupAddLayerButton()
{
    if (!ui->btn_addLayer) {
        return;
    }

    m_btnAddLayer = ui->btn_addLayer;

    m_layerTypeMenu = new QMenu(this);

    QAction* pixelAction = m_layerTypeMenu->addAction(QStringLiteral("📊 Pixel Layer"));
    QAction* objectAction = m_layerTypeMenu->addAction(QStringLiteral("🎭 Object Layer"));

    connect(pixelAction, &QAction::triggered, this, [this]() {
        onAddPixelLayer();
    });

    connect(objectAction, &QAction::triggered, this, [this]() {
        onAddObjectLayer();
    });

    m_btnAddLayer->setMenu(m_layerTypeMenu);
    m_btnAddLayer->setPopupMode(QToolButton::InstantPopup);
}

void MainWindow::onAddPixelLayer()
{

    if (!canEditCurrentProject()) return;
    
    Layer* newLayer = layer_manager.createPixelLayer("", getMapWidth(), getMapHeight());
    int layerId = newLayer->getId();
    LayerType layerType = newLayer->getType();

    sendMsgLayerCreationSuppr("create", layerId, newLayer->getName(), layerType);

    updateLayerDisplay();
    updateFillButtonState();
    update();
}

void MainWindow::onAddObjectLayer()
{

    if (!canEditCurrentProject()) return;
    
    Layer* newLayer = layer_manager.createObjectLayer(&sprites, "", getMapWidth(), getMapHeight());
    int layerId = newLayer->getId();
    LayerType layerType = newLayer->getType();

    sendMsgLayerCreationSuppr("create", layerId, newLayer->getName(), layerType);

    updateLayerDisplay();
    update();
}

void MainWindow::onRemoveLayer()
{

    if (!canEditCurrentProject()) return;
    
    int row = ui->layerList->currentRow();
    if (row >= 0) {
        QListWidgetItem* item = ui->layerList->item(row);
        int layerId = item->data(Qt::UserRole).toInt();

        const QJsonObject deletedLayerSnapshot = serializeLayerSnapshot(layer_manager.getLayer(layerId));
        if (layerId == m_objectSelectionTool.selectedLayerId()) {
            m_objectSelectionTool.clear();
        }

        if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) { //nettoyer l'outil remplissage
            fillTool->annulerRemplissage();
            
            // On ferme et détruit la popup visuelle si elle est ouverte
            if (auto* popup = this->findChild<PopupRemplissage*>()) {
                popup->close();
                popup->deleteLater();
            }
        }

        layer_manager.removeLayer(layerId);
        sendMsgLayerCreationSuppr("delete", layerId, "", LayerType::unknown, deletedLayerSnapshot);

        updateLayerDisplay();
        update();
    }
}

void MainWindow::onLayerClicked(QListWidgetItem* item)
{

    if (!canEditCurrentProject()) return;
    
    if (!item) {
        qDebug() << "ERROR: item is null in onLayerClicked";
        return;
    }   

    if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) {
        fillTool->annulerRemplissage();
    }

    int layerId = item->data(Qt::UserRole).toInt();
    layer_manager.setActiveLayer(layerId);
    updateFillButtonState();
    updateLayerDisplay();
    update();
}

void MainWindow::onLayerVisibilityChanged(QListWidgetItem* item)
{

    if (!canEditCurrentProject()) return;
    
    if (!item) return;
    int layerId = item->data(Qt::UserRole).toInt();
    Layer* layer = layer_manager.getLayer(layerId);
    const bool oldVisible = layer ? layer->isVisible() : true;
    layer_manager.toggleLayerVisibility(layerId);
    sendLayerVisibility(layerId, layer_manager.getLayer(layerId) ? layer_manager.getLayer(layerId)->isVisible() : true, oldVisible ? 1 : 0);
    updateLayerDisplay();
    update();
}
// ================================================================
// LAYERS - Offset de rendu (drag souris)
// ================================================================

void MainWindow::choix_layer_offset()
{

    if (!canEditCurrentProject()) return;
    
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    updateShapesButtonLabel();
    sprites.clear_selection();
    if (m_spriteSelector) {
        m_spriteSelector->setSelectedSprites({});
    }
    m_isDraggingLayer = false;
    setInteractionMode(InteractionMode::LayerOffset);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::onLayerOffsetReset()
{

    if (!canEditCurrentProject()) return;
    
    Layer* active = layer_manager.getActiveLayer();
    if (!active) return;
    const QPoint oldOffset = active->getOffset();
    beginUndoTransaction();
    layer_manager.resetLayerOffset(active->getId());
    sendMsgLayerOffset(active->getId(), 0, 0, oldOffset.x(), oldOffset.y());
    endUndoTransaction();
    update();
}

// ===== RESEAU — ENVOI =====
// ============================================================================
// Synchronisation réseau des traits pixel
// ============================================================================

void MainWindow::sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName, LayerType layerType, const QJsonObject& deletedLayerSnapshot)
{
    if (!ensureServerConnection()) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    if (action == "create") {
        QJsonObject layerPayload;
        layerPayload["layerId"]   = QString::number(layerId);
        layerPayload["name"]      = layerName;
        layerPayload["layerType"] = layerTypeToString(layerType);

        QJsonArray undoCommands;
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.delete"), undoPayload));
        attachUndoMetadata(layerPayload, undoCommands);

        QJsonObject fullMessage;
        fullMessage["type"]    = "req.layer.create";
        fullMessage["payload"] = layerPayload;

        QJsonDocument doc(fullMessage);
        m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

        qDebug() << "Layer create message sent: layerId=" << layerId
                 << "layerType=" << layerTypeToString(layerType);

    } else if (action == "delete") {
        QJsonObject layerPayload;
        layerPayload["layerId"] = QString::number(layerId);
        attachUndoMetadata(layerPayload, buildRestoreCommandsForLayerSnapshot(deletedLayerSnapshot));

        QJsonObject fullMessage;
        fullMessage["type"]    = "req.layer.delete";
        fullMessage["payload"] = layerPayload;

        QJsonDocument doc(fullMessage);
        m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

        qDebug() << "Layer delete message sent: layerId=" << layerId;
    }
}
//====================================================
// ENVOI AU SERVEUR : Changement de priorité d'un layer
//====================================================

void MainWindow::sendMsgLayerPriority(int layerId, int newIndex, int oldIndex)
{
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    
    QJsonObject layerPayload;
    layerPayload["layerId"]  = QString::number(layerId);
    layerPayload["newIndex"] = newIndex;

    QJsonArray undoCommands;
    if (oldIndex >= 0) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["newIndex"] = oldIndex;
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.priority"), undoPayload));
    }
    attachUndoMetadata(layerPayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.priority";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer move message sent: layerId=" << layerId << "newIndex=" << newIndex;
}

//====================================================
// ENVOI AU SERVEUR : décalage d'un layer
//====================================================

void MainWindow::sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX, int oldOffsetY)
{
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    

    QJsonObject layerPayload;
    layerPayload["layerId"] = QString::number(layerId);
    layerPayload["dx"]      = offsetX;
    layerPayload["dy"]      = offsetY;

    QJsonArray undoCommands;
    if (oldOffsetX != std::numeric_limits<int>::min() && oldOffsetY != std::numeric_limits<int>::min()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["dx"] = oldOffsetX;
        undoPayload["dy"] = oldOffsetY;
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.offset"), undoPayload));
    }
    attachUndoMetadata(layerPayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.offset";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer offset message sent: layerId=" << layerId
             << "dx=" << offsetX << "dy=" << offsetY;
}

//====================================================
// ENVOI AU SERVEUR : verrouillage d'un layer
//====================================================

void MainWindow::sendMsgLayerLock(int layerId)
{
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    Layer* layer = layer_manager.getLayer(layerId);
    if (layer) {
        payload["layerName"] = layer->getName();
    }

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.lock";
    fullMessage["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

void MainWindow::sendMsgLayerUnlock(int layerId)
{
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.unlock";
    fullMessage["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

//====================================================
// ENVOI AU SERVEUR : renommage d'un layer
//====================================================

void MainWindow::sendMsgLayerRename(int layerId, const QString& newName)
{
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    

    QJsonObject layerPayload;
    layerPayload["layerId"] = QString::number(layerId);
    layerPayload["name"]    = newName;

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.rename";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer rename message sent: layerId=" << layerId << "name=" << newName;
}

// ============================================================================
// Verrouillage des couches et contrôle d'édition
// ============================================================================

bool MainWindow::isLayerEditableByMe(Layer* layer) const
{
    if (!layer || !layer->isLocked()) return true;
    // m_myUserId doit être stocké à la connexion (voir plus bas)
    return layer->lockedByUserId() == m_myUserId;
}

void MainWindow::showLayerLockedWarning(const QString& lockedByUsername)
{
    if (ui->statusbar) {
        ui->statusbar->showMessage(
            QStringLiteral("Couche verrouillée par %1").arg(lockedByUsername), 3000);
    }
}
