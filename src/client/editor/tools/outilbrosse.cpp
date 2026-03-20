#include <QtGlobal>
#include "outilbrosse.h"

outilbrosse::outilbrosse() : outil()
{
    taille_curseur = 5.0;
    updatePen();
}

void outilbrosse::appliquer(const QPoint &point, Layer &currentLayer)
{
    currentLayer.dessiner(derniere_position, point, pen, shape);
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

    switch (shape) {
    case StrokeShape::Square:
        capStyle = Qt::SquareCap;
        joinStyle = Qt::MiterJoin;
        break;
    case StrokeShape::Diamond:
        capStyle = Qt::SquareCap;
        joinStyle = Qt::BevelJoin;
        break;
    case StrokeShape::Round:
    default:
        capStyle = Qt::RoundCap;
        joinStyle = Qt::RoundJoin;
        break;
    }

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


StrokeShape outilbrosse::getShape() const
{
    return shape;
}

void outilbrosse::setShape(StrokeShape newShape)
{
    shape = newShape;
    updatePen();
}

