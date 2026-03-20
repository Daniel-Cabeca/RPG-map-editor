#include "layer.h"
#include "pixelLayer.h"
#include "objectLayer.h"
#include "layerType.h"

Layer::Layer()
{
    image = QImage(1500,1500, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
}

Layer::Layer(int id_, const QString& name_, int w, int h)
    : id(id_), name(name_), visibility(true), image(w, h, QImage::Format_ARGB32)
{
    image.fill(Qt::transparent);
}

void Layer::dessiner(const QPoint &, const QPoint &, const QPen &, StrokeShape) {}

void Layer::supprimer(const QPoint &, const QPoint &, float, StrokeShape) {}

LayerType Layer::getType() const
{
    if (dynamic_cast<const PixelLayer*>(this)) {
        return LayerType::Pixel;
    } else if (dynamic_cast<const ObjectLayer*>(this)) {
        return LayerType::Object;
    }
    return LayerType::unknown;
}

