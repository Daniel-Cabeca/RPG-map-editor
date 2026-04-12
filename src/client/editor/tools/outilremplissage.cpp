#include "outilremplissage.h"

outilremplissage::outilremplissage() : outil() {
    couleur = Qt::white;
}

void outilremplissage::appliquer(const QPoint &point, Layer &currentLayer)
{
    currentLayer.fill(point, couleur);
}

QColor outilremplissage::getCouleur() const
{
    return couleur;
}

void outilremplissage::setCouleur(const QColor &newCouleur)
{
    couleur = newCouleur;
}
