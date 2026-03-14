#ifndef COUCHE_PIXEL_H
#define COUCHE_PIXEL_H

#include "couche.h"

class couche_pixel : public Couche
{
public:
    couche_pixel();

    void dessiner(const QPoint &point, const QPoint &arrivee, const QImage &image);
    void supprimer(const QPoint &point, const QPoint &arrivee, float taille);

};

#endif // COUCHE_PIXEL_H
