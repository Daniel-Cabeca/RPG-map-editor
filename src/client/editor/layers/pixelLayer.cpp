#include "pixelLayer.h"

#include <QPainterPath>
#include <QPolygonF>
#include <QtGlobal>
#include <cmath>
#include <QStack>

namespace {

// ============================================================================
// Fonctions utilitaires locales pour le tracé des coups de pinceau
// ============================================================================

QPainterPath buildStrokeShapePath(const QPointF& center, float size, StrokeShape shape)
{
    // Garantit une taille minimale strictement positive pour éviter
    // les formes dégénérées lors du rendu.
    const qreal effectiveSize = std::max<qreal>(1.0, size);
    const qreal half = effectiveSize / 2.0;

    QPainterPath path;

    // Pour une taille minimale, on force un pixel plein afin qu'un clic
    // ponctuel (brosse ou gomme) affecte toujours au moins un pixel,
    // quelle que soit la forme demandée.
    if (effectiveSize <= 1.0) {
        path.addRect(QRectF(std::floor(center.x()), std::floor(center.y()), 1.0, 1.0));
        return path;
    }

    switch (shape) {
    case StrokeShape::Square:
        // Construit un carré centré sur le point courant de l'échantillon.
        path.addRect(QRectF(center.x() - half, center.y() - half, effectiveSize, effectiveSize));
        break;

    case StrokeShape::Diamond: {
        // Construit un losange centré sur le point courant.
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
        // Forme par défaut : disque centré sur le point courant.
        path.addEllipse(center, half, half);
        break;
    }

    return path;
} //end namespace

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

    //Configurer le stylo (QPen)
    QPen pen(color);
    pen.setWidthF(std::max(1.0f, size));
    pen.setJoinStyle(Qt::RoundJoin); // Pour que les angles soient doux

    //Définir la forme de la brosse via le CapStyle
    switch (shape) {
    case StrokeShape::Square:
        pen.setCapStyle(Qt::SquareCap);
        break;
    case StrokeShape::Round:
    default:
        pen.setCapStyle(Qt::RoundCap);
        break;
    }

    painter.setPen(pen);

    //Dessiner la ligne en UN SEUL appel
    //QPainter gère nativement le cas où start == end en dessinant juste un point (cap).
    painter.drawLine(start, end);

    // --- GESTION DU LOSANGE (Cas particulier) ---
    if (shape == StrokeShape::Diamond) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);

        const QPointF from(start);
        const QPointF to(end);
        const qreal dx = to.x() - from.x();
        const qreal dy = to.y() - from.y();
        const qreal distance = std::hypot(dx, dy);

        const qreal step = std::max<qreal>(1.0, std::max<qreal>(1.0, size) / 4.0);
        const int samples = (distance <= 0.0) ? 0 : std::max(1, static_cast<int>(std::ceil(distance / step)));

        for (int i = 0; i <= samples; ++i) {
            const qreal t = (samples == 0) ? 0.0 : static_cast<qreal>(i) / samples;
            const QPointF center(from.x() + dx * t, from.y() + dy * t);

            // Code inliné pour le losange pour éviter d'appeler buildStrokeShapePath
            const qreal half = size / 2.0;
            QPolygonF diamond;
            diamond << QPointF(center.x(), center.y() - half)
                    << QPointF(center.x() + half, center.y())
                    << QPointF(center.x(), center.y() + half)
                    << QPointF(center.x() - half, center.y());
            painter.drawPolygon(diamond);
        }
    }
}

}
// ============================================================================
// Construction de la couche pixel
// ============================================================================

PixelLayer::PixelLayer()
    : Layer() {}

PixelLayer::PixelLayer(int id_, const QString& name_, int w, int h)
    : Layer(id_, name_, w, h) {}

// ============================================================================
// Dessin sur la couche pixel
// ============================================================================

void PixelLayer::dessiner(const QPoint& start, const QPoint& end, const QPen& pen, StrokeShape shape)
{
    // Utilise le mode SourceOver pour peindre normalement par-dessus
    // le contenu déjà présent sur l'image.
    paintStroke(image,
                start,
                end,
                static_cast<float>(std::max(1, pen.width())),
                pen.color(),
                shape,
                QPainter::CompositionMode_SourceOver);
}

// ============================================================================
// Suppression / effacement sur la couche pixel
// ============================================================================

void PixelLayer::supprimer(const QPoint& start, const QPoint& end, float size, StrokeShape shape)
{
    // Utilise le mode Clear pour rendre transparente la zone couverte
    // par le coup de gomme.
    paintStroke(image,
                start,
                end,
                std::max(1.0f, size),
                QColor(0, 0, 0, 255),
                shape,
                QPainter::CompositionMode_Clear);
}

void PixelLayer::fill(QPoint startPoint, QColor newColor) {
    QColor targetColor = image.pixelColor(startPoint); //point de départ

    if (targetColor == newColor) return;

    QStack<QPoint> stack;
    stack.push(startPoint);

    while (!stack.isEmpty()) {
        QPoint p = stack.pop();
        int x = p.x();
        int y = p.y();

        // On remonte vers la gauche
        while (x >= 0 && image.pixelColor(x, y) == targetColor) {
            x--;
        }
        x++;

        bool spanAbove = false;
        bool spanBelow = false;

        // On avance vers la droite
        while (x < image.width() && image.pixelColor(x, y) == targetColor) {
            image.setPixelColor(x, y, newColor);

            // Ligne du dessus
            if (y > 0) {
                bool colorAboveMatch = (image.pixelColor(x, y - 1) == targetColor);
                if (!spanAbove && colorAboveMatch) {
                    stack.push(QPoint(x, y - 1));
                    spanAbove = true;
                } else if (spanAbove && !colorAboveMatch) {
                    spanAbove = false;
                }
            }

            // Ligne du dessous
            if (y < image.height() - 1) {
                bool colorBelowMatch = (image.pixelColor(x, y + 1) == targetColor);
                if (!spanBelow && colorBelowMatch) {
                    stack.push(QPoint(x, y + 1));
                    spanBelow = true;
                } else if (spanBelow && !colorBelowMatch) {
                    spanBelow = false;
                }
            }
            x++;
        }
    }
}
