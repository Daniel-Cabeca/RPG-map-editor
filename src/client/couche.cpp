#include "couche.h"

Couche::Couche()
{
    image = QImage(1500,1500, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
}

Couche::Couche(int id_, const QString& name_, int w, int h)
    : id(id_), name(name_), visibility(true), image(w, h, QImage::Format_ARGB32)
{
    image.fill(Qt::transparent);
}


void Couche::dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen)
{
    QPainter painter(&image);
    painter.setPen(pen);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.drawLine(point, arrivee);
}

void Couche::supprimer(const QPoint &point, const QPoint &arrivee, float taille)
{
    QPainter painter(&image);

    QPen pen(Qt::white);
    pen.setWidth(static_cast<int>(taille));
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);

    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.drawLine(point,arrivee);
}
