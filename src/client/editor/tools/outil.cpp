#include "outil.h"
#include <QPainter>

// ============================================================================
// Construction de l'outil de base
// ============================================================================

outil::outil()
    : taille_curseur(1.0f)
{
    // Initialise une taille de curseur minimale par défaut.
    // Chaque outil concret peut ensuite la remplacer dans son constructeur.
}
