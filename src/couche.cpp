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


QVector<QPoint> Couche::dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen)
{
    QPainter painter(&image);
    painter.setPen(pen);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.drawLine(point, arrivee);

    return getLinePixelsExact(point, arrivee, pen.width());
}

QVector<QPoint> Couche::supprimer(const QPoint &point, const QPoint &arrivee, float taille)
{
    QPainter painter(&image);
    QPen pen(Qt::white);
    pen.setWidth(taille);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);

    painter.setCompositionMode(QPainter::CompositionMode_Clear);

    painter.drawLine(point,arrivee);

    return getLinePixelsExact(point, arrivee, static_cast<int>(taille));

}

QVector<QPoint> Couche::getLinePixelsExact(QPoint p1, QPoint p2, int penWidth) {
    QRect rect = QRect(p1, p2).normalized().adjusted(-penWidth, -penWidth, penWidth, penWidth); //créé un rectangle légérement plus grand que la zone de dessin

    QImage miniCanvas(rect.size(), QImage::Format_ARGB32);
    miniCanvas.fill(Qt::transparent);

    QPainter painter(&miniCanvas);
    painter.setPen(QPen(Qt::black, penWidth));
    painter.drawLine(p1 - rect.topLeft(), p2 - rect.topLeft());
    painter.end();

    QVector<QPoint> points;
    for (int y = 0; y < miniCanvas.height(); ++y) {
        for (int x = 0; x < miniCanvas.width(); ++x) {
            if (miniCanvas.pixelColor(x, y).alpha() > 0) {
                points.append(QPoint(x, y) + rect.topLeft());
            }
        }
    }
    return points;
}
