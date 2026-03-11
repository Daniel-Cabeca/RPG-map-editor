#ifndef LAYERMANAGER_H
#define LAYERMANAGER_H

#include <QVector>
#include <QHash>
#include <QString>
#include "editor/layers/couche.h"

class LayerManager {
public:
    LayerManager();
    ~LayerManager();

    // Crée un nouveau layer avec un ID auto-incrémenté
    void createLayer(QString name = "", int w = 1500, int h = 1500);

    // Crée un layer avec un ID imposé (utilisé pour rejouer l'historique réseau)
    void createLayerWithId(int id, QString name = "", int w = 1500, int h = 1500);

    Couche* getLayer(int layerId);
    void removeLayer(int layerId);

    void setActiveLayer(int layerId);
    Couche* getActiveLayer() const { return activeLayer; }

    void toggleLayerVisibility(int layerId);

    const QVector<Couche*>& getLayers() const { return layers; }

private:
    QVector<Couche*>  layers;
    QHash<int, Couche*> layerMap;

    int activeLayerId = -1;
    int nextLayerId   = 0;
    Couche* activeLayer = nullptr;
};

#endif // LAYERMANAGER_H
