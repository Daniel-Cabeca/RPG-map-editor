#include "editor/mainwindow/minimap.h"
#include "editor/mainwindow.h"
#include "editor/layers/layermanager.h"
#include <QPainter>
#include <QMouseEvent>
#include <algorithm>

// ============================================================================
// Construction de la minimap
// ============================================================================

Minimap::Minimap(LayerManager* layerManager, MainWindow* mainWindow, QWidget *parent)
    : QWidget(parent), m_layerManager(layerManager), m_mainWindow(mainWindow)
{
    // La taille est pilotée par le conteneur parent.
    // On autorise donc l'expansion plutôt que de figer un format fixe.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(80, 60);

    // La minimap est interactive : le curseur indique qu'un clic est possible.
    setCursor(Qt::PointingHandCursor);
}

// ============================================================================
// Calcul de la zone de dessin de la carte dans la minimap
// ============================================================================

QRectF Minimap::fittedMapRect(double* outScale, QPointF* outOffset) const
{
    if (!m_mainWindow) return QRectF();

    // Dimensions réelles de la carte à afficher.
    const double docW  = m_mainWindow->getMapWidth();
    const double docH  = m_mainWindow->getMapHeight();

    // Dimensions disponibles dans le widget minimap.
    const double w     = width();
    const double h     = height();

    // On conserve les proportions de la carte en prenant le facteur limitant.
    const double scale = std::min(w / docW, h / docH);
    const double drawW = docW * scale;
    const double drawH = docH * scale;

    // Centre la carte dans la minimap si le ratio ne correspond pas exactement.
    QPointF off((w - drawW) * 0.5, (h - drawH) * 0.5);

    if (outScale)  *outScale  = scale;
    if (outOffset) *outOffset = off;

    return QRectF(off, QSizeF(drawW, drawH));
}

// ============================================================================
// Navigation depuis la minimap vers la vue principale
// ============================================================================

void Minimap::navigateToScreenPos(const QPointF& pos)
{
    if (!m_mainWindow) return;

    double scale = 1.0;
    QPointF off;
    fittedMapRect(&scale, &off);

    // Convertit la position cliquée dans la minimap vers les coordonnées locales
    // de la carte, puis recentre la vue principale à cet endroit.
    const QPointF local = (pos - off) / scale;
    m_mainWindow->centerOn(local);

    // Force le rafraîchissement pour mettre à jour le cadre de vue visible.
    update();
}

// ============================================================================
// Rendu de la minimap
// ============================================================================

void Minimap::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // Fond général de la minimap.
    painter.fillRect(rect(), QColor(30, 31, 34));

    if (!m_layerManager || !m_mainWindow) return;

    double scale = 1.0;
    QPointF off;
    fittedMapRect(&scale, &off);

    painter.save();
    painter.translate(off);
    painter.scale(scale, scale);

    // ------------------------------------------------------------------------
    // Dessin du fond transparent en damier
    // ------------------------------------------------------------------------

    // Le damier est construit une seule fois puis réutilisé entre les redraws.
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

    // ------------------------------------------------------------------------
    // Dessin des couches visibles
    // ------------------------------------------------------------------------

    for (Layer* layer : m_layerManager->getLayers()) {
        if (layer && layer->isVisible()) {
            // Chaque couche peut avoir un offset visuel propre.
            const QPoint layerOff = layer->getOffset();
            painter.drawImage(QPointF(layerOff.x(), layerOff.y()), layer->getImage());
        }
    }

    // ------------------------------------------------------------------------
    // Bordure de la carte complète
    // ------------------------------------------------------------------------

    painter.setPen(QPen(Qt::red, 2.0 / scale));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(0, 0, m_mainWindow->getMapWidth(), m_mainWindow->getMapHeight()));
    painter.restore();

    // ------------------------------------------------------------------------
    // Cadre représentant la zone actuellement visible dans l'éditeur principal
    // ------------------------------------------------------------------------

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
    painter.setBrush(QColor(255, 213, 79, 30));
    painter.drawRect(viewMini);
}

// ============================================================================
// Interaction souris
// ============================================================================

void Minimap::mousePressEvent(QMouseEvent* event)
{
    // Un clic gauche repositionne immédiatement la caméra principale.
    if (event->button() == Qt::LeftButton)
        navigateToScreenPos(event->position());
}

void Minimap::mouseMoveEvent(QMouseEvent* event)
{
    // Un glisser avec le bouton gauche maintenu permet de naviguer en continu.
    if (event->buttons() & Qt::LeftButton)
        navigateToScreenPos(event->position());
}
