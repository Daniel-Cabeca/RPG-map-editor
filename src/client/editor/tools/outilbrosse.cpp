#include "outilbrosse.h"

outilbrosse::outilbrosse() : outil()
{
    taille_curseur = 5.0;
    updatePen();
}

void outilbrosse::appliquer(const QPoint &point, Couche &couche_actuelle)
{
    couche_actuelle.dessiner(derniere_position, point, pen);
    this->derniere_position = point;
 }

void outilbrosse::setCouleur(const QColor &newCouleur)
{
    couleur = newCouleur;
    updatePen();
}

void outilbrosse::updatePen()
{
    pen.setColor(couleur);
    pen.setWidth(static_cast<int>(taille_curseur));
    pen.setCapStyle(capStyle);
    pen.setJoinStyle(joinStyle);
}

void outilbrosse::setTailleCurseur(float newTailleCurseur)
{
    taille_curseur = newTailleCurseur;
    updatePen();
}

void outilbrosse::updateTailleCurseur(float add_to)
{
    float taille_actuelle = this-> getTailleCurseur();
    this-> setTailleCurseur(taille_actuelle + add_to);
}


Qt::PenCapStyle outilbrosse::getShape() const
{
    return capStyle;
}

void outilbrosse::setShape(const Qt::PenCapStyle &newCapStyle)
{
    capStyle = newCapStyle;
    updatePen();
}

