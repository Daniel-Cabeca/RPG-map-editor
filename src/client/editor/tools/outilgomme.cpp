#include "outilgomme.h"

outilgomme::outilgomme() : outil()
{
    taille_curseur = 5.0;
    shape = StrokeShape::Round;
}

void outilgomme::appliquer(const QPoint &point, Layer &currentLayer)
{
    currentLayer.supprimer(
        this->derniere_position,
        point,
        this->taille_curseur,
        this->shape
    );

    this->derniere_position = point;
}


void outilgomme::updateTailleCurseur(float add_to)
{
    float taille_actuelle = this-> getTailleCurseur();
    this-> setTailleCurseur(taille_actuelle + add_to);
}
