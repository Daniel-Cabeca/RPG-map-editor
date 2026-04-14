#include "layermanager.h"
#include <QtGlobal>

// ============================================================================
// Construction / destruction du gestionnaire de couches
// ============================================================================

LayerManager::LayerManager(int canvasWidth, int canvasHeight)
    : activeLayerId(-1), nextLayerId(0), m_canvasWidth(qMax(1, canvasWidth)), m_canvasHeight(qMax(1, canvasHeight))
{
    // Crée un chargeur de sprites par défaut pour les couches objet.
    defaultSpriteLoader = new sprite_loader();

    // Garantit l'existence d'au moins une couche pixel dès l'initialisation.
    createPixelLayer();
}

LayerManager::~LayerManager()
{
    // Libère toutes les couches possédées par le gestionnaire.
    qDeleteAll(layers);
    layers.clear();
    layerMap.clear();

    // Le chargeur par défaut n'est détruit que si ce LayerManager en est propriétaire.
    if (ownsDefaultSpriteLoader && defaultSpriteLoader != nullptr) {
        delete defaultSpriteLoader;
    }
    defaultSpriteLoader = nullptr;
}

// ============================================================================
// Configuration du chargeur de sprites par défaut
// ============================================================================

void LayerManager::setDefaultSpriteLoader(sprite_loader* loader)
{
    // Ignore les pointeurs invalides ou déjà utilisés.
    if (!loader || loader == defaultSpriteLoader) {
        return;
    }

    // Supprime l'ancien chargeur uniquement s'il appartenait à ce gestionnaire.
    if (ownsDefaultSpriteLoader && defaultSpriteLoader != nullptr) {
        delete defaultSpriteLoader;
    }

    defaultSpriteLoader = loader;

    // Le nouveau chargeur est fourni de l'extérieur : LayerManager ne le possède pas.
    ownsDefaultSpriteLoader = false;
}

// ============================================================================
// Création de couches avec ID automatique
// ============================================================================

PixelLayer* LayerManager::createPixelLayer(QString name, int w, int h)
{
    // Si aucune taille n'est fournie, on reprend celle du canvas courant.
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;

    // Génère un nom par défaut si nécessaire.
    if (name.isEmpty()) {
        name = "Pixel Layer " + QString::number(nextLayerId);
    }

    PixelLayer* newLayer = new PixelLayer(nextLayerId, name, w, h);

    // Enregistre la couche dans les deux structures d'accès.
    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;

    // La couche nouvellement créée devient la couche active.
    activeLayer   = newLayer;
    activeLayerId = nextLayerId;
    nextLayerId++;

    return newLayer;
}

ObjectLayer* LayerManager::createObjectLayer(sprite_loader* loader , QString name, int w, int h)
{
    // Si aucune taille n'est fournie, on reprend celle du canvas courant.
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;

    // Génère un nom par défaut si nécessaire.
    if (name.isEmpty()) {
        name = "Layer " + QString::number(nextLayerId);
    }

    // Utilise le chargeur fourni, ou à défaut le chargeur par défaut.
    sprite_loader* actualLoader = loader ? loader : defaultSpriteLoader;
    ObjectLayer* newLayer = new ObjectLayer(actualLoader, nextLayerId, name, w, h);

    // Enregistre la couche dans les deux structures d'accès.
    layers.append(newLayer);
    layerMap[nextLayerId] = newLayer;

    // La couche nouvellement créée devient la couche active.
    activeLayer = newLayer;
    activeLayerId = nextLayerId;
    nextLayerId++;

    return newLayer;
}

// ============================================================================
// Création de couches avec ID imposé (synchronisation réseau)
// ============================================================================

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
    // Si aucune taille n'est fournie, on reprend celle du canvas courant.
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;

    // Si cette couche existe déjà localement, on ne la recrée pas.
    if (layerMap.contains(id)) {
        return dynamic_cast<PixelLayer*>(layerMap[id]);
    }

    // Génère un nom par défaut si nécessaire.
    if (name.isEmpty()) {
        name = "Layer " + QString::number(id);
    }

    PixelLayer* newLayer = new PixelLayer(id, name, w, h);

    // Enregistre la couche dans les deux structures d'accès.
    layers.append(newLayer);
    layerMap[id] = newLayer;

    // Si c'est le premier layer créé localement, on le rend actif.
    if (!activeLayer) {
        activeLayer   = newLayer;
        activeLayerId = id;
    }

    // Garantit que nextLayerId reste toujours strictement supérieur
    // à tous les IDs existants pour éviter les collisions futures.
    if (id >= nextLayerId) {
        nextLayerId = id + 1;
    }

    return newLayer;
}

ObjectLayer* LayerManager::createObjectLayerWithId(int id, sprite_loader* loader, QString name, int w, int h)
{
    // Si aucune taille n'est fournie, on reprend celle du canvas courant.
    if (w <= 0) w = m_canvasWidth;
    if (h <= 0) h = m_canvasHeight;

    // Si cette couche existe déjà localement, on ne la recrée pas.
    if (layerMap.contains(id)) {
        return dynamic_cast<ObjectLayer*>(layerMap[id]);
    }

    // Génère un nom par défaut si nécessaire.
    if (name.isEmpty()) {
        name = "Layer " + QString::number(id);
    }

    // Utilise le chargeur fourni, ou à défaut le chargeur par défaut.
    sprite_loader* actualLoader = loader ? loader : defaultSpriteLoader;
    ObjectLayer* newLayer = new ObjectLayer(actualLoader, id, name, w, h);

    // Enregistre la couche dans les deux structures d'accès.
    layers.append(newLayer);
    layerMap[id] = newLayer;

    // Si c'est le premier layer créé localement, on le rend actif.
    if (!activeLayer) {
        activeLayer   = newLayer;
        activeLayerId = id;
    }

    // Garantit que nextLayerId reste toujours strictement supérieur
    // à tous les IDs existants pour éviter les collisions futures.
    if (id >= nextLayerId) {
        nextLayerId = id + 1;
    }

    return newLayer;
}

// ============================================================================
// Rename Layer
// ============================================================================

void LayerManager::renameLayer(int layerId, const QString& newName)
{
    if (layerMap.contains(layerId)) {
        layerMap[layerId]->setName(newName);
    }
}

// ============================================================================
// Gestion de l'ordre d'affichage des couches
// ============================================================================

void LayerManager::priorityLayerUp(int layerId)
{
    int idx = getIdxLayer(layerId);
    
    // Ne fait rien si la couche est introuvable ou déjà tout en haut.
    if (idx < 0 || idx >= layers.size() - 1) return;

    std::swap(layers[idx], layers[idx + 1]);
}

void LayerManager::priorityLayerDown(int layerId)
{
    int idx = getIdxLayer(layerId);

    // Ne fait rien si la couche est introuvable ou déjà tout en bas.
    if (idx <= 0) return;

    std::swap(layers[idx], layers[idx - 1]);
}

void LayerManager::moveLayerToIdx(int layerId, int targetIndex)
{
    int idx = getIdxLayer(layerId);
    if (idx < 0) return;

    // Sature l'index cible pour rester dans les bornes du tableau.
    targetIndex = qBound(0, targetIndex, layers.size() - 1);
    if (idx == targetIndex) return;

    Layer* layer = layers.takeAt(idx);
    layers.insert(targetIndex, layer);
}

// ============================================================================
// Suppression et sélection de la couche active
// ============================================================================

void LayerManager::removeLayer(int layerId)
{
    Layer* layer = getLayer(layerId);

    // Empêche la suppression d'une couche inexistante ou de la dernière couche restante.
    if (!layer || layers.size() <= 1) return;

    // Si la couche supprimée est active, on bascule sur une autre couche existante.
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

void LayerManager::clearAllLayers()
{
    qDeleteAll(layers);
    layers.clear();
    layerMap.clear();
    activeLayer = nullptr;
    activeLayerId = -1;
    nextLayerId = 0;
}

// ============================================================================
// Gestion de l'offset de rendu par couche
// ============================================================================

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

// ============================================================================
// Verrouillage / déverrouillage des couches
// ============================================================================

bool LayerManager::lockLayer(int layerId, int userId, const QString& username)
{
    Layer* layer = getLayer(layerId);
    if (!layer) return false;

    // Si la couche est déjà verrouillée par un autre utilisateur, on refuse.
    if (layer->isLocked() && layer->lockedByUserId() != userId)
        return false;

    layer->lock(userId, username);
    return true;
}

bool LayerManager::unlockLayer(int layerId, int userId, bool force)
{
    Layer* layer = getLayer(layerId);
    if (!layer || !layer->isLocked()) return false;

    // Seul l'utilisateur ayant posé le verrou peut le retirer,
    // sauf si un déverrouillage forcé a été demandé.
    if (!force && layer->lockedByUserId() != userId)
        return false;

    layer->unlock();
    return true;
}
