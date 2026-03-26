#include "outilgomme.h"

// ============================================================================
// Construction de l'outil gomme
// ============================================================================

outilgomme::outilgomme() : outil()
{
    // La gomme démarre avec une taille par défaut et une forme ronde.
    taille_curseur = 5.0;
    shape = StrokeShape::Round;
}

// ============================================================================
// Application de la gomme sur la couche active
// ============================================================================

void outilgomme::appliquer(const QPoint &point, Layer &currentLayer)
{
    // Supprime le contenu entre la dernière position connue et le point courant
    // pour obtenir un effacement continu pendant le glissement.
    currentLayer.supprimer(
        this->derniere_position,
        point,
        this->taille_curseur,
        this->shape
    );

    this->derniere_position = point;
}

// ============================================================================
// Gestion de la taille du curseur
// ============================================================================

void outilgomme::updateTailleCurseur(float add_to)
{
    // Ajuste la taille courante relativement à sa valeur actuelle.
    float taille_actuelle = this-> getTailleCurseur();
    this-> setTailleCurseur(taille_actuelle + add_to);
}
