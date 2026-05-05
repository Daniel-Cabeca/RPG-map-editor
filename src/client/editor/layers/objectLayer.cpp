#include "objectLayer.h"
#include <cmath>
#include <QPainterPath>
#include <QPolygonF>
#include <QSet>
#include <QUuid>
#include <QTransform>
#include <QPointF>

// ============================================================================
// Fonctions auxiliaires locales au fichier
// ============================================================================

namespace {

QPainterPath buildFootprintPath(const QPointF& center, float size, StrokeShape shape)
{
    const qreal effectiveSize = std::max<qreal>(1.0, size);
    const qreal half = effectiveSize / 2.0;

    QPainterPath path;
    switch (shape) {
    case StrokeShape::Square:
        path.addRect(QRectF(center.x() - half, center.y() - half, effectiveSize, effectiveSize));
        break;

    case StrokeShape::Diamond: {
        QPolygonF diamond;
        diamond << QPointF(center.x(), center.y() - half)
                << QPointF(center.x() + half, center.y())
                << QPointF(center.x(), center.y() + half)
                << QPointF(center.x() - half, center.y());
        path.addPolygon(diamond);
        path.closeSubpath();
        break;
    }

    case StrokeShape::Round:
    default:
        path.addEllipse(center, half, half);
        break;
    }

    return path;
}

} // namespace

// ============================================================================
// Construction de la couche d'objets
// ============================================================================

ObjectLayer::ObjectLayer()
    : Layer(), spriteLoader(nullptr) {}

ObjectLayer::ObjectLayer(sprite_loader* loader, int id_, const QString& name_, int w, int h)
    : Layer(id_, name_, w, h), spriteLoader(loader) {}

// ============================================================================
// Dessin / suppression via les outils de l'éditeur avec clipping
// ============================================================================

void ObjectLayer::dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen, StrokeShape)
{
    if (!spriteLoader) return;

    QPoint layerStart, layerEnd;
    bool startInLayer, endInLayer;

    clampStrokeToLayerExtent(point, arrivee, layerStart, layerEnd, startInLayer, endInLayer);

    if (!startInLayer && !endInLayer) {
        return;
    }

    QImage spriteOriginal = spriteLoader->get_selectedSprite();
    if (spriteOriginal.isNull()) return;

    QImage spriteActuel = redimensionnerSprite(spriteOriginal, pen.width());

    QPainter painter(&getImage());

    if (layerStart == layerEnd) {
        dessinerUnSprite(painter, layerEnd, spriteActuel);
    } else {
        dessinerLigneSprites(painter, layerStart, layerEnd, spriteActuel);
    }
}

void ObjectLayer::supprimer(const QPoint &point, const QPoint &arrivee, float taille, StrokeShape shape)
{
    QPoint layerStart, layerEnd;
    bool startInLayer, endInLayer;

    clampStrokeToLayerExtent(point, arrivee, layerStart, layerEnd, startInLayer, endInLayer);

    if (!startInLayer && !endInLayer) {
        return;
    }

    removeObjectsAlongStroke(layerStart, layerEnd, taille, shape);
}

QStringList ObjectLayer::removeObjectsAlongStroke(const QPoint& point, const QPoint& arrivee, float taille, StrokeShape shape)
{
    QStringList removedIds;
    bool objetSupprime = false;

    const float dx = arrivee.x() - point.x();
    const float dy = arrivee.y() - point.y();
    const float distance = std::sqrt((dx * dx) + (dy * dy));

    const float step = std::max(1.0f, std::max(1.0f, taille) / 4.0f);
    const int samples = std::max(1, static_cast<int>(std::ceil(distance / step)));

    for (int i = objects.size() - 1; i >= 0; --i) {
        const QRectF objectRect(objects.at(i).rectBounding());
        bool intersects = false;

        for (int sample = 0; sample <= samples; ++sample) {
            const float ratio = (samples == 0) ? 0.0f : static_cast<float>(sample) / samples;
            const QPointF center(point.x() + dx * ratio, point.y() + dy * ratio);

            if (buildFootprintPath(center, taille, shape).intersects(objectRect)) {
                intersects = true;
                break;
            }
        }

        if (intersects) {
            removedIds.append(objects.at(i).objectId);
            objects.removeAt(i);
            objetSupprime = true;
        }
    }

    if (objetSupprime) {
        redessinerCouche();
    }

    return removedIds;
}

// ============================================================================
// Placement explicite d'objets avec clipping
// ============================================================================

bool ObjectLayer::placeSpriteAt(int spriteIndex, const QPoint& center, int penWidth, const QString& objectId, float rotation, float scale)
{
    if (!spriteLoader) {
        return false;
    }
    return placeSpriteImageAt(spriteLoader->getSprite(spriteIndex), center, penWidth, objectId, rotation, scale);
}

bool ObjectLayer::placeSpriteImageAt(const QImage& spriteOriginal, const QPoint& center, int penWidth, const QString& objectId, float rotation, float scale)
{
    return placeSpriteImageAtLayerPos(spriteOriginal, worldToLayerSpace(center), penWidth, objectId, rotation, scale);
}

bool ObjectLayer::placeSpriteImageAtLayerPos(const QImage& spriteOriginal, const QPoint& layerCenter, int penWidth, const QString& objectId, float rotation, float scale)
{
    if (spriteOriginal.isNull()) {
        return false;
    }

    const QRect extent = getLayerExtent();
    if (!extent.contains(layerCenter)) {
        return false;
    }

    const QImage spriteActuel = redimensionnerSprite(spriteOriginal, penWidth);
    QPainter painter(&getImage());
    
    // ✨ C'est ICI que la magie opère : on transmet la rotation et l'échelle !
    dessinerUnSprite(painter, layerCenter, spriteActuel, objectId, rotation, scale);
    return true;
}

// ============================================================================
// Requêtes utilitaires sur les objets de la couche
// ============================================================================

QStringList ObjectLayer::objectIdsInRect(const QRect& selectionRect) const
{
    QStringList ids;
    // 🎯 Convertir le rectangle de sélection (world) en layer space
    const QRect normalizedRect = selectionRect.normalized();
    const QPoint topLeftLayer = worldToLayerSpace(normalizedRect.topLeft());
    const QPoint bottomRightLayer = worldToLayerSpace(normalizedRect.bottomRight());
    const QRect layerSpaceRect = QRect(topLeftLayer, bottomRightLayer).normalized();

    for (const ObjetPlace& obj : objects) {
        if (layerSpaceRect.intersects(obj.rectBounding())) {
            ids.append(obj.objectId);
        }
    }

    return ids;
}

QString ObjectLayer::objectIdAt(const QPoint& worldPos) const
{
    // 🎯 CORRECTION : Appliquer worldToLayerSpace pour convertir les coordonnées
    QPoint layerPos = worldToLayerSpace(worldPos);

    if (!getLayerExtent().contains(layerPos)) {
        return QString();
    }

    for (int i = objects.size() - 1; i >= 0; --i) {
        if (objects.at(i).rectBounding().contains(layerPos)) {
            return objects.at(i).objectId;
        }
    }

    return QString();
}

QRect ObjectLayer::boundingRectForObjects(const QStringList& objectIds) const
{
    if (objectIds.isEmpty()) {
        return QRect();
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    QRect result;
    bool first = true;

    for (const ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        if (first) {
            result = obj.rectBounding();
            first = false;
        } else {
            result = result.united(obj.rectBounding());
        }
    }

    // 🎯 CORRECTION : Convertir le résultat (en layer space) en world space
    if (!result.isNull()) {
        result.translate(m_offset);
    }

    return result;
}

bool ObjectLayer::moveObjectsBy(const QStringList& objectIds, const QPoint& delta)
{
    if (objectIds.isEmpty() || delta.isNull()) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    bool movedAny = false;

    for (ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        obj.centre += delta;
        movedAny = true;
    }

    if (movedAny) {
        redessinerCouche();
    }

    return movedAny;
}

// ============================================================================
// Rotation des objets
// ============================================================================

bool ObjectLayer::rotateObjectsBy(const QStringList& objectIds, float angleDelta)
{
    if (objectIds.isEmpty()) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    bool rotatedAny = false;

    for (ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        obj.rotation += angleDelta;
        while (obj.rotation >= 360.0f) {
            obj.rotation -= 360.0f;
        }
        while (obj.rotation < 0.0f) {
            obj.rotation += 360.0f;
        }
        rotatedAny = true;
    }

    if (rotatedAny) {
        redessinerCouche();
    }

    return rotatedAny;
}

bool ObjectLayer::rotateObjectsAroundCenter(const QStringList& objectIds, const QPointF& centerWorld, float angleDelta)
{
    if (objectIds.isEmpty()) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    bool rotatedAny = false;

    // Convertir le centre du monde vers l'espace de la couche
    QPointF centerLayer = centerWorld - QPointF(getOffset());

    for (ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        // Vecteur du centre vers l'objet
        QPointF relativePos = QPointF(obj.centre) - centerLayer;

        // Rotation autour du centre
        float angle = angleDelta * 3.14159265358979323846f / 180.0f;
        float cosA = std::cos(angle);
        float sinA = std::sin(angle);

        QPointF rotatedPos(
            relativePos.x() * cosA - relativePos.y() * sinA,
            relativePos.x() * sinA + relativePos.y() * cosA
        );

        // Mise à jour de la position
        obj.centre = (centerLayer + rotatedPos).toPoint();

        // Mise à jour de la rotation
        obj.rotation += angleDelta;
        while (obj.rotation >= 360.0f) {
            obj.rotation -= 360.0f;
        }
        while (obj.rotation < 0.0f) {
            obj.rotation += 360.0f;
        }

        rotatedAny = true;
    }

    if (rotatedAny) {
        redessinerCouche();
    }

    return rotatedAny;
}

bool ObjectLayer::setObjectRotation(const QString& objectId, float angle)
{
    int idx = indexOfObjectById(objectId);
    if (idx < 0) {
        return false;
    }

    while (angle >= 360.0f) {
        angle -= 360.0f;
    }
    while (angle < 0.0f) {
        angle += 360.0f;
    }

    objects[idx].rotation = angle;
    redessinerCouche();
    return true;
}

float ObjectLayer::getObjectRotation(const QString& objectId) const
{
    int idx = indexOfObjectById(objectId);
    if (idx < 0) {
        return 0.0f;
    }
    return objects[idx].rotation;
}

// ============================================================================
// Redimensionnement des objets
// ============================================================================

bool ObjectLayer::scaleObjectsBy(const QStringList& objectIds, float scaleFactor)
{
    if (objectIds.isEmpty() || scaleFactor <= 0.0f) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    bool scaledAny = false;

    for (ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        obj.scale *= scaleFactor;
        // Limiter l'échelle entre 0.1 et 5.0
        if (obj.scale < 0.1f) {
            obj.scale = 0.1f;
        } else if (obj.scale > 5.0f) {
            obj.scale = 5.0f;
        }
        scaledAny = true;
    }

    if (scaledAny) {
        redessinerCouche();
    }

    return scaledAny;
}

bool ObjectLayer::scaleObjectsAroundCenter(const QStringList& objectIds, const QPointF& centerWorld, float scaleFactor)
{
    if (objectIds.isEmpty() || scaleFactor <= 0.0f) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    const QRect extent = getLayerExtent();
    QStringList objectsToRemove;
    bool scaledAny = false;

    // Convertir le centre du monde vers l'espace de la couche
    QPointF centerLayer = centerWorld - QPointF(getOffset());

    for (ObjetPlace& obj : objects) {
        if (!idSet.contains(obj.objectId)) {
            continue;
        }

        // Vecteur du centre vers l'objet (position relative)
        QPointF relativePos = QPointF(obj.centre) - centerLayer;

        // Redimensionner la distance (position relative)
        relativePos *= scaleFactor;

        // Nouvelle position absolue
        QPointF newCenter = centerLayer + relativePos;
        obj.centre = newCenter.toPoint();

        // Redimensionner l'objet lui-même
        obj.scale *= scaleFactor;
        if (obj.scale < 0.1f) {
            obj.scale = 0.1f;
        } else if (obj.scale > 5.0f) {
            obj.scale = 5.0f;
        }

        // Vérifier si l'objet sort des limites de la couche
        if (!extent.contains(obj.centre)) {
            objectsToRemove.append(obj.objectId);
        }

        scaledAny = true;
    }

    // Supprimer les objets hors limites
    if (!objectsToRemove.isEmpty()) {
        removeObjectsByIds(objectsToRemove);
    } else if (scaledAny) {
        redessinerCouche();
    }

    return scaledAny;
}

bool ObjectLayer::setObjectScale(const QString& objectId, float scale)
{
    int idx = indexOfObjectById(objectId);
    if (idx < 0 || scale <= 0.0f) {
        return false;
    }

    // Limiter l'échelle
    if (scale < 0.1f) {
        scale = 0.1f;
    } else if (scale > 5.0f) {
        scale = 5.0f;
    }

    objects[idx].scale = scale;
    redessinerCouche();
    return true;
}

float ObjectLayer::getObjectScale(const QString& objectId) const
{
    int idx = indexOfObjectById(objectId);
    if (idx < 0) {
        return 1.0f;
    }
    return objects[idx].scale;
}

bool ObjectLayer::removeObjectsByIds(const QStringList& objectIds)
{
    if (objectIds.isEmpty()) {
        return false;
    }

    const QSet<QString> idSet(objectIds.begin(), objectIds.end());
    bool removedAny = false;

    for (int i = objects.size() - 1; i >= 0; --i) {
        if (!idSet.contains(objects.at(i).objectId)) {
            continue;
        }

        objects.removeAt(i);
        removedAny = true;
    }

    if (removedAny) {
        redessinerCouche();
    }

    return removedAny;
}

// ============================================================================
// Helpers internes de dessin des sprites
// ============================================================================

void ObjectLayer::dessinerUnSprite(QPainter &painter, const QPoint &centre, const QImage &sprite, const QString& objectId, float rotation, float scale)
{
    ObjetPlace nouvelObjet;
    nouvelObjet.objectId = objectId.isEmpty()
        ? QUuid::createUuid().toString(QUuid::WithoutBraces)
        : objectId;
    nouvelObjet.sprite = sprite;
    nouvelObjet.centre = centre;
    nouvelObjet.rotation = rotation;
    nouvelObjet.scale = scale;
    objects.append(nouvelObjet);

    painter.save();
    painter.translate(centre);
    painter.rotate(rotation);
    painter.scale(scale, scale);
    painter.translate(-sprite.width() / 2, -sprite.height() / 2);
    painter.drawImage(0, 0, sprite);
    painter.restore();
}

void ObjectLayer::dessinerLigneSprites(QPainter &painter, const QPoint &depart, const QPoint &arrivee, const QImage &sprite)
{
    float dx = arrivee.x() - depart.x();
    float dy = arrivee.y() - depart.y();
    float distance = std::sqrt((dx * dx) + (dy * dy));

    if (distance == 0.0f) {
        dessinerUnSprite(painter, arrivee, sprite);
        return;
    }

    float espacement = calculerEspacement(sprite.width());
    int nbEtapes = static_cast<int>(distance / espacement);

    for (int i = 0; i <= nbEtapes; ++i) {
        float distanceParcourue = i * espacement;
        float ratio = distanceParcourue / distance;

        QPoint pointActuel(
            depart.x() + static_cast<int>(dx * ratio),
            depart.y() + static_cast<int>(dy * ratio)
        );

        dessinerUnSprite(painter, pointActuel, sprite);
    }

    dessinerUnSprite(painter, arrivee, sprite);
}

QImage ObjectLayer::redimensionnerSprite(const QImage &spriteOriginal, int penWidth) {
    float echelle = penWidth / 5.0f;
    if (echelle <= 0.0f) echelle = 0.1f;

    int nouvelleLargeur = std::max(1, static_cast<int>(spriteOriginal.width() * echelle));
    int nouvelleHauteur = std::max(1, static_cast<int>(spriteOriginal.height() * echelle));

    return spriteOriginal.scaled(nouvelleLargeur, nouvelleHauteur,
                                 Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

// ============================================================================
// Helpers géométriques / sélection / gomme
// ============================================================================

bool ObjectLayer::trajectoireToucheHitbox(const QRect& hitbox, const QPoint& depart, const QPoint& arrivee, float distance) const
{
    if (distance == 0.0f) {
        return hitbox.contains(arrivee);
    }

    float dx = arrivee.x() - depart.x();
    float dy = arrivee.y() - depart.y();
    float pasDeVerification = 2.0f;
    int nbEtapes = static_cast<int>(distance / pasDeVerification);

    for (int j = 0; j <= nbEtapes; ++j) {
        float ratio = nbEtapes == 0 ? 0.0f : static_cast<float>(j) / nbEtapes;

        QPoint pointTest(
            depart.x() + static_cast<int>(dx * ratio),
            depart.y() + static_cast<int>(dy * ratio)
        );
        if (hitbox.contains(pointTest)) {
            return true;
        }
    }

    return false;
}

float ObjectLayer::calculerEspacement(int largeurSprite) {
    if (!spriteLoader) {
        return std::max(1.0f, static_cast<float>(largeurSprite));
    }

    float multiplicateur = spriteLoader->getEspacement();
    float espacement = largeurSprite * multiplicateur;

    return std::max(1.0f, espacement);
}

QRect ObjectLayer::obtenirHitboxGomme(const ObjetPlace& obj, float tailleGomme) const
{
    QRect hitbox = obj.rectBounding();

    int rayonGomme = static_cast<int>(tailleGomme / 2.0f);
    hitbox.adjust(-rayonGomme, -rayonGomme, rayonGomme, rayonGomme);

    return hitbox;
}

int ObjectLayer::indexOfObjectById(const QString& objectId) const
{
    for (int i = 0; i < objects.size(); ++i) {
        if (objects[i].objectId == objectId) {
            return i;
        }
    }

    return -1;
}

// ============================================================================
// Reconstruction visuelle complète de la couche
// ============================================================================

void ObjectLayer::redessinerCouche()
{
    getImage().fill(Qt::transparent);

    QPainter painter(&getImage());

    for (const ObjetPlace& obj : std::as_const(objects)) {
        painter.save();
        painter.translate(obj.centre);
        painter.rotate(obj.rotation);
        painter.scale(obj.scale, obj.scale);
        painter.translate(-obj.sprite.width() / 2, -obj.sprite.height() / 2);
        painter.drawImage(0, 0, obj.sprite);
        painter.restore();
    }
}

void ObjectLayer::addObjects(const QVector<ObjetPlace>& newObjects) {
    objects.append(newObjects);
    redessinerCouche();
}
