#include "pixelLayer.h"

#include <QPainterPath>
#include <QPolygonF>
#include <QtGlobal>
#include <cmath>

namespace {

QPainterPath buildStrokeShapePath(const QPointF& center, float size, StrokeShape shape)
{
    const qreal effectiveSize = std::max<qreal>(1.0, size);
    const qreal half = effectiveSize / 2.0;

    QPainterPath path;
    switch (shape) {
    case StrokeShape::Square:
        path.addRect(QRectF(center.x() - half, center.y() - half, effectiveSize, effectiveSize));
        break;

    case StrokeShape::Diamond: {
        QPolygonF diamond;
        diamond << QPointF(center.x(), center.y() - half)
                << QPointF(center.x() + half, center.y())
                << QPointF(center.x(), center.y() + half)
                << QPointF(center.x() - half, center.y());
        path.addPolygon(diamond);
        path.closeSubpath();
        break;
    }

    case StrokeShape::Round:
    default:
        path.addEllipse(center, half, half);
        break;
    }

    return path;
}

void paintStroke(QImage& image,
                 const QPoint& start,
                 const QPoint& end,
                 float size,
                 const QColor& color,
                 StrokeShape shape,
                 QPainter::CompositionMode compositionMode)
{
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setCompositionMode(compositionMode);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);

    const QPointF from(start);
    const QPointF to(end);

    const qreal dx = to.x() - from.x();
    const qreal dy = to.y() - from.y();
    const qreal distance = std::hypot(dx, dy);
    const qreal step = std::max<qreal>(1.0, std::max<qreal>(1.0, size) / 4.0);
    const int samples = std::max(1, static_cast<int>(std::ceil(distance / step)));

    for (int i = 0; i <= samples; ++i) {
        const qreal t = (samples == 0) ? 0.0 : static_cast<qreal>(i) / samples;
        const QPointF center(from.x() + dx * t, from.y() + dy * t);
        painter.drawPath(buildStrokeShapePath(center, size, shape));
    }
}

} // namespace

PixelLayer::PixelLayer()
    : Layer() {}

PixelLayer::PixelLayer(int id_, const QString& name_, int w, int h)
    : Layer(id_, name_, w, h) {}

void PixelLayer::dessiner(const QPoint& start, const QPoint& end, const QPen& pen, StrokeShape shape)
{
    paintStroke(image,
                start,
                end,
                static_cast<float>(std::max(1, pen.width())),
                pen.color(),
                shape,
                QPainter::CompositionMode_SourceOver);
}

void PixelLayer::supprimer(const QPoint& start, const QPoint& end, float size, StrokeShape shape)
{
    paintStroke(image,
                start,
                end,
                std::max(1.0f, size),
                QColor(0, 0, 0, 255),
                shape,
                QPainter::CompositionMode_Clear);
}
