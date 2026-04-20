#include "layer_controller.hpp"
#include "layer_network.hpp"

LayerController::LayerController(LayerManager& layerManager, QObject* parent)
    : QObject(parent)
    , m_layerManager(layerManager){}

void LayerController::setNetwork(LayerNetwork* network)
{
    if (m_network == network) {
        return;
    }

    if (m_network) {
        disconnect(m_network, nullptr, this, nullptr);
    }

    m_network = network;

    if (!m_network) {
        return;
    }

    connect(m_network, &LayerNetwork::layerCreatedReceived,
            this, &LayerController::onLayerCreatedReceived);
    connect(m_network, &LayerNetwork::layerDeletedReceived,
            this, &LayerController::onLayerDeletedReceived);
    connect(m_network, &LayerNetwork::layerRenamedReceived,
            this, &LayerController::onLayerRenamedReceived);
    connect(m_network, &LayerNetwork::layerPriorityReceived,
            this, &LayerController::onLayerPriorityReceived);
    connect(m_network, &LayerNetwork::layerOffsetReceived,
            this, &LayerController::onLayerOffsetReceived);
    connect(m_network, &LayerNetwork::layerLockedReceived,
            this, &LayerController::onLayerLockedReceived);
    connect(m_network, &LayerNetwork::layerUnlockedReceived,
            this, &LayerController::onLayerUnlockedReceived);
    connect(m_network, &LayerNetwork::layerVisibilityReceived,
            this, &LayerController::onLayerVisibilityReceived);
}

void LayerController::setMyUserId(int userId)
{
    m_myUserId = userId;
}

Layer* LayerController::activeLayer() const
{
    return m_layerManager.getActiveLayer();
}

Layer* LayerController::layerById(int layerId) const
{
    return m_layerManager.getLayer(layerId);
}

bool LayerController::addPixelLayer(const QString& name)
{
    Layer* newLayer = m_layerManager.createPixelLayer(name, 1500, 1500);
    if (!newLayer) {
        return false;
    }

    if (m_network) {
        m_network->sendMsgLayerCreationSuppr("create", newLayer->getId(), newLayer->getName(), newLayer->getType());
    }

    emit layersChanged();
    emit activeLayerChanged(newLayer->getId());
    return true;
}

bool LayerController::addObjectLayer(const QString& name)
{
    Layer* newLayer = m_layerManager.createObjectLayer(nullptr, name, 1500, 1500);
    if (!newLayer) {
        return false;
    }

    if (m_network) {
        m_network->sendMsgLayerCreationSuppr("create", newLayer->getId(), newLayer->getName(), newLayer->getType());
    }

    emit layersChanged();
    emit activeLayerChanged(newLayer->getId());
    return true;
}

bool LayerController::removeLayer(int layerId)
{
    if (!m_layerManager.getLayer(layerId)) {
        return false;
    }

    m_layerManager.removeLayer(layerId);

    if (m_network) {
        m_network->sendMsgLayerCreationSuppr("delete", layerId);
    }

    emit layersChanged();
    if (m_layerManager.getActiveLayer()) {
        emit activeLayerChanged(m_layerManager.getActiveLayer()->getId());
    }
    return true;
}

bool LayerController::selectLayer(int layerId)
{
    if (!m_layerManager.getLayer(layerId)) {
        return false;
    }

    m_layerManager.setActiveLayer(layerId);
    emit activeLayerChanged(layerId);
    emit layersChanged();
    return true;
}

bool LayerController::renameLayer(int layerId, const QString& newName)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer || newName.trimmed().isEmpty()) {
        return false;
    }

    const QString trimmed = newName.trimmed();
    if (layer->getName() == trimmed) {
        return false;
    }

    layer->setName(trimmed);

    if (m_network) {
        m_network->sendMsgLayerRename(layerId, trimmed);
    }

    emit layersChanged();
    return true;
}

bool LayerController::setLayerVisibility(int layerId, bool visible)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    if (layer->isVisible() == visible) {
        return true;
    }

    m_layerManager.toggleLayerVisibility(layerId);

    if (m_network) {
        m_network->sendLayerVisibility(layerId, visible);
    }

    emit layersChanged();
    return true;
}

bool LayerController::moveLayerUp(int layerId)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    m_layerManager.priorityLayerUp(layerId);

    if (m_network) {
        m_network->sendMsgLayerPriority(layerId, m_layerManager.getIdxLayer(layerId));
    }

    emit layersChanged();
    return true;
}

bool LayerController::moveLayerDown(int layerId)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    m_layerManager.priorityLayerDown(layerId);

    if (m_network) {
        m_network->sendMsgLayerPriority(layerId, m_layerManager.getIdxLayer(layerId));
    }

    emit layersChanged();
    return true;
}

bool LayerController::setLayerOffset(int layerId, const QPoint& offset)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    m_layerManager.setLayerOffset(layerId, offset);

    if (m_network) {
        m_network->sendMsgLayerOffset(layerId, offset.x(), offset.y());
    }

    emit layersChanged();
    return true;
}

bool LayerController::resetLayerOffset(int layerId)
{
    return setLayerOffset(layerId, QPoint(0, 0));
}

bool LayerController::lockLayer(int layerId)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    if (layer->isLocked()) {
        if (layer->lockedByUserId() != m_myUserId) {
            emit layerLockWarningRequested(layer->lockedByUsername());
            return false;
        }
        return true;
    }

    if (m_network) {
        m_network->sendMsgLayerLock(layerId);
    }

    return true;
}

bool LayerController::unlockLayer(int layerId)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return false;
    }

    if (!layer->isLocked()) {
        return true;
    }

    if (layer->lockedByUserId() != m_myUserId) {
        emit layerLockWarningRequested(layer->lockedByUsername());
        return false;
    }

    if (m_network) {
        m_network->sendMsgLayerUnlock(layerId);
    }

    return true;
}

void LayerController::onLayerCreatedReceived(int layerId, QString name, LayerType type)
{
    if (m_layerManager.getLayer(layerId)) {
        return;
    }

    m_layerManager.createLayerWithId(type, layerId, name);
    emit layersChanged();
}

void LayerController::onLayerDeletedReceived(int layerId)
{
    if (!m_layerManager.getLayer(layerId)) {
        return;
    }

    m_layerManager.removeLayer(layerId);
    emit layersChanged();
}

void LayerController::onLayerRenamedReceived(int layerId, QString newName)
{
    if (!m_layerManager.getLayer(layerId)) {
        return;
    }

    m_layerManager.renameLayer(layerId, newName);
    emit layersChanged();
}

void LayerController::onLayerPriorityReceived(int layerId, int newIndex)
{
    if (!m_layerManager.getLayer(layerId) || newIndex < 0) {
        return;
    }

    m_layerManager.moveLayerToIdx(layerId, newIndex);
    emit layersChanged();
}

void LayerController::onLayerOffsetReceived(int layerId, int dx, int dy)
{
    if (!m_layerManager.getLayer(layerId)) {
        return;
    }

    m_layerManager.setLayerOffset(layerId, QPoint(dx, dy));
    emit layersChanged();
}

void LayerController::onLayerLockedReceived(int layerId, int userId, QString username)
{
    if (m_layerManager.lockLayer(layerId, userId, username)) {
        emit layersChanged();
    }
}

void LayerController::onLayerUnlockedReceived(int layerId, int userId, bool forceUnlock)
{
    m_layerManager.unlockLayer(layerId, userId, forceUnlock);
    emit layersChanged();
}

void LayerController::onLayerVisibilityReceived(int layerId, bool visible)
{
    Layer* layer = m_layerManager.getLayer(layerId);
    if (!layer) {
        return;
    }

    if (layer->isVisible() != visible) {
        m_layerManager.toggleLayerVisibility(layerId);
        emit layersChanged();
    }
}