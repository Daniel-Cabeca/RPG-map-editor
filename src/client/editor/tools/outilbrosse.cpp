#include <QtGlobal>
#include "outilbrosse.h"

// ============================================================================
// Construction de l'outil brosse
// ============================================================================

outilbrosse::outilbrosse() : outil()
{
    // Taille par défaut de la brosse à l'initialisation.
    taille_curseur = 5.0;

    // Construit le QPen cohérent avec la couleur, la taille et la forme courantes.
    updatePen();
}

// ============================================================================
// Application de la brosse sur la couche active
// ============================================================================

void outilbrosse::appliquer(const QPoint &point, Layer &currentLayer)
{
    // Dessine un trait entre la dernière position connue et le point courant.
    // Cela permet d'obtenir un tracé continu pendant le déplacement de la souris.
    currentLayer.dessiner(derniere_position, point, pen, shape);
    this->derniere_position = point;
 }

// ============================================================================
// Gestion de la couleur et de l'opacité
// ============================================================================

void outilbrosse::setCouleur(const QColor &newCouleur)
{
    // On remplace la teinte mais on conserve l'opacité déjà choisie.
    QColor couleurPreservee = newCouleur;
    couleurPreservee.setAlphaF(couleur.alphaF());
    couleur = couleurPreservee;
    updatePen();
}

void outilbrosse::setOpacity(float newOpacity)
{
    // L'opacité est bornée entre 0 et 1 avant de mettre le QPen à jour.
    couleur.setAlphaF(qBound(0.0f, newOpacity, 1.0f));
    updatePen();
}

// ============================================================================
// Mise à jour du QPen utilisé pour le dessin
// ============================================================================

void outilbrosse::updatePen()
{
    pen.setColor(couleur);
    pen.setWidth(static_cast<int>(taille_curseur));

    // Le style du trait dépend de la forme de brosse choisie.
    switch (shape) {
    case StrokeShape::Square:
        capStyle = Qt::SquareCap;
        joinStyle = Qt::MiterJoin;
        break;
    case StrokeShape::Diamond:
        capStyle = Qt::SquareCap;
        joinStyle = Qt::BevelJoin;
        break;
    case StrokeShape::Round:
    default:
        capStyle = Qt::RoundCap;
        joinStyle = Qt::RoundJoin;
        break;
    }

    pen.setCapStyle(capStyle);
    pen.setJoinStyle(joinStyle);
}

// ============================================================================
// Gestion de la taille du curseur
// ============================================================================

void outilbrosse::setTailleCurseur(float newTailleCurseur)
{
    taille_curseur = newTailleCurseur;
    updatePen();
}

void outilbrosse::updateTailleCurseur(float add_to)
{
    // Ajuste la taille courante relativement à sa valeur actuelle.
    float taille_actuelle = this-> getTailleCurseur();
    this-> setTailleCurseur(taille_actuelle + add_to);
}

// ============================================================================
// Gestion de la forme de la brosse
// ============================================================================

StrokeShape outilbrosse::getShape() const
{
    return shape;
}

void outilbrosse::setShape(StrokeShape newShape)
{
    shape = newShape;
    updatePen();
}
