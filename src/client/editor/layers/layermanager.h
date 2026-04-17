#ifndef LAYERMANAGER_H
#define LAYERMANAGER_H

#include <QVector>
#include <QHash>
#include <QString>
#include "editor/layers/layer.h"
#include "editor/layers/pixelLayer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/layerType.h"

class LayerManager {
public:
    LayerManager(int canvasWidth = 1500, int canvasHeight = 1500);
    ~LayerManager();

    // Créer des layers spécifiques (tous les arguments optionnels)
    PixelLayer* createPixelLayer(QString name = "", int w = -1, int h = -1);
    ObjectLayer* createObjectLayer(sprite_loader* loader = nullptr, QString name = "", int w = -1, int h = -1);

    // Créer avec ID imposé (rejeu historique réseau)
    Layer* createLayerWithId(LayerType layerType, int id, QString name = "", int w = -1, int h = -1);

    PixelLayer* createPixelLayerWithId(int id, QString name = "", int w = -1, int h = -1);
    ObjectLayer* createObjectLayerWithId(int id, sprite_loader* loader = nullptr, QString name = "", int w = -1, int h = -1);

    // Getters
    Layer* getLayer(int layerId) const { return layerMap.value(layerId, nullptr); }
    Layer* getActiveLayer() const { return activeLayer; }
    const QVector<Layer*>& getLayers() const { return layers; }
    int getIdxLayer(int layerId) const { return layers.indexOf(getLayer(layerId)); }

    // Setters
    void setDefaultSpriteLoader(sprite_loader* loader);
    void setActiveLayer(int layerId);
    void toggleLayerVisibility(int layerId);

    void renameLayer(int layerId, const QString& newName);

    // Priority
    void priorityLayerUp(int layerId);
    void priorityLayerDown(int layerId);
    void moveLayerToIdx(int layerId, int idx);

    // Offset de rendu par layer
    void setLayerOffset(int layerId, const QPoint& offset);
    void moveLayerOffset(int layerId, const QPoint& delta);
    void resetLayerOffset(int layerId);

    // Lock
    bool lockLayer(int layerId, int userId, const QString& username);
    bool unlockLayer(int layerId, int userId, bool force = false);

    void removeLayer(int layerId);
    void clearAllLayers();

private:
    QVector<Layer*>  layers; // vecteur avec tt les layers
    QHash<int, Layer*> layerMap; // hash avec (layerId, layer)


    int activeLayerId = -1;
    int nextLayerId   = 0;
    Layer* activeLayer = nullptr;

    sprite_loader* defaultSpriteLoader;
    bool ownsDefaultSpriteLoader = true;
    int m_canvasWidth = 1500;
    int m_canvasHeight = 1500;
};

#endif // LAYERMANAGER_H
