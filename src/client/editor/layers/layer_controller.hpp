/*
communique avec LayerManager et LayerNetwork.
Il est sense reprendre les informations des couches locales de LayerManager et les transmettre au serveur et vice versa.
*/

/* Cypi, pour les utiliser dans mainwindow, il faut initialiser dans mainwindow (voir screen discord) et puis tu dois juste faire des connect pour intercepter les signaux de layer_network et reeuriliser les methodes de layer_controller*/
#ifndef LAYERCONTROLLER_HPP
#define LAYERCONTROLLER_HPP

#include <QObject>
#include <QPoint>
#include <QString>

#include "editor/layers/layermanager.h"
#include "editor/layers/layerType.h"
#include "editor/layers/layer_network.hpp"

class LayerController : public QObject {
    Q_OBJECT

signals:
    void layersChanged();
    void activeLayerChanged(int layerId);
    void layerLockWarningRequested(const QString& username);
    void bitmapLayerChanged(int layerId);



private:
    LayerManager& m_layerManager;
    LayerNetwork* m_network = nullptr;
    int m_myUserId = -1;
    int m_mapWidth = 1;
    int m_mapHeight = 1;
    sprite_loader* m_sprites = nullptr;

public:
    LayerController(LayerManager& layerManager, sprite_loader* sprites, int mapWidth, int mapHeight, QObject* parent = nullptr);

    void setNetwork(LayerNetwork* network);
    void setMyUserId(int userId);

    Layer* activeLayer() const;
    Layer* layerById(int layerId) const;

    bool addPixelLayer(const QString& name = QString());
    bool addObjectLayer(const QString& name = QString());
    bool removeLayer(int layerId);
    bool selectLayer(int layerId);
    bool renameLayer(int layerId, const QString& newName);
    bool setLayerVisibility(int layerId, bool visible);
    bool moveLayerUp(int layerId);
    bool moveLayerDown(int layerId);
    bool setLayerOffset(int layerId, const QPoint& offset);
    bool resetLayerOffset(int layerId);
    bool lockLayer(int layerId);
    bool unlockLayer(int layerId);



    // reagir aux signaux envoyes par LayerNetwork
    void onLayerCreatedReceived(int layerId, QString name, LayerType type);
    void onLayerDeletedReceived(int layerId);
    void onLayerRenamedReceived(int layerId, QString newName);
    void onLayerPriorityReceived(int layerId, int newIndex);
    void onLayerOffsetReceived(int layerId, int dx, int dy);
    void onLayerLockedReceived(int layerId, int userId, QString username);
    void onLayerUnlockedReceived(int layerId, int userId, bool forceUnlock);
    void onLayerVisibilityReceived(int layerId, bool visible);
};


#endif