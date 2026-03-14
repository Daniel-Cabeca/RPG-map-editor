#ifndef COUCHE_OBJETS_H
#define COUCHE_OBJETS_H

#include "couche.h"
#include "sprite_loader.h"
#include <QVector>
#include <QRect>

struct ObjetPlace {
    QImage sprite;
    QPoint centre;

    // Calcule la boîte de collision (hitbox) du sprite
    QRect rectBounding() const {
        return QRect(centre.x() - sprite.width() / 2,
                     centre.y() - sprite.height() / 2,
                     sprite.width(),
                     sprite.height());
    }
};

class couche_objets : public Couche
{
public:
    couche_objets(sprite_loader* loader, int id_, const QString& name_, int w, int h);

    void dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen) override;
    void supprimer(const QPoint &point, const QPoint &arrivee, float taille) override;

private:
    sprite_loader* m_spriteLoader;

    QVector<ObjetPlace> mesObjets;

    QImage redimensionnerSprite(const QImage &spriteOriginal, int penWidth);
    void dessinerUnSprite(QPainter &painter, const QPoint &centre, const QImage &sprite);
    void dessinerLigneSprites(QPainter &painter, const QPoint &depart, const QPoint &arrivee, const QImage &sprite);
    float calculerEspacement(int largeurSprite);

    QRect obtenirHitboxGomme(const ObjetPlace& obj, float tailleGomme) const;
    bool trajectoireToucheHitbox(const QRect& hitbox, const QPoint& depart, const QPoint& arrivee, float distance) const;

    void redessinerCouche();
};

#endif // COUCHE_OBJETS_H
