#include "toolmanager.h"
#include "outilbrosse.h"
#include "outilgomme.h"
#include "outilremplissage.h"

// ============================================================================
// Construction / destruction du gestionnaire d'outils
// ============================================================================

ToolManager::ToolManager()
    : activeTool(nullptr), activeToolIdx(-1)
{
    // Crée les outils disponibles dans l'éditeur.
    tools.append(new outilbrosse());
    tools.append(new outilgomme());
    tools.append(new outilremplissage(nullptr));

    // Active par défaut le premier outil enregistré, ici la brosse.
    setActiveTool(tools[0]);
}

ToolManager::~ToolManager() {
    // Libère tous les outils alloués dynamiquement.
    qDeleteAll(tools);
    tools.clear();
}

// ============================================================================
// Gestion de l'outil actif
// ============================================================================

void ToolManager::setActiveTool(outil* newActiveTool) {
    // Ignore les pointeurs nuls.
    if (!newActiveTool) return;

    // L'outil actif doit forcément appartenir à la liste gérée localement.
    int idx = tools.indexOf(newActiveTool);
    if (idx != -1) {
        activeTool = newActiveTool;
        activeToolIdx = idx;
    }
}
