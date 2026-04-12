#ifndef LAYERNETWORKMANAGER_H
#define LAYERNETWORKMANAGER_H

#include "NetworkManager.h"
#include "layerType.h"
#include "layermanager.h"

class LayerNetworkManager : public NetworkManager {
    Q_OBJECT

public:
    explicit LayerNetworkManager(QObject *parent = nullptr);

    void sendLayerUpdate(int layerId, const QVariantMap &properties);

private:
    QString  m_currentUndoTxnId;
    QString makeTxnId() const;

    QJsonObject makeUndoCommand(const QString& type, const QJsonObject& payload) const;
    void attachUndoMetadata(QJsonObject &payload, const QJsonArray &undoCommands) const;

    QJsonArray buildRestoreCommandsForLayerSnapshot(const QJsonObject& layerSnapshot) const;


private slots:
    void sendMsgLayerPriority(int layerId, int newIndex, int oldIndex);
    void sendMsgLayerCreationSuppr(const QString &action, int layerId, const QString &layerName, LayerType layerType, const QJsonObject &deletedLayerSnapshot);
    void sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX, int oldOffsetY);
    void sendMsgLayerLock(int layerId);
    void sendMsgLayerUnlock(int layerId);

    void receivedMsgLayer(const QString& type, const QVariantMap& payload, LayerManager layer_manager);

signals:
    void markVisualStateDirty(bool layerPanelChanged);
    void clearObjectSelection(bool clearRectangle);
    void receiveLayerVisibility(const QVariantMap& rawPayload);
    void receiveLayerBitmapReplace(const QVariantMap& rawPayload);
};

#endif
