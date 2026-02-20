#include "layermanager.h"

LayerManager::LayerManager()
    : activeLayerId(-1), nextLayerId(0) {
    this->createLayer();
}

LayerManager::~LayerManager()
{
    qDeleteAll(layers);
    layers.clear();
    layerMap.clear();
}

void LayerManager::createLayer(QString name, int w, int h)
{
    if (name.isEmpty()) {
        name = "Layer " + QString::number(nextLayerId);
    }

    Couche* newLayer = new Couche(nextLayerId, name, w, h);

    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;
    activeLayer = newLayer;

    activeLayerId = nextLayerId;
    nextLayerId++;
}

Couche* LayerManager::getLayer(int layerId)
{
    return layerMap.value(layerId, nullptr);
}

void LayerManager::removeLayer(int layerId)
{
    Couche* layer = getLayer(layerId);
    if (!layer || layers.size()<=1) {return;}

    if (activeLayerId == layerId)
    {
        if (activeLayerId == layers[0]->getId()) // si le layers qu'on veut supprimer est le 1er layer dans layers
        {
            activeLayer = layers[1];
            activeLayerId = layers[1]->getId();
        }
        else
        {
        activeLayer = layers[0];
        activeLayerId = layers[0]->getId();
        }
    }
    layers.removeOne(layer);
    layerMap.remove(layerId);

    delete layer;
}

void LayerManager::setActiveLayer(int layerId) {
    Couche* layer = getLayer(layerId);
    if (layer) {
        activeLayer = layer;
        activeLayerId = layerId;
    }
}

void LayerManager::toggleLayerVisibility(int layerId)
{
    Couche* layer = getLayer(layerId);
    if(!layer) {return;}

    layer->toggleVisibility();
}
