#ifndef MINIMAP_H
#define MINIMAP_H

#include <QWidget>

class LayerManager;
class MainWindow;

class Minimap : public QWidget {
    Q_OBJECT
public:
    explicit Minimap(LayerManager* layerManager, MainWindow* mainWindow, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;   // ← AJOUTÉ pour drag

private:
    QRectF fittedMapRect(double* outScale, QPointF* outOffset) const;
    void navigateToScreenPos(const QPointF& pos);       // ← factorisation click+drag

    LayerManager* m_layerManager;
    MainWindow*   m_mainWindow;
};

#endif // MINIMAP_H