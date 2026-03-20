#include "layermanager.h"
#include <QtGlobal>

LayerManager::LayerManager(int canvasWidth, int canvasHeight)
    : activeLayerId(-1), nextLayerId(0), m_canvasWidth(qMax(1, canvasWidth)), m_canvasHeight(qMax(1, canvasHeight))
{
    defaultSpriteLoader = new sprite_loader();
    createPixelLayer();
}

LayerManager::~LayerManager()
{
    qDeleteAll(layers);
    layers.clear();
    layerMap.clear();

    if (ownsDefaultSpriteLoader && defaultSpriteLoader != nullptr) {
        delete defaultSpriteLoader;
    }
    defaultSpriteLoader = nullptr;
}

void LayerManager::setDefaultSpriteLoader(sprite_loader* loader)
{
    if (!loader || loader == defaultSpriteLoader) {
        return;
    }

    if (ownsDefaultSpriteLoader && defaultSpriteLoader != nullptr) {
        delete defaultSpriteLoader;
    }

    defaultSpriteLoader = loader;
    ownsDefaultSpriteLoader = false;
}

PixelLayer* LayerManager::createPixelLayer(QString name, int w, int h)
{
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;
    if (name.isEmpty()) {
        name = "Pixel Layer " + QString::number(nextLayerId);
    }

    PixelLayer* newLayer = new PixelLayer(nextLayerId, name, w, h);

    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;
    activeLayer   = newLayer;
    activeLayerId = nextLayerId;
    nextLayerId++;

    return newLayer;
}

ObjectLayer* LayerManager::createObjectLayer(sprite_loader* loader , QString name, int w, int h)
{
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;
    if (name.isEmpty()) {
        name = "Layer " + QString::number(nextLayerId);
    }

    sprite_loader* actualLoader = loader ? loader : defaultSpriteLoader;
    ObjectLayer* newLayer = new ObjectLayer(actualLoader, nextLayerId, name, w, h);

    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;
    activeLayer = newLayer;
    activeLayerId = nextLayerId;
    nextLayerId++;

    return newLayer;
}

// Création avec ID imposé : utilisé pour rejouer l'historique réseau au join
// et pour synchroniser un layer créé par un autre client en temps réel.
Layer* LayerManager::createLayerWithId(LayerType layerType, int id, QString name, int w, int h)
{
    if (layerType == LayerType::Pixel) {
        return createPixelLayerWithId(id, name, w, h);

    } else if (layerType == LayerType::Object) {
        return createObjectLayerWithId(id, nullptr, name, w, h);
    
    } else {
        return nullptr;
    }
}

PixelLayer* LayerManager::createPixelLayerWithId(int id, QString name, int w, int h)
{
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;
    // Si ce layer existe déjà localement, on ne le recrée pas
    if (layerMap.contains(id)) { return dynamic_cast<PixelLayer*>(layerMap[id]); }

    if (name.isEmpty()) { name = "Layer " + QString::number(id); }

    PixelLayer* newLayer = new PixelLayer(id, name, w, h);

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

    return newLayer;
}

ObjectLayer* LayerManager::createObjectLayerWithId(int id, sprite_loader* loader, QString name, int w, int h)
{
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;
    if (layerMap.contains(id)) {
        return dynamic_cast<ObjectLayer*>(layerMap[id]);
    }

    if (name.isEmpty()) {
        name = "Layer " + QString::number(id);
    }

    sprite_loader* actualLoader = loader ? loader : defaultSpriteLoader;
    ObjectLayer* newLayer = new ObjectLayer(actualLoader, id, name, w, h);

    layers.append(newLayer);
    layerMap[id] = newLayer;

    if (!activeLayer) {
        activeLayer   = newLayer;
        activeLayerId = id;
    }

    if (id >= nextLayerId) {
        nextLayerId = id + 1;
    }

    return newLayer;
}

// Priority Layer
void LayerManager::priorityLayerUp(int layerId)
{
    int idx = getIdxLayer(layerId);
    
    // Si déjà en haut (idx = layers.size() - 1)
    if (idx < 0 || idx >= layers.size() - 1) return;

    std::swap(layers[idx], layers[idx + 1]);
}

void LayerManager::priorityLayerDown(int layerId)
{
    int idx = getIdxLayer(layerId);

    // si Déjà au fond (idx = 0)
    if (idx <= 0) return;

    std::swap(layers[idx], layers[idx - 1]);
}

void LayerManager::moveLayerToIdx(int layerId, int targetIndex)
{
    int idx = getIdxLayer(layerId);
    if (idx < 0) return;

    targetIndex = qBound(0, targetIndex, layers.size() - 1);
    if (idx == targetIndex) return;

    Layer* layer = layers.takeAt(idx);
    layers.insert(targetIndex, layer);
}

void LayerManager::removeLayer(int layerId)
{
    Layer* layer = getLayer(layerId);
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
    Layer* layer = getLayer(layerId);
    if (layer) {
        activeLayer   = layer;
        activeLayerId = layerId;
    }
}

void LayerManager::toggleLayerVisibility(int layerId)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return;
    layer->toggleVisibility();
}

// ===== Offset =====
void LayerManager::setLayerOffset(int layerId, const QPoint& offset)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return;
    layer->setOffset(offset);
}

void LayerManager::moveLayerOffset(int layerId, const QPoint& delta)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return;
    layer->moveOffset(delta);
}

void LayerManager::resetLayerOffset(int layerId)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return;
    layer->resetOffset();
}

// ===== Lock =====
bool LayerManager::lockLayer(int layerId, int userId, const QString& username)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return false;

    // Déjà verrouillé par quelqu'un d'autre → refus
    if (layer->isLocked() && layer->lockedByUserId() != userId)
        return false;

    layer->lock(userId, username);
    return true;
}

bool LayerManager::unlockLayer(int layerId, int userId, bool force)
{
    Layer* layer = getLayer(layerId);
    if (!layer || !layer->isLocked()) return false;

    // Seul le verrou-eur (ou force=true pour owner) peut déverrouiller
    if (!force && layer->lockedByUserId() != userId)
        return false;

    layer->unlock();
    return true;
}