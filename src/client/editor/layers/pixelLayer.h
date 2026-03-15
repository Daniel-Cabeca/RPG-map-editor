#ifndef PIXELLAYER_H
#define PIXELLAYER_H

#include <QImage>
#include <QPainter>
#include <QPen>

#include "layer.h"

class PixelLayer : public Layer {
public:
    PixelLayer();
    PixelLayer(int id_, const QString& name_, int w = 1500, int h = 1500);
    virtual ~PixelLayer() = default;

    
    void dessiner(const QPoint& start, const QPoint& end, const QPen& pen) override;
    void supprimer(const QPoint& start, const QPoint& end, float size) override;
};

#endif // PIXELLAYER_H