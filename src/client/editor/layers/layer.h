#ifndef LAYER_H
#define LAYER_H

#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPoint>
#include <QString>
#include "layerType.h"

class Layer {
    /* Abstract class for layers */

    public:
        Layer();
        Layer(int id_, const QString& name_, int w, int h);
        virtual ~Layer() = default;

        // Getters 
        int getId() const { return id; }
        QString getName() const { return name; }
        bool isVisible() const { return visibility; }
        QImage& getImage() { return image; }
        LayerType getType() const;

        // Setters
        void setName(QString newName) { name = newName; }
        void toggleVisibility() { visibility = !visibility; }
        void setImage(const QImage &newImage) { image = newImage;}

        virtual void dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen);
        virtual void supprimer(const QPoint &point, const QPoint &arrivee, float taille);

    protected:
        int id = 0;
        QString name;
        bool visibility = true;
        QImage image;

    };
#endif // Layer_H
