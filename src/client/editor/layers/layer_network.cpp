#include "layer_network.hpp"

#include <QJsonDocument>
#include <QJsonArray>

//helper

bool LayerNetwork::ensureServerConnection() {
    if (m_webSocket && m_webSocket->state() == QAbstractSocket::ConnectedState) {
        return true;
    }

    onServerDisconnected();
    return false;
}

void LayerNetwork::onServerDisconnected() {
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

LayerNetwork::LayerNetwork(QWebSocket* ws, QObject* parent = nullptr): m_webSocket(ws), QObject(parent){}

// // ============================================================================
// // Envoi générique des requêtes au serveur
// // ============================================================================

// void LayerNetwork::sendRequest(const QString& type, const QJsonObject& payload)
// {
    

// // Construit l'enveloppe JSON commune à toutes les requêtes client -> serveur
//     QJsonObject root;
//     root["type"] = type;
//     root["payload"] = payload;
//     root["requestId"] = 1; // requestId n'est pas encore vraiment exploité côté client

//     // Sérialise la requête puis l'envoie sous forme de texte via le WebSocket
//     QJsonDocument doc(root);
//     m_webSocket->sendTextMessage(doc.toJson(QJsonDocument::Compact));
// }



// void LayerNetwork::sendRequest(const QString& type, const QJsonObject& payload)
// {
//     if (!m_ws || !m_ws->isValid()) {
//         emit networkError("WebSocket invalide");
//         return;
//     }

//     QJsonObject root;
//     root["type"] = type;
//     root["payload"] = payload;

//     QJsonDocument doc(root);
//     m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));
// }
// // ============================================================================
// // Envoi des actions - création ou suppression - liées aux couches vers le serveur
// // ============================================================================

// void LayerNetwork::sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName, LayerType layerType, const QJsonObject& deletedLayerSnapshot)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) {      //ensureServerConnection();
//         return;
//     }

//     if (action == "create") {
//         QJsonObject layerPayload;
//         layerPayload["layerId"]   = QString::number(layerId);
//         layerPayload["name"]      = layerName;
//         layerPayload["layerType"] = layerTypeToString(layerType);

//         QJsonArray undoCommands;
//         QJsonObject undoPayload;
//         undoPayload["layerId"] = QString::number(layerId);
//         undoCommands.append(makeUndoCommand(QStringLiteral("layer.delete"), undoPayload));
//         attachUndoMetadata(layerPayload, undoCommands);

//         QJsonObject fullMessage;
//         fullMessage["type"]    = "req.layer.create";
//         fullMessage["payload"] = layerPayload;

//         QJsonDocument doc(fullMessage);
//         m_webSocket->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

//         qDebug() << "Layer create message sent: layerId=" << layerId
//                  << "layerType=" << layerTypeToString(layerType);

//     } else if (action == "delete") {
//         QJsonObject layerPayload;
//         layerPayload["layerId"] = QString::number(layerId);
//         attachUndoMetadata(layerPayload, buildRestoreCommandsForLayerSnapshot(deletedLayerSnapshot));

//         QJsonObject fullMessage;
//         fullMessage["type"]    = "req.layer.delete";
//         fullMessage["payload"] = layerPayload;

//         QJsonDocument doc(fullMessage);
//         m_webSocket->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

//         qDebug() << "Layer delete message sent: layerId=" << layerId;
//     }
// }
// //====================================================
// // ENVOI AU SERVEUR : Changement de priorité d'un layer
// //====================================================
// void LayerNetwork::sendMsgLayerPriority(int layerId, int newIndex, int oldIndex)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) return;

//     QJsonObject layerPayload;
//     layerPayload["layerId"]  = QString::number(layerId);
//     layerPayload["newIndex"] = newIndex;

//     QJsonArray undoCommands;
//     if (oldIndex >= 0) {
//         QJsonObject undoPayload;
//         undoPayload["layerId"] = QString::number(layerId);
//         undoPayload["newIndex"] = oldIndex;
//         undoCommands.append(makeUndoCommand(QStringLiteral("layer.priority"), undoPayload));
//     }
//     attachUndoMetadata(layerPayload, undoCommands);

//     QJsonObject fullMessage;
//     fullMessage["type"]    = "req.layer.priority";
//     fullMessage["payload"] = layerPayload;

//     QJsonDocument doc(fullMessage);
//     m_webSocket->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

//     qDebug() << "Layer move message sent: layerId=" << layerId << "newIndex=" << newIndex;
// }

// //====================================================
// // ENVOI AU SERVEUR : décalage d'un layer
// //====================================================
// void LayerNetwork::sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX, int oldOffsetY)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) return;

//     QJsonObject layerPayload;
//     layerPayload["layerId"] = QString::number(layerId);
//     layerPayload["dx"]      = offsetX;
//     layerPayload["dy"]      = offsetY;

//     QJsonArray undoCommands;
//     if (oldOffsetX != std::numeric_limits<int>::min() && oldOffsetY != std::numeric_limits<int>::min()) {
//         QJsonObject undoPayload;
//         undoPayload["layerId"] = QString::number(layerId);
//         undoPayload["dx"] = oldOffsetX;
//         undoPayload["dy"] = oldOffsetY;
//         undoCommands.append(makeUndoCommand(QStringLiteral("layer.offset"), undoPayload));
//     }
//     attachUndoMetadata(layerPayload, undoCommands);

//     QJsonObject fullMessage;
//     fullMessage["type"]    = "req.layer.offset";
//     fullMessage["payload"] = layerPayload;

//     QJsonDocument doc(fullMessage);
//     m_webSocket->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

//     qDebug() << "Layer offset message sent: layerId=" << layerId
//              << "dx=" << offsetX << "dy=" << offsetY;
// }

// //====================================================
// // ENVOI AU SERVEUR : verrouillage d'un layer
// //====================================================
// void LayerNetwork::sendMsgLayerLock(int layerId)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) return;

//     QJsonObject payload;
//     payload["layerId"] = QString::number(layerId);

//     QJsonObject fullMessage;
//     fullMessage["type"]    = "req.layer.lock";
//     fullMessage["payload"] = payload;

//     m_webSocket->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
// }

// void LayerNetwork::sendMsgLayerUnlock(int layerId)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) return;

//     QJsonObject payload;
//     payload["layerId"] = QString::number(layerId);

//     QJsonObject fullMessage;
//     fullMessage["type"]    = "req.layer.unlock";
//     fullMessage["payload"] = payload;

//     m_webSocket->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
// }

// //====================================================
// // ENVOI AU SERVEUR : renommage d'un layer
// //====================================================
// void LayerNetwork::sendMsgLayerRename(int layerId, const QString& newName)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) return;
 
//     QJsonObject layerPayload;
//     layerPayload["layerId"] = QString::number(layerId);
//     layerPayload["name"]    = newName;
 
//     QJsonObject fullMessage;
//     fullMessage["type"]    = "req.layer.rename";
//     fullMessage["payload"] = layerPayload;
 
//     QJsonDocument doc(fullMessage);
//     m_webSocket->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));
 
//     qDebug() << "Layer rename message sent: layerId=" << layerId << "name=" << newName;
// }


// void LayerNetwork::sendLayerBitmapReplace(int layerId, const QImage& image, const QImage& previousImage)
// {
//     if (!m_webSocket || !m_webSocket->isValid() || image.isNull()) {
//         return;
//     }

//     QJsonObject payload;
//     payload["layerId"] = QString::number(layerId);
//     payload["imagePngBase64"] = encodeImageToBase64Png(image);

//     QJsonArray undoCommands;
//     if (!previousImage.isNull()) {
//         QJsonObject undoPayload;
//         undoPayload["layerId"] = QString::number(layerId);
//         undoPayload["imagePngBase64"] = encodeImageToBase64Png(previousImage);
//         undoCommands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), undoPayload));
//     }
//     attachUndoMetadata(payload, undoCommands);

//     QJsonObject message;
//     message["type"] = "req.layer.bitmap.replace";
//     message["payload"] = payload;
//     m_webSocket->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
// }

// void LayerNetwork::receiveLayerBitmapReplace(const QVariantMap& rawPayload)
// {
//     const QVariantMap payload = rawPayload.contains("bitmap") && rawPayload.value("bitmap").canConvert<QVariantMap>()
//         ? rawPayload.value("bitmap").toMap()
//         : rawPayload;

//     const int layerId = payload.value("layerId").toString().toInt();
//     auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getLayer(layerId));
//     if (!pixelLayer) {
//         return;
//     }

//     const QImage image = decodeImageFromBase64Png(payload.value("imagePngBase64").toString());
//     if (image.isNull()) {
//         return;
//     }

//     pixelLayer->setImage(image.convertToFormat(QImage::Format_ARGB32));
//     update();
//     refreshMinimap();
// }

// void LayerNetwork::sendLayerVisibility(int layerId, bool visible, int oldVisible)
// {
//     if (!m_webSocket || !m_webSocket->isValid()) {
//         return;
//     }

//     QJsonObject payload;
//     payload["layerId"] = QString::number(layerId);
//     payload["visible"] = visible;

//     QJsonArray undoCommands;
//     if (oldVisible != -1) {
//         QJsonObject undoPayload;
//         undoPayload["layerId"] = QString::number(layerId);
//         undoPayload["visible"] = (oldVisible != 0);
//         undoCommands.append(makeUndoCommand(QStringLiteral("layer.visibility"), undoPayload));
//     }
//     attachUndoMetadata(payload, undoCommands);

//     QJsonObject message;
//     message["type"] = "req.layer.visibility";
//     message["payload"] = payload;
//     m_webSocket->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
// }

// void LayerNetwork::receiveLayerVisibility(const QVariantMap& rawPayload)
// {
//     const QVariantMap payload = rawPayload.contains("visibility") && rawPayload.value("visibility").canConvert<QVariantMap>()
//         ? rawPayload.value("visibility").toMap()
//         : rawPayload;

//     const int layerId = payload.value("layerId").toString().toInt();
//     Layer* layer = layer_manager.getLayer(layerId);
//     if (!layer) {
//         return;
//     }

//     const bool visible = payload.value("visible", true).toBool();
//     if (layer->isVisible() != visible) {
//         layer_manager.toggleLayerVisibility(layerId);
//         updateLayerDisplay();
//         update();
//     }
// }




// //====================================================
// // MESSAGE ENTRANT : Layer
// //====================================================

// void LayerNetwork::receivedMsgLayer(const QString& type, const QVariantMap& payload)
// {
//     // ---- Création ----
//     if (type == "layer.create" || type == "evt.layer.created") {
//         int layerId         = payload["layerId"].toString().toInt();
//         QString name        = payload.value("name", "Layer " + QString::number(layerId)).toString();
//         LayerType layerType = stringToLayerType(payload["layerType"].toString());

//         if (layer_manager.getLayer(layerId)) return;

//         layer_manager.createLayerWithId(layerType, layerId, name);
//         markVisualStateDirty(true);
//     }
//     // ---- Suppression ----
//     else if (type == "layer.delete" || type == "evt.layer.deleted") {
//         int layerId = payload["layerId"].toString().toInt();

//         if (!layer_manager.getLayer(layerId)) return;

//         if (layerId == m_objectSelectionTool.selectedLayerId()) m_objectSelectionTool.clear();
//         layer_manager.removeLayer(layerId);
//         markVisualStateDirty(true);
//     }
//     // ---- Priorité ----
//     else if (type == "layer.priority" || type == "evt.layer.priority") {
//         int layerId  = payload["layerId"].toString().toInt();
//         int newIndex = payload["newIndex"].toInt();

//         if (!layer_manager.getLayer(layerId) || newIndex < 0) return;

//         layer_manager.moveLayerToIdx(layerId, newIndex);
//         markVisualStateDirty(true);
//     }
//     // ---- Offset ----
//     else if (type == "layer.offset" || type == "evt.layer.offset") {
//         int layerId = payload["layerId"].toString().toInt();
//         int dx      = payload.value("dx", 0).toInt();
//         int dy      = payload.value("dy", 0).toInt();

//         if (!layer_manager.getLayer(layerId)) return;

//         layer_manager.setLayerOffset(layerId, QPoint(dx, dy));
//         markVisualStateDirty(false);
//     }
//     else if (type == "layer.visibility" || type == "evt.layer.visibility") {
//         receiveLayerVisibility(payload);
//     }
//     else if (type == "layer.bitmap.replace" || type == "evt.layer.bitmap.replaced") {
//         receiveLayerBitmapReplace(payload);
//     }
//     // ---- Verrou ----
//     else if (type == "layer.lock" || type == "evt.layer.locked") {
//         int layerId       = payload["layerId"].toString().toInt();
//         int lockerUserId  = payload["userId"].toInt();
//         QString lockerUsername = payload["username"].toString();

//         if (layer_manager.lockLayer(layerId, lockerUserId, lockerUsername)) {
//             markVisualStateDirty(true);
//             // Si c'est moi qui viens de verrouiller, confirmer dans la statusbar
//             if (lockerUserId == m_myUserId && ui->statusbar) {
//                 ui->statusbar->showMessage(
//                     QStringLiteral("🔒 Couche verrouillée par vous"), 2000);
//             }
//         }
//     }
//     // ---- Déverrou ----
//     else if (type == "layer.unlock" || type == "evt.layer.unlocked") {
//         int layerId      = payload["layerId"].toString().toInt();
//         int unlockerUserId = payload["userId"].toInt();
//         bool force       = payload.value("forceUnlock", false).toBool();

//         layer_manager.unlockLayer(layerId, unlockerUserId, force);
//         markVisualStateDirty(true);
//     }
//     // ---- Rename ----
//     else if (type == "layer.rename" || type == "evt.layer.renamed") {
//         int layerId = payload["layerId"].toString().toInt();
//         QString newName = payload.value("name").toString();
//         layer_manager.renameLayer(layerId, newName);

//         markVisualStateDirty(true);
//     }
// }






//==================================================== ressembler +- a ca



// separer create et delete
void LayerNetwork::sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName, LayerType layerType){
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    if (action == "create") {
        payload["name"] = layerName;
        payload["layerType"] = layerTypeToString(layerType);
        sendRequest("req.layer.create", payload);
    } else if (action == "delete") {
        sendRequest("req.layer.delete", payload);
    }
}



void LayerNetwork::sendMsgLayerPriority(int layerId, int newIndex)
{
    //ensureServerConnection();
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["newIndex"] = newIndex;
    sendRequest("req.layer.priority", payload);
}

void LayerNetwork::sendMsgLayerOffset(int layerId, int offsetX, int offsetY)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["dx"] = offsetX;
    payload["dy"] = offsetY;
    sendRequest("req.layer.offset", payload);
}

void LayerNetwork::sendMsgLayerLock(int layerId)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    sendRequest("req.layer.lock", payload);
}

void LayerNetwork::sendMsgLayerUnlock(int layerId)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    sendRequest("req.layer.unlock", payload);
}

void LayerNetwork::sendMsgLayerRename(int layerId, const QString& newName)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["name"] = newName;
    sendRequest("req.layer.rename", payload);
}

void LayerNetwork::sendLayerVisibility(int layerId, bool visible)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["visible"] = visible;
    sendRequest("req.layer.visibility", payload);
}

void LayerNetwork::sendBitmapReplaceLayer(int layerId, const QString& imagePngBase64)
{
    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["imagePngBase64"] = imagePngBase64;
    sendRequest("req.layer.bitmap.replace", payload);
}

void LayerNetwork::receivedMsgLayer(const QString& type, const QVariantMap& payload)
{
    if (type == "layer.create" || type == "evt.layer.created") {
        const int layerId = payload.value("layerId").toString().toInt();
        const QString name = payload.value("name", "Layer " + QString::number(layerId)).toString();
        const LayerType layerType = stringToLayerType(payload.value("layerType").toString());
        emit layerCreatedReceived(layerId, name, layerType);
    }
    else if (type == "layer.delete" || type == "evt.layer.deleted") {
        emit layerDeletedReceived(payload.value("layerId").toString().toInt());
    }
    else if (type == "layer.priority" || type == "evt.layer.priority") {
        emit layerPriorityReceived(
            payload.value("layerId").toString().toInt(),
            payload.value("newIndex").toInt()
        );
    }
    else if (type == "layer.offset" || type == "evt.layer.offset") {
        emit layerOffsetReceived(
            payload.value("layerId").toString().toInt(),
            payload.value("dx", 0).toInt(),
            payload.value("dy", 0).toInt()
        );
    }
    else if (type == "layer.lock" || type == "evt.layer.locked") {
        emit layerLockedReceived(
            payload.value("layerId").toString().toInt(),
            payload.value("userId").toInt(),
            payload.value("username").toString()
        );
    }
    else if (type == "layer.unlock" || type == "evt.layer.unlocked") {
        emit layerUnlockedReceived(
            payload.value("layerId").toString().toInt(),
            payload.value("userId").toInt(),
            payload.value("forceUnlock", false).toBool()
        );
    }
    else if (type == "layer.rename" || type == "evt.layer.renamed") {
        emit layerRenamedReceived(
            payload.value("layerId").toString().toInt(),
            payload.value("name").toString()
        );
    }
    else if (type == "layer.visibility" || type == "evt.layer.visibility") {
        QVariantMap realPayload = payload;
        if (payload.contains("visibility") && payload.value("visibility").canConvert<QVariantMap>()) {
            realPayload = payload.value("visibility").toMap();
        }

        emit layerVisibilityReceived(
            realPayload.value("layerId").toString().toInt(),
            realPayload.value("visible", true).toBool()
        );
    }
    else if (type == "layer.bitmap.replace" || type == "evt.layer.bitmap.replaced") {
        QVariantMap realPayload = payload;
        if (payload.contains("bitmap") && payload.value("bitmap").canConvert<QVariantMap>()) {
            realPayload = payload.value("bitmap").toMap();
        }

        emit layerBitmapReplaceReceived(
            realPayload.value("layerId").toString().toInt(),
            realPayload.value("imagePngBase64").toString()
        );
    }
}