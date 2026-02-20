#ifndef OUTILGOMME_H
#define OUTILGOMME_H

#include "outil.h"
#include <QPainter>
#include <QVector>

enum class EraserShape {
    Circle,
    Square,
    Line
};

class outilgomme : public outil
{
public:
    outilgomme();

    QVector<QPoint> appliquer(const QPoint &point, Couche &couche_actuelle) override;

    EraserShape getShape() const { return shape; }
    void setShape(EraserShape newShape) { shape = newShape; }

    float getTailleCurseur() const override { return taille_curseur; }
    void setTailleCurseur(float newTailleCurseur) override { taille_curseur = newTailleCurseur; }

private:
    EraserShape shape = EraserShape::Circle;
};

#endif // OUTILGOMME_H
