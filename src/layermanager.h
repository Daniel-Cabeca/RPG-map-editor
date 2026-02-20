#ifndef LAYERMANAGER_H
#define LAYERMANAGER_H

#include <QString>
#include <QImage>
#include <QMap>
#include <qlistwidget.h>
#include "couche.h"

class LayerManager{
public:
    LayerManager();
    ~LayerManager();

    //Getter, setter
    Couche* getLayer(int layerId);
    Couche* getActiveLayer() { return activeLayer; }
    void setActiveLayer(int layerId);

    int getNextLayerId() { return nextLayerId; }
    void setNextLayerId(int nextId) { nextLayerId = nextId; }
    const QList<Couche*>& getLayers() const { return layers; }


    void createLayer(QString name = "", int w = 1500, int h = 1500);
    void removeLayer(int layerId);

    void toggleLayerVisibility(int layerId);



private:
    QList<Couche*> layers;          // Maintient l'ordre des calques
    QMap<int, Couche*> layerMap;    // Accès rapide par ID
    Couche* activeLayer;
    int activeLayerId;
    int nextLayerId;
};

#endif // LAYERMANAGER_H
