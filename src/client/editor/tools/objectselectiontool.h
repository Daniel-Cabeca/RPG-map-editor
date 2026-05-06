#ifndef OBJECTSELECTIONTOOL_H
#define OBJECTSELECTIONTOOL_H

#include <QPoint>
#include <QRect>
#include <QStringList>
#include <QVector2D>

class ObjectLayer;

class ObjectSelectionTool
{
public:
    bool isSelecting() const { return m_isSelectingObjects; }
    bool isMoving() const { return m_isMovingSelectedObjects; }
    bool isRotating() const { return m_isRotatingSelectedObjects; }
    bool isScaling() const { return m_isScalingSelectedObjects; }
    bool hasSelection() const { return !m_selectedObjectIds.isEmpty(); }

    int selectedLayerId() const { return m_selectedObjectLayerId; }
    const QStringList& selectedObjectIds() const { return m_selectedObjectIds; }
    QRect selectionRectWorld() const { return m_objectSelectionRectWorld; }

    // Expose le centre de rotation pour l'envoi réseau après finishRotate()
    QPointF rotateAnchorWorld() const { return m_rotateAnchorWorld; }

    void clear(bool clearRectangle = true);
    void refreshBounds(const ObjectLayer* objectLayer);

    bool beginSelection(ObjectLayer* objectLayer, const QPoint& worldPos, const QPoint& screenPos);
    void updateSelection(const QPoint& worldPos, const QPoint& screenPos);
    void finishSelection(ObjectLayer* objectLayer);

    bool toggleObject(ObjectLayer* objectLayer, const QString& objectId);

    bool beginMove(ObjectLayer* objectLayer, const QPoint& worldPos);
    bool updateMove(ObjectLayer* objectLayer, const QPoint& worldPos);
    QPoint finishMove();

    //  Rotation autour du centre
    bool beginRotate(ObjectLayer* objectLayer, const QPoint& worldPos);
    bool updateRotate(ObjectLayer* objectLayer, const QPoint& worldPos);
    float finishRotate();

    // Redimensionnement autour du centre
    bool beginScale(ObjectLayer* objectLayer, const QPoint& worldPos);
    bool updateScale(ObjectLayer* objectLayer, const QPoint& worldPos);
    float finishScale();

    void setSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer = nullptr);
    void removeObjectsFromSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer = nullptr);
    bool selectionContains(const QPoint& worldPos, const ObjectLayer* objectLayer) const;

private:
    static QRect rectFromPoints(const QPoint& a, const QPoint& b);

    bool        m_isSelectingObjects = false;
    bool        m_isMovingSelectedObjects = false;
    bool        m_isRotatingSelectedObjects = false;
    bool        m_isScalingSelectedObjects = false;
    QPoint      m_selectionAnchorWorld;
    QPoint      m_selectionAnchorScreen;
    QPoint      m_selectionCurrentScreen;
    QRect       m_objectSelectionRectWorld;
    QStringList m_selectedObjectIds;
    int         m_selectedObjectLayerId = -1;
    QPoint      m_lastMoveWorld;
    QPoint      m_accumulatedMoveDelta;

    // Rotation
    QPointF     m_rotateAnchorWorld;
    QPointF     m_rotateStartCursorWorld;
    float       m_rotateStartAngle = 0.0f;
    float       m_cumulativeRotationAngle = 0.0f;

    // Redimensionnement
    QPointF     m_scaleAnchorWorld;
    QPointF     m_scaleStartCursorWorld;
    float       m_scaleStartDistance = 0.0f;
    float       m_cumulativeScaleFactor = 1.0f;
};

#endif // OBJECTSELECTIONTOOL_H
