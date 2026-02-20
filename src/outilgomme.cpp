#include "outilgomme.h"

outilgomme::outilgomme() : outil()
{
    taille_curseur = 5.0;
    shape = EraserShape::Circle;
}

QVector<QPoint> outilgomme::appliquer(const QPoint &point, Couche &couche_actuelle)
{
    QVector<QPoint> pixelsChanged = couche_actuelle.supprimer(
        this->derniere_position,
        point,
        this->taille_curseur
        );

    this->derniere_position = point;
    return pixelsChanged;
}
