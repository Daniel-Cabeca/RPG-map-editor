#ifndef COUCHE_H
#define COUCHE_H

#include <QImage>
#include <QPainter>
#include <QPen>

class Couche {
    public:
        Couche();
        Couche(int id_, const QString& name_, int w, int h);
        virtual ~Couche() = default;

        int getId() const { return id; }
        QString getName() const { return name; }
        void setName(QString newName) { name = newName; }

        bool isVisible() const { return visibility; }
        void toggleVisibility() { visibility = !visibility; }

        QImage& getImage() { return image; }
        void setImage(const QImage &newImage) { image = newImage;}

        virtual void dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen);
        virtual void supprimer(const QPoint &point, const QPoint &arrivee, float taille);

    private:
        int id = 0;
        QString name;
        bool visibility = true;
        QImage image;

    };
#endif // COUCHE_H
