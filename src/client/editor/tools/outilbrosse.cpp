#include <QtGlobal>
#include "outilbrosse.h"

outilbrosse::outilbrosse() : outil()
{
    taille_curseur = 5.0;
    updatePen();
}

void outilbrosse::appliquer(const QPoint &point, Layer &currentLayer)
{
    currentLayer.dessiner(derniere_position, point, pen);
    this->derniere_position = point;
 }

void outilbrosse::setCouleur(const QColor &newCouleur)
{
    QColor couleurPreservee = newCouleur;
    couleurPreservee.setAlphaF(couleur.alphaF());
    couleur = couleurPreservee;
    updatePen();
}

void outilbrosse::setOpacity(float newOpacity)
{
    couleur.setAlphaF(qBound(0.0f, newOpacity, 1.0f));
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

