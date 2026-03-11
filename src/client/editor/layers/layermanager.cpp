#include "layermanager.h"

LayerManager::LayerManager()
    : activeLayerId(-1), nextLayerId(0)
{
    this->createLayer();
}

LayerManager::~LayerManager()
{
    qDeleteAll(layers);
    layers.clear();
    layerMap.clear();
}

// Création normale : ID auto-incrémenté
void LayerManager::createLayer(QString name, int w, int h)
{
    if (name.isEmpty()) {
        name = "Layer " + QString::number(nextLayerId);
    }

    Couche* newLayer = new Couche(nextLayerId, name, w, h);

    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;
    activeLayer   = newLayer;
    activeLayerId = nextLayerId;
    nextLayerId++;
}

// Création avec ID imposé : utilisé pour rejouer l'historique réseau au join
// et pour synchroniser un layer créé par un autre client en temps réel.
void LayerManager::createLayerWithId(int id, QString name, int w, int h)
{
    // Si ce layer existe déjà localement, on ne le recrée pas
    if (layerMap.contains(id)) return;

    if (name.isEmpty()) {
        name = "Layer " + QString::number(id);
    }

    Couche* newLayer = new Couche(id, name, w, h);

    layers.append(newLayer);
    layerMap[id] = newLayer;

    // Si c'est le premier layer créé (au join), on le rend actif
    if (!activeLayer) {
        activeLayer   = newLayer;
        activeLayerId = id;
    }

    // Garantit que nextLayerId reste toujours > tous les IDs existants
    // pour éviter les conflits si on crée ensuite un layer localement
    if (id >= nextLayerId) {
        nextLayerId = id + 1;
    }
}

Couche* LayerManager::getLayer(int layerId)
{
    return layerMap.value(layerId, nullptr);
}

void LayerManager::removeLayer(int layerId)
{
    Couche* layer = getLayer(layerId);
    if (!layer || layers.size() <= 1) return;

    if (activeLayerId == layerId) {
        if (activeLayerId == layers[0]->getId()) {
            activeLayer   = layers[1];
            activeLayerId = layers[1]->getId();
        } else {
            activeLayer   = layers[0];
            activeLayerId = layers[0]->getId();
        }
    }

    layers.removeOne(layer);
    layerMap.remove(layerId);
    delete layer;
}

void LayerManager::setActiveLayer(int layerId)
{
    Couche* layer = getLayer(layerId);
    if (layer) {
        activeLayer   = layer;
        activeLayerId = layerId;
    }
}

void LayerManager::toggleLayerVisibility(int layerId)
{
    Couche* layer = getLayer(layerId);
    if (!layer) return;
    layer->toggleVisibility();
}
