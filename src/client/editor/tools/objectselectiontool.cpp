#include "objectselectiontool.h"

#include <QApplication>
#include <QSet>
#include <cmath>

#include "editor/layers/objectLayer.h"

namespace {

QStringList filteredRemainingIds(const QStringList& selectedIds, const QStringList& removedIds) {
    const QSet<QString> removedSet(removedIds.begin(), removedIds.end());
    QStringList remaining;
    remaining.reserve(selectedIds.size());

    for (const QString& objectId : selectedIds) {
        if (!removedSet.contains(objectId)) {
            remaining.append(objectId);
        }
    }

    return remaining;
}

float angleBetweenPoints(const QPointF& center, const QPointF& point) {
    QPointF delta = point - center;
    float angle = std::atan2(delta.y(), delta.x()) * 180.0f / 3.14159265358979323846f;
    return angle;
}

} // namespace

// ============================================================================
// Fonctions auxiliaires
// ============================================================================

QRect ObjectSelectionTool::rectFromPoints(const QPoint& a, const QPoint& b) {
    QRect rect(a, b);
    rect = rect.normalized();

    if (rect.width() == 0) {
        rect.setWidth(1);
    }
    if (rect.height() == 0) {
        rect.setHeight(1);
    }
    return rect;
}

void ObjectSelectionTool::clear(bool clearRectangle) {
    m_isSelectingObjects = false;
    m_isMovingSelectedObjects = false;
    m_isRotatingSelectedObjects = false;
    m_isScalingSelectedObjects = false;
    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = -1;
    m_accumulatedMoveDelta = QPoint();
    m_cumulativeRotationAngle = 0.0f;
    m_cumulativeScaleFactor = 1.0f;
    if (clearRectangle) {
        m_objectSelectionRectWorld = QRect();
    }
}

void ObjectSelectionTool::refreshBounds(const ObjectLayer* objectLayer) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return;
    }

    const QRect bounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (bounds.isValid() && !bounds.isNull()) {
        m_objectSelectionRectWorld = bounds.adjusted(-6, -6, 6, 6);
    }
}

// ============================================================================
// Mode "Sélection" d'objets
// ============================================================================

bool ObjectSelectionTool::beginSelection(ObjectLayer* objectLayer, const QPoint& worldPos, const QPoint& screenPos) {
    if (!objectLayer) {
        return false;
    }

    m_isSelectingObjects = true;
    m_selectionAnchorScreen = screenPos;
    m_selectionCurrentScreen = screenPos;
    m_selectionAnchorWorld = worldPos;
    m_objectSelectionRectWorld = rectFromPoints(worldPos, worldPos);

    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = objectLayer->getId();
    return true;
}

void ObjectSelectionTool::updateSelection(const QPoint& worldPos, const QPoint& screenPos) {
    if (!m_isSelectingObjects) {
        return;
    }

    m_selectionCurrentScreen = screenPos;
    m_objectSelectionRectWorld = rectFromPoints(m_selectionAnchorWorld, worldPos);
}

void ObjectSelectionTool::finishSelection(ObjectLayer* objectLayer) {
    if (!m_isSelectingObjects) {
        return;
    }

    m_isSelectingObjects = false;
    if (!objectLayer) {
        return;
    }

    const bool isClick = (m_selectionCurrentScreen - m_selectionAnchorScreen).manhattanLength()
        < QApplication::startDragDistance();

    if (isClick) {
        const QString clickedObjectId = objectLayer->objectIdAt(m_selectionAnchorWorld);

        if (clickedObjectId.isEmpty()) {
            clear();
        } else {
            setSelection(objectLayer->getId(), {clickedObjectId}, objectLayer);
        }
        return;
    }

    setSelection(objectLayer->getId(), objectLayer->objectIdsInRect(m_objectSelectionRectWorld), objectLayer);
}

bool ObjectSelectionTool::toggleObject(ObjectLayer* objectLayer, const QString& objectId) {
    if (!objectLayer || objectId.isEmpty()) {
        return false;
    }

    if (m_selectedObjectLayerId != -1 && m_selectedObjectLayerId != objectLayer->getId()) {
        clear();
    }

    m_selectedObjectLayerId = objectLayer->getId();

    const int index = m_selectedObjectIds.indexOf(objectId);
    if (index >= 0) {
        m_selectedObjectIds.removeAt(index);
    } else {
        m_selectedObjectIds.append(objectId);
    }

    if (m_selectedObjectIds.isEmpty()) {
        clear();
    } else {
        refreshBounds(objectLayer);
    }

    return true;
}

// ============================================================================
// Déplacer zone sélectionnée
// ============================================================================

bool ObjectSelectionTool::beginMove(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    if (!moveZone.contains(worldPos) && !objectBounds.contains(worldPos)) {
        return false;
    }

    m_isMovingSelectedObjects = true;
    m_lastMoveWorld = worldPos;
    m_accumulatedMoveDelta = QPoint();
    return true;
}

bool ObjectSelectionTool::updateMove(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!m_isMovingSelectedObjects || !objectLayer) {
        return false;
    }

    const QPoint delta = worldPos - m_lastMoveWorld;
    if (delta.isNull()) {
        return false;
    }

    if (!objectLayer->moveObjectsBy(m_selectedObjectIds, delta)) {
        return false;
    }

    m_lastMoveWorld = worldPos;
    m_accumulatedMoveDelta += delta;

    if (m_objectSelectionRectWorld.isValid() && !m_objectSelectionRectWorld.isNull()) {
        m_objectSelectionRectWorld.translate(delta);
    } else {
        refreshBounds(objectLayer);
    }

    return true;
}

QPoint ObjectSelectionTool::finishMove() {
    if (!m_isMovingSelectedObjects) {
        return QPoint();
    }

    m_isMovingSelectedObjects = false;
    const QPoint delta = m_accumulatedMoveDelta;
    m_accumulatedMoveDelta = QPoint();
    return delta;
}

// ============================================================================
//  Rotation autour du centre
// ============================================================================

bool ObjectSelectionTool::beginRotate(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    if (!moveZone.contains(worldPos) && !objectBounds.contains(worldPos)) {
        return false;
    }

    m_isRotatingSelectedObjects = true;
    m_rotateAnchorWorld = objectBounds.center();
    m_rotateStartCursorWorld = QPointF(worldPos);
    m_rotateStartAngle = angleBetweenPoints(m_rotateAnchorWorld, m_rotateStartCursorWorld);
    m_cumulativeRotationAngle = 0.0f;

    return true;
}

bool ObjectSelectionTool::updateRotate(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!m_isRotatingSelectedObjects || !objectLayer) {
        return false;
    }

    QPointF currentCursorWorld = QPointF(worldPos);
    float currentAngle = angleBetweenPoints(m_rotateAnchorWorld, currentCursorWorld);

    float angleDelta = currentAngle - m_rotateStartAngle;

    while (angleDelta > 180.0f) {
        angleDelta -= 360.0f;
    }
    while (angleDelta < -180.0f) {
        angleDelta += 360.0f;
    }

    if (!objectLayer->rotateObjectsAroundCenter(m_selectedObjectIds, m_rotateAnchorWorld, angleDelta)) {
        return false;
    }

    m_cumulativeRotationAngle += angleDelta;
    m_rotateStartAngle = currentAngle;
    refreshBounds(objectLayer);
    return true;
}

float ObjectSelectionTool::finishRotate() {
    if (!m_isRotatingSelectedObjects) {
        return 0.0f;
    }

    m_isRotatingSelectedObjects = false;
    float angle = m_cumulativeRotationAngle;
    m_cumulativeRotationAngle = 0.0f;
    return angle;
}

// ============================================================================
//  Redimensionnement autour du centre
// ============================================================================

bool ObjectSelectionTool::beginScale(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    if (!moveZone.contains(worldPos) && !objectBounds.contains(worldPos)) {
        return false;
    }

    m_isScalingSelectedObjects = true;
    m_scaleAnchorWorld = objectBounds.center();
    m_scaleStartCursorWorld = QPointF(worldPos);
    m_scaleStartDistance = (m_scaleStartCursorWorld - m_scaleAnchorWorld).manhattanLength();
    m_cumulativeScaleFactor = 1.0f;

    return true;
}

bool ObjectSelectionTool::updateScale(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!m_isScalingSelectedObjects || !objectLayer) {
        return false;
    }

    QPointF currentCursorWorld = QPointF(worldPos);
    float currentDistance = (currentCursorWorld - m_scaleAnchorWorld).manhattanLength();

    // Éviter la division par zéro
    if (m_scaleStartDistance < 1.0f) {
        return true;
    }

    float scaleFactor = currentDistance / m_scaleStartDistance;
    
    // Limiter le redimensionnement pour éviter des changements trop drastiques
    scaleFactor = std::max(0.5f, std::min(2.0f, scaleFactor));

    if (!objectLayer->scaleObjectsAroundCenter(m_selectedObjectIds, m_scaleAnchorWorld, scaleFactor)) {
        return false;
    }

    m_cumulativeScaleFactor *= scaleFactor;
    m_scaleStartDistance = currentDistance;
    refreshBounds(objectLayer);
    return true;
}

float ObjectSelectionTool::finishScale() {
    if (!m_isScalingSelectedObjects) {
        return 1.0f;
    }

    m_isScalingSelectedObjects = false;
    float factor = m_cumulativeScaleFactor;
    m_cumulativeScaleFactor = 1.0f;
    return factor;
}

// ============================================================================
// Utilitaires
// ============================================================================

void ObjectSelectionTool::setSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer) {
    if (layerId < 0 || objectIds.isEmpty()) {
        clear();
        return;
    }

    m_selectedObjectLayerId = layerId;
    m_selectedObjectIds = objectIds;
    if (objectLayer) {
        refreshBounds(objectLayer);
    }
}

void ObjectSelectionTool::removeObjectsFromSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer) {
    if (layerId != m_selectedObjectLayerId || objectIds.isEmpty() || m_selectedObjectIds.isEmpty()) {
        return;
    }

    m_selectedObjectIds = filteredRemainingIds(m_selectedObjectIds, objectIds);
    if (m_selectedObjectIds.isEmpty()) {
        clear();
    } else if (objectLayer) {
        refreshBounds(objectLayer);
    }
}

bool ObjectSelectionTool::selectionContains(const QPoint& worldPos, const ObjectLayer* objectLayer) const {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    return (moveZone.isValid() && moveZone.contains(worldPos)) || objectBounds.contains(worldPos);
}
