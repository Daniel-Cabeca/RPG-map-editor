#include "editor/mainwindow.h"

#include "editor/layers/layer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/pixelLayer.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "ui_mainwindow.h"

#include <QBuffer>
#include <QCursor>
#include <QJsonDocument>
#include <QPainter>
#include <QPolygon>
#include <QSet>
#include <QUuid>
#include <QtGlobal>
#include <algorithm>

namespace {
constexpr double SHAPE_PI = 3.14159265358979323846;

void appendUniquePoint(QVector<QPoint>& points, const QPoint& point)
{
    if (points.isEmpty() || points.last() != point) {
        points.append(point);
    }
}

void appendLinePoints(QVector<QPoint>& points, QPoint start, QPoint end)
{
    int x0 = start.x();
    int y0 = start.y();
    const int x1 = end.x();
    const int y1 = end.y();

    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        appendUniquePoint(points, QPoint(x0, y0));
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}
} // namespace

// ============================================================================
// Sélecteur de sprites et helpers de conversion écran/carte
// ============================================================================

void MainWindow::reloadSpriteWindow()
{
    if (!m_spriteSelector) {
        return;
    }

    m_spriteSelector->clear_sprites();
    for (const QImage& sprite : sprites.getSprites()) {
        m_spriteSelector->add_sprite(sprite);
    }

    m_spriteSelector->setSelectedSprites(sprites.getSelectedIndices());
}

int MainWindow::chooseRandomSelectedSpriteIndex() const
{
    return sprites.getRandomSelectedIndex();
}

qreal MainWindow::computeSpritePlacementSpacing(int spriteIndex) const
{
    const QImage spriteImage = sprites.getSprite(spriteIndex);
    const qreal scale = static_cast<qreal>(qMax(1, ui->sliderTaille->value())) / 5.0;

    if (spriteImage.isNull()) {
        return qMax<qreal>(1.0, scale * qMax<qreal>(1.0, sprites.getEspacement()));
    }

    const qreal scaledWidth = qMax<qreal>(1.0, spriteImage.width() * scale);
    return qMax<qreal>(1.0, scaledWidth * qMax<qreal>(0.05, sprites.getEspacement()));
}

QPoint MainWindow::clampWorldToMap(const QPoint& worldPos) const
{
    return QPoint(
        qBound(0, worldPos.x(), getMapWidth() - 1),
        qBound(0, worldPos.y(), getMapHeight() - 1)
    );
}

QPoint MainWindow::screenToClampedWorldInMap(const QPoint& screenPos) const
{
    const QPoint posSurViewport = screenPos - QPoint(m_offsetX, m_offsetY);
    return clampWorldToMap(screenToWorld(posSurViewport));
}

QPoint MainWindow::defaultSpriteDropWorldPos() const
{
    const QPoint localCursor = mapFromGlobal(QCursor::pos());
    if (isInMapViewport(localCursor)) {
        return screenToClampedWorldInMap(localCursor);
    }

    const QPoint viewportCenter((width() - m_offsetX) / 2, (height() - m_offsetY) / 2);
    return clampWorldToMap(screenToWorld(viewportCenter));
}

// ============================================================================
// Helpers sur les couches objet et la couche active
// ============================================================================

ObjectLayer* MainWindow::selectedObjectLayer()
{
    if (m_objectSelectionTool.selectedLayerId() < 0) {
        return nullptr;
    }

    return dynamic_cast<ObjectLayer*>(layer_manager.getLayer(m_objectSelectionTool.selectedLayerId()));
}

ObjectLayer* MainWindow::currentEditableObjectLayer(bool preferSelectedLayer)
{
    if (preferSelectedLayer) {
        if (auto* selectedLayer = selectedObjectLayer()) {
            return selectedLayer;
        }
    }

    if (auto* activeObjectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
        return activeObjectLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            layer_manager.setActiveLayer(objectLayer->getId());
            return objectLayer;
        }
    }

    return nullptr;
}

ObjectLayer* MainWindow::ensureActiveObjectLayer()
{
    if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
        return objectLayer;
    }

    if (auto* objectLayer = selectedObjectLayer()) {
        layer_manager.setActiveLayer(objectLayer->getId());
        updateLayerDisplay();
        return objectLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            layer_manager.setActiveLayer(objectLayer->getId());
            updateLayerDisplay();
            return objectLayer;
        }
    }

    ObjectLayer* objectLayer = layer_manager.createObjectLayer(&sprites, "", getMapWidth(), getMapHeight());
    updateLayerDisplay();
    sendMsgLayerCreationSuppr("create", objectLayer->getId(), objectLayer->getName(), LayerType::Object);
    return objectLayer;
}

PixelLayer* MainWindow::ensureActivePixelLayer()
{
    if (auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer())) {
        return pixelLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* pixelLayer = dynamic_cast<PixelLayer*>(layer)) {
            layer_manager.setActiveLayer(pixelLayer->getId());
            return pixelLayer;
        }
    }

    PixelLayer* pixelLayer = layer_manager.createPixelLayer("", getMapWidth(), getMapHeight());
    updateLayerDisplay();
    sendMsgLayerCreationSuppr("create", pixelLayer->getId(), pixelLayer->getName(), LayerType::Pixel);
    return pixelLayer;
}

// ============================================================================
// Géométrie de sélection et dessin de formes
// ============================================================================

QRect MainWindow::selectionRectFromPoints(const QPoint& a, const QPoint& b) const
{
    QRect rect(a, b);
    rect = rect.normalized();
    if (rect.width() == 0) {
        rect.setWidth(1);
    }
    if (rect.height() == 0) {
        rect.setHeight(1);
    }
    return rect;
}

QRect MainWindow::currentShapeRectWorld() const
{
    return selectionRectFromPoints(m_shapeAnchorWorld, m_shapeCurrentWorld);
}

QVector<QPoint> MainWindow::buildShapeStrokePoints(const QRect& worldRect) const
{
    QVector<QPoint> points;
    const QRect rect = worldRect.normalized();
    if (!rect.isValid()) {
        return points;
    }

    const int left = rect.left();
    const int right = rect.right();
    const int top = rect.top();
    const int bottom = rect.bottom();
    const int centerX = rect.center().x();
    const int centerY = rect.center().y();

    switch (m_shapeDrawMode) {
    case ShapeDrawMode::Rectangle:
        appendLinePoints(points, QPoint(left, top), QPoint(right, top));
        appendLinePoints(points, QPoint(right, top), QPoint(right, bottom));
        appendLinePoints(points, QPoint(right, bottom), QPoint(left, bottom));
        appendLinePoints(points, QPoint(left, bottom), QPoint(left, top));
        break;

    case ShapeDrawMode::Diamond:
        appendLinePoints(points, QPoint(centerX, top), QPoint(right, centerY));
        appendLinePoints(points, QPoint(right, centerY), QPoint(centerX, bottom));
        appendLinePoints(points, QPoint(centerX, bottom), QPoint(left, centerY));
        appendLinePoints(points, QPoint(left, centerY), QPoint(centerX, top));
        break;

    case ShapeDrawMode::Circle: {
        const double rx = qMax(0.5, rect.width() / 2.0);
        const double ry = qMax(0.5, rect.height() / 2.0);
        const QPointF center = rect.center();
        const int steps = qMax(24, qRound(SHAPE_PI * (rx + ry)));
        for (int i = 0; i <= steps; ++i) {
            const double angle = (2.0 * SHAPE_PI * i) / static_cast<double>(steps);
            const int x = qRound(center.x() + rx * std::cos(angle));
            const int y = qRound(center.y() + ry * std::sin(angle));
            appendUniquePoint(points, QPoint(x, y));
        }
        break;
    }

    case ShapeDrawMode::None:
    default:
        break;
    }

    return points;
}

void MainWindow::drawShapePreview(QPainter& painter) const
{
    if (!m_isDraggingShape || m_shapeDrawMode == ShapeDrawMode::None) {
        return;
    }

    QColor previewColor(255, 255, 255, 220);
    if (auto* brosse = dynamic_cast<outilbrosse*>(toolManager.getActiveTool())) {
        previewColor = brosse->getCouleur();
        previewColor.setAlpha(220);
    }

    QPen previewPen(previewColor, 2.0 / m_zoom);
    previewPen.setCosmetic(false);
    painter.setPen(previewPen);
    painter.setBrush(Qt::NoBrush);

    const QRect rect = currentShapeRectWorld().normalized();
    switch (m_shapeDrawMode) {
    case ShapeDrawMode::Circle:
        painter.drawEllipse(rect);
        break;
    case ShapeDrawMode::Rectangle:
        painter.drawRect(rect);
        break;
    case ShapeDrawMode::Diamond: {
        QPolygon diamond;
        diamond << QPoint(rect.center().x(), rect.top())
                << QPoint(rect.right(), rect.center().y())
                << QPoint(rect.center().x(), rect.bottom())
                << QPoint(rect.left(), rect.center().y());
        painter.drawPolygon(diamond);
        break;
    }
    case ShapeDrawMode::None:
    default:
        break;
    }
}

bool MainWindow::isShapeDrawingActive() const
{
    return m_interactionMode == InteractionMode::Brush
        && m_shapeDrawMode != ShapeDrawMode::None
        && m_selectedSpritePlacementIndex < 0
        && dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer()) != nullptr;
}

// ============================================================================
// Sélection, déplacement et suppression d'objets
// ============================================================================

// La logique détaillée du mode sélection est désormais extraite dans
// editor/tools/ObjectSelectionTool. MainWindow conserve uniquement la
// coordination avec l'interface, les couches et la synchronisation réseau.

// ============================================================================
// Placement de sprites et synchronisation des objets via le réseau
// ============================================================================

bool MainWindow::placeSpriteOnMap(int spriteIndex, const QPoint& worldPos)
{
    ObjectLayer* objectLayer = ensureActiveObjectLayer();
    if (!objectLayer) {
        return false;
    }

    if (!canEditCurrentProject()) return false;
    

    const QPoint clampedPos = clampWorldToMap(worldPos);
    const int spriteSize = qMax(1, ui->sliderTaille->value());
    const QString objectId = QUuid::createUuid().toString(QUuid::WithoutBraces);

    if (!objectLayer->placeSpriteAt(spriteIndex, clampedPos, spriteSize, objectId)) {
        return false;
    }

    m_selectedSpritePlacementIndex = spriteIndex;
    updateLayerDisplay();
    update();
    refreshMinimap();
    sendSpritePlacement(objectLayer->getId(), spriteIndex, clampedPos, spriteSize, objectId);
    return true;
}

void MainWindow::sendSpritePlacement(int layerId, int spriteIndex, const QPoint& worldPos, int penWidth, const QString& objectId, float rotation, float scale)
{
    if (!ensureServerConnection()) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["spriteIndex"] = spriteIndex;
    payload["objectId"] = objectId;
    payload["x"] = worldPos.x();
    payload["y"] = worldPos.y();
    payload["size"] = penWidth;
    payload["rotation"] = rotation;
    payload["scale"] = scale;

    const QImage spriteImage = sprites.getSprite(spriteIndex);
    if (!spriteImage.isNull()) {
        QByteArray pngBytes;
        QBuffer buffer(&pngBytes);
        buffer.open(QIODevice::WriteOnly);
        spriteImage.save(&buffer, "PNG");
        payload["imagePngBase64"] = QString::fromLatin1(pngBytes.toBase64());
    }

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = QJsonArray{objectId};
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.delete"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.sprite.place";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveSpritePlacement(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap spriteData = rawPayload;
    if (spriteData.contains("sprite") && spriteData["sprite"].canConvert<QVariantMap>()) {
        spriteData = spriteData["sprite"].toMap();
    }

    const int layerId = spriteData.value("layerId").toString().toInt();
    const int spriteIndex = spriteData.value("spriteIndex", -1).toInt();
    const int x = spriteData.value("x").toInt();
    const int y = spriteData.value("y").toInt();
    const int size = qMax(1, spriteData.value("size", 5).toInt());
    // S'ils ne sont pas précisés par le serveur, on met 0.0 et 1.0 par défaut
    const float rotation = spriteData.value("rotation", 0.0f).toFloat();
    const float scale = spriteData.value("scale", 1.0f).toFloat();

    const QString imageBase64 = spriteData.value("imagePngBase64").toString();
    QString objectId = spriteData.value("objectId").toString();
    const qulonglong serverSeq = spriteData.value("serverSeq").toULongLong();

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    if (objectId.isEmpty() && serverSeq > 0) {
        objectId = QStringLiteral("legacy-%1-%2").arg(layerId).arg(serverSeq);
    }

    const QPoint targetPos = clampWorldToMap(QPoint(x, y));

    bool placed = false;
    
    if (!imageBase64.isEmpty()) {
        const QByteArray pngBytes = QByteArray::fromBase64(imageBase64.toLatin1());
        QImage image;
        image.loadFromData(pngBytes, "PNG");
        
        placed = objectLayer->placeSpriteImageAt(image, targetPos, size, objectId, rotation, scale);
    }

    if (!placed && spriteIndex >= 0) {
        placed = objectLayer->placeSpriteAt(spriteIndex, targetPos, size, objectId, rotation, scale);
    }

    // Si on a réussi à placer l'objet, on force le rafraîchissement de l'écran
    if (placed) {
        markVisualStateDirty(false);
    }
}
void MainWindow::sendObjectMove(int layerId, const QStringList& objectIds, const QPoint& delta)
{
    if (!ensureServerConnection() || objectIds.isEmpty() || delta.isNull()) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        idsArray.append(objectId);
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    payload["dx"] = delta.x();
    payload["dy"] = delta.y();

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = idsArray;
    undoPayload["dx"] = -delta.x();
    undoPayload["dy"] = -delta.y();
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.move"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.selection.move";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectMove(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap moveData = rawPayload;
    if (moveData.contains("move") && moveData["move"].canConvert<QVariantMap>()) {
        moveData = moveData["move"].toMap();
    }

    const int layerId = moveData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = moveData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    const QPoint delta(moveData.value("dx").toInt(), moveData.value("dy").toInt());
    if (objectIds.isEmpty() || delta.isNull()) {
        return;
    }

    if (objectLayer->moveObjectsBy(objectIds, delta)) {
        if (layerId == m_objectSelectionTool.selectedLayerId()) {
            m_objectSelectionTool.refreshBounds(selectedObjectLayer());
        }
        markVisualStateDirty(false);
    }
}

void MainWindow::sendObjectDelete(int layerId, const QStringList& objectIds, const QJsonArray& deletedObjects)
{
    if (!ensureServerConnection() || objectIds.isEmpty()) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        if (!objectId.isEmpty()) {
            idsArray.append(objectId);
        }
    }

    if (idsArray.isEmpty()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    attachUndoMetadata(payload, deletedObjects);

    QJsonObject message;
    message["type"] = "req.object.selection.delete";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectDelete(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap deleteData = rawPayload;
    if (deleteData.contains("deletion") && deleteData["deletion"].canConvert<QVariantMap>()) {
        deleteData = deleteData["deletion"].toMap();
    }

    const int layerId = deleteData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = deleteData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    if (objectIds.isEmpty()) {
        return;
    }

    if (!objectLayer->removeObjectsByIds(objectIds)) {
        return;
    }

    if (layerId == m_objectSelectionTool.selectedLayerId()) {
        m_objectSelectionTool.removeObjectsFromSelection(layerId, objectIds, selectedObjectLayer());
    }

    markVisualStateDirty(false);
}

void MainWindow::deleteSelectedObjects()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    const QStringList objectIdsToDelete = m_objectSelectionTool.selectedObjectIds();
    const QVector<ObjetPlace> deletedObjects = snapshotObjectsByIds(objectLayer, objectIdsToDelete);
    if (!objectLayer->removeObjectsByIds(objectIdsToDelete)) {
        return;
    }

    const int layerId = objectLayer->getId();
    m_objectSelectionTool.clear();
    updateLayerDisplay();
    update();
    refreshMinimap();
    sendObjectDelete(layerId, objectIdsToDelete, buildRestoreCommandsForObjects(layerId, deletedObjects));
}

bool MainWindow::sendSpritePlacementImage(int layerId, const QImage& spriteImage, const QPoint& worldPos, const QString& objectId)
{
    if (!ensureServerConnection() || spriteImage.isNull()) {
        return false;
    }

    if (!canEditCurrentProject()) return false;
    

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["spriteIndex"] = -1;
    payload["objectId"] = objectId;
    payload["x"] = worldPos.x();
    payload["y"] = worldPos.y();
    payload["size"] = 5;

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    spriteImage.save(&buffer, "PNG");
    payload["imagePngBase64"] = QString::fromLatin1(pngBytes.toBase64());

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = QJsonArray{objectId};
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.delete"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.sprite.place";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    return true;
}

// ============================================================================
// Copier/coller et outils d'édition sur les couches objet
// ============================================================================

void MainWindow::copySelectedObjects()
{

    if (!canEditCurrentProject()) return;
    
    m_copiedObjects.clear();
    m_copyAnchorWorld = QPoint();
    m_pasteCount = 0;

    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    const QRect bounds = objectLayer->boundingRectForObjects(m_objectSelectionTool.selectedObjectIds());
    if (!bounds.isValid() || bounds.isNull()) {
        return;
    }

    m_copyAnchorWorld = bounds.center();

    const QSet<QString> selectedSet(m_objectSelectionTool.selectedObjectIds().begin(), m_objectSelectionTool.selectedObjectIds().end());
    for (const ObjetPlace& obj : objectLayer->getObjects()) {
        if (!selectedSet.contains(obj.objectId)) {
            continue;
        }

        CopiedObjectData copied;
        copied.sprite = obj.sprite;
        copied.relativeCenter = obj.centre - m_copyAnchorWorld;
        m_copiedObjects.append(copied);
    }
}

void MainWindow::pasteCopiedObjects()
{
    if (m_copiedObjects.isEmpty()) {
        return;
    }

    if (!canEditCurrentProject()) return;

    ObjectLayer* objectLayer = ensureActiveObjectLayer();
    if (!objectLayer) {
        return;
    }

    // Sécurité importante : le copier/coller est déclenché par le clavier,
    // donc il ne passe pas par les contrôles souris qui bloquent déjà le dessin
    // sur une couche verrouillée.
    //
    // On vérifie ici le verrou AVANT de modifier localement la couche avec
    // placeSpriteImageAt(...). Sinon, un utilisateur qui n'a pas verrouillé
    // cette couche pourrait coller un objet dessus malgré le lock.
    if (!isLayerEditableByMe(objectLayer)) {
        showLayerLockedWarning(objectLayer->lockedByUsername());
        return;
    }

    beginUndoTransaction();

    const QPoint pasteOffset(24 * (m_pasteCount + 1), 24 * (m_pasteCount + 1));

    QPoint baseAnchor;
    if (m_objectSelectionTool.selectionRectWorld().isValid() && !m_objectSelectionTool.selectionRectWorld().isNull()) {
        baseAnchor = m_objectSelectionTool.selectionRectWorld().center();
    }
    else if (isInMapViewport(mapFromGlobal(QCursor::pos()))) {
        baseAnchor = screenToClampedWorldInMap(mapFromGlobal(QCursor::pos()));
    }
    else {
        baseAnchor = defaultSpriteDropWorldPos();
    }

    m_objectSelectionTool.clear(false);

    QStringList newIds;
    for (const CopiedObjectData& copied : std::as_const(m_copiedObjects)) {
        const QPoint targetPos = clampWorldToMap(baseAnchor + pasteOffset + copied.relativeCenter);
        const QString newObjectId = QUuid::createUuid().toString(QUuid::WithoutBraces);

        const bool placed = objectLayer->placeSpriteImageAt(copied.sprite, targetPos, 5, newObjectId);
        if (!placed) {
            continue;
        }

        sendSpritePlacementImage(objectLayer->getId(), copied.sprite, targetPos, newObjectId);
        newIds.append(newObjectId);
    }

    if (!newIds.isEmpty()) {
        m_objectSelectionTool.setSelection(objectLayer->getId(), newIds, objectLayer);
        updateLayerDisplay();
        update();
        refreshMinimap();
        ++m_pasteCount;
    }

    endUndoTransaction();
}


void MainWindow::eraseObjectsOnObjectLayer(ObjectLayer* objectLayer, const QPoint& fromWorld, const QPoint& toWorld)
{
    if (!objectLayer) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    auto* eraser = dynamic_cast<outilgomme*>(toolManager.getActiveTool());
    if (!eraser) {
        return;
    }

    const QVector<ObjetPlace> beforeObjects = objectLayer->getObjects();
    const QStringList erasedIds = objectLayer->removeObjectsAlongStroke(
        fromWorld,
        toWorld,
        eraser->getTailleCurseur(),
        eraser->getShape()
    );

    if (erasedIds.isEmpty()) {
        return;
    }

    if (objectLayer->getId() == m_objectSelectionTool.selectedLayerId()) {
        m_objectSelectionTool.removeObjectsFromSelection(objectLayer->getId(), erasedIds, selectedObjectLayer());
    }

    updateLayerDisplay();
    update();
    refreshMinimap();
    const QVector<ObjetPlace> erasedObjects = snapshotObjectsByIds(beforeObjects, erasedIds);
    sendObjectDelete(objectLayer->getId(), erasedIds, buildRestoreCommandsForObjects(objectLayer->getId(), erasedObjects));
}

bool MainWindow::startObjectBrushStroke(const QPoint& screenPos)
{
    if (m_interactionMode != InteractionMode::Brush || !isInMapViewport(screenPos)) {
        return false;
    }

    if (!canEditCurrentProject()) return false;
    

    const int spriteIndex = chooseRandomSelectedSpriteIndex();
    if (spriteIndex < 0) {
        return false;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);

    beginUndoTransaction();
    m_timerReseau->stop();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;

    if (!placeSpriteOnMap(spriteIndex, worldPos)) {
        endUndoTransaction();
        return false;
    }

    m_isObjectBrushStroke = true;
    m_lastObjectBrushCursorWorld = QPointF(worldPos);
    m_distanceSinceLastObjectPlacement = 0.0;
    m_nextObjectPlacementSpacing = computeSpritePlacementSpacing(spriteIndex);
    return true;
}

void MainWindow::updateObjectBrushStroke(const QPoint& screenPos)
{
    if (!m_isObjectBrushStroke || !isInMapViewport(screenPos)) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    const QPointF targetWorld(screenToClampedWorldInMap(screenPos));
    QPointF segmentStart = m_lastObjectBrushCursorWorld;

    while (true) {
        const QVector2D segmentVector(targetWorld - segmentStart);
        const qreal segmentLength = segmentVector.length();
        if (segmentLength <= 0.0) {
            break;
        }

        if (m_distanceSinceLastObjectPlacement + segmentLength < m_nextObjectPlacementSpacing) {
            m_distanceSinceLastObjectPlacement += segmentLength;
            break;
        }

        const qreal neededDistance = m_nextObjectPlacementSpacing - m_distanceSinceLastObjectPlacement;
        const qreal ratio = neededDistance / segmentLength;
        const QPointF placementPoint(
            segmentStart.x() + (targetWorld.x() - segmentStart.x()) * ratio,
            segmentStart.y() + (targetWorld.y() - segmentStart.y()) * ratio
        );

        const int spriteIndex = chooseRandomSelectedSpriteIndex();
        if (spriteIndex < 0) {
            break;
        }

        if (!placeSpriteOnMap(spriteIndex, clampWorldToMap(QPoint(qRound(placementPoint.x()), qRound(placementPoint.y()))))) {
            break;
        }

        segmentStart = placementPoint;
        m_distanceSinceLastObjectPlacement = 0.0;
        m_nextObjectPlacementSpacing = computeSpritePlacementSpacing(spriteIndex);
    }

    m_lastObjectBrushCursorWorld = targetWorld;
}

void MainWindow::finishObjectBrushStroke()
{

    if (!canEditCurrentProject()) return;
    
    m_isObjectBrushStroke = false;
    m_distanceSinceLastObjectPlacement = 0.0;
    m_nextObjectPlacementSpacing = 1.0;
    endUndoTransaction();
}

bool MainWindow::startObjectEraserStroke(const QPoint& screenPos)
{
    if (m_interactionMode != InteractionMode::Eraser || !isInMapViewport(screenPos)) {
        return false;
    }

    if (!canEditCurrentProject()) return false;
    

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer());
    if (!objectLayer) {
        return false;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);

    beginUndoTransaction();
    m_timerReseau->stop();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;

    eraseObjectsOnObjectLayer(objectLayer, worldPos, worldPos);
    m_isObjectEraserStroke = true;
    m_lastObjectEraserWorld = worldPos;
    return true;
}

void MainWindow::updateObjectEraserStroke(const QPoint& screenPos)
{
    if (!m_isObjectEraserStroke || !isInMapViewport(screenPos)) {
        return;
    }

    if (!canEditCurrentProject()) return;
    

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer());
    if (!objectLayer) {
        return;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);
    if (worldPos == m_lastObjectEraserWorld) {
        return;
    }

    eraseObjectsOnObjectLayer(objectLayer, m_lastObjectEraserWorld, worldPos);
    m_lastObjectEraserWorld = worldPos;
}

void MainWindow::finishObjectEraserStroke()
{

    if (!canEditCurrentProject()) return;
    
    m_isObjectEraserStroke = false;
    endUndoTransaction();
}

// ============================================================================
// Événements souris et rendu de la zone de travail
// ============================================================================

bool MainWindow::tryPlaceSelectedSpriteAt(const QPoint& screenPos)
{   

    if (!canEditCurrentProject()) return false;
    
    if (m_interactionMode != InteractionMode::Brush) {
        return false;
    }

    return startObjectBrushStroke(screenPos);
}

// ============================================================================
// Rotation des objets sélectionnés
// ============================================================================

void MainWindow::rotateSelectedObjectsCounterClockwise()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    const QStringList& objectIds = m_objectSelectionTool.selectedObjectIds();
    const QRect bounds = objectLayer->boundingRectForObjects(objectIds);
    const QPointF centerWorld = QPointF(bounds.center());

    if (!objectLayer->rotateObjectsAroundCenter(objectIds, centerWorld, -ROTATION_STEP)) {
        return;
    }

    m_objectSelectionTool.refreshBounds(objectLayer);
    updateLayerDisplay();
    update();
    refreshMinimap();

    sendObjectRotation(objectLayer->getId(), objectIds, -ROTATION_STEP, centerWorld);
}

void MainWindow::rotateSelectedObjectsClockwise()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    const QStringList& objectIds = m_objectSelectionTool.selectedObjectIds();
    const QRect bounds = objectLayer->boundingRectForObjects(objectIds);
    const QPointF centerWorld = QPointF(bounds.center());

    if (!objectLayer->rotateObjectsAroundCenter(objectIds, centerWorld, ROTATION_STEP)) {
        return;
    }

    m_objectSelectionTool.refreshBounds(objectLayer);
    updateLayerDisplay();
    update();
    refreshMinimap();

    sendObjectRotation(objectLayer->getId(), objectIds, ROTATION_STEP, centerWorld);
}

void MainWindow::sendObjectRotation(int layerId, const QStringList& objectIds, float angleDelta, const QPointF& center)
{
    if (!ensureServerConnection() || objectIds.isEmpty()) {
        return;
    }

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        idsArray.append(objectId);
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    payload["angleDelta"] = angleDelta;

    // Inclure le centre de rotation si fourni (rotation autour d'un point précis)
    const bool hasCenter = !center.isNull();
    if (hasCenter) {
        payload["centerX"] = center.x();
        payload["centerY"] = center.y();
    }

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = idsArray;
    undoPayload["angleDelta"] = -angleDelta;
    if (hasCenter) {
        undoPayload["centerX"] = center.x();
        undoPayload["centerY"] = center.y();
    }
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.rotate"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.selection.rotate";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectRotation(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap rotateData = rawPayload;
    if (rotateData.contains("rotate") && rotateData["rotate"].canConvert<QVariantMap>()) {
        rotateData = rotateData["rotate"].toMap();
    }

    const int layerId = rotateData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = rotateData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    const float angleDelta = rotateData.value("angleDelta", 0.0).toFloat();
    if (objectIds.isEmpty()) {
        return;
    }

    bool changed = false;

    // Si un centre est fourni, on fait une rotation autour de ce centre (positions + angles).
    // Sinon, rotation sur place (touches E/R : angle seulement, positions inchangées).
    if (rotateData.contains("centerX") && rotateData.contains("centerY")) {
        const QPointF center(rotateData.value("centerX").toDouble(),
                             rotateData.value("centerY").toDouble());
        changed = objectLayer->rotateObjectsAroundCenter(objectIds, center, angleDelta);
    } else {
        changed = objectLayer->rotateObjectsBy(objectIds, angleDelta);
    }

    if (changed) {
        if (layerId == m_objectSelectionTool.selectedLayerId()) {
            m_objectSelectionTool.refreshBounds(selectedObjectLayer());
        }
        markVisualStateDirty(false);
    }
}

// ============================================================================
// Redimensionnement des objets sélectionnés
// ============================================================================
void MainWindow::scaleSelectedObjectsUp()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    const QStringList& objectIds = m_objectSelectionTool.selectedObjectIds();
    const QRect bounds = objectLayer->boundingRectForObjects(objectIds);
    const QPointF centerWorld = QPointF(bounds.center());

    if (!objectLayer->scaleObjectsAroundCenter(objectIds, centerWorld, SCALE_STEP)) {
        return;
    }

    m_objectSelectionTool.refreshBounds(objectLayer);
    updateLayerDisplay();
    update();
    refreshMinimap();
    
    sendObjectScale(objectLayer->getId(), objectIds, SCALE_STEP, centerWorld);
}

void MainWindow::scaleSelectedObjectsDown()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_objectSelectionTool.selectedObjectIds().isEmpty()) {
        return;
    }

    const QStringList& objectIds = m_objectSelectionTool.selectedObjectIds();
    const QRect bounds = objectLayer->boundingRectForObjects(objectIds);
    const QPointF centerWorld = QPointF(bounds.center());

    if (!objectLayer->scaleObjectsAroundCenter(objectIds, centerWorld, 1.0f / SCALE_STEP)) {
        return;
    }

    m_objectSelectionTool.refreshBounds(objectLayer);
    updateLayerDisplay();
    update();
    refreshMinimap();
    
    sendObjectScale(objectLayer->getId(), objectIds, 1.0f / SCALE_STEP, centerWorld);
}

void MainWindow::sendObjectScale(int layerId, const QStringList& objectIds, float scaleFactor, const QPointF& center)
{
    if (!ensureServerConnection() || objectIds.isEmpty()) {
        return;
    }

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        idsArray.append(objectId);
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    payload["scaleFactor"] = scaleFactor;

    // Inclure le centre de redimensionnement si fourni
    const bool hasCenter = !center.isNull();
    if (hasCenter) {
        payload["centerX"] = center.x();
        payload["centerY"] = center.y();
    }

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = idsArray;
    undoPayload["scaleFactor"] = 1.0f / scaleFactor;
    if (hasCenter) {
        undoPayload["centerX"] = center.x();
        undoPayload["centerY"] = center.y();
    }
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.scale"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.selection.scale";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectScale(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap scaleData = rawPayload;
    if (scaleData.contains("scale") && scaleData["scale"].canConvert<QVariantMap>()) {
        scaleData = scaleData["scale"].toMap();
    }

    const int layerId = scaleData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = scaleData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    const float scaleFactor = scaleData.value("scaleFactor", 1.0).toFloat();
    if (objectIds.isEmpty() || scaleFactor <= 0.0f) {
        return;
    }

    bool changed = false;

    // Si un centre est fourni, on redimensionne autour de ce centre (positions + tailles).
    // Sinon, redimensionnement sur place (scale seul, sans déplacer les objets).
    if (scaleData.contains("centerX") && scaleData.contains("centerY")) {
        const QPointF center(scaleData.value("centerX").toDouble(),
                             scaleData.value("centerY").toDouble());
        changed = objectLayer->scaleObjectsAroundCenter(objectIds, center, scaleFactor);
    } else {
        changed = objectLayer->scaleObjectsBy(objectIds, scaleFactor);
    }

    if (changed) {
        if (layerId == m_objectSelectionTool.selectedLayerId()) {
            m_objectSelectionTool.refreshBounds(selectedObjectLayer());
        }
        markVisualStateDirty(false);
    }
}
