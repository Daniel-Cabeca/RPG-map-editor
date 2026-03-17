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
    LayerManager();
    ~LayerManager();

    // Créer des layers spécifiques (tous les arguments optionnels)
    PixelLayer* createPixelLayer(QString name = "", int w = 1500, int h = 1500);
    ObjectLayer* createObjectLayer(sprite_loader* loader = nullptr, QString name = "", int w = 1500, int h = 1500);

    // Créer avec ID imposé (rejeu historique réseau)
    Layer* createLayerWithId(LayerType layerType, int id, QString name = "", int w = 1500, int h = 1500);

    PixelLayer* createPixelLayerWithId(int id, QString name = "", int w = 1500, int h = 1500);
    ObjectLayer* createObjectLayerWithId(int id, sprite_loader* loader = nullptr, QString name = "", int w = 1500, int h = 1500);

    // Getters
    Layer* getLayer(int layerId);
    Layer* getActiveLayer() const { return activeLayer; }
    const QVector<Layer*>& getLayers() const { return layers; }

    // Setters
    void setDefaultSpriteLoader(sprite_loader* loader);
    void setActiveLayer(int layerId);
    void toggleLayerVisibility(int layerId);

    void removeLayer(int layerId);

private:
    QVector<Layer*>  layers;
    QHash<int, Layer*> layerMap;

    int activeLayerId = -1;
    int nextLayerId   = 0;
    Layer* activeLayer = nullptr;

    sprite_loader* defaultSpriteLoader;
    bool ownsDefaultSpriteLoader = true;
};

#endif // LAYERMANAGER_H
