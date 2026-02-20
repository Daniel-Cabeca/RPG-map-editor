#ifndef MINIMAP_H
#define MINIMAP_H

#include <QWidget>
#include "layermanager.h"
#include "mainwindow.h"

class Minimap : public QWidget {
    Q_OBJECT
public:
    explicit Minimap(LayerManager* layerManager, MainWindow* mainWindow, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QRectF fittedMapRect(double* outScale, QPointF* outOffset) const;


    LayerManager* m_layerManager;
    MainWindow* m_mainWindow;
};

#endif // MINIMAP_H
