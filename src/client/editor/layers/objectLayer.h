#ifndef COUCHE_OBJETS_H
#define COUCHE_OBJETS_H

#include "sprite_loader.h"
#include <QVector>
#include <QRect>
#include <QString>
#include <QStringList>

#include "layer.h"


struct ObjetPlace {
    QString objectId;
    QImage sprite;
    QPoint centre;
    float rotation = 0.0f;  // ✨ NOUVEAU : rotation en degrés

    // Calcule la boîte de collision (hitbox) du sprite
    QRect rectBounding() const {
        return QRect(centre.x() - sprite.width() / 2,
                     centre.y() - sprite.height() / 2,
                     sprite.width(),
                     sprite.height());
    }
};

class ObjectLayer : public Layer {
public:
    ObjectLayer();
    ObjectLayer(sprite_loader* loader, int id_, const QString& name_, int w = 1500, int h = 1500);
    virtual ~ObjectLayer() = default;

    void dessiner(const QPoint& start, const QPoint& end, const QPen& pen, StrokeShape shape = StrokeShape::Round) override;
    void supprimer(const QPoint& start, const QPoint& end, float size, StrokeShape shape = StrokeShape::Round) override;
    QStringList removeObjectsAlongStroke(const QPoint& start, const QPoint& end, float size, StrokeShape shape = StrokeShape::Round);
    bool placeSpriteAt(int spriteIndex, const QPoint& center, int penWidth = 5, const QString& objectId = QString());
    bool placeSpriteImageAt(const QImage& sprite, const QPoint& center, int penWidth = 5, const QString& objectId = QString());
    bool placeSpriteImageAtLayerPos(const QImage& sprite, const QPoint& layerCenter, int penWidth = 5, const QString& objectId = QString());
    QStringList objectIdsInRect(const QRect& selectionRect) const;
    QString objectIdAt(const QPoint& worldPos) const;
    QRect boundingRectForObjects(const QStringList& objectIds) const;
    bool moveObjectsBy(const QStringList& objectIds, const QPoint& delta);
    bool removeObjectsByIds(const QStringList& objectIds);
    
    // rotation des objets
    bool rotateObjectsBy(const QStringList& objectIds, float angleDelta);
    bool setObjectRotation(const QString& objectId, float angle);
    float getObjectRotation(const QString& objectId) const;

    // Getters spécifiques
    const QVector<ObjetPlace>& getObjects() const { return objects; }
    int getObjectCount() const { return objects.size(); }

private:
    sprite_loader* spriteLoader;
    QVector<ObjetPlace> objects;

    // Méthodes helper privées
    void dessinerUnSprite(QPainter& painter, const QPoint& center, const QImage& sprite, const QString& objectId = QString(), float rotation = 0.0f);
    void dessinerLigneSprites(QPainter& painter, const QPoint& start, const QPoint& end, const QImage& sprite);
    QImage redimensionnerSprite(const QImage& originalSprite, int penWidth);

    float calculerEspacement(int spriteWidth);
    bool trajectoireToucheHitbox(const QRect& hitbox, const QPoint& start, const QPoint& end, float distance) const;

    QRect obtenirHitboxGomme(const ObjetPlace& obj, float eraserSize) const;
    int indexOfObjectById(const QString& objectId) const;

    void redessinerCouche();
};

#endif // OBJECTLAYER_H