#ifndef LAYERHANDLER_H
#define LAYERHANDLER_H

#include <QObject>

class LayerHandler : public QObject
{
    Q_OBJECT
public:
    explicit LayerHandler(QObject* parent = nullptr);
};

#endif // LAYERHANDLER_H
