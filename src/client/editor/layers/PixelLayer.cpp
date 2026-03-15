#include "PixelLayer.h"

PixelLayer::PixelLayer()
    : Layer() {}

PixelLayer::PixelLayer(int id_, const QString& name_, int w, int h)
    : Layer(id_, name_, w, h) {}

void PixelLayer::dessiner(const QPoint& start, const QPoint& end, const QPen& pen)
{
    QPainter painter(&image);
    painter.setPen(pen);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.drawLine(start, end);
}

void PixelLayer::supprimer(const QPoint& start, const QPoint& end, float size)
{
    QPainter painter(&image);

    QPen pen(Qt::white);
    pen.setWidth(static_cast<int>(size));
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);

    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.drawLine(start, end);
}