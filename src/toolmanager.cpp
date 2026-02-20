#include "toolmanager.h"
#include "outilbrosse.h"
#include "outilgomme.h"

ToolManager::ToolManager()
    : activeTool(nullptr), activeToolIdx(-1)
{
    // Créer les outils
    tools.append(new outilbrosse());
    tools.append(new outilgomme());

    // Activer le premier outil (brosse)
    setActiveTool(tools[0]);
}

ToolManager::~ToolManager() {
    qDeleteAll(tools);
    tools.clear();
}

void ToolManager::setActiveTool(outil* newActiveTool) {
    if (!newActiveTool) return;

    int idx = tools.indexOf(newActiveTool);
    if (idx != -1) {
        activeTool = newActiveTool;
        activeToolIdx = idx;
    }
}
