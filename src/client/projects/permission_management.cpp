/*
centralise les règles d’autorisation applicables aux rôles owner/editor/viewer pour les opérations liées aux projets, au partage, à la gestion des membres et à l’édition

Permission est une petite classe utilitaire qui formalise les règles du projet :
les actions autorisées selon le rôle
les contraintes spéciales sur certains changements de rôle
les règles de cohérence comme “un seul owner” ou “un viewer ne peut partager qu’en viewer”




A faire:
-un seul owner par projet

-mettre quelqu’un en owner = transfert de propriété

-l’ancien owner devient editor

-le owner ne peut pas être supprimé sans transfert préalable




*/

#include "permission_management.hpp"


/////////////////////////
/* Actions Page projet */
/////////////////////////
bool Permissions::canRename(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
        case ProjectRole::Editor:
            return true;

        case ProjectRole::Viewer:
            return false;
    }
    return false;
}

bool Permissions::canDelete(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
            return true;
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return false;
    }
    return false;
}

bool Permissions::canShare(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }
    return false;
}

bool Permissions::canExport(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }
    return false;
}

bool Permissions::canDuplicate(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }
    return false;
}

bool Permissions::canManagePermissions(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
            return true;
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return false;
    }
    return false;
}



//////////////////////////
/* Actions Page editeur */
//////////////////////////

bool Permissions::canEditProject(ProjectRole role) {
    switch (role) {
        case ProjectRole::Owner:
        case ProjectRole::Editor:
            return true;
        case ProjectRole::Viewer:
            return false;
    }
    return false;
}