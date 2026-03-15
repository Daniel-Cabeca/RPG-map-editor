#include "couche_objets.h"
#include <cmath>

couche_objets::couche_objets(sprite_loader* loader, int id_, const QString& name_, int w, int h)
    : Couche(id_, name_, w, h), m_spriteLoader(loader) {}

void couche_objets::dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen) {
    if (!m_spriteLoader) return;

    QImage spriteOriginal = m_spriteLoader->get_selectedSprite();
    if (spriteOriginal.isNull()) return;

    //mise à l'échelle
    QImage spriteActuel = redimensionnerSprite(spriteOriginal, pen.width());

    QPainter painter(&getImage());

    if (point == arrivee) {
        dessinerUnSprite(painter, arrivee, spriteActuel);
    } else {
        dessinerLigneSprites(painter, point, arrivee, spriteActuel);
    }
}

void couche_objets::dessinerUnSprite(QPainter &painter, const QPoint &centre, const QImage &sprite) {
    //sauvegarde l'objet dans notre mémoire (la liste)
    ObjetPlace nouvelObjet;
    nouvelObjet.sprite = sprite;
    nouvelObjet.centre = centre;
    mesObjets.append(nouvelObjet);

    //dessine visuellement
    int x = centre.x() - (sprite.width() / 2);
    int y = centre.y() - (sprite.height() / 2);
    painter.drawImage(x, y, sprite);
}


void couche_objets::redessinerCouche() {
    getImage().fill(Qt::transparent);

    QPainter painter(&getImage());

    //redessine tous les objets de la liste un par un
    for (const ObjetPlace& obj : std::as_const(mesObjets)) {
        int x = obj.centre.x() - (obj.sprite.width() / 2);
        int y = obj.centre.y() - (obj.sprite.height() / 2);
        painter.drawImage(x, y, obj.sprite);
    }
}


QRect couche_objets::obtenirHitboxGomme(const ObjetPlace& obj, float tailleGomme) const {
    QRect hitbox = obj.rectBounding();

    // On agrandit la hitbox en fonction de la taille de la gomme
    int rayonGomme = static_cast<int>(tailleGomme / 2.0f);
    hitbox.adjust(-rayonGomme, -rayonGomme, rayonGomme, rayonGomme);

    return hitbox;
}

bool couche_objets::trajectoireToucheHitbox(const QRect& hitbox, const QPoint& depart, const QPoint& arrivee, float distance) const {
    if (distance == 0.0f) {
        return hitbox.contains(arrivee);
    }

    float dx = arrivee.x() - depart.x();
    float dy = arrivee.y() - depart.y();
    float pasDeVerification = 2.0f;
    int nbEtapes = static_cast<int>(distance / pasDeVerification);

    for (int j = 0; j <= nbEtapes; ++j) {
        float ratio = static_cast<float>(j) / nbEtapes;

        QPoint pointTest(
            depart.x() + (dx * ratio),
            depart.y() + (dy * ratio)
            );
        if (hitbox.contains(pointTest)) {
            return true;
        }
    }

    return false; //trait est passé à côté
}


void couche_objets::supprimer(const QPoint &point, const QPoint &arrivee, float taille) {
    bool objetSupprime = false;

    float dx = arrivee.x() - point.x();
    float dy = arrivee.y() - point.y();
    float distance = std::sqrt((dx * dx) + (dy * dy));

    // On parcourt la liste à l'envers
    for (int i = mesObjets.size() - 1; i >= 0; --i) {

        QRect hitbox = obtenirHitboxGomme(mesObjets.at(i), taille);

        if (trajectoireToucheHitbox(hitbox, point, arrivee, distance)) {
            mesObjets.removeAt(i);
            objetSupprime = true;
        }
    }

    if (objetSupprime) {
        redessinerCouche();
    }
}

QImage couche_objets::redimensionnerSprite(const QImage &spriteOriginal, int penWidth) {
    float echelle = penWidth / 5.0f;
    if (echelle <= 0.0f) echelle = 0.1f;

    int nouvelleLargeur = std::max(1, static_cast<int>(spriteOriginal.width() * echelle));
    int nouvelleHauteur = std::max(1, static_cast<int>(spriteOriginal.height() * echelle));

    return spriteOriginal.scaled(nouvelleLargeur, nouvelleHauteur,
                                 Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void couche_objets::dessinerLigneSprites(QPainter &painter, const QPoint &depart, const QPoint &arrivee, const QImage &sprite) {
    float dx = arrivee.x() - depart.x();
    float dy = arrivee.y() - depart.y();
    float distance = std::sqrt((dx * dx) + (dy * dy));

    if (distance == 0.0f) { //sécurité
        dessinerUnSprite(painter, arrivee, sprite);
        return;
    }

    float espacement = calculerEspacement(sprite.width());

    int nbEtapes = static_cast<int>(distance / espacement);

    for (int i = 0; i <= nbEtapes; ++i) {
        // On recalcule la distance parcourue à chaque itération
        float distanceParcourue = i * espacement;
        float ratio = distanceParcourue / distance;

        QPoint pointActuel(
            depart.x() + (dx * ratio),
            depart.y() + (dy * ratio)
            );

        dessinerUnSprite(painter, pointActuel, sprite);
    }

    //s'assurer qu'un sprite est toujours placé exactement à l'arrivée
    dessinerUnSprite(painter, arrivee, sprite);
}

float couche_objets::calculerEspacement(int largeurSprite) {
    if (!m_spriteLoader) {
        return std::max(1.0f, static_cast<float>(largeurSprite));
    }

    float multiplicateur = m_spriteLoader->getEspacement();
    float espacement = largeurSprite * multiplicateur;

    //l'espacement ne doit jamais être inférieur à 1 pixel
    return std::max(1.0f, espacement);
}
