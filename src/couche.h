#ifndef COUCHE_H
#define COUCHE_H

#include <QImage>
#include <QPainter>
#include <QPen>

class Couche
{
public:
    Couche();
    Couche(int id_, const QString& name_, int w, int h);

    int getId() const { return id; }
    QString getName() const { return name; }
    void setName(QString newName) { name = newName; }

    bool isVisible() const { return visibility; }
    void toggleVisibility() { visibility = !visibility; }

    QImage& getImage() { return image; }
    void setImage(const QImage &newImage) { image=newImage;}

    QVector<QPoint> dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen);
    QVector<QPoint> supprimer(const QPoint &point, const QPoint &arrivee, float taille);

private:
    int id;
    QString name;
    bool visibility;
    QImage image;
    QVector<QPoint> getLinePixelsExact(QPoint p1, QPoint p2, int penWidth = 100);

};
#endif // COUCHE_H
