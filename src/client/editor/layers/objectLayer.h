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
    float rotation = 0.0f;  // rotation en degrés
    float scale = 1.0f;     // facteur d'échelle

    // Calcule la boîte de collision (hitbox) du sprite
    QRect rectBounding() const {
        int scaledWidth = static_cast<int>(sprite.width() * scale);
        int scaledHeight = static_cast<int>(sprite.height() * scale);
        return QRect(centre.x() - scaledWidth / 2,
                     centre.y() - scaledHeight / 2,
                     scaledWidth,
                     scaledHeight);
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
bool placeSpriteAt(int spriteIndex, const QPoint& center, int penWidth, const QString& objectId = QString(), float rotation = 0.0f, float scale = 1.0f);
bool placeSpriteImageAt(const QImage& spriteOriginal, const QPoint& center, int penWidth, const QString& objectId = QString(), float rotation = 0.0f, float scale = 1.0f);
bool placeSpriteImageAtLayerPos(const QImage& spriteOriginal, const QPoint& layerCenter, int penWidth, const QString& objectId = QString(), float rotation = 0.0f, float scale = 1.0f);
    QStringList objectIdsInRect(const QRect& selectionRect) const;
    QString objectIdAt(const QPoint& worldPos) const;
    QRect boundingRectForObjects(const QStringList& objectIds) const;
    bool moveObjectsBy(const QStringList& objectIds, const QPoint& delta);
    bool removeObjectsByIds(const QStringList& objectIds);
    
    // Rotation des objets
    bool rotateObjectsBy(const QStringList& objectIds, float angleDelta);
    bool setObjectRotation(const QString& objectId, float angle);
    float getObjectRotation(const QString& objectId) const;

    // Rotation autour du centre de sélection
    bool rotateObjectsAroundCenter(const QStringList& objectIds, const QPointF& centerWorld, float angleDelta);

    // Redimensionnement des objets
    bool scaleObjectsBy(const QStringList& objectIds, float scaleFactor);
    bool setObjectScale(const QString& objectId, float scale);
    float getObjectScale(const QString& objectId) const;

    // Redimensionnement autour du centre de sélection (avec suppression hors limites)
    bool scaleObjectsAroundCenter(const QStringList& objectIds, const QPointF& centerWorld, float scaleFactor);

    // Getters spécifiques
    const QVector<ObjetPlace>& getObjects() const { return objects; }
    int getObjectCount() const { return objects.size(); }

    void dessinerUnSprite(QPainter& painter, const QPoint& center, const QImage& sprite, const QString& objectId = QString(), float rotation = 0.0f, float scale = 1.0f);
    void addObjects(const QVector<ObjetPlace>& newObjects);

private:
    sprite_loader* spriteLoader;
    QVector<ObjetPlace> objects;

    // Méthodes helper privées
    void dessinerLigneSprites(QPainter& painter, const QPoint& start, const QPoint& end, const QImage& sprite);
    QImage redimensionnerSprite(const QImage& originalSprite, int penWidth);

    float calculerEspacement(int spriteWidth);
    bool trajectoireToucheHitbox(const QRect& hitbox, const QPoint& start, const QPoint& end, float distance) const;

    QRect obtenirHitboxGomme(const ObjetPlace& obj, float eraserSize) const;
    int indexOfObjectById(const QString& objectId) const;

    void redessinerCouche();
};

#endif // OBJECTLAYER_H
