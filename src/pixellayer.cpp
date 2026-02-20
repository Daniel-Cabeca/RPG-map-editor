#include "pixellayer.h"

#include <QtGlobal>  // pour Qt::transparent



PixelLayer::PixelLayer(int id_, const QString& name_, int w, int h)
    : id(id_), name(name_), visible(true), image(w, h, QImage::Format_ARGB32)
{
    image.fill(Qt::transparent);
} // <-- pas de point-virgule ici
