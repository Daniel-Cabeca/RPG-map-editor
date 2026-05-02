#ifndef OUTILGOMME_H
#define OUTILGOMME_H

#include "outil.h"
#include <QPainter>

class outilgomme : public outil
{
public:
    outilgomme();

    void appliquer(const QPoint &point, Layer &currentLayer) override;

    StrokeShape getShape() const { return shape; }
    void setShape(StrokeShape newShape) { shape = newShape; }

    float getTailleCurseur() const override { return taille_curseur; }
    void setTailleCurseur(float newTailleCurseur) override { taille_curseur = newTailleCurseur; }

    void updateTailleCurseur(float add_to) override;

private:
    StrokeShape shape = StrokeShape::Round;
};

#endif // OUTILGOMME_H
