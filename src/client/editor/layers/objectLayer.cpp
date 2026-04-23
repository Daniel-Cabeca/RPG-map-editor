#include "objectLayer.h"
#include <cmath>
#include <QPainterPath>
#include <QPolygonF>
#include <QSet>
#include <QUuid>
#include <QTransform>

// ============================================================================
// Fonctions auxiliaires locales au fichier
// ============================================================================

namespace {

QPainterPath buildFootprintPath(const QPointF& center, float size, StrokeShape shape)
{
    // Empêche la création d'une empreinte dégénérée lorsque la taille demandée
    // est trop petite ou nulle.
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
    // Impossible de peindre des objets si aucun chargeur de sprites n'est lié.
    if (!spriteLoader) return;

    // 🎯 CONVERSION WORLD → LAYER SPACE + CLIPPING
    QPoint layerStart, layerEnd;
    bool startInLayer, endInLayer;

    clampStrokeToLayerExtent(point, arrivee, layerStart, layerEnd, startInLayer, endInLayer);

    // Si AUCUN des deux points n'est dans le calque, ignorer le trait
    if (!startInLayer && !endInLayer) {
        return;
    }

    QImage spriteOriginal = spriteLoader->get_selectedSprite();
    if (spriteOriginal.isNull()) return;

    // Adapte la taille du sprite à l'épaisseur de pinceau actuellement utilisée.
    QImage spriteActuel = redimensionnerSprite(spriteOriginal, pen.width());

    QPainter painter(&getImage());

    // Un clic simple pose un seul sprite ; un glisser trace une ligne de sprites.
    if (layerStart == layerEnd) {
        dessinerUnSprite(painter, layerEnd, spriteActuel);
    } else {
        dessinerLigneSprites(painter, layerStart, layerEnd, spriteActuel);
    }
}

void ObjectLayer::supprimer(const QPoint &point, const QPoint &arrivee, float taille, StrokeShape shape)
{
    // 🎯 CONVERSION WORLD → LAYER SPACE + CLIPPING
    QPoint layerStart, layerEnd;
    bool startInLayer, endInLayer;

    clampStrokeToLayerExtent(point, arrivee, layerStart, layerEnd, startInLayer, endInLayer);

    // Si AUCUN des deux points n'est dans le calque, ignorer le trait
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

    // On échantillonne la trajectoire de la gomme pour détecter les objets
    // rencontrés tout au long du trait, et pas uniquement à ses extrémités.
    const float step = std::max(1.0f, std::max(1.0f, taille) / 4.0f);
    const int samples = std::max(1, static_cast<int>(std::ceil(distance / step)));

    // Parcours inverse pour pouvoir supprimer sans invalider les indices restants.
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
        // Recompose l'image de la couche à partir des objets encore présents.
        redessinerCouche();
    }

    return removedIds;
}

// ============================================================================
// Placement explicite d'objets avec clipping
// ============================================================================

bool ObjectLayer::placeSpriteAt(int spriteIndex, const QPoint& center, int penWidth, const QString& objectId)
{
    if (!spriteLoader) {
        return false;
    }

    return placeSpriteImageAt(spriteLoader->getSprite(spriteIndex), center, penWidth, objectId);
}

bool ObjectLayer::placeSpriteImageAt(const QImage& spriteOriginal, const QPoint& center, int penWidth, const QString& objectId)
{
    return placeSpriteImageAtLayerPos(spriteOriginal, worldToLayerSpace(center), penWidth, objectId);
}

bool ObjectLayer::placeSpriteImageAtLayerPos(const QImage& spriteOriginal, const QPoint& layerCenter, int penWidth, const QString& objectId)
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
    dessinerUnSprite(painter, layerCenter, spriteActuel, objectId);
    return true;
}

// ============================================================================
// Requêtes utilitaires sur les objets de la couche
// ============================================================================

QStringList ObjectLayer::objectIdsInRect(const QRect& selectionRect) const
{
    QStringList ids;
    const QRect normalized = selectionRect.normalized();

    // Un objet est retenu dès que sa boîte englobante intersecte le rectangle.
    for (const ObjetPlace& obj : objects) {
        if (normalized.intersects(obj.rectBounding())) {
            ids.append(obj.objectId);
        }
    }

    return ids;
}

QString ObjectLayer::objectIdAt(const QPoint& worldPos) const
{
    // 🎯 CONVERSION WORLD → LAYER SPACE
    QPoint layerPos = worldToLayerSpace(worldPos);

    // Vérifier que le point est dans le calque
    if (!getLayerExtent().contains(layerPos)) {
        return QString();
    }

    // Parcours inverse pour récupérer l'objet visuellement au-dessus si plusieurs
    // boîtes se recouvrent au même endroit.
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

// ✨ NOUVEAU : rotation des objets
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
        // Normaliser l'angle entre 0 et 360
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

    // Normaliser l'angle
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

void ObjectLayer::dessinerUnSprite(QPainter &painter, const QPoint &centre, const QImage &sprite, const QString& objectId, float rotation)
{
    // Sauvegarde l'objet dans la structure mémoire de la couche.
    ObjetPlace nouvelObjet;
    nouvelObjet.objectId = objectId.isEmpty()
        ? QUuid::createUuid().toString(QUuid::WithoutBraces)
        : objectId;
    nouvelObjet.sprite = sprite;
    nouvelObjet.centre = centre;
    nouvelObjet.rotation = rotation;
    objects.append(nouvelObjet);

    // Dessine ensuite visuellement le sprite avec rotation.
    painter.save();
    painter.translate(centre);
    painter.rotate(rotation);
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
        // Sécurité en cas de glisser nul : on retombe sur un placement simple.
        dessinerUnSprite(painter, arrivee, sprite);
        return;
    }

    float espacement = calculerEspacement(sprite.width());
    int nbEtapes = static_cast<int>(distance / espacement);

    for (int i = 0; i <= nbEtapes; ++i) {
        // Recalcule la position courante le long de la trajectoire en fonction
        // de l'espacement souhaité entre deux sprites successifs.
        float distanceParcourue = i * espacement;
        float ratio = distanceParcourue / distance;

        QPoint pointActuel(
            depart.x() + (dx * ratio),
            depart.y() + (dy * ratio)
            );

        dessinerUnSprite(painter, pointActuel, sprite);
    }

    // S'assure qu'un sprite est toujours placé exactement sur le point d'arrivée.
    dessinerUnSprite(painter, arrivee, sprite);
}

QImage ObjectLayer::redimensionnerSprite(const QImage &spriteOriginal, int penWidth) {
    // Le facteur 5.0f sert ici de référence empirique pour relier la largeur du
    // pinceau à la taille affichée des sprites.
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
            depart.x() + (dx * ratio),
            depart.y() + (dy * ratio)
            );
        if (hitbox.contains(pointTest)) {
            return true;
        }
    }

    return false; // Le trait est passé à côté de la hitbox.
}

float ObjectLayer::calculerEspacement(int largeurSprite) {
    if (!spriteLoader) {
        return std::max(1.0f, static_cast<float>(largeurSprite));
    }

    float multiplicateur = spriteLoader->getEspacement();
    float espacement = largeurSprite * multiplicateur;

    // L'espacement ne doit jamais être inférieur à 1 pixel.
    return std::max(1.0f, espacement);
}

QRect ObjectLayer::obtenirHitboxGomme(const ObjetPlace& obj, float tailleGomme) const
{
    QRect hitbox = obj.rectBounding();

    // Élargit la zone de collision pour tenir compte de la taille réelle de la gomme.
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

    // Redessine tous les objets mémorisés dans leur ordre courant.
    for (const ObjetPlace& obj : std::as_const(objects)) {
        painter.save();
        painter.translate(obj.centre);
        painter.rotate(obj.rotation);
        painter.translate(-obj.sprite.width() / 2, -obj.sprite.height() / 2);
        painter.drawImage(0, 0, obj.sprite);
        painter.restore();
    }
}