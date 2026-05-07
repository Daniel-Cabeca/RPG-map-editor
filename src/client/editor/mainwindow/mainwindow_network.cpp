#include "editor/mainwindow.h"

#include "editor/layers/layer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/pixelLayer.h"
#include "editor/mainwindow/minimap.h"
#include "editor/mainwindow/mainwindow_helpers.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "ui_mainwindow.h"

#include <QAbstractSocket>
#include <QColor>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPen>
#include <QTimer>
#include <QWebSocket>

using namespace mainwindow_detail;

namespace {

QString brushShapeToPayload(StrokeShape shape)
{
    switch (shape) {
    case StrokeShape::Square:  return QStringLiteral("square");
    case StrokeShape::Diamond: return QStringLiteral("diamond");
    case StrokeShape::Round:
    default:                   return QStringLiteral("round");
    }
}

StrokeShape brushShapeFromPayload(const QString& shape)
{
    if (shape == QStringLiteral("square")) {
        return StrokeShape::Square;
    }
    if (shape == QStringLiteral("diamond")
        || shape == QStringLiteral("flat")
        || shape == QStringLiteral("line")) {
        return StrokeShape::Diamond;
    }
    return StrokeShape::Round;
}

} // namespace

bool MainWindow::ensureServerConnection() {
    if (m_ws && m_ws->state() == QAbstractSocket::ConnectedState) {
        return true;
    }

    onServerDisconnected();
    return false;
}

void MainWindow::onServerDisconnected() {
    // Si une demande d'undo était en attente, elle ne recevra plus de réponse.
    // On libère donc le verrou local pour éviter que l'éditeur reste bloqué.
    m_undoRequestInProgress = false;

    if (m_serverDisconnectHandled) {
        return;
    }
    m_serverDisconnectHandled = true;

    clearPendingPixelUndo();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;

    if (m_timerReseau) {
        m_timerReseau->stop();
    }

    QMessageBox::warning(this, QStringLiteral("Erreur"), QStringLiteral("Pas de connexion au serveur"));
    close();
}


// ============================================================================
// Sélecteur de sprites et helpers de conversion écran/carte
// ============================================================================

void MainWindow::sendLayerBitmapReplace(int layerId, const QImage& image, const QImage& previousImage)
{
    if (!ensureServerConnection() || image.isNull()) {
        return;
    }
    
    if (!canEditCurrentProject()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["imagePngBase64"] = encodeImageToBase64Png(image);

    QJsonArray undoCommands;
    if (!previousImage.isNull()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["imagePngBase64"] = encodeImageToBase64Png(previousImage);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), undoPayload));
    }
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.layer.bitmap.replace";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveLayerBitmapReplace(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("bitmap") && rawPayload.value("bitmap").canConvert<QVariantMap>()
        ? rawPayload.value("bitmap").toMap()
        : rawPayload;

    const int layerId = payload.value("layerId").toString().toInt();
    auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getLayer(layerId));
    if (!pixelLayer) {
        return;
    }

    const QImage image = decodeImageFromBase64Png(payload.value("imagePngBase64").toString());
    if (image.isNull()) {
        return;
    }

    pixelLayer->setImage(image.convertToFormat(QImage::Format_ARGB32));
    update();
    refreshMinimap();
}

void MainWindow::receiveLayerBitmapPatchReplace(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("patch") && rawPayload.value("patch").canConvert<QVariantMap>()
        ? rawPayload.value("patch").toMap()
        : rawPayload;

    const int layerId = payload.value("layerId").toString().toInt();
    auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getLayer(layerId));
    if (!pixelLayer) {
        return;
    }

    const QImage decodedPatch = decodeImageFromBase64Png(payload.value("imagePngBase64").toString());
    if (decodedPatch.isNull()) {
        return;
    }

    const QImage patchImage = decodedPatch.convertToFormat(QImage::Format_ARGB32);
    QRect targetRect(payload.value("x").toInt(),
                     payload.value("y").toInt(),
                     payload.value("width", patchImage.width()).toInt(),
                     payload.value("height", patchImage.height()).toInt());

    // Sécurité : si les dimensions envoyées ne correspondent pas exactement à
    // l'image décodée, l'image fait foi. Cela évite un accès hors limites si un
    // ancien client ou un payload incomplet arrive.
    if (targetRect.width() != patchImage.width() || targetRect.height() != patchImage.height()) {
        targetRect.setSize(patchImage.size());
    }

    QRect clippedTarget = targetRect.intersected(pixelLayer->getImage().rect());
    if (clippedTarget.isEmpty()) {
        return;
    }

    QImage imageToDraw = patchImage;
    if (clippedTarget != targetRect) {
        const QPoint sourceOffset = clippedTarget.topLeft() - targetRect.topLeft();
        imageToDraw = patchImage.copy(QRect(sourceOffset, clippedTarget.size()));
    }

    // CompositionMode_Source : on remplace vraiment les pixels, y compris les
    // pixels transparents. C'est indispensable pour annuler correctement la gomme.
    QPainter painter(&pixelLayer->getImage());
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(clippedTarget.topLeft(), imageToDraw);
    painter.end();

    const QRect worldRect = clippedTarget.translated(pixelLayer->getOffset());
    update(worldRectToScreenRect(worldRect, 2));
    refreshMinimap();
}

void MainWindow::sendLayerVisibility(int layerId, bool visible, int oldVisible)
{
    if (!ensureServerConnection()) {
        return;
    }

    if (!canEditCurrentProject()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["visible"] = visible;

    QJsonArray undoCommands;
    if (oldVisible != -1) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["visible"] = (oldVisible != 0);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.visibility"), undoPayload));
    }
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.layer.visibility";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveLayerVisibility(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("visibility") && rawPayload.value("visibility").canConvert<QVariantMap>()
        ? rawPayload.value("visibility").toMap()
        : rawPayload;

    const int layerId = payload.value("layerId").toString().toInt();
    Layer* layer = layer_manager.getLayer(layerId);
    if (!layer) {
        return;
    }

    const bool visible = payload.value("visible", true).toBool();
    if (layer->isVisible() != visible) {
        layer_manager.toggleLayerVisibility(layerId);
        updateLayerDisplay();
        update();
    }
}

void MainWindow::sendProjectSpritesSync(const QVector<QImage>& spritesToSync)
{
    if (!ensureServerConnection() || spritesToSync.isEmpty()) {
        return;
    }

    if (!canEditCurrentProject()) return;

    QJsonArray spritesArray;
    for (const QImage& spriteImage : spritesToSync) {
        const QString encoded = encodeImageToBase64Png(spriteImage);
        if (!encoded.isEmpty()) {
            spritesArray.append(encoded);
        }
    }

    if (spritesArray.isEmpty()) {
        return;
    }

    QJsonObject payload;
    payload["sprites"] = spritesArray;

    QJsonObject message;
    message["type"] = "req.project.sprites.sync";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveProjectSpritesSync(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("library") && rawPayload.value("library").canConvert<QVariantMap>()
        ? rawPayload.value("library").toMap()
        : rawPayload;

    const QVariantList spriteList = payload.value("sprites").toList();
    bool addedAny = false;
    for (const QVariant& spriteValue : spriteList) {
        const QImage spriteImage = decodeImageFromBase64Png(spriteValue.toString());
        if (!spriteImage.isNull()) {
            addedAny = sprites.addSpriteImage(spriteImage, true) || addedAny;
        }
    }

    if (addedAny) {
        reloadSpriteWindow();
    }
}

// ============================================================================
// Copier/coller et outils d'édition sur les couches objet
// ============================================================================

void MainWindow::sendPoints(const QVector<QPoint>& points, bool includePixelUndo) {
    if (!ensureServerConnection()) return;

    if (!canEditCurrentProject()) return;
    
    outil*  outil_actuel  = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();
    if (!outil_actuel || !activeLayer) return;

    QJsonArray pointsArray;
    for (const QPoint& p : points) {
        QJsonObject pointObj;
        pointObj["x"] = p.x();
        pointObj["y"] = p.y();
        pointsArray.append(pointObj);
    }

    QJsonObject colorObj;
    QJsonObject brushObj;
    brushObj["size"] = outil_actuel->getTailleCurseur();
    QString shapeStr = QStringLiteral("round");

    if (outilbrosse* b = dynamic_cast<outilbrosse*>(outil_actuel)) {
        brushObj["type"] = "brush";
        QColor c = b->getCouleur();
        colorObj["r"] = c.red();
        colorObj["g"] = c.green();
        colorObj["b"] = c.blue();
        colorObj["a"] = c.alphaF();
        shapeStr = brushShapeToPayload(b->getShape());
    } else if (outilgomme* e = dynamic_cast<outilgomme*>(outil_actuel)) {
        brushObj["type"] = "eraser";
        colorObj["r"] = 0; colorObj["g"] = 0; colorObj["b"] = 0; colorObj["a"] = 1.0;
        shapeStr = brushShapeToPayload(e->getShape());
    } else {
        return;
    }

    brushObj["shape"] = shapeStr;

    QJsonObject strokePayload;
    strokePayload["layerId"] = QString::number(activeLayer->getId());
    strokePayload["points"]  = pointsArray;
    strokePayload["color"]   = colorObj;
    strokePayload["brush"]   = brushObj;

    QJsonArray undoCommands;

    // Undo pixel optimisé : on n'envoie plus l'image complète du calque.
    // Seule la zone réellement touchée par le trait est encodée, ce qui évite
    // un gros PNG/base64 au moment du Ctrl+Z sur les grands projets.
    if (includePixelUndo
        && m_pendingPixelUndoLayerId == activeLayer->getId()
        && !m_pendingPixelUndoPatchImage.isNull()
        && !m_pendingPixelUndoPatchRect.isEmpty()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(activeLayer->getId());
        undoPayload["x"] = m_pendingPixelUndoPatchRect.x();
        undoPayload["y"] = m_pendingPixelUndoPatchRect.y();
        undoPayload["width"] = m_pendingPixelUndoPatchRect.width();
        undoPayload["height"] = m_pendingPixelUndoPatchRect.height();
        undoPayload["imagePngBase64"] = encodeImageToBase64Png(m_pendingPixelUndoPatchImage);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.bitmap.patch.replace"), undoPayload));
    }
    attachUndoMetadata(strokePayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.pixel.brush.stroke";
    fullMessage["payload"] = strokePayload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

// ===== RESEAU — RECEPTION =====

void MainWindow::receivePoints(const QVariantMap &rawPayload) {
    if (rawPayload.isEmpty()) return;

    QVariantMap strokeData = rawPayload;
    if (strokeData.contains("stroke") && strokeData["stroke"].canConvert<QVariantMap>()) {
        strokeData = strokeData["stroke"].toMap();
    }

    if (strokeData.isEmpty()) return;

    int targetLayerId = strokeData["layerId"].toString().toInt();
    Layer* targetLayer = layer_manager.getLayer(targetLayerId);
    if (!targetLayer) return;

    QVariantMap colorMap = strokeData["color"].toMap();
    QColor brushColor(
        colorMap["r"].toInt(),
        colorMap["g"].toInt(),
        colorMap["b"].toInt()
    );
    double alpha = qBound(0.0, colorMap.value("a", 1.0).toDouble(), 1.0);
    brushColor.setAlphaF(alpha);

    QVariantMap brushMap  = strokeData["brush"].toMap();
    QString brushType     = brushMap["type"].toString();
    int brushSize         = qMax(1, static_cast<int>(brushMap.value("size", 1.0).toDouble()));
    QString shapeStr      = brushMap.value("shape", QString("round")).toString();
    const StrokeShape strokeShape = brushShapeFromPayload(shapeStr);

    const QVariantList pointsList = strokeData["points"].toList();
    if (pointsList.isEmpty()) return;

    QPen pen(brushColor);
    pen.setWidth(brushSize);
    pen.setJoinStyle(Qt::RoundJoin);
    if (strokeShape == StrokeShape::Square) {
        pen.setCapStyle(Qt::SquareCap);
    } else {
        pen.setCapStyle(Qt::RoundCap);
    }

    bool hasPrev = false;
    QPoint prev;

    for (const QVariant& ptVar : pointsList) {
        QVariantMap ptMap = ptVar.toMap();
        QPoint p(ptMap["x"].toInt(), ptMap["y"].toInt());
        QPoint p0 = hasPrev ? prev : p;

        if (brushType == "eraser") {
            targetLayer->supprimer(p0, p, static_cast<float>(brushSize), strokeShape);
        } else {
            targetLayer->dessiner(p0, p, pen, strokeShape);
        }

        prev = p;
        hasPrev = true;
    }

    markVisualStateDirty(false);
}

// ============================================================================
// Réception et dispatch des messages réseau
// ============================================================================

void MainWindow::markVisualStateDirty(bool layerPanelChanged)
{
    if (m_isReplayingHistory) {
        m_pendingCanvasRefresh = true;
        if (layerPanelChanged) {
            m_pendingLayerPanelRefresh = true;
        }
        return;
    }

    if (layerPanelChanged) {
        updateLayerDisplay();
    }

    update();
    refreshMinimap();
}

void MainWindow::applyIncomingEvent(const QVariantMap& data)
{
    QString type = data.value("type").toString();
    QVariantMap payload = data.value("payload").toMap();

    // ---- Strokes en temps réel (depuis un autre client) ----
    if (type == "evt.pixel.stroke.applied") {
        receivePoints(payload);
    }
    // ---- Historique au join : strokes sauvegardés en DB ----
    else if (type == "pixel.brush.stroke") {
        receivePoints(payload);
    }
    else if (type == "object.sprite.place" || type == "evt.object.sprite.placed") {
        QVariantMap enrichedPayload = payload;
        const qulonglong serverSeq = data.value("serverSeq").toULongLong();
        if (enrichedPayload.contains("sprite") && enrichedPayload["sprite"].canConvert<QVariantMap>()) {
            QVariantMap spriteMap = enrichedPayload["sprite"].toMap();
            if (!spriteMap.contains("serverSeq") && serverSeq > 0) {
                spriteMap["serverSeq"] = static_cast<qulonglong>(serverSeq);
            }
            enrichedPayload["sprite"] = spriteMap;
        } else if (!enrichedPayload.contains("serverSeq") && serverSeq > 0) {
            enrichedPayload["serverSeq"] = static_cast<qulonglong>(serverSeq);
        }
        receiveSpritePlacement(enrichedPayload);
    }
    else if (type == "object.selection.move" || type == "evt.object.selection.moved") {
        receiveObjectMove(payload);
    }
    else if (type == "object.selection.delete" || type == "evt.object.selection.deleted") {
        receiveObjectDelete(payload);
    }
    else if (type == "project.sprites.sync" || type == "evt.project.sprites.synced") {
        receiveProjectSpritesSync(payload);
    }
    else if (type == "object.selection.rotate" || type == "evt.object.selection.rotated") {
        receiveObjectRotation(payload);
    }
    else if (type == "object.selection.scale" || type == "evt.object.selection.scaled") {
        receiveObjectScale(payload);
    }
    // Les messages liés aux couches sont délégués à un handler dédié afin
    // de centraliser la logique create/delete/priority/offset/lock.
    else if (type.startsWith("layer.") || type.startsWith("evt.layer.")) {
        receivedMsgLayer(type, payload);
    }
    // Gere tous les messages liés au chat
    else if(type.startsWith("chat.") || type.startsWith("evt.chat.")){
        receivedMsgChat(type,payload);
    }
}

void MainWindow::loadProjectHistory(const QJsonArray& history)
{
    if (history.isEmpty()) {
        return;
    }

    m_isReplayingHistory = true;
    m_pendingCanvasRefresh = false;
    m_pendingLayerPanelRefresh = false;

    setUpdatesEnabled(false);

    for (const QJsonValue& value : history) {
        if (!value.isObject()) {
            continue;
        }

        applyIncomingEvent(value.toObject().toVariantMap());
    }

    setUpdatesEnabled(true);

    m_isReplayingHistory = false;

    if (m_pendingLayerPanelRefresh) {
        updateLayerDisplay();
    }

    if (m_pendingCanvasRefresh) {
        update();
        refreshMinimap();
    }
}

void MainWindow::onTextMessageReceived(const QString &message) {
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (!doc.isObject()) return;

    const QVariantMap data = doc.toVariant().toMap();
    const QString type = data.value("type").toString();
    const QVariantMap payload = data.value("payload").toMap();

    // Réponse du serveur à une demande Ctrl+Z.
    // On déverrouille ici le client pour éviter d'empiler plusieurs undo ou
    // de laisser des anciennes demandes annuler des nouveaux traits.
    if (type == QStringLiteral("res.project.undo")) {
        finishUndoRequest(QStringLiteral("Annulation terminée."));
        return;
    }

    if (type == QStringLiteral("err.project.undo")) {
        const QString statusMessage = payload.value("message",
            QStringLiteral("Impossible d'annuler la dernière action.")).toString();
        finishUndoRequest(statusMessage);
        return;
    }

    // Certains refus serveur passent par err.operation_failed, par exemple si
    // l'utilisateur n'a plus le droit d'éditer ou si le projet courant est vide.
    if (m_undoRequestInProgress && type == QStringLiteral("err.operation_failed")) {
        const QString statusMessage = payload.value("message",
            QStringLiteral("Impossible d'annuler pour le moment.")).toString();
        finishUndoRequest(statusMessage);
        return;
    }

    applyIncomingEvent(data);
}

//====================================================
// MESSAGE ENTRANT : Layer
//====================================================

void MainWindow::receivedMsgLayer(const QString& type, const QVariantMap& payload)
{
    // ---- Création ----
    if (type == "layer.create" || type == "evt.layer.created") {
        int layerId         = payload["layerId"].toString().toInt();
        QString name        = payload.value("name", "Layer " + QString::number(layerId)).toString();
        LayerType layerType = stringToLayerType(payload["layerType"].toString());

        if (layer_manager.getLayer(layerId)) return;

        layer_manager.createLayerWithId(layerType, layerId, name);
        markVisualStateDirty(true);
    }
    // ---- Suppression ----
    else if (type == "layer.delete" || type == "evt.layer.deleted") {
        int layerId = payload["layerId"].toString().toInt();

        if (!layer_manager.getLayer(layerId)) return;

        if (layerId == m_objectSelectionTool.selectedLayerId()) m_objectSelectionTool.clear();
        layer_manager.removeLayer(layerId);
        markVisualStateDirty(true);
    }
    // ---- Priorité ----
    else if (type == "layer.priority" || type == "evt.layer.priority") {
        int layerId  = payload["layerId"].toString().toInt();
        int newIndex = payload["newIndex"].toInt();

        if (!layer_manager.getLayer(layerId) || newIndex < 0) return;

        layer_manager.moveLayerToIdx(layerId, newIndex);
        markVisualStateDirty(true);
    }
    // ---- Offset ----
    else if (type == "layer.offset" || type == "evt.layer.offset") {
        int layerId = payload["layerId"].toString().toInt();
        int dx      = payload.value("dx", 0).toInt();
        int dy      = payload.value("dy", 0).toInt();

        if (!layer_manager.getLayer(layerId)) return;

        layer_manager.setLayerOffset(layerId, QPoint(dx, dy));
        markVisualStateDirty(false);
    }
    else if (type == "layer.visibility" || type == "evt.layer.visibility") {
        receiveLayerVisibility(payload);
    }
    else if (type == "layer.bitmap.patch.replace" || type == "evt.layer.bitmap.patch.replaced") {
        receiveLayerBitmapPatchReplace(payload);
    }
    else if (type == "layer.bitmap.replace" || type == "evt.layer.bitmap.replaced") {
        receiveLayerBitmapReplace(payload);
    }
    // ---- Verrou ----
    else if (type == "layer.lock" || type == "evt.layer.locked") {
        int layerId       = payload["layerId"].toString().toInt();
        int lockerUserId  = payload["userId"].toInt();
        QString lockerUsername = payload["username"].toString();

        if (layer_manager.lockLayer(layerId, lockerUserId, lockerUsername)) {
            markVisualStateDirty(true);
            // Si c'est moi qui viens de verrouiller, confirmer dans la statusbar
            if (lockerUserId == m_myUserId && ui->statusbar) {
                ui->statusbar->showMessage(
                    QStringLiteral("🔒 Couche verrouillée par vous"), 2000);
            }
        }
    }
    // ---- Déverrou ----
    else if (type == "layer.unlock" || type == "evt.layer.unlocked") {
        int layerId      = payload["layerId"].toString().toInt();
        int unlockerUserId = payload["userId"].toInt();
        bool force       = payload.value("forceUnlock", false).toBool();

        layer_manager.unlockLayer(layerId, unlockerUserId, force);
        markVisualStateDirty(true);
    }
    // ---- Rename ----
    else if (type == "layer.rename" || type == "evt.layer.renamed") {
        int layerId = payload["layerId"].toString().toInt();
        QString newName = payload.value("name").toString();
        layer_manager.renameLayer(layerId, newName);

        markVisualStateDirty(true);
    }
}

// ============================================================================
// Envoi des actions - création ou suppression - liées aux couches vers le serveur
// ============================================================================

void MainWindow::refreshMinimap() {
    if (m_minimap) {
        m_minimap->update();
    }
}

void MainWindow::envoyerTraitEnCours() {
    if (m_pointsTraitCourant.size() < 2) return;

    // On envoie un segment intermédiaire puis on conserve uniquement le dernier
    // point pour que le paquet suivant reste continu visuellement.
    sendPoints(m_pointsTraitCourant, false);
    m_hasSentChunkDuringCurrentStroke = true;

    QPoint last = m_pointsTraitCourant.last();
    m_pointsTraitCourant.clear();
    m_pointsTraitCourant.append(last);

    refreshMinimap();
}

void MainWindow::setWs(QWebSocket *ws) {
    // Rebranche proprement les slots réseau lorsqu'on change de WebSocket.
    if (m_ws == ws) return;
    if (m_ws) m_ws->disconnect(this);
    m_ws = ws;
    m_serverDisconnectHandled = false;
    if (m_ws) {
        connect(m_ws, &QWebSocket::textMessageReceived,
                this, &MainWindow::onTextMessageReceived,
                Qt::UniqueConnection);
        connect(m_ws, &QWebSocket::disconnected,
                this, &MainWindow::onServerDisconnected,
                Qt::UniqueConnection);
        // Attends que la connexion soit établie avant de construire l'historique du chat.
        if (m_ws->state() == QAbstractSocket::ConnectedState) {
            ReqChatHistory();
        } else {
            connect(m_ws, &QWebSocket::connected, this, &MainWindow::ReqChatHistory);
        }
    }
}

// ============================================================================
// Envoi de Messages sur le chat et affichage
// ============================================================================

void MainWindow::sendChatMessage(const QString &text){
    if(!ensureServerConnection()) return;
    int projectId = m_projectId;
    // Construction du payload
    
    QJsonObject payload;
    payload["message"] = text;
    payload["projectId"] = projectId;

    QJsonObject fullMessage;
    fullMessage["type"] = "req.chat.message.send";
    fullMessage["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

void MainWindow::ReqChatHistory(){
    if(!ensureServerConnection()) return;
    int projectId = m_projectId;
    QJsonObject payload;
    payload["projectId"] = projectId;
    QJsonObject fullMessage;
    fullMessage["type"] = "req.chat.message.show";
    fullMessage["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

// Affiche tout l'historique de messages
void MainWindow::showChatMessage(const QVariantMap& payload){
    if (!m_chat) return;

    m_chat->clearMessages(); // On vide avant de remplir

    QVariantList messages = payload.value("contents").toList();

    for (const QVariant& v : messages) {
        QVariantMap m = v.toMap();

        if (m.value("isNotification").toBool()) {
            m_chat->addNotification(
                m.value("content").toString(),
                m.value("time").toString()
            );
        } else {
            m_chat->addMessage(
                m.value("username").toString(),
                m.value("content").toString(),
                m.value("time").toString()
            );
        }
    }
}

// ============================================================================
// Message entrant: Chat
// ============================================================================

void MainWindow::receivedMsgChat(const QString& type, const QVariantMap& payload){
    if (type == "evt.chat.message"){
        if (!m_chat) return;

        if (payload.value("isNotification").toBool()) {
            m_chat->addNotification(
                payload.value("message", payload.value("content")).toString(),
                payload.value("time").toString()
            );
        } else {
            m_chat->addMessage(
                payload.value("user", payload.value("username")).toString(),
                payload.value("message", payload.value("content")).toString(),
                payload.value("time").toString()
            );
        }
    }
    //
    else if (type == "chat.message.shown"){
        // Affiche tout l'historique de messages
        showChatMessage(payload);
    }
}