#ifndef OBJECTSELECTIONTOOL_H
#define OBJECTSELECTIONTOOL_H

#include <QPoint>
#include <QRect>
#include <QStringList>

class ObjectLayer;

class ObjectSelectionTool
{
public:
    bool isSelecting() const { return m_isSelectingObjects; }
    bool isMoving() const { return m_isMovingSelectedObjects; }
    bool hasSelection() const { return !m_selectedObjectIds.isEmpty(); }

    int selectedLayerId() const { return m_selectedObjectLayerId; }
    const QStringList& selectedObjectIds() const { return m_selectedObjectIds; }
    QRect selectionRectWorld() const { return m_objectSelectionRectWorld; }

    void clear(bool clearRectangle = true);
    void refreshBounds(const ObjectLayer* objectLayer);

    bool beginSelection(ObjectLayer* objectLayer, const QPoint& worldPos, const QPoint& screenPos);
    void updateSelection(const QPoint& worldPos, const QPoint& screenPos);
    void finishSelection(ObjectLayer* objectLayer);

    bool toggleObject(ObjectLayer* objectLayer, const QString& objectId);

    bool beginMove(ObjectLayer* objectLayer, const QPoint& worldPos);
    bool updateMove(ObjectLayer* objectLayer, const QPoint& worldPos);
    QPoint finishMove();

    void setSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer = nullptr);
    void removeObjectsFromSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer = nullptr);
    bool selectionContains(const QPoint& worldPos, const ObjectLayer* objectLayer) const;

private:
    static QRect rectFromPoints(const QPoint& a, const QPoint& b);

    bool        m_isSelectingObjects = false;
    bool        m_isMovingSelectedObjects = false;
    QPoint      m_selectionAnchorWorld;
    QPoint      m_selectionAnchorScreen;
    QPoint      m_selectionCurrentScreen;
    QRect       m_objectSelectionRectWorld;
    QStringList m_selectedObjectIds;
    int         m_selectedObjectLayerId = -1;
    QPoint      m_lastMoveWorld;
    QPoint      m_accumulatedMoveDelta;
};

#endif // OBJECTSELECTIONTOOL_H
