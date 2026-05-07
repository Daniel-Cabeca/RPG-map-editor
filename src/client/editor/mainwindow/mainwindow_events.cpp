#include "editor/mainwindow.h"

#include "editor/layers/layer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/pixelLayer.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "editor/tools/outilremplissage.h"
#include "editor/tools/popup_remplissage.h"
#include "ui_mainwindow.h"

#include <QColorDialog>
#include <QCursor>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainter>
#include <QRandomGenerator>

namespace {
constexpr const char* SPRITE_MIME_TYPE = "application/x-rpg-sprite-index";
constexpr float BRUSH_SIZE_INCREMENT = 10;
} // namespace

QRect MainWindow::calculateBoundingRect(const QVector<QPoint>& points) {
    if (points.isEmpty()) return QRect();

    int minX = points[0].x(), maxX = points[0].x();
    int minY = points[0].y(), maxY = points[0].y();

    for (const QPoint& p : points) {
        if (p.x() < minX) minX = p.x();
        if (p.x() > maxX) maxX = p.x();
        if (p.y() < minY) minY = p.y();
        if (p.y() > maxY) maxY = p.y();
    }

    int padding = 2;
    return QRect(minX - padding, minY - padding,
                 maxX - minX + 2*padding, maxY - minY + 2*padding);
}

void MainWindow::mousePressEvent(QMouseEvent *event) {
    // L'ordre des tests donne la priorité aux modes spécialisés
    // (décalage, sélection d'objets, gomme objet, formes...) avant le trait pixel classique.
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (!canEditCurrentProject())  return;

    // Pendant qu'un Ctrl+Z attend la réponse serveur, on bloque les nouvelles
    // éditions locales. Cela évite qu'une ancienne demande d'undo, traitée en
    // retard, annule un trait ou un objet ajouté juste après.
    if (m_undoRequestInProgress) {
        showUndoInProgressMessage();
        return;
    }
    

    if (m_interactionMode == InteractionMode::LayerOffset) {
        if (isInMapViewport(event->pos()) && layer_manager.getActiveLayer()) {
            beginUndoTransaction();
            m_isDraggingLayer = true;
            m_layerDragLastScreen = event->pos();
            m_layerDragInitialOffset = layer_manager.getActiveLayer()->getOffset();
            refreshCursorForPosition(event->pos());
        }
        return;
    }

        if (m_interactionMode == InteractionMode::ObjectSelection) {
        Layer* activeLayer = layer_manager.getActiveLayer();
        if (!isLayerEditableByMe(activeLayer)) {
            showLayerLockedWarning(activeLayer->lockedByUsername());
            return;
        }

        if (!isInMapViewport(event->pos())) {
            return;
        }

        auto* objectLayer = currentEditableObjectLayer(false);
        if (!objectLayer) {
            return;
        }

        const QPoint worldPos = screenToClampedWorldInMap(event->pos());

        if (event->modifiers() & Qt::ControlModifier) {
            const QString objectId = objectLayer->objectIdAt(worldPos);
            if (!objectId.isEmpty()) {
                m_objectSelectionTool.toggleObject(objectLayer, objectId);
                layer_manager.setActiveLayer(objectLayer->getId());
                updateLayerDisplay();
                update();
            }
            refreshCursorForPosition(event->pos());
            return;
        }

        // Vérifier si le alt est pressé pour la rotation
        if (event->modifiers() & Qt::AltModifier) {
            if (m_objectSelectionTool.beginRotate(objectLayer, worldPos)) {
                beginUndoTransaction();
                refreshCursorForPosition(event->pos());
                return;
            }
        }

        if (m_objectSelectionTool.beginMove(selectedObjectLayer(), worldPos)) {
            beginUndoTransaction();
            refreshCursorForPosition(event->pos());
            return;
        }

        if (m_objectSelectionTool.beginSelection(objectLayer, worldPos, event->pos())) {
            layer_manager.setActiveLayer(objectLayer->getId());
            updateLayerDisplay();
            update();
        }
        return;
    }
    if (m_interactionMode == InteractionMode::Fill) {
        if (!isInMapViewport(event->pos())) return;
    
        if (!dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
            if (ui->statusbar) {
                ui->statusbar->showMessage("Sélectionnez un calque d'objets pour utiliser le remplissage !", 3000);
            }
            return; 
        }

        if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) {
            fillTool->onMousePress(screenToClampedWorldInMap(event->pos()));
            update();
        }
        return;
    }

    if (startObjectEraserStroke(event->pos())) {
        return;
    }

    if (tryPlaceSelectedSpriteAt(event->pos())) {
        return;
    }

    if (isShapeDrawingActive()) {
        auto* activePixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer());
        if (!isInMapViewport(event->pos()) || !toolManager.getActiveTool() || !activePixelLayer) {
            return;
        }

        m_timerReseau->stop();
        m_pointsTraitCourant.clear();
        m_hasSentChunkDuringCurrentStroke = false;
        beginPixelStrokeUndo(activePixelLayer);
        m_isDraggingShape = true;
        m_shapeAnchorWorld = screenToClampedWorldInMap(event->pos());
        m_shapeCurrentWorld = m_shapeAnchorWorld;
        update();
        return;
    }

    outil* currentTool  = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();

    if (currentTool && activeLayer) {
        if (!isLayerEditableByMe(activeLayer)) return;

        if (isInMapViewport(event->pos())) {
            QPoint worldPos = screenToClampedWorldInMap(event->pos());

            //Préparation réseau et Undo
            m_pointsTraitCourant.clear();
            m_pointsTraitCourant.append(worldPos);
            m_hasSentChunkDuringCurrentStroke = false;

            auto* activePixelLayer = dynamic_cast<PixelLayer*>(activeLayer);
            beginPixelStrokeUndo(activePixelLayer);

            int brushSize = static_cast<int>(currentTool->getTailleCurseur());

            // Undo pixel par patch : on capture les pixels AVANT de dessiner.
            // Cela permet de restaurer seulement cette zone au Ctrl+Z, sans
            // stocker ni envoyer l'image complète du calque.
            capturePixelUndoPatch(activePixelLayer, QVector<QPoint>{worldPos}, brushSize);

            //dessine le point localement
            currentTool->setDernierePosition(worldPos);
            currentTool->appliquer(worldPos, *activeLayer);

            //redessine à l'écran
            update(strokeDirtyRect(worldPos, worldPos, brushSize));


            //démarre le chrono
            m_timerReseau->start();
        }
    }
}



void MainWindow::mouseMoveEvent(QMouseEvent *event) {

    if (m_spriteSelector && m_spriteSelector->isVisible()) {
        QPoint globalPos = event->globalPosition().toPoint();

        if (m_spriteSelector->rect().contains(m_spriteSelector->mapFromGlobal(globalPos))) {
            setCursor(Qt::ArrowCursor);
            return;
        }
    }
    refreshCursorForPosition(event->pos());

    if (!canEditCurrentProject()) return;

    // Même logique que dans mousePressEvent : on ne modifie rien tant que
    // l'annulation serveur n'est pas terminée.
    if (m_undoRequestInProgress) {
        return;
    }

    if (m_isDraggingLayer && (event->buttons() & Qt::LeftButton)) {
        const QPoint screenDelta = event->pos() - m_layerDragLastScreen;
        const QPoint worldDelta(qRound(screenDelta.x() / m_zoom),
                                qRound(screenDelta.y() / m_zoom));
        if (!worldDelta.isNull()) {
            Layer* active = layer_manager.getActiveLayer();
            if (active) {
                layer_manager.moveLayerOffset(active->getId(), worldDelta);
                update();
            }
            m_layerDragLastScreen = event->pos();
        }
        return;
    }

    if (m_objectSelectionTool.isSelecting()) {
        if (isInMapViewport(event->pos())) {
            m_objectSelectionTool.updateSelection(screenToClampedWorldInMap(event->pos()), event->pos());
            update();
        }
        return;
    }

    if (m_objectSelectionTool.isMoving()) {
        if (isInMapViewport(event->pos())
            && m_objectSelectionTool.updateMove(selectedObjectLayer(), screenToClampedWorldInMap(event->pos()))) {
            update();
        }
        return;
    }

    // Gestion de la rotation
    if (m_objectSelectionTool.isRotating()) {
        if (isInMapViewport(event->pos())
            && m_objectSelectionTool.updateRotate(selectedObjectLayer(), screenToClampedWorldInMap(event->pos()))) {
            update();
        }
        return;
    }

    if (m_interactionMode == InteractionMode::Fill) {
        if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) {
            fillTool->onMouseMove(screenToClampedWorldInMap(event->pos()));
            update();
        }
        return;
    }

    if (m_isDraggingShape && (event->buttons() & Qt::LeftButton)) {
        const QPoint newWorld = screenToClampedWorldInMap(event->pos());
        if (newWorld != m_shapeCurrentWorld) {
            m_shapeCurrentWorld = newWorld;
            update();
        }
        return;
    }

    if (m_isObjectBrushStroke && (event->buttons() & Qt::LeftButton)) {
        updateObjectBrushStroke(event->pos());
        return;
    }

    if (m_isObjectEraserStroke && (event->buttons() & Qt::LeftButton)) {
        updateObjectEraserStroke(event->pos());
        return;
    }

    if (m_interactionMode != InteractionMode::Brush && m_interactionMode != InteractionMode::Eraser) {
        return;
    }
    outil* currentTool = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();

    if (currentTool && activeLayer && (event->buttons() & Qt::LeftButton)) {
        if (!isLayerEditableByMe(activeLayer)) return;

        if (isInMapViewport(event->pos())) {
            QPoint worldPos = screenToClampedWorldInMap(event->pos());

            // Anti-spam
            if (!m_pointsTraitCourant.isEmpty() && m_pointsTraitCourant.last() == worldPos) return;
            
            QPoint lastPos = m_pointsTraitCourant.last();
            int brushSize = static_cast<int>(currentTool->getTailleCurseur());

            // On sauvegarde la zone originale avant de modifier l'image.
            // L'undo pourra ensuite remettre uniquement ce patch au lieu de
            // remplacer tout le bitmap du calque.
            capturePixelUndoPatch(dynamic_cast<PixelLayer*>(activeLayer),
                                  QVector<QPoint>{lastPos, worldPos},
                                  brushSize);

            //On stocke le nouveau point pour le réseau
            m_pointsTraitCourant.append(worldPos);

            //trace le trait entre l'ancienne position et la nouvelle
            currentTool->appliquer(worldPos, *activeLayer);
            currentTool->setDernierePosition(worldPos); // L'actuelle devient l'ancienne

            //redessine un petit carré
            update(strokeDirtyRect(lastPos, worldPos, brushSize));
        }
    }
}
void MainWindow::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (!canEditCurrentProject()) return;

    if (m_undoRequestInProgress) {
        showUndoInProgressMessage();
        return;
    }
    

    if (m_interactionMode == InteractionMode::LayerOffset) {
        m_isDraggingLayer = false;
        Layer* active = layer_manager.getActiveLayer();
        if (active) {
            const QPoint off = active->getOffset();
            sendMsgLayerOffset(active->getId(), off.x(), off.y(), m_layerDragInitialOffset.x(), m_layerDragInitialOffset.y());
        }
        endUndoTransaction();
        refreshCursorForPosition(event->pos());
        return;
    }

        if (m_interactionMode == InteractionMode::ObjectSelection) {
        if (m_objectSelectionTool.isMoving()) {
            const QPoint delta = m_objectSelectionTool.finishMove();
            auto* objectLayer = selectedObjectLayer();
            if (objectLayer && !delta.isNull() && !m_objectSelectionTool.selectedObjectIds().isEmpty()) {
                sendObjectMove(objectLayer->getId(), m_objectSelectionTool.selectedObjectIds(), delta);
            }
            m_objectSelectionTool.refreshBounds(selectedObjectLayer());
            update();
            endUndoTransaction();
        } else if (m_objectSelectionTool.isRotating()) {
            // Récupérer le centre AVANT finishRotate (qui remet à zéro l'état interne)
            const QPointF rotationCenter = m_objectSelectionTool.rotateAnchorWorld();
            float angleDelta = m_objectSelectionTool.finishRotate();
            auto* objectLayer = selectedObjectLayer();
            if (objectLayer && angleDelta != 0.0f && !m_objectSelectionTool.selectedObjectIds().isEmpty()) {
                sendObjectRotation(objectLayer->getId(), m_objectSelectionTool.selectedObjectIds(), angleDelta, rotationCenter);
            }
            m_objectSelectionTool.refreshBounds(objectLayer);
            update();
            endUndoTransaction();
        } else {
            m_objectSelectionTool.finishSelection(selectedObjectLayer());
            update();
        }
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_interactionMode == InteractionMode::Fill) {
        if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) {
            
            fillTool->onMouseRelease(screenToClampedWorldInMap(event->pos()));
            update();

            if (fillTool->isApercuActif()) {
                
                if (this->findChild<PopupRemplissage*>()) {
                    return; 
                }
                
                PopupRemplissage* popup = new PopupRemplissage(this);
                popup->move(QCursor::pos() + QPoint(15, 15)); 

                connect(popup->spinSpacing, &QSpinBox::valueChanged, this, [this, fillTool](int val) {
                    fillTool->setEspacement(val); update();
                });
                connect(popup->spinScale, &QDoubleSpinBox::valueChanged, this, [this, fillTool](double val) {
                    fillTool->setEchelle(static_cast<float>(val)); update();
                });
                connect(popup->spinRotation, &QDoubleSpinBox::valueChanged, this, [this, fillTool](double val) {
                    fillTool->setRotation(static_cast<float>(val)); update();
                });

                //Boutons +/- ---
                connect(popup->btnSpacingMinus, &QPushButton::clicked, popup->spinSpacing, &QSpinBox::stepDown);
                connect(popup->btnSpacingPlus, &QPushButton::clicked, popup->spinSpacing, &QSpinBox::stepUp);
                
                connect(popup->btnScaleMinus, &QPushButton::clicked, popup->spinScale, &QDoubleSpinBox::stepDown);
                connect(popup->btnScalePlus, &QPushButton::clicked, popup->spinScale, &QDoubleSpinBox::stepUp);
                
                connect(popup->btnRotationMinus, &QPushButton::clicked, popup->spinRotation, &QDoubleSpinBox::stepDown);
                connect(popup->btnRotationPlus, &QPushButton::clicked, popup->spinRotation, &QDoubleSpinBox::stepUp);

                //Bouton Seed ---
                connect(popup->btnRandomSeed, &QPushButton::clicked, this, [this, fillTool]() {
                    // On génère une nouvelle seed aléatoire
                    int newSeed = QRandomGenerator::global()->bounded(1000000);
                    fillTool->setSeed(newSeed);
                    update(); // Redessine l'aperçu immédiatement
                });

                // --- Le bouton Appliquer ---
                connect(popup->btnApply, &QPushButton::clicked, this, [this, fillTool, popup]() {
                    // targetLayer doit être défini ICI, dans le lambda !
                    if (auto* targetLayer = currentEditableObjectLayer(true)) {

                        beginUndoTransaction();

                        ObjectLayer* calqueTemp = fillTool->getCalqueTemporaire();
                        if (calqueTemp) {
                            const QMap<QString, int>& historique = fillTool->getHistoriqueIndices();
                            for (const auto& objet : calqueTemp->getObjects()) {
                                int spriteIndex = historique.value(objet.objectId, -1);
                                if (spriteIndex != -1) {
                                    sendSpritePlacement(
                                        targetLayer->getId(), 
                                        spriteIndex,          
                                        objet.centre,         
                                        5,
                                        objet.objectId,       
                                        objet.rotation,       
                                        objet.scale           
                                    );
                                }
                            }
                        }
                        fillTool->appliquer(QPoint(), *targetLayer); 
                        updateLayerDisplay();
                        update();

                        endUndoTransaction();
                    }
                    popup->close();
                    popup->deleteLater(); 
                });

                // --- Le bouton Annuler ---
                connect(popup->btnCancel, &QPushButton::clicked, this, [this, fillTool, popup]() {
                    fillTool->annulerRemplissage(); 
                    update();
                    popup->close();
                    popup->deleteLater(); 
                });

                popup->show();
                popup->raise();
            }
        }
        return;
    }

    if (m_isObjectBrushStroke) {
        finishObjectBrushStroke();
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_isObjectEraserStroke) {
        finishObjectEraserStroke();
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_isDraggingShape) {
        m_shapeCurrentWorld = screenToClampedWorldInMap(event->pos());

        auto* activePixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer());
        outil* currentTool = toolManager.getActiveTool();
        const QVector<QPoint> shapePoints = buildShapeStrokePoints(currentShapeRectWorld());

        if (activePixelLayer && currentTool && !shapePoints.isEmpty()) {
            const int brushSize = static_cast<int>(currentTool->getTailleCurseur());

            // Pour les formes, tout le tracé est produit au relâchement.
            // On capture donc en une fois la zone de la forme avant de dessiner.
            capturePixelUndoPatch(activePixelLayer, shapePoints, brushSize);

            currentTool->setDernierePosition(shapePoints.first());
            for (const QPoint& point : shapePoints) {
                currentTool->appliquer(point, *activePixelLayer);
            }
            sendPoints(shapePoints, true);
        }

        m_isDraggingShape = false;
        endUndoTransaction();
        update();
        
        refreshCursorForPosition(event->pos());
        return;
    }

    m_timerReseau->stop();

    bool shouldSendFinal =
        (!m_pointsTraitCourant.isEmpty() && !m_hasSentChunkDuringCurrentStroke) ||
        (m_pointsTraitCourant.size() >= 2);

    if (shouldSendFinal) {
        // Dernier paquet du trait : on attache l'undo une seule fois ici.
        sendPoints(m_pointsTraitCourant, true);
    } else if (m_pendingPixelUndoLayerId >= 0 && !m_pendingPixelUndoPatchImage.isNull()) {
        // Tous les vrais points ont déjà été envoyés par le timer.
        // On envoie donc un stroke vide qui sert uniquement à porter
        // les métadonnées d'undo de la transaction courante.
        sendPoints(QVector<QPoint>{}, true);
    }

    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;
    endUndoTransaction();

    refreshMinimap();
    
    refreshCursorForPosition(event->pos());
}

void MainWindow::paintEvent(QPaintEvent *event) {
    QPainter painter(this);

    // Ordre de rendu : fond général, viewport, damier, couches visibles,
    // overlays de sélection/forme, puis contour de la carte.
    painter.fillRect(rect(), QColor("#2b2d31"));

    const QRect viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);

    // Clip au viewport
    painter.setClipRect(viewport);

    const QRect exposed = event->rect().intersected(viewport);
    if (exposed.isEmpty()) return;
    painter.fillRect(viewport, QColor("#1c1e21"));

    painter.save();
    painter.translate(m_offsetX, m_offsetY);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-m_camera);

    QRectF exposedWorld(
        m_camera.x() + (exposed.x() - m_offsetX) / m_zoom,
        m_camera.y() + (exposed.y() - m_offsetY) / m_zoom,
        exposed.width() / m_zoom,
        exposed.height() / m_zoom
    );

    QRectF documentRect(0, 0, getMapWidth(), getMapHeight());
    QRectF clippedWorld = exposedWorld.intersected(documentRect);
    if (clippedWorld.isEmpty()) {
        painter.restore();
        return;
    }

    static QPixmap checker(32, 32);
    static bool checkerInit = false;
    if (!checkerInit) {
        checker.fill(Qt::white);
        QPainter pC(&checker);
        pC.fillRect(0, 0, 16, 16, QColor(210, 210, 210));
        pC.fillRect(16, 16, 16, 16, QColor(210, 210, 210));
        pC.end();
        checkerInit = true;
    }
    painter.fillRect(clippedWorld, QBrush(checker));

    // Dessine les couches avec leurs limites visibles
    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) continue;
        const QPoint off = layer->getOffset();
        const QRectF src = clippedWorld.translated(-off.x(), -off.y());
        painter.drawImage(clippedWorld, layer->getImage(), src);

        // Affiche une bordure autour du calque actif
        if (layer == layer_manager.getActiveLayer()) {
            QRect layerBounds = layer->getLayerExtent().translated(off);
            QPen boundsPen(QColor(100, 200, 255, 180), 2.0 / m_zoom);
            boundsPen.setStyle(Qt::DashLine);
            painter.setPen(boundsPen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(layerBounds);

            // Optionnel : étiquette du calque aux coins
            QPen cornerPen(QColor(100, 200, 255, 220), 1.0 / m_zoom);
            painter.setPen(cornerPen);
            painter.setBrush(QColor(100, 200, 255, 50));
            int cornerSize = 6;
            painter.drawRect(layerBounds.topLeft().x() - cornerSize/2, 
                           layerBounds.topLeft().y() - cornerSize/2, cornerSize, cornerSize);
        }
    }

    // --- OVERLAYS DES OUTILS ---

    if (m_interactionMode == InteractionMode::ObjectSelection
        && m_objectSelectionTool.selectionRectWorld().isValid()
        && !m_objectSelectionTool.selectionRectWorld().isNull()) {
        const QRect selectionRect = m_objectSelectionTool.selectionRectWorld().normalized();
        QPen selectionPen(QColor(26, 83, 178, 220), 2.0 / m_zoom);
        painter.setPen(selectionPen);
        painter.setBrush(QColor(80, 160, 255, 70));
        painter.drawRect(selectionRect);
    }

    //Dessin de l'aperçu du remplissage
    if (m_interactionMode == InteractionMode::Fill) {
        if (auto* fillTool = dynamic_cast<outilremplissage*>(toolManager.getActiveTool())) {
            fillTool->drawPreview(&painter);
        }
    }

    drawShapePreview(painter);

    // --- CONTOUR DE LA CARTE ---

    painter.setPen(QPen(Qt::red, 2.0 / m_zoom));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(documentRect);

    painter.restore();
}

// ============================================================================
// Choix des outils et mise à jour de l'interface associée
// ============================================================================
void MainWindow::choix_remplissage() 
{
    if (!canEditCurrentProject()) return;
    
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    
    if (auto* objectLayer = currentEditableObjectLayer(true)) {
        layer_manager.setActiveLayer(objectLayer->getId());
        updateLayerDisplay();
    }

    toolManager.setActiveTool(toolManager.getTools()[2]);
    
    setInteractionMode(InteractionMode::Fill);

    if (m_spriteSelector && !m_spriteSelector->isVisible()) { //afficher menu sprites
        m_spriteSelector->setFloating(false); 
        addDockWidget(Qt::RightDockWidgetArea, m_spriteSelector);
        
        //on la met au premier plan
        m_spriteSelector->show();
        m_spriteSelector->raise();
    }

    update_curseur();
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::choix_brosse() {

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
    ensureActivePixelLayer();
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[0]);
    setInteractionMode(InteractionMode::Brush);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    if (auto* brosse = dynamic_cast<outilbrosse*>(toolManager.getActiveTool())) {
        ui->sliderOpacite->setValue(qBound(0, qRound(brosse->getOpacity() * 100.0f), 100));
    }
    update_curseur();
}

void MainWindow::choix_gomme() {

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
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[1]);
    setInteractionMode(InteractionMode::Eraser);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    update_curseur();
}

void MainWindow::choix_selection_objets()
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
    if (auto* objectLayer = currentEditableObjectLayer(true)) {
        layer_manager.setActiveLayer(objectLayer->getId());
        updateLayerDisplay();
    }
    setInteractionMode(InteractionMode::ObjectSelection);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::choix_decalage_objets()
{
    choix_selection_objets();
}

void MainWindow::changer_couleur() {

    if (!canEditCurrentProject()) return;
    
    outil* currentTool = toolManager.getActiveTool();
    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        QColor couleurActuelle = brosse->getCouleur();
        QColor nouvelle = QColorDialog::getColor(couleurActuelle, this);
        if (nouvelle.isValid()) {
            nouvelle.setAlphaF(couleurActuelle.alphaF());
            brosse->setCouleur(nouvelle);
        }
    }
}

void MainWindow::changer_taille(int valeur) {

    if (!canEditCurrentProject()) return;
    
    outil* currentTool = toolManager.getActiveTool();
    if (currentTool) {
        const double meters = toolSizeMetersFromPixels(valeur);
        currentTool->setTailleCurseur(static_cast<float>(toolSizePixelsFromMeters(meters)));
    }
}

void MainWindow::changer_opacite(int valeur) {

    if (!canEditCurrentProject()) return;
    
    outil* currentTool = toolManager.getActiveTool();
    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        brosse->setOpacity(static_cast<float>(qBound(0, valeur, 100)) / 100.0f);
    }
}

// ===== LAYERS UI =====
// ============================================================================
// Panneau des couches et interactions associées
// ============================================================================


// ===== UTILITAIRES =====
// ============================================================================
// Caméra, zoom, clavier et branchement WebSocket
// ============================================================================

QPoint MainWindow::screenToWorld(const QPoint& p) const {
    return (m_camera + p / m_zoom).toPoint();
}


void MainWindow::applyZoomAt(const QPoint& screenPos, double zoomFactor) {
    QPointF worldBefore = m_camera + screenPos / m_zoom;
    m_zoom *= zoomFactor;
    if (m_zoom < 0.1)  m_zoom = 0.1;
    if (m_zoom > 10.0) m_zoom = 10.0;
    m_camera = worldBefore - screenPos / m_zoom;
    updateScaleIndicator();
    update();
    refreshMinimap();
}

void MainWindow::zoomAtViewportCenter(double zoomFactor) {
    const int viewportW = width() > m_offsetX ? width() - m_offsetX : 1;
    const int viewportH = height() > m_offsetY ? height() - m_offsetY : 1;
    const QPoint viewportCenter(viewportW / 2, viewportH / 2);
    applyZoomAt(viewportCenter, zoomFactor);
}

void MainWindow::wheelEvent(QWheelEvent *event) {
    if (event->modifiers() & Qt::ControlModifier) { //va changer la taille de l'outil

    if (!canEditCurrentProject()) return;
    
        int currentVal = ui->sliderTaille->value(); //via le sliderTaille, connecté à l'outil

        if (event->angleDelta().y() > 0) {
            ui->sliderTaille->setValue(currentVal + BRUSH_SIZE_INCREMENT);
        } else {
            ui->sliderTaille->setValue(currentVal - BRUSH_SIZE_INCREMENT);
        }

        update_curseur();

        event->accept();
    }
    else { //va modifier le zoom dezoom minimap
        QPoint mousePos = event->position().toPoint();
        if (!isInMapViewport(mousePos)) {
            event->ignore();
            return;
        }
        QPoint posSurViewport = event->position().toPoint() - QPoint(m_offsetX, m_offsetY);
        double steps  = event->angleDelta().y() / 120.0;
        double factor = std::pow(1.15, steps);
        applyZoomAt(posSurViewport, factor);

        update_curseur();

        event->accept();
    }
}

void MainWindow::centerOn(const QPointF& worldPos) {
    double viewW = (width()  - m_offsetX) / m_zoom;
    double viewH = (height() - m_offsetY) / m_zoom;
    m_camera.setX(worldPos.x() - viewW / 2.0);
    m_camera.setY(worldPos.y() - viewH / 2.0);
    update();
}

void MainWindow::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        if (m_interactionMode == InteractionMode::ObjectSelection
            && !m_objectSelectionTool.isMoving()) {
            m_objectSelectionTool.clear();
            update();
            refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
            event->accept();
            return;
        }
    }

    if (event->modifiers() & Qt::ControlModifier) {
        if (event->key() == Qt::Key_Z) {
            sendUndoRequest();
            event->accept();
            return;
        }

        if (event->key() == Qt::Key_C) {
            copySelectedObjects();
            event->accept();
            return;
        }

        if (event->key() == Qt::Key_V) {
            if (m_undoRequestInProgress) {
                showUndoInProgressMessage();
                event->accept();
                return;
            }

            pasteCopiedObjects();
            event->accept();
            return;
        }

        QMainWindow::keyPressEvent(event);
        return;
    }

    // ROTATION : E (anti-horaire) et R (horaire)
    if (event->key() == Qt::Key_E) {
        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            event->accept();
            return;
        }

        rotateSelectedObjectsCounterClockwise();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_R) {
        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            event->accept();
            return;
        }

        rotateSelectedObjectsClockwise();
        event->accept();
        return;
    }

    // REDIMENSIONNEMENT : + et - (quand des objets sont sélectionnés)
    if (event->key() == Qt::Key_Plus || event->key() == Qt::Key_Equal) {
        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            event->accept();
            return;
        }

        scaleSelectedObjectsUp();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Minus) {
        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            event->accept();
            return;
        }

        scaleSelectedObjectsDown();
        event->accept();
        return;
    }

    if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
        && !(event->modifiers() & Qt::ControlModifier)) {

        if (!canEditCurrentProject()) return;

        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            event->accept();
            return;
        }

        deleteSelectedObjects();
        event->accept();
        return;
    }

    double moveAmount = 50.0 / m_zoom;
    QPointF delta(0, 0);

    switch (event->key()) {
        case Qt::Key_Up:    delta.setY(-moveAmount); break;
        case Qt::Key_Down:  delta.setY(+moveAmount); break;
        case Qt::Key_Left:  delta.setX(-moveAmount); break;
        case Qt::Key_Right: delta.setX(+moveAmount); break;
        case Qt::Key_Z:     delta.setY(-moveAmount); break;
        case Qt::Key_S:     delta.setY(+moveAmount); break;
        case Qt::Key_Q:     delta.setX(-moveAmount); break;
        case Qt::Key_D:     delta.setX(+moveAmount); break;
        default:
            QMainWindow::keyPressEvent(event);
            return;
    }

    m_camera += delta;
    update();
}
// ============================================================================
// Gestion du curseur, redimensionnement et drag & drop
// ============================================================================

bool MainWindow::isInMapViewport(const QPoint& pos) const {
    QRect viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);
    return viewport.contains(pos);
}

void MainWindow::refreshCursorForPosition(const QPoint& pos) {
    if (!isInMapViewport(pos)) {
        unsetCursor();
        return;
    }

    if (m_interactionMode == InteractionMode::LayerOffset) {
        setCursor(m_isDraggingLayer ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
        return;
    }

    if (m_interactionMode == InteractionMode::ObjectSelection) {
        if (m_objectSelectionTool.isMoving()) {
            setCursor(Qt::ClosedHandCursor);
            return;
        }

        auto* objectLayer = selectedObjectLayer();
        if (m_objectSelectionTool.selectionContains(screenToClampedWorldInMap(pos), objectLayer)) {
            setCursor(Qt::OpenHandCursor);
            return;
        }

        setCursor(Qt::CrossCursor);
        return;
    }

    if (m_selectedSpritePlacementIndex >= 0) {
        setCursor(Qt::CrossCursor);
        return;
    }

    if (!m_mapCursor.pixmap().isNull()) {
        setCursor(m_mapCursor);
    } else {
        setCursor(Qt::CrossCursor);
    }
}

void MainWindow::enterEvent(QEnterEvent *event) {
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
    QMainWindow::enterEvent(event);
}

void MainWindow::leaveEvent(QEvent *event) {
    unsetCursor();
    QMainWindow::leaveEvent(event);
}

QRect MainWindow::worldRectToScreenRect(const QRect& worldRect, int paddingPx) const
{
    QRectF screen(
        m_offsetX + (worldRect.x() - m_camera.x()) * m_zoom,
        m_offsetY + (worldRect.y() - m_camera.y()) * m_zoom,
        worldRect.width()  * m_zoom,
        worldRect.height() * m_zoom
    );
    return screen.toAlignedRect().adjusted(-paddingPx, -paddingPx, paddingPx, paddingPx);
}



QRect MainWindow::strokeDirtyRect(const QPoint& a, const QPoint& b, int brushSize) const
{
    QRect worldRect = QRect(a, b).normalized();
    int pad = brushSize + 4;
    worldRect.adjust(-pad, -pad, pad, pad);
    return worldRectToScreenRect(worldRect, 2);
}


void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(SPRITE_MIME_TYPE) && isInMapViewport(event->position().toPoint())) {
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(SPRITE_MIME_TYPE) && isInMapViewport(event->position().toPoint())) {
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    // Le drag & drop transporte uniquement l'index du sprite sélectionné ;
    // l'image réelle est récupérée depuis le SpriteLoader côté client.
    if ((!event->mimeData()->hasFormat(SPRITE_MIME_TYPE)) or (!canEditCurrentProject())) {
        event->ignore();
        return;
    }

    bool ok = false;
    const int spriteIndex = QString::fromUtf8(event->mimeData()->data(SPRITE_MIME_TYPE)).toInt(&ok);
    if (!ok || spriteIndex < 0 || !isInMapViewport(event->position().toPoint())) {
        event->ignore();
        return;
    }

    const QPoint worldPos = screenToClampedWorldInMap(event->position().toPoint());

    if (placeSpriteOnMap(spriteIndex, worldPos)) {
        m_selectedSpritePlacementIndex = spriteIndex;
        sprites.select_sprite(spriteIndex);
        if (m_spriteSelector) {
            m_spriteSelector->setSelectedSprites(sprites.getSelectedIndices());
        }
        m_shapeDrawMode = ShapeDrawMode::None;
        m_isDraggingShape = false;
        updateShapesButtonLabel();
        toolManager.setActiveTool(toolManager.getTools()[0]);
        setInteractionMode(InteractionMode::Brush);
        update_curseur();
        refreshCursorForPosition(event->position().toPoint());
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

// ============================================================================
// Gestion du redimensionnement et déplacement du chat
// ============================================================================
void MainWindow::repositionChat() {
    if (m_chat) {
        // On utilise la largeur ACTUELLE du centralwidget
        int x = ui->centralwidget->width() - m_chat->width() - 20;
        int y = ui->centralwidget->height() - m_chat->height() - 20;
        m_chat->move(x, y);
        m_chat->raise(); 
    }
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    // Repositionne la barre d'outils et le panel de gauche
    updateTopToolbarLayout();
    updateLeftPanelLayout();
    
    // Repositionne la fenetre de chat
    repositionChat();
    // Rafraichis le canva
    update();
}
