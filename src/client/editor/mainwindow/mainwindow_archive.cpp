#include "editor/mainwindow.h"

#include "editor/layers/layer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/pixelLayer.h"
#include "editor/mainwindow/mainwindow_helpers.h"
#include "projects/rpgmap_archive.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPainter>
#include <QSet>
#include <QtGlobal>
#include <QWebSocket>
#include <QUuid>

#include <algorithm>
#include <utility>

using namespace mainwindow_detail;

QString MainWindow::makeTxnId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void MainWindow::beginUndoTransaction()
{
    if (m_currentUndoTxnId.isEmpty()) {
        m_currentUndoTxnId = makeTxnId();
    }
}

void MainWindow::endUndoTransaction()
{
    m_currentUndoTxnId.clear();
    clearPendingPixelUndo();
}

bool MainWindow::hasLocalEditInProgress() const
{
    // Un Ctrl+Z ne doit pas partir pendant qu'une action locale est en train
    // d'être construite. Sinon, la réponse du serveur peut arriver après la fin
    // de cette action et annuler autre chose que ce que l'utilisateur attendait.
    return (m_timerReseau && m_timerReseau->isActive())
        || m_isDraggingLayer
        || m_isDraggingShape
        || m_isObjectBrushStroke
        || m_isObjectEraserStroke
        || m_objectSelectionTool.isSelecting()
        || m_objectSelectionTool.isMoving()
        || m_objectSelectionTool.isRotating()
        || m_objectSelectionTool.isScaling()
        || m_isScalingWithKeys;
}

void MainWindow::showUndoInProgressMessage() const
{
    if (ui && ui->statusbar) {
        ui->statusbar->showMessage(
            QStringLiteral("Annulation en cours, attendez la réponse du serveur."),
            2000);
    }
}

void MainWindow::finishUndoRequest(const QString& statusMessage)
{
    if (!m_undoRequestInProgress) {
        return;
    }

    m_undoRequestInProgress = false;

    if (!statusMessage.isEmpty() && ui && ui->statusbar) {
        ui->statusbar->showMessage(statusMessage, 2500);
    }
}

void MainWindow::sendUndoRequest()
{
    if (!ensureServerConnection()) {
        return;
    }

    if (!canEditCurrentProject()) {
        return;
    }

    // Anti-spam Ctrl+Z : on n'empile pas plusieurs demandes d'undo.
    // Une deuxième pression sur Ctrl+Z est ignorée tant que le serveur n'a pas
    // répondu à la première demande.
    if (m_undoRequestInProgress) {
        showUndoInProgressMessage();
        return;
    }

    // On évite aussi de lancer un undo au milieu d'un trait, d'un déplacement
    // ou d'une sélection. L'utilisateur doit terminer l'action en cours avant
    // d'envoyer une demande d'annulation au serveur.
    if (hasLocalEditInProgress()) {
        if (ui && ui->statusbar) {
            ui->statusbar->showMessage(
                QStringLiteral("Terminez l'action en cours avant d'annuler."),
                2000);
        }
        return;
    }

    QJsonObject message;
    message["type"] = "req.project.undo";
    message["payload"] = QJsonObject{};

    m_undoRequestInProgress = true;
    const qint64 bytesQueued = m_ws->sendTextMessage(
        QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));

    if (bytesQueued < 0) {
        finishUndoRequest(QStringLiteral("Impossible d'envoyer la demande d'annulation."));
    }
}

void MainWindow::beginPixelStrokeUndo(PixelLayer* layer)
{
    if (!layer) {
        return;
    }

    beginUndoTransaction();

    // Undo pixel par patch : on ne copie plus directement tout le calque.
    // Les zones réellement touchées seront capturées juste avant chaque
    // modification locale, afin que le Ctrl+Z restaure seulement ces pixels.
    m_pendingPixelUndoPatchImage = QImage();
    m_pendingPixelUndoPatchRect = QRect();
    m_pendingPixelUndoLayerId = layer->getId();
}

void MainWindow::clearPendingPixelUndo()
{
    m_pendingPixelUndoPatchImage = QImage();
    m_pendingPixelUndoPatchRect = QRect();
    m_pendingPixelUndoLayerId = -1;
}

void MainWindow::capturePixelUndoPatch(PixelLayer* layer, const QRect& worldRect)
{
    if (!layer || worldRect.isEmpty()) {
        return;
    }

    if (m_pendingPixelUndoLayerId != layer->getId()) {
        return;
    }

    // Les coordonnées de dessin sont en world space, alors que l'image du
    // calque est en layer space. On retire donc l'offset du calque avant de
    // copier les pixels à sauvegarder pour l'undo.
    const QPoint layerOffset = layer->getOffset();
    const QRect layerRect = worldRect
        .translated(-layerOffset.x(), -layerOffset.y())
        .intersected(layer->getImage().rect());

    if (layerRect.isEmpty()) {
        return;
    }

    const QImage& currentImage = layer->getImage();

    if (m_pendingPixelUndoPatchImage.isNull() || m_pendingPixelUndoPatchRect.isEmpty()) {
        m_pendingPixelUndoPatchRect = layerRect;
        m_pendingPixelUndoPatchImage = currentImage.copy(layerRect);
        return;
    }

    const QRect previousRect = m_pendingPixelUndoPatchRect;
    const QRect mergedRect = previousRect.united(layerRect).intersected(currentImage.rect());

    if (mergedRect == previousRect) {
        return;
    }

    // On agrandit le patch sans perdre les pixels originaux déjà capturés.
    // Les nouvelles zones sont copiées depuis l'image actuelle AVANT le nouveau
    // segment. L'ancien patch est ensuite replacé par-dessus pour conserver
    // l'état initial du début du trait.
    QImage mergedPatch(mergedRect.size(), QImage::Format_ARGB32);
    mergedPatch.fill(Qt::transparent);

    QPainter painter(&mergedPatch);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(0, 0), currentImage.copy(mergedRect));
    painter.drawImage(previousRect.topLeft() - mergedRect.topLeft(),
                      m_pendingPixelUndoPatchImage);
    painter.end();

    m_pendingPixelUndoPatchRect = mergedRect;
    m_pendingPixelUndoPatchImage = mergedPatch;
}

void MainWindow::capturePixelUndoPatch(PixelLayer* layer, const QVector<QPoint>& points, int brushSize)
{
    if (!layer || points.isEmpty()) {
        return;
    }

    QRect worldRect(points.first(), points.first());
    for (const QPoint& point : points) {
        worldRect = worldRect.united(QRect(point, point));
    }

    // Même marge que pour le redraw local : on capture un peu plus large que le
    // centre du trait pour englober toute l'épaisseur de la brosse/gomme.
    const int padding = qMax(1, brushSize) + 4;
    worldRect.adjust(-padding, -padding, padding, padding);

    capturePixelUndoPatch(layer, worldRect);
}

QJsonObject MainWindow::makeUndoCommand(const QString& type, const QJsonObject& payload) const
{
    QJsonObject command;
    command["type"] = type;
    command["payload"] = payload;
    return command;
}

void MainWindow::attachUndoMetadata(QJsonObject& payload, const QJsonArray& undoCommands) const
{
    payload["_txnId"] = m_currentUndoTxnId.isEmpty() ? makeTxnId() : m_currentUndoTxnId;
    if (!undoCommands.isEmpty()) {
        payload["_undo"] = undoCommands;
    }
}

QVector<ObjetPlace> MainWindow::snapshotObjectsByIds(const QVector<ObjetPlace>& objects, const QStringList& objectIds) const
{
    QVector<ObjetPlace> snapshots;
    if (objectIds.isEmpty()) {
        return snapshots;
    }

    const QSet<QString> idsSet(objectIds.begin(), objectIds.end());
    for (const ObjetPlace& object : objects) {
        if (idsSet.contains(object.objectId)) {
            snapshots.append(object);
        }
    }

    return snapshots;
}

QVector<ObjetPlace> MainWindow::snapshotObjectsByIds(const ObjectLayer* layer, const QStringList& objectIds) const
{
    if (!layer) {
        return {};
    }

    return snapshotObjectsByIds(layer->getObjects(), objectIds);
}

QJsonArray MainWindow::buildRestoreCommandsForObjects(int layerId, const QVector<ObjetPlace>& objects) const
{
    QJsonArray commands;
    const QPoint layerOffset = layer_manager.getLayer(layerId)
        ? layer_manager.getLayer(layerId)->getOffset()
        : QPoint();

    for (const ObjetPlace& object : objects) {
        QJsonObject payload;
        payload["layerId"] = QString::number(layerId);
        payload["spriteIndex"] = -1;
        payload["objectId"] = object.objectId;
        payload["x"] = object.centre.x() + layerOffset.x();
        payload["y"] = object.centre.y() + layerOffset.y();
        payload["size"] = 5;
        payload["imagePngBase64"] = encodeImageToBase64Png(object.sprite);
        commands.append(makeUndoCommand(QStringLiteral("object.sprite.place"), payload));
    }
    return commands;
}

QJsonObject MainWindow::serializeLayerSnapshot(const Layer* layer) const
{
    QJsonObject snapshot;
    if (!layer) {
        return snapshot;
    }

    snapshot["id"] = layer->getId();
    snapshot["name"] = layer->getName();
    snapshot["type"] = layerTypeToString(layer->getType());
    snapshot["visible"] = layer->isVisible();
    snapshot["offsetX"] = layer->getOffset().x();
    snapshot["offsetY"] = layer->getOffset().y();
    snapshot["stackIndex"] = layer_manager.getIdxLayer(layer->getId());

    if (const auto* pixelLayer = dynamic_cast<const PixelLayer*>(layer)) {
        snapshot["imagePngBase64"] = encodeImageToBase64Png(pixelLayer->getImage());
    } else if (const auto* objectLayer = dynamic_cast<const ObjectLayer*>(layer)) {
        QJsonArray objectsArray;
        for (const ObjetPlace& object : objectLayer->getObjects()) {
            QJsonObject objectJson;
            objectJson["objectId"] = object.objectId;
            objectJson["x"] = object.centre.x();
            objectJson["y"] = object.centre.y();
            objectJson["spritePngBase64"] = encodeImageToBase64Png(object.sprite);
            objectsArray.append(objectJson);
        }
        snapshot["objects"] = objectsArray;
    }

    return snapshot;
}

QJsonArray MainWindow::buildRestoreCommandsForLayerSnapshot(const QJsonObject& layerSnapshot) const
{
    QJsonArray commands;
    if (layerSnapshot.isEmpty()) {
        return commands;
    }

    const int layerId = layerSnapshot.value("id").toInt(-1);
    const QString layerName = layerSnapshot.value("name").toString();
    const QString layerType = layerSnapshot.value("type").toString();
    if (layerId < 0 || layerType.isEmpty()) {
        return commands;
    }

    QJsonObject createPayload;
    createPayload["layerId"] = QString::number(layerId);
    createPayload["name"] = layerName;
    createPayload["layerType"] = layerType;
    commands.append(makeUndoCommand(QStringLiteral("layer.create"), createPayload));

    const int offsetX = layerSnapshot.value("offsetX").toInt();
    const int offsetY = layerSnapshot.value("offsetY").toInt();
    if (offsetX != 0 || offsetY != 0) {
        QJsonObject offsetPayload;
        offsetPayload["layerId"] = QString::number(layerId);
        offsetPayload["dx"] = offsetX;
        offsetPayload["dy"] = offsetY;
        commands.append(makeUndoCommand(QStringLiteral("layer.offset"), offsetPayload));
    }

    const bool visible = layerSnapshot.contains("visible") ? layerSnapshot.value("visible").toBool() : true;
    if (!visible) {
        QJsonObject visibilityPayload;
        visibilityPayload["layerId"] = QString::number(layerId);
        visibilityPayload["visible"] = visible;
        commands.append(makeUndoCommand(QStringLiteral("layer.visibility"), visibilityPayload));
    }

    if (layerType == QStringLiteral("pixel")) {
        const QString imageBase64 = layerSnapshot.value("imagePngBase64").toString();
        if (!imageBase64.isEmpty()) {
            QJsonObject bitmapPayload;
            bitmapPayload["layerId"] = QString::number(layerId);
            bitmapPayload["imagePngBase64"] = imageBase64;
            commands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), bitmapPayload));
        }
    } else if (layerType == QStringLiteral("object")) {
        const QPoint layerOffset(offsetX, offsetY);
        const QJsonArray objectsArray = layerSnapshot.value("objects").toArray();
        for (const QJsonValue& value : objectsArray) {
            const QJsonObject objectJson = value.toObject();
            QJsonObject payload;
            payload["layerId"] = QString::number(layerId);
            payload["spriteIndex"] = -1;
            payload["objectId"] = objectJson.value("objectId").toString();
            payload["x"] = objectJson.value("x").toInt() + layerOffset.x();
            payload["y"] = objectJson.value("y").toInt() + layerOffset.y();
            payload["size"] = 5;
            payload["imagePngBase64"] = objectJson.value("spritePngBase64").toString();
            commands.append(makeUndoCommand(QStringLiteral("object.sprite.place"), payload));
        }
    }

    const int stackIndex = layerSnapshot.value("stackIndex").toInt(-1);
    if (stackIndex >= 0) {
        QJsonObject priorityPayload;
        priorityPayload["layerId"] = QString::number(layerId);
        priorityPayload["newIndex"] = stackIndex;
        commands.append(makeUndoCommand(QStringLiteral("layer.priority"), priorityPayload));
    }

    return commands;
}

QRect MainWindow::importedVisibleContentBounds() const
{
    QRect contentBounds;
    bool hasContent = false;

    const auto uniteBounds = [&](const QRect& bounds, const QPoint& offset) {
        if (!bounds.isValid() || bounds.isNull()) {
            return;
        }

        const QRect translated = bounds.translated(offset);
        if (!hasContent) {
            contentBounds = translated;
            hasContent = true;
        } else {
            contentBounds = contentBounds.united(translated);
        }
    };

    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) {
            continue;
        }

        if (const auto* objectLayer = dynamic_cast<const ObjectLayer*>(layer)) {
            QStringList objectIds;
            objectIds.reserve(objectLayer->getObjectCount());
            for (const ObjetPlace& object : objectLayer->getObjects()) {
                if (!object.objectId.isEmpty()) {
                    objectIds.append(object.objectId);
                }
            }
            uniteBounds(objectLayer->boundingRectForObjects(objectIds), layer->getOffset());
            continue;
        }

        const QImage sourceImage = layer->getImage().format() == QImage::Format_ARGB32
            ? layer->getImage()
            : layer->getImage().convertToFormat(QImage::Format_ARGB32);

        int minX = sourceImage.width();
        int minY = sourceImage.height();
        int maxX = -1;
        int maxY = -1;

        for (int y = 0; y < sourceImage.height(); ++y) {
            const QRgb* scanLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
            for (int x = 0; x < sourceImage.width(); ++x) {
                if (qAlpha(scanLine[x]) == 0) {
                    continue;
                }

                minX = qMin(minX, x);
                minY = qMin(minY, y);
                maxX = qMax(maxX, x);
                maxY = qMax(maxY, y);
            }
        }

        if (maxX >= minX && maxY >= minY) {
            uniteBounds(QRect(QPoint(minX, minY), QPoint(maxX, maxY)), layer->getOffset());
        }
    }

    return hasContent ? contentBounds.normalized() : QRect();
}

QImage MainWindow::renderVisibleBaseImage() const
{
    QImage composite(qMax(1, m_mapWidthPx), qMax(1, m_mapHeightPx), QImage::Format_ARGB32);
    composite.fill(Qt::transparent);

    QPainter painter(&composite);
    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) {
            continue;
        }

        painter.drawImage(layer->getOffset(), layer->getImage());
    }

    return composite;
}

QJsonObject MainWindow::buildArchiveDocument() const
{
    QJsonObject project;
    project[QStringLiteral("name")] = m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName;
    project[QStringLiteral("mapWidthPx")] = m_mapWidthPx;
    project[QStringLiteral("mapHeightPx")] = m_mapHeightPx;
    project[QStringLiteral("scaleMeters")] = m_scaleMeters;
    project[QStringLiteral("scalePixels")] = m_scalePixels;
    project[QStringLiteral("metersPerPixel")] = m_metersPerPixel;

    QJsonArray spriteLibrary;
    for (const QImage& spriteImage : sprites.getSprites()) {
        const QString encoded = encodeImageToBase64Png(spriteImage);
        if (!encoded.isEmpty()) {
            spriteLibrary.append(encoded);
        }
    }

    QJsonArray layersArray;
    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer) {
            continue;
        }

        QJsonObject layerObject;
        layerObject[QStringLiteral("id")] = layer->getId();
        layerObject[QStringLiteral("name")] = layer->getName();
        layerObject[QStringLiteral("type")] = layerTypeToString(layer->getType());
        layerObject[QStringLiteral("visible")] = layer->isVisible();
        layerObject[QStringLiteral("offsetX")] = layer->getOffset().x();
        layerObject[QStringLiteral("offsetY")] = layer->getOffset().y();
        layerObject[QStringLiteral("stackIndex")] = layer_manager.getIdxLayer(layer->getId());

        if (const auto* pixelLayer = dynamic_cast<PixelLayer*>(layer)) {
            layerObject[QStringLiteral("imagePngBase64")] = encodeImageToBase64Png(pixelLayer->getImage());
        } else if (const auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            QJsonArray objectsArray;
            for (const ObjetPlace& object : objectLayer->getObjects()) {
                QJsonObject objectJson;
                objectJson[QStringLiteral("objectId")] = object.objectId;
                objectJson[QStringLiteral("x")] = object.centre.x();
                objectJson[QStringLiteral("y")] = object.centre.y();
                objectJson[QStringLiteral("spritePngBase64")] = encodeImageToBase64Png(object.sprite);
                objectsArray.append(objectJson);
            }
            layerObject[QStringLiteral("objects")] = objectsArray;
        }

        layersArray.append(layerObject);
    }

    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("rpgmap");
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("project")] = project;
    root[QStringLiteral("activeLayerId")] = layer_manager.getActiveLayer() ? layer_manager.getActiveLayer()->getId() : -1;
    root[QStringLiteral("spriteLibrary")] = spriteLibrary;
    root[QStringLiteral("layers")] = layersArray;
    return root;
}

bool MainWindow::exportVisibleBaseImageToFile(const QString& filePath, QString* errorMessage) const
{
    if (filePath.trimmed().isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Chemin d'export vide.");
        }
        return false;
    }

    const QImage rendered = renderVisibleBaseImage();
    if (rendered.save(filePath)) {
        if (errorMessage) {
            errorMessage->clear();
        }
        return true;
    }

    if (errorMessage) {
        *errorMessage = QStringLiteral("Impossible d'exporter l'image.");
    }
    return false;
}

bool MainWindow::exportArchiveToFile(const QString& filePath, QString* errorMessage) const
{
    return rpgmap_archive::saveToFile(filePath, buildArchiveDocument(), errorMessage);
}

bool MainWindow::applyArchiveDocument(const QJsonObject& archive, QString* errorMessage)
{
    rpgmap_archive::Metadata metadata;
    if (!rpgmap_archive::extractMetadata(archive, &metadata, errorMessage)) {
        return false;
    }

    if (metadata.mapWidthPx != m_mapWidthPx || metadata.mapHeightPx != m_mapHeightPx
        || metadata.scaleMeters != m_scaleMeters || metadata.scalePixels != m_scalePixels) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("La géométrie du projet importé ne correspond pas au projet actuellement ouvert.");
        }
        return false;
    }

    if (m_projectDisplayName.trimmed().isEmpty()) {
        m_projectDisplayName = metadata.projectName;
    }
    m_objectSelectionTool.clear();
    layer_manager.clearAllLayers();
    updateLayerDisplay();
    update();

    const QJsonArray spriteLibrary = archive.value(QStringLiteral("spriteLibrary")).toArray();
    QVector<QImage> spritesToSync;
    spritesToSync.reserve(spriteLibrary.size());
    for (const QJsonValue& spriteValue : spriteLibrary) {
        const QImage spriteImage = decodeImageFromBase64Png(spriteValue.toString());
        if (spriteImage.isNull()) {
            continue;
        }
        if (sprites.addSpriteImage(spriteImage, true)) {
            spritesToSync.append(spriteImage);
        }
    }
    reloadSpriteWindow();
    if (!spritesToSync.isEmpty()) {
        sendProjectSpritesSync(spritesToSync);
    }

    struct ArchiveLayerRestoreEntry {
        QJsonObject json;
        int stackIndex = 0;
        int originalIndex = 0;
    };

    QVector<ArchiveLayerRestoreEntry> layerEntries;
    const QJsonArray layersArray = archive.value(QStringLiteral("layers")).toArray();
    layerEntries.reserve(layersArray.size());
    for (int i = 0; i < layersArray.size(); ++i) {
        const QJsonObject layerObject = layersArray.at(i).toObject();
        ArchiveLayerRestoreEntry entry;
        entry.json = layerObject;
        entry.stackIndex = layerObject.value(QStringLiteral("stackIndex")).toInt(i);
        entry.originalIndex = i;
        layerEntries.append(entry);
    }

    std::sort(layerEntries.begin(), layerEntries.end(), [](const ArchiveLayerRestoreEntry& lhs,
                                                           const ArchiveLayerRestoreEntry& rhs) {
        if (lhs.stackIndex != rhs.stackIndex) {
            return lhs.stackIndex < rhs.stackIndex;
        }
        return lhs.originalIndex < rhs.originalIndex;
    });

    for (const ArchiveLayerRestoreEntry& entry : std::as_const(layerEntries)) {
        const QJsonObject layerObject = entry.json;
        const int layerId = layerObject.value(QStringLiteral("id")).toInt(-1);
        const QString layerName = layerObject.value(QStringLiteral("name")).toString();
        const LayerType layerType = stringToLayerType(layerObject.value(QStringLiteral("type")).toString());
        if (layerId < 0 || layerType == LayerType::unknown) {
            continue;
        }

        Layer* createdLayer = layer_manager.createLayerWithId(layerType, layerId, layerName, m_mapWidthPx, m_mapHeightPx);
        if (!createdLayer) {
            continue;
        }

        sendMsgLayerCreationSuppr(QStringLiteral("create"), layerId, createdLayer->getName(), layerType);

        const QPoint layerOffset(layerObject.value(QStringLiteral("offsetX")).toInt(),
                                 layerObject.value(QStringLiteral("offsetY")).toInt());
        createdLayer->setOffset(layerOffset);
        if (!layerOffset.isNull()) {
            sendMsgLayerOffset(layerId, layerOffset.x(), layerOffset.y());
        }

        const bool visible = layerObject.value(QStringLiteral("visible")).toBool(true);
        if (createdLayer->isVisible() != visible) {
            layer_manager.toggleLayerVisibility(layerId);
        }
        sendLayerVisibility(layerId, visible);

        if (auto* pixelLayer = dynamic_cast<PixelLayer*>(createdLayer)) {
            const QImage image = decodeImageFromBase64Png(layerObject.value(QStringLiteral("imagePngBase64")).toString());
            if (!image.isNull()) {
                pixelLayer->setImage(image.convertToFormat(QImage::Format_ARGB32));
                sendLayerBitmapReplace(layerId, pixelLayer->getImage());
            }
        } else if (auto* objectLayer = dynamic_cast<ObjectLayer*>(createdLayer)) {
            const QJsonArray objectsArray = layerObject.value(QStringLiteral("objects")).toArray();
            for (const QJsonValue& objectValue : objectsArray) {
                const QJsonObject objectJson = objectValue.toObject();
                const QImage spriteImage = decodeImageFromBase64Png(objectJson.value(QStringLiteral("spritePngBase64")).toString());
                if (spriteImage.isNull()) {
                    continue;
                }

                const QPoint layerPos(objectJson.value(QStringLiteral("x")).toInt(),
                                      objectJson.value(QStringLiteral("y")).toInt());
                const QString objectId = objectJson.value(QStringLiteral("objectId")).toString();
                objectLayer->placeSpriteImageAtLayerPos(spriteImage, layerPos, 5, objectId);
                sendSpritePlacementImage(layerId, spriteImage, layerPos + createdLayer->getOffset(), objectId);
            }
        }
    }

    if (layer_manager.getLayers().isEmpty()) {
        Layer* defaultLayer = layer_manager.createPixelLayer(QStringLiteral("Pixel Layer 0"), m_mapWidthPx, m_mapHeightPx);
        sendMsgLayerCreationSuppr(QStringLiteral("create"), defaultLayer->getId(), defaultLayer->getName(), defaultLayer->getType());
    }

    for (int expectedIndex = 0; expectedIndex < layerEntries.size(); ++expectedIndex) {
        const QJsonObject layerObject = layerEntries.at(expectedIndex).json;
        const int layerId = layerObject.value(QStringLiteral("id")).toInt(-1);
        if (layerId < 0) {
            continue;
        }

        const int currentIndex = layer_manager.getIdxLayer(layerId);
        if (currentIndex >= 0 && currentIndex != expectedIndex) {
            layer_manager.moveLayerToIdx(layerId, expectedIndex);
        }
        sendMsgLayerPriority(layerId, expectedIndex);
    }

    const int activeLayerId = archive.value(QStringLiteral("activeLayerId")).toInt(-1);
    if (layer_manager.getLayer(activeLayerId)) {
        layer_manager.setActiveLayer(activeLayerId);
    }

    updateLayerDisplay();

    const QRect visibleBounds = importedVisibleContentBounds();
    if (visibleBounds.isValid() && !visibleBounds.isNull()) {
        centerOn(visibleBounds.center());
    }

    refreshMinimap();
    update();
    repaint();
    return true;
}

void MainWindow::promptExportImage()
{
    QString defaultName = defaultProjectFileStem(m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName);
    QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Exporter l'image du projet"),
        defaultName + QStringLiteral(".png"),
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp)"));

    if (filePath.isEmpty()) {
        return;
    }

    QFileInfo info(filePath);
    if (info.suffix().isEmpty()) {
        filePath += QStringLiteral(".png");
    }

    QString errorMessage;
    if (exportVisibleBaseImageToFile(filePath, &errorMessage)) {
        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Image exportée avec succès."));
    } else {
        QMessageBox::warning(this,
                             QStringLiteral("Export"),
                             errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter l'image.") : errorMessage);
    }
}

void MainWindow::promptExportArchive()
{
    QString defaultName = defaultProjectFileStem(m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName);
    QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Exporter le projet"),
        defaultName + QStringLiteral(".rpgmap"),
        QStringLiteral("Projet RPG Map (*.rpgmap)"));

    if (filePath.isEmpty()) {
        return;
    }

    QString errorMessage;
    if (exportArchiveToFile(filePath, &errorMessage)) {
        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Projet exporté au format .rpgmap."));
    } else {
        QMessageBox::warning(this, QStringLiteral("Export"), errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter le projet.") : errorMessage);
    }
}
