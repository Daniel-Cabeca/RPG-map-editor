#include "minimap.h"
#include "mainwindow.h"
#include <QPainter>
#include <QMouseEvent>
#include <algorithm>



Minimap::Minimap(LayerManager* layerManager, MainWindow* mainWindow, QWidget *parent)
    : QWidget(parent), m_layerManager(layerManager), m_mainWindow(mainWindow) {

    // Taille fixe inspirée de ta V2
    setFixedSize(260, 180);
    setCursor(Qt::PointingHandCursor);
}

QRectF Minimap::fittedMapRect(double* outScale, QPointF* outOffset) const {
    if (!m_mainWindow) return QRectF();

    const double docW = m_mainWindow->getMapWidth();
    const double docH = m_mainWindow->getMapHeight();
    const double w = width();
    const double h = height();

    const double scale = std::min(w / docW, h / docH);
    const double drawW = docW * scale;
    const double drawH = docH * scale;

    QPointF off((w - drawW) * 0.5, (h - drawH) * 0.5);

    if (outScale) *outScale = scale;
    if (outOffset) *outOffset = off;

    return QRectF(off, QSizeF(drawW, drawH));
}

void Minimap::paintEvent(QPaintEvent *event) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    painter.fillRect(rect(), QColor(Qt::transparent));

    if (!m_layerManager || !m_mainWindow) return;

    double scale = 1.0;
    QPointF off;
    fittedMapRect(&scale, &off);

    painter.save();
    painter.translate(off);
    painter.scale(scale, scale);

    // 1. Même Damier pour la minimap
    static QPixmap checker(32, 32);
    static bool checkerInit = false;
    if (!checkerInit) {
        checker.fill(Qt::white);
        QPainter pC(&checker);
        pC.fillRect(0, 0, 16, 16, QColor(210, 210, 210));
        pC.fillRect(16, 16, 16, 16, QColor(210, 210, 210));
        pC.end();
        checkerInit = true;
    }
    painter.fillRect(QRectF(0, 0, 1500, 1500), QBrush(checker));

    for (Couche* couche : m_layerManager->getLayers()) {
        if (couche && couche->isVisible()) {
            painter.drawImage(QPointF(0,0), couche->getImage());
        }
    }

    painter.setPen(QPen(Qt::red, 2.0 / scale));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(0, 0, 1500, 1500));
    painter.restore();

    int offsetX = m_mainWindow->getOffsetX();
    int offsetY = m_mainWindow->getOffsetY();

    const double camX = m_mainWindow->getCamera().x();
    const double camY = m_mainWindow->getCamera().y();
    const double viewW = (m_mainWindow->width() - offsetX) / m_mainWindow->getZoom();
    const double viewH = (m_mainWindow->height() - offsetY) / m_mainWindow->getZoom();

    QRectF viewMini(off.x() + camX * scale,
                    off.y() + camY * scale,
                    viewW * scale,
                    viewH * scale);

    painter.setPen(QPen(QColor("#ffd54f"), 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(viewMini);

}
void Minimap::mousePressEvent(QMouseEvent* event) {
    if (!m_mainWindow) return;


    if (event->button() == Qt::LeftButton) {
        double scale = 1.0;
        QPointF off;
        fittedMapRect(&scale, &off);

        QPointF p = event->position();
        QPointF local = (p - off) / scale;

        m_mainWindow->centerOn(local);

        update();
    }
}
