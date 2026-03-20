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
        void appliquer(const QPoint &point, Layer& currentLayer) override;

        QColor getCouleur() const { return couleur; }
        void setCouleur(const QColor &newCouleur);

        float getOpacity() const { return couleur.alphaF(); }
        void setOpacity(float newOpacity);

        float getTailleCurseur() const override { return taille_curseur; }
        void setTailleCurseur(float newTailleCurseur) override;

        void updateTailleCurseur(float add_to) override;

        StrokeShape getShape() const;
        void setShape(StrokeShape newShape);


    private:
        //partie pixels
        QColor couleur = Qt::black;
        StrokeShape shape = StrokeShape::Round;
        Qt::PenCapStyle capStyle = Qt::RoundCap;
        Qt::PenJoinStyle joinStyle = Qt::RoundJoin;
        QPen pen;

        void updatePen();
    };


#endif // OUTILBROSSE_H
