#include "layer.h"
#include "pixelLayer.h"
#include "objectLayer.h"
#include "layerType.h"

// ============================================================================
// Construction de la couche de base
// ============================================================================

Layer::Layer()
{
    // Construit une image par défaut transparente pour disposer d'un support
    // de rendu même si aucune taille n'a encore été explicitement fournie.
    image = QImage(1500, 1500, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
}

Layer::Layer(int id_, const QString& name_, int w, int h)
    : id(id_), name(name_), visibility(true), image(w, h, QImage::Format_ARGB32)
{
    // Initialise la couche avec une image vide et entièrement transparente.
    image.fill(Qt::transparent);
}

// ============================================================================
// Comportements par défaut de la classe de base
// ============================================================================

void Layer::dessiner(const QPoint &, const QPoint &, const QPen &, StrokeShape) {}

void Layer::supprimer(const QPoint &, const QPoint &, float, StrokeShape) {}

void Layer::fill(QPoint startPoint, QColor newColor) {}

// ============================================================================
// Conversion coordonnées WORLD → LAYER SPACE avec clipping
// ============================================================================

void Layer::clampStrokeToLayerExtent(const QPoint& worldStart, 
                                     const QPoint& worldEnd,
                                     QPoint& outLayerStart, 
                                     QPoint& outLayerEnd,
                                     bool& outStartInLayer,
                                     bool& outEndInLayer) const
{
    // Convertir les coordonnées world en coordonnées de calque (en soustrayant l'offset)
    QPoint layerStart = worldToLayerSpace(worldStart);
    QPoint layerEnd = worldToLayerSpace(worldEnd);

    // Vérifier si les points sont dans l'étendue du calque
    const QRect extent = getLayerExtent();
    outStartInLayer = extent.contains(layerStart);
    outEndInLayer = extent.contains(layerEnd);

    // Confiner les points à l'intérieur du calque
    outLayerStart = QPoint(
        qBound(0, layerStart.x(), getWidth() - 1),
        qBound(0, layerStart.y(), getHeight() - 1)
    );

    outLayerEnd = QPoint(
        qBound(0, layerEnd.x(), getWidth() - 1),
        qBound(0, layerEnd.y(), getHeight() - 1)
    );
}

// ============================================================================
// Identification dynamique du type de couche
// ============================================================================

LayerType Layer::getType() const
{
    // Détermine le type réel de la couche à l'exécution afin de savoir
    // si l'on manipule une couche pixel ou une couche objet.
    if (dynamic_cast<const PixelLayer*>(this)) {
        return LayerType::Pixel;
    } else if (dynamic_cast<const ObjectLayer*>(this)) {
        return LayerType::Object;
    }

    // Valeur de repli si la couche ne correspond à aucun type connu.
    return LayerType::unknown;
}