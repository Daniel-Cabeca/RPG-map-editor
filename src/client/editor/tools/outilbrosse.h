#ifndef OUTILBROSSE_H
#define OUTILBROSSE_H

#include "outil.h"
#include <QColor>
#include <QPainter>
#include <QPen>

class outilbrosse : public outil {
    public:
        outilbrosse();
        //partie pixels
        void appliquer(const QPoint &point, Couche& couche_actuelle) override;

        QColor getCouleur() const { return couleur; }
        void setCouleur(const QColor &newCouleur);

        float getTailleCurseur() const override { return taille_curseur; }
        void setTailleCurseur(float newTailleCurseur) override;

        void updateTailleCurseur(float add_to) override;

        Qt::PenCapStyle getShape() const;
        void setShape(const Qt::PenCapStyle &newCapStyle);

        //partie objets

    private:
        //partie pixels
        QColor couleur = Qt::black;
        Qt::PenCapStyle capStyle = Qt::RoundCap;
        Qt::PenJoinStyle joinStyle = Qt::RoundJoin;
        QPen pen;

        //partie objets

        void updatePen();
    };


#endif // OUTILBROSSE_H
