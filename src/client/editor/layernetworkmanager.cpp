#include "layernetworkmanager.h"

//Helper Functions
QJsonObject LayerNetworkManager::makeUndoCommand(const QString& type, const QJsonObject& payload) const
{
    QJsonObject command;
    command["type"] = type;
    command["payload"] = payload;
    return command;
}
QString LayerNetworkManager::makeTxnId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void LayerNetworkManager::attachUndoMetadata(QJsonObject& payload, const QJsonArray& undoCommands) const
{
    payload["_txnId"] = m_currentUndoTxnId.isEmpty() ? makeTxnId() : m_currentUndoTxnId;
    if (!undoCommands.isEmpty()) {
        payload["_undo"] = undoCommands;
    }
}

QJsonArray LayerNetworkManager::buildRestoreCommandsForLayerSnapshot(const QJsonObject& layerSnapshot) const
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
        const QJsonArray objectsArray = layerSnapshot.value("objects").toArray();
        for (const QJsonValue& value : objectsArray) {
            const QJsonObject objectJson = value.toObject();
            QJsonObject payload;
            payload["layerId"] = QString::number(layerId);
            payload["spriteIndex"] = -1;
            payload["objectId"] = objectJson.value("objectId").toString();
            payload["x"] = objectJson.value("x").toInt();
            payload["y"] = objectJson.value("y").toInt();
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

//send functions
void LayerNetworkManager::sendMsgLayerPriority(int layerId, int newIndex, int oldIndex)
{
    if (!m_ws || !m_ws->isValid()) return;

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

void LayerNetworkManager::sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName, LayerType layerType, const QJsonObject& deletedLayerSnapshot)
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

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

void LayerNetworkManager::sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX, int oldOffsetY)
{
    if (!m_ws || !m_ws->isValid()) return;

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

void LayerNetworkManager::sendMsgLayerLock(int layerId)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    QJsonObject msg;
    msg["type"]    = "req.layer.lock";
    msg["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact)));
}

void LayerNetworkManager::sendMsgLayerUnlock(int layerId)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    QJsonObject msg;
    msg["type"]    = "req.layer.unlock";
    msg["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact)));
}

//receive functions
void LayerNetworkManager::receivedMsgLayer(const QString& type, const QVariantMap& payload, LayerManager layer_manager)
{
    // ---- Création ----
    if (type == "layer.create" || type == "evt.layer.created") {
        int layerId         = payload["layerId"].toString().toInt();
        QString name        = payload.value("name", "Layer " + QString::number(layerId)).toString();
        LayerType layerType = stringToLayerType(payload["layerType"].toString());

        if (layer_manager.getLayer(layerId)) return;

        layer_manager.createLayerWithId(layerType, layerId, name);
        emit markVisualStateDirty(true);
    }
    // ---- Suppression ----
    else if (type == "layer.delete" || type == "evt.layer.deleted") {
        int layerId = payload["layerId"].toString().toInt();

        if (!layer_manager.getLayer(layerId)) return;

        if (layerId == m_selectedObjectLayerId) clearObjectSelection();
        layer_manager.removeLayer(layerId);
        emit markVisualStateDirty(true);
    }
    // ---- Priorité ----
    else if (type == "layer.priority" || type == "evt.layer.priority") {
        int layerId  = payload["layerId"].toString().toInt();
        int newIndex = payload["newIndex"].toInt();

        if (!layer_manager.getLayer(layerId) || newIndex < 0) return;

        layer_manager.moveLayerToIdx(layerId, newIndex);
        emit markVisualStateDirty(true);
    }
    // ---- Offset ----
    else if (type == "layer.offset" || type == "evt.layer.offset") {
        int layerId = payload["layerId"].toString().toInt();
        int dx      = payload.value("dx", 0).toInt();
        int dy      = payload.value("dy", 0).toInt();

        if (!layer_manager.getLayer(layerId)) return;

        layer_manager.setLayerOffset(layerId, QPoint(dx, dy));
        emit markVisualStateDirty(false);
    }
    else if (type == "layer.visibility" || type == "evt.layer.visibility") {
        emit receiveLayerVisibility(payload);
    }
    else if (type == "layer.bitmap.replace" || type == "evt.layer.bitmap.replaced") {
        emit receiveLayerBitmapReplace(payload);
    }
    // ---- Verrou ----
    else if (type == "layer.lock" || type == "evt.layer.locked") {
        int layerId       = payload["layerId"].toString().toInt();
        int lockerUserId  = payload["userId"].toInt();
        QString lockerUsername = payload["username"].toString();

        if (layer_manager.lockLayer(layerId, lockerUserId, lockerUsername)) {
            emit markVisualStateDirty(true);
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
        emit markVisualStateDirty(true);
    }
}

