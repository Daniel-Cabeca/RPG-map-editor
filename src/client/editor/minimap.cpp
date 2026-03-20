#include "minimap.h"
#include "editor/mainwindow.h"
#include "editor/layers/layermanager.h"
#include <QPainter>
#include <QMouseEvent>
#include <algorithm>

Minimap::Minimap(LayerManager* layerManager, MainWindow* mainWindow, QWidget *parent)
    : QWidget(parent), m_layerManager(layerManager), m_mainWindow(mainWindow)
{
    // Plus de setFixedSize : on laisse le conteneur décider de la taille
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(80, 60);
    setCursor(Qt::PointingHandCursor);
}

QRectF Minimap::fittedMapRect(double* outScale, QPointF* outOffset) const
{
    if (!m_mainWindow) return QRectF();

    const double docW  = m_mainWindow->getMapWidth();
    const double docH  = m_mainWindow->getMapHeight();
    const double w     = width();
    const double h     = height();
    const double scale = std::min(w / docW, h / docH);
    const double drawW = docW * scale;
    const double drawH = docH * scale;
    QPointF off((w - drawW) * 0.5, (h - drawH) * 0.5);

    if (outScale)  *outScale  = scale;
    if (outOffset) *outOffset = off;

    return QRectF(off, QSizeF(drawW, drawH));
}

void Minimap::navigateToScreenPos(const QPointF& pos)
{
    if (!m_mainWindow) return;
    double scale = 1.0;
    QPointF off;
    fittedMapRect(&scale, &off);
    const QPointF local = (pos - off) / scale;
    m_mainWindow->centerOn(local);
    update();
}

void Minimap::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(30, 31, 34));   // fond sombre propre

    if (!m_layerManager || !m_mainWindow) return;

    double scale = 1.0;
    QPointF off;
    fittedMapRect(&scale, &off);

    painter.save();
    painter.translate(off);
    painter.scale(scale, scale);

    // Damier transparence
    static QPixmap checker(32, 32);
    static bool checkerInit = false;
    if (!checkerInit) {
        checker.fill(Qt::white);
        QPainter pC(&checker);
        pC.fillRect(0,  0,  16, 16, QColor(210, 210, 210));
        pC.fillRect(16, 16, 16, 16, QColor(210, 210, 210));
        pC.end();
        checkerInit = true;
    }
    painter.fillRect(QRectF(0, 0, m_mainWindow->getMapWidth(), m_mainWindow->getMapHeight()), QBrush(checker));

    for (Layer* layer : m_layerManager->getLayers()) {
        if (layer && layer->isVisible()) {
            const QPoint layerOff = layer->getOffset();
            painter.drawImage(QPointF(layerOff.x(), layerOff.y()), layer->getImage());
        }
    }

    // Bordure rouge de la carte
    painter.setPen(QPen(Qt::red, 2.0 / scale));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(0, 0, m_mainWindow->getMapWidth(), m_mainWindow->getMapHeight()));
    painter.restore();

    // Cadre jaune = zone visible dans l'éditeur
    const int    offsetX = m_mainWindow->getOffsetX();
    const int    offsetY = m_mainWindow->getOffsetY();
    const double camX    = m_mainWindow->getCamera().x();
    const double camY    = m_mainWindow->getCamera().y();
    const double viewW   = (m_mainWindow->width()  - offsetX) / m_mainWindow->getZoom();
    const double viewH   = (m_mainWindow->height() - offsetY) / m_mainWindow->getZoom();

    const QRectF viewMini(off.x() + camX * scale,
                          off.y() + camY * scale,
                          viewW * scale,
                          viewH * scale);

    painter.setPen(QPen(QColor("#ffd54f"), 2));
    painter.setBrush(QColor(255, 213, 79, 30));   // léger fond jaune semi-transparent
    painter.drawRect(viewMini);
}

void Minimap::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
        navigateToScreenPos(event->position());
}

void Minimap::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() & Qt::LeftButton)
        navigateToScreenPos(event->position());
}